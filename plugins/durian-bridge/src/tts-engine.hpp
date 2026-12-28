/******************************************************************************
    Durian Streaming Studio — Native Qt 6 TTS Engine
    Direct Piper Neural (catalog + custom .onnx) + Windows SAPI5 voice selection
    Deadlock-free temp-WAV playback, watchdog timer, volume, rate & filters
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QAudioOutput>
#include <QByteArray>
#include <QMediaPlayer>
#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <QQueue>
#include <QString>
#include <QTimer>
#include <QVector>
#include <atomic>
#include <functional>

namespace durian {

class DurianApiClient;

struct TtsVoiceInfo {
	QString id;          // e.g. "piper:es_ES-davefx-medium", "custom:mi_voz", "sapi:Microsoft Helena Desktop"
	QString displayName; // Human-readable label
	QString language;    // e.g. "ES-ES", "ES-MX", "EN-US", "Windows"
	QString kind;        // "piper" | "custom" | "sapi"
	QString modelPath;   // Local .onnx path (for piper/custom)
	QString configPath;  // Local .onnx.json path (for piper/custom)
	QString onnxUrl;     // HuggingFace download URL (for catalog piper voices)
	QString jsonUrl;     // HuggingFace config URL (for catalog piper voices)
	QString sizeHint;    // e.g. "~63 MB"
	bool installed = false;
};

class DurianTtsEngine : public QObject {
	Q_OBJECT

public:
	explicit DurianTtsEngine(DurianApiClient *api, QObject *parent = nullptr);
	~DurianTtsEngine() override;

	void setEnabled(bool enabled);
	bool isEnabled() const { return m_enabled; }

	void setVoiceId(const QString &voiceId);
	QString voiceId() const { return m_voiceId; }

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

	// Voice catalog, custom .onnx import & Windows SAPI5 discovery
	QVector<TtsVoiceInfo> availableVoices() const;
	QVector<TtsVoiceInfo> catalogVoices() const;
	bool isPiperBinaryInstalled() const;
	QString piperRootDir() const;
	QString customVoicesDir() const;

	void installCatalogVoice(const QString &catalogId);
	bool importCustomOnnxVoice(const QString &onnxPath, const QString &displayName, QString *errorOut = nullptr,
				   QString *createdIdOut = nullptr);
	bool removeVoice(const QString &voiceId);

	void enqueueChatMessage(const QString &author, const QString &text, bool isEvent = false);
	void speakDirect(const QString &text);
	void stopAndClear();

signals:
	void speakingChanged(bool speaking);
	void statusMessage(const QString &msg, bool isError);
	void voicesChanged();
	void downloadProgress(const QString &voiceId, int percent, const QString &stage);
	void downloadFinished(const QString &voiceId, bool ok, const QString &message);

private:
	struct TtsJob {
		QString text;
	};

	static QString sanitizeForSpeech(const QString &raw);
	static bool sanitizeSingleOnnxJson(const QString &jsonPath);
	static bool sanitizeAllPiperConfigs(const QString &rootDir);
	static QString piperExePath(const QString &rootDir);
	static QVector<TtsVoiceInfo> enumerateSystemVoices();

	void processNext();
	void playWithLocalPiper(const QString &text, const QString &modelPath, const QString &configPath);
	void playWithBackendPiper(const QString &text, const QString &lang);
	void playWavFile(const QString &wavFilePath);
	void playWithSystemVoice(const QString &text, const QString &sapiVoiceName = {});
	void finishCurrentJob();
	void cleanupTempWav();
	void ensurePiperBinaryThenDownload(const TtsVoiceInfo &voice);
	void downloadUrlToFile(const QString &url, const QString &destPath, const QString &voiceId,
			       const QString &stageLabel, std::function<void(bool, const QString &)> onDone);

	DurianApiClient *m_api = nullptr;
	QNetworkAccessManager *m_dlNet = nullptr;
	QMediaPlayer *m_player = nullptr;
	QAudioOutput *m_audioOut = nullptr;
	QProcess *m_piperProc = nullptr;
	QTimer *m_watchdogTimer = nullptr;

	QString m_activeTempWav;
	bool m_playbackStarted = false;
	bool m_downloading = false;
	std::atomic<bool> m_cancelAudio{false};

	QQueue<TtsJob> m_queue;
	bool m_busy = false;

	bool m_enabled = false;
	QString m_voiceId = QStringLiteral("piper:es_ES-davefx-medium");
	int m_volumePercent = 85;
	double m_rate = 1.0;
	bool m_readAuthor = true;
	bool m_readEvents = true;
	bool m_ignoreCommands = true;
};

} // namespace durian
