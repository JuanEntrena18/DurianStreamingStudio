/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Quick Actions Dock
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QPushButton>
#include <QTimer>
#include <QWidget>
#include <functional>

namespace durian {

class EngineManager;

class QuickActionsDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit QuickActionsDockWidget(EngineManager *engine, std::function<void()> onToggleTransparentChat,
					QWidget *parent = nullptr);
	~QuickActionsDockWidget() override = default;

	void refreshScenes();

private:
	void sendChatCommand(const QString &cmd, const QString &feedbackLabel);
	void updateQuickTitle();
	void flashStatus(const QString &msg);

	EngineManager *m_engine = nullptr;
	std::function<void()> m_onToggleTransparentChat;
	QNetworkAccessManager *m_net = nullptr;

	QLineEdit *m_titleEdit = nullptr;
	QLabel *m_statusLabel = nullptr;
	QWidget *m_scenesContainer = nullptr;
	QGridLayout *m_scenesGrid = nullptr;
	QTimer *m_sceneRefreshTimer = nullptr;
	QTimer *m_statusClearTimer = nullptr;

	bool m_emoteOnly = false;
	bool m_slowMode = false;
	bool m_followersOnly = false;
	bool m_subsOnly = false;
};

} // namespace durian
