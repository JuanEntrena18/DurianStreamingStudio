/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Dock Manager (0 CEF Docks)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <obs.h>

#include <QObject>
#include <QPointer>
#include <QString>
#include <QVector>

namespace durian {

class ActivityFeedDockWidget;
class CommandsDockWidget;
class ConfigDockWidget;
class DurianApiClient;
class EngineManager;
class GitHubUpdater;
class GiveawayDockWidget;
class MultistreamChatDockWidget;
class MultistreamDockWidget;
class MultistreamManager;
class OnboardingDialog;
class OverlaysDockWidget;
class PredictionDockWidget;
class QuickActionsDockWidget;
class ScreenDrawDockWidget;
class SocialMediaDockWidget;
class SparkDockWidget;
class StatsDockWidget;
class StreamDeckBridge;
class StreamDeckDockWidget;
class StreamManagerDockWidget;
class TransparentChatWindow;
class VibeDockWidget;
class VibeFrameTap;

class DockManager : public QObject {
	Q_OBJECT

public:
	explicit DockManager(EngineManager *engine, DurianApiClient *api, MultistreamManager *multistream,
			     VibeFrameTap *vibeTap, QObject *parent = nullptr);
	~DockManager() override;

	void registerToolsMenu();
	void registerNativeDocks();
	void shutdownDocks();
	void setStreamDeckBridge(StreamDeckBridge *bridge) { m_streamDeck = bridge; }

	void openDockInBrowser(const QString &dockId);
	void revealDock(const QString &dockId);
	void toggleTransparentChat();
	void setTransparentChatOpen(bool open);
	void toggleScreenDraw();
	void clearScreenDraw();
	void showOnboardingDialog();
	void checkUpdates(bool interactive);

private:
	static void onToggleChatHotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed);
	static void onClickThroughHotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed);
	static void onToggleScreenDrawHotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed);
	static void onClearScreenDrawHotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed);
	static void onSaveHotkeys(obs_data_t *saveData, bool saving, void *data);
	QString buildDockUrl(const QString &dockParam) const;

	EngineManager *m_engine = nullptr;
	DurianApiClient *m_api = nullptr;
	MultistreamManager *m_multistream = nullptr;
	VibeFrameTap *m_vibeTap = nullptr;
	StreamDeckBridge *m_streamDeck = nullptr;

	TransparentChatWindow *m_transparentChat = nullptr;
	ActivityFeedDockWidget *m_activityDock = nullptr;
	MultistreamChatDockWidget *m_chatDock = nullptr;
	CommandsDockWidget *m_commandsDock = nullptr;
	ConfigDockWidget *m_configDock = nullptr;
	GiveawayDockWidget *m_giveawayDock = nullptr;
	PredictionDockWidget *m_predictionDock = nullptr;
	OverlaysDockWidget *m_overlaysDock = nullptr;
	VibeDockWidget *m_vibeDock = nullptr;
	QuickActionsDockWidget *m_quickActionsDock = nullptr;
	ScreenDrawDockWidget *m_screenDrawDock = nullptr;
	SocialMediaDockWidget *m_socialMediaDock = nullptr;
	SparkDockWidget *m_sparkDock = nullptr;
	StreamDeckDockWidget *m_streamDeckDock = nullptr;
	MultistreamDockWidget *m_multistreamDock = nullptr;
	StatsDockWidget *m_statsDock = nullptr;
	StreamManagerDockWidget *m_streamManagerDock = nullptr;
	GitHubUpdater *m_updater = nullptr;
	QPointer<OnboardingDialog> m_onboardingDialog;
	QVector<QString> m_registeredDockIds;
	obs_hotkey_id m_hotkeyToggleChat = OBS_INVALID_HOTKEY_ID;
	obs_hotkey_id m_hotkeyClickThrough = OBS_INVALID_HOTKEY_ID;
	obs_hotkey_id m_hotkeyToggleScreenDraw = OBS_INVALID_HOTKEY_ID;
	obs_hotkey_id m_hotkeyClearScreenDraw = OBS_INVALID_HOTKEY_ID;
};

} // namespace durian
