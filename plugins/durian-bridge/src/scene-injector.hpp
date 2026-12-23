/******************************************************************************
    Durian Streaming Studio — Native libobs Scene Injector, Telemetry & Multistream API
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <cstdint>

namespace durian {

class DockManager;
class EngineManager;
class MultistreamManager;
class StreamDeckBridge;
class VibeFrameTap;

class SceneInjector : public QObject {
	Q_OBJECT

public:
	explicit SceneInjector(EngineManager *engine, MultistreamManager *multistream, VibeFrameTap *vibeTap,
			       DockManager *docks, StreamDeckBridge *streamDeck = nullptr, QObject *parent = nullptr);
	~SceneInjector() override;

	bool start(uint16_t port = 4466);
	void stop();
	uint16_t port() const { return m_port; }

	static bool injectBrowserSource(const QString &name, const QString &url, int width = 1920, int height = 1080,
					int fps = 60, bool rerouteAudio = false, QString *errorOut = nullptr);

private:
	void handleConnection();
	void processHttpRequest(QTcpSocket *socket, const QByteArray &raw);
	void sendJson(QTcpSocket *socket, int statusCode, const QByteArray &jsonBody,
		      const QByteArray &allowedOrigin = {});
	static bool isLoopbackOrigin(const QByteArray &origin);

	QByteArray buildHealthJson() const;
	QByteArray buildTelemetryJson() const;
	QByteArray handleAddBrowserSource(const QByteArray &body);
	QByteArray handleSwitchScene(const QByteArray &body);
	QByteArray handleMultistreamTargets(const QByteArray &body);
	QByteArray handleMultistreamControl(const QByteArray &body, bool start);
	QByteArray handleTransparentChat(const QByteArray &body);
	QByteArray handleVibeTapControl(const QByteArray &body);

	EngineManager *m_engine = nullptr;
	MultistreamManager *m_multistream = nullptr;
	VibeFrameTap *m_vibeTap = nullptr;
	DockManager *m_docks = nullptr;
	StreamDeckBridge *m_streamDeck = nullptr;
	QTcpServer *m_server = nullptr;
	QHash<QTcpSocket *, QByteArray> m_buffers;
	uint16_t m_port = 4466;
};

} // namespace durian
