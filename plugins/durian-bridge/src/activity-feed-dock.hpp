/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Activity Feed Dock (Twitch + YT)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QLabel>
#include <QListWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPushButton>
#include <QTimer>
#include <QVector>
#include <QWidget>

namespace durian {

class EngineManager;

struct NativeActivityItem {
	QString platform; // "twitch" | "youtube"
	QString type;     // "follow" | "sub" | "resub" | "gift" | "cheer" | "raid" | "redemption"
	QString user;
	QString detail;
	QString timeText;
};

class ActivityFeedDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit ActivityFeedDockWidget(EngineManager *engine, QWidget *parent = nullptr);
	~ActivityFeedDockWidget() override;

	void startStream();
	void stopStream();

private:
	void loadInitialHistory();
	void handleSseChunk();
	void handleSseEventJson(const QByteArray &jsonBytes);
	void pushItem(const NativeActivityItem &item);
	void rebuildList();
	void triggerSimulation(const QString &type, const QString &platform);

	EngineManager *m_engine = nullptr;
	QNetworkAccessManager *m_net = nullptr;
	QNetworkReply *m_sseReply = nullptr;
	QByteArray m_sseBuffer;
	QTimer *m_reconnectTimer = nullptr;

	QLabel *m_liveDot = nullptr;
	QLabel *m_countBadge = nullptr;
	QLabel *m_emptyLabel = nullptr;
	QWidget *m_simBar = nullptr;
	QListWidget *m_list = nullptr;
	QVector<QPushButton *> m_filterBtns;

	QString m_filter = "all"; // "all" | "twitch" | "youtube" | "support"
	QVector<NativeActivityItem> m_items;
};

} // namespace durian
