/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Giveaways Dock
    Real-time keyword entry via shared SSE + cryptographic random winner picker
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "giveaway-dock.hpp"
#include "durian-api-client.hpp"
#include "durian-ui-kit.hpp"

#include <QApplication>
#include <QClipboard>
#include <QHBoxLayout>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QStyle>
#include <QFrame>
#include <QScrollArea>
#include <QVBoxLayout>

namespace durian {

GiveawayDockWidget::GiveawayDockWidget(DurianApiClient *api, QWidget *parent) : QWidget(parent), m_api(api)
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);

	setStyleSheet(
		ui::consoleBaseStyleSheet() +
		"QLabel#winnerCard { background: #1D1A12; border: 1px solid #E8B93C; border-radius: 7px; "
		"  padding: 10px; color: #FBE49E; font-size: 14px; font-weight: 700; }");

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// Header
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	m_stateBadge = new QLabel("Cerrado", header);
	m_stateBadge->setObjectName("pillIdle");
	hLay->addWidget(m_stateBadge);

	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kGift, QColor("#D4A72C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Sorteos", header);
	title->setObjectName("dockTitle");
	hLay->addWidget(title);

	m_countBadge = new QLabel("0", header);
	m_countBadge->setObjectName("monoCount");
	m_countBadge->setFont(ui::monoFont(9, QFont::Bold));
	hLay->addWidget(m_countBadge);
	hLay->addStretch(1);

	auto *clearBtn = new QPushButton("Limpiar", header);
	clearBtn->setIcon(ui::svgIcon(ui::icons::kTrash, QColor("#8F98AC"), 13));
	clearBtn->setObjectName("btnQuiet");
	connect(clearBtn, &QPushButton::clicked, this, &GiveawayDockWidget::clearEntrants);
	hLay->addWidget(clearBtn);
	outer->addWidget(header);

	// Body
	auto *body = new QWidget(this);
	body->setProperty("durianRoot", true);
	auto *lay = new QVBoxLayout(body);
	lay->setContentsMargins(10, 10, 10, 10);
	lay->setSpacing(8);

	// Keyword input
	auto *kwRow = new QHBoxLayout();
	kwRow->setSpacing(6);
	m_keywordEdit = new QLineEdit("!sorteo", body);
	m_keywordEdit->setPlaceholderText("Palabra clave en el chat (ej. !sorteo)");
	kwRow->addWidget(m_keywordEdit, 1);

	m_toggleBtn = new QPushButton("Abrir sorteo", body);
	m_toggleBtn->setIcon(ui::svgIcon(ui::icons::kPlay, QColor("#C8F5E1"), 12));
	m_toggleBtn->setObjectName("btnStart");
	m_toggleBtn->setCheckable(true);
	connect(m_toggleBtn, &QPushButton::toggled, this, &GiveawayDockWidget::toggleOpen);
	kwRow->addWidget(m_toggleBtn);
	lay->addLayout(kwRow);

	// Options
	m_announceCheck = new QCheckBox("Anunciar apertura y ganador en el chat", body);
	m_announceCheck->setChecked(true);
	lay->addWidget(m_announceCheck);

	m_excludeWinnersCheck = new QCheckBox("Evitar repetir ganadores en esta sesión", body);
	m_excludeWinnersCheck->setChecked(true);
	lay->addWidget(m_excludeWinnersCheck);

	// Winner highlight card
	m_winnerCard = new QLabel(body);
	m_winnerCard->setObjectName("winnerCard");
	m_winnerCard->setAlignment(Qt::AlignCenter);
	m_winnerCard->setWordWrap(true);
	m_winnerCard->hide();
	lay->addWidget(m_winnerCard);

	// Pick winner button
	auto *pickRow = new QHBoxLayout();
	pickRow->setSpacing(6);
	m_pickBtn = new QPushButton("Elegir ganador", body);
	m_pickBtn->setIcon(ui::svgIcon(ui::icons::kStar, QColor("#0C0E13"), 13));
	m_pickBtn->setObjectName("btnAccent");
	m_pickBtn->setEnabled(false);
	connect(m_pickBtn, &QPushButton::clicked, this, &GiveawayDockWidget::pickWinner);
	pickRow->addWidget(m_pickBtn, 1);

	auto *copyWinnerBtn = new QPushButton("Copiar", body);
	copyWinnerBtn->setIcon(ui::svgIcon(ui::icons::kCopy, QColor("#D5DBE7"), 13));
	copyWinnerBtn->setToolTip("Copiar último ganador");
	connect(copyWinnerBtn, &QPushButton::clicked, this, [this]() {
		if (!m_lastWinner.isEmpty()) {
			QApplication::clipboard()->setText(m_lastWinner);
			flashStatus("Ganador copiado: " + m_lastWinner);
		}
	});
	pickRow->addWidget(copyWinnerBtn);
	lay->addLayout(pickRow);

	// Entrants list
	m_list = new QListWidget(body);
	m_list->setObjectName("panelList");
	m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	lay->addWidget(m_list, 1);

	auto *scroll = new QScrollArea(this);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(body);
	outer->addWidget(scroll, 1);

	// Status toast
	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->hide();
	outer->addWidget(m_statusLabel);

	m_statusTimer = new QTimer(this);
	m_statusTimer->setSingleShot(true);
	connect(m_statusTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	if (m_api) {
		connect(m_api, &DurianApiClient::sseEventReceived, this, &GiveawayDockWidget::handleSseEvent);
	}
}

void GiveawayDockWidget::flashStatus(const QString &msg, bool isAlert)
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

void GiveawayDockWidget::toggleOpen(bool open)
{
	m_open = open;
	m_keywordEdit->setEnabled(!open);

	m_stateBadge->setText(open ? QStringLiteral("Abierto") : QStringLiteral("Cerrado"));
	ui::setWidgetRole(m_stateBadge, open ? QStringLiteral("pillOk") : QStringLiteral("pillIdle"));

	m_toggleBtn->setText(open ? QStringLiteral("Cerrar") : QStringLiteral("Abrir sorteo"));
	ui::setWidgetRole(m_toggleBtn, open ? QStringLiteral("btnDanger") : QStringLiteral("btnStart"));

	if (open && m_announceCheck->isChecked() && m_api && m_api->isEngineReady()) {
		const QString kw = m_keywordEdit->text().trimmed();
		if (!kw.isEmpty()) {
			QNetworkReply *r = m_api->postJson(
				QStringLiteral("/chat/send"),
				QJsonObject{{"text", QStringLiteral("¡Sorteo abierto! Escribe %1 en el chat para participar.").arg(kw)}});
			connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
		}
	}
	flashStatus(open ? "Sorteo abierto: capturando participantes del chat" : "Inscripciones cerradas");
}

void GiveawayDockWidget::handleSseEvent(const QString &ev, const QJsonObject &p)
{
	if (!m_open || ev != "chat:message" || p.value("isHistory").toBool(false)) {
		return;
	}
	const QString kw = m_keywordEdit->text().trimmed();
	if (kw.isEmpty()) {
		return;
	}
	const QString text = p.value("text").toString().trimmed();
	if (!text.startsWith(kw, Qt::CaseInsensitive)) {
		return;
	}
	const QJsonObject userObj = p.value("user").toObject();
	const QString author = userObj.value("displayName").toString("Viewer").trimmed();
	if (author.isEmpty()) {
		return;
	}
	const QString key = author.toLower();
	if (m_entrants.contains(key)) {
		return;
	}
	if (m_excludeWinnersCheck->isChecked() && m_pastWinners.contains(key)) {
		return;
	}

	m_entrants.insert(key);
	const QString plat = p.value("platform").toString() == "youtube" ? QStringLiteral("[YT] ") : QStringLiteral("[TW] ");
	auto *item = new QListWidgetItem(plat + author, m_list);
	item->setData(Qt::UserRole, author);
	m_list->scrollToBottom();
	updateCounts();
}

void GiveawayDockWidget::pickWinner()
{
	const int count = m_list->count();
	if (count <= 0) {
		return;
	}
	const int idx = QRandomGenerator::global()->bounded(count);
	QListWidgetItem *item = m_list->item(idx);
	if (!item) {
		return;
	}
	m_list->setCurrentRow(idx);
	const QString winner = item->data(Qt::UserRole).toString();
	m_lastWinner = winner;
	m_pastWinners.insert(winner.toLower());

	m_winnerCard->setText(QStringLiteral("GANADOR: %1").arg(winner));
	m_winnerCard->show();

	if (m_announceCheck->isChecked() && m_api && m_api->isEngineReady()) {
		QNetworkReply *r = m_api->postJson(
			QStringLiteral("/chat/send"),
			QJsonObject{{"text", QStringLiteral("¡Enhorabuena @%1! Has ganado el sorteo.").arg(winner)}});
		connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
	}
	flashStatus("Ganador elegido: " + winner);
}

void GiveawayDockWidget::clearEntrants()
{
	m_entrants.clear();
	m_list->clear();
	m_winnerCard->hide();
	updateCounts();
	flashStatus("Lista de participantes reiniciada");
}

void GiveawayDockWidget::updateCounts()
{
	const int n = m_list->count();
	m_countBadge->setText(QString::number(n));
	m_pickBtn->setEnabled(n > 0);
}

} // namespace durian
