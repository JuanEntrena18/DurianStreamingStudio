/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Activity Feed Dock (Twitch + YT)
    Broadcast-grade color-coded event cards with live SSE stream
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "activity-feed-dock.hpp"
#include "engine-manager.hpp"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QUrl>
#include <QVBoxLayout>

namespace durian {

namespace {

constexpr int kRolePlatform = Qt::UserRole + 1;
constexpr int kRoleType = Qt::UserRole + 2;
constexpr int kRoleUser = Qt::UserRole + 3;
constexpr int kRoleDetail = Qt::UserRole + 4;
constexpr int kRoleTime = Qt::UserRole + 5;

QColor accentForType(const QString &type)
{
	if (type == "follow") return QColor(16, 185, 129);      // Emerald
	if (type == "sub" || type == "resub") return QColor(245, 158, 11); // Gold
	if (type == "gift") return QColor(168, 85, 247);        // Purple
	if (type == "cheer") return QColor(236, 72, 153);       // Pink/Magenta
	if (type == "raid") return QColor(34, 211, 238);        // Cyan
	return QColor(99, 102, 241);                            // Indigo (redemption/other)
}

QString badgeForType(const QString &type)
{
	if (type == "follow") return QStringLiteral("FOLLOW");
	if (type == "sub") return QStringLiteral("SUB");
	if (type == "resub") return QStringLiteral("RESUB");
	if (type == "gift") return QStringLiteral("GIFT");
	if (type == "cheer") return QStringLiteral("BITS");
	if (type == "raid") return QStringLiteral("RAID");
	return QStringLiteral("CANJE");
}

class ActivityCardDelegate : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const override
	{
		return QSize(option.rect.width(), 58);
	}

	void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
	{
		p->save();
		p->setRenderHint(QPainter::Antialiasing, true);

		const QString platform = index.data(kRolePlatform).toString();
		const QString type = index.data(kRoleType).toString();
		const QString user = index.data(kRoleUser).toString();
		const QString detail = index.data(kRoleDetail).toString();
		const QString timeStr = index.data(kRoleTime).toString();

		const QColor accent = accentForType(type);
		const bool hovered = (option.state & QStyle::State_MouseOver) != 0;

		// Outer card rect with vertical spacing
		const QRectF cardRect = QRectF(option.rect).adjusted(5, 3, -5, -3);

		QPainterPath cardPath;
		cardPath.addRoundedRect(cardRect, 8.0, 8.0);
		p->fillPath(cardPath, hovered ? QColor(25, 31, 50) : QColor(18, 22, 36));
		p->setPen(QPen(hovered ? accent : QColor(35, 42, 64), 1.0));
		p->drawPath(cardPath);

		// Left semantic stripe (4px) clipped to card
		p->save();
		p->setClipPath(cardPath);
		p->fillRect(QRectF(cardRect.left(), cardRect.top(), 4.5, cardRect.height()), accent);
		p->restore();

		const qreal contentLeft = cardRect.left() + 12.0;
		const qreal contentRight = cardRect.right() - 10.0;
		const qreal topY = cardRect.top() + 8.0;

		// Platform pill (TW / YT)
		const bool isYT = (platform == "youtube");
		const QString platText = isYT ? "YT" : "TW";
		const QColor platBg = isYT ? QColor(220, 38, 38) : QColor(145, 70, 255);
		const QRectF platRect(contentLeft, topY + 1, 24, 16);
		p->setPen(Qt::NoPen);
		p->setBrush(platBg);
		p->drawRoundedRect(platRect, 4.0, 4.0);

		QFont platFont("Segoe UI", 8, QFont::Black);
		p->setFont(platFont);
		p->setPen(Qt::white);
		p->drawText(platRect, Qt::AlignCenter, platText);

		// Event type pill
		const QString typeTag = badgeForType(type);
		QFont tagFont("Segoe UI", 7, QFont::Bold);
		p->setFont(tagFont);
		const int tagW = QFontMetrics(tagFont).horizontalAdvance(typeTag) + 10;
		const QRectF tagRect(platRect.right() + 5, topY + 1, tagW, 16);
		QColor tagBg = accent;
		tagBg.setAlpha(45);
		p->setBrush(tagBg);
		p->setPen(QPen(accent, 0.8));
		p->drawRoundedRect(tagRect, 4.0, 4.0);
		p->setPen(accent.lighter(135));
		p->drawText(tagRect, Qt::AlignCenter, typeTag);

		// Time (right-aligned tabular mono)
		QFont timeFont("Cascadia Mono", 8, QFont::Medium);
		p->setFont(timeFont);
		const int timeW = QFontMetrics(timeFont).horizontalAdvance(timeStr) + 4;
		const QRectF timeRect(contentRight - timeW, topY, timeW, 18);
		p->setPen(QColor(100, 116, 139));
		p->drawText(timeRect, Qt::AlignRight | Qt::AlignVCenter, timeStr);

		// Username
		QFont userFont("Segoe UI", 10, QFont::Bold);
		p->setFont(userFont);
		const qreal userLeft = tagRect.right() + 7;
		const qreal userWidth = qMax<qreal>(20.0, timeRect.left() - userLeft - 6);
		const QString elidedUser = QFontMetrics(userFont).elidedText(user, Qt::ElideRight, static_cast<int>(userWidth));
		p->setPen(QColor(248, 250, 252));
		p->drawText(QRectF(userLeft, topY - 1, userWidth, 20), Qt::AlignLeft | Qt::AlignVCenter, elidedUser);

		// Detail line
		QFont detailFont("Segoe UI", 9, QFont::Normal);
		p->setFont(detailFont);
		const qreal detailWidth = qMax<qreal>(40.0, contentRight - contentLeft);
		const QString elidedDetail =
			QFontMetrics(detailFont).elidedText(detail, Qt::ElideRight, static_cast<int>(detailWidth));
		p->setPen(QColor(186, 198, 218));
		p->drawText(QRectF(contentLeft, cardRect.top() + 29, detailWidth, 18), Qt::AlignLeft | Qt::AlignVCenter,
			    elidedDetail);

		p->restore();
	}
};

} // namespace

ActivityFeedDockWidget::ActivityFeedDockWidget(EngineManager *engine, QWidget *parent)
	: QWidget(parent),
	  m_engine(engine)
{
	setObjectName("afRoot");
	setMinimumSize(255, 280);
	setStyleSheet(
		"QWidget#afRoot { background: #0a0c14; color: #f1f5f9; font-family: 'Segoe UI', sans-serif; }"
		"QWidget#afHeader { background: #121624; border-bottom: 1px solid #21273c; }"
		"QLabel#afTitle { color: #f8fafc; font-size: 12px; font-weight: 800; letter-spacing: 0.4px; }"
		"QLabel#afLiveOn { background: rgba(16,185,129,35); color: #34d399; border: 1px solid #10b981; "
		"  border-radius: 5px; padding: 2px 6px; font-size: 9px; font-weight: 900; }"
		"QLabel#afLiveOff { background: rgba(245,158,11,30); color: #fbbf24; border: 1px solid #f59e0b; "
		"  border-radius: 5px; padding: 2px 6px; font-size: 9px; font-weight: 900; }"
		"QLabel#afCount { background: #1c2236; color: #cbd5e1; border-radius: 6px; padding: 2px 7px; "
		"  font-family: 'Cascadia Mono', 'Consolas', monospace; font-size: 10px; font-weight: 800; }"
		"QPushButton { background: #141827; color: #94a3b8; border: 1px solid #232a42; border-radius: 7px; "
		"  padding: 6px 8px; font-size: 11px; font-weight: 700; min-height: 16px; }"
		"QPushButton:hover { color: #ffffff; background: #1e253b; border-color: #6366f1; }"
		"QPushButton:checked { background: #2e1d5c; border-color: #a78bfa; color: #ffffff; }"
		"QPushButton#hdrBtn { background: #1a2036; border-color: #2d3654; color: #cbd5e1; padding: 4px 8px; font-size: 10px; }"
		"QPushButton#hdrBtn:checked { background: #4c1d95; border-color: #a78bfa; color: #ffffff; }"
		"QPushButton#simBtn { background: #161b2c; border-color: #2c3554; color: #e2e8f0; padding: 6px 6px; font-size: 10px; }"
		"QPushButton#simBtn:hover { background: #242d4a; border-color: #8b5cf6; color: #ffffff; }"
		"QListWidget { background: #0a0c14; border: none; outline: none; }"
		"QLabel#emptyLbl { color: #64748b; font-size: 12px; font-weight: 600; padding: 24px 12px; }");

	m_net = new QNetworkAccessManager(this);
	m_reconnectTimer = new QTimer(this);
	m_reconnectTimer->setSingleShot(true);
	connect(m_reconnectTimer, &QTimer::timeout, this, &ActivityFeedDockWidget::startStream);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);

	// ── 1. HEADER BAR ──
	auto *header = new QWidget(this);
	header->setObjectName("afHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	m_liveDot = new QLabel("● SYNC", header);
	m_liveDot->setObjectName("afLiveOff");
	hLay->addWidget(m_liveDot);

	auto *title = new QLabel("ACTIVIDAD", header);
	title->setObjectName("afTitle");
	hLay->addWidget(title);

	m_countBadge = new QLabel("0", header);
	m_countBadge->setObjectName("afCount");
	hLay->addWidget(m_countBadge);
	hLay->addStretch(1);

	auto *simToggle = new QPushButton("⚡ Test", header);
	simToggle->setObjectName("hdrBtn");
	simToggle->setCheckable(true);
	connect(simToggle, &QPushButton::toggled, this, [this](bool on) { m_simBar->setVisible(on); });
	hLay->addWidget(simToggle);

	auto *clearBtn = new QPushButton("Limpiar", header);
	clearBtn->setObjectName("hdrBtn");
	connect(clearBtn, &QPushButton::clicked, this, [this]() {
		m_items.clear();
		rebuildList();
	});
	hLay->addWidget(clearBtn);
	layout->addWidget(header);

	// ── 2. TACTILE FILTER PILLS ──
	auto *filterRow = new QHBoxLayout();
	filterRow->setContentsMargins(8, 8, 8, 6);
	filterRow->setSpacing(5);

	const QVector<std::pair<QString, QString>> filters = {
		{"all", "Todos"}, {"twitch", "Twitch"}, {"youtube", "YouTube"}, {"support", "Subs/Bits"},
	};
	for (const auto &f : filters) {
		auto *btn = new QPushButton(f.second, this);
		btn->setCheckable(true);
		btn->setChecked(f.first == "all");
		connect(btn, &QPushButton::clicked, this, [this, key = f.first, btn]() {
			m_filter = key;
			for (QPushButton *b : m_filterBtns) {
				b->setChecked(b == btn);
			}
			rebuildList();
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
		b->setObjectName("simBtn");
		connect(b, &QPushButton::clicked, this, [this, type, plat]() { triggerSimulation(type, plat); });
		simLay->addWidget(b, 1);
	};
	addSim("+ Follow", "follow", "twitch");
	addSim("+ Sub", "sub", "twitch");
	addSim("+ SC YT", "cheer", "youtube");
	addSim("+ Raid", "raid", "twitch");
	m_simBar->hide();
	layout->addWidget(m_simBar);

	// ── 4. EMPTY STATE + CARD LIST ──
	m_emptyLabel = new QLabel("Esperando eventos de Twitch y YouTube...\nUsa '⚡ Test' para simular un evento.", this);
	m_emptyLabel->setObjectName("emptyLbl");
	m_emptyLabel->setAlignment(Qt::AlignCenter);
	m_emptyLabel->setWordWrap(true);
	layout->addWidget(m_emptyLabel);

	m_list = new QListWidget(this);
	m_list->setItemDelegate(new ActivityCardDelegate(m_list));
	m_list->setMouseTracking(true);
	m_list->setSelectionMode(QAbstractItemView::NoSelection);
	m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
	m_list->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(m_list, &QListWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
		QMenu menu(this);
		QListWidgetItem *cur = m_list->itemAt(pos);
		if (cur) {
			const QString user = cur->data(kRoleUser).toString();
			if (!user.isEmpty()) {
				menu.addAction("Copiar usuario (" + user + ")",
					       [user]() { QApplication::clipboard()->setText(user); });
			}
		}
		menu.addAction("Limpiar feed local", [this]() {
			m_items.clear();
			rebuildList();
		});
		menu.exec(m_list->mapToGlobal(pos));
	});
	layout->addWidget(m_list, 1);

	QTimer::singleShot(1200, this, [this]() {
		loadInitialHistory();
		startStream();
	});
}

ActivityFeedDockWidget::~ActivityFeedDockWidget()
{
	stopStream();
}

void ActivityFeedDockWidget::loadInitialHistory()
{
	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	QNetworkRequest req(QUrl(QStringLiteral("%1/activity").arg(base)));
	if (m_engine && !m_engine->localApiToken().isEmpty()) {
		req.setRawHeader("x-local-token", m_engine->localApiToken().toUtf8());
	}
	QNetworkReply *reply = m_net->get(req);
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		if (reply->error() == QNetworkReply::NoError) {
			const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
			if (doc.isArray()) {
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
					m_items.push_back(item);
					if (m_items.size() >= 60) break;
				}
				rebuildList();
			}
		}
		reply->deleteLater();
	});
}

void ActivityFeedDockWidget::startStream()
{
	stopStream();
	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	QNetworkRequest req(QUrl(QStringLiteral("%1/chat/stream").arg(base)));
	req.setRawHeader("Accept", "text/event-stream");
	if (m_engine && !m_engine->localApiToken().isEmpty()) {
		req.setRawHeader("x-local-token", m_engine->localApiToken().toUtf8());
	}
	m_sseReply = m_net->get(req);
	connect(m_sseReply, &QNetworkReply::readyRead, this, &ActivityFeedDockWidget::handleSseChunk);
	connect(m_sseReply, &QNetworkReply::finished, this, [this]() {
		if (m_liveDot) {
			m_liveDot->setText("● SYNC");
			m_liveDot->setObjectName("afLiveOff");
			m_liveDot->style()->unpolish(m_liveDot);
			m_liveDot->style()->polish(m_liveDot);
		}
		if (m_sseReply) {
			m_sseReply->deleteLater();
			m_sseReply = nullptr;
		}
		m_reconnectTimer->start(3000);
	});
}

void ActivityFeedDockWidget::stopStream()
{
	m_reconnectTimer->stop();
	if (m_sseReply) {
		m_sseReply->disconnect(this);
		m_sseReply->abort();
		m_sseReply->deleteLater();
		m_sseReply = nullptr;
	}
	m_sseBuffer.clear();
}

void ActivityFeedDockWidget::handleSseChunk()
{
	if (!m_sseReply) return;
	if (m_liveDot && m_liveDot->objectName() != "afLiveOn") {
		m_liveDot->setText("● LIVE");
		m_liveDot->setObjectName("afLiveOn");
		m_liveDot->style()->unpolish(m_liveDot);
		m_liveDot->style()->polish(m_liveDot);
	}
	m_sseBuffer.append(m_sseReply->readAll());
	int nl = -1;
	while ((nl = m_sseBuffer.indexOf('\n')) >= 0) {
		QByteArray line = m_sseBuffer.left(nl).trimmed();
		m_sseBuffer.remove(0, nl + 1);
		if (line.startsWith("data:")) {
			handleSseEventJson(line.mid(5).trimmed());
		}
	}
}

void ActivityFeedDockWidget::handleSseEventJson(const QByteArray &jsonBytes)
{
	const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
	if (!doc.isObject()) return;
	const QJsonObject root = doc.object();
	const QString ev = root.value("event").toString();
	if (ev == "chat:message") return;

	const QJsonObject p = root.value("payload").toObject();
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

	pushItem(item);
}

void ActivityFeedDockWidget::pushItem(const NativeActivityItem &item)
{
	m_items.prepend(item);
	while (m_items.size() > 80) {
		m_items.removeLast();
	}
	rebuildList();
}

void ActivityFeedDockWidget::rebuildList()
{
	m_list->clear();
	int visibleCount = 0;

	for (const NativeActivityItem &it : m_items) {
		if (m_filter == "twitch" && it.platform != "twitch") continue;
		if (m_filter == "youtube" && it.platform != "youtube") continue;
		if (m_filter == "support" && it.type != "sub" && it.type != "resub" && it.type != "gift" && it.type != "cheer") {
			continue;
		}

		auto *row = new QListWidgetItem(m_list);
		row->setData(kRolePlatform, it.platform);
		row->setData(kRoleType, it.type);
		row->setData(kRoleUser, it.user);
		row->setData(kRoleDetail, it.detail);
		row->setData(kRoleTime, it.timeText);
		++visibleCount;
	}
	m_countBadge->setText(QString::number(visibleCount));
	if (m_emptyLabel) {
		m_emptyLabel->setVisible(visibleCount == 0);
	}
}

void ActivityFeedDockWidget::triggerSimulation(const QString &type, const QString &platform)
{
	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	QNetworkRequest req(QUrl(QStringLiteral("%1/activity/simulate").arg(base)));
	req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
	if (m_engine && !m_engine->localApiToken().isEmpty()) {
		req.setRawHeader("x-local-token", m_engine->localApiToken().toUtf8());
	}
	QJsonObject body;
	body["channel"] = "default";
	body["type"] = type;
	body["platform"] = platform;
	body["user"] = platform == "youtube" ? "ViewerYT" : "ViewerTW";
	if (type == "cheer") body["amount"] = 500;
	QNetworkReply *r = m_net->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
	connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
}

} // namespace durian
