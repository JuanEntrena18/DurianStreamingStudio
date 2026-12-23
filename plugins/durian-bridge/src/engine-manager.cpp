/******************************************************************************
    Durian Streaming Studio — Sidecar Engine Lifecycle Manager
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "engine-manager.hpp"
#include "durian-config.hpp"

#include <obs.h>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>

namespace durian {

EngineManager::EngineManager(QObject *parent) : QObject(parent)
{
#ifdef _WIN32
	m_jobHandle = CreateJobObjectW(nullptr, nullptr);
	if (m_jobHandle) {
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
		jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		SetInformationJobObject(m_jobHandle, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
	}
#endif
	m_readyProbeTimer = new QTimer(this);
	m_readyProbeTimer->setInterval(250);
	connect(m_readyProbeTimer, &QTimer::timeout, this, &EngineManager::probeEnginePort);
}

EngineManager::~EngineManager()
{
	stop();
#ifdef _WIN32
	if (m_jobHandle) {
		CloseHandle(m_jobHandle);
		m_jobHandle = nullptr;
	}
#endif
}

uint16_t EngineManager::findAvailablePort(uint16_t startPort) const
{
	for (uint16_t p = startPort; p < startPort + 100; ++p) {
		QTcpServer probe;
		if (probe.listen(QHostAddress::LocalHost, p)) {
			probe.close();
			return p;
		}
	}
	return startPort;
}

QString EngineManager::generateLocalToken() const
{
	QByteArray bytes(32, 0);
	auto *rng = QRandomGenerator::system();
	for (int i = 0; i < bytes.size(); ++i) {
		bytes[i] = static_cast<char>(rng->bounded(256));
	}
	return QString::fromLatin1(bytes.toHex());
}

QString EngineManager::resolveNodeBinary() const
{
	const QString appDir = QCoreApplication::applicationDirPath();
	const QStringList candidates = {
		QDir(appDir).filePath("../../durian-engine/runtime/node.exe"),
		QDir(appDir).filePath("durian-engine/runtime/node.exe"),
		QStringLiteral("node"),
	};
	for (const QString &c : candidates) {
		if (c == QStringLiteral("node") || QFileInfo::exists(c)) {
			return c;
		}
	}
	return QStringLiteral("node");
}

QString EngineManager::resolveBackendEntry() const
{
	const QString envEntry = qEnvironmentVariable("DURIAN_ENGINE_ENTRY");
	if (!envEntry.isEmpty() && QFileInfo::exists(envEntry)) {
		return envEntry;
	}

	const QString appDir = QCoreApplication::applicationDirPath();
	const QStringList candidates = {
		QDir(appDir).filePath("../../durian-engine/packages/backend/dist/index.js"),
		QDir(appDir).filePath("durian-engine/packages/backend/dist/index.js"),
	};
	for (const QString &c : candidates) {
		if (QFileInfo::exists(c)) {
			return QFileInfo(c).canonicalFilePath();
		}
	}
	return {};
}

QString EngineManager::resolveFrontendDist() const
{
	const QString envDist = qEnvironmentVariable("DURIAN_FRONTEND_DIST");
	if (!envDist.isEmpty() && QFileInfo::exists(envDist)) {
		return envDist;
	}

	const QString appDir = QCoreApplication::applicationDirPath();
	const QStringList candidates = {
		QDir(appDir).filePath("../../durian-engine/packages/frontend/dist"),
		QDir(appDir).filePath("durian-engine/packages/frontend/dist"),
	};
	for (const QString &c : candidates) {
		if (QFileInfo::exists(c)) {
			return QFileInfo(c).canonicalFilePath();
		}
	}
	return {};
}

void EngineManager::attachToWindowsJobObject()
{
#ifdef _WIN32
	if (!m_jobHandle || !m_process) {
		return;
	}
	const qint64 pid = m_process->processId();
	if (pid <= 0) {
		return;
	}
	HANDLE procHandle = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
	if (procHandle) {
		AssignProcessToJobObject(m_jobHandle, procHandle);
		CloseHandle(procHandle);
	}
#endif
}

bool EngineManager::start()
{
	if (isRunning()) {
		return true;
	}

	m_stopping = false;
	m_ready = false;
	m_port = findAvailablePort(kDefaultEnginePort);
	m_localToken = generateLocalToken();

	const QString backendEntry = resolveBackendEntry();
	if (backendEntry.isEmpty()) {
		blog(LOG_WARNING,
		     "[durian-bridge] Backend entry not found. Set DURIAN_ENGINE_ENTRY or bundle durian-engine/.");
		return false;
	}

	const QString nodeBin = resolveNodeBinary();
	const QString frontendDist = resolveFrontendDist();

	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	const QString durianDataRoot = QDir(appDataRoot).filePath("../DurianStreamingStudio");
	const QString dataDir = QDir(durianDataRoot).filePath("data");
	const QString dbPath = QDir(durianDataRoot).filePath("durian.db");
	QDir().mkpath(dataDir);

	m_process = new QProcess(this);
	QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
	env.insert("NODE_ENV", "production");
	env.insert("PORT", QString::number(m_port));
	env.insert("LOCAL_API_TOKEN", m_localToken);
	env.insert("STREAMDAEMON_EDITION", QString::fromUtf8(kEdition));
	env.insert("DATA_DIR", QDir::toNativeSeparators(dataDir));
	env.insert("DATABASE_URL", QStringLiteral("file:%1?journal_mode=WAL").arg(QDir::toNativeSeparators(dbPath)));
	if (!frontendDist.isEmpty()) {
		env.insert("FRONTEND_DIST_DIR", QDir::toNativeSeparators(frontendDist));
	}
	m_process->setProcessEnvironment(env);
	m_process->setWorkingDirectory(QFileInfo(backendEntry).absolutePath());

	connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
		const QByteArray out = m_process->readAllStandardOutput().trimmed();
		if (!out.isEmpty()) {
			blog(LOG_INFO, "[durian-engine] %s", out.constData());
		}
	});
	connect(m_process, &QProcess::readyReadStandardError, this, [this]() {
		const QByteArray err = m_process->readAllStandardError().trimmed();
		if (!err.isEmpty()) {
			blog(LOG_WARNING, "[durian-engine] %s", err.constData());
		}
	});
	connect(m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus) {
		blog(LOG_INFO, "[durian-bridge] Engine process exited with code %d", code);
		m_ready = false;
		if (m_readyProbeTimer) {
			m_readyProbeTimer->stop();
		}
		emit engineStopped();
	});

	m_process->start(nodeBin, {backendEntry});
	if (!m_process->waitForStarted(5000)) {
		blog(LOG_ERROR, "[durian-bridge] Failed to start durian-engine via %s", qPrintable(nodeBin));
		m_process->deleteLater();
		m_process = nullptr;
		return false;
	}

	attachToWindowsJobObject();
	blog(LOG_INFO, "[durian-bridge] durian-engine started on http://127.0.0.1:%u (edition=%s)", m_port, kEdition);
	emit engineStarted(m_port);
	startReadinessProbe();
	return true;
}

void EngineManager::startReadinessProbe()
{
	m_probeAttempts = 0;
	if (m_readyProbeTimer) {
		m_readyProbeTimer->start();
	}
	probeEnginePort();
}

void EngineManager::probeEnginePort()
{
	if (m_ready || m_stopping || !isRunning()) {
		if (m_readyProbeTimer) {
			m_readyProbeTimer->stop();
		}
		return;
	}

	constexpr int kMaxProbeAttempts = 60; // 15 seconds max
	if (++m_probeAttempts > kMaxProbeAttempts) {
		if (m_readyProbeTimer) {
			m_readyProbeTimer->stop();
		}
		blog(LOG_WARNING, "[durian-bridge] Timed out waiting for durian-engine HTTP port %u.", m_port);
		return;
	}

	auto *probe = new QTcpSocket(this);
	connect(probe, &QTcpSocket::connected, this, [this, probe]() {
		probe->disconnectFromHost();
		probe->deleteLater();
		if (!m_ready && !m_stopping) {
			m_ready = true;
			if (m_readyProbeTimer) {
				m_readyProbeTimer->stop();
			}
			blog(LOG_INFO, "[durian-bridge] durian-engine HTTP ready on http://127.0.0.1:%u", m_port);
			emit engineReady(m_port);
		}
	});
	connect(probe, &QTcpSocket::errorOccurred, probe, &QObject::deleteLater);
	probe->connectToHost(QHostAddress::LocalHost, m_port);
}

void EngineManager::stop()
{
	m_stopping = true;
	m_ready = false;
	if (m_readyProbeTimer) {
		m_readyProbeTimer->stop();
	}
	if (!m_process) {
		return;
	}
	if (m_process->state() != QProcess::NotRunning) {
		m_process->terminate();
		if (!m_process->waitForFinished(2500)) {
			m_process->kill();
			m_process->waitForFinished(1500);
		}
	}
	m_process->deleteLater();
	m_process = nullptr;
}

bool EngineManager::isRunning() const
{
	return m_process != nullptr && m_process->state() == QProcess::Running;
}

QString EngineManager::baseUrl() const
{
	return QStringLiteral("http://127.0.0.1:%1").arg(m_port);
}

} // namespace durian
