/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Vibe Daemons Dock
    Direct C++ control & live QPainter telemetry for libobs VibeFrameTap
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include <functional>

namespace durian {

class VibeFrameTap;

class VibeTelemetryWidget : public QWidget {
	Q_OBJECT

public:
	explicit VibeTelemetryWidget(QWidget *parent = nullptr);
	void pushSample(double luma, double motionDelta, double threshold, bool active);

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	double m_luma = 0.0;
	double m_motion = 0.0;
	double m_threshold = 12.0;
	bool m_active = false;
	QVector<double> m_history;
};

class VibeDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit VibeDockWidget(VibeFrameTap *vibeTap, std::function<void()> onOpenWebVibe, QWidget *parent = nullptr);
	~VibeDockWidget() override = default;

private:
	void pollTap();
	void toggleTap(bool on);

	VibeFrameTap *m_vibeTap = nullptr;
	std::function<void()> m_onOpenWebVibe;

	QLabel *m_stateBadge = nullptr;
	QLabel *m_samplesLbl = nullptr;
	QLabel *m_threshLbl = nullptr;
	QPushButton *m_toggleBtn = nullptr;
	QSlider *m_thresholdSlider = nullptr;
	VibeTelemetryWidget *m_meter = nullptr;
	QTimer *m_pollTimer = nullptr;
};

} // namespace durian
