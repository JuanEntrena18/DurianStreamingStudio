/******************************************************************************
    Durian Streaming Studio — Shared Native Qt 6 API & SSE Event Client
    Single QNetworkAccessManager + Single SSE /chat/stream for all native docks
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QString>
#include <QTimer>

namespace durian {

class EngineManager;

class DurianApiClient : public QObject {
	Q_OBJECT

public:
	explicit DurianApiClient(EngineManager *engine, QObject *parent = nullptr);
	~DurianApiClient() override;

	EngineManager *engine() const { return m_engine; }
	bool isEngineReady() const;
	bool isSseConnected() const { return m_sseConnected; }
	QString channelLogin() const { return m_channelLogin; }

	QNetworkReply *get(const QString &path);
	QNetworkReply *postJson(const QString &path, const QJsonObject &body);
	QNetworkReply *putJson(const QString &path, const QJsonObject &body);

	void startSse();
	void stopSse();
	void refreshChannelLogin();

signals:
	void engineReady();
	void sseConnectionChanged(bool connected);
	void sseEventReceived(const QString &eventName, const QJsonObject &payload);
	void channelLoginResolved(const QString &login);

private:
	QNetworkRequest buildRequest(const QString &path, bool jsonContent = false) const;
	void handleSseChunk();
	void handleSseLine(const QByteArray &jsonBytes);
	void setSseConnected(bool connected);

	EngineManager *m_engine = nullptr;
	QNetworkAccessManager *m_net = nullptr;
	QNetworkReply *m_sseReply = nullptr;
	QByteArray m_sseBuffer;
	QTimer *m_reconnectTimer = nullptr;
	QString m_channelLogin;
	bool m_sseConnected = false;
	bool m_stopping = false;
};

} // namespace durian
