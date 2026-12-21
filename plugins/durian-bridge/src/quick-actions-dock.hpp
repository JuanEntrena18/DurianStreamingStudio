/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Adaptive Quick Actions Dock
    Stream-Deck style responsive grid (Horizontal 6x2 / 4x3 / 3x4 & Vertical 2x6)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QPushButton>
#include <QResizeEvent>
#include <QTimer>
#include <QVector>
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

protected:
	void resizeEvent(QResizeEvent *event) override;

private:
	void relayoutButtons(int columns);
	void sendChatCommand(const QString &cmd, const QString &feedbackLabel);
	void updateQuickTitle();
	void flashStatus(const QString &msg);
	void syncObsStates();

	EngineManager *m_engine = nullptr;
	std::function<void()> m_onToggleTransparentChat;
	QNetworkAccessManager *m_net = nullptr;

	QLineEdit *m_titleEdit = nullptr;
	QWidget *m_gridContainer = nullptr;
	QGridLayout *m_btnGrid = nullptr;
	QVector<QPushButton *> m_actionButtons;
	int m_currentCols = 0;

	QPushButton *m_recBtn = nullptr;
	QPushButton *m_replayBtn = nullptr;
	QPushButton *m_micBtn = nullptr;

	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusClearTimer = nullptr;
	QTimer *m_obsSyncTimer = nullptr;

	bool m_emoteOnly = false;
	bool m_slowMode = false;
	bool m_followersOnly = false;
	bool m_subsOnly = false;
};

} // namespace durian
