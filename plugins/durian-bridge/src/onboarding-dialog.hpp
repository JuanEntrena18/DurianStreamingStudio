/******************************************************************************
    Durian Streaming Studio — Interactive First-Run Onboarding & Setup Tutorial
    Guided setup for Twitch, YouTube, Durian Overlay & Native Docks Map
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QDialog>
#include <QString>
#include <functional>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTimer;

namespace durian {

class DurianApiClient;
class EngineManager;

class OnboardingDialog : public QDialog {
	Q_OBJECT

public:
	struct Callbacks {
		std::function<void()> onImportObs;
		std::function<void()> onOpenConfig;
		std::function<void()> onToggleTransparentChat;
		std::function<void()> onOpenHub;
		std::function<void(const QString &dockId)> onRevealDock;
	};

	explicit OnboardingDialog(EngineManager *engine, DurianApiClient *api, Callbacks callbacks,
				  QWidget *parent = nullptr);
	~OnboardingDialog() override;

	static bool shouldShowOnStartup();
	static void setDontShowOnStartup(bool dontShow);

private:
	QWidget *buildSidebar();
	QWidget *buildStepWelcome();
	QWidget *buildStepAccounts();
	QWidget *buildStepOverlay();
	QWidget *buildStepDocksMap();
	QWidget *buildStepReady();

	void goToStep(int index);
	void updateStepNavStyles();
	void pollAccountStatus();
	void startTwitchDeviceLogin();
	void pollTwitchDeviceLogin();
	void startYouTubeConnect();
	void startKickConnect();
	void updateSummaryChecklist();
	void flashFeedback(const QString &msg, bool isAlert = false);
	void injectMainOverlay(const QString &sourceName, const QString &pathSuffix);

	EngineManager *m_engine = nullptr;
	DurianApiClient *m_api = nullptr;
	Callbacks m_callbacks;

	QStackedWidget *m_stack = nullptr;
	QPushButton *m_stepButtons[5] = {};
	QLabel *m_stepDots[5] = {};
	QPushButton *m_prevBtn = nullptr;
	QPushButton *m_nextBtn = nullptr;
	QCheckBox *m_dontShowCheck = nullptr;
	QLabel *m_feedbackLabel = nullptr;
	QTimer *m_feedbackTimer = nullptr;
	QTimer *m_authPollTimer = nullptr;

	// Live status widgets
	QLabel *m_enginePill = nullptr;
	QLabel *m_twitchBadge = nullptr;
	QLabel *m_twitchDetail = nullptr;
	QWidget *m_twitchCodeBox = nullptr;
	QLabel *m_twitchCodeLabel = nullptr;
	QString m_twitchDeviceCode;
	QString m_twitchVerifyUrl;
	QTimer *m_twitchPollTimer = nullptr;
	QLabel *m_ytBadge = nullptr;
	QLabel *m_ytDetail = nullptr;
	QLineEdit *m_ytUrlEdit = nullptr;
	QLabel *m_kickBadge = nullptr;
	QLabel *m_kickDetail = nullptr;
	QLineEdit *m_kickSlugEdit = nullptr;
	QWidget *m_kickCfBox = nullptr;
	QString m_kickApiUrl;
	QLabel *m_overlayStatusPill = nullptr;
	QLabel *m_overlayUrlLabel = nullptr;

	// Final step summary pills
	QLabel *m_sumEngine = nullptr;
	QLabel *m_sumTwitch = nullptr;
	QLabel *m_sumYouTube = nullptr;
	QLabel *m_sumKick = nullptr;
	QLabel *m_sumOverlay = nullptr;

	int m_currentStep = 0;
	bool m_twitchConnected = false;
	bool m_ytConnected = false;
	bool m_kickConnected = false;
	bool m_overlayInjected = false;
};

} // namespace durian
