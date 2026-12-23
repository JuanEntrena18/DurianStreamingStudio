/******************************************************************************
    Durian Streaming Studio — Native Qt 6 TTS Engine (Piper Neural + Win SAPI)
    Sequential queue, volume, playback rate, URL/command filtering
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "tts-engine.hpp"
#include "durian-api-client.hpp"

#include <obs.h>

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QNetworkReply>
#include <QPointer>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sapi.h>
#endif

namespace durian {

namespace {
constexpr int kMaxQueueItems = 5;
constexpr int kMaxSpeechChars = 220;
} // namespace

DurianTtsEngine::DurianTtsEngine(DurianApiClient *api, QObject *parent) : QObject(parent), m_api(api)
{
	m_audioOut = new QAudioOutput(this);
	m_audioOut->setVolume(static_cast<float>(m_volumePercent) / 100.0f);

	m_player = new QMediaPlayer(this);
	m_player->setAudioOutput(m_audioOut);

	connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus st) {
		if (st == QMediaPlayer::EndOfMedia || st == QMediaPlayer::InvalidMedia) {
			finishCurrentJob();
		}
	});
	connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &err) {
		blog(LOG_WARNING, "[durian-tts] QMediaPlayer error: %s", qPrintable(err));
		finishCurrentJob();
	});
}

DurianTtsEngine::~DurianTtsEngine()
{
	stopAndClear();
}

void DurianTtsEngine::setEnabled(bool enabled)
{
	m_enabled = enabled;
	if (!enabled) {
		stopAndClear();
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
	// Strip URLs so TTS doesn't spell out https://...
	static const QRegularExpression urlRe(QStringLiteral(R"(https?://\S+)"));
	s.replace(urlRe, QStringLiteral("enlace"));
	s = s.simplified();
	if (s.size() > kMaxSpeechChars) {
		s = s.left(kMaxSpeechChars);
	}
	return s;
}

bool DurianTtsEngine::sanitizePiperConfigFiles()
{
	// Piper 2023.11.14-2 crashes (0xC0000409) if phoneme_id_map in *.onnx.json contains
	// multi-codepoint keys (such as 'aɪ', 'aʊ', 'ɔɪ', 'eɪ', 'oʊ' in es_ES-davefx-medium.onnx.json).
	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	const QString piperDirPath = QDir(appDataRoot).filePath(QStringLiteral("../DurianStreamingStudio/data/piper"));
	QDir piperDir(piperDirPath);
	if (!piperDir.exists()) {
		return false;
	}

	bool patchedAny = false;
	const QStringList jsonFiles = piperDir.entryList({QStringLiteral("*.onnx.json")}, QDir::Files);
	for (const QString &fileName : jsonFiles) {
		const QString fullPath = piperDir.filePath(fileName);
		QFile f(fullPath);
		if (!f.open(QIODevice::ReadOnly)) {
			continue;
		}
		const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
		f.close();
		if (!doc.isObject()) {
			continue;
		}
		QJsonObject root = doc.object();
		QJsonObject pmap = root.value(QStringLiteral("phoneme_id_map")).toObject();
		if (pmap.isEmpty()) {
			continue;
		}

		QStringList badKeys;
		for (auto it = pmap.constBegin(); it != pmap.constEnd(); ++it) {
			const QList<uint> ucs4 = it.key().toUcs4();
			if (ucs4.size() != 1) {
				badKeys.push_back(it.key());
			}
		}
		if (badKeys.isEmpty()) {
			continue;
		}

		for (const QString &k : badKeys) {
			pmap.remove(k);
		}
		root.insert(QStringLiteral("phoneme_id_map"), pmap);

		if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
			f.close();
			patchedAny = true;
			blog(LOG_INFO, "[durian-tts] Sanitized %d multi-codepoint phoneme keys in %s",
			     static_cast<int>(badKeys.size()), qPrintable(fileName));
		}
	}
	return patchedAny;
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

void DurianTtsEngine::stopAndClear()
{
	m_queue.clear();
	if (m_player) {
		m_player->stop();
		m_player->setSourceDevice(nullptr);
	}
	if (m_wavBuffer) {
		m_wavBuffer->close();
		m_wavBuffer->deleteLater();
		m_wavBuffer = nullptr;
	}
	m_wavData.clear();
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
	emit speakingChanged(true);

	if (m_voiceMode == TtsVoiceMode::SystemVoice || !m_api || !m_api->isEngineReady()) {
		playWithSystemVoice(job.text);
		return;
	}

	const QString lang = (m_voiceMode == TtsVoiceMode::PiperEn) ? QStringLiteral("en") : QStringLiteral("es");
	playWithPiper(job.text, lang);
}

void DurianTtsEngine::playWithPiper(const QString &text, const QString &lang, bool allowRetry)
{
	if (allowRetry) {
		sanitizePiperConfigFiles();
	}

	const QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(text));
	const QString path = QStringLiteral("/api/tts/piper?text=%1&lang=%2").arg(encoded, lang);

	QNetworkReply *reply = m_api->get(path);
	connect(reply, &QNetworkReply::finished, this, [this, reply, text, lang, allowRetry]() {
		const auto err = reply->error();
		const QByteArray wav = reply->readAll();
		reply->deleteLater();

		if (err != QNetworkReply::NoError || wav.size() < 44) {
			// If Piper just downloaded a fresh *.onnx.json with multi-codepoint keys, sanitize & retry once!
			if (allowRetry && sanitizePiperConfigFiles()) {
				blog(LOG_INFO, "[durian-tts] Retrying Piper after sanitizing downloaded voice config.");
				playWithPiper(text, lang, false);
				return;
			}
			blog(LOG_WARNING, "[durian-tts] Piper request failed (%d bytes), falling back to system voice.",
			     static_cast<int>(wav.size()));
			playWithSystemVoice(text);
			return;
		}
		playWavBytes(wav);
	});
}

void DurianTtsEngine::playWavBytes(const QByteArray &wavData)
{
	if (!m_player) {
		finishCurrentJob();
		return;
	}
	m_player->stop();
	m_player->setSourceDevice(nullptr);
	if (m_wavBuffer) {
		m_wavBuffer->close();
		m_wavBuffer->deleteLater();
		m_wavBuffer = nullptr;
	}

	m_wavData = wavData;
	m_wavBuffer = new QBuffer(&m_wavData, this);
	m_wavBuffer->open(QIODevice::ReadOnly);

	m_audioOut->setVolume(static_cast<float>(m_volumePercent) / 100.0f);
	m_player->setPlaybackRate(m_rate);
	m_player->setSourceDevice(m_wavBuffer, QUrl(QStringLiteral("tts.wav")));
	m_player->play();
}

void DurianTtsEngine::playWithSystemVoice(const QString &text)
{
#ifdef _WIN32
	const std::wstring wtext = text.toStdWString();
	const USHORT vol = static_cast<USHORT>(std::clamp(m_volumePercent, 0, 100));
	// Map 0.75..1.75 playback rate to SAPI5 rate (-3..+5)
	const long sapiRate = static_cast<long>(std::lround((m_rate - 1.0) * 6.0));

	QPointer<DurianTtsEngine> guard(this);
	std::thread([guard, wtext, vol, sapiRate]() {
		const HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		ISpVoice *voice = nullptr;
		if (SUCCEEDED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice,
					       reinterpret_cast<void **>(&voice))) &&
		    voice) {
			voice->SetVolume(vol);
			voice->SetRate(std::clamp<long>(sapiRate, -10, 10));
			voice->Speak(wtext.c_str(), SPF_IS_NOT_XML, nullptr);
			voice->Release();
		}
		if (SUCCEEDED(hrInit)) {
			CoUninitialize();
		}
		if (guard) {
			QMetaObject::invokeMethod(guard.data(), [guard]() {
				if (guard) guard->finishCurrentJob();
			}, Qt::QueuedConnection);
		}
	}).detach();
#else
	Q_UNUSED(text);
	finishCurrentJob();
#endif
}

void DurianTtsEngine::finishCurrentJob()
{
	m_busy = false;
	if (!m_queue.isEmpty()) {
		processNext();
	} else {
		emit speakingChanged(false);
	}
}

} // namespace durian
