/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Configuration & Accounts Dock
    Native Twitch Device Code, Native YouTube Quick Connect (API Key + @Canal)
    & OAuth 2.0 (Google Cloud), Studio Tools & Local Engine Diagnostics
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTimer>
#include <QWidget>

#include <functional>

namespace durian {

class DurianApiClient;
class EngineManager;

class ConfigDockWidget : public QWidget {
	Q_OBJECT

public:
	struct Callbacks {
		std::function<void()> onToggleTransparentChat;
		std::function<void()> onImportObs;
		std::function<void()> onShowOnboarding;
		std::function<void()> onCheckUpdates;
		std::function<void()> onReloadWebDocks;
		std::function<void()> onOpenHub;
		std::function<void()> onOpenWebConfig;
	};

	explicit ConfigDockWidget(EngineManager *engine, DurianApiClient *api, Callbacks callbacks,
				  QWidget *parent = nullptr);
	~ConfigDockWidget() override = default;

	void refreshStatus();

private:
	void fetchAuthStatus();
	void saveTwitchCredentials();
	void startTwitchDeviceLogin();
	void pollTwitchDeviceLogin();
	void logoutTwitch();
	void quickConnectYouTube();
	void saveYouTubeOAuthCredentials();
	void startYouTubeOAuth();
	void logoutYouTube();
	void connectKick();
	void logoutKick();
	void updateSystemBadges();
	void flashStatus(const QString &msg, bool isAlert = false);
	void openUrl(const QString &url);

	EngineManager *m_engine = nullptr;
	DurianApiClient *m_api = nullptr;
	Callbacks m_callbacks;

	QTabWidget *m_tabs = nullptr;

	// Twitch section
	QLabel *m_twitchBadge = nullptr;
	QLabel *m_twitchDetail = nullptr;
	QPushButton *m_twitchLogoutBtn = nullptr;
	QWidget *m_twitchCredsBox = nullptr;
	QLineEdit *m_twitchClientIdEdit = nullptr;
	QLineEdit *m_twitchClientSecretEdit = nullptr;
	QLabel *m_twitchCredsSavedLbl = nullptr;
	QWidget *m_twitchCodeBox = nullptr;
	QLabel *m_twitchCodeLabel = nullptr;
	QString m_twitchDeviceCode;
	QString m_twitchVerifyUrl;
	QTimer *m_twitchPollTimer = nullptr;

	// YouTube section (100% native: Quick Connect + OAuth 2.0)
	QLabel *m_ytBadge = nullptr;
	QLabel *m_ytDetail = nullptr;
	QPushButton *m_ytLogoutBtn = nullptr;
	QPushButton *m_ytModeQuickBtn = nullptr;
	QPushButton *m_ytModeOAuthBtn = nullptr;
	QStackedWidget *m_ytModeStack = nullptr;
	QLineEdit *m_ytHandleEdit = nullptr;
	QLineEdit *m_ytApiKeyEdit = nullptr;
	QLabel *m_ytApiKeySavedLbl = nullptr;
	QLineEdit *m_ytClientIdEdit = nullptr;
	QLineEdit *m_ytClientSecretEdit = nullptr;
	QLabel *m_ytCredsSavedLbl = nullptr;
	QLabel *m_ytRedirectLbl = nullptr;

	// Kick.com section (100% native 1-step connect)
	QLabel *m_kickBadge = nullptr;
	QLabel *m_kickDetail = nullptr;
	QLineEdit *m_kickSlugEdit = nullptr;
	QLineEdit *m_kickChatroomEdit = nullptr;
	QWidget *m_kickCfBox = nullptr;
	QString m_kickApiUrl;
	QPushButton *m_kickLogoutBtn = nullptr;

	// System tab
	QLabel *m_engineBadge = nullptr;
	QLabel *m_engineDetail = nullptr;
	QLabel *m_sseBadge = nullptr;
	QLabel *m_bridgeDetail = nullptr;

	// Status toast
	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusTimer = nullptr;
};

} // namespace durian
