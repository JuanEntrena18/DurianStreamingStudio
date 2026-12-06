/******************************************************************************
    Durian Streaming Studio — Native libobs Scene Injector & Telemetry Bridge
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "scene-injector.hpp"
#include "durian-config.hpp"
#include "engine-manager.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>

namespace durian {

SceneInjector::SceneInjector(EngineManager *engine, QObject *parent) : QObject(parent), m_engine(engine) {}

SceneInjector::~SceneInjector()
{
	stop();
}

bool SceneInjector::start(uint16_t port)
{
	if (m_server) {
		return true;
	}
	m_server = new QTcpServer(this);
	connect(m_server, &QTcpServer::newConnection, this, &SceneInjector::handleConnection);

	if (!m_server->listen(QHostAddress::LocalHost, port)) {
		blog(LOG_WARNING, "[durian-bridge] SceneInjector failed to bind 127.0.0.1:%u", port);
		m_server->deleteLater();
		m_server = nullptr;
		return false;
	}
	m_port = m_server->serverPort();
	blog(LOG_INFO, "[durian-bridge] Native SceneInjector listening on http://127.0.0.1:%u", m_port);
	return true;
}

void SceneInjector::stop()
{
	if (!m_server) {
		return;
	}
	m_server->close();
	m_server->deleteLater();
	m_server = nullptr;
}

void SceneInjector::handleConnection()
{
	while (QTcpSocket *socket = m_server->nextPendingConnection()) {
		connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
			const QByteArray raw = socket->readAll();
			processHttpRequest(socket, raw);
		});
		connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
	}
}

void SceneInjector::sendJson(QTcpSocket *socket, int statusCode, const QByteArray &jsonBody)
{
	const char *statusText = statusCode == 200 ? "OK" : statusCode == 204 ? "No Content" : "Bad Request";
	QByteArray resp;
	resp += "HTTP/1.1 " + QByteArray::number(statusCode) + " " + statusText + "\r\n";
	resp += "Content-Type: application/json; charset=utf-8\r\n";
	resp += "Access-Control-Allow-Origin: *\r\n";
	resp += "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n";
	resp += "Access-Control-Allow-Headers: Content-Type, x-local-token\r\n";
	resp += "Content-Length: " + QByteArray::number(jsonBody.size()) + "\r\n";
	resp += "Connection: close\r\n\r\n";
	resp += jsonBody;
	socket->write(resp);
	socket->flush();
	socket->disconnectFromHost();
}

void SceneInjector::processHttpRequest(QTcpSocket *socket, const QByteArray &raw)
{
	const int headerEnd = raw.indexOf("\r\n\r\n");
	const QByteArray headerPart = headerEnd >= 0 ? raw.left(headerEnd) : raw;
	const QByteArray bodyPart = headerEnd >= 0 ? raw.mid(headerEnd + 4) : QByteArray();

	const QList<QByteArray> lines = headerPart.split('\n');
	if (lines.isEmpty()) {
		sendJson(socket, 400, R"({"ok":false,"error":"Empty request"})");
		return;
	}

	const QList<QByteArray> reqLine = lines.first().trimmed().split(' ');
	if (reqLine.size() < 2) {
		sendJson(socket, 400, R"({"ok":false,"error":"Malformed request"})");
		return;
	}

	const QByteArray method = reqLine[0];
	const QByteArray path = reqLine[1];

	if (method == "OPTIONS") {
		sendJson(socket, 204, {});
		return;
	}

	if (method == "GET" && path == "/native/obs/health") {
		sendJson(socket, 200, buildHealthJson());
		return;
	}

	if (method == "GET" && path == "/native/obs/telemetry") {
		sendJson(socket, 200, buildTelemetryJson());
		return;
	}

	if (method == "POST" && path == "/native/obs/add-browser-source") {
		sendJson(socket, 200, handleAddBrowserSource(bodyPart));
		return;
	}

	sendJson(socket, 404, R"({"ok":false,"error":"Not found"})");
}

QByteArray SceneInjector::buildHealthJson() const
{
	QJsonObject obj;
	obj["ok"] = true;
	obj["app"] = QString::fromUtf8(kProductName);
	obj["version"] = QString::fromUtf8(kVersion);
	obj["edition"] = QString::fromUtf8(kEdition);
	obj["engineRunning"] = m_engine ? m_engine->isRunning() : false;
	obj["enginePort"] = m_engine ? static_cast<int>(m_engine->enginePort()) : 0;
	return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

QByteArray SceneInjector::buildTelemetryJson() const
{
	QJsonObject obj;
	obj["ok"] = true;
	obj["fps"] = obs_get_active_fps();
	obj["avgFrameTimeMs"] = static_cast<double>(obs_get_average_frame_time_ns()) / 1e6;
	obj["streaming"] = obs_frontend_streaming_active();
	obj["recording"] = obs_frontend_recording_active();
	obj["replayBuffer"] = obs_frontend_replay_buffer_active();

	obs_source_t *currentScene = obs_frontend_get_current_scene();
	if (currentScene) {
		obj["activeScene"] = QString::fromUtf8(obs_source_get_name(currentScene));
		obs_source_release(currentScene);
	} else {
		obj["activeScene"] = QString();
	}

	return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

QByteArray SceneInjector::handleAddBrowserSource(const QByteArray &body)
{
	QJsonParseError err{};
	const QJsonDocument doc = QJsonDocument::fromJson(body, &err);
	if (err.error != QJsonParseError::NoError || !doc.isObject()) {
		return R"({"ok":false,"error":"Invalid JSON payload"})";
	}

	const QJsonObject req = doc.object();
	const QString name = req.value("name").toString("Durian Overlay").trimmed();
	const QString url = req.value("url").toString().trimmed();
	const int width = req.value("width").toInt(1920);
	const int height = req.value("height").toInt(1080);
	const int fps = req.value("fps").toInt(60);
	const bool rerouteAudio = req.value("rerouteAudio").toBool(false);

	if (url.isEmpty()) {
		return R"({"ok":false,"error":"Missing overlay URL"})";
	}

	obs_source_t *sceneSource = obs_frontend_get_current_scene();
	if (!sceneSource) {
		return R"({"ok":false,"error":"No active scene in Durian Studio"})";
	}

	obs_scene_t *scene = obs_scene_from_source(sceneSource);
	if (!scene) {
		obs_source_release(sceneSource);
		return R"({"ok":false,"error":"Active source is not a scene"})";
	}

	obs_data_t *settings = obs_data_create();
	obs_data_set_string(settings, "url", url.toUtf8().constData());
	obs_data_set_int(settings, "width", width);
	obs_data_set_int(settings, "height", height);
	obs_data_set_bool(settings, "fps_custom", true);
	obs_data_set_int(settings, "fps", fps);
	obs_data_set_bool(settings, "reroute_audio", rerouteAudio);
	obs_data_set_bool(settings, "shutdown", true);

	obs_source_t *browser = obs_source_create("browser_source", name.toUtf8().constData(), settings, nullptr);
	obs_data_release(settings);

	if (!browser) {
		obs_source_release(sceneSource);
		return R"({"ok":false,"error":"Failed to create browser_source"})";
	}

	obs_scene_add(scene, browser);
	obs_source_release(browser);
	obs_source_release(sceneSource);

	QJsonObject resp;
	resp["ok"] = true;
	resp["name"] = name;
	return QJsonDocument(resp).toJson(QJsonDocument::Compact);
}

} // namespace durian
