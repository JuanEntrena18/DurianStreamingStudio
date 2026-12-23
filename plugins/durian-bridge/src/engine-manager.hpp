/******************************************************************************
    Durian Streaming Studio — Sidecar Engine Lifecycle Manager
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>
#include <cstdint>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace durian {

class EngineManager : public QObject {
	Q_OBJECT

public:
	explicit EngineManager(QObject *parent = nullptr);
	~EngineManager() override;

	bool start();
	void stop();

	bool isRunning() const;
	bool isReady() const { return m_ready; }
	uint16_t enginePort() const { return m_port; }
	QString localApiToken() const { return m_localToken; }
	QString baseUrl() const;
	QString frontendDistDir() const { return resolveFrontendDist(); }

signals:
	void engineStarted(uint16_t port);
	void engineReady(uint16_t port);
	void engineStopped();

private:
	uint16_t findAvailablePort(uint16_t startPort) const;
	QString generateLocalToken() const;
	QString resolveNodeBinary() const;
	QString resolveBackendEntry() const;
	QString resolveFrontendDist() const;
	void attachToWindowsJobObject();
	void startReadinessProbe();
	void probeEnginePort();

	QProcess *m_process = nullptr;
	QTimer *m_readyProbeTimer = nullptr;
	uint16_t m_port = 3000;
	QString m_localToken;
	bool m_stopping = false;
	bool m_ready = false;
	int m_probeAttempts = 0;

#ifdef _WIN32
	HANDLE m_jobHandle = nullptr;
#endif
};

} // namespace durian
