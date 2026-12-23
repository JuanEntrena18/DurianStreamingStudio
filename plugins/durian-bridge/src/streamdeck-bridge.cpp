/******************************************************************************
    Durian Streaming Studio — Native Elgato Stream Deck Bridge & Audio Meters
    Live obs_volmeter_t peak/magnitude telemetry, 1-click .sdPlugin installer,
    auto-generated .streamDeckProfile importer & obs-websocket quick setup
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "streamdeck-bridge.hpp"
#include "audio-ducking.hpp"
#include "dock-manager.hpp"
#include "durian-config.hpp"
#include "engine-manager.hpp"
#include "multistream-manager.hpp"

#include <obs-frontend-api.h>

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMetaObject>
#include <QPixmap>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace durian {

namespace {

constexpr const char *kPluginUuid = "com.cyberhautecouture.durian";

QString findPrimaryAudioName(bool wantMic)
{
	struct Probe {
		bool wantMic;
		QString found;
	} probe{wantMic, {}};

	obs_enum_sources(
		[](void *param, obs_source_t *src) -> bool {
			auto *p = static_cast<Probe *>(param);
			if (!src || !p->found.isEmpty()) return false;
			if ((obs_source_get_output_flags(src) & OBS_SOURCE_AUDIO) == 0) return true;
			const char *id = obs_source_get_unversioned_id(src);
			const QString name = QString::fromUtf8(obs_source_get_name(src));
			const QString low = name.toLower();
			if (p->wantMic) {
				if ((id && std::string(id).find("input") != std::string::npos) ||
				    low.contains("mic") || low.contains("aux")) {
					p->found = name;
					return false;
				}
			} else {
				if ((id && std::string(id).find("output") != std::string::npos) ||
				    low.contains("desktop") || low.contains("escritorio")) {
					p->found = name;
					return false;
				}
			}
			return true;
		},
		&probe);
	return probe.found;
}

} // namespace

StreamDeckBridge::StreamDeckBridge(EngineManager *engine, MultistreamManager *multistream, DockManager *docks,
				   QObject *parent)
	: QObject(parent),
	  m_engine(engine),
	  m_multistream(multistream),
	  m_docks(docks)
{
}

StreamDeckBridge::~StreamDeckBridge()
{
	stopMeters();
}

void StreamDeckBridge::onVolmeterUpdated(void *param, const float magnitude[MAX_AUDIO_CHANNELS],
					 const float peak[MAX_AUDIO_CHANNELS], const float[MAX_AUDIO_CHANNELS])
{
	auto *entry = static_cast<MeterEntry *>(param);
	if (!entry) return;

	float maxPeak = -60.0f;
	float maxMag = -60.0f;
	for (int ch = 0; ch < 2; ++ch) {
		if (std::isfinite(peak[ch])) maxPeak = std::max(maxPeak, peak[ch]);
		if (std::isfinite(magnitude[ch])) maxMag = std::max(maxMag, magnitude[ch]);
	}
	entry->peakDb = std::clamp(maxPeak, -60.0f, 0.0f);
	entry->magDb = std::clamp(maxMag, -60.0f, 0.0f);
}

void StreamDeckBridge::clearMetersLocked()
{
	for (MeterEntry *e : m_meters) {
		if (!e) continue;
		if (e->volmeter) {
			obs_volmeter_remove_callback(e->volmeter, &StreamDeckBridge::onVolmeterUpdated, e);
			obs_volmeter_detach_source(e->volmeter);
			obs_volmeter_destroy(e->volmeter);
		}
		if (e->source) {
			obs_source_release(e->source);
		}
		delete e;
	}
	m_meters.clear();
}

void StreamDeckBridge::startMeters()
{
	refreshAudioSources();
}

void StreamDeckBridge::stopMeters()
{
	QMutexLocker lock(&m_mutex);
	clearMetersLocked();
}

void StreamDeckBridge::refreshAudioSources()
{
	QVector<obs_source_t *> audioSources;
	obs_enum_sources(
		[](void *param, obs_source_t *src) -> bool {
			if (!src) return true;
			const uint32_t flags = obs_source_get_output_flags(src);
			if ((flags & OBS_SOURCE_AUDIO) == 0) return true;
			if (obs_source_get_type(src) != OBS_SOURCE_TYPE_INPUT) return true;
			auto *vec = static_cast<QVector<obs_source_t *> *>(param);
			vec->push_back(obs_source_get_ref(src));
			return true;
		},
		&audioSources);

	QMutexLocker lock(&m_mutex);
	clearMetersLocked();

	for (obs_source_t *src : audioSources) {
		if (!src) continue;
		auto *entry = new MeterEntry();
		entry->name = QString::fromUtf8(obs_source_get_name(src));
		entry->source = src; // takes ownership of ref
		entry->volmeter = obs_volmeter_create(OBS_FADER_LOG);
		if (entry->volmeter) {
			obs_volmeter_add_callback(entry->volmeter, &StreamDeckBridge::onVolmeterUpdated, entry);
			obs_volmeter_attach_source(entry->volmeter, src);
		}
		m_meters.push_back(entry);
	}
}

QVector<AudioMeterSnapshot> StreamDeckBridge::audioSnapshots() const
{
	QMutexLocker lock(&m_mutex);
	QVector<AudioMeterSnapshot> out;
	out.reserve(m_meters.size());
	for (const MeterEntry *e : m_meters) {
		if (!e || !e->source) continue;
		AudioMeterSnapshot s;
		s.name = e->name;
		s.muted = obs_source_muted(e->source);
		const float mul = obs_source_get_volume(e->source);
		s.volumePct = std::clamp(static_cast<int>(std::lround(std::cbrt(std::max(0.0f, mul)) * 100.0f)), 0, 100);
		s.peakDb = s.muted ? -60.0f : e->peakDb;
		s.magDb = s.muted ? -60.0f : e->magDb;
		out.push_back(std::move(s));
	}
	return out;
}

QJsonObject StreamDeckBridge::buildStateJson() const
{
	QJsonObject root;
	root["ok"] = true;
	root["streaming"] = obs_frontend_streaming_active();
	root["recording"] = obs_frontend_recording_active();
	root["replayBuffer"] = obs_frontend_replay_buffer_active();

	if (obs_source_t *cur = obs_frontend_get_current_scene()) {
		root["activeScene"] = QString::fromUtf8(obs_source_get_name(cur));
		obs_source_release(cur);
	}

	QJsonArray scenes;
	if (char **names = obs_frontend_get_scene_names()) {
		for (char **p = names; *p != nullptr; ++p) {
			scenes.push_back(QString::fromUtf8(*p));
		}
		bfree(names);
	}
	root["scenes"] = scenes;

	const QString desktopName = findPrimaryAudioName(false);
	root["audioDucking"] = audio_ducking::isEnabled(desktopName);
	root["multistream"] = m_multistream ? m_multistream->statusJson() : QJsonArray();

	QJsonArray audioArr;
	for (const AudioMeterSnapshot &s : audioSnapshots()) {
		QJsonObject o;
		o["name"] = s.name;
		o["muted"] = s.muted;
		o["volumePct"] = s.volumePct;
		o["peakDb"] = static_cast<double>(s.peakDb);
		o["magDb"] = static_cast<double>(s.magDb);
		audioArr.push_back(o);
	}
	root["audioSources"] = audioArr;
	return root;
}

QJsonObject StreamDeckBridge::executeAction(const QJsonObject &req)
{
	const QString action = req.value("action").toString().trimmed();
	if (action.isEmpty()) {
		return QJsonObject{{"ok", false}, {"error", "Missing action"}};
	}

	if (action == "toggle_stream") {
		if (obs_frontend_streaming_active()) obs_frontend_streaming_stop();
		else obs_frontend_streaming_start();
		return QJsonObject{{"ok", true}, {"streaming", obs_frontend_streaming_active()}};
	}
	if (action == "toggle_record") {
		if (obs_frontend_recording_active()) obs_frontend_recording_stop();
		else obs_frontend_recording_start();
		return QJsonObject{{"ok", true}, {"recording", obs_frontend_recording_active()}};
	}
	if (action == "save_replay") {
		if (obs_frontend_replay_buffer_active()) {
			obs_frontend_replay_buffer_save();
			return QJsonObject{{"ok", true}};
		}
		return QJsonObject{{"ok", false}, {"error", "Replay Buffer inactivo"}};
	}
	if (action == "switch_scene") {
		const QString sceneName = req.value("scene").toString();
		obs_source_t *s = obs_get_source_by_name(sceneName.toUtf8().constData());
		if (!s) return QJsonObject{{"ok", false}, {"error", "Escena no encontrada"}};
		obs_frontend_set_current_scene(s);
		obs_source_release(s);
		return QJsonObject{{"ok", true}, {"scene", sceneName}};
	}
	if (action == "toggle_ducking") {
		const QString desk = findPrimaryAudioName(false);
		const QString mic = findPrimaryAudioName(true);
		const bool next = !audio_ducking::isEnabled(desk);
		QString err;
		const bool ok = audio_ducking::setEnabled(desk, mic, next, audio_ducking::currentPreset(desk), &err);
		return QJsonObject{{"ok", ok}, {"audioDucking", next}, {"error", err}};
	}
	if (action == "toggle_chat") {
		if (m_docks) {
			QMetaObject::invokeMethod(m_docks, [d = m_docks]() { d->toggleTransparentChat(); },
						  Qt::QueuedConnection);
		}
		return QJsonObject{{"ok", true}};
	}
	if (action == "toggle_screendraw") {
		if (m_docks) {
			QMetaObject::invokeMethod(m_docks, [d = m_docks]() { d->toggleScreenDraw(); },
						  Qt::QueuedConnection);
		}
		return QJsonObject{{"ok", true}};
	}
	if (action == "clear_screendraw") {
		if (m_docks) {
			QMetaObject::invokeMethod(m_docks, [d = m_docks]() { d->clearScreenDraw(); },
						  Qt::QueuedConnection);
		}
		return QJsonObject{{"ok", true}};
	}
	if (action == "multistream_start_all") {
		if (m_multistream) m_multistream->startAllTargets();
		return QJsonObject{{"ok", true}};
	}
	if (action == "multistream_stop_all") {
		if (m_multistream) m_multistream->stopAllTargets();
		return QJsonObject{{"ok", true}};
	}
	if (action == "toggle_mute") {
		const QString sourceName = req.value("source").toString();
		obs_source_t *s = obs_get_source_by_name(sourceName.toUtf8().constData());
		if (!s) return QJsonObject{{"ok", false}, {"error", "Fuente de audio no encontrada"}};
		const bool next = !obs_source_muted(s);
		obs_source_set_muted(s, next);
		obs_source_release(s);
		return QJsonObject{{"ok", true}, {"source", sourceName}, {"muted", next}};
	}

	return QJsonObject{{"ok", false}, {"error", "Acción desconocida"}};
}

QJsonObject StreamDeckBridge::adjustVolume(const QJsonObject &req)
{
	const QString sourceName = req.value("source").toString();
	obs_source_t *s = obs_get_source_by_name(sourceName.toUtf8().constData());
	if (!s) return QJsonObject{{"ok", false}, {"error", "Fuente de audio no encontrada"}};

	if (req.contains("muted")) {
		obs_source_set_muted(s, req.value("muted").toBool());
	}
	if (req.contains("volumePct")) {
		const double pct = std::clamp(req.value("volumePct").toDouble(100.0), 0.0, 100.0) / 100.0;
		obs_source_set_volume(s, static_cast<float>(pct * pct * pct));
	} else if (req.contains("deltaPct")) {
		const float curMul = obs_source_get_volume(s);
		const double curPct = std::cbrt(std::max(0.0f, curMul)) * 100.0;
		const double nextPct = std::clamp(curPct + req.value("deltaPct").toDouble(0.0), 0.0, 100.0) / 100.0;
		obs_source_set_volume(s, static_cast<float>(nextPct * nextPct * nextPct));
	}

	const bool muted = obs_source_muted(s);
	const int pct = std::clamp(
		static_cast<int>(std::lround(std::cbrt(std::max(0.0f, obs_source_get_volume(s))) * 100.0f)), 0, 100);
	obs_source_release(s);
	return QJsonObject{{"ok", true}, {"source", sourceName}, {"muted", muted}, {"volumePct", pct}};
}

QString StreamDeckBridge::elgatoBaseDir() const
{
	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	return QDir::cleanPath(QDir(appDataRoot).filePath(QStringLiteral("../Elgato/StreamDeck")));
}

QString StreamDeckBridge::durianPluginDir() const
{
	return QDir(elgatoBaseDir()).filePath(QStringLiteral("Plugins/%1.sdPlugin").arg(kPluginUuid));
}

bool StreamDeckBridge::isElgatoInstalled() const
{
	return QDir(elgatoBaseDir()).exists();
}

bool StreamDeckBridge::isDurianPluginInstalled() const
{
	return QFileInfo::exists(QDir(durianPluginDir()).filePath(QStringLiteral("manifest.json")));
}

bool StreamDeckBridge::installElgatoPlugin(QString *statusOut)
{
	const QString pluginDir = durianPluginDir();
	QDir().mkpath(pluginDir);

	// Save Durian OBS logo icons for Stream Deck
	const QPixmap logo = QIcon(":/res/images/obs.png").pixmap(144, 144);
	if (!logo.isNull()) {
		logo.scaled(72, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation)
			.save(QDir(pluginDir).filePath("icon.png"), "PNG");
		logo.save(QDir(pluginDir).filePath("icon@2x.png"), "PNG");
		logo.scaled(28, 28, Qt::KeepAspectRatio, Qt::SmoothTransformation)
			.save(QDir(pluginDir).filePath("category.png"), "PNG");
		logo.scaled(56, 56, Qt::KeepAspectRatio, Qt::SmoothTransformation)
			.save(QDir(pluginDir).filePath("category@2x.png"), "PNG");
	}

	const QString token = m_engine ? m_engine->localApiToken() : QString();
	const QString bridgeBase = QStringLiteral("http://127.0.0.1:%1").arg(kDefaultBridgePort);

	// 1. manifest.json (Elgato Stream Deck SDK v2 — supports Keys + Stream Deck+ Dials!)
	const QByteArray manifestJson = R"({
  "SDKVersion": 2,
  "Author": "Cyber Haute Couture",
  "Category": "Durian OBS",
  "CategoryIcon": "category",
  "CodePath": "plugin.html",
  "Description": "Control nativo de Durian Streaming Studio con medidores de volumen en vivo, Audio Ducking, Multistream 9:16 y Screen Draw.",
  "Name": "Durian Streaming Studio",
  "Icon": "icon",
  "Version": "1.0.0",
  "OS": [{ "Platform": "windows", "MinimumVersion": "10" }],
  "Software": { "MinimumVersion": "6.0" },
  "Actions": [
    {
      "UUID": "com.cyberhautecouture.durian.volmeter",
      "Name": "Medidor de Volumen + Mute",
      "Icon": "icon",
      "Tooltip": "Muestra medidor VU en tiempo real y silencia/ajusta el volumen",
      "Controllers": ["Keypad", "Encoder"],
      "Encoder": { "TriggerDescription": { "Rotate": "Volumen +/-", "Push": "Silenciar" } },
      "States": [{ "Image": "icon" }]
    },
    {
      "UUID": "com.cyberhautecouture.durian.action",
      "Name": "Acción Durian OBS",
      "Icon": "icon",
      "Tooltip": "Directo, Grabación, Audio Ducking, Multistream 9:16, Screen Draw o Chat Transparente",
      "Controllers": ["Keypad"],
      "States": [{ "Image": "icon" }]
    },
    {
      "UUID": "com.cyberhautecouture.durian.scene",
      "Name": "Cambiar Escena",
      "Icon": "icon",
      "Tooltip": "Cambia a una escena de Durian OBS y muestra indicador activo",
      "Controllers": ["Keypad"],
      "States": [{ "Image": "icon" }]
    }
  ]
})";

	{
		QFile f(QDir(pluginDir).filePath("manifest.json"));
		if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			if (statusOut) *statusOut = QStringLiteral("No se pudo escribir manifest.json del plugin");
			return false;
		}
		f.write(manifestJson);
	}

	// 2. plugin.html (Live 10Hz <canvas> VU meter renderer + action bridge to Durian OBS)
	const QString pluginHtml = QStringLiteral(R"(<!DOCTYPE html>
<html><head><meta charset="utf-8"><title>Durian Stream Deck Bridge</title></head>
<body><script>
const BRIDGE = '%1';
const TOKEN = '%2';
let ws = null;
const contexts = new Map();
let lastState = null;

function apiPost(path, body) {
  return fetch(BRIDGE + path, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json', 'x-local-token': TOKEN },
    body: JSON.stringify(body || {})
  }).catch(() => {});
}

function renderMeterImage(name, peakDb, volumePct, muted) {
  const c = document.createElement('canvas');
  c.width = 144; c.height = 144;
  const g = c.getContext('2d');
  g.fillStyle = muted ? '#261418' : '#14161C';
  g.fillRect(0, 0, 144, 144);
  g.strokeStyle = muted ? '#E5484D' : '#2E3342';
  g.lineWidth = 4;
  g.strokeRect(2, 2, 140, 140);

  // Live VU Bar
  const norm = muted ? 0 : Math.max(0, Math.min(1, (peakDb + 60) / 60));
  const barW = Math.round(norm * 112);
  g.fillStyle = '#0D0E12';
  g.fillRect(16, 62, 112, 24);
  const grad = g.createLinearGradient(16, 0, 128, 0);
  grad.addColorStop(0, '#2EB67D');
  grad.addColorStop(0.7, '#D4A72C');
  grad.addColorStop(1, '#E5484D');
  g.fillStyle = grad;
  g.fillRect(16, 62, barW, 24);

  g.fillStyle = '#ECEEF2';
  g.font = 'bold 18px Segoe UI, sans-serif';
  g.textAlign = 'center';
  g.fillText((name || 'Audio').slice(0, 12), 72, 42);

  g.fillStyle = muted ? '#FCA5A5' : '#D4A72C';
  g.font = 'bold 20px Consolas, monospace';
  g.fillText(muted ? 'MUTE' : (volumePct + '%'), 72, 118);
  return c.toDataURL('image/png');
}

function renderActionImage(label, active) {
  const c = document.createElement('canvas');
  c.width = 144; c.height = 144;
  const g = c.getContext('2d');
  g.fillStyle = active ? '#D4A72C' : '#181A20';
  g.fillRect(0, 0, 144, 144);
  g.strokeStyle = active ? '#FDE68A' : '#2E3342';
  g.lineWidth = 4;
  g.strokeRect(2, 2, 140, 140);
  g.fillStyle = active ? '#111216' : '#ECEEF2';
  g.font = 'bold 20px Segoe UI, sans-serif';
  g.textAlign = 'center';
  g.fillText((label || 'Durian').slice(0, 12), 72, 80);
  return c.toDataURL('image/png');
}

function pollState() {
  fetch(BRIDGE + '/native/obs/streamdeck/state')
    .then(r => r.json())
    .then(st => {
      lastState = st;
      if (!ws || ws.readyState !== 1) return;
      for (const [ctx, info] of contexts.entries()) {
        if (info.action === 'com.cyberhautecouture.durian.volmeter') {
          const srcName = info.settings.source || (st.audioSources && st.audioSources[0] ? st.audioSources[0].name : '');
          const src = (st.audioSources || []).find(a => a.name === srcName) || (st.audioSources || [])[0];
          if (src) {
            ws.send(JSON.stringify({ event: 'setImage', context: ctx, payload: { image: renderMeterImage(src.name, src.peakDb, src.volumePct, src.muted), target: 0 } }));
          }
        } else if (info.action === 'com.cyberhautecouture.durian.action') {
          const act = info.settings.action || 'toggle_stream';
          const on = (act === 'toggle_stream' && st.streaming) || (act === 'toggle_record' && st.recording) || (act === 'toggle_ducking' && st.audioDucking);
          ws.send(JSON.stringify({ event: 'setImage', context: ctx, payload: { image: renderActionImage(info.settings.label || act, on), target: 0 } }));
        } else if (info.action === 'com.cyberhautecouture.durian.scene') {
          const sc = info.settings.scene || '';
          ws.send(JSON.stringify({ event: 'setImage', context: ctx, payload: { image: renderActionImage(sc, st.activeScene === sc), target: 0 } }));
        }
      }
    }).catch(() => {});
}

function connectElgatoStreamDeckSocket(port, uuid, registerEvent) {
  ws = new WebSocket('ws://127.0.0.1:' + port);
  ws.onopen = () => ws.send(JSON.stringify({ event: registerEvent, uuid }));
  ws.onmessage = (ev) => {
    const msg = JSON.parse(ev.data);
    if (msg.event === 'willAppear') {
      contexts.set(msg.context, { action: msg.action, settings: msg.payload.settings || {} });
    } else if (msg.event === 'willDisappear') {
      contexts.delete(msg.context);
    } else if (msg.event === 'didReceiveSettings') {
      const prev = contexts.get(msg.context) || { action: msg.action };
      prev.settings = msg.payload.settings || {};
      contexts.set(msg.context, prev);
    } else if (msg.event === 'keyDown' || msg.event === 'dialDown') {
      const info = contexts.get(msg.context);
      if (!info) return;
      if (info.action === 'com.cyberhautecouture.durian.volmeter') {
        const srcName = info.settings.source || (lastState && lastState.audioSources && lastState.audioSources[0] ? lastState.audioSources[0].name : '');
        apiPost('/native/obs/streamdeck/action', { action: 'toggle_mute', source: srcName });
      } else if (info.action === 'com.cyberhautecouture.durian.scene') {
        apiPost('/native/obs/streamdeck/action', { action: 'switch_scene', scene: info.settings.scene || '' });
      } else {
        apiPost('/native/obs/streamdeck/action', { action: info.settings.action || 'toggle_stream' });
      }
    } else if (msg.event === 'dialRotate') {
      const info = contexts.get(msg.context);
      if (!info) return;
      const srcName = info.settings.source || (lastState && lastState.audioSources && lastState.audioSources[0] ? lastState.audioSources[0].name : '');
      const ticks = (msg.payload && msg.payload.ticks) ? msg.payload.ticks : 0;
      apiPost('/native/obs/streamdeck/volume', { source: srcName, deltaPct: ticks * 4 });
    }
  };
  setInterval(pollState, 120);
}
</script></body></html>)")
					  .arg(bridgeBase, token);

	{
		QFile f(QDir(pluginDir).filePath("plugin.html"));
		if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			if (statusOut) *statusOut = QStringLiteral("No se pudo escribir plugin.html");
			return false;
		}
		f.write(pluginHtml.toUtf8());
	}

	if (statusOut) {
		*statusOut = QStringLiteral("✓ Plugin 'Durian Streaming Studio' instalado en Elgato Stream Deck (reinicia Stream Deck si estaba abierto)");
	}
	blog(LOG_INFO, "[durian-bridge] Installed Elgato Stream Deck plugin at %s", qPrintable(pluginDir));
	return true;
}

bool StreamDeckBridge::generateAndImportProfile(QString *statusOut)
{
	// Ensure plugin is installed first so imported buttons resolve immediately
	if (!isDurianPluginInstalled()) {
		installElgatoPlugin(nullptr);
	}

	// Auto-detect user's real Stream Deck Device.Model & Device.UUID from ProfilesV3 (or ProfilesV2)
	QString detectedModel = QStringLiteral("20GAA9901");
	QString detectedDeviceUuid;
	const QString profilesV3Dir = QDir(elgatoBaseDir()).filePath(QStringLiteral("ProfilesV3"));
	const QString profilesV2Dir = QDir(elgatoBaseDir()).filePath(QStringLiteral("ProfilesV2"));
	const QString scanDir = QDir(profilesV3Dir).exists() ? profilesV3Dir : profilesV2Dir;

	if (QDir(scanDir).exists()) {
		const QStringList dirs = QDir(scanDir).entryList({QStringLiteral("*.sdProfile")}, QDir::Dirs | QDir::NoDotAndDotDot);
		for (const QString &d : dirs) {
			QFile mf(QDir(scanDir).filePath(d + QStringLiteral("/manifest.json")));
			if (!mf.open(QIODevice::ReadOnly)) continue;
			const QJsonObject m = QJsonDocument::fromJson(mf.readAll()).object();
			const QJsonObject dev = m.value("Device").toObject();
			const QString model = dev.value("Model").toString();
			const QString uuid = dev.value("UUID").toString();
			if (!model.isEmpty()) detectedModel = model;
			if (!uuid.isEmpty()) {
				detectedDeviceUuid = uuid;
				break;
			}
		}
	}

	// Deterministic profile UUID so re-running updates the same "Durian OBS Studio" profile cleanly
	const QString profileUuidUpper = QStringLiteral("D041A000-0000-4000-8000-000000000001");
	const QString pageUuidLower = QStringLiteral("d041a000-0000-4000-8000-000000000002");
	const QString pageUuidUpper = pageUuidLower.toUpper();

	const QJsonObject pluginMeta{
		{"Name", QStringLiteral("Durian Streaming Studio")},
		{"UUID", QString::fromLatin1(kPluginUuid)},
		{"Version", QStringLiteral("1.0.0")},
	};

	QJsonObject actionsObj;
	auto addKey = [&](int col, int row, const QString &uuid, const QString &name, const QJsonObject &settings) {
		QJsonObject act;
		act["ActionID"] = QUuid::createUuid().toString(QUuid::WithoutBraces).toLower();
		act["LinkedTitle"] = true;
		act["Name"] = name;
		act["Plugin"] = pluginMeta;
		act["Resources"] = QJsonValue(QJsonValue::Null);
		act["Settings"] = settings;
		act["State"] = 0;
		act["States"] = QJsonArray{QJsonObject{{"Title", name}}};
		act["UUID"] = uuid;
		actionsObj[QStringLiteral("%1,%2").arg(col).arg(row)] = act;
	};

	// Row 0: Core Broadcast Actions
	addKey(0, 0, "com.cyberhautecouture.durian.action", "Directo",
	       QJsonObject{{"action", "toggle_stream"}, {"label", "DIRECTO"}});
	addKey(1, 0, "com.cyberhautecouture.durian.action", "Grabar",
	       QJsonObject{{"action", "toggle_record"}, {"label", "GRABAR"}});
	addKey(2, 0, "com.cyberhautecouture.durian.action", "Replay",
	       QJsonObject{{"action", "save_replay"}, {"label", "REPLAY"}});
	addKey(3, 0, "com.cyberhautecouture.durian.action", "Ducking",
	       QJsonObject{{"action", "toggle_ducking"}, {"label", "DUCKING"}});
	addKey(4, 0, "com.cyberhautecouture.durian.action", "Screen Draw",
	       QJsonObject{{"action", "toggle_screendraw"}, {"label", "DIBUJAR"}});

	// Row 1: Audio VU Meters (real sources) + Durian tools
	const QVector<AudioMeterSnapshot> audio = audioSnapshots();
	int col = 0;
	for (int i = 0; i < audio.size() && col < 3; ++i, ++col) {
		addKey(col, 1, "com.cyberhautecouture.durian.volmeter", audio[i].name,
		       QJsonObject{{"source", audio[i].name}});
	}
	addKey(3, 1, "com.cyberhautecouture.durian.action", "Chat Transp.",
	       QJsonObject{{"action", "toggle_chat"}, {"label", "CHAT"}});
	addKey(4, 1, "com.cyberhautecouture.durian.action", "Multistream",
	       QJsonObject{{"action", "multistream_start_all"}, {"label", "MULTI 9:16"}});

	// Row 2: First 5 real OBS scenes
	if (char **names = obs_frontend_get_scene_names()) {
		int scCol = 0;
		for (char **p = names; *p != nullptr && scCol < 5; ++p, ++scCol) {
			const QString sc = QString::fromUtf8(*p);
			addKey(scCol, 2, "com.cyberhautecouture.durian.scene", sc, QJsonObject{{"scene", sc}});
		}
		bfree(names);
	}

	QJsonObject pageManifest;
	pageManifest["Controllers"] = QJsonArray{QJsonObject{{"Actions", actionsObj}, {"Type", "Keypad"}}};
	pageManifest["Icon"] = "";
	pageManifest["Name"] = "";

	QJsonObject rootManifest;
	rootManifest["Device"] = QJsonObject{{"Model", detectedModel}, {"UUID", detectedDeviceUuid}};
	rootManifest["Name"] = "Durian OBS Studio";
	rootManifest["Pages"] = QJsonObject{
		{"Current", pageUuidLower},
		{"Default", pageUuidLower},
		{"Pages", QJsonArray{pageUuidLower}},
	};
	rootManifest["Version"] = "3.0";

	auto writeProfileTree = [&](const QString &profileRoot) -> bool {
		const QString imagesDir = QDir(profileRoot).filePath(QStringLiteral("Images"));
		const QString pageDir = QDir(profileRoot).filePath(QStringLiteral("Profiles/%1").arg(pageUuidUpper));
		const QString pageImagesDir = QDir(pageDir).filePath(QStringLiteral("Images"));
		QDir().mkpath(imagesDir);
		QDir().mkpath(pageImagesDir);

		QFile pf(QDir(pageDir).filePath(QStringLiteral("manifest.json")));
		if (!pf.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
		pf.write(QJsonDocument(pageManifest).toJson(QJsonDocument::Compact));
		pf.close();

		QFile rf(QDir(profileRoot).filePath(QStringLiteral("manifest.json")));
		if (!rf.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
		rf.write(QJsonDocument(rootManifest).toJson(QJsonDocument::Compact));
		rf.close();
		return true;
	};

	// 1. Install directly into Elgato Stream Deck's ProfilesV3 folder if present (100% native v3.0 format!)
	bool installedDirect = false;
	if (QDir(profilesV3Dir).exists()) {
		const QString directRoot = QDir(profilesV3Dir).filePath(profileUuidUpper + QStringLiteral(".sdProfile"));
		installedDirect = writeProfileTree(directRoot);
	}

	// 2. Also export a valid .streamDeckProfile archive with package.json for backup/manual import
	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	const QString exportDir =
		QDir::cleanPath(QDir(appDataRoot).filePath(QStringLiteral("../DurianStreamingStudio/streamdeck")));
	QDir().mkpath(exportDir);

	const QString stagingWrap = QDir(exportDir).filePath(QStringLiteral("_pkg"));
	QDir(stagingWrap).removeRecursively();
	const QString stagingProfile = QDir(stagingWrap).filePath(profileUuidUpper + QStringLiteral(".sdProfile"));
	writeProfileTree(stagingProfile);

	QJsonObject pkgMeta;
	pkgMeta["DeviceModel"] = detectedModel;
	pkgMeta["FormatVersion"] = 1;
	pkgMeta["RequiredPlugins"] = QJsonArray{QString::fromLatin1(kPluginUuid)};
	{
		QFile pkgF(QDir(stagingWrap).filePath(QStringLiteral("package.json")));
		if (pkgF.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			pkgF.write(QJsonDocument(pkgMeta).toJson(QJsonDocument::Compact));
		}
	}

	const QString profileFile = QDir(exportDir).filePath(QStringLiteral("DurianOBS.streamDeckProfile"));
	const QString tempZip = QDir(exportDir).filePath(QStringLiteral("DurianOBS_tmp.zip"));
	QFile::remove(profileFile);
	QFile::remove(tempZip);

	QProcess zip;
	zip.start(QStringLiteral("powershell"),
		  {QStringLiteral("-NoProfile"), QStringLiteral("-Command"),
		   QStringLiteral("Compress-Archive -Path '%1\\*' -DestinationPath '%2' -Force").arg(stagingWrap, tempZip)});
	zip.waitForFinished(10000);
	if (QFileInfo::exists(tempZip)) {
		QFile::rename(tempZip, profileFile);
	}
	QDir(stagingWrap).removeRecursively();

	if (installedDirect) {
		if (statusOut) {
			*statusOut = QStringLiteral(
				"✓ Perfil 'Durian OBS Studio' instalado en ProfilesV3 (reinicia Elgato Stream Deck para verlo con tus escenas y medidores)");
		}
		blog(LOG_INFO, "[durian-bridge] Installed ProfilesV3 Durian OBS profile (model=%s)",
		     qPrintable(detectedModel));
		return true;
	}

	if (QFileInfo::exists(profileFile)) {
		QDesktopServices::openUrl(QUrl::fromLocalFile(profileFile));
		if (statusOut) {
			*statusOut = QStringLiteral("✓ Perfil 'DurianOBS.streamDeckProfile' generado y abierto en Stream Deck");
		}
		return true;
	}

	if (statusOut) *statusOut = QStringLiteral("No se pudo crear el perfil de Elgato Stream Deck");
	return false;
}

bool StreamDeckBridge::ensureObsWebSocketEnabled(QString *statusOut)
{
	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	const QString wsDir = QDir::cleanPath(QDir(appDataRoot).filePath(QStringLiteral("plugin_config/obs-websocket")));
	QDir().mkpath(wsDir);
	const QString cfgPath = QDir(wsDir).filePath(QStringLiteral("config.json"));

	QJsonObject o;
	QFile rf(cfgPath);
	if (rf.open(QIODevice::ReadOnly)) {
		o = QJsonDocument::fromJson(rf.readAll()).object();
		rf.close();
	}
	o["server_enabled"] = true;
	if (!o.contains("server_port")) o["server_port"] = 4455;
	if (!o.contains("auth_required")) o["auth_required"] = false;

	QFile wf(cfgPath);
	if (!wf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		if (statusOut) *statusOut = QStringLiteral("No se pudo actualizar la configuración de obs-websocket");
		return false;
	}
	wf.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
	wf.close();

	if (statusOut) {
		*statusOut = QStringLiteral("✓ obs-websocket habilitado en puerto %1 (compatible con el plugin oficial de Elgato)")
				     .arg(o.value("server_port").toInt(4455));
	}
	return true;
}

} // namespace durian
