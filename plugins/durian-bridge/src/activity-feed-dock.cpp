/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Activity Feed Dock (Twitch + YT)
    Broadcast-grade color-coded event cards with Model/View & shared SSE stream
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "activity-feed-dock.hpp"
#include "durian-api-client.hpp"
#include "durian-ui-kit.hpp"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMenu>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

namespace durian {

namespace {

constexpr int kMaxActivityItems = 80;

QColor accentForType(const QString &type)
{
	if (type == "follow") return QColor("#2EB67D");                 // Signal Mint
	if (type == "sub" || type == "resub") return QColor("#D4A72C"); // Durian Gold
	if (type == "gift") return QColor("#A87CF5");                   // Soft Violet
	if (type == "cheer") return QColor("#E55B8A");                  // Rose
	if (type == "raid") return QColor("#4EA1F3");                   // Broadcast Blue
	return QColor("#8E94A3");                                       // Neutral Graphite
}

QString badgeForType(const QString &type)
{
	if (type == "follow") return QStringLiteral("Follow");
	if (type == "sub") return QStringLiteral("Sub");
	if (type == "resub") return QStringLiteral("Resub");
	if (type == "gift") return QStringLiteral("Gift");
	if (type == "cheer") return QStringLiteral("Bits");
	if (type == "raid") return QStringLiteral("Raid");
	return QStringLiteral("Canje");
}

class ActivityCardDelegate : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const override
	{
		return QSize(option.rect.width(), 54);
	}

	void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
	{
		p->save();
		p->setRenderHint(QPainter::Antialiasing, true);

		const QString platform = index.data(ActivityFeedModel::PlatformRole).toString();
		const QString type = index.data(ActivityFeedModel::TypeRole).toString();
		const QString user = index.data(ActivityFeedModel::UserRole).toString();
		const QString detail = index.data(ActivityFeedModel::DetailRole).toString();
		const QString timeStr = index.data(ActivityFeedModel::TimeRole).toString();

		const QColor accent = accentForType(type);
		const bool hovered = (option.state & QStyle::State_MouseOver) != 0;

		const QRectF rowRect = QRectF(option.rect);
		if (hovered) {
			p->fillRect(rowRect, QColor("#181A20"));
		}

		// Subtle 1px hairline separator + crisp 3px left semantic bar
		p->setPen(QPen(QColor("#1D2028"), 1.0));
		p->drawLine(QPointF(rowRect.left() + 8, rowRect.bottom() - 0.5),
			    QPointF(rowRect.right() - 8, rowRect.bottom() - 0.5));
		p->fillRect(QRectF(rowRect.left(), rowRect.top() + 4, 3.0, rowRect.height() - 8), accent);

		const qreal contentLeft = rowRect.left() + 12.0;
		const qreal contentRight = rowRect.right() - 10.0;
		const qreal topY = rowRect.top() + 7.0;

		// Platform pill (TW / YT)
		const bool isYT = (platform == "youtube");
		const QString platText = isYT ? QStringLiteral("YT") : QStringLiteral("TW");
		const QColor platBg = isYT ? QColor("#D9383D") : QColor("#7B4CE2");
		const QRectF platRect(contentLeft, topY + 1, 22, 16);
		p->setPen(Qt::NoPen);
		p->setBrush(platBg);
		p->drawRoundedRect(platRect, 3.0, 3.0);

		QFont platFont = ui::uiFont(7, QFont::Bold);
		p->setFont(platFont);
		p->setPen(Qt::white);
		p->drawText(platRect, Qt::AlignCenter, platText);

		// Event type pill
		const QString typeTag = badgeForType(type);
		QFont tagFont = ui::uiFont(7, QFont::Bold);
		p->setFont(tagFont);
		const int tagW = QFontMetrics(tagFont).horizontalAdvance(typeTag) + 10;
		const QRectF tagRect(platRect.right() + 5, topY + 1, tagW, 16);
		QColor tagBg = accent;
		tagBg.setAlpha(38);
		p->setBrush(tagBg);
		p->setPen(QPen(accent, 0.8));
		p->drawRoundedRect(tagRect, 3.0, 3.0);
		p->setPen(accent.lighter(130));
		p->drawText(tagRect, Qt::AlignCenter, typeTag);

		// Time (right-aligned tabular mono)
		QFont timeFont = ui::monoFont(7, QFont::Normal);
		p->setFont(timeFont);
		const int timeW = QFontMetrics(timeFont).horizontalAdvance(timeStr) + 4;
		const QRectF timeRect(contentRight - timeW, topY, timeW, 18);
		p->setPen(QColor("#6E7483"));
		p->drawText(timeRect, Qt::AlignRight | Qt::AlignVCenter, timeStr);

		// Username
		QFont userFont = ui::uiFont(9, QFont::Bold);
		p->setFont(userFont);
		const qreal userLeft = tagRect.right() + 7;
		const qreal userWidth = qMax<qreal>(20.0, timeRect.left() - userLeft - 6);
		const QString elidedUser =
			QFontMetrics(userFont).elidedText(user, Qt::ElideRight, static_cast<int>(userWidth));
		p->setPen(QColor("#ECEEF2"));
		p->drawText(QRectF(userLeft, topY - 1, userWidth, 20), Qt::AlignLeft | Qt::AlignVCenter, elidedUser);

		// Detail line
		QFont detailFont = ui::uiFont(8, QFont::Normal);
		p->setFont(detailFont);
		const qreal detailWidth = qMax<qreal>(40.0, contentRight - contentLeft);
		const QString elidedDetail =
			QFontMetrics(detailFont).elidedText(detail, Qt::ElideRight, static_cast<int>(detailWidth));
		p->setPen(QColor("#9EA4B3"));
		p->drawText(QRectF(contentLeft, rowRect.top() + 28, detailWidth, 18), Qt::AlignLeft | Qt::AlignVCenter,
			    elidedDetail);

		p->restore();
	}
};

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// ActivityFeedModel & ActivityFilterProxyModel
// ─────────────────────────────────────────────────────────────────────────────

ActivityFeedModel::ActivityFeedModel(QObject *parent) : QAbstractListModel(parent) {}

int ActivityFeedModel::rowCount(const QModelIndex &parent) const
{
	return parent.isValid() ? 0 : static_cast<int>(m_items.size());
}

QVariant ActivityFeedModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
		return {};
	}
	const NativeActivityItem &it = m_items[index.row()];
	switch (role) {
	case PlatformRole:
		return it.platform;
	case TypeRole:
		return it.type;
	case UserRole:
		return it.user;
	case DetailRole:
		return it.detail;
	case TimeRole:
		return it.timeText;
	default:
		return {};
	}
}

void ActivityFeedModel::setItems(QVector<NativeActivityItem> items)
{
	beginResetModel();
	if (items.size() > kMaxActivityItems) {
		items.resize(kMaxActivityItems);
	}
	m_items = std::move(items);
	endResetModel();
}

void ActivityFeedModel::prependItem(const NativeActivityItem &item)
{
	beginInsertRows(QModelIndex(), 0, 0);
	m_items.prepend(item);
	endInsertRows();

	if (m_items.size() > kMaxActivityItems) {
		const int lastRow = static_cast<int>(m_items.size()) - 1;
		beginRemoveRows(QModelIndex(), lastRow, lastRow);
		m_items.removeLast();
		endRemoveRows();
	}
}

void ActivityFeedModel::clear()
{
	if (m_items.isEmpty()) {
		return;
	}
	beginResetModel();
	m_items.clear();
	endResetModel();
}

ActivityFilterProxyModel::ActivityFilterProxyModel(QObject *parent) : QSortFilterProxyModel(parent) {}

void ActivityFilterProxyModel::setFilterKey(const QString &key)
{
	if (m_filterKey == key) {
		return;
	}
	beginFilterChange();
	m_filterKey = key;
	endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

bool ActivityFilterProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	if (m_filterKey == "all") {
		return true;
	}
	const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);
	if (m_filterKey == "twitch" || m_filterKey == "youtube") {
		return idx.data(ActivityFeedModel::PlatformRole).toString() == m_filterKey;
	}
	if (m_filterKey == "support") {
		const QString type = idx.data(ActivityFeedModel::TypeRole).toString();
		return type == "sub" || type == "resub" || type == "gift" || type == "cheer";
	}
	return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// ActivityFeedDockWidget
// ─────────────────────────────────────────────────────────────────────────────

ActivityFeedDockWidget::ActivityFeedDockWidget(DurianApiClient *api, QWidget *parent)
	: QWidget(parent),
	  m_api(api)
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);
	setStyleSheet(ui::consoleBaseStyleSheet());

	m_model = new ActivityFeedModel(this);
	m_proxy = new ActivityFilterProxyModel(this);
	m_proxy->setSourceModel(m_model);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);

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
	icLbl->setPixmap(ui::svgIcon(ui::icons::kBolt, QColor("#D4A72C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Actividad", header);
	title->setObjectName("dockTitle");
	hLay->addWidget(title);

	m_countBadge = new QLabel("0", header);
	m_countBadge->setObjectName("monoCount");
	m_countBadge->setFont(ui::monoFont(9, QFont::Bold));
	hLay->addWidget(m_countBadge);
	hLay->addStretch(1);

	auto *simToggle = new QPushButton("Simular", header);
	simToggle->setObjectName("btnQuiet");
	simToggle->setCheckable(true);
	connect(simToggle, &QPushButton::toggled, this, [this](bool on) { m_simBar->setVisible(on); });
	hLay->addWidget(simToggle);

	auto *clearBtn = new QPushButton("Limpiar", header);
	clearBtn->setObjectName("btnQuiet");
	connect(clearBtn, &QPushButton::clicked, this, [this]() {
		m_model->clear();
		updateCountUi();
	});
	hLay->addWidget(clearBtn);
	layout->addWidget(header);

	// ── 2. SEGMENTED FILTER PILLS ──
	auto *filterRow = new QHBoxLayout();
	filterRow->setContentsMargins(8, 7, 8, 6);
	filterRow->setSpacing(4);

	const QVector<std::pair<QString, QString>> filters = {
		{"all", "Todos"}, {"twitch", "Twitch"}, {"youtube", "YouTube"}, {"support", "Subs y Bits"},
	};
	for (const auto &f : filters) {
		auto *btn = new QPushButton(f.second, this);
		btn->setObjectName("segBtn");
		btn->setCheckable(true);
		btn->setChecked(f.first == "all");
		connect(btn, &QPushButton::clicked, this, [this, key = f.first, btn]() {
			for (QPushButton *b : m_filterBtns) {
				b->setChecked(b == btn);
			}
			m_proxy->setFilterKey(key);
			updateCountUi();
		});
		m_filterBtns.push_back(btn);
		filterRow->addWidget(btn, 1);
	}
	layout->addLayout(filterRow);

	// ── 3. SIMULATOR STRIP (HIDDEN BY DEFAULT) ──
	m_simBar = new QWidget(this);
	auto *simLay = new QHBoxLayout(m_simBar);
	simLay->setContentsMargins(8, 0, 8, 6);
	simLay->setSpacing(5);
	auto addSim = [&](const QString &lbl, const QString &type, const QString &plat) {
		auto *b = new QPushButton(lbl, m_simBar);
		b->setObjectName("segBtn");
		connect(b, &QPushButton::clicked, this, [this, type, plat]() { triggerSimulation(type, plat); });
		simLay->addWidget(b, 1);
	};
	addSim("+ Follow", "follow", "twitch");
	addSim("+ Sub", "sub", "twitch");
	addSim("+ Super Chat", "cheer", "youtube");
	addSim("+ Raid", "raid", "twitch");
	m_simBar->hide();
	layout->addWidget(m_simBar);

	// ── 4. EMPTY STATE + MODEL/VIEW CARD LIST ──
	m_emptyLabel = new QLabel("Sin eventos todavía.\nActiva 'Simular' arriba para probar una alerta.", this);
	m_emptyLabel->setObjectName("emptyState");
	m_emptyLabel->setAlignment(Qt::AlignCenter);
	m_emptyLabel->setWordWrap(true);
	layout->addWidget(m_emptyLabel);

	m_list = new QListView(this);
	m_list->setModel(m_proxy);
	m_list->setItemDelegate(new ActivityCardDelegate(m_list));
	m_list->setUniformItemSizes(true);
	m_list->setMouseTracking(true);
	m_list->setSelectionMode(QAbstractItemView::NoSelection);
	m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
	m_list->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(m_list, &QListView::customContextMenuRequested, this, [this](const QPoint &pos) {
		QMenu menu(this);
		const QModelIndex idx = m_list->indexAt(pos);
		if (idx.isValid()) {
			const QString user = idx.data(ActivityFeedModel::UserRole).toString();
			if (!user.isEmpty()) {
				menu.addAction("Copiar usuario (" + user + ")", this,
					       [user]() { QApplication::clipboard()->setText(user); });
			}
		}
		menu.addAction("Limpiar feed local", this, [this]() {
			m_model->clear();
			updateCountUi();
		});
		menu.exec(m_list->mapToGlobal(pos));
	});
	layout->addWidget(m_list, 1);

	connect(m_proxy, &QAbstractItemModel::rowsInserted, this, &ActivityFeedDockWidget::updateCountUi);
	connect(m_proxy, &QAbstractItemModel::rowsRemoved, this, &ActivityFeedDockWidget::updateCountUi);
	connect(m_proxy, &QAbstractItemModel::modelReset, this, &ActivityFeedDockWidget::updateCountUi);

	if (m_api) {
		connect(m_api, &DurianApiClient::sseConnectionChanged, this,
			&ActivityFeedDockWidget::updateConnectionBadge);
		connect(m_api, &DurianApiClient::sseEventReceived, this, &ActivityFeedDockWidget::handleSseEvent);
		connect(m_api, &DurianApiClient::engineReady, this, [this]() {
			if (!m_historyLoaded) {
				loadInitialHistory();
			}
		});
		updateConnectionBadge(m_api->isSseConnected());
		if (m_api->isEngineReady()) {
			loadInitialHistory();
		}
	}

	updateCountUi();
}

void ActivityFeedDockWidget::updateConnectionBadge(bool connected)
{
	if (!m_liveDot) {
		return;
	}
	m_liveDot->setText(connected ? QStringLiteral("En vivo") : QStringLiteral("Conectando"));
	ui::setWidgetRole(m_liveDot, connected ? QStringLiteral("pillOk") : QStringLiteral("pillWarn"));
}

void ActivityFeedDockWidget::updateCountUi()
{
	const int visibleCount = m_proxy ? m_proxy->rowCount() : 0;
	if (m_countBadge) {
		m_countBadge->setText(QString::number(visibleCount));
	}
	if (m_emptyLabel) {
		m_emptyLabel->setVisible(visibleCount == 0);
	}
}

void ActivityFeedDockWidget::loadInitialHistory()
{
	if (!m_api) {
		return;
	}
	QNetworkReply *reply = m_api->get(QStringLiteral("/activity"));
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		if (reply->error() == QNetworkReply::NoError) {
			const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
			if (doc.isArray()) {
				QVector<NativeActivityItem> loaded;
				for (const QJsonValue &v : doc.array()) {
					if (!v.isObject()) continue;
					const QJsonObject o = v.toObject();
					NativeActivityItem item;
					item.platform = o.value("platform").toString() == "youtube" ? "youtube" : "twitch";
					item.type = o.value("type").toString("follow");
					item.user = o.value("user").toString("Usuario");
					item.detail = o.value("message").toString(o.value("detail").toString());
					const qint64 ts = static_cast<qint64>(o.value("timestamp").toDouble(0));
					item.timeText = ts > 0 ? QDateTime::fromMSecsSinceEpoch(ts).toString("HH:mm")
							       : QDateTime::currentDateTime().toString("HH:mm");
					loaded.push_back(item);
					if (loaded.size() >= 60) break;
				}
				m_model->setItems(std::move(loaded));
				m_historyLoaded = true;
			}
		}
		reply->deleteLater();
	});
}

void ActivityFeedDockWidget::handleSseEvent(const QString &ev, const QJsonObject &p)
{
	if (ev == "chat:message") {
		return;
	}

	NativeActivityItem item;
	item.platform = p.value("platform").toString() == "youtube" ? "youtube" : "twitch";
	item.timeText = QDateTime::currentDateTime().toString("HH:mm");

	if (ev == "channel:follow") {
		item.type = "follow";
		item.user = p.value("userDisplayName").toString("Seguidor");
		item.detail = item.platform == "youtube" ? "Nuevo suscriptor de YouTube" : "Empezó a seguir el canal";
	} else if (ev == "channel:subscribe") {
		item.type = "sub";
		item.user = p.value("userDisplayName").toString("Suscriptor");
		item.detail = item.platform == "youtube" ? "Nuevo miembro del canal"
							 : QString("Suscripción Tier %1").arg(p.value("tier").toString("1"));
	} else if (ev == "channel:subscription-message") {
		item.type = "resub";
		item.user = p.value("userDisplayName").toString("Suscriptor");
		const QString msg = p.value("messageText").toString();
		item.detail = QString("%1 meses%2").arg(p.value("cumulativeMonths").toInt(1)).arg(msg.isEmpty() ? "" : " · " + msg);
	} else if (ev == "channel:subgift") {
		item.type = "gift";
		item.user = p.value("gifterDisplayName").toString("Anónimo");
		item.detail = QString("Regaló %1 suscripción(es)").arg(p.value("amount").toInt(1));
	} else if (ev == "channel:cheer") {
		item.type = "cheer";
		item.user = p.value("userDisplayName").toString("Anónimo");
		const QString amt = p.value("formattedAmount").toString(QString("%1 Bits").arg(p.value("bits").toInt(100)));
		const QString msg = p.value("message").toString();
		item.detail = msg.isEmpty() ? amt : QString("%1 · %2").arg(amt, msg);
	} else if (ev == "channel:raid") {
		item.type = "raid";
		item.user = p.value("fromDisplayName").toString("Raid");
		item.detail = QString("Raid con %1 espectadores").arg(p.value("viewerCount").toInt(1));
	} else if (ev == "channel:redemption") {
		item.type = "redemption";
		item.user = p.value("userDisplayName").toString("Usuario");
		const QString inp = p.value("input").toString();
		item.detail = inp.isEmpty() ? p.value("rewardTitle").toString()
					    : QString("%1 · %2").arg(p.value("rewardTitle").toString(), inp);
	} else {
		return;
	}

	m_model->prependItem(item);
}

void ActivityFeedDockWidget::triggerSimulation(const QString &type, const QString &platform)
{
	if (!m_api) {
		return;
	}
	QJsonObject body;
	body["channel"] = "default";
	body["type"] = type;
	body["platform"] = platform;
	body["user"] = platform == "youtube" ? "ViewerYT" : "ViewerTW";
	if (type == "cheer") body["amount"] = 500;
	QNetworkReply *r = m_api->postJson(QStringLiteral("/activity/simulate"), body);
	connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
}

} // namespace durian
