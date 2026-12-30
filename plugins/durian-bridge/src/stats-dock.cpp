/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Visual Statistics Dock
    Donut charts, green/red trend arrows, progress gauges & audience area curve
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "stats-dock.hpp"
#include "durian-api-client.hpp"
#include "durian-ui-kit.hpp"

#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace durian {

namespace {

QString formatCompactNumber(double v)
{
	if (v >= 1000000.0) return QString::number(v / 1000000.0, 'f', 1) + "M";
	if (v >= 1000.0) return QString::number(v / 1000.0, 'f', 1) + "K";
	return QString::number(static_cast<long long>(std::llround(v)));
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// 1. TREND CARD (VALUE + GREEN/RED ARROW PILL + VISUAL PROGRESS GAUGE)
// ─────────────────────────────────────────────────────────────────────────────
TrendCardWidget::TrendCardWidget(const QString &title, const QColor &accent, QWidget *parent)
	: QWidget(parent),
	  m_title(title),
	  m_accent(accent)
{
	setMinimumHeight(82);
}

void TrendCardWidget::setMetric(const QString &valueText, double deltaPct, bool hasDelta, double progress01,
				const QString &subText)
{
	m_valueText = valueText;
	m_deltaPct = deltaPct;
	m_hasDelta = hasDelta;
	m_progress01 = std::clamp(progress01, 0.0, 1.0);
	m_subText = subText;
	update();
}

void TrendCardWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);

	// Recessed broadcast panel (no decorative top accent bar)
	QPainterPath bg;
	bg.addRoundedRect(r, 6.0, 6.0);
	p.fillPath(bg, QColor("#181A20"));
	p.setPen(QPen(QColor("#262933"), 1.0));
	p.drawPath(bg);

	const qreal left = r.left() + 11.0;
	const qreal right = r.right() - 11.0;

	// Sentence-case title
	p.setFont(ui::uiFont(8, QFont::DemiBold));
	p.setPen(QColor("#8E94A3"));
	p.drawText(QRectF(left, r.top() + 8, right - left, 15), Qt::AlignLeft | Qt::AlignVCenter, m_title);

	// Trend delta pill (Signal Mint or Tally Red) on top-right
	if (m_hasDelta) {
		const bool positive = m_deltaPct >= 0.0;
		const QColor pillColor = positive ? QColor("#2EB67D") : QColor("#E5484D");
		const QString arrow = positive ? QStringLiteral("+") : QStringLiteral("-");
		const QString deltaStr = QStringLiteral("%1%2%").arg(arrow).arg(std::abs(m_deltaPct), 0, 'f', 0);

		QFont df = ui::monoFont(8, QFont::Bold);
		p.setFont(df);
		const int dw = QFontMetrics(df).horizontalAdvance(deltaStr) + 10;
		const QRectF pillRect(right - dw, r.top() + 7, dw, 17);

		QColor bgc = pillColor;
		bgc.setAlpha(34);
		p.setBrush(bgc);
		p.setPen(QPen(pillColor, 1.0));
		p.drawRoundedRect(pillRect, 4.0, 4.0);
		p.setPen(pillColor.lighter(130));
		p.drawText(pillRect, Qt::AlignCenter, deltaStr);
	}

	// Main tabular readout
	p.setFont(ui::monoFont(15, QFont::Bold));
	p.setPen(QColor("#ECEEF2"));
	p.drawText(QRectF(left, r.top() + 26, right - left, 26), Qt::AlignLeft | Qt::AlignVCenter, m_valueText);

	// Optional subtext on right
	if (!m_subText.isEmpty()) {
		p.setFont(ui::uiFont(8, QFont::Normal));
		p.setPen(QColor("#8E94A3"));
		p.drawText(QRectF(left, r.top() + 33, right - left, 18), Qt::AlignRight | Qt::AlignVCenter, m_subText);
	}

	// Thin restrained progress meter
	const QRectF track(left, r.bottom() - 12, right - left, 4.0);
	p.setPen(Qt::NoPen);
	p.setBrush(QColor("#242731"));
	p.drawRoundedRect(track, 2.0, 2.0);

	if (m_progress01 > 0.01) {
		QRectF fill = track;
		fill.setWidth(std::max<qreal>(6.0, track.width() * m_progress01));
		p.setBrush(m_accent);
		p.drawRoundedRect(fill, 2.0, 2.0);
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// 2. DONUT ("QUESITO") CHART WIDGET
// ─────────────────────────────────────────────────────────────────────────────
DonutChartWidget::DonutChartWidget(const QString &title, QWidget *parent)
	: QWidget(parent),
	  m_title(title)
{
	setMinimumHeight(158);
	setMouseTracking(true);
	m_anim = new QPropertyAnimation(this, "animProgress", this);
	m_anim->setDuration(420);
	m_anim->setEasingCurve(QEasingCurve::OutCubic);
}

void DonutChartWidget::setAnimProgress(qreal v)
{
	m_animProgress = std::clamp<qreal>(v, 0.0, 1.0);
	update();
}

void DonutChartWidget::setData(const QString &centerTop, const QString &centerSub, const QVector<DonutSlice> &slices)
{
	m_centerTop = centerTop;
	m_centerSub = centerSub;
	m_slices = slices;
	m_hoverSlice = -1;
	m_anim->stop();
	m_anim->setStartValue(0.0);
	m_anim->setEndValue(1.0);
	m_anim->start();
}

void DonutChartWidget::leaveEvent(QEvent *event)
{
	QWidget::leaveEvent(event);
	if (m_hoverSlice != -1) {
		m_hoverSlice = -1;
		update();
	}
}

void DonutChartWidget::mouseMoveEvent(QMouseEvent *event)
{
	const QPointF pos = event->position();
	const QPointF center = m_lastRingRect.center();
	const qreal dx = pos.x() - center.x();
	const qreal dy = pos.y() - center.y();
	const qreal dist = std::hypot(dx, dy);
	const qreal outerR = m_lastRingRect.width() * 0.52;
	const qreal innerR = outerR * 0.56;

	double total = 0.0;
	for (const auto &s : m_slices) {
		if (s.value > 0.0) total += s.value;
	}

	int hit = -1;
	if (total > 0.0 && dist >= innerR && dist <= outerR) {
		// Clockwise angle from 12 o'clock (0..360)
		double deg = std::atan2(dx, -dy) * (180.0 / 3.14159265358979323846);
		if (deg < 0.0) deg += 360.0;

		double acc = 0.0;
		for (int i = 0; i < m_slices.size(); ++i) {
			if (m_slices[i].value <= 0.0) continue;
			const double span = (m_slices[i].value / total) * 360.0;
			if (deg >= acc && deg <= acc + span) {
				hit = i;
				break;
			}
			acc += span;
		}
	}

	if (hit != m_hoverSlice) {
		m_hoverSlice = hit;
		update();
	}

	if (hit >= 0 && hit < m_slices.size() && total > 0.0) {
		const auto &s = m_slices[hit];
		const int pct = static_cast<int>(std::round((s.value / total) * 100.0));
		QToolTip::showText(event->globalPosition().toPoint(),
				   QStringLiteral("%1: %2 (%3%)").arg(s.label, formatCompactNumber(s.value)).arg(pct),
				   this);
	} else {
		QToolTip::hideText();
	}
}

void DonutChartWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
	QPainterPath card;
	card.addRoundedRect(r, 6.0, 6.0);
	p.fillPath(card, QColor("#181A20"));
	p.setPen(QPen(QColor("#262933"), 1.0));
	p.drawPath(card);

	// Title (sentence case)
	p.setFont(ui::uiFont(8, QFont::DemiBold));
	p.setPen(QColor("#8E94A3"));
	p.drawText(QRectF(r.left() + 12, r.top() + 8, r.width() - 24, 16), Qt::AlignLeft | Qt::AlignVCenter, m_title);

	// Donut geometry on left, legend on right
	const qreal chartAreaTop = r.top() + 30.0;
	const qreal chartAreaH = r.height() - 40.0;
	const qreal diameter = std::min<qreal>(chartAreaH, std::min<qreal>(110.0, r.width() * 0.42));
	const QRectF ringRect(r.left() + 16.0, chartAreaTop + (chartAreaH - diameter) * 0.5, diameter, diameter);
	m_lastRingRect = ringRect;
	const qreal strokeW = std::max<qreal>(12.0, diameter * 0.16);
	const QRectF arcRect = ringRect.adjusted(strokeW * 0.5, strokeW * 0.5, -strokeW * 0.5, -strokeW * 0.5);

	// Compute total
	double total = 0.0;
	for (const auto &s : m_slices) {
		if (s.value > 0.0) total += s.value;
	}

	// Base ring track
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(QColor(30, 36, 56), strokeW, Qt::SolidLine, Qt::FlatCap));
	p.drawEllipse(arcRect);

	if (total > 0.0) {
		double startAngle = 90.0 * 16.0; // 12 o'clock
		for (int i = 0; i < m_slices.size(); ++i) {
			const auto &s = m_slices[i];
			if (s.value <= 0.0) continue;
			const double span = -(s.value / total) * 360.0 * 16.0 * m_animProgress;
			const qreal w = (i == m_hoverSlice) ? (strokeW + 3.0) : strokeW;
			p.setPen(QPen(i == m_hoverSlice ? s.color.lighter(120) : s.color, w, Qt::SolidLine, Qt::FlatCap));
			p.drawArc(arcRect, static_cast<int>(std::round(startAngle)), static_cast<int>(std::round(span)));
			startAngle += span;
		}
	}

	// Center readout inside donut hole
	p.setFont(QFont("Cascadia Mono", 13, QFont::Bold));
	p.setPen(QColor(248, 250, 252));
	p.drawText(ringRect.adjusted(0, -7, 0, -7), Qt::AlignCenter, m_centerTop);

	if (!m_centerSub.isEmpty()) {
		p.setFont(QFont("Segoe UI", 7, QFont::Bold));
		p.setPen(QColor(138, 151, 174));
		p.drawText(ringRect.adjusted(0, 12, 0, 12), Qt::AlignCenter, m_centerSub);
	}

	// Legend on right side
	const qreal legX = ringRect.right() + 16.0;
	const qreal legW = std::max<qreal>(40.0, r.right() - legX - 10.0);
	const int count = m_slices.size();
	const qreal rowH = 22.0;
	qreal legY = chartAreaTop + std::max<qreal>(0.0, (chartAreaH - count * rowH) * 0.5);

	for (const auto &s : m_slices) {
		const int pct = total > 0.0 ? static_cast<int>(std::round((s.value / total) * 100.0)) : 0;

		// Color dot
		p.setPen(Qt::NoPen);
		p.setBrush(s.color);
		p.drawEllipse(QRectF(legX, legY + 6, 9, 9));

		// Label
		p.setFont(QFont("Segoe UI", 9, QFont::DemiBold));
		p.setPen(QColor(203, 213, 225));
		p.drawText(QRectF(legX + 14, legY, legW - 46, rowH), Qt::AlignLeft | Qt::AlignVCenter, s.label);

		// Percentage right-aligned
		p.setFont(QFont("Cascadia Mono", 9, QFont::Bold));
		p.setPen(s.color.lighter(130));
		p.drawText(QRectF(legX, legY, legW, rowH), Qt::AlignRight | Qt::AlignVCenter,
			   QStringLiteral("%1%").arg(pct));

		legY += rowH;
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// 3. AUDIENCE EVOLUTION AREA CURVE WIDGET
// ─────────────────────────────────────────────────────────────────────────────
AudienceCurveWidget::AudienceCurveWidget(QWidget *parent) : QWidget(parent)
{
	setMinimumHeight(145);
	setMouseTracking(true);
	m_anim = new QPropertyAnimation(this, "animProgress", this);
	m_anim->setDuration(420);
	m_anim->setEasingCurve(QEasingCurve::OutCubic);
}

void AudienceCurveWidget::setAnimProgress(qreal v)
{
	m_animProgress = std::clamp<qreal>(v, 0.0, 1.0);
	update();
}

void AudienceCurveWidget::setSeries(const QVector<CurvePoint> &points, double avgValue)
{
	m_points = points;
	m_avgValue = avgValue;
	m_hoverIdx = -1;
	m_anim->stop();
	m_anim->setStartValue(0.0);
	m_anim->setEndValue(1.0);
	m_anim->start();
}

void AudienceCurveWidget::leaveEvent(QEvent *event)
{
	QWidget::leaveEvent(event);
	if (m_hoverIdx != -1) {
		m_hoverIdx = -1;
		update();
	}
}

void AudienceCurveWidget::mouseMoveEvent(QMouseEvent *event)
{
	if (m_renderedPts.size() != m_points.size() || m_points.isEmpty()) {
		return;
	}
	const QPointF pos = event->position();
	int best = -1;
	qreal bestDist = 18.0;
	for (int i = 0; i < m_renderedPts.size(); ++i) {
		const qreal d = std::hypot(pos.x() - m_renderedPts[i].x(), pos.y() - m_renderedPts[i].y());
		if (d < bestDist) {
			bestDist = d;
			best = i;
		}
	}

	if (best != m_hoverIdx) {
		m_hoverIdx = best;
		update();
	}

	if (best >= 0 && best < m_points.size()) {
		const CurvePoint &pt = m_points[best];
		const QString plat = pt.isYouTube ? QStringLiteral("YouTube") : QStringLiteral("Twitch");
		QToolTip::showText(
			event->globalPosition().toPoint(),
			QStringLiteral("%1 · %2\n%3 vistas").arg(pt.label, plat, formatCompactNumber(pt.value)), this);
	} else {
		QToolTip::hideText();
	}
}

void AudienceCurveWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
	QPainterPath card;
	card.addRoundedRect(r, 6.0, 6.0);
	p.fillPath(card, QColor("#181A20"));
	p.setPen(QPen(QColor("#262933"), 1.0));
	p.drawPath(card);

	// Title (sentence case)
	p.setFont(ui::uiFont(8, QFont::DemiBold));
	p.setPen(QColor("#8E94A3"));
	p.drawText(QRectF(r.left() + 12, r.top() + 8, r.width() - 24, 16), Qt::AlignLeft | Qt::AlignVCenter,
		   "Evolución de emisiones recientes");

	const QRectF plot = r.adjusted(14, 32, -14, -22);
	if (m_points.size() < 2) {
		p.setFont(QFont("Segoe UI", 9, QFont::Medium));
		p.setPen(QColor(100, 116, 139));
		p.drawText(plot, Qt::AlignCenter, "Sin suficientes emisiones en este periodo");
		return;
	}

	double maxVal = 1.0;
	int peakIdx = 0;
	for (int i = 0; i < m_points.size(); ++i) {
		if (m_points[i].value > maxVal) {
			maxVal = m_points[i].value;
			peakIdx = i;
		}
	}
	maxVal *= 1.15;

	// Horizontal grid lines
	p.setPen(QPen(QColor(30, 36, 56), 1.0));
	for (int g = 0; g <= 3; ++g) {
		const qreal y = plot.top() + (plot.height() * g / 3.0);
		p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
	}

	// Build curve points (animated smoothly from baseline)
	QVector<QPointF> pts;
	pts.reserve(m_points.size());
	for (int i = 0; i < m_points.size(); ++i) {
		const qreal t = static_cast<qreal>(i) / (m_points.size() - 1);
		const qreal x = plot.left() + t * plot.width();
		const qreal y = plot.bottom() - (m_points[i].value / maxVal) * plot.height() * m_animProgress;
		pts.push_back(QPointF(x, y));
	}
	m_renderedPts = pts;

	// Area fill path
	QPainterPath linePath;
	linePath.moveTo(pts.first());
	for (int i = 1; i < pts.size(); ++i) {
		const QPointF prev = pts[i - 1];
		const QPointF cur = pts[i];
		const qreal midX = (prev.x() + cur.x()) * 0.5;
		linePath.cubicTo(QPointF(midX, prev.y()), QPointF(midX, cur.y()), cur);
	}

	QPainterPath areaPath = linePath;
	areaPath.lineTo(QPointF(pts.last().x(), plot.bottom()));
	areaPath.lineTo(QPointF(pts.first().x(), plot.bottom()));
	areaPath.closeSubpath();

	QLinearGradient areaGrad(plot.topLeft(), plot.bottomLeft());
	areaGrad.setColorAt(0.0, QColor(212, 167, 44, 95));
	areaGrad.setColorAt(1.0, QColor(212, 167, 44, 6));
	p.fillPath(areaPath, areaGrad);

	// Average dashed line
	if (m_avgValue > 0.0 && m_avgValue < maxVal) {
		const qreal avgY = plot.bottom() - (m_avgValue / maxVal) * plot.height();
		QPen avgPen(QColor(46, 182, 125, 170), 1.2, Qt::DashLine);
		p.setPen(avgPen);
		p.drawLine(QPointF(plot.left(), avgY), QPointF(plot.right(), avgY));
		p.setFont(ui::uiFont(7, QFont::DemiBold));
		p.setPen(QColor("#5BD6A1"));
		p.drawText(QRectF(plot.left() + 2, avgY - 13, 120, 12), Qt::AlignLeft,
			   QStringLiteral("Media: %1").arg(formatCompactNumber(m_avgValue)));
	}

	// Main curve stroke (Durian Gold)
	p.setPen(QPen(QColor("#D4A72C"), 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);
	p.drawPath(linePath);

	// Nodes + peak & hover highlight
	for (int i = 0; i < pts.size(); ++i) {
		const bool isPeak = (i == peakIdx);
		const bool isHover = (i == m_hoverIdx);
		const QColor dotColor = isPeak ? QColor(245, 158, 11)
					       : (m_points[i].isYouTube ? QColor(239, 68, 68) : QColor(167, 139, 250));
		p.setPen(QPen(isHover ? Qt::white : QColor(18, 22, 36), isHover ? 2.0 : 1.5));
		p.setBrush(isHover ? dotColor.lighter(125) : dotColor);
		const qreal rad = isHover ? 5.5 : (isPeak ? 4.5 : 3.0);
		p.drawEllipse(pts[i], rad, rad);

		if (isPeak) {
			p.setFont(QFont("Cascadia Mono", 8, QFont::Bold));
			p.setPen(QColor(253, 230, 138));
			const QString peakStr = QStringLiteral("★ %1").arg(formatCompactNumber(m_points[i].value));
			p.drawText(QRectF(pts[i].x() - 40, pts[i].y() - 18, 80, 14), Qt::AlignCenter, peakStr);
		}
	}

	// Bottom axis labels (first & last)
	p.setFont(QFont("Segoe UI", 7, QFont::Medium));
	p.setPen(QColor(100, 116, 139));
	p.drawText(QRectF(plot.left(), plot.bottom() + 4, 90, 14), Qt::AlignLeft, m_points.first().label);
	p.drawText(QRectF(plot.right() - 90, plot.bottom() + 4, 90, 14), Qt::AlignRight, m_points.last().label);
}

// ─────────────────────────────────────────────────────────────────────────────
// 4. MAIN VISUAL STATS DOCK WIDGET
// ─────────────────────────────────────────────────────────────────────────────
StatsDockWidget::StatsDockWidget(DurianApiClient *api, QWidget *parent)
	: QWidget(parent),
	  m_api(api)
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);
	setStyleSheet(ui::consoleBaseStyleSheet());

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// Header with period selector
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(5);

	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kChart, QColor("#D4A72C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Estadísticas", header);
	title->setObjectName("dockTitle");
	hLay->addWidget(title);

	m_statusPill = new QLabel("30d", header);
	m_statusPill->setObjectName("pillIdle");
	hLay->addWidget(m_statusPill);
	hLay->addStretch(1);

	const QVector<std::pair<QString, QString>> periods = {{"7d", "7d"}, {"30d", "30d"}, {"90d", "90d"}};
	for (const auto &pr : periods) {
		auto *btn = new QPushButton(pr.second, header);
		btn->setObjectName("segBtn");
		btn->setCheckable(true);
		btn->setChecked(pr.first == m_period);
		connect(btn, &QPushButton::clicked, this, [this, key = pr.first, btn]() {
			m_period = key;
			for (QPushButton *b : m_periodBtns) b->setChecked(b == btn);
			refreshStats();
		});
		m_periodBtns.push_back(btn);
		hLay->addWidget(btn);
	}

	auto *refBtn = new QPushButton("↻", header);
	refBtn->setObjectName("btnQuiet");
	refBtn->setToolTip("Actualizar estadísticas");
	connect(refBtn, &QPushButton::clicked, this, &StatsDockWidget::refreshStats);
	hLay->addWidget(refBtn);
	outer->addWidget(header);

	// Scrollable visual dashboard body
	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	auto *content = new QWidget(scroll);
	content->setProperty("durianRoot", true);
	auto *root = new QVBoxLayout(content);
	root->setContentsMargins(10, 10, 10, 10);
	root->setSpacing(9);

	// 1. 2x2 Trend Cards (Broadcast Console palette)
	auto *kpiGrid = new QGridLayout();
	kpiGrid->setSpacing(7);
	m_cardAvgViewers = new TrendCardWidget("Audiencia media", QColor("#D4A72C"), content);
	m_cardPeakViewers = new TrendCardWidget("Pico máximo", QColor("#E5484D"), content);
	m_cardFollowers = new TrendCardWidget("Seguidores", QColor("#2EB67D"), content);
	m_cardViews = new TrendCardWidget("Vistas del periodo", QColor("#4EA1F3"), content);

	kpiGrid->addWidget(m_cardAvgViewers, 0, 0);
	kpiGrid->addWidget(m_cardPeakViewers, 0, 1);
	kpiGrid->addWidget(m_cardFollowers, 1, 0);
	kpiGrid->addWidget(m_cardViews, 1, 1);
	root->addLayout(kpiGrid);

	// 2. Donut Charts
	m_platformDonut = new DonutChartWidget("Reparto Twitch y YouTube", content);
	root->addWidget(m_platformDonut);

	m_communityDonut = new DonutChartWidget("Actividad e interacción", content);
	root->addWidget(m_communityDonut);

	// 3. Audience Area Curve
	m_curveWidget = new AudienceCurveWidget(content);
	root->addWidget(m_curveWidget);

	root->addStretch(1);
	scroll->setWidget(content);
	outer->addWidget(scroll, 1);

	// Default initial visual state before first fetch
	m_platformDonut->setData("—", "MULTI", {
		{"Twitch", 1, QColor(145, 70, 255)},
		{"YouTube", 0, QColor(239, 68, 68)},
	});
	m_communityDonut->setData("0", "EVENTOS", {
		{"Follows", 1, QColor(16, 185, 129)},
		{"Subs", 0, QColor(245, 158, 11)},
		{"Bits", 0, QColor(236, 72, 153)},
	});

	m_refreshTimer = new QTimer(this);
	m_refreshTimer->setInterval(60000);
	connect(m_refreshTimer, &QTimer::timeout, this, &StatsDockWidget::refreshStats);
	m_refreshTimer->start();

	if (m_api) {
		connect(m_api, &DurianApiClient::channelLoginResolved, this, [this](const QString &) { refreshStats(); });
		connect(m_api, &DurianApiClient::engineReady, this, &StatsDockWidget::refreshStats);
		if (m_api->isEngineReady()) {
			refreshStats();
		}
	}
}

void StatsDockWidget::refreshStats()
{
	if (!m_api || !m_api->isEngineReady()) return;

	if (m_api->channelLogin().isEmpty()) {
		m_statusPill->setText("SIN CANAL");
		m_api->refreshChannelLogin();
		return;
	}

	fetchOverview();
}

void StatsDockWidget::fetchOverview()
{
	if (!m_api) return;
	const QString login = m_api->channelLogin();
	if (login.isEmpty()) return;
	m_statusPill->setText("CARGANDO...");

	const QString path = QStringLiteral("/kpi/overview/%1?period=%2&platform=multi").arg(login, m_period);
	QNetworkReply *reply = m_api->get(path);
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		if (reply->error() != QNetworkReply::NoError) {
			m_statusPill->setText("OFFLINE");
			reply->deleteLater();
			return;
		}

		const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
		reply->deleteLater();
		m_statusPill->setText(m_period.toUpper());

		const double avgV = o.value("avgViewers").toDouble(0);
		const double peakV = o.value("peakViewers").toDouble(0);
		const double followers = o.value("followers").toDouble(0);
		const double followersGained = o.value("followersGained").toDouble(0);
		const double totalViews = o.value("totalViews").toDouble(0);
		const double hours = o.value("totalHoursStreamed").toDouble(0);
		const int streams = o.value("streamsThisPeriod").toInt(0);

		const bool hasAvgD = o.contains("avgViewersDelta") && !o.value("avgViewersDelta").isNull();
		const bool hasPeakD = o.contains("peakViewersDelta") && !o.value("peakViewersDelta").isNull();
		const bool hasFolD = o.contains("followersGainedDelta") && !o.value("followersGainedDelta").isNull();
		const bool hasViewsD = o.contains("totalViewsDelta") && !o.value("totalViewsDelta").isNull();

		m_cardAvgViewers->setMetric(formatCompactNumber(avgV), o.value("avgViewersDelta").toDouble(0), hasAvgD,
					    peakV > 0 ? avgV / peakV : 0.25,
					    QStringLiteral("%1 directos").arg(streams));

		m_cardPeakViewers->setMetric(formatCompactNumber(peakV), o.value("peakViewersDelta").toDouble(0), hasPeakD,
					     peakV > 0 ? 1.0 : 0.0,
					     QStringLiteral("%1 h emit.").arg(hours, 0, 'f', 1));

		m_cardFollowers->setMetric(formatCompactNumber(followers), o.value("followersGainedDelta").toDouble(0),
					   hasFolD, std::min(1.0, followersGained / 25.0 + 0.2),
					   QStringLiteral("+%1 nuevos").arg(static_cast<int>(followersGained)));

		m_cardViews->setMetric(formatCompactNumber(totalViews), o.value("totalViewsDelta").toDouble(0), hasViewsD,
				       totalViews > 0 ? 0.78 : 0.0,
				       QStringLiteral("Eng. %1%").arg(o.value("engagementRate").toDouble(0), 0, 'f', 1));

		// Donut 1: Twitch vs YouTube breakdown (by views or followers if views == 0)
		const QJsonObject pb = o.value("platformBreakdown").toObject();
		const QJsonObject tw = pb.value("twitch").toObject();
		const QJsonObject yt = pb.value("youtube").toObject();

		double twMetric = tw.value("totalViews").toDouble(0);
		double ytMetric = yt.value("periodViews").toDouble(0);
		QString donutSub = "VISTAS";
		if (twMetric + ytMetric <= 0.0) {
			twMetric = tw.value("followers").toDouble(0);
			ytMetric = yt.value("subscribers").toDouble(0);
			donutSub = "SEGUID.";
		}
		m_platformDonut->setData(formatCompactNumber(twMetric + ytMetric), donutSub, {
			{"Twitch", twMetric, QColor(145, 70, 255)},
			{"YouTube", ytMetric, QColor(239, 68, 68)},
		});

		// Donut 2: Community mix (Follows / Subs / Bits / Directos)
		const double subsGained = o.value("subsGained").toDouble(0);
		const double bitsScaled = o.value("bitsDonated").toDouble(0) / 100.0;
		const double likes = o.value("totalLikes").toDouble(0);
		const double commTotal = followersGained + subsGained + bitsScaled + likes;

		m_communityDonut->setData(formatCompactNumber(commTotal > 0 ? commTotal : streams),
					  commTotal > 0 ? "INTERAC." : "DIRECTOS", {
			{"Follows", followersGained, QColor(16, 185, 129)},
			{"Subs", subsGained, QColor(245, 158, 11)},
			{"Bits (x100)", bitsScaled, QColor(236, 72, 153)},
			{"Likes YT", likes, QColor(34, 211, 238)},
		});

		// Area curve from recentArchives (chronological order)
		const QJsonArray archives = o.value("recentArchives").toArray();
		QVector<CurvePoint> pts;
		const int take = std::min<int>(12, archives.size());
		for (int i = take - 1; i >= 0; --i) {
			const QJsonObject a = archives[i].toObject();
			CurvePoint cp;
			cp.value = a.value("views").toDouble(0);
			cp.isYouTube = a.value("platform").toString() == "youtube";
			const QString iso = a.value("publishedAt").toString();
			cp.label = iso.size() >= 10 ? iso.mid(5, 5) : QStringLiteral("#%1").arg(take - i);
			pts.push_back(cp);
		}
		m_curveWidget->setSeries(pts, avgV > 0 ? avgV : (pts.isEmpty() ? 0 : totalViews / pts.size()));
	});
}

} // namespace durian
