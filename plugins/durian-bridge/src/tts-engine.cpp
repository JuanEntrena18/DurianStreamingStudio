/******************************************************************************
    Durian Streaming Studio — Native Qt 6 TTS Engine
    Direct Piper Neural (catalog + custom .onnx) + Windows SAPI5 voice selection
    Deadlock-free temp-WAV playback, watchdog timer, volume, rate & filters
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "tts-engine.hpp"
#include "durian-api-client.hpp"

#include <obs.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <sapi.h>
#include <sphelper.h>
#endif

namespace durian {

namespace {

constexpr int kMaxQueueItems = 6;
constexpr int kMaxSpeechChars = 240;
constexpr int kJobWatchdogMs = 24000;

struct CatalogSpec {
	const char *id;
	const char *displayName;
	const char *lang;
	const char *legacyFile; // e.g. "es_v2.onnx" if already downloaded by durian-engine
	const char *onnxUrl;
	const char *jsonUrl;
	const char *sizeHint;
};

static constexpr CatalogSpec kCatalog[] = {
	{
		"piper:es_ES-davefx-medium",
		"Piper · Español España (DaveFX)",
		"ES-ES",
		"es_v2.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_ES/davefx/medium/es_ES-davefx-medium.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_ES/davefx/medium/es_ES-davefx-medium.onnx.json",
		"~63 MB",
	},
	{
		"piper:es_ES-sharvard-medium",
		"Piper · Español España (Sharvard)",
		"ES-ES",
		"",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_ES/sharvard/medium/es_ES-sharvard-medium.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_ES/sharvard/medium/es_ES-sharvard-medium.onnx.json",
		"~63 MB",
	},
	{
		"piper:es_ES-carlfm-x_low",
		"Piper · Español España (CarlFM Rápida)",
		"ES-ES",
		"",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_ES/carlfm/x_low/es_ES-carlfm-x_low.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_ES/carlfm/x_low/es_ES-carlfm-x_low.onnx.json",
		"~18 MB",
	},
	{
		"piper:es_MX-ald-medium",
		"Piper · Español México (Ald)",
		"ES-MX",
		"",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_MX/ald/medium/es_MX-ald-medium.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_MX/ald/medium/es_MX-ald-medium.onnx.json",
		"~63 MB",
	},
	{
		"piper:es_MX-claude-high",
		"Piper · Español México (Claude HD)",
		"ES-MX",
		"",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_MX/claude/high/es_MX-claude-high.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_MX/claude/high/es_MX-claude-high.onnx.json",
		"~115 MB",
	},
	{
		"piper:es_AR-daniela-high",
		"Piper · Español Argentina (Daniela HD)",
		"ES-AR",
		"",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_AR/daniela/high/es_AR-daniela-high.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_AR/daniela/high/es_AR-daniela-high.onnx.json",
		"~115 MB",
	},
	{
		"piper:en_US-ryan-high",
		"Piper · English US (Ryan HD)",
		"EN-US",
		"en_v2.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/ryan/high/en_US-ryan-high.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/ryan/high/en_US-ryan-high.onnx.json",
		"~115 MB",
	},
	{
		"piper:en_US-lessac-medium",
		"Piper · English US (Lessac)",
		"EN-US",
		"",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/en_US-lessac-medium.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/en_US-lessac-medium.onnx.json",
		"~63 MB",
	},
	{
		"piper:fr_FR-siwis-medium",
		"Piper · Français (Siwis)",
		"FR-FR",
		"",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/fr/fr_FR/siwis/medium/fr_FR-siwis-medium.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/fr/fr_FR/siwis/medium/fr_FR-siwis-medium.onnx.json",
		"~63 MB",
	},
	{
		"piper:de_DE-thorsten-medium",
		"Piper · Deutsch (Thorsten)",
		"DE-DE",
		"",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/de/de_DE/thorsten/medium/de_DE-thorsten-medium.onnx",
		"https://huggingface.co/rhasspy/piper-voices/resolve/main/de/de_DE/thorsten/medium/de_DE-thorsten-medium.onnx.json",
		"~63 MB",
	},
};

constexpr const char *kPiperZipUrl =
	"https://github.com/rhasspy/piper/releases/download/2023.11.14-2/piper_windows_amd64.zip";

} // namespace

DurianTtsEngine::DurianTtsEngine(DurianApiClient *api, QObject *parent) : QObject(parent), m_api(api)
{
	m_dlNet = new QNetworkAccessManager(this);

	m_audioOut = new QAudioOutput(this);
	m_audioOut->setVolume(static_cast<float>(m_volumePercent) / 100.0f);

	m_player = new QMediaPlayer(this);
	m_player->setAudioOutput(m_audioOut);

	// Listen to BOTH mediaStatusChanged AND playbackStateChanged so WMF can never silently stall m_busy!
	connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus st) {
		if (st == QMediaPlayer::EndOfMedia || st == QMediaPlayer::InvalidMedia) {
			finishCurrentJob();
		}
	});
	connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
		if (state == QMediaPlayer::PlayingState) {
			m_playbackStarted = true;
		} else if (state == QMediaPlayer::StoppedState && m_playbackStarted && m_busy) {
			finishCurrentJob();
		}
	});
	connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &err) {
		blog(LOG_WARNING, "[durian-tts] QMediaPlayer error: %s", qPrintable(err));
		emit statusMessage(QString("Error de audio TTS: %1").arg(err), true);
		finishCurrentJob();
	});

	// Safety watchdog: guarantees m_busy can NEVER stay stuck even if a process or WMF hangs
	m_watchdogTimer = new QTimer(this);
	m_watchdogTimer->setSingleShot(true);
	connect(m_watchdogTimer, &QTimer::timeout, this, [this]() {
		if (!m_busy) return;
		blog(LOG_WARNING, "[durian-tts] Watchdog timeout — resetting stuck TTS job.");
		if (m_piperProc) {
			m_piperProc->kill();
			m_piperProc->deleteLater();
			m_piperProc = nullptr;
		}
		if (m_player) {
			m_player->stop();
			m_player->setSource(QUrl());
		}
		finishCurrentJob();
	});

	sanitizeAllPiperConfigs(piperRootDir());
}

DurianTtsEngine::~DurianTtsEngine()
{
	stopAndClear();
}

QString DurianTtsEngine::piperRootDir() const
{
	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	return QDir::cleanPath(QDir(appDataRoot).filePath(QStringLiteral("../DurianStreamingStudio/data/piper")));
}

QString DurianTtsEngine::customVoicesDir() const
{
	return QDir(piperRootDir()).filePath(QStringLiteral("voices"));
}

QString DurianTtsEngine::piperExePath(const QString &rootDir)
{
	return QDir(rootDir).filePath(QStringLiteral("piper/piper.exe"));
}

bool DurianTtsEngine::isPiperBinaryInstalled() const
{
	return QFileInfo::exists(piperExePath(piperRootDir()));
}

void DurianTtsEngine::setEnabled(bool enabled)
{
	m_enabled = enabled;
	if (!enabled) {
		stopAndClear();
	}
}

void DurianTtsEngine::setVoiceId(const QString &voiceId)
{
	if (!voiceId.trimmed().isEmpty()) {
		m_voiceId = voiceId.trimmed();
	}
}

void DurianTtsEngine::setVolumePercent(int percent)
{
	m_volumePercent = std::clamp(percent, 0, 100);
	if (m_audioOut) {
		m_audioOut->setVolume(static_cast<float>(m_volumePercent) / 100.0f);
	}
}

void DurianTtsEngine::setRate(double rate)
{
	m_rate = std::clamp(rate, 0.75, 1.75);
	if (m_player) {
		m_player->setPlaybackRate(m_rate);
	}
}

QString DurianTtsEngine::sanitizeForSpeech(const QString &raw)
{
	QString s = raw;
	static const QRegularExpression urlRe(QStringLiteral(R"(https?://\S+)"));
	s.replace(urlRe, QStringLiteral("enlace"));
	s = s.simplified();
	if (s.size() > kMaxSpeechChars) {
		s = s.left(kMaxSpeechChars);
	}
	return s;
}

bool DurianTtsEngine::sanitizeSingleOnnxJson(const QString &jsonPath)
{
	QFile f(jsonPath);
	if (!f.open(QIODevice::ReadOnly)) return false;
	const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
	f.close();
	if (!doc.isObject()) return false;

	QJsonObject root = doc.object();
	QJsonObject pmap = root.value(QStringLiteral("phoneme_id_map")).toObject();
	if (pmap.isEmpty()) return false;

	QStringList badKeys;
	for (auto it = pmap.constBegin(); it != pmap.constEnd(); ++it) {
		if (it.key().toUcs4().size() != 1) {
			badKeys.push_back(it.key());
		}
	}
	if (badKeys.isEmpty()) return false;

	for (const QString &k : badKeys) {
		pmap.remove(k);
	}
	root.insert(QStringLiteral("phoneme_id_map"), pmap);

	if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
		f.close();
		blog(LOG_INFO, "[durian-tts] Sanitized %d multi-codepoint keys in %s",
		     static_cast<int>(badKeys.size()), qPrintable(QFileInfo(jsonPath).fileName()));
		return true;
	}
	return false;
}

bool DurianTtsEngine::sanitizeAllPiperConfigs(const QString &rootDir)
{
	bool patched = false;
	for (const QString &sub : {rootDir, QDir(rootDir).filePath(QStringLiteral("voices"))}) {
		QDir d(sub);
		if (!d.exists()) continue;
		for (const QString &fn : d.entryList({QStringLiteral("*.onnx.json")}, QDir::Files)) {
			if (sanitizeSingleOnnxJson(d.filePath(fn))) {
				patched = true;
			}
		}
	}
	return patched;
}

QVector<TtsVoiceInfo> DurianTtsEngine::enumerateSystemVoices()
{
	QVector<TtsVoiceInfo> list;
#ifdef _WIN32
	const HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	ISpObjectTokenCategory *cat = nullptr;
	if (SUCCEEDED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL, IID_ISpObjectTokenCategory,
				       reinterpret_cast<void **>(&cat))) &&
	    cat) {
		if (SUCCEEDED(cat->SetId(SPCAT_VOICES, FALSE))) {
			IEnumSpObjectTokens *enumTokens = nullptr;
			if (SUCCEEDED(cat->EnumTokens(nullptr, nullptr, &enumTokens)) && enumTokens) {
				ULONG count = 0;
				enumTokens->GetCount(&count);
				for (ULONG i = 0; i < count; ++i) {
					ISpObjectToken *tok = nullptr;
					if (SUCCEEDED(enumTokens->Next(1, &tok, nullptr)) && tok) {
						WCHAR *desc = nullptr;
						if (SUCCEEDED(tok->GetStringValue(nullptr, &desc)) && desc) {
							const QString name = QString::fromWCharArray(desc).trimmed();
							CoTaskMemFree(desc);
							if (!name.isEmpty()) {
								TtsVoiceInfo v;
								v.id = QStringLiteral("sapi:") + name;
								v.displayName = QStringLiteral("Windows · ") + name;
								v.language = QStringLiteral("Windows");
								v.kind = QStringLiteral("sapi");
								v.installed = true;
								list.push_back(std::move(v));
							}
						}
						tok->Release();
					}
				}
				enumTokens->Release();
			}
		}
		cat->Release();
	}
	if (SUCCEEDED(hrInit)) {
		CoUninitialize();
	}
#endif
	if (list.isEmpty()) {
		TtsVoiceInfo fallback;
		fallback.id = QStringLiteral("sapi:default");
		fallback.displayName = QStringLiteral("Windows · Voz por defecto");
		fallback.language = QStringLiteral("Windows");
		fallback.kind = QStringLiteral("sapi");
		fallback.installed = true;
		list.push_back(std::move(fallback));
	}
	return list;
}

QVector<TtsVoiceInfo> DurianTtsEngine::catalogVoices() const
{
	QVector<TtsVoiceInfo> out;
	const QString root = piperRootDir();
	const QString voicesDir = customVoicesDir();

	for (const auto &spec : kCatalog) {
		TtsVoiceInfo v;
		v.id = QString::fromUtf8(spec.id);
		v.displayName = QString::fromUtf8(spec.displayName);
		v.language = QString::fromUtf8(spec.lang);
		v.kind = QStringLiteral("piper");
		v.onnxUrl = QString::fromUtf8(spec.onnxUrl);
		v.jsonUrl = QString::fromUtf8(spec.jsonUrl);
		v.sizeHint = QString::fromUtf8(spec.sizeHint);

		const QString shortKey = v.id.mid(6); // strip "piper:"
		const QString newModel = QDir(voicesDir).filePath(shortKey + QStringLiteral(".onnx"));
		const QString newCfg = newModel + QStringLiteral(".json");

		if (QFileInfo::exists(newModel) && QFileInfo::exists(newCfg)) {
			v.modelPath = newModel;
			v.configPath = newCfg;
			v.installed = true;
		} else if (spec.legacyFile[0] != '\0') {
			const QString legModel = QDir(root).filePath(QString::fromUtf8(spec.legacyFile));
			const QString legCfg = legModel + QStringLiteral(".json");
			if (QFileInfo::exists(legModel) && QFileInfo::exists(legCfg)) {
				v.modelPath = legModel;
				v.configPath = legCfg;
				v.installed = true;
			}
		}
		out.push_back(std::move(v));
	}
	return out;
}

QVector<TtsVoiceInfo> DurianTtsEngine::availableVoices() const
{
	QVector<TtsVoiceInfo> out;
	QSet<QString> seenPaths;

	// 1. Installed catalog Piper voices first
	for (const TtsVoiceInfo &cv : catalogVoices()) {
		if (cv.installed) {
			seenPaths.insert(QFileInfo(cv.modelPath).canonicalFilePath());
			out.push_back(cv);
		}
	}

	// 2. Any user-imported custom .onnx voices in data/piper/voices/
	QDir vDir(customVoicesDir());
	if (vDir.exists()) {
		for (const QString &fn : vDir.entryList({QStringLiteral("*.onnx")}, QDir::Files)) {
			const QString modelPath = vDir.filePath(fn);
			const QString canonical = QFileInfo(modelPath).canonicalFilePath();
			if (seenPaths.contains(canonical)) continue;
			const QString cfgPath = modelPath + QStringLiteral(".json");
			if (!QFileInfo::exists(cfgPath)) continue;

			const QString base = QFileInfo(fn).completeBaseName();
			TtsVoiceInfo custom;
			custom.id = QStringLiteral("custom:") + base;
			custom.displayName = QStringLiteral("Personalizada · ") + base;
			custom.language = QStringLiteral("Custom");
			custom.kind = QStringLiteral("custom");
			custom.modelPath = modelPath;
			custom.configPath = cfgPath;
			custom.installed = true;
			out.push_back(std::move(custom));
		}
	}

	// 3. Installed Windows SAPI5 voices
	for (const TtsVoiceInfo &sv : enumerateSystemVoices()) {
		out.push_back(sv);
	}
	return out;
}

bool DurianTtsEngine::importCustomOnnxVoice(const QString &onnxPath, const QString &displayName, QString *errorOut,
					    QString *createdIdOut)
{
	const QFileInfo fi(onnxPath);
	if (!fi.exists() || !fi.isFile() || fi.suffix().compare(QStringLiteral("onnx"), Qt::CaseInsensitive) != 0) {
		if (errorOut) *errorOut = QStringLiteral("Selecciona un archivo de modelo Piper válido (.onnx).");
		return false;
	}

	const QString srcJson = onnxPath + QStringLiteral(".json");
	if (!QFileInfo::exists(srcJson)) {
		if (errorOut) {
			*errorOut = QStringLiteral("Falta el archivo de configuración junto al modelo:\n%1")
					    .arg(QFileInfo(srcJson).fileName());
		}
		return false;
	}

	QDir().mkpath(customVoicesDir());
	QString cleanBase = displayName.trimmed().isEmpty() ? fi.completeBaseName() : displayName.trimmed();
	cleanBase.replace(QRegularExpression(QStringLiteral(R"([^a-zA-Z0-9_\-\.]+)")), QStringLiteral("_"));
	if (cleanBase.isEmpty()) cleanBase = QStringLiteral("custom_voice");

	const QString dstModel = QDir(customVoicesDir()).filePath(cleanBase + QStringLiteral(".onnx"));
	const QString dstJson = dstModel + QStringLiteral(".json");

	if (QFileInfo(dstModel).canonicalFilePath() != fi.canonicalFilePath()) {
		QFile::remove(dstModel);
		if (!QFile::copy(onnxPath, dstModel)) {
			if (errorOut) *errorOut = QStringLiteral("No se pudo copiar el archivo .onnx a la carpeta de voces.");
			return false;
		}
	}
	if (QFileInfo(dstJson).canonicalFilePath() != QFileInfo(srcJson).canonicalFilePath()) {
		QFile::remove(dstJson);
		if (!QFile::copy(srcJson, dstJson)) {
			if (errorOut) *errorOut = QStringLiteral("No se pudo copiar el archivo .onnx.json.");
			return false;
		}
	}

	sanitizeSingleOnnxJson(dstJson);
	const QString newId = QStringLiteral("custom:") + cleanBase;
	if (createdIdOut) *createdIdOut = newId;
	m_voiceId = newId;
	emit voicesChanged();
	emit statusMessage(QStringLiteral("Voz personalizada '%1' instalada").arg(cleanBase), false);
	return true;
}

bool DurianTtsEngine::removeVoice(const QString &voiceId)
{
	for (const TtsVoiceInfo &v : availableVoices()) {
		if (v.id == voiceId && (v.kind == "piper" || v.kind == "custom")) {
			QFile::remove(v.modelPath);
			QFile::remove(v.configPath);
			emit voicesChanged();
			return true;
		}
	}
	return false;
}

void DurianTtsEngine::downloadUrlToFile(const QString &url, const QString &destPath, const QString &voiceId,
					const QString &stageLabel, std::function<void(bool, const QString &)> onDone)
{
	QNetworkRequest req{QUrl(url)};
	req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
	QNetworkReply *reply = m_dlNet->get(req);

	connect(reply, &QNetworkReply::downloadProgress, this, [this, voiceId, stageLabel](qint64 recv, qint64 total) {
		const int pct = (total > 0) ? static_cast<int>((recv * 100) / total) : 0;
		emit downloadProgress(voiceId, std::clamp(pct, 0, 100), stageLabel);
	});

	connect(reply, &QNetworkReply::finished, this, [reply, destPath, onDone = std::move(onDone)]() {
		const auto err = reply->error();
		const QString errStr = reply->errorString();
		const QByteArray bytes = reply->readAll();
		reply->deleteLater();

		if (err != QNetworkReply::NoError || bytes.isEmpty()) {
			onDone(false, QStringLiteral("Error descargando: %1").arg(errStr));
			return;
		}
		QDir().mkpath(QFileInfo(destPath).absolutePath());
		QFile f(destPath);
		if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			onDone(false, QStringLiteral("No se pudo escribir %1").arg(destPath));
			return;
		}
		f.write(bytes);
		f.close();
		onDone(true, {});
	});
}

void DurianTtsEngine::ensurePiperBinaryThenDownload(const TtsVoiceInfo &voice)
{
	const QString root = piperRootDir();
	QDir().mkpath(root);
	QDir().mkpath(customVoicesDir());

	auto downloadModel = [this, voice]() {
		const QString shortKey = voice.id.mid(6);
		const QString dstModel = QDir(customVoicesDir()).filePath(shortKey + QStringLiteral(".onnx"));
		const QString dstJson = dstModel + QStringLiteral(".json");

		downloadUrlToFile(
			voice.onnxUrl, dstModel, voice.id, QStringLiteral("Descargando modelo neuronal..."),
			[this, voice, dstJson](bool ok, const QString &err) {
				if (!ok) {
					m_downloading = false;
					emit downloadFinished(voice.id, false, err);
					return;
				}
				downloadUrlToFile(
					voice.jsonUrl, dstJson, voice.id, QStringLiteral("Descargando configuración..."),
					[this, voice, dstJson](bool ok2, const QString &err2) {
						m_downloading = false;
						if (!ok2) {
							emit downloadFinished(voice.id, false, err2);
							return;
						}
						sanitizeSingleOnnxJson(dstJson);
						m_voiceId = voice.id;
						emit voicesChanged();
						emit downloadFinished(voice.id, true,
								      QStringLiteral("Voz '%1' instalada y lista").arg(voice.displayName));
					});
			});
	};

	if (isPiperBinaryInstalled()) {
		downloadModel();
		return;
	}

	const QString zipPath = QDir(root).filePath(QStringLiteral("piper.zip"));
	downloadUrlToFile(
		QString::fromUtf8(kPiperZipUrl), zipPath, voice.id, QStringLiteral("Descargando motor Piper..."),
		[this, voice, zipPath, root, downloadModel](bool ok, const QString &err) {
			if (!ok) {
				m_downloading = false;
				emit downloadFinished(voice.id, false, err);
				return;
			}
			emit downloadProgress(voice.id, 95, QStringLiteral("Extrayendo motor Piper..."));
			auto *unzip = new QProcess(this);
			connect(unzip, &QProcess::finished, this,
				[this, unzip, zipPath, voice, downloadModel](int exitCode, QProcess::ExitStatus) {
					unzip->deleteLater();
					QFile::remove(zipPath);
					if (exitCode != 0 || !isPiperBinaryInstalled()) {
						m_downloading = false;
						emit downloadFinished(voice.id, false,
								      QStringLiteral("No se pudo extraer piper.zip"));
						return;
					}
					downloadModel();
				});
			unzip->start(QStringLiteral("powershell"),
				     {QStringLiteral("-NoProfile"), QStringLiteral("-Command"),
				      QStringLiteral("Expand-Archive -Path '%1' -DestinationPath '%2' -Force")
					      .arg(zipPath, root)});
		});
}

void DurianTtsEngine::installCatalogVoice(const QString &catalogId)
{
	if (m_downloading) {
		emit downloadFinished(catalogId, false, QStringLiteral("Ya hay una descarga en curso."));
		return;
	}
	for (const TtsVoiceInfo &v : catalogVoices()) {
		if (v.id == catalogId) {
			m_downloading = true;
			ensurePiperBinaryThenDownload(v);
			return;
		}
	}
	emit downloadFinished(catalogId, false, QStringLiteral("Voz no encontrada en el catálogo."));
}

void DurianTtsEngine::enqueueChatMessage(const QString &author, const QString &text, bool isEvent)
{
	if (!m_enabled) {
		return;
	}
	if (isEvent && !m_readEvents) {
		return;
	}
	const QString trimmed = text.trimmed();
	if (trimmed.isEmpty()) {
		return;
	}
	if (!isEvent && m_ignoreCommands && trimmed.startsWith('!')) {
		return;
	}

	const QString cleanText = sanitizeForSpeech(trimmed);
	if (cleanText.isEmpty()) {
		return;
	}

	QString phrase;
	if (m_readAuthor && !author.trimmed().isEmpty()) {
		phrase = isEvent ? QStringLiteral("%1. %2").arg(author.trimmed(), cleanText)
				 : QStringLiteral("%1 dice: %2").arg(author.trimmed(), cleanText);
	} else {
		phrase = cleanText;
	}

	speakDirect(phrase);
}

void DurianTtsEngine::speakDirect(const QString &text)
{
	const QString clean = sanitizeForSpeech(text);
	if (clean.isEmpty()) {
		return;
	}
	while (m_queue.size() >= kMaxQueueItems) {
		m_queue.dequeue();
	}
	m_queue.enqueue(TtsJob{clean});
	if (!m_busy) {
		processNext();
	}
}

void DurianTtsEngine::cleanupTempWav()
{
	if (!m_activeTempWav.isEmpty()) {
		QFile::remove(m_activeTempWav);
		m_activeTempWav.clear();
	}
}

void DurianTtsEngine::stopAndClear()
{
	m_queue.clear();
	m_watchdogTimer->stop();
	m_playbackStarted = false;
	m_cancelAudio.store(true, std::memory_order_release);

	if (m_piperProc) {
		m_piperProc->disconnect(this);
		m_piperProc->kill();
		m_piperProc->deleteLater();
		m_piperProc = nullptr;
	}
	if (m_player) {
		m_player->stop();
		m_player->setSource(QUrl());
	}
	cleanupTempWav();
	if (m_busy) {
		m_busy = false;
		emit speakingChanged(false);
	}
}

void DurianTtsEngine::processNext()
{
	if (m_busy || m_queue.isEmpty()) {
		return;
	}
	const TtsJob job = m_queue.dequeue();
	m_busy = true;
	m_playbackStarted = false;
	m_watchdogTimer->start(kJobWatchdogMs);
	emit speakingChanged(true);

	// 1. Explicit Windows SAPI5 voice selected
	if (m_voiceId.startsWith(QStringLiteral("sapi:"))) {
		const QString sapiName = m_voiceId.mid(5);
		emit statusMessage(QStringLiteral("Leyendo con Windows (%1)").arg(sapiName == "default" ? "Sistema" : sapiName),
				   false);
		playWithSystemVoice(job.text, sapiName == "default" ? QString() : sapiName);
		return;
	}

	// 2. Installed local Piper voice (catalog or custom .onnx) -> direct QProcess (fast & reliable!)
	const QVector<TtsVoiceInfo> installed = availableVoices();
	for (const TtsVoiceInfo &v : installed) {
		if (v.id == m_voiceId && (v.kind == "piper" || v.kind == "custom") && isPiperBinaryInstalled()) {
			emit statusMessage(QStringLiteral("Sintetizando con %1...").arg(v.displayName), false);
			playWithLocalPiper(job.text, v.modelPath, v.configPath);
			return;
		}
	}

	// 3. Fallback: try durian-engine /api/tts/piper for es/en (auto-downloads piper.exe + default model)
	if (m_api && m_api->isEngineReady() && m_voiceId.startsWith(QStringLiteral("piper:"))) {
		const QString lang = m_voiceId.contains(QStringLiteral("en_")) ? QStringLiteral("en") : QStringLiteral("es");
		emit statusMessage(QStringLiteral("Preparando Piper (%1)...").arg(lang.toUpper()), false);
		playWithBackendPiper(job.text, lang);
		return;
	}

	// 4. Final fallback: Windows SAPI5
	emit statusMessage(QStringLiteral("Voz Piper no instalada aún; usando Windows"), true);
	playWithSystemVoice(job.text);
}

void DurianTtsEngine::playWithLocalPiper(const QString &text, const QString &modelPath, const QString &configPath)
{
	const QString root = piperRootDir();
	const QString exe = piperExePath(root);
	const QString espeakDir = QDir(root).filePath(QStringLiteral("piper/espeak-ng-data"));

	sanitizeSingleOnnxJson(configPath);
	cleanupTempWav();

	const QString tmpWav = QDir::temp().filePath(
		QStringLiteral("durian_tts_%1.wav").arg(QUuid::createUuid().toString(QUuid::Id128)));
	m_activeTempWav = tmpWav;

	if (m_piperProc) {
		m_piperProc->disconnect(this);
		m_piperProc->kill();
		m_piperProc->deleteLater();
	}

	m_piperProc = new QProcess(this);
	m_piperProc->setWorkingDirectory(QFileInfo(exe).absolutePath());

	QStringList args;
	args << QStringLiteral("-m") << modelPath << QStringLiteral("-c") << configPath << QStringLiteral("-f") << tmpWav;
	if (QDir(espeakDir).exists()) {
		args << QStringLiteral("--espeak_data") << espeakDir;
	}

	connect(m_piperProc, &QProcess::finished, this,
		[this, tmpWav, text](int exitCode, QProcess::ExitStatus exitStatus) {
			const QByteArray stderrBytes = m_piperProc ? m_piperProc->readAllStandardError() : QByteArray();
			if (m_piperProc) {
				m_piperProc->deleteLater();
				m_piperProc = nullptr;
			}
			if (exitStatus != QProcess::NormalExit || exitCode != 0 || !QFileInfo::exists(tmpWav) ||
			    QFileInfo(tmpWav).size() < 44) {
				blog(LOG_WARNING, "[durian-tts] Local piper.exe failed (code=%d): %s", exitCode,
				     stderrBytes.constData());
				emit statusMessage(QStringLiteral("Piper falló (código %1), usando Windows").arg(exitCode), true);
				cleanupTempWav();
				playWithSystemVoice(text);
				return;
			}
			playWavFile(tmpWav);
		});

	connect(m_piperProc, &QProcess::errorOccurred, this, [this, text](QProcess::ProcessError err) {
		blog(LOG_WARNING, "[durian-tts] QProcess error running piper.exe: %d", static_cast<int>(err));
		if (m_piperProc) {
			m_piperProc->deleteLater();
			m_piperProc = nullptr;
		}
		cleanupTempWav();
		playWithSystemVoice(text);
	});

	m_piperProc->start(exe, args);
	if (m_piperProc->waitForStarted(3000)) {
		QByteArray utf8 = text.toUtf8();
		utf8.append('\n');
		m_piperProc->write(utf8);
		m_piperProc->closeWriteChannel();
	} else {
		blog(LOG_WARNING, "[durian-tts] Timed out starting piper.exe");
		m_piperProc->deleteLater();
		m_piperProc = nullptr;
		cleanupTempWav();
		playWithSystemVoice(text);
	}
}

void DurianTtsEngine::playWithBackendPiper(const QString &text, const QString &lang)
{
	sanitizeAllPiperConfigs(piperRootDir());
	const QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(text));
	const QString path = QStringLiteral("/api/tts/piper?text=%1&lang=%2").arg(encoded, lang);

	QNetworkReply *reply = m_api->get(path);
	connect(reply, &QNetworkReply::finished, this, [this, reply, text]() {
		const auto err = reply->error();
		const QByteArray wav = reply->readAll();
		reply->deleteLater();

		if (err != QNetworkReply::NoError || wav.size() < 44) {
			sanitizeAllPiperConfigs(piperRootDir());
			blog(LOG_WARNING, "[durian-tts] Backend Piper failed (%d bytes), falling back to Windows.",
			     static_cast<int>(wav.size()));
			playWithSystemVoice(text);
			return;
		}
		cleanupTempWav();
		const QString tmpWav = QDir::temp().filePath(
			QStringLiteral("durian_tts_%1.wav").arg(QUuid::createUuid().toString(QUuid::Id128)));
		QFile f(tmpWav);
		if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			playWithSystemVoice(text);
			return;
		}
		f.write(wav);
		f.close();
		m_activeTempWav = tmpWav;
		emit voicesChanged();
		playWavFile(tmpWav);
	});
}

void DurianTtsEngine::playWavFile(const QString &wavFilePath)
{
#ifdef _WIN32
	// Direct Win32 waveOut PCM playback: 100% deterministic, zero WMF/QMediaPlayer stalls!
	QFile f(wavFilePath);
	if (!f.open(QIODevice::ReadOnly)) {
		blog(LOG_WARNING, "[durian-tts] Cannot open WAV file: %s", qPrintable(wavFilePath));
		finishCurrentJob();
		return;
	}
	const QByteArray raw = f.readAll();
	f.close();
	cleanupTempWav();

	if (raw.size() < 44 || raw.left(4) != "RIFF" || raw.mid(8, 4) != "WAVE") {
		blog(LOG_WARNING, "[durian-tts] Invalid WAV header (%d bytes)", static_cast<int>(raw.size()));
		finishCurrentJob();
		return;
	}

	uint16_t channels = 1;
	uint32_t sampleRate = 22050;
	uint16_t bitsPerSample = 16;
	int dataOffset = -1;
	int dataSize = 0;

	int pos = 12;
	while (pos + 8 <= raw.size()) {
		const QByteArray chunkId = raw.mid(pos, 4);
		uint32_t chunkSize = 0;
		std::memcpy(&chunkSize, raw.constData() + pos + 4, 4);
		pos += 8;
		if (chunkId == "fmt " && chunkSize >= 16 && pos + 16 <= raw.size()) {
			std::memcpy(&channels, raw.constData() + pos + 2, 2);
			std::memcpy(&sampleRate, raw.constData() + pos + 4, 4);
			std::memcpy(&bitsPerSample, raw.constData() + pos + 14, 2);
		} else if (chunkId == "data") {
			dataOffset = pos;
			dataSize = std::min<int>(static_cast<int>(chunkSize), raw.size() - pos);
			break;
		}
		pos += static_cast<int>(chunkSize) + (chunkSize & 1u);
	}

	if (dataOffset < 0 || dataSize <= 0 || bitsPerSample != 16 || channels == 0 || sampleRate == 0) {
		blog(LOG_WARNING, "[durian-tts] Unsupported WAV format (ch=%u sr=%u bits=%u)", channels, sampleRate,
		     bitsPerSample);
		finishCurrentJob();
		return;
	}

	QByteArray pcm = raw.mid(dataOffset, dataSize);
	const float gain = static_cast<float>(std::clamp(m_volumePercent, 0, 100)) / 100.0f;
	if (gain < 0.999f) {
		auto *samples = reinterpret_cast<int16_t *>(pcm.data());
		const int count = pcm.size() / 2;
		for (int i = 0; i < count; ++i) {
			samples[i] = static_cast<int16_t>(std::clamp(std::lround(samples[i] * gain), -32768L, 32767L));
		}
	}

	const uint32_t adjSampleRate =
		static_cast<uint32_t>(std::clamp<long>(std::lround(sampleRate * m_rate), 8000L, 96000L));
	m_cancelAudio.store(false, std::memory_order_release);

	QPointer<DurianTtsEngine> guard(this);
	std::thread([guard, pcm = std::move(pcm), channels, adjSampleRate, bitsPerSample]() mutable {
		WAVEFORMATEX wfx{};
		wfx.wFormatTag = WAVE_FORMAT_PCM;
		wfx.nChannels = channels;
		wfx.nSamplesPerSec = adjSampleRate;
		wfx.wBitsPerSample = bitsPerSample;
		wfx.nBlockAlign = static_cast<WORD>((channels * bitsPerSample) / 8);
		wfx.nAvgBytesPerSec = adjSampleRate * wfx.nBlockAlign;

		HANDLE doneEv = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		HWAVEOUT hOut = nullptr;
		if (doneEv &&
		    waveOutOpen(&hOut, WAVE_MAPPER, &wfx, reinterpret_cast<DWORD_PTR>(doneEv), 0, CALLBACK_EVENT) ==
			    MMSYSERR_NOERROR) {
			WAVEHDR hdr{};
			hdr.lpData = pcm.data();
			hdr.dwBufferLength = static_cast<DWORD>(pcm.size());
			if (waveOutPrepareHeader(hOut, &hdr, sizeof(hdr)) == MMSYSERR_NOERROR) {
				ResetEvent(doneEv);
				if (waveOutWrite(hOut, &hdr, sizeof(hdr)) == MMSYSERR_NOERROR) {
					while ((hdr.dwFlags & WHDR_DONE) == 0) {
						if (!guard || guard->m_cancelAudio.load(std::memory_order_acquire)) {
							waveOutReset(hOut);
							break;
						}
						WaitForSingleObject(doneEv, 30);
					}
				}
				waveOutUnprepareHeader(hOut, &hdr, sizeof(hdr));
			}
			waveOutClose(hOut);
		}
		if (doneEv) CloseHandle(doneEv);

		if (guard) {
			QMetaObject::invokeMethod(
				guard.data(),
				[guard]() {
					if (guard) guard->finishCurrentJob();
				},
				Qt::QueuedConnection);
		}
	}).detach();
#else
	if (!m_player) {
		finishCurrentJob();
		return;
	}
	m_playbackStarted = false;
	m_player->stop();
	m_player->setSource(QUrl());

	m_audioOut->setVolume(static_cast<float>(m_volumePercent) / 100.0f);
	m_player->setPlaybackRate(m_rate);
	m_player->setSource(QUrl::fromLocalFile(wavFilePath));
	m_player->play();
#endif
}

void DurianTtsEngine::playWithSystemVoice(const QString &text, const QString &sapiVoiceName)
{
#ifdef _WIN32
	const std::wstring wtext = text.toStdWString();
	const QString targetName = sapiVoiceName;
	const USHORT vol = static_cast<USHORT>(std::clamp(m_volumePercent, 0, 100));
	const long sapiRate = static_cast<long>(std::lround((m_rate - 1.0) * 6.0));

	QPointer<DurianTtsEngine> guard(this);
	std::thread([guard, wtext, targetName, vol, sapiRate]() {
		const HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		ISpVoice *voice = nullptr;
		if (SUCCEEDED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice,
					       reinterpret_cast<void **>(&voice))) &&
		    voice) {
			// Select requested SAPI5 voice by description if specified
			if (!targetName.isEmpty()) {
				ISpObjectTokenCategory *cat = nullptr;
				if (SUCCEEDED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL,
							       IID_ISpObjectTokenCategory,
							       reinterpret_cast<void **>(&cat))) &&
				    cat) {
					if (SUCCEEDED(cat->SetId(SPCAT_VOICES, FALSE))) {
						IEnumSpObjectTokens *enumTokens = nullptr;
						if (SUCCEEDED(cat->EnumTokens(nullptr, nullptr, &enumTokens)) &&
						    enumTokens) {
							ISpObjectToken *tok = nullptr;
							while (enumTokens->Next(1, &tok, nullptr) == S_OK && tok) {
								WCHAR *desc = nullptr;
								if (SUCCEEDED(tok->GetStringValue(nullptr, &desc)) &&
								    desc) {
									const QString name =
										QString::fromWCharArray(desc).trimmed();
									CoTaskMemFree(desc);
									if (name.compare(targetName,
											 Qt::CaseInsensitive) == 0) {
										voice->SetVoice(tok);
										tok->Release();
										break;
									}
								}
								tok->Release();
							}
							enumTokens->Release();
						}
					}
					cat->Release();
				}
			}
			voice->SetVolume(vol);
			voice->SetRate(std::clamp<long>(sapiRate, -10, 10));
			voice->Speak(wtext.c_str(), SPF_IS_NOT_XML, nullptr);
			voice->Release();
		}
		if (SUCCEEDED(hrInit)) {
			CoUninitialize();
		}
		if (guard) {
			QMetaObject::invokeMethod(
				guard.data(),
				[guard]() {
					if (guard) guard->finishCurrentJob();
				},
				Qt::QueuedConnection);
		}
	}).detach();
#else
	Q_UNUSED(text);
	Q_UNUSED(sapiVoiceName);
	finishCurrentJob();
#endif
}

void DurianTtsEngine::finishCurrentJob()
{
	if (!m_busy) return;
	m_watchdogTimer->stop();
	m_playbackStarted = false;
	if (m_player) {
		m_player->setSource(QUrl());
	}
	cleanupTempWav();
	m_busy = false;
	if (!m_queue.isEmpty()) {
		processNext();
	} else {
		emit speakingChanged(false);
	}
}

} // namespace durian
