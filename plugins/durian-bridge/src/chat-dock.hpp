/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Multistream Chat Dock (TW + YT)
    Model/View (QAbstractListModel + QSortFilterProxyModel) + Shared SSE Client
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QAbstractListModel>
#include <QColor>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include <functional>

namespace durian {

class DurianApiClient;

struct NativeChatMessage {
	QString platform; // "twitch" | "youtube"
	QString author;
	QString authorLogin;
	QColor authorColor;
	QString text;
	QString badgeText; // e.g. "SC 20€", "SUB", "RAID", "BITS", "FOLLOW"
	QColor accentColor;
	QString timeText;
	bool isEvent = false;
	bool isSuperChat = false;
	bool isMention = false;
};

class ChatMessageModel : public QAbstractListModel {
	Q_OBJECT

public:
	enum Roles {
		PlatformRole = Qt::UserRole + 1,
		AuthorRole,
		AuthorLoginRole,
		AuthorColorRole,
		TextRole,
		BadgeTextRole,
		AccentColorRole,
		TimeRole,
		IsEventRole,
		IsSuperChatRole,
		IsMentionRole,
	};

	explicit ChatMessageModel(QObject *parent = nullptr);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

	void appendMessage(const NativeChatMessage &msg);
	void clear();

private:
	QVector<NativeChatMessage> m_messages;
};

class ChatFilterProxyModel : public QSortFilterProxyModel {
	Q_OBJECT

public:
	explicit ChatFilterProxyModel(QObject *parent = nullptr);

	void setPlatformFilter(const QString &key);
	void setSearchText(const QString &query);

protected:
	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
	QString m_platformFilter = QStringLiteral("all"); // "all" | "twitch" | "youtube" | "events"
	QString m_searchText;
};

class MultistreamChatDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit MultistreamChatDockWidget(DurianApiClient *api, std::function<void()> onToggleTransparentChat,
					   QWidget *parent = nullptr);
	~MultistreamChatDockWidget() override = default;

private:
	void handleSseEvent(const QString &eventName, const QJsonObject &payload);
	void updateConnectionBadge(bool connected);
	void updateCountUi();
	void sendChatMessage();
	void sendRawCommand(const QString &text, const QString &feedback);
	void flashStatus(const QString &msg, bool isAlert = false);
	void scrollToBottomIfPinned();

	DurianApiClient *m_api = nullptr;
	std::function<void()> m_onToggleTransparentChat;

	ChatMessageModel *m_model = nullptr;
	ChatFilterProxyModel *m_proxy = nullptr;

	QLabel *m_liveDot = nullptr;
	QLabel *m_countBadge = nullptr;
	QLabel *m_emptyLabel = nullptr;
	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusTimer = nullptr;

	QLineEdit *m_searchEdit = nullptr;
	QListView *m_listView = nullptr;
	QPushButton *m_jumpBottomBtn = nullptr;
	QLineEdit *m_inputEdit = nullptr;
	QPushButton *m_sendBtn = nullptr;
	QVector<QPushButton *> m_filterBtns;

	bool m_pinnedToBottom = true;
};

} // namespace durian
