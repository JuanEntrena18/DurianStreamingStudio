/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Activity Feed Dock (Twitch + YT)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "activity-feed-dock.hpp"
#include "engine-manager.hpp"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QNetworkRequest>
#include <QUrl>
#include <QVBoxLayout>

namespace durian {

ActivityFeedDockWidget::ActivityFeedDockWidget(EngineManager *engine, QWidget *parent)
	: QWidget(parent),
	  m_engine(engine)
{
	setMinimumSize(250, 260);
	setStyleSheet(
		"QWidget#afRoot { background: #090814; color: #f1f5f9; }"
		"QWidget#afHeader { background: #100e20; border-bottom: 1px solid #23203d; }"
		"QLabel#afTitle { color: #f8fafc; font-size: 12px; font-weight: 700; }"
		"QLabel#afCount { background: #1f1b38; color: #cbd5e1; border-radius: 8px; padding: 1px 7px; font-size: 10px; font-weight: 700; }"
		"QPushButton { background: transparent; color: #94a3b8; border: 1px solid transparent; border-radius: 5px; padding: 3px 6px; font-size: 10px; font-weight: 700; }"
		"QPushButton:hover { color: #ffffff; background: rgba(255,255,255,14); }"
		"QPushButton:checked { background: rgba(124,58,237,65); border-color: #8b5cf6; color: #ffffff; }"
		"QPushButton#simToggle { background: rgba(124,58,237,40); border-color: rgba(139,92,246,110); color: #d8b4fe; }"
		"QPushButton#simBtn { background: #141226; border-color: #2e2950; color: #e2e8f0; }"
		"QListWidget { background: #090814; border: none; outline: none; padding: 4px; }"
		"QListWidget::item { background: #121022; border-radius: 7px; margin: 2px 3px; padding: 6px 8px; color: #e2e8f0; }"
		"QListWidget::item:hover { background: #1a1733; }");
	setObjectName("afRoot");

	m_net = new QNetworkAccessManager(this);
	m_reconnectTimer = new QTimer(this);
	m_reconnectTimer->setSingleShot(true);
	connect(m_reconnectTimer, &QTimer::timeout, this, &ActivityFeedDockWidget::startStream);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);

	// Header
	auto *header = new QWidget(this);
	header->setObjectName("afHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(8, 6, 8, 6);
	hLay->setSpacing(6);

	auto *title = new QLabel("Feed de Actividad", header);
	title->setObjectName("afTitle");
	hLay->addWidget(title);

	m_countBadge = new QLabel("0", header);
	m_countBadge->setObjectName("afCount");
	hLay->addWidget(m_countBadge);
	hLay->addStretch(1);

	auto *simToggle = new QPushButton("Probar", header);
	simToggle->setObjectName("simToggle");
	simToggle->setCheckable(true);
	connect(simToggle, &QPushButton::toggled, this, [this](bool on) { m_simBar->setVisible(on); });
	hLay->addWidget(simToggle);
	layout->addWidget(header);

	// Filter row
	auto *filterRow = new QHBoxLayout();
	filterRow->setContentsMargins(6, 5, 6, 5);
	filterRow->setSpacing(4);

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

	// Simulator strip (hidden by default)
	m_simBar = new QWidget(this);
	auto *simLay = new QHBoxLayout(m_simBar);
	simLay->setContentsMargins(6, 0, 6, 6);
	simLay->setSpacing(4);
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

	// Activity list
	m_list = new QListWidget(this);
	m_list->setWordWrap(true);
	m_list->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(m_list, &QListWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
		QMenu menu(this);
		QListWidgetItem *cur = m_list->itemAt(pos);
		if (cur) {
			const QString user = cur->data(Qt::UserRole).toString();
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

	QTimer::singleShot(1500, this, [this]() {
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

		const QString plat = it.platform == "youtube" ? "[YT]" : "[TW]";
		const QString icon = it.type == "follow" ? "♥"
				     : it.type == "raid" ? "⚡"
				     : it.type == "cheer" ? "💎"
				     : it.type == "gift" ? "🎁"
							 : "★";

		const QString text = QString("%1 %2 %3  (%4)\n%5").arg(plat, icon, it.user, it.timeText, it.detail);
		auto *row = new QListWidgetItem(text, m_list);
		row->setData(Qt::UserRole, it.user);
		++visibleCount;
	}
	m_countBadge->setText(QString::number(visibleCount));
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
