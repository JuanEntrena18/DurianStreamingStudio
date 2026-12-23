/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Activity Feed Dock (Twitch + YT)
    Model/View (QAbstractListModel + QSortFilterProxyModel) + Shared SSE Client
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QAbstractListModel>
#include <QJsonObject>
#include <QLabel>
#include <QListView>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QVector>
#include <QWidget>

namespace durian {

class DurianApiClient;

struct NativeActivityItem {
	QString platform; // "twitch" | "youtube"
	QString type;     // "follow" | "sub" | "resub" | "gift" | "cheer" | "raid" | "redemption"
	QString user;
	QString detail;
	QString timeText;
};

class ActivityFeedModel : public QAbstractListModel {
	Q_OBJECT

public:
	enum Roles {
		PlatformRole = Qt::UserRole + 1,
		TypeRole,
		UserRole,
		DetailRole,
		TimeRole,
	};

	explicit ActivityFeedModel(QObject *parent = nullptr);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

	void setItems(QVector<NativeActivityItem> items);
	void prependItem(const NativeActivityItem &item);
	void clear();

private:
	QVector<NativeActivityItem> m_items;
};

class ActivityFilterProxyModel : public QSortFilterProxyModel {
	Q_OBJECT

public:
	explicit ActivityFilterProxyModel(QObject *parent = nullptr);

	void setFilterKey(const QString &key);

protected:
	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
	QString m_filterKey = QStringLiteral("all");
};

class ActivityFeedDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit ActivityFeedDockWidget(DurianApiClient *api, QWidget *parent = nullptr);
	~ActivityFeedDockWidget() override = default;

private:
	void loadInitialHistory();
	void handleSseEvent(const QString &eventName, const QJsonObject &payload);
	void updateConnectionBadge(bool connected);
	void updateCountUi();
	void triggerSimulation(const QString &type, const QString &platform);

	DurianApiClient *m_api = nullptr;
	ActivityFeedModel *m_model = nullptr;
	ActivityFilterProxyModel *m_proxy = nullptr;

	QLabel *m_liveDot = nullptr;
	QLabel *m_countBadge = nullptr;
	QLabel *m_emptyLabel = nullptr;
	QWidget *m_simBar = nullptr;
	QListView *m_list = nullptr;
	QVector<QPushButton *> m_filterBtns;
	bool m_historyLoaded = false;
};

} // namespace durian
