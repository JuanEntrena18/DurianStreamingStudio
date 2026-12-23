/******************************************************************************
    Durian Streaming Studio — Native Qt 6 TTS Engine (Piper Neural + Win SAPI)
    Sequential queue, volume, playback rate, URL/command filtering
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QAudioOutput>
#include <QBuffer>
#include <QByteArray>
#include <QMediaPlayer>
#include <QObject>
#include <QQueue>
#include <QString>

namespace durian {

class DurianApiClient;

enum class TtsVoiceMode : int {
	PiperEs = 0,     // Local Piper Neural Spanish (es_ES-davefx-medium)
	PiperEn = 1,     // Local Piper Neural English (en_US-ryan-high)
	SystemVoice = 2, // Native OS TTS (Windows SAPI5)
};

class DurianTtsEngine : public QObject {
	Q_OBJECT

public:
	explicit DurianTtsEngine(DurianApiClient *api, QObject *parent = nullptr);
	~DurianTtsEngine() override;

	void setEnabled(bool enabled);
	bool isEnabled() const { return m_enabled; }

	void setVoiceMode(TtsVoiceMode mode) { m_voiceMode = mode; }
	TtsVoiceMode voiceMode() const { return m_voiceMode; }

	void setVolumePercent(int percent);
	int volumePercent() const { return m_volumePercent; }

	void setRate(double rate);
	double rate() const { return m_rate; }

	void setReadAuthor(bool on) { m_readAuthor = on; }
	bool readAuthor() const { return m_readAuthor; }

	void setReadEvents(bool on) { m_readEvents = on; }
	bool readEvents() const { return m_readEvents; }

	void setIgnoreCommands(bool on) { m_ignoreCommands = on; }
	bool ignoreCommands() const { return m_ignoreCommands; }

	void enqueueChatMessage(const QString &author, const QString &text, bool isEvent = false);
	void speakDirect(const QString &text);
	void stopAndClear();

signals:
	void speakingChanged(bool speaking);

private:
	struct TtsJob {
		QString text;
	};

	static QString sanitizeForSpeech(const QString &raw);
	static bool sanitizePiperConfigFiles();
	void processNext();
	void playWithPiper(const QString &text, const QString &lang, bool allowRetry = true);
	void playWavBytes(const QByteArray &wavData);
	void playWithSystemVoice(const QString &text);
	void finishCurrentJob();

	DurianApiClient *m_api = nullptr;
	QMediaPlayer *m_player = nullptr;
	QAudioOutput *m_audioOut = nullptr;
	QBuffer *m_wavBuffer = nullptr;
	QByteArray m_wavData;

	QQueue<TtsJob> m_queue;
	bool m_busy = false;

	bool m_enabled = false;
	TtsVoiceMode m_voiceMode = TtsVoiceMode::PiperEs;
	int m_volumePercent = 85;
	double m_rate = 1.0;
	bool m_readAuthor = true;
	bool m_readEvents = true;
	bool m_ignoreCommands = true;
};

} // namespace durian
