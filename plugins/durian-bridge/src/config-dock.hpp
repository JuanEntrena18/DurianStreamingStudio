/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Configuration & Accounts Dock
    Twitch + YouTube OAuth status, Studio tools & Local Engine diagnostics
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QLabel>
#include <QPushButton>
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
	void startTwitchDeviceLogin();
	void pollTwitchDeviceLogin();
	void startYouTubeConnect();
	void updateSystemBadges();
	void flashStatus(const QString &msg, bool isAlert = false);
	void openUrl(const QString &url);

	EngineManager *m_engine = nullptr;
	DurianApiClient *m_api = nullptr;
	Callbacks m_callbacks;

	QTabWidget *m_tabs = nullptr;

	// Accounts tab
	QLabel *m_twitchBadge = nullptr;
	QLabel *m_twitchDetail = nullptr;
	QLabel *m_twitchCodeLabel = nullptr;
	QString m_twitchDeviceCode;
	QTimer *m_twitchPollTimer = nullptr;
	QLabel *m_ytBadge = nullptr;
	QLabel *m_ytDetail = nullptr;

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
