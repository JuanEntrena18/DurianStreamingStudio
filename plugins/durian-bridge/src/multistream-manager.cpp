/******************************************************************************
    Durian Streaming Studio — Native Multistream RTMP Manager (Shared Encoder)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "multistream-manager.hpp"
#include "vertical-canvas.hpp"

#include <obs-frontend-api.h>

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QMetaObject>
#include <QStandardPaths>
#include <QTimer>
#include <QUuid>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dpapi.h>
#endif

namespace durian {

namespace {
constexpr const char *kDpapiPrefix = "dpapi:";
} // namespace

QString MultistreamManager::protectKeyForStorage(const QString &plainKey)
{
	if (plainKey.isEmpty()) {
		return {};
	}
#ifdef _WIN32
	const QByteArray utf8 = plainKey.toUtf8();
	DATA_BLOB inBlob{};
	inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(utf8.constData()));
	inBlob.cbData = static_cast<DWORD>(utf8.size());

	DATA_BLOB outBlob{};
	if (CryptProtectData(&inBlob, L"DurianMultistreamKey", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
			     &outBlob)) {
		const QByteArray encrypted(reinterpret_cast<const char *>(outBlob.pbData),
					   static_cast<qsizetype>(outBlob.cbData));
		LocalFree(outBlob.pbData);
		return QString::fromLatin1(kDpapiPrefix) + QString::fromLatin1(encrypted.toBase64());
	}
#endif
	return plainKey;
}

QString MultistreamManager::unprotectKeyFromStorage(const QString &storedKey, bool *wasPlaintextOut)
{
	if (wasPlaintextOut) {
		*wasPlaintextOut = false;
	}
	if (storedKey.isEmpty()) {
		return {};
	}
	const QString prefix = QString::fromLatin1(kDpapiPrefix);
	if (!storedKey.startsWith(prefix)) {
		if (wasPlaintextOut) {
			*wasPlaintextOut = true;
		}
		return storedKey;
	}
#ifdef _WIN32
	const QByteArray encrypted = QByteArray::fromBase64(storedKey.mid(prefix.size()).toLatin1());
	if (encrypted.isEmpty()) {
		return {};
	}
	DATA_BLOB inBlob{};
	inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(encrypted.constData()));
	inBlob.cbData = static_cast<DWORD>(encrypted.size());

	DATA_BLOB outBlob{};
	if (CryptUnprotectData(&inBlob, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
		const QString plain = QString::fromUtf8(reinterpret_cast<const char *>(outBlob.pbData),
							static_cast<qsizetype>(outBlob.cbData));
		SecureZeroMemory(outBlob.pbData, outBlob.cbData);
		LocalFree(outBlob.pbData);
		return plain;
	}
	blog(LOG_WARNING, "[durian-bridge] Failed to decrypt DPAPI multistream key; key will need to be re-entered.");
	return {};
#else
	return storedKey.mid(prefix.size());
#endif
}

MultistreamManager::MultistreamManager(QObject *parent) : QObject(parent)
{
	m_verticalCanvas = new VerticalCanvasManager(this);
	loadConfig();
}

MultistreamManager::~MultistreamManager()
{
	stopAllTargets();
	if (m_verticalCanvas) {
		m_verticalCanvas->shutdown();
	}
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
	bool migratedPlaintextKeys = false;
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
		bool wasPlain = false;
		t.key = unprotectKeyFromStorage(o.value("key").toString(), &wasPlain);
		if (wasPlain && !t.key.isEmpty()) {
			migratedPlaintextKeys = true;
		}
		t.autoStart = o.value("autoStart").toBool(true);
		t.vertical = o.value("vertical").toBool(false);
		if (!t.id.isEmpty() && !t.server.isEmpty()) {
			m_targets.push_back(t);
		}
	}
	if (migratedPlaintextKeys) {
		blog(LOG_INFO, "[durian-bridge] Migrating plaintext multistream keys to DPAPI encrypted storage.");
		saveConfig();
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
		o["key"] = protectKeyForStorage(t.key);
		o["autoStart"] = t.autoStart;
		o["vertical"] = t.vertical;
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

MultistreamTarget *MultistreamManager::findTargetByOutput(obs_output_t *output)
{
	if (!output) return nullptr;
	for (MultistreamTarget &t : m_targets) {
		if (t.output == output) {
			return &t;
		}
	}
	return nullptr;
}

void MultistreamManager::disconnectOutputSignals(obs_output_t *output)
{
	if (!output) return;
	signal_handler_t *sh = obs_output_get_signal_handler(output);
	if (!sh) return;
	signal_handler_disconnect(sh, "starting", &MultistreamManager::onOutputStarting, this);
	signal_handler_disconnect(sh, "start", &MultistreamManager::onOutputStart, this);
	signal_handler_disconnect(sh, "stop", &MultistreamManager::onOutputStop, this);
	signal_handler_disconnect(sh, "reconnect", &MultistreamManager::onOutputReconnect, this);
	signal_handler_disconnect(sh, "reconnect_success", &MultistreamManager::onOutputReconnectSuccess, this);
}

void MultistreamManager::releaseTargetHandles(MultistreamTarget &target)
{
	if (target.output) {
		disconnectOutputSignals(target.output);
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
	if (target.usingVerticalEncoder) {
		target.usingVerticalEncoder = false;
		if (m_verticalCanvas) {
			m_verticalCanvas->releaseEncoderRef();
		}
	}
	target.starting = false;
	target.active = false;
	target.reconnecting = false;
}

void MultistreamManager::onOutputStarting(void *data, calldata_t *cd)
{
	auto *self = static_cast<MultistreamManager *>(data);
	auto *out = static_cast<obs_output_t *>(calldata_ptr(cd, "output"));
	if (!self || !out) return;
	QMetaObject::invokeMethod(
		self,
		[self, out]() {
			if (auto *t = self->findTargetByOutput(out)) {
				t->starting = true;
				t->active = false;
				t->reconnecting = false;
				emit self->targetsChanged();
			}
		},
		Qt::QueuedConnection);
}

void MultistreamManager::onOutputStart(void *data, calldata_t *cd)
{
	auto *self = static_cast<MultistreamManager *>(data);
	auto *out = static_cast<obs_output_t *>(calldata_ptr(cd, "output"));
	if (!self || !out) return;
	QMetaObject::invokeMethod(
		self,
		[self, out]() {
			if (auto *t = self->findTargetByOutput(out)) {
				t->starting = false;
				t->active = true;
				t->reconnecting = false;
				t->lastError.clear();
				blog(LOG_INFO, "[durian-bridge] Multistream '%s' connected and LIVE.",
				     qPrintable(t->name));
				emit self->targetsChanged();
			}
		},
		Qt::QueuedConnection);
}

void MultistreamManager::onOutputStop(void *data, calldata_t *cd)
{
	auto *self = static_cast<MultistreamManager *>(data);
	auto *out = static_cast<obs_output_t *>(calldata_ptr(cd, "output"));
	const int code = static_cast<int>(calldata_int(cd, "code"));
	const char *lastErr = out ? obs_output_get_last_error(out) : nullptr;
	const QString errStr = (lastErr && *lastErr) ? QString::fromUtf8(lastErr) : QString();
	if (!self || !out) return;
	QMetaObject::invokeMethod(
		self, [self, out, code, errStr]() { self->handleOutputStoppedOnMainThread(out, code, errStr); },
		Qt::QueuedConnection);
}

void MultistreamManager::onOutputReconnect(void *data, calldata_t *cd)
{
	auto *self = static_cast<MultistreamManager *>(data);
	auto *out = static_cast<obs_output_t *>(calldata_ptr(cd, "output"));
	if (!self || !out) return;
	QMetaObject::invokeMethod(
		self,
		[self, out]() {
			if (auto *t = self->findTargetByOutput(out)) {
				t->reconnecting = true;
				emit self->targetsChanged();
			}
		},
		Qt::QueuedConnection);
}

void MultistreamManager::onOutputReconnectSuccess(void *data, calldata_t *cd)
{
	auto *self = static_cast<MultistreamManager *>(data);
	auto *out = static_cast<obs_output_t *>(calldata_ptr(cd, "output"));
	if (!self || !out) return;
	QMetaObject::invokeMethod(
		self,
		[self, out]() {
			if (auto *t = self->findTargetByOutput(out)) {
				t->reconnecting = false;
				t->active = true;
				t->lastError.clear();
				emit self->targetsChanged();
			}
		},
		Qt::QueuedConnection);
}

void MultistreamManager::handleOutputStoppedOnMainThread(obs_output_t *output, int code, const QString &errMsg)
{
	MultistreamTarget *t = findTargetByOutput(output);
	if (!t) return;

	if (code != OBS_OUTPUT_SUCCESS) {
		if (!errMsg.isEmpty()) {
			t->lastError = errMsg;
		} else if (code == OBS_OUTPUT_INVALID_STREAM || code == OBS_OUTPUT_BAD_PATH) {
			t->lastError = QStringLiteral("URL RTMP o Stream Key rechazada por el servidor");
		} else if (code == OBS_OUTPUT_CONNECT_FAILED) {
			t->lastError = QStringLiteral("No se pudo conectar al servidor RTMP");
		} else if (code == OBS_OUTPUT_DISCONNECTED) {
			t->lastError = QStringLiteral("Conexión RTMP interrumpida");
		} else {
			t->lastError = QStringLiteral("Emisión RTMP detenida (código %1)").arg(code);
		}
		blog(LOG_WARNING, "[durian-bridge] Multistream '%s' stopped (code=%d): %s", qPrintable(t->name), code,
		     qPrintable(t->lastError));
	}

	releaseTargetHandles(*t);
	emit targetsChanged();
}

QJsonArray MultistreamManager::statusJson()
{
	QJsonArray arr;
	for (MultistreamTarget &t : m_targets) {
		const bool isLive = t.output && (t.active || obs_output_active(t.output));
		const bool isStarting = t.output && t.starting && !isLive;
		const bool reconnecting = t.output && (t.reconnecting || obs_output_reconnecting(t.output));

		const int dropped = t.output ? obs_output_get_frames_dropped(t.output) : 0;
		const qint64 bytes = t.output ? static_cast<qint64>(obs_output_get_total_bytes(t.output)) : 0;

		QJsonObject o;
		o["id"] = t.id;
		o["name"] = t.name;
		o["platform"] = t.platform;
		o["server"] = t.server;
		o["hasKey"] = !t.key.isEmpty();
		o["autoStart"] = t.autoStart;
		o["vertical"] = t.vertical;
		o["starting"] = isStarting;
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
	const bool vertical = obj.value("vertical").toBool(false);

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
		existing->vertical = vertical;
	} else {
		MultistreamTarget t;
		t.id = id;
		t.name = name.isEmpty() ? QStringLiteral("YouTube Live RTMP") : name;
		t.platform = platform;
		t.server = server;
		t.key = key;
		t.autoStart = autoStart;
		t.vertical = vertical;
		m_targets.push_back(t);
	}

	saveConfig();
	emit targetsChanged();
	return true;
}

bool MultistreamManager::removeTarget(const QString &id)
{
	for (int i = 0; i < m_targets.size(); ++i) {
		if (m_targets[i].id == id) {
			releaseTargetHandles(m_targets[i]);
			m_targets.removeAt(i);
			saveConfig();
			emit targetsChanged();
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

	releaseTargetHandles(*t);

	obs_encoder_t *vEnc = nullptr;
	obs_encoder_t *aEnc = nullptr;
	obs_output_t *mainOut = nullptr;

	if (t->vertical) {
		QString vErr;
		if (!m_verticalCanvas || !m_verticalCanvas->acquireEncoders(&vEnc, &aEnc, &vErr)) {
			t->lastError = vErr.isEmpty() ? QStringLiteral("No se pudo iniciar el lienzo vertical 9:16") : vErr;
			if (errorOut) *errorOut = t->lastError;
			return false;
		}
		t->usingVerticalEncoder = true;
	} else {
		// Share the active primary streaming output's GPU video & audio encoders (0% extra GPU load!)
		mainOut = obs_frontend_get_streaming_output();
		if (!mainOut || !obs_output_active(mainOut)) {
			if (mainOut) obs_output_release(mainOut);
			t->lastError =
				"Inicia primero la transmisión principal en Durian Studio para compartir el encoder GPU";
			if (errorOut) *errorOut = t->lastError;
			return false;
		}

		vEnc = obs_output_get_video_encoder(mainOut);
		aEnc = obs_output_get_audio_encoder(mainOut, 0);
		if (!vEnc || !aEnc) {
			obs_output_release(mainOut);
			t->lastError = "No se pudieron obtener los codificadores de vídeo/audio activos";
			if (errorOut) *errorOut = t->lastError;
			return false;
		}
	}

	obs_data_t *svcSettings = obs_data_create();
	obs_data_set_string(svcSettings, "server", t->server.toUtf8().constData());
	obs_data_set_string(svcSettings, "key", t->key.toUtf8().constData());

	const QString svcName = QStringLiteral("durian_ms_svc_%1").arg(t->id);
	t->service = obs_service_create("rtmp_custom", svcName.toUtf8().constData(), svcSettings, nullptr);
	obs_data_release(svcSettings);

	if (!t->service) {
		if (mainOut) obs_output_release(mainOut);
		releaseTargetHandles(*t);
		t->lastError = "No se pudo crear el servicio rtmp_custom";
		if (errorOut) *errorOut = t->lastError;
		return false;
	}

	const QString outName = QStringLiteral("durian_ms_out_%1").arg(t->id);
	t->output = obs_output_create("rtmp_output", outName.toUtf8().constData(), nullptr, nullptr);
	if (!t->output) {
		releaseTargetHandles(*t);
		if (mainOut) obs_output_release(mainOut);
		t->lastError = "No se pudo crear rtmp_output";
		if (errorOut) *errorOut = t->lastError;
		return false;
	}

	obs_output_set_service(t->output, t->service);
	obs_output_set_video_encoder(t->output, vEnc);
	obs_output_set_audio_encoder(t->output, aEnc, 0);
	if (mainOut) obs_output_release(mainOut);

	if (signal_handler_t *sh = obs_output_get_signal_handler(t->output)) {
		signal_handler_connect(sh, "starting", &MultistreamManager::onOutputStarting, this);
		signal_handler_connect(sh, "start", &MultistreamManager::onOutputStart, this);
		signal_handler_connect(sh, "stop", &MultistreamManager::onOutputStop, this);
		signal_handler_connect(sh, "reconnect", &MultistreamManager::onOutputReconnect, this);
		signal_handler_connect(sh, "reconnect_success", &MultistreamManager::onOutputReconnectSuccess, this);
	}

	t->starting = true;
	t->active = false;
	t->reconnecting = false;
	t->lastError.clear();

	if (!obs_output_start(t->output)) {
		const char *err = obs_output_get_last_error(t->output);
		t->lastError = (err && *err) ? QString::fromUtf8(err) : QStringLiteral("Fallo al iniciar salida RTMP secundaria");
		releaseTargetHandles(*t);
		if (errorOut) *errorOut = t->lastError;
		emit targetsChanged();
		return false;
	}

	blog(LOG_INFO, "[durian-bridge] Multistream RTMP starting (shared GPU encoder): %s -> %s",
	     qPrintable(t->name), qPrintable(t->server));
	emit targetsChanged();
	return true;
}

void MultistreamManager::stopTarget(const QString &id)
{
	if (MultistreamTarget *t = findTarget(id)) {
		releaseTargetHandles(*t);
		blog(LOG_INFO, "[durian-bridge] Multistream RTMP stopped: %s", qPrintable(t->name));
		emit targetsChanged();
	}
}

QString MultistreamManager::startAllTargets()
{
	QString firstErr;
	int started = 0;
	for (MultistreamTarget &t : m_targets) {
		if (t.output && (t.active || t.starting || obs_output_active(t.output))) {
			continue;
		}
		QString err;
		if (startTarget(t.id, &err)) {
			++started;
		} else {
			blog(LOG_WARNING, "[durian-bridge] Multistream '%s' start failed: %s",
			     qPrintable(t.name), qPrintable(err));
			if (firstErr.isEmpty()) {
				firstErr = err;
			}
		}
	}
	return started > 0 ? QString() : firstErr;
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
	emit targetsChanged();
}

} // namespace durian
