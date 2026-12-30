/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Vibe Daemons Dock
    Direct C++ control & live QPainter telemetry for libobs VibeFrameTap
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "vibe-dock.hpp"
#include "durian-ui-kit.hpp"
#include "vibe-frame-tap.hpp"

#include <QHBoxLayout>
#include <QJsonObject>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>
#include <QFrame>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

namespace durian {

// ─────────────────────────────────────────────────────────────────────────────
// VibeTelemetryWidget — Live Luma + Motion Delta Sparkline
// ─────────────────────────────────────────────────────────────────────────────

VibeTelemetryWidget::VibeTelemetryWidget(QWidget *parent) : QWidget(parent)
{
	setMinimumHeight(148);
}

void VibeTelemetryWidget::pushSample(double luma, double motionDelta, double threshold, bool active)
{
	m_luma = std::clamp(luma, 0.0, 255.0);
	m_motion = std::clamp(motionDelta, 0.0, 60.0);
	m_threshold = std::clamp(threshold, 1.0, 50.0);
	m_active = active;

	if (active) {
		m_history.push_back(m_motion);
		while (m_history.size() > 36) {
			m_history.removeFirst();
		}
	}
	update();
}

void VibeTelemetryWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
	QPainterPath card;
	card.addRoundedRect(r, 6.0, 6.0);
	p.fillPath(card, QColor("#181A20"));
	p.setPen(QPen(m_active ? QColor("#D4A72C") : QColor("#262933"), 1.0));
	p.drawPath(card);

	const qreal left = r.left() + 12.0;
	const qreal right = r.right() - 12.0;
	const qreal w = right - left;

	// Luma bar
	p.setFont(ui::uiFont(8, QFont::DemiBold));
	p.setPen(QColor("#8E94A3"));
	p.drawText(QRectF(left, r.top() + 8, w * 0.6, 14), Qt::AlignLeft | Qt::AlignVCenter, "Luminancia del lienzo (Y)");
	p.setFont(ui::monoFont(8, QFont::Bold));
	p.setPen(QColor("#ECEEF2"));
	p.drawText(QRectF(left, r.top() + 8, w, 14), Qt::AlignRight | Qt::AlignVCenter,
		   QStringLiteral("%1 / 255").arg(static_cast<int>(m_luma)));

	const QRectF lumaTrack(left, r.top() + 26, w, 5.0);
	p.setPen(Qt::NoPen);
	p.setBrush(QColor("#242731"));
	p.drawRoundedRect(lumaTrack, 2.5, 2.5);
	if (m_luma > 0.5) {
		QRectF fill = lumaTrack;
		fill.setWidth(std::max<qreal>(6.0, lumaTrack.width() * (m_luma / 255.0)));
		p.setBrush(QColor("#4EA1F3"));
		p.drawRoundedRect(fill, 2.5, 2.5);
	}

	// Motion sparkline area
	p.setFont(ui::uiFont(8, QFont::DemiBold));
	p.setPen(QColor("#8E94A3"));
	p.drawText(QRectF(left, r.top() + 42, w * 0.6, 14), Qt::AlignLeft | Qt::AlignVCenter, "Delta de movimiento");
	const bool triggered = m_active && (m_motion >= m_threshold);
	p.setFont(ui::monoFont(8, QFont::Bold));
	p.setPen(triggered ? QColor("#E5484D") : QColor("#D4A72C"));
	p.drawText(QRectF(left, r.top() + 42, w, 14), Qt::AlignRight | Qt::AlignVCenter,
		   QStringLiteral("%1").arg(m_motion, 0, 'f', 1));

	const QRectF plot(left, r.top() + 60, w, r.bottom() - (r.top() + 68));
	p.setPen(Qt::NoPen);
	p.setBrush(QColor("#111216"));
	p.drawRoundedRect(plot, 4.0, 4.0);

	// Threshold dashed line
	const double maxVal = 50.0;
	const qreal threshY = plot.bottom() - std::clamp(m_threshold / maxVal, 0.0, 1.0) * plot.height();
	p.setPen(QPen(QColor(229, 72, 77, 160), 1.0, Qt::DashLine));
	p.drawLine(QPointF(plot.left() + 4, threshY), QPointF(plot.right() - 4, threshY));

	if (m_history.size() >= 2) {
		QPainterPath path;
		for (int i = 0; i < m_history.size(); ++i) {
			const qreal x = plot.left() + 4 + (static_cast<qreal>(i) / (m_history.size() - 1)) * (plot.width() - 8);
			const qreal y = plot.bottom() - 3 -
					std::clamp(m_history[i] / maxVal, 0.0, 1.0) * (plot.height() - 6);
			if (i == 0)
				path.moveTo(x, y);
			else
				path.lineTo(x, y);
		}
		p.setPen(QPen(QColor("#D4A72C"), 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		p.setBrush(Qt::NoBrush);
		p.drawPath(path);
	} else {
		p.setFont(ui::uiFont(8, QFont::Normal));
		p.setPen(QColor("#8E94A3"));
		p.drawText(plot, Qt::AlignCenter, m_active ? "Capturando frames..." : "Sensor en espera");
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// VibeDockWidget
// ─────────────────────────────────────────────────────────────────────────────

VibeDockWidget::VibeDockWidget(VibeFrameTap *vibeTap, std::function<void()> onOpenWebVibe, QWidget *parent)
	: QWidget(parent),
	  m_vibeTap(vibeTap),
	  m_onOpenWebVibe(std::move(onOpenWebVibe))
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);
	setStyleSheet(ui::consoleBaseStyleSheet());

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	m_stateBadge = new QLabel("Inactivo", header);
	m_stateBadge->setObjectName("pillIdle");
	hLay->addWidget(m_stateBadge);

	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kEye, QColor("#D4A72C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Vibe Daemons", header);
	title->setObjectName("dockTitle");
	hLay->addWidget(title);
	hLay->addStretch(1);
	outer->addWidget(header);

	auto *body = new QWidget(this);
	body->setProperty("durianRoot", true);
	auto *lay = new QVBoxLayout(body);
	lay->setContentsMargins(10, 10, 10, 10);
	lay->setSpacing(9);

	m_toggleBtn = new QPushButton("Activar sensor Vibe (160×90)", body);
	m_toggleBtn->setObjectName("btnStart");
	m_toggleBtn->setCheckable(true);
	connect(m_toggleBtn, &QPushButton::toggled, this, &VibeDockWidget::toggleTap);
	lay->addWidget(m_toggleBtn);

	m_meter = new VibeTelemetryWidget(body);
	lay->addWidget(m_meter);

	// Motion sensitivity threshold
	auto *thRow = new QHBoxLayout();
	auto *thCap = new QLabel("Umbral de reactividad", body);
	thCap->setObjectName("mutedText");
	thRow->addWidget(thCap);
	thRow->addStretch(1);
	m_threshLbl = new QLabel("12.0", body);
	m_threshLbl->setObjectName("mutedText");
	m_threshLbl->setFont(ui::monoFont(8, QFont::Bold));
	thRow->addWidget(m_threshLbl);
	lay->addLayout(thRow);

	m_thresholdSlider = new QSlider(Qt::Horizontal, body);
	m_thresholdSlider->setRange(2, 40);
	m_thresholdSlider->setValue(12);
	connect(m_thresholdSlider, &QSlider::valueChanged, this, [this](int val) {
		m_threshLbl->setText(QString::number(val) + ".0");
		pollTap();
	});
	lay->addWidget(m_thresholdSlider);

	m_samplesLbl = new QLabel("Muestras procesadas: 0", body);
	m_samplesLbl->setObjectName("mutedText");
	lay->addWidget(m_samplesLbl);

	auto *webBtn = new QPushButton("Abrir presets en navegador", body);
	connect(webBtn, &QPushButton::clicked, this, [this]() {
		if (m_onOpenWebVibe) m_onOpenWebVibe();
	});
	lay->addWidget(webBtn);

	lay->addStretch(1);
	auto *scroll = new QScrollArea(this);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(body);
	outer->addWidget(scroll, 1);

	m_pollTimer = new QTimer(this);
	m_pollTimer->setInterval(500);
	connect(m_pollTimer, &QTimer::timeout, this, &VibeDockWidget::pollTap);
	m_pollTimer->start();

	pollTap();
}

void VibeDockWidget::toggleTap(bool on)
{
	if (!m_vibeTap) return;
	const bool ok = m_vibeTap->setEnabled(on);
	const bool active = ok && m_vibeTap->isEnabled();

	m_stateBadge->setText(active ? QStringLiteral("Activo") : QStringLiteral("Inactivo"));
	ui::setWidgetRole(m_stateBadge, active ? QStringLiteral("pillOk") : QStringLiteral("pillIdle"));

	m_toggleBtn->setText(active ? QStringLiteral("Detener sensor Vibe")
				    : QStringLiteral("Activar sensor Vibe (160×90)"));
	ui::setWidgetRole(m_toggleBtn, active ? QStringLiteral("btnDanger") : QStringLiteral("btnStart"));
	pollTap();
}

void VibeDockWidget::pollTap()
{
	if (!m_vibeTap) return;
	const QJsonObject st = m_vibeTap->statusJson();
	const bool enabled = st.value("enabled").toBool(false);
	const double luma = st.value("avgLuma").toDouble(0.0);
	const double motion = st.value("motionDelta").toDouble(0.0);
	const qint64 samples = static_cast<qint64>(st.value("samplesCount").toDouble(0.0));

	m_meter->pushSample(luma, motion, static_cast<double>(m_thresholdSlider->value()), enabled);
	m_samplesLbl->setText(
		QStringLiteral("Muestras procesadas: %1 · %2×%3 NV12")
			.arg(samples)
			.arg(st.value("width").toInt(160))
			.arg(st.value("height").toInt(90)));
}

} // namespace durian
