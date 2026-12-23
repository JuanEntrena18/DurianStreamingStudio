/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Visual Statistics Dock
    Donut charts, green/red trend arrows, progress gauges & audience area curve
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QColor>
#include <QLabel>
#include <QMouseEvent>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>

namespace durian {

class DurianApiClient;

struct DonutSlice {
	QString label;
	double value = 0.0;
	QColor color;
};

class DonutChartWidget : public QWidget {
	Q_OBJECT
	Q_PROPERTY(qreal animProgress READ animProgress WRITE setAnimProgress)
public:
	explicit DonutChartWidget(const QString &title, QWidget *parent = nullptr);
	void setData(const QString &centerTop, const QString &centerSub, const QVector<DonutSlice> &slices);

	qreal animProgress() const { return m_animProgress; }
	void setAnimProgress(qreal v);

protected:
	void paintEvent(QPaintEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void leaveEvent(QEvent *event) override;

private:
	QString m_title;
	QString m_centerTop = "0";
	QString m_centerSub;
	QVector<DonutSlice> m_slices;
	qreal m_animProgress = 1.0;
	int m_hoverSlice = -1;
	QRectF m_lastRingRect;
	QPropertyAnimation *m_anim = nullptr;
};

struct CurvePoint {
	QString label;
	double value = 0.0;
	bool isYouTube = false;
};

class AudienceCurveWidget : public QWidget {
	Q_OBJECT
	Q_PROPERTY(qreal animProgress READ animProgress WRITE setAnimProgress)
public:
	explicit AudienceCurveWidget(QWidget *parent = nullptr);
	void setSeries(const QVector<CurvePoint> &points, double avgValue);

	qreal animProgress() const { return m_animProgress; }
	void setAnimProgress(qreal v);

protected:
	void paintEvent(QPaintEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void leaveEvent(QEvent *event) override;

private:
	QVector<CurvePoint> m_points;
	QVector<QPointF> m_renderedPts;
	double m_avgValue = 0.0;
	qreal m_animProgress = 1.0;
	int m_hoverIdx = -1;
	QPropertyAnimation *m_anim = nullptr;
};

class TrendCardWidget : public QWidget {
	Q_OBJECT
public:
	explicit TrendCardWidget(const QString &title, const QColor &accent, QWidget *parent = nullptr);
	void setMetric(const QString &valueText, double deltaPct, bool hasDelta, double progress01,
		       const QString &subText = QString());

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	QString m_title;
	QColor m_accent;
	QString m_valueText = "—";
	double m_deltaPct = 0.0;
	bool m_hasDelta = false;
	double m_progress01 = 0.0;
	QString m_subText;
};

class StatsDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit StatsDockWidget(DurianApiClient *api, QWidget *parent = nullptr);
	~StatsDockWidget() override = default;

private slots:
	void refreshStats();

private:
	void fetchOverview();

	DurianApiClient *m_api = nullptr;
	QTimer *m_refreshTimer = nullptr;

	QString m_period = "30d";
	QVector<QPushButton *> m_periodBtns;
	QLabel *m_statusPill = nullptr;

	// 4 visual trend cards with green/red arrows & progress bars
	TrendCardWidget *m_cardAvgViewers = nullptr;
	TrendCardWidget *m_cardPeakViewers = nullptr;
	TrendCardWidget *m_cardFollowers = nullptr;
	TrendCardWidget *m_cardViews = nullptr;

	// 2 Donut ("quesito") charts
	DonutChartWidget *m_platformDonut = nullptr;
	DonutChartWidget *m_communityDonut = nullptr;

	// Audience area curve
	AudienceCurveWidget *m_curveWidget = nullptr;
};

} // namespace durian
