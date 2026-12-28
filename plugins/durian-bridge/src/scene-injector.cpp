/******************************************************************************
    Durian Streaming Studio — Native libobs Scene Injector, Telemetry & Multistream API
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "scene-injector.hpp"
#include "dock-manager.hpp"
#include "durian-config.hpp"
#include "engine-manager.hpp"
#include "multistream-manager.hpp"
#include "streamdeck-bridge.hpp"
#include "vibe-frame-tap.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace durian {

SceneInjector::SceneInjector(EngineManager *engine, MultistreamManager *multistream, VibeFrameTap *vibeTap,
			     DockManager *docks, StreamDeckBridge *streamDeck, QObject *parent)
	: QObject(parent),
	  m_engine(engine),
	  m_multistream(multistream),
	  m_vibeTap(vibeTap),
	  m_docks(docks),
	  m_streamDeck(streamDeck)
{
}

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
	blog(LOG_INFO, "[durian-bridge] Native Bridge API listening on http://127.0.0.1:%u", m_port);
	return true;
}

void SceneInjector::stop()
{
	m_buffers.clear();
	if (!m_server) {
		return;
	}
	m_server->close();
	m_server->deleteLater();
	m_server = nullptr;
}

bool SceneInjector::isLoopbackOrigin(const QByteArray &origin)
{
	const QByteArray lower = origin.trimmed().toLower();
	return lower == "http://127.0.0.1" || lower.startsWith("http://127.0.0.1:") || lower == "http://localhost" ||
	       lower.startsWith("http://localhost:") || lower == "http://[::1]" || lower.startsWith("http://[::1]:");
}

void SceneInjector::handleConnection()
{
	constexpr qsizetype kMaxRequestBytes = 1024 * 1024; // 1 MB safety cap

	while (QTcpSocket *socket = m_server->nextPendingConnection()) {
		connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
			QByteArray &buf = m_buffers[socket];
			buf.append(socket->readAll());

			if (buf.size() > kMaxRequestBytes) {
				m_buffers.remove(socket);
				sendJson(socket, 413, R"({"ok":false,"error":"Payload too large"})");
				return;
			}

			const qsizetype headerEnd = buf.indexOf("\r\n\r\n");
			if (headerEnd < 0) {
				return; // Wait for complete headers
			}

			// Parse Content-Length to ensure full body has arrived across TCP chunks
			qsizetype contentLength = 0;
			const QList<QByteArray> headerLines = buf.left(headerEnd).split('\n');
			for (qsizetype i = 1; i < headerLines.size(); ++i) {
				const QByteArray line = headerLines[i].trimmed();
				const qsizetype colon = line.indexOf(':');
				if (colon > 0 &&
				    line.left(colon).trimmed().compare("content-length", Qt::CaseInsensitive) == 0) {
					bool ok = false;
					const qsizetype parsed = line.mid(colon + 1).trimmed().toLongLong(&ok);
					if (ok && parsed > 0) {
						contentLength = parsed;
					}
					break;
				}
			}

			const qsizetype totalNeeded = headerEnd + 4 + contentLength;
			if (buf.size() < totalNeeded) {
				return; // Wait for remaining body bytes
			}

			const QByteArray raw = buf.left(totalNeeded);
			m_buffers.remove(socket);
			processHttpRequest(socket, raw);
		});
		connect(socket, &QTcpSocket::disconnected, this, [this, socket]() {
			m_buffers.remove(socket);
			socket->deleteLater();
		});
	}
}

void SceneInjector::sendJson(QTcpSocket *socket, int statusCode, const QByteArray &jsonBody,
			     const QByteArray &allowedOrigin)
{
	const char *statusText = "Bad Request";
	if (statusCode == 200)
		statusText = "OK";
	else if (statusCode == 204)
		statusText = "No Content";
	else if (statusCode == 401)
		statusText = "Unauthorized";
	else if (statusCode == 404)
		statusText = "Not Found";
	else if (statusCode == 413)
		statusText = "Payload Too Large";

	QByteArray resp;
	resp += "HTTP/1.1 " + QByteArray::number(statusCode) + " " + statusText + "\r\n";
	resp += "Content-Type: application/json; charset=utf-8\r\n";
	if (!allowedOrigin.isEmpty()) {
		resp += "Access-Control-Allow-Origin: " + allowedOrigin + "\r\n";
		resp += "Vary: Origin\r\n";
	}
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
	const qsizetype headerEnd = raw.indexOf("\r\n\r\n");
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

	// Parse Origin & x-local-token headers (case-insensitive)
	QByteArray origin;
	QByteArray providedToken;
	for (qsizetype i = 1; i < lines.size(); ++i) {
		const QByteArray line = lines[i].trimmed();
		const qsizetype colon = line.indexOf(':');
		if (colon <= 0) continue;
		const QByteArray key = line.left(colon).trimmed().toLower();
		const QByteArray val = line.mid(colon + 1).trimmed();
		if (key == "origin") {
			origin = val;
		} else if (key == "x-local-token") {
			providedToken = val;
		}
	}

	const QByteArray allowedOrigin =
		isLoopbackOrigin(origin) ? origin
					 : ((origin == "null" && path.startsWith("/native/obs/streamdeck/"))
						    ? QByteArray("*")
						    : QByteArray());

	if (method == "OPTIONS") {
		sendJson(socket, 204, {}, allowedOrigin);
		return;
	}

	// Authenticate state-changing POST endpoints: accept valid x-local-token OR verified local loopback Origin
	// (e.g., durian-engine web gallery at http://127.0.0.1:3000); external origins are always rejected with 401.
	if (method == "POST" && m_engine && !m_engine->localApiToken().isEmpty()) {
		const QByteArray expected = m_engine->localApiToken().toUtf8();
		const bool trustedLoopbackOrigin = isLoopbackOrigin(origin);
		if (providedToken != expected && !trustedLoopbackOrigin) {
			blog(LOG_WARNING, "[durian-bridge] Rejected unauthorized POST %s (missing/invalid x-local-token)",
			     path.constData());
			sendJson(socket, 401, R"({"ok":false,"error":"Unauthorized"})", allowedOrigin);
			return;
		}
	}

	if (method == "GET" && path == "/native/obs/health") {
		sendJson(socket, 200, buildHealthJson(), allowedOrigin);
		return;
	}

	if (method == "GET" && path == "/native/obs/telemetry") {
		sendJson(socket, 200, buildTelemetryJson(), allowedOrigin);
		return;
	}

	if (method == "POST" && path == "/native/obs/add-browser-source") {
		sendJson(socket, 200, handleAddBrowserSource(bodyPart), allowedOrigin);
		return;
	}

	if (method == "POST" && path == "/native/obs/switch-scene") {
		sendJson(socket, 200, handleSwitchScene(bodyPart), allowedOrigin);
		return;
	}

	if (method == "GET" && path == "/native/obs/multistream/status") {
		QJsonObject resp;
		resp["ok"] = true;
		resp["streaming"] = obs_frontend_streaming_active();
		resp["targets"] = m_multistream ? m_multistream->statusJson() : QJsonArray();
		sendJson(socket, 200, QJsonDocument(resp).toJson(QJsonDocument::Compact), allowedOrigin);
		return;
	}

	if (method == "POST" && path == "/native/obs/multistream/targets") {
		sendJson(socket, 200, handleMultistreamTargets(bodyPart), allowedOrigin);
		return;
	}

	if (method == "POST" && path == "/native/obs/multistream/start") {
		sendJson(socket, 200, handleMultistreamControl(bodyPart, true), allowedOrigin);
		return;
	}

	if (method == "POST" && path == "/native/obs/multistream/stop") {
		sendJson(socket, 200, handleMultistreamControl(bodyPart, false), allowedOrigin);
		return;
	}

	if (method == "POST" && path == "/native/obs/transparent-chat") {
		sendJson(socket, 200, handleTransparentChat(bodyPart), allowedOrigin);
		return;
	}

	if (method == "GET" && path == "/native/obs/vibe-tap") {
		const QJsonObject obj = m_vibeTap ? m_vibeTap->statusJson() : QJsonObject{{"ok", false}};
		sendJson(socket, 200, QJsonDocument(obj).toJson(QJsonDocument::Compact), allowedOrigin);
		return;
	}

	if (method == "POST" && path == "/native/obs/vibe-tap") {
		sendJson(socket, 200, handleVibeTapControl(bodyPart), allowedOrigin);
		return;
	}

	if (method == "GET" && path == "/native/obs/streamdeck/state") {
		const QJsonObject obj = m_streamDeck ? m_streamDeck->buildStateJson() : QJsonObject{{"ok", false}};
		sendJson(socket, 200, QJsonDocument(obj).toJson(QJsonDocument::Compact), allowedOrigin);
		return;
	}

	if (method == "POST" && path == "/native/obs/streamdeck/action") {
		const QJsonObject req = QJsonDocument::fromJson(bodyPart).object();
		const QJsonObject resp = m_streamDeck ? m_streamDeck->executeAction(req) : QJsonObject{{"ok", false}};
		sendJson(socket, 200, QJsonDocument(resp).toJson(QJsonDocument::Compact), allowedOrigin);
		return;
	}

	if (method == "POST" && path == "/native/obs/streamdeck/volume") {
		const QJsonObject req = QJsonDocument::fromJson(bodyPart).object();
		const QJsonObject resp = m_streamDeck ? m_streamDeck->adjustVolume(req) : QJsonObject{{"ok", false}};
		sendJson(socket, 200, QJsonDocument(resp).toJson(QJsonDocument::Compact), allowedOrigin);
		return;
	}

	sendJson(socket, 404, R"({"ok":false,"error":"Not found"})", allowedOrigin);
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
	obj["laggedFrames"] = static_cast<int>(obs_get_lagged_frames());
	obj["totalRenderedFrames"] = static_cast<int>(obs_get_total_frames());
	obj["streaming"] = obs_frontend_streaming_active();
	obj["recording"] = obs_frontend_recording_active();
	obj["replayBuffer"] = obs_frontend_replay_buffer_active();

	struct obs_video_info ovi{};
	if (obs_get_video_info(&ovi) && ovi.fps_den > 0) {
		obj["targetFps"] = static_cast<double>(ovi.fps_num) / static_cast<double>(ovi.fps_den);
	} else {
		obj["targetFps"] = 60.0;
	}

	obs_source_t *currentScene = obs_frontend_get_current_scene();
	if (currentScene) {
		obj["activeScene"] = QString::fromUtf8(obs_source_get_name(currentScene));
		obs_source_release(currentScene);
	} else {
		obj["activeScene"] = QString();
	}

	QJsonArray sceneList;
	char **names = obs_frontend_get_scene_names();
	if (names) {
		for (char **p = names; *p != nullptr; ++p) {
			sceneList.push_back(QString::fromUtf8(*p));
		}
		bfree(names);
	}
	obj["scenes"] = sceneList;
	obj["multistream"] = m_multistream ? m_multistream->statusJson() : QJsonArray();
	obj["vibeTapActive"] = m_vibeTap ? m_vibeTap->isEnabled() : false;

	return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

bool SceneInjector::injectBrowserSource(const QString &name, const QString &url, int width, int height, int fps,
					bool rerouteAudio, QString *errorOut)
{
	if (url.trimmed().isEmpty()) {
		if (errorOut) *errorOut = QStringLiteral("Missing overlay URL");
		return false;
	}

	obs_source_t *sceneSource = obs_frontend_get_current_scene();
	if (!sceneSource) {
		if (errorOut) *errorOut = QStringLiteral("No hay ninguna escena activa en Durian Studio");
		return false;
	}

	obs_scene_t *scene = obs_scene_from_source(sceneSource);
	if (!scene) {
		obs_source_release(sceneSource);
		if (errorOut) *errorOut = QStringLiteral("La fuente activa no es una escena");
		return false;
	}

	obs_data_t *settings = obs_data_create();
	obs_data_set_string(settings, "url", url.trimmed().toUtf8().constData());
	obs_data_set_int(settings, "width", width);
	obs_data_set_int(settings, "height", height);
	obs_data_set_bool(settings, "fps_custom", true);
	obs_data_set_int(settings, "fps", fps);
	obs_data_set_bool(settings, "reroute_audio", rerouteAudio);
	obs_data_set_bool(settings, "shutdown", true);

	const QString finalName = name.trimmed().isEmpty() ? QStringLiteral("Durian Overlay") : name.trimmed();
	obs_source_t *browser = obs_source_create("browser_source", finalName.toUtf8().constData(), settings, nullptr);
	obs_data_release(settings);

	if (!browser) {
		obs_source_release(sceneSource);
		if (errorOut) *errorOut = QStringLiteral("No se pudo crear browser_source");
		return false;
	}

	obs_scene_add(scene, browser);
	obs_source_release(browser);
	obs_source_release(sceneSource);
	return true;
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

	QString injectErr;
	if (!injectBrowserSource(name, url, width, height, fps, rerouteAudio, &injectErr)) {
		QJsonObject resp;
		resp["ok"] = false;
		resp["error"] = injectErr;
		return QJsonDocument(resp).toJson(QJsonDocument::Compact);
	}

	QJsonObject resp;
	resp["ok"] = true;
	resp["name"] = name;
	return QJsonDocument(resp).toJson(QJsonDocument::Compact);
}

QByteArray SceneInjector::handleSwitchScene(const QByteArray &body)
{
	const QJsonDocument doc = QJsonDocument::fromJson(body);
	if (!doc.isObject()) {
		return R"({"ok":false,"error":"Invalid JSON"})";
	}
	const QString sceneName = doc.object().value("scene").toString().trimmed();
	if (sceneName.isEmpty()) {
		return R"({"ok":false,"error":"Missing scene name"})";
	}

	obs_source_t *target = obs_get_source_by_name(sceneName.toUtf8().constData());
	if (!target) {
		return R"({"ok":false,"error":"Scene not found"})";
	}
	obs_frontend_set_current_scene(target);
	obs_source_release(target);

	QJsonObject resp;
	resp["ok"] = true;
	resp["activeScene"] = sceneName;
	return QJsonDocument(resp).toJson(QJsonDocument::Compact);
}

QByteArray SceneInjector::handleMultistreamTargets(const QByteArray &body)
{
	if (!m_multistream) {
		return R"({"ok":false,"error":"MultistreamManager unavailable"})";
	}
	const QJsonDocument doc = QJsonDocument::fromJson(body);
	if (!doc.isObject()) {
		return R"({"ok":false,"error":"Invalid JSON"})";
	}
	const QJsonObject obj = doc.object();
	if (obj.value("action").toString() == "delete") {
		const bool removed = m_multistream->removeTarget(obj.value("id").toString());
		QJsonObject resp;
		resp["ok"] = removed;
		resp["targets"] = m_multistream->statusJson();
		return QJsonDocument(resp).toJson(QJsonDocument::Compact);
	}

	QString err;
	const bool ok = m_multistream->upsertTarget(obj, &err);
	QJsonObject resp;
	resp["ok"] = ok;
	if (!ok) resp["error"] = err;
	resp["targets"] = m_multistream->statusJson();
	return QJsonDocument(resp).toJson(QJsonDocument::Compact);
}

QByteArray SceneInjector::handleMultistreamControl(const QByteArray &body, bool start)
{
	if (!m_multistream) {
		return R"({"ok":false,"error":"MultistreamManager unavailable"})";
	}
	const QJsonDocument doc = QJsonDocument::fromJson(body);
	const QString id = doc.isObject() ? doc.object().value("id").toString().trimmed() : QString();

	QJsonObject resp;
	if (start) {
		if (id.isEmpty()) {
			m_multistream->startAutoTargets();
			resp["ok"] = true;
		} else {
			QString err;
			const bool ok = m_multistream->startTarget(id, &err);
			resp["ok"] = ok;
			if (!ok) resp["error"] = err;
		}
	} else {
		if (id.isEmpty()) {
			m_multistream->stopAllTargets();
		} else {
			m_multistream->stopTarget(id);
		}
		resp["ok"] = true;
	}
	resp["targets"] = m_multistream->statusJson();
	return QJsonDocument(resp).toJson(QJsonDocument::Compact);
}

QByteArray SceneInjector::handleTransparentChat(const QByteArray &body)
{
	if (!m_docks) {
		return R"({"ok":false,"error":"DockManager unavailable"})";
	}
	const QJsonDocument doc = QJsonDocument::fromJson(body);
	const QString action = doc.isObject() ? doc.object().value("action").toString("toggle") : QStringLiteral("toggle");
	if (action == "open") {
		m_docks->setTransparentChatOpen(true);
	} else if (action == "close") {
		m_docks->setTransparentChatOpen(false);
	} else {
		m_docks->toggleTransparentChat();
	}
	return R"({"ok":true})";
}

QByteArray SceneInjector::handleVibeTapControl(const QByteArray &body)
{
	if (!m_vibeTap) {
		return R"({"ok":false,"error":"VibeFrameTap unavailable"})";
	}
	const QJsonDocument doc = QJsonDocument::fromJson(body);
	const bool enabled = doc.isObject() && doc.object().value("enabled").toBool(false);
	m_vibeTap->setEnabled(enabled);
	return QJsonDocument(m_vibeTap->statusJson()).toJson(QJsonDocument::Compact);
}

} // namespace durian
