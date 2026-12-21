/******************************************************************************
    Durian Streaming Studio — Native Multistream RTMP Manager (Shared Encoder)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "multistream-manager.hpp"

#include <obs-frontend-api.h>

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QTimer>
#include <QUuid>

namespace durian {

MultistreamManager::MultistreamManager(QObject *parent) : QObject(parent)
{
	loadConfig();
}

MultistreamManager::~MultistreamManager()
{
	stopAllTargets();
}

QString MultistreamManager::configFilePath() const
{
	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	const QString dirPath = QDir(appDataRoot).filePath("../DurianStreamingStudio");
	QDir().mkpath(dirPath);
	return QDir(dirPath).filePath("multistream.json");
}

void MultistreamManager::loadConfig()
{
	QFile f(configFilePath());
	if (!f.open(QIODevice::ReadOnly)) {
		return;
	}
	const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
	if (!doc.isArray()) {
		return;
	}
	m_targets.clear();
	for (const QJsonValue &v : doc.array()) {
		if (!v.isObject()) {
			continue;
		}
		const QJsonObject o = v.toObject();
		MultistreamTarget t;
		t.id = o.value("id").toString();
		t.name = o.value("name").toString("Destino RTMP");
		t.platform = o.value("platform").toString("youtube");
		t.server = o.value("server").toString();
		t.key = o.value("key").toString();
		t.autoStart = o.value("autoStart").toBool(true);
		if (!t.id.isEmpty() && !t.server.isEmpty()) {
			m_targets.push_back(t);
		}
	}
}

void MultistreamManager::saveConfig() const
{
	QJsonArray arr;
	for (const MultistreamTarget &t : m_targets) {
		QJsonObject o;
		o["id"] = t.id;
		o["name"] = t.name;
		o["platform"] = t.platform;
		o["server"] = t.server;
		o["key"] = t.key;
		o["autoStart"] = t.autoStart;
		arr.push_back(o);
	}
	QFile f(configFilePath());
	if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
	}
}

MultistreamTarget *MultistreamManager::findTarget(const QString &id)
{
	for (MultistreamTarget &t : m_targets) {
		if (t.id == id) {
			return &t;
		}
	}
	return nullptr;
}

void MultistreamManager::releaseTargetHandles(MultistreamTarget &target)
{
	if (target.output) {
		if (obs_output_active(target.output)) {
			obs_output_stop(target.output);
		}
		obs_output_release(target.output);
		target.output = nullptr;
	}
	if (target.service) {
		obs_service_release(target.service);
		target.service = nullptr;
	}
	target.active = false;
}

QJsonArray MultistreamManager::statusJson()
{
	QJsonArray arr;
	for (MultistreamTarget &t : m_targets) {
		bool isLive = t.output && obs_output_active(t.output);
		const bool reconnecting = t.output && obs_output_reconnecting(t.output);

		// Capture asynchronous RTMP connection errors (invalid key, rejected handshake, dropped server)
		if (t.output && t.active && !isLive && !reconnecting) {
			const char *err = obs_output_get_last_error(t.output);
			t.lastError = (err && *err)
					      ? QString::fromUtf8(err)
					      : QStringLiteral("Conexión RTMP cerrada (verifica la URL y la Stream Key)");
			blog(LOG_WARNING, "[durian-bridge] Multistream '%s' stopped unexpectedly: %s",
			     qPrintable(t.name), qPrintable(t.lastError));
			releaseTargetHandles(t);
			isLive = false;
		}

		const int dropped = t.output ? obs_output_get_frames_dropped(t.output) : 0;
		const qint64 bytes = t.output ? static_cast<qint64>(obs_output_get_total_bytes(t.output)) : 0;

		QJsonObject o;
		o["id"] = t.id;
		o["name"] = t.name;
		o["platform"] = t.platform;
		o["server"] = t.server;
		o["hasKey"] = !t.key.isEmpty();
		o["autoStart"] = t.autoStart;
		o["active"] = isLive;
		o["reconnecting"] = reconnecting;
		o["droppedFrames"] = dropped;
		o["totalBytes"] = bytes;
		o["lastError"] = t.lastError;
		arr.push_back(o);
	}
	return arr;
}

bool MultistreamManager::upsertTarget(const QJsonObject &obj, QString *errorOut)
{
	QString id = obj.value("id").toString().trimmed();
	const QString name = obj.value("name").toString().trimmed();
	const QString platform = obj.value("platform").toString("youtube").trimmed().toLower();
	const QString server = obj.value("server").toString().trimmed();
	const QString key = obj.value("key").toString().trimmed();
	const bool autoStart = obj.value("autoStart").toBool(true);

	if (server.isEmpty()) {
		if (errorOut) *errorOut = "Falta la URL del servidor RTMP (ej. rtmp://a.rtmp.youtube.com/live2)";
		return false;
	}

	if (id.isEmpty()) {
		id = QUuid::createUuid().toString(QUuid::WithoutBraces);
	}

	if (MultistreamTarget *existing = findTarget(id)) {
		existing->name = name.isEmpty() ? existing->name : name;
		existing->platform = platform;
		existing->server = server;
		if (!key.isEmpty()) {
			existing->key = key;
		}
		existing->autoStart = autoStart;
	} else {
		MultistreamTarget t;
		t.id = id;
		t.name = name.isEmpty() ? QStringLiteral("YouTube Live RTMP") : name;
		t.platform = platform;
		t.server = server;
		t.key = key;
		t.autoStart = autoStart;
		m_targets.push_back(t);
	}

	saveConfig();
	return true;
}

bool MultistreamManager::removeTarget(const QString &id)
{
	for (int i = 0; i < m_targets.size(); ++i) {
		if (m_targets[i].id == id) {
			releaseTargetHandles(m_targets[i]);
			m_targets.removeAt(i);
			saveConfig();
			return true;
		}
	}
	return false;
}

bool MultistreamManager::startTarget(const QString &id, QString *errorOut)
{
	MultistreamTarget *t = findTarget(id);
	if (!t) {
		if (errorOut) *errorOut = "Destino RTMP no encontrado";
		return false;
	}

	if (t->output && obs_output_active(t->output)) {
		return true;
	}

	if (t->server.isEmpty() || t->key.isEmpty()) {
		t->lastError = "Configura la URL RTMP y la clave de emisión (Stream Key)";
		if (errorOut) *errorOut = t->lastError;
		return false;
	}

	// Share the active primary streaming output's GPU video & audio encoders (0% extra GPU load!)
	obs_output_t *mainOut = obs_frontend_get_streaming_output();
	if (!mainOut || !obs_output_active(mainOut)) {
		if (mainOut) obs_output_release(mainOut);
		t->lastError = "Inicia primero la transmisión principal en Durian Studio para compartir el encoder GPU";
		if (errorOut) *errorOut = t->lastError;
		return false;
	}

	obs_encoder_t *vEnc = obs_output_get_video_encoder(mainOut);
	obs_encoder_t *aEnc = obs_output_get_audio_encoder(mainOut, 0);
	if (!vEnc || !aEnc) {
		obs_output_release(mainOut);
		t->lastError = "No se pudieron obtener los codificadores de vídeo/audio activos";
		if (errorOut) *errorOut = t->lastError;
		return false;
	}

	releaseTargetHandles(*t);

	obs_data_t *svcSettings = obs_data_create();
	obs_data_set_string(svcSettings, "server", t->server.toUtf8().constData());
	obs_data_set_string(svcSettings, "key", t->key.toUtf8().constData());

	const QString svcName = QStringLiteral("durian_ms_svc_%1").arg(t->id);
	t->service = obs_service_create("rtmp_custom", svcName.toUtf8().constData(), svcSettings, nullptr);
	obs_data_release(svcSettings);

	if (!t->service) {
		obs_output_release(mainOut);
		t->lastError = "No se pudo crear el servicio rtmp_custom";
		if (errorOut) *errorOut = t->lastError;
		return false;
	}

	const QString outName = QStringLiteral("durian_ms_out_%1").arg(t->id);
	t->output = obs_output_create("rtmp_output", outName.toUtf8().constData(), nullptr, nullptr);
	if (!t->output) {
		releaseTargetHandles(*t);
		obs_output_release(mainOut);
		t->lastError = "No se pudo crear rtmp_output";
		if (errorOut) *errorOut = t->lastError;
		return false;
	}

	obs_output_set_service(t->output, t->service);
	obs_output_set_video_encoder(t->output, vEnc);
	obs_output_set_audio_encoder(t->output, aEnc, 0);
	obs_output_release(mainOut);

	if (!obs_output_start(t->output)) {
		const char *err = obs_output_get_last_error(t->output);
		t->lastError = err ? QString::fromUtf8(err) : QStringLiteral("Fallo al iniciar salida RTMP secundaria");
		releaseTargetHandles(*t);
		if (errorOut) *errorOut = t->lastError;
		return false;
	}

	t->active = true;
	t->lastError.clear();
	blog(LOG_INFO, "[durian-bridge] Multistream RTMP started (shared GPU encoder): %s -> %s",
	     qPrintable(t->name), qPrintable(t->server));
	return true;
}

void MultistreamManager::stopTarget(const QString &id)
{
	if (MultistreamTarget *t = findTarget(id)) {
		releaseTargetHandles(*t);
		blog(LOG_INFO, "[durian-bridge] Multistream RTMP stopped: %s", qPrintable(t->name));
	}
}

void MultistreamManager::startAllTargets()
{
	for (MultistreamTarget &t : m_targets) {
		if (!t.server.isEmpty() && !t.key.isEmpty() && !(t.output && obs_output_active(t.output))) {
			QString err;
			if (!startTarget(t.id, &err)) {
				blog(LOG_WARNING, "[durian-bridge] Multistream '%s' start failed: %s",
				     qPrintable(t.name), qPrintable(err));
			}
		}
	}
}

void MultistreamManager::startAutoTargets()
{
	// Delay 600ms so OBS's primary GPU encoder is fully active before attaching secondary outputs
	QTimer::singleShot(600, this, [this]() {
		for (MultistreamTarget &t : m_targets) {
			if (t.autoStart && !t.server.isEmpty() && !t.key.isEmpty()) {
				QString err;
				if (!startTarget(t.id, &err)) {
					blog(LOG_WARNING, "[durian-bridge] Auto-start multistream '%s' failed: %s",
					     qPrintable(t.name), qPrintable(err));
				}
			}
		}
	});
}

void MultistreamManager::stopAllTargets()
{
	for (MultistreamTarget &t : m_targets) {
		releaseTargetHandles(t);
	}
}

} // namespace durian
