/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Predictions Dock
    Live binary predictions (!1 / !2) via shared SSE + custom QPainter split bar
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "prediction-dock.hpp"
#include "durian-api-client.hpp"
#include "durian-ui-kit.hpp"

#include <QHBoxLayout>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>
#include <QFrame>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace durian {

// ─────────────────────────────────────────────────────────────────────────────
// PredictionBarWidget — Custom QPainter Split Meter (Blue vs Pink)
// ─────────────────────────────────────────────────────────────────────────────

PredictionBarWidget::PredictionBarWidget(QWidget *parent) : QWidget(parent)
{
	setMinimumHeight(88);
}

void PredictionBarWidget::setStats(const QString &labelA, int votesA, const QString &labelB, int votesB, int winnerIdx)
{
	m_labelA = labelA.isEmpty() ? QStringLiteral("Opción 1") : labelA;
	m_labelB = labelB.isEmpty() ? QStringLiteral("Opción 2") : labelB;
	m_votesA = std::max(0, votesA);
	m_votesB = std::max(0, votesB);
	m_winnerIdx = winnerIdx;
	update();
}

void PredictionBarWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
	QPainterPath card;
	card.addRoundedRect(r, 7.0, 7.0);
	p.fillPath(card, QColor("#13161F"));
	p.setPen(QPen(QColor("#262C3D"), 1.0));
	p.drawPath(card);

	const int total = m_votesA + m_votesB;
	const double fracA = total > 0 ? static_cast<double>(m_votesA) / total : 0.5;
	const int pctA = total > 0 ? static_cast<int>(std::round(fracA * 100.0)) : 50;
	const int pctB = 100 - pctA;

	const qreal left = r.left() + 10.0;
	const qreal right = r.right() - 10.0;
	const qreal w = right - left;

	// Labels row
	p.setFont(QFont("Segoe UI", 9, QFont::Bold));
	p.setPen(QColor(96, 165, 250));
	const QString titleA = QStringLiteral("%1!1 · %2").arg(m_winnerIdx == 1 ? "★ " : "", m_labelA);
	p.drawText(QRectF(left, r.top() + 8, w * 0.5, 18), Qt::AlignLeft | Qt::AlignVCenter, titleA);

	p.setPen(QColor(244, 114, 182));
	const QString titleB = QStringLiteral("%1%2 · !2").arg(m_winnerIdx == 2 ? "★ " : "", m_labelB);
	p.drawText(QRectF(left + w * 0.5, r.top() + 8, w * 0.5, 18), Qt::AlignRight | Qt::AlignVCenter, titleB);

	// Split bar
	const QRectF barRect(left, r.top() + 34, w, 18.0);
	QPainterPath barClip;
	barClip.addRoundedRect(barRect, 6.0, 6.0);
	p.save();
	p.setClipPath(barClip);
	const qreal splitX = barRect.left() + barRect.width() * fracA;
	p.fillRect(QRectF(barRect.left(), barRect.top(), splitX - barRect.left(), barRect.height()), QColor(59, 130, 246));
	p.fillRect(QRectF(splitX, barRect.top(), barRect.right() - splitX, barRect.height()), QColor(236, 72, 153));
	p.restore();

	// Percentages & vote counts
	p.setFont(QFont("Cascadia Mono", 10, QFont::Bold));
	p.setPen(QColor(219, 234, 254));
	p.drawText(QRectF(left, r.top() + 58, w * 0.5, 18), Qt::AlignLeft | Qt::AlignVCenter,
		   QStringLiteral("%1% (%2)").arg(pctA).arg(m_votesA));

	p.setPen(QColor(252, 231, 243));
	p.drawText(QRectF(left + w * 0.5, r.top() + 58, w * 0.5, 18), Qt::AlignRight | Qt::AlignVCenter,
		   QStringLiteral("(%2) %1%").arg(pctB).arg(m_votesB));
}

// ─────────────────────────────────────────────────────────────────────────────
// PredictionDockWidget
// ─────────────────────────────────────────────────────────────────────────────

PredictionDockWidget::PredictionDockWidget(DurianApiClient *api, QWidget *parent) : QWidget(parent), m_api(api)
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);

	setStyleSheet(
		ui::consoleBaseStyleSheet() +
		"QPushButton#btnBlue { background: #1B365D; border: 1px solid #4EA1F3; color: #FFFFFF; font-weight: 700; }"
		"QPushButton#btnPink { background: #4A1C35; border: 1px solid #E55B8A; color: #FFFFFF; font-weight: 700; }");

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// Header
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	m_stateBadge = new QLabel("Lista", header);
	m_stateBadge->setObjectName("pillIdle");
	hLay->addWidget(m_stateBadge);

	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kStar, QColor("#E8B93C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Predicciones", header);
	title->setObjectName("dockTitle");
	hLay->addWidget(title);
	hLay->addStretch(1);

	m_timerLbl = new QLabel("00:00", header);
	m_timerLbl->setObjectName("monoCount");
	m_timerLbl->setFont(ui::monoFont(9, QFont::Bold));
	hLay->addWidget(m_timerLbl);
	outer->addWidget(header);

	// Body
	auto *body = new QWidget(this);
	body->setProperty("durianRoot", true);
	auto *lay = new QVBoxLayout(body);
	lay->setContentsMargins(10, 10, 10, 10);
	lay->setSpacing(8);

	m_titleEdit = new QLineEdit(body);
	m_titleEdit->setPlaceholderText("Pregunta (ej. ¿Ganamos esta partida?)");
	lay->addWidget(m_titleEdit);

	auto *optsRow = new QHBoxLayout();
	optsRow->setSpacing(6);
	m_optAEdit = new QLineEdit("Sí", body);
	m_optAEdit->setPlaceholderText("Opción !1");
	optsRow->addWidget(m_optAEdit, 1);

	m_optBEdit = new QLineEdit("No", body);
	m_optBEdit->setPlaceholderText("Opción !2");
	optsRow->addWidget(m_optBEdit, 1);
	lay->addLayout(optsRow);

	auto *durRow = new QHBoxLayout();
	durRow->setSpacing(6);
	auto *durLbl = new QLabel("Duración (segundos)", body);
	durLbl->setObjectName("mutedText");
	durRow->addWidget(durLbl);

	m_durationSpin = new QSpinBox(body);
	m_durationSpin->setRange(15, 600);
	m_durationSpin->setSingleStep(15);
	m_durationSpin->setValue(120);
	durRow->addWidget(m_durationSpin);
	durRow->addStretch(1);
	lay->addLayout(durRow);

	// Visual split bar
	m_bar = new PredictionBarWidget(body);
	lay->addWidget(m_bar);

	// Controls
	auto *ctrlRow = new QHBoxLayout();
	ctrlRow->setSpacing(6);
	m_startBtn = new QPushButton("Iniciar (!1 / !2)", body);
	m_startBtn->setObjectName("btnAccent");
	connect(m_startBtn, &QPushButton::clicked, this, &PredictionDockWidget::startPrediction);
	ctrlRow->addWidget(m_startBtn, 1);

	m_lockBtn = new QPushButton("Bloquear votos", body);
	connect(m_lockBtn, &QPushButton::clicked, this, &PredictionDockWidget::lockPrediction);
	ctrlRow->addWidget(m_lockBtn);
	lay->addLayout(ctrlRow);

	auto *resRow = new QHBoxLayout();
	resRow->setSpacing(6);
	m_winABtn = new QPushButton("Gana !1", body);
	m_winABtn->setObjectName("btnBlue");
	connect(m_winABtn, &QPushButton::clicked, this, [this]() { resolvePrediction(1); });
	resRow->addWidget(m_winABtn, 1);

	m_winBBtn = new QPushButton("Gana !2", body);
	m_winBBtn->setObjectName("btnPink");
	connect(m_winBBtn, &QPushButton::clicked, this, [this]() { resolvePrediction(2); });
	resRow->addWidget(m_winBBtn, 1);
	lay->addLayout(resRow);

	m_resetBtn = new QPushButton("Nueva predicción", body);
	connect(m_resetBtn, &QPushButton::clicked, this, &PredictionDockWidget::resetPrediction);
	lay->addWidget(m_resetBtn);

	lay->addStretch(1);
	auto *scroll = new QScrollArea(this);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(body);
	outer->addWidget(scroll, 1);

	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->hide();
	outer->addWidget(m_statusLabel);

	m_statusTimer = new QTimer(this);
	m_statusTimer->setSingleShot(true);
	connect(m_statusTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	m_countdownTimer = new QTimer(this);
	m_countdownTimer->setInterval(1000);
	connect(m_countdownTimer, &QTimer::timeout, this, &PredictionDockWidget::onCountdownTick);

	if (m_api) {
		connect(m_api, &DurianApiClient::sseEventReceived, this, &PredictionDockWidget::handleSseEvent);
	}

	updateUiState();
}

void PredictionDockWidget::flashStatus(const QString &msg, bool isAlert)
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

void PredictionDockWidget::announceInChat(const QString &text)
{
	if (!m_api || !m_api->isEngineReady() || text.isEmpty()) {
		return;
	}
	QNetworkReply *r = m_api->postJson(QStringLiteral("/chat/send"), QJsonObject{{"text", text}});
	connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
}

void PredictionDockWidget::startPrediction()
{
	const QString q = m_titleEdit->text().trimmed();
	if (q.isEmpty()) {
		flashStatus("Escribe una pregunta para la predicción", true);
		return;
	}
	m_voters.clear();
	m_votesA = 0;
	m_votesB = 0;
	m_winnerIdx = 0;
	m_remainingSec = m_durationSpin->value();
	m_state = State::Open;
	m_countdownTimer->start();
	updateUiState();

	announceInChat(QStringLiteral("PREDICCIÓN: %1 — Vota !1 (%2) o !2 (%3) en los próximos %4s.")
			       .arg(q, m_optAEdit->text().trimmed(), m_optBEdit->text().trimmed())
			       .arg(m_remainingSec));
	flashStatus("Predicción abierta: escuchando !1 y !2 en el chat");
}

void PredictionDockWidget::lockPrediction()
{
	if (m_state != State::Open) return;
	m_countdownTimer->stop();
	m_state = State::Locked;
	updateUiState();
	announceInChat(QStringLiteral("Predicción bloqueada (%1 votos). ¡Suerte!").arg(m_votesA + m_votesB));
	flashStatus("Votos bloqueados: elige el resultado ganador");
}

void PredictionDockWidget::resolvePrediction(int winnerIdx)
{
	if (m_state != State::Open && m_state != State::Locked) return;
	m_countdownTimer->stop();
	m_winnerIdx = winnerIdx;
	m_state = State::Resolved;
	updateUiState();

	const QString winText = (winnerIdx == 1) ? m_optAEdit->text().trimmed() : m_optBEdit->text().trimmed();
	announceInChat(QStringLiteral("Resultado de la predicción: ¡Gana %1!").arg(winText));
	flashStatus("Predicción resuelta: " + winText);
}

void PredictionDockWidget::resetPrediction()
{
	m_countdownTimer->stop();
	m_state = State::Idle;
	m_remainingSec = 0;
	m_votesA = 0;
	m_votesB = 0;
	m_winnerIdx = 0;
	m_voters.clear();
	updateUiState();
}

void PredictionDockWidget::onCountdownTick()
{
	if (m_remainingSec > 0) {
		--m_remainingSec;
		updateUiState();
		if (m_remainingSec == 0) {
			lockPrediction();
		}
	}
}

void PredictionDockWidget::handleSseEvent(const QString &ev, const QJsonObject &p)
{
	if (m_state != State::Open || ev != "chat:message" || p.value("isHistory").toBool(false)) {
		return;
	}
	const QString txt = p.value("text").toString().trimmed();
	int choice = 0;
	if (txt == "!1" || txt.startsWith("!1 ")) {
		choice = 1;
	} else if (txt == "!2" || txt.startsWith("!2 ")) {
		choice = 2;
	} else {
		return;
	}

	const QString user = p.value("user").toObject().value("displayName").toString().trimmed().toLower();
	if (user.isEmpty() || m_voters.contains(user)) {
		return;
	}
	m_voters.insert(user);
	if (choice == 1) {
		++m_votesA;
	} else {
		++m_votesB;
	}
	m_bar->setStats(m_optAEdit->text().trimmed(), m_votesA, m_optBEdit->text().trimmed(), m_votesB, m_winnerIdx);
}

void PredictionDockWidget::updateUiState()
{
	const bool editable = (m_state == State::Idle || m_state == State::Resolved);
	m_titleEdit->setEnabled(editable);
	m_optAEdit->setEnabled(editable);
	m_optBEdit->setEnabled(editable);
	m_durationSpin->setEnabled(editable);

	m_startBtn->setEnabled(editable);
	m_lockBtn->setEnabled(m_state == State::Open);
	m_winABtn->setEnabled(m_state == State::Open || m_state == State::Locked);
	m_winBBtn->setEnabled(m_state == State::Open || m_state == State::Locked);

	QString badgeTxt = QStringLiteral("Lista");
	QString badgeObj = QStringLiteral("pillIdle");
	if (m_state == State::Open) {
		badgeTxt = QStringLiteral("Abierta");
		badgeObj = QStringLiteral("pillOk");
	} else if (m_state == State::Locked) {
		badgeTxt = QStringLiteral("Bloqueada");
		badgeObj = QStringLiteral("pillWarn");
	} else if (m_state == State::Resolved) {
		badgeTxt = QStringLiteral("Resuelta");
		badgeObj = QStringLiteral("pillIdle");
	}

	m_stateBadge->setText(badgeTxt);
	ui::setWidgetRole(m_stateBadge, badgeObj);

	const int mins = m_remainingSec / 60;
	const int secs = m_remainingSec % 60;
	m_timerLbl->setText(QStringLiteral("%1:%2").arg(mins, 2, 10, QChar('0')).arg(secs, 2, 10, QChar('0')));

	m_bar->setStats(m_optAEdit->text().trimmed(), m_votesA, m_optBEdit->text().trimmed(), m_votesB, m_winnerIdx);
}

} // namespace durian
