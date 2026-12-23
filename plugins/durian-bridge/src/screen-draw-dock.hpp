/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Screen Draw Dock & Fullscreen Pad
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QCheckBox>
#include <QColor>
#include <QImage>
#include <QLabel>
#include <QPointF>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include <cstdint>

namespace durian {

enum class DrawTool : int {
	Pen = 0,
	Highlighter = 1,
	Arrow = 2,
	Rect = 3,
	Ellipse = 4,
};

struct DrawStroke {
	DrawTool tool = DrawTool::Pen;
	QColor color = QColor("#E5484D");
	float widthNorm = 0.0045f; // relative to canvas height
	QVector<QPointF> points;   // normalized [0..1] x [0..1]
	qint64 createdMs = 0;
};

class ScreenDrawFullscreenOverlay;

class ScreenDrawPad : public QWidget {
	Q_OBJECT

public:
	explicit ScreenDrawPad(QWidget *parent = nullptr);

	void setStrokesRef(QVector<DrawStroke> *strokes, DrawStroke *activeStroke, bool *autoFade,
			   int *fadeSeconds);
	void setCurrentTool(DrawTool tool) { m_tool = tool; }
	void setCurrentColor(const QColor &c) { m_color = c; }
	void setBrushPx(int px) { m_brushPx = px; }

signals:
	void canvasModified();
	void strokeStarted();

protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void mouseReleaseEvent(QMouseEvent *event) override;

private:
	QPointF toNormalized(const QPointF &pos) const;

	QVector<DrawStroke> *m_strokes = nullptr;
	DrawStroke *m_activeStroke = nullptr;
	bool *m_autoFade = nullptr;
	int *m_fadeSeconds = nullptr;

	DrawTool m_tool = DrawTool::Pen;
	QColor m_color = QColor("#E5484D");
	int m_brushPx = 6;
	bool m_drawing = false;
};

class ScreenDrawDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit ScreenDrawDockWidget(QWidget *parent = nullptr);
	~ScreenDrawDockWidget() override;

	void toggleFullscreenDraw();
	void clearCanvas();
	void undoLastStroke();

private:
	void renderAndSubmitToObs();
	void selectTool(DrawTool tool);
	void selectColor(const QColor &color);
	void tickFade();
	void ensureSourceInjectedOnce();

	QVector<DrawStroke> m_strokes;
	DrawStroke m_activeStroke;
	DrawTool m_tool = DrawTool::Pen;
	QColor m_color = QColor("#E5484D");
	int m_brushPx = 6;
	bool m_autoFade = false;
	int m_fadeSeconds = 5;
	bool m_autoInjected = false;

	QImage m_offscreen;
	ScreenDrawPad *m_pad = nullptr;
	ScreenDrawFullscreenOverlay *m_fullscreenOverlay = nullptr;

	QVector<QPushButton *> m_toolBtns;
	QVector<QPushButton *> m_colorBtns;
	QSlider *m_sizeSlider = nullptr;
	QLabel *m_sizeLbl = nullptr;
	QCheckBox *m_fadeCheck = nullptr;
	QPushButton *m_fullscreenBtn = nullptr;
	QLabel *m_statusLbl = nullptr;
	QTimer *m_fadeTimer = nullptr;
};

} // namespace durian
