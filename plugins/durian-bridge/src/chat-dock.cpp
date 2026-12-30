/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Multistream Chat Dock (TW + YT)
    Model/View (QAbstractListModel + QSortFilterProxyModel) + Shared SSE Client
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "chat-dock.hpp"
#include "durian-api-client.hpp"
#include "durian-ui-kit.hpp"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QMenu>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <algorithm>

namespace durian {

namespace {

constexpr int kMaxChatMessages = 300;

class ChatMessageDelegate : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
	{
		const int viewWidth = option.rect.width() > 60 ? option.rect.width() : 280;
		const int textAvailW = std::max(80, viewWidth - 28);

		QFont bodyFont("Segoe UI", 9);
		const QFontMetrics bodyFm(bodyFont);
		const QString text = index.data(ChatMessageModel::TextRole).toString();
		const QRect textRect = bodyFm.boundingRect(0, 0, textAvailW, 600, Qt::TextWordWrap, text);

		// Top header row (20px) + padding (14px) + wrapped text height + spacing (4px)
		const int totalH = 20 + 14 + std::max(bodyFm.height(), textRect.height()) + 6;
		return QSize(viewWidth, totalH);
	}

	void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
	{
		p->save();
		p->setRenderHint(QPainter::Antialiasing, true);

		const QString platform = index.data(ChatMessageModel::PlatformRole).toString();
		const QString author = index.data(ChatMessageModel::AuthorRole).toString();
		const QColor authorColor = index.data(ChatMessageModel::AuthorColorRole).value<QColor>();
		const QString text = index.data(ChatMessageModel::TextRole).toString();
		const QString badgeText = index.data(ChatMessageModel::BadgeTextRole).toString();
		const QColor accentColor = index.data(ChatMessageModel::AccentColorRole).value<QColor>();
		const QString timeStr = index.data(ChatMessageModel::TimeRole).toString();
		const bool isEvent = index.data(ChatMessageModel::IsEventRole).toBool();
		const bool isSuperChat = index.data(ChatMessageModel::IsSuperChatRole).toBool();
		const bool isMention = index.data(ChatMessageModel::IsMentionRole).toBool();
		const bool hovered = (option.state & QStyle::State_MouseOver) != 0;

		const QRectF rowRect = QRectF(option.rect);
		const bool isYT = (platform == "youtube");
		const bool isKick = (platform == "kick");
		const QColor platBg = isYT ? QColor("#D9383D") : (isKick ? QColor("#53FC18") : QColor("#7B4CE2"));
		const QColor stripeCol = (isSuperChat || isEvent) ? accentColor : (isMention ? QColor("#D4A72C") : platBg);

		// Flat broadcast-console stream rows (only highlight SuperChats, events, mentions, or hover)
		if (isSuperChat) {
			p->fillRect(rowRect, QColor(42, 28, 16));
		} else if (isEvent) {
			p->fillRect(rowRect, QColor(24, 24, 34));
		} else if (isMention) {
			p->fillRect(rowRect, QColor(34, 30, 20));
		} else if (hovered) {
			p->fillRect(rowRect, QColor("#181A20"));
		}

		// Subtle 1px bottom hairline divider
		p->setPen(QPen(QColor("#1D2028"), 1.0));
		p->drawLine(QPointF(rowRect.left() + 8, rowRect.bottom() - 0.5),
			    QPointF(rowRect.right() - 8, rowRect.bottom() - 0.5));

		// Left semantic stripe ONLY for highlighted rows
		if (isSuperChat || isEvent || isMention) {
			p->fillRect(QRectF(rowRect.left(), rowRect.top() + 1, 3.0, rowRect.height() - 2), stripeCol);
		}

		const qreal left = rowRect.left() + 10.0;
		const qreal right = rowRect.right() - 10.0;
		const qreal topY = rowRect.top() + 5.0;
		qreal x = left;

		// Platform pill (TW / YT / KK)
		const QString platLabel = isYT ? QStringLiteral("YT") : (isKick ? QStringLiteral("KK") : QStringLiteral("TW"));
		const QRectF platRect(x, topY + 1, 22, 15);
		p->setPen(Qt::NoPen);
		p->setBrush(platBg);
		p->drawRoundedRect(platRect, 3.0, 3.0);

		QFont badgeFont = ui::uiFont(7, QFont::Bold);
		p->setFont(badgeFont);
		p->setPen(isKick ? QColor("#0B0E11") : Qt::white);
		p->drawText(platRect, Qt::AlignCenter, platLabel);
		x = platRect.right() + 6.0;

		// Optional SuperChat / Event badge
		if (!badgeText.isEmpty()) {
			const int bw = QFontMetrics(badgeFont).horizontalAdvance(badgeText) + 10;
			const QRectF bRect(x, topY + 1, bw, 15);
			p->setBrush(accentColor);
			p->drawRoundedRect(bRect, 3.0, 3.0);
			p->setPen(QColor("#111216"));
			p->drawText(bRect, Qt::AlignCenter, badgeText);
			x = bRect.right() + 6.0;
		}

		// Timestamp (right-aligned tabular mono)
		QFont timeFont = ui::monoFont(7, QFont::Normal);
		p->setFont(timeFont);
		const int timeW = QFontMetrics(timeFont).horizontalAdvance(timeStr) + 4;
		const QRectF timeRect(right - timeW, topY, timeW, 17);
		p->setPen(QColor("#6E7483"));
		p->drawText(timeRect, Qt::AlignRight | Qt::AlignVCenter, timeStr);

		// Author name
		QFont authorFont = ui::uiFont(9, QFont::Bold);
		p->setFont(authorFont);
		const qreal authorW = std::max<qreal>(20.0, timeRect.left() - x - 6.0);
		const QString elidedAuthor =
			QFontMetrics(authorFont).elidedText(author, Qt::ElideRight, static_cast<int>(authorW));
		p->setPen(authorColor.isValid() ? authorColor : QColor("#ECEEF2"));
		p->drawText(QRectF(x, topY - 1, authorW, 18), Qt::AlignLeft | Qt::AlignVCenter, elidedAuthor);

		// Message body (wrapped)
		QFont bodyFont = ui::uiFont(9, QFont::Normal);
		p->setFont(bodyFont);
		p->setPen(QColor("#D7DBE3"));
		const QRectF bodyRect(left, topY + 19.0, std::max<qreal>(40.0, right - left),
				      std::max<qreal>(16.0, rowRect.bottom() - (topY + 19.0) - 4.0));
		p->drawText(bodyRect, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, text);

		p->restore();
	}
};

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// ChatMessageModel & ChatFilterProxyModel
// ─────────────────────────────────────────────────────────────────────────────

ChatMessageModel::ChatMessageModel(QObject *parent) : QAbstractListModel(parent) {}

int ChatMessageModel::rowCount(const QModelIndex &parent) const
{
	return parent.isValid() ? 0 : static_cast<int>(m_messages.size());
}

QVariant ChatMessageModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid() || index.row() < 0 || index.row() >= m_messages.size()) {
		return {};
	}
	const NativeChatMessage &m = m_messages[index.row()];
	switch (role) {
	case PlatformRole:
		return m.platform;
	case AuthorRole:
		return m.author;
	case AuthorLoginRole:
		return m.authorLogin;
	case AuthorColorRole:
		return m.authorColor;
	case TextRole:
		return m.text;
	case BadgeTextRole:
		return m.badgeText;
	case AccentColorRole:
		return m.accentColor;
	case TimeRole:
		return m.timeText;
	case IsEventRole:
		return m.isEvent;
	case IsSuperChatRole:
		return m.isSuperChat;
	case IsMentionRole:
		return m.isMention;
	default:
		return {};
	}
}

void ChatMessageModel::appendMessage(const NativeChatMessage &msg)
{
	const int row = static_cast<int>(m_messages.size());
	beginInsertRows(QModelIndex(), row, row);
	m_messages.push_back(msg);
	endInsertRows();

	if (m_messages.size() > kMaxChatMessages) {
		beginRemoveRows(QModelIndex(), 0, 0);
		m_messages.removeFirst();
		endRemoveRows();
	}
}

void ChatMessageModel::clear()
{
	if (m_messages.isEmpty()) {
		return;
	}
	beginResetModel();
	m_messages.clear();
	endResetModel();
}

ChatFilterProxyModel::ChatFilterProxyModel(QObject *parent) : QSortFilterProxyModel(parent) {}

void ChatFilterProxyModel::setPlatformFilter(const QString &key)
{
	if (m_platformFilter == key) {
		return;
	}
	beginFilterChange();
	m_platformFilter = key;
	endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void ChatFilterProxyModel::setSearchText(const QString &query)
{
	const QString trimmed = query.trimmed();
	if (m_searchText == trimmed) {
		return;
	}
	beginFilterChange();
	m_searchText = trimmed;
	endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

bool ChatFilterProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);

	if (m_platformFilter == "twitch" || m_platformFilter == "youtube" || m_platformFilter == "kick") {
		if (idx.data(ChatMessageModel::PlatformRole).toString() != m_platformFilter) {
			return false;
		}
	} else if (m_platformFilter == "events") {
		const bool isEv = idx.data(ChatMessageModel::IsEventRole).toBool();
		const bool isSc = idx.data(ChatMessageModel::IsSuperChatRole).toBool();
		if (!isEv && !isSc) {
			return false;
		}
	}

	if (!m_searchText.isEmpty()) {
		const QString author = idx.data(ChatMessageModel::AuthorRole).toString();
		const QString text = idx.data(ChatMessageModel::TextRole).toString();
		if (!author.contains(m_searchText, Qt::CaseInsensitive) &&
		    !text.contains(m_searchText, Qt::CaseInsensitive)) {
			return false;
		}
	}

	return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// MultistreamChatDockWidget
// ─────────────────────────────────────────────────────────────────────────────

MultistreamChatDockWidget::MultistreamChatDockWidget(DurianApiClient *api,
						     std::function<void()> onToggleTransparentChat, QWidget *parent)
	: QWidget(parent),
	  m_api(api),
	  m_onToggleTransparentChat(std::move(onToggleTransparentChat))
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);
	setStyleSheet(ui::consoleBaseStyleSheet());

	m_model = new ChatMessageModel(this);
	m_proxy = new ChatFilterProxyModel(this);
	m_proxy->setSourceModel(m_model);

	auto *root = new QVBoxLayout(this);
	root->setContentsMargins(0, 0, 0, 0);
	root->setSpacing(0);

	// ── 1. HEADER BAR ──
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	m_liveDot = new QLabel("Conectando", header);
	m_liveDot->setObjectName("pillWarn");
	hLay->addWidget(m_liveDot);

	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kChat, QColor("#D4A72C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Chat multistream", header);
	title->setObjectName("dockTitle");
	hLay->addWidget(title);

	m_countBadge = new QLabel("0", header);
	m_countBadge->setObjectName("monoCount");
	m_countBadge->setFont(ui::monoFont(9, QFont::Bold));
	hLay->addWidget(m_countBadge);
	hLay->addStretch(1);

	auto *floatBtn = new QPushButton("Flotante", header);
	floatBtn->setObjectName("btnQuiet");
	floatBtn->setToolTip("Abrir o cerrar el chat transparente sobre juegos (Ctrl+Shift+T)");
	connect(floatBtn, &QPushButton::clicked, this, [this]() {
		if (m_onToggleTransparentChat) {
			m_onToggleTransparentChat();
		}
	});
	hLay->addWidget(floatBtn);

	auto *clearBtn = new QPushButton("Limpiar", header);
	clearBtn->setObjectName("btnQuiet");
	connect(clearBtn, &QPushButton::clicked, this, [this]() {
		m_model->clear();
		updateCountUi();
	});
	hLay->addWidget(clearBtn);
	root->addWidget(header);

	// ── 2. FILTERS + SEARCH ──
	auto *filterRow = new QHBoxLayout();
	filterRow->setContentsMargins(8, 7, 8, 4);
	filterRow->setSpacing(4);

	const QVector<std::pair<QString, QString>> filters = {
		{"all", "Todos"}, {"twitch", "Twitch"}, {"youtube", "YouTube"}, {"kick", "Kick"}, {"events", "Eventos"},
	};
	for (const auto &f : filters) {
		auto *btn = new QPushButton(f.second, this);
		btn->setObjectName("segBtn");
		btn->setCheckable(true);
		btn->setChecked(f.first == "all");
		if (f.first == "twitch") btn->setIcon(ui::svgIcon(ui::icons::kTwitch, QColor("#A970FF"), 12));
		else if (f.first == "youtube") btn->setIcon(ui::svgIcon(ui::icons::kYouTube, QColor("#FF3B3F"), 13));
		else if (f.first == "kick") btn->setIcon(ui::svgIcon(ui::icons::kKick, QColor("#53FC18"), 11));
		connect(btn, &QPushButton::clicked, this, [this, key = f.first, btn]() {
			for (QPushButton *b : m_filterBtns) {
				b->setChecked(b == btn);
			}
			m_proxy->setPlatformFilter(key);
			updateCountUi();
			scrollToBottomIfPinned();
		});
		m_filterBtns.push_back(btn);
		filterRow->addWidget(btn, 1);
	}
	root->addLayout(filterRow);

	auto *searchRow = new QHBoxLayout();
	searchRow->setContentsMargins(8, 2, 8, 6);
	m_searchEdit = new QLineEdit(this);
	m_searchEdit->setPlaceholderText("Buscar por usuario o mensaje");
	m_searchEdit->setClearButtonEnabled(true);
	connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString &txt) {
		m_proxy->setSearchText(txt);
		updateCountUi();
	});
	searchRow->addWidget(m_searchEdit);
	root->addLayout(searchRow);

	// ── 3. EMPTY STATE + CHAT LIST ──
	m_emptyLabel = new QLabel("Sin mensajes todavía.\nConecta Twitch, YouTube o Kick en Configuración para empezar.", this);
	m_emptyLabel->setObjectName("emptyState");
	m_emptyLabel->setAlignment(Qt::AlignCenter);
	m_emptyLabel->setWordWrap(true);
	root->addWidget(m_emptyLabel);

	m_listView = new QListView(this);
	m_listView->setModel(m_proxy);
	m_listView->setItemDelegate(new ChatMessageDelegate(m_listView));
	m_listView->setResizeMode(QListView::Adjust);
	m_listView->setWordWrap(true);
	m_listView->setMouseTracking(true);
	m_listView->setSelectionMode(QAbstractItemView::NoSelection);
	m_listView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_listView->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
	m_listView->setContextMenuPolicy(Qt::CustomContextMenu);

	connect(m_listView->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int val) {
		QScrollBar *sb = m_listView->verticalScrollBar();
		m_pinnedToBottom = (val >= sb->maximum() - 18);
		if (m_pinnedToBottom) {
			m_jumpBottomBtn->hide();
		}
	});

	connect(m_listView, &QListView::customContextMenuRequested, this, [this](const QPoint &pos) {
		QMenu menu(this);
		const QModelIndex idx = m_listView->indexAt(pos);
		if (idx.isValid()) {
			const QString author = idx.data(ChatMessageModel::AuthorRole).toString();
			const QString login = idx.data(ChatMessageModel::AuthorLoginRole).toString();
			const QString target = login.isEmpty() ? author : login;
			const QString text = idx.data(ChatMessageModel::TextRole).toString();

			if (!author.isEmpty()) {
				menu.addAction("Mencionar (@" + target + ")", this, [this, target]() {
					m_inputEdit->insert("@" + target + " ");
					m_inputEdit->setFocus();
				});
				menu.addAction("Copiar mensaje", this,
					       [text]() { QApplication::clipboard()->setText(text); });
				menu.addAction("Copiar usuario (" + target + ")", this,
					       [target]() { QApplication::clipboard()->setText(target); });
				menu.addSeparator();
				menu.addAction("Timeout 60s (" + target + ")", this, [this, target]() {
					sendRawCommand("/timeout " + target + " 60", "Timeout 60s a " + target);
				});
				menu.addAction("Timeout 10m (" + target + ")", this, [this, target]() {
					sendRawCommand("/timeout " + target + " 600", "Timeout 10m a " + target);
				});
				menu.addAction("Banear (" + target + ")", this, [this, target]() {
					sendRawCommand("/ban " + target, "Usuario baneado: " + target);
				});
				menu.addSeparator();
			}
		}
		menu.addAction("Limpiar chat local", this, [this]() {
			m_model->clear();
			updateCountUi();
		});
		menu.exec(m_listView->mapToGlobal(pos));
	});
	root->addWidget(m_listView, 1);

	// Jump-to-bottom pill when user scrolls up
	m_jumpBottomBtn = new QPushButton("Ir a los mensajes nuevos", this);
	m_jumpBottomBtn->setObjectName("btnAccent");
	m_jumpBottomBtn->hide();
	connect(m_jumpBottomBtn, &QPushButton::clicked, this, [this]() {
		m_pinnedToBottom = true;
		m_jumpBottomBtn->hide();
		m_listView->scrollToBottom();
	});
	root->addWidget(m_jumpBottomBtn);

	// Status toast
	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->hide();
	root->addWidget(m_statusLabel);

	m_statusTimer = new QTimer(this);
	m_statusTimer->setSingleShot(true);
	connect(m_statusTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	// ── 4. SEND BAR ──
	auto *sendBar = new QWidget(this);
	sendBar->setObjectName("durianFooter");
	auto *sendLay = new QHBoxLayout(sendBar);
	sendLay->setContentsMargins(8, 7, 8, 7);
	sendLay->setSpacing(6);

	m_inputEdit = new QLineEdit(sendBar);
	m_inputEdit->setPlaceholderText("Escribe un mensaje o comando (/slow, /clear)");
	connect(m_inputEdit, &QLineEdit::returnPressed, this, &MultistreamChatDockWidget::sendChatMessage);
	sendLay->addWidget(m_inputEdit, 1);

	m_sendBtn = new QPushButton("Enviar", sendBar);
	m_sendBtn->setObjectName("btnAccent");
	connect(m_sendBtn, &QPushButton::clicked, this, &MultistreamChatDockWidget::sendChatMessage);
	sendLay->addWidget(m_sendBtn);
	root->addWidget(sendBar);

	connect(m_proxy, &QAbstractItemModel::rowsInserted, this, [this]() {
		updateCountUi();
		scrollToBottomIfPinned();
	});
	connect(m_proxy, &QAbstractItemModel::rowsRemoved, this, &MultistreamChatDockWidget::updateCountUi);
	connect(m_proxy, &QAbstractItemModel::modelReset, this, &MultistreamChatDockWidget::updateCountUi);

	if (m_api) {
		connect(m_api, &DurianApiClient::sseConnectionChanged, this,
			&MultistreamChatDockWidget::updateConnectionBadge);
		connect(m_api, &DurianApiClient::sseEventReceived, this, &MultistreamChatDockWidget::handleSseEvent);
		updateConnectionBadge(m_api->isSseConnected());
	}

	updateCountUi();
}

void MultistreamChatDockWidget::updateConnectionBadge(bool connected)
{
	m_liveDot->setText(connected ? QStringLiteral("En vivo") : QStringLiteral("Conectando"));
	ui::setWidgetRole(m_liveDot, connected ? QStringLiteral("pillOk") : QStringLiteral("pillWarn"));
}

void MultistreamChatDockWidget::updateCountUi()
{
	const int visible = m_proxy ? m_proxy->rowCount() : 0;
	m_countBadge->setText(QString::number(visible));
	m_emptyLabel->setVisible(visible == 0);
}

void MultistreamChatDockWidget::scrollToBottomIfPinned()
{
	if (m_pinnedToBottom) {
		m_listView->scrollToBottom();
	} else {
		m_jumpBottomBtn->show();
	}
}

void MultistreamChatDockWidget::flashStatus(const QString &msg, bool isAlert)
{
	m_statusLabel->setStyleSheet(
		isAlert ? "background: #2C1518; color: #FFD8D9; border-top: 1px solid #E5484D; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;"
			: "background: #1C1D24; color: #F7E19C; border-top: 1px solid #D4A72C; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;");
	m_statusLabel->setText(msg);
	m_statusLabel->show();
	m_statusTimer->start(2600);
}

void MultistreamChatDockWidget::handleSseEvent(const QString &ev, const QJsonObject &p)
{
	NativeChatMessage msg;
	const QString rawPlat = p.value("platform").toString().toLower();
	msg.platform = rawPlat == "youtube" ? QStringLiteral("youtube")
		       : (rawPlat == "kick" ? QStringLiteral("kick") : QStringLiteral("twitch"));
	const qint64 ts = static_cast<qint64>(p.value("timestamp").toDouble(0));
	msg.timeText = ts > 0 ? QDateTime::fromMSecsSinceEpoch(ts).toString("HH:mm")
			      : QDateTime::currentDateTime().toString("HH:mm");

	if (ev == "chat:message") {
		const QJsonObject userObj = p.value("user").toObject();
		const QJsonObject scObj = p.value("superChat").toObject();

		msg.author = userObj.value("displayName").toString("Viewer");
		msg.authorLogin = userObj.value("username").toString(userObj.value("login").toString(msg.author));
		const QString hexCol = userObj.value("color").toString();
		msg.authorColor = QColor::isValidColorName(hexCol) ? QColor(hexCol) : QColor("#c4b5fd");
		msg.text = p.value("text").toString();
		if (msg.text.isEmpty()) {
			return;
		}

		if (m_api && !m_api->channelLogin().isEmpty()) {
			msg.isMention = msg.text.contains("@" + m_api->channelLogin(), Qt::CaseInsensitive);
		}

		if (!scObj.isEmpty() && !scObj.value("formattedAmount").toString().isEmpty()) {
			msg.isSuperChat = true;
			msg.badgeText = QStringLiteral("SC %1").arg(scObj.value("formattedAmount").toString());
			const QString tc = scObj.value("tierColor").toString("#f59e0b");
			msg.accentColor = QColor::isValidColorName(tc) ? QColor(tc) : QColor("#f59e0b");
		}
		m_model->appendMessage(msg);
		return;
	}

	// Highlight key live events directly inline in the chat stream
	msg.isEvent = true;
	if (ev == "channel:follow") {
		msg.author = p.value("userDisplayName").toString("Seguidor");
		msg.badgeText = QStringLiteral("FOLLOW");
		msg.accentColor = QColor("#22d3ee");
		msg.authorColor = QColor("#67e8f9");
		msg.text = msg.platform == "youtube" ? "¡Nuevo suscriptor en YouTube!"
			   : (msg.platform == "kick" ? "¡Nuevo seguidor en Kick!" : "¡Empezó a seguir el canal!");
	} else if (ev == "channel:subscribe" || ev == "channel:subscription-message") {
		msg.author = p.value("userDisplayName").toString("Suscriptor");
		msg.badgeText = QStringLiteral("SUB");
		msg.accentColor = QColor("#a855f7");
		msg.authorColor = QColor("#e9d5ff");
		const QString subMsg = p.value("messageText").toString();
		msg.text = subMsg.isEmpty() ? "¡Se ha suscrito al canal!" : subMsg;
	} else if (ev == "channel:subgift") {
		msg.author = p.value("gifterDisplayName").toString("Anónimo");
		msg.badgeText = QStringLiteral("GIFT");
		msg.accentColor = QColor("#f472b6");
		msg.authorColor = QColor("#fbcfe8");
		msg.text = QStringLiteral("¡Regaló %1 suscripción(es)!").arg(p.value("amount").toInt(1));
	} else if (ev == "channel:cheer") {
		msg.author = p.value("userDisplayName").toString("Anónimo");
		msg.badgeText = p.value("formattedAmount").toString(QStringLiteral("%1 BITS").arg(p.value("bits").toInt(100)));
		msg.accentColor = QColor("#f59e0b");
		msg.authorColor = QColor("#fde68a");
		msg.text = p.value("message").toString("¡Gracias por el apoyo!");
	} else if (ev == "channel:raid") {
		msg.author = p.value("fromDisplayName").toString("Raid");
		msg.badgeText = QStringLiteral("RAID");
		msg.accentColor = QColor("#10b981");
		msg.authorColor = QColor("#6ee7b7");
		msg.text = QStringLiteral("¡Raid entrante con %1 espectadores!").arg(p.value("viewerCount").toInt(1));
	} else {
		return;
	}

	m_model->appendMessage(msg);
}

void MultistreamChatDockWidget::sendChatMessage()
{
	const QString text = m_inputEdit->text().trimmed();
	if (text.isEmpty()) {
		return;
	}
	m_inputEdit->clear();
	sendRawCommand(text, QString());
}

void MultistreamChatDockWidget::sendRawCommand(const QString &text, const QString &feedback)
{
	if (!m_api || !m_api->isEngineReady()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	QNetworkReply *reply = m_api->postJson(QStringLiteral("/chat/send"), QJsonObject{{"text", text}});
	connect(reply, &QNetworkReply::finished, this, [this, reply, feedback]() {
		if (reply->error() == QNetworkReply::NoError) {
			if (!feedback.isEmpty()) {
				flashStatus("✓ " + feedback);
			}
		} else {
			flashStatus("No se pudo enviar (conecta tu canal en Configuración)", true);
		}
		reply->deleteLater();
	});
}

} // namespace durian
