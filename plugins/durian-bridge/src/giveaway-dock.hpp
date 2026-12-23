/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Giveaways Dock
    Real-time keyword entry via shared SSE + cryptographic random winner picker
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QCheckBox>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QWidget>

namespace durian {

class DurianApiClient;

class GiveawayDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit GiveawayDockWidget(DurianApiClient *api, QWidget *parent = nullptr);
	~GiveawayDockWidget() override = default;

private:
	void handleSseEvent(const QString &eventName, const QJsonObject &payload);
	void toggleOpen(bool open);
	void pickWinner();
	void clearEntrants();
	void updateCounts();
	void flashStatus(const QString &msg, bool isAlert = false);

	DurianApiClient *m_api = nullptr;

	QLabel *m_stateBadge = nullptr;
	QLabel *m_countBadge = nullptr;
	QLineEdit *m_keywordEdit = nullptr;
	QCheckBox *m_announceCheck = nullptr;
	QCheckBox *m_excludeWinnersCheck = nullptr;
	QPushButton *m_toggleBtn = nullptr;
	QPushButton *m_pickBtn = nullptr;
	QLabel *m_winnerCard = nullptr;
	QListWidget *m_list = nullptr;
	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusTimer = nullptr;

	bool m_open = false;
	QSet<QString> m_entrants;
	QSet<QString> m_pastWinners;
	QString m_lastWinner;
};

} // namespace durian
