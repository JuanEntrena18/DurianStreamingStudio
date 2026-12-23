/******************************************************************************
    Durian Streaming Studio — Shared Native Qt 6 API & SSE Event Client
    Single QNetworkAccessManager + Single SSE /chat/stream for all native docks
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "durian-api-client.hpp"
#include "engine-manager.hpp"

#include <obs.h>

#include <QJsonDocument>
#include <QNetworkRequest>
#include <QUrl>

namespace durian {

DurianApiClient::DurianApiClient(EngineManager *engine, QObject *parent) : QObject(parent), m_engine(engine)
{
	m_net = new QNetworkAccessManager(this);
	m_reconnectTimer = new QTimer(this);
	m_reconnectTimer->setSingleShot(true);
	connect(m_reconnectTimer, &QTimer::timeout, this, &DurianApiClient::startSse);

	if (m_engine) {
		connect(m_engine, &EngineManager::engineReady, this, [this](uint16_t) {
			m_stopping = false;
			emit engineReady();
			refreshChannelLogin();
			startSse();
		});
		connect(m_engine, &EngineManager::engineStopped, this, [this]() {
			stopSse();
			m_channelLogin.clear();
		});
		if (m_engine->isReady()) {
			refreshChannelLogin();
			startSse();
		}
	}
}

DurianApiClient::~DurianApiClient()
{
	stopSse();
}

bool DurianApiClient::isEngineReady() const
{
	return m_engine && m_engine->isReady();
}

QNetworkRequest DurianApiClient::buildRequest(const QString &path, bool jsonContent) const
{
	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	QNetworkRequest req(QUrl(base + path));
	if (jsonContent) {
		req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
	}
	if (m_engine && !m_engine->localApiToken().isEmpty()) {
		req.setRawHeader("x-local-token", m_engine->localApiToken().toUtf8());
	}
	return req;
}

QNetworkReply *DurianApiClient::get(const QString &path)
{
	return m_net->get(buildRequest(path, false));
}

QNetworkReply *DurianApiClient::postJson(const QString &path, const QJsonObject &body)
{
	return m_net->post(buildRequest(path, true), QJsonDocument(body).toJson(QJsonDocument::Compact));
}

QNetworkReply *DurianApiClient::putJson(const QString &path, const QJsonObject &body)
{
	return m_net->put(buildRequest(path, true), QJsonDocument(body).toJson(QJsonDocument::Compact));
}

void DurianApiClient::refreshChannelLogin()
{
	if (!m_engine || !m_engine->isRunning()) {
		return;
	}
	QNetworkReply *reply = get(QStringLiteral("/auth/status"));
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		if (reply->error() == QNetworkReply::NoError) {
			const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
			const QString login = obj.value(QStringLiteral("user")).toObject().value(QStringLiteral("login")).toString();
			if (!login.isEmpty() && login != m_channelLogin) {
				m_channelLogin = login;
				emit channelLoginResolved(m_channelLogin);
			}
		}
		reply->deleteLater();
	});
}

void DurianApiClient::startSse()
{
	m_stopping = false;
	m_reconnectTimer->stop();
	if (m_sseReply) {
		m_sseReply->disconnect(this);
		m_sseReply->abort();
		m_sseReply->deleteLater();
		m_sseReply = nullptr;
	}
	m_sseBuffer.clear();

	if (!m_engine || !m_engine->isRunning()) {
		setSseConnected(false);
		return;
	}

	QNetworkRequest req = buildRequest(QStringLiteral("/chat/stream"), false);
	req.setRawHeader("Accept", "text/event-stream");
	m_sseReply = m_net->get(req);

	connect(m_sseReply, &QNetworkReply::readyRead, this, &DurianApiClient::handleSseChunk);
	connect(m_sseReply, &QNetworkReply::finished, this, [this]() {
		setSseConnected(false);
		if (m_sseReply) {
			m_sseReply->deleteLater();
			m_sseReply = nullptr;
		}
		if (!m_stopping && m_engine && m_engine->isRunning()) {
			m_reconnectTimer->start(2500);
		}
	});
}

void DurianApiClient::stopSse()
{
	m_stopping = true;
	m_reconnectTimer->stop();
	if (m_sseReply) {
		m_sseReply->disconnect(this);
		m_sseReply->abort();
		m_sseReply->deleteLater();
		m_sseReply = nullptr;
	}
	m_sseBuffer.clear();
	setSseConnected(false);
}

void DurianApiClient::setSseConnected(bool connected)
{
	if (m_sseConnected != connected) {
		m_sseConnected = connected;
		emit sseConnectionChanged(m_sseConnected);
	}
}

void DurianApiClient::handleSseChunk()
{
	if (!m_sseReply) {
		return;
	}
	setSseConnected(true);
	m_sseBuffer.append(m_sseReply->readAll());

	qsizetype nl = -1;
	while ((nl = m_sseBuffer.indexOf('\n')) >= 0) {
		const QByteArray line = m_sseBuffer.left(nl).trimmed();
		m_sseBuffer.remove(0, nl + 1);
		if (line.startsWith("data:")) {
			handleSseLine(line.mid(5).trimmed());
		}
	}
}

void DurianApiClient::handleSseLine(const QByteArray &jsonBytes)
{
	const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
	if (!doc.isObject()) {
		return;
	}
	const QJsonObject root = doc.object();
	const QString ev = root.value(QStringLiteral("event")).toString();
	if (ev.isEmpty()) {
		return;
	}
	emit sseEventReceived(ev, root.value(QStringLiteral("payload")).toObject());
}

} // namespace durian
