/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Broadcast Control Desk
    ("Durian: Gestor del Stream" — compact audiovisual control center)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <obs-frontend-api.h>

#include <QComboBox>
#include <QCompleter>
#include <QElapsedTimer>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QString>
#include <QStringListModel>
#include <QTimer>
#include <QWidget>

#include <cstdint>
#include <functional>

namespace durian {

class DurianApiClient;

class StreamManagerDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit StreamManagerDockWidget(DurianApiClient *api, std::function<void()> onToggleTransparentChat,
					 QWidget *parent = nullptr);
	~StreamManagerDockWidget() override;

private slots:
	void pollObsTelemetry();
	void pollBackendHud();
	void refreshScenes();
	void refreshAudioControls();
	void applyStreamMetadata();
	void searchTwitchCategories();
	void loadYouTubeCategories();

private:
	static void onObsFrontendEvent(enum obs_frontend_event event, void *data);
	void handleObsEvent(enum obs_frontend_event event);
	void syncObsStateButtons();
	void toggleStreaming();
	void toggleRecording();
	void triggerSaveReplay();
	void toggleStudioMode();
	void triggerTransition();
	void toggleAudioSourceMute(const QString &sourceName, QPushButton *btn, const QString &activeLabel,
				   const QString &mutedLabel);
	void toggleAudioDucking();
	void applyAudioDuckingPreset();
	void flashStatus(const QString &msg, bool isAlert = false);
	QString formatDuration(qint64 totalSeconds) const;

	DurianApiClient *m_api = nullptr;
	std::function<void()> m_onToggleTransparentChat;

	// Tally header
	QWidget *m_tallyBar = nullptr;
	QLabel *m_livePill = nullptr;
	QLabel *m_uptimeLabel = nullptr;
	QLabel *m_recBadge = nullptr;
	QLabel *m_replayBadge = nullptr;

	// Telemetry 2x2 KPI cards
	QLabel *m_viewersVal = nullptr;
	QLabel *m_viewersSub = nullptr;
	QLabel *m_fpsVal = nullptr;
	QLabel *m_bitrateVal = nullptr;
	QLabel *m_droppedVal = nullptr;

	// Large broadcast control buttons
	QPushButton *m_streamBtn = nullptr;
	QPushButton *m_recordBtn = nullptr;
	QPushButton *m_replayBtn = nullptr;
	QPushButton *m_studioModeBtn = nullptr;
	QPushButton *m_transitionBtn = nullptr;
	QPushButton *m_chatBtn = nullptr;

	// Audio mute quick buttons & 1-click Audio Ducking
	QPushButton *m_micBtn = nullptr;
	QPushButton *m_desktopBtn = nullptr;
	QPushButton *m_duckBtn = nullptr;
	QComboBox *m_duckPresetCombo = nullptr;
	bool m_duckingActive = false;
	QString m_micSourceName;
	QString m_desktopSourceName;

	// Scenes grid
	QWidget *m_scenesContainer = nullptr;
	QGridLayout *m_scenesGrid = nullptr;
	QString m_lastSceneSignature;

	// Stream metadata (Title + Twitch Category autocomplete + YouTube Category)
	QLineEdit *m_titleEdit = nullptr;
	QLineEdit *m_gameEdit = nullptr;
	QCompleter *m_gameCompleter = nullptr;
	QStringListModel *m_gameModel = nullptr;
	QTimer *m_gameSearchTimer = nullptr;
	QComboBox *m_ytCategoryCombo = nullptr;
	QPushButton *m_applyMetaBtn = nullptr;
	bool m_metaLoadedOnce = false;
	bool m_ytCategoriesLoaded = false;
	bool m_suppressGameSearch = false;

	// Status toast
	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusTimer = nullptr;

	// Timers & state tracking
	QTimer *m_obsTimer = nullptr;
	QTimer *m_audioTimer = nullptr;
	QTimer *m_hudTimer = nullptr;
	QElapsedTimer m_streamClock;
	bool m_wasStreaming = false;
	uint64_t m_prevBytesSent = 0;
	qint64 m_prevBytesTimeMs = 0;
	int m_lastFpsTier = -1;     // 0=bad, 1=warn, 2=good
	int m_lastDroppedTier = -1; // 0=idle, 1=good, 2=warn, 3=bad
};

} // namespace durian
