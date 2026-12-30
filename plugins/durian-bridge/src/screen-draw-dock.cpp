/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Screen Draw Dock & Fullscreen Pad
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "screen-draw-dock.hpp"
#include "durian-ui-kit.hpp"
#include "screen-draw-source.hpp"

#include <QApplication>
#include <QDateTime>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QFrame>
#include <QScrollArea>
#include <QVBoxLayout>

#include <cmath>

namespace durian {

namespace {

void paintStroke(QPainter &p, const DrawStroke &s, const QRectF &targetRect, double opacity)
{
	if (s.points.isEmpty() || opacity <= 0.01) return;

	QColor col = s.color;
	if (s.tool == DrawTool::Highlighter) {
		col.setAlphaF(0.38 * opacity);
	} else {
		col.setAlphaF(opacity);
	}

	const double penW = std::max(1.5, static_cast<double>(s.widthNorm) * targetRect.height() *
						  (s.tool == DrawTool::Highlighter ? 3.2 : 1.0));
	QPen pen(col, penW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);

	auto mapPt = [&](const QPointF &n) -> QPointF {
		return QPointF(targetRect.left() + n.x() * targetRect.width(),
			       targetRect.top() + n.y() * targetRect.height());
	};

	if (s.tool == DrawTool::Pen || s.tool == DrawTool::Highlighter) {
		if (s.points.size() == 1) {
			p.drawPoint(mapPt(s.points.first()));
			return;
		}
		QPainterPath path;
		path.moveTo(mapPt(s.points.first()));
		for (int i = 1; i < s.points.size(); ++i) {
			path.lineTo(mapPt(s.points[i]));
		}
		p.drawPath(path);
		return;
	}

	const QPointF p0 = mapPt(s.points.first());
	const QPointF p1 = mapPt(s.points.last());

	if (s.tool == DrawTool::Rect) {
		p.drawRect(QRectF(p0, p1).normalized());
	} else if (s.tool == DrawTool::Ellipse) {
		p.drawEllipse(QRectF(p0, p1).normalized());
	} else if (s.tool == DrawTool::Arrow) {
		p.drawLine(p0, p1);
		const double dx = p1.x() - p0.x();
		const double dy = p1.y() - p0.y();
		const double len = std::hypot(dx, dy);
		if (len > 4.0) {
			const double angle = std::atan2(dy, dx);
			const double headLen = std::clamp(penW * 3.8, 12.0, 48.0);
			const double spread = 0.45;
			const QPointF h1(p1.x() - headLen * std::cos(angle - spread),
					 p1.y() - headLen * std::sin(angle - spread));
			const QPointF h2(p1.x() - headLen * std::cos(angle + spread),
					 p1.y() - headLen * std::sin(angle + spread));
			p.drawLine(p1, h1);
			p.drawLine(p1, h2);
		}
	}
}

double computeStrokeOpacity(const DrawStroke &s, bool autoFade, int fadeSeconds, qint64 nowMs)
{
	if (!autoFade || s.createdMs <= 0) return 1.0;
	const double age = static_cast<double>(nowMs - s.createdMs) / 1000.0;
	const double hold = std::max(0.5, static_cast<double>(fadeSeconds) - 1.2);
	if (age <= hold) return 1.0;
	const double fadeFrac = (age - hold) / 1.2;
	return std::clamp(1.0 - fadeFrac, 0.0, 1.0);
}

} // namespace

// ── Fullscreen Transparent Drawing Overlay ──
class ScreenDrawFullscreenOverlay : public QWidget {
public:
	ScreenDrawFullscreenOverlay(QVector<DrawStroke> *strokes, DrawStroke *activeStroke, bool *autoFade,
				    int *fadeSeconds, std::function<void()> onModified, std::function<void()> onUndo,
				    std::function<void()> onClear, std::function<void()> onClose)
		: QWidget(nullptr),
		  m_strokes(strokes),
		  m_activeStroke(activeStroke),
		  m_autoFade(autoFade),
		  m_fadeSeconds(fadeSeconds),
		  m_onModified(std::move(onModified)),
		  m_onUndo(std::move(onUndo)),
		  m_onClear(std::move(onClear)),
		  m_onClose(std::move(onClose))
	{
		setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
		setAttribute(Qt::WA_TranslucentBackground, true);
		setCursor(Qt::CrossCursor);
	}

	void setStyle(DrawTool tool, const QColor &color, int brushPx)
	{
		m_tool = tool;
		m_color = color;
		m_brushPx = brushPx;
	}

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing, true);

		// Almost-invisible tint (alpha=2) so Windows hit-testing captures mouse clicks across the screen
		p.fillRect(rect(), QColor(0, 0, 0, 2));

		// Subtle golden border + top HUD pill so user knows Screen Draw mode is active
		p.setPen(QPen(QColor(212, 167, 44, 190), 3));
		p.drawRect(rect().adjusted(2, 2, -2, -2));

		const QRect hudRect((width() - 440) / 2, 14, 440, 32);
		p.setPen(QPen(QColor(212, 167, 44, 180), 1));
		p.setBrush(QColor(17, 18, 22, 220));
		p.drawRoundedRect(hudRect, 8, 8);
		p.setPen(QColor("#ECEEF2"));
		p.setFont(ui::uiFont(9, QFont::DemiBold));
		p.drawText(hudRect, Qt::AlignCenter,
			   QStringLiteral("Durian Screen Draw ACTIVO  ·  ESC: Salir  ·  Ctrl+Z: Deshacer  ·  C: Limpiar"));

		const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
		const QRectF r(rect());
		if (m_strokes) {
			for (const DrawStroke &s : *m_strokes) {
				paintStroke(p, s, r,
					    computeStrokeOpacity(s, m_autoFade && *m_autoFade,
								 m_fadeSeconds ? *m_fadeSeconds : 5, nowMs));
			}
		}
		if (m_activeStroke && !m_activeStroke->points.isEmpty()) {
			paintStroke(p, *m_activeStroke, r, 1.0);
		}
	}

	void mousePressEvent(QMouseEvent *event) override
	{
		if (event->button() != Qt::LeftButton || !m_activeStroke) return;
		m_drawing = true;
		m_activeStroke->tool = m_tool;
		m_activeStroke->color = m_color;
		m_activeStroke->widthNorm = static_cast<float>(m_brushPx) / 1080.0f;
		m_activeStroke->createdMs = 0;
		m_activeStroke->points.clear();
		m_activeStroke->points.push_back(toNorm(event->position()));
		update();
		if (m_onModified) m_onModified();
	}

	void mouseMoveEvent(QMouseEvent *event) override
	{
		if (!m_drawing || !m_activeStroke) return;
		const QPointF pt = toNorm(event->position());
		if (m_tool == DrawTool::Pen || m_tool == DrawTool::Highlighter) {
			m_activeStroke->points.push_back(pt);
		} else {
			if (m_activeStroke->points.size() < 2) m_activeStroke->points.push_back(pt);
			else m_activeStroke->points.last() = pt;
		}
		update();
		if (m_onModified) m_onModified();
	}

	void mouseReleaseEvent(QMouseEvent *event) override
	{
		if (event->button() != Qt::LeftButton || !m_drawing || !m_activeStroke || !m_strokes) return;
		m_drawing = false;
		m_activeStroke->createdMs = QDateTime::currentMSecsSinceEpoch();
		m_strokes->push_back(*m_activeStroke);
		m_activeStroke->points.clear();
		update();
		if (m_onModified) m_onModified();
	}

	void keyPressEvent(QKeyEvent *event) override
	{
		if (event->key() == Qt::Key_Escape) {
			if (m_onClose) m_onClose();
			return;
		}
		if (event->key() == Qt::Key_Z && (event->modifiers() & Qt::ControlModifier)) {
			if (m_onUndo) m_onUndo();
			return;
		}
		if (event->key() == Qt::Key_C && !(event->modifiers() & Qt::ControlModifier)) {
			if (m_onClear) m_onClear();
			return;
		}
		QWidget::keyPressEvent(event);
	}

private:
	QPointF toNorm(const QPointF &pos) const
	{
		return QPointF(std::clamp(pos.x() / std::max(1, width()), 0.0, 1.0),
			       std::clamp(pos.y() / std::max(1, height()), 0.0, 1.0));
	}

	QVector<DrawStroke> *m_strokes = nullptr;
	DrawStroke *m_activeStroke = nullptr;
	bool *m_autoFade = nullptr;
	int *m_fadeSeconds = nullptr;
	std::function<void()> m_onModified;
	std::function<void()> m_onUndo;
	std::function<void()> m_onClear;
	std::function<void()> m_onClose;
	DrawTool m_tool = DrawTool::Pen;
	QColor m_color = QColor("#E5484D");
	int m_brushPx = 6;
	bool m_drawing = false;
};

// ── Embedded 16:9 Drawing Pad inside the Dock ──
ScreenDrawPad::ScreenDrawPad(QWidget *parent) : QWidget(parent)
{
	setMinimumSize(180, 100);
	setCursor(Qt::CrossCursor);
}

void ScreenDrawPad::setStrokesRef(QVector<DrawStroke> *strokes, DrawStroke *activeStroke, bool *autoFade,
				  int *fadeSeconds)
{
	m_strokes = strokes;
	m_activeStroke = activeStroke;
	m_autoFade = autoFade;
	m_fadeSeconds = fadeSeconds;
}

QPointF ScreenDrawPad::toNormalized(const QPointF &pos) const
{
	return QPointF(std::clamp(pos.x() / std::max(1, width()), 0.0, 1.0),
		       std::clamp(pos.y() / std::max(1, height()), 0.0, 1.0));
}

void ScreenDrawPad::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	// Studio checkerboard-style dark canvas
	p.fillRect(rect(), QColor("#0C0D11"));
	p.setPen(QPen(QColor("#262933"), 1));
	const int step = 20;
	for (int x = step; x < width(); x += step) p.drawLine(x, 0, x, height());
	for (int y = step; y < height(); y += step) p.drawLine(0, y, width(), y);

	if ((!m_strokes || m_strokes->isEmpty()) && (!m_activeStroke || m_activeStroke->points.isEmpty())) {
		p.setPen(QColor("#646B7A"));
		p.setFont(ui::uiFont(8, QFont::Normal));
		p.drawText(rect(), Qt::AlignCenter,
			   QStringLiteral("Dibuja aquí (16:9 en vivo)\no usa 'Dibujar en pantalla'"));
	}

	const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
	const QRectF r(rect());
	if (m_strokes) {
		for (const DrawStroke &s : *m_strokes) {
			paintStroke(p, s, r,
				    computeStrokeOpacity(s, m_autoFade && *m_autoFade,
							 m_fadeSeconds ? *m_fadeSeconds : 5, nowMs));
		}
	}
	if (m_activeStroke && !m_activeStroke->points.isEmpty()) {
		paintStroke(p, *m_activeStroke, r, 1.0);
	}

	p.setPen(QPen(QColor("#323644"), 1));
	p.setBrush(Qt::NoBrush);
	p.drawRect(rect().adjusted(0, 0, -1, -1));
}

void ScreenDrawPad::mousePressEvent(QMouseEvent *event)
{
	if (event->button() != Qt::LeftButton || !m_activeStroke) return;
	m_drawing = true;
	emit strokeStarted();
	m_activeStroke->tool = m_tool;
	m_activeStroke->color = m_color;
	m_activeStroke->widthNorm = static_cast<float>(m_brushPx) / 1080.0f;
	m_activeStroke->createdMs = 0;
	m_activeStroke->points.clear();
	m_activeStroke->points.push_back(toNormalized(event->position()));
	update();
	emit canvasModified();
}

void ScreenDrawPad::mouseMoveEvent(QMouseEvent *event)
{
	if (!m_drawing || !m_activeStroke) return;
	const QPointF pt = toNormalized(event->position());
	if (m_tool == DrawTool::Pen || m_tool == DrawTool::Highlighter) {
		m_activeStroke->points.push_back(pt);
	} else {
		if (m_activeStroke->points.size() < 2) m_activeStroke->points.push_back(pt);
		else m_activeStroke->points.last() = pt;
	}
	update();
	emit canvasModified();
}

void ScreenDrawPad::mouseReleaseEvent(QMouseEvent *event)
{
	if (event->button() != Qt::LeftButton || !m_drawing || !m_activeStroke || !m_strokes) return;
	m_drawing = false;
	m_activeStroke->createdMs = QDateTime::currentMSecsSinceEpoch();
	m_strokes->push_back(*m_activeStroke);
	m_activeStroke->points.clear();
	update();
	emit canvasModified();
}

// ── Screen Draw Dock Widget ──
ScreenDrawDockWidget::ScreenDrawDockWidget(QWidget *parent)
	: QWidget(parent),
	  m_offscreen(screen_draw::kCanvasWidth, screen_draw::kCanvasHeight, QImage::Format_ARGB32_Premultiplied)
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);
	setStyleSheet(ui::consoleBaseStyleSheet());
	m_offscreen.fill(Qt::transparent);

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// Header
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	auto *titleCol = new QVBoxLayout();
	titleCol->setSpacing(1);
	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kPen, QColor("#D4A72C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Screen Draw", header);
	title->setObjectName("dockTitle");
	titleCol->addWidget(title);
	auto *sub = new QLabel("Anotación GPU en vivo sobre el directo", header);
	sub->setObjectName("mutedText");
	titleCol->addWidget(sub);
	hLay->addLayout(titleCol, 1);

	auto *injectBtn = new QPushButton("+ Escena", header);
	injectBtn->setObjectName("btnAccent");
	injectBtn->setToolTip("Inyectar fuente GPU 'Durian Screen Draw' en la escena actual");
	connect(injectBtn, &QPushButton::clicked, this, [this]() {
		QString msg;
		screen_draw::ensureInCurrentScene(&msg);
		m_autoInjected = true;
		renderAndSubmitToObs();
		m_statusLbl->setText(msg);
		m_statusLbl->show();
	});
	hLay->addWidget(injectBtn);
	outer->addWidget(header);

	auto *body = new QWidget(this);
	body->setProperty("durianRoot", true);
	auto *root = new QVBoxLayout(body);
	root->setContentsMargins(10, 8, 10, 8);
	root->setSpacing(7);

	// Tool selector row
	auto *toolRow = new QHBoxLayout();
	toolRow->setSpacing(4);
	struct ToolDef {
		const char *label;
		DrawTool tool;
	};
	const ToolDef tools[] = {
		{"Lápiz", DrawTool::Pen},
		{"Marc.", DrawTool::Highlighter},
		{"Flecha", DrawTool::Arrow},
		{"Caja", DrawTool::Rect},
		{"Círculo", DrawTool::Ellipse},
	};
	for (const auto &td : tools) {
		auto *btn = new QPushButton(QString::fromUtf8(td.label), body);
		btn->setCheckable(true);
		connect(btn, &QPushButton::clicked, this, [this, t = td.tool]() { selectTool(t); });
		toolRow->addWidget(btn, 1);
		m_toolBtns.push_back(btn);
	}
	root->addLayout(toolRow);

	// Color swatches + brush size row
	auto *styleRow = new QHBoxLayout();
	styleRow->setSpacing(5);
	const QVector<QColor> swatches = {
		QColor("#E5484D"), // Tally Red
		QColor("#D4A72C"), // Durian Gold
		QColor("#38BDF8"), // Cyan
		QColor("#2EB67D"), // Mint
		QColor("#A78BFA"), // Violet
		QColor("#FFFFFF"), // White
	};
	for (const QColor &c : swatches) {
		auto *sw = new QPushButton(body);
		sw->setFixedSize(22, 22);
		sw->setProperty("swatchColor", c.name());
		sw->setStyleSheet(QStringLiteral("QPushButton { background:%1; border:2px solid #262933; border-radius:11px; }"
						 "QPushButton:hover { border-color:#ECEEF2; }")
					  .arg(c.name()));
		connect(sw, &QPushButton::clicked, this, [this, c]() { selectColor(c); });
		styleRow->addWidget(sw);
		m_colorBtns.push_back(sw);
	}

	m_sizeSlider = new QSlider(Qt::Horizontal, body);
	m_sizeSlider->setRange(3, 24);
	m_sizeSlider->setValue(m_brushPx);
	m_sizeSlider->setToolTip("Grosor del trazo");
	connect(m_sizeSlider, &QSlider::valueChanged, this, [this](int val) {
		m_brushPx = val;
		m_sizeLbl->setText(QStringLiteral("%1px").arg(val));
		m_pad->setBrushPx(val);
		if (m_fullscreenOverlay) m_fullscreenOverlay->setStyle(m_tool, m_color, m_brushPx);
	});
	styleRow->addWidget(m_sizeSlider, 1);

	m_sizeLbl = new QLabel("6px", body);
	m_sizeLbl->setObjectName("mutedText");
	m_sizeLbl->setFixedWidth(28);
	styleRow->addWidget(m_sizeLbl);
	root->addLayout(styleRow);

	// Embedded 16:9 live drawing pad
	m_pad = new ScreenDrawPad(body);
	m_pad->setStrokesRef(&m_strokes, &m_activeStroke, &m_autoFade, &m_fadeSeconds);
	connect(m_pad, &ScreenDrawPad::strokeStarted, this, &ScreenDrawDockWidget::ensureSourceInjectedOnce);
	connect(m_pad, &ScreenDrawPad::canvasModified, this, &ScreenDrawDockWidget::renderAndSubmitToObs);
	root->addWidget(m_pad, 1);

	// Laser auto-fade toggle
	m_fadeCheck = new QCheckBox("Modo láser (desvanecer trazos en 5s)", body);
	connect(m_fadeCheck, &QCheckBox::toggled, this, [this](bool on) {
		m_autoFade = on;
		if (on) {
			m_fadeTimer->start();
		} else {
			m_fadeTimer->stop();
			renderAndSubmitToObs();
		}
	});
	root->addWidget(m_fadeCheck);

	// Action buttons
	auto *actRow = new QHBoxLayout();
	actRow->setSpacing(6);

	m_fullscreenBtn = new QPushButton("Dibujar en pantalla", body);
	m_fullscreenBtn->setIcon(ui::svgIcon(ui::icons::kPen, QColor("#111216"), 14));
	m_fullscreenBtn->setObjectName("btnAccent");
	m_fullscreenBtn->setToolTip("Abre el lienzo transparente sobre tu monitor principal (ESC para salir)");
	connect(m_fullscreenBtn, &QPushButton::clicked, this, &ScreenDrawDockWidget::toggleFullscreenDraw);
	actRow->addWidget(m_fullscreenBtn, 2);

	auto *undoBtn = new QPushButton("Deshacer", body);
	connect(undoBtn, &QPushButton::clicked, this, &ScreenDrawDockWidget::undoLastStroke);
	actRow->addWidget(undoBtn, 1);

	auto *clearBtn = new QPushButton("Limpiar", body);
	clearBtn->setObjectName("btnDanger");
	connect(clearBtn, &QPushButton::clicked, this, &ScreenDrawDockWidget::clearCanvas);
	actRow->addWidget(clearBtn, 1);
	root->addLayout(actRow);

	m_statusLbl = new QLabel(body);
	m_statusLbl->setObjectName("mutedText");
	m_statusLbl->setWordWrap(true);
	m_statusLbl->hide();
	root->addWidget(m_statusLbl);

	auto *scroll = new QScrollArea(this);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(body);
	outer->addWidget(scroll, 1);

	m_fadeTimer = new QTimer(this);
	m_fadeTimer->setInterval(50); // 20 Hz smooth fade
	connect(m_fadeTimer, &QTimer::timeout, this, &ScreenDrawDockWidget::tickFade);

	selectTool(DrawTool::Pen);
	selectColor(QColor("#E5484D"));
}

ScreenDrawDockWidget::~ScreenDrawDockWidget()
{
	if (m_fullscreenOverlay) {
		m_fullscreenOverlay->close();
		delete m_fullscreenOverlay;
		m_fullscreenOverlay = nullptr;
	}
}

void ScreenDrawDockWidget::selectTool(DrawTool tool)
{
	m_tool = tool;
	m_pad->setCurrentTool(tool);
	if (m_fullscreenOverlay) m_fullscreenOverlay->setStyle(m_tool, m_color, m_brushPx);

	const int idx = static_cast<int>(tool);
	for (int i = 0; i < m_toolBtns.size(); ++i) {
		m_toolBtns[i]->setChecked(i == idx);
		ui::setWidgetRole(m_toolBtns[i], i == idx ? QStringLiteral("btnAccent") : QString());
	}
}

void ScreenDrawDockWidget::selectColor(const QColor &color)
{
	m_color = color;
	m_pad->setCurrentColor(color);
	if (m_fullscreenOverlay) m_fullscreenOverlay->setStyle(m_tool, m_color, m_brushPx);

	for (QPushButton *sw : m_colorBtns) {
		const QString hex = sw->property("swatchColor").toString();
		const bool selected = (hex.compare(color.name(), Qt::CaseInsensitive) == 0);
		sw->setStyleSheet(QStringLiteral("QPushButton { background:%1; border:2px solid %2; border-radius:11px; }")
					  .arg(hex, selected ? QStringLiteral("#ECEEF2") : QStringLiteral("#262933")));
	}
}

void ScreenDrawDockWidget::ensureSourceInjectedOnce()
{
	if (m_autoInjected) return;
	m_autoInjected = true;
	QString msg;
	if (screen_draw::ensureInCurrentScene(&msg)) {
		m_statusLbl->setText(msg);
		m_statusLbl->show();
	}
}

void ScreenDrawDockWidget::renderAndSubmitToObs()
{
	m_offscreen.fill(Qt::transparent);
	QPainter p(&m_offscreen);
	p.setRenderHint(QPainter::Antialiasing, true);

	const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
	const QRectF fullRect(0, 0, m_offscreen.width(), m_offscreen.height());
	for (const DrawStroke &s : m_strokes) {
		paintStroke(p, s, fullRect, computeStrokeOpacity(s, m_autoFade, m_fadeSeconds, nowMs));
	}
	if (!m_activeStroke.points.isEmpty()) {
		paintStroke(p, m_activeStroke, fullRect, 1.0);
	}
	p.end();

	screen_draw::submitFrame(m_offscreen);
	if (m_pad) m_pad->update();
	if (m_fullscreenOverlay && m_fullscreenOverlay->isVisible()) m_fullscreenOverlay->update();
}

void ScreenDrawDockWidget::tickFade()
{
	if (!m_autoFade) return;
	if (m_strokes.isEmpty() && m_activeStroke.points.isEmpty()) return;

	const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
	bool changed = false;
	for (int i = m_strokes.size() - 1; i >= 0; --i) {
		if (computeStrokeOpacity(m_strokes[i], true, m_fadeSeconds, nowMs) <= 0.01) {
			m_strokes.removeAt(i);
			changed = true;
		}
	}
	if (changed || !m_strokes.isEmpty()) {
		renderAndSubmitToObs();
	}
}

void ScreenDrawDockWidget::undoLastStroke()
{
	if (m_strokes.isEmpty()) return;
	m_strokes.removeLast();
	renderAndSubmitToObs();
}

void ScreenDrawDockWidget::clearCanvas()
{
	m_strokes.clear();
	m_activeStroke.points.clear();
	m_offscreen.fill(Qt::transparent);
	screen_draw::clearFrame();
	if (m_pad) m_pad->update();
	if (m_fullscreenOverlay && m_fullscreenOverlay->isVisible()) m_fullscreenOverlay->update();
}

void ScreenDrawDockWidget::toggleFullscreenDraw()
{
	if (m_fullscreenOverlay && m_fullscreenOverlay->isVisible()) {
		m_fullscreenOverlay->hide();
		m_fullscreenBtn->setText("Dibujar en pantalla");
		return;
	}

	ensureSourceInjectedOnce();

	if (!m_fullscreenOverlay) {
		m_fullscreenOverlay = new ScreenDrawFullscreenOverlay(
			&m_strokes, &m_activeStroke, &m_autoFade, &m_fadeSeconds,
			[this]() { renderAndSubmitToObs(); }, [this]() { undoLastStroke(); },
			[this]() { clearCanvas(); },
			[this]() {
				if (m_fullscreenOverlay) m_fullscreenOverlay->hide();
				m_fullscreenBtn->setText("Dibujar en pantalla");
			});
	}

	m_fullscreenOverlay->setStyle(m_tool, m_color, m_brushPx);
	QScreen *scr = QApplication::primaryScreen();
	if (scr) {
		m_fullscreenOverlay->setGeometry(scr->geometry());
	}
	m_fullscreenOverlay->show();
	m_fullscreenOverlay->raise();
	m_fullscreenOverlay->activateWindow();
	m_fullscreenBtn->setText("Salir de pantalla (ESC)");
}

} // namespace durian
