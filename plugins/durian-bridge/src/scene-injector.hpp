/******************************************************************************
    Durian Streaming Studio — Native libobs Scene Injector & Telemetry Bridge
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <cstdint>

namespace durian {

class EngineManager;

class SceneInjector : public QObject {
	Q_OBJECT

public:
	explicit SceneInjector(EngineManager *engine, QObject *parent = nullptr);
	~SceneInjector() override;

	bool start(uint16_t port = 4466);
	void stop();
	uint16_t port() const { return m_port; }

private:
	void handleConnection();
	void processHttpRequest(QTcpSocket *socket, const QByteArray &raw);
	void sendJson(QTcpSocket *socket, int statusCode, const QByteArray &jsonBody);

	QByteArray buildHealthJson() const;
	QByteArray buildTelemetryJson() const;
	QByteArray handleAddBrowserSource(const QByteArray &body);

	EngineManager *m_engine = nullptr;
	QTcpServer *m_server = nullptr;
	uint16_t m_port = 4466;
};

} // namespace durian
