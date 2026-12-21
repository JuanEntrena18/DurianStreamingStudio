/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Visual Statistics Dock
    Donut charts, green/red trend arrows, progress gauges & audience area curve
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QColor>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QPushButton>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>

namespace durian {

class EngineManager;

struct DonutSlice {
	QString label;
	double value = 0.0;
	QColor color;
};

class DonutChartWidget : public QWidget {
	Q_OBJECT
public:
	explicit DonutChartWidget(const QString &title, QWidget *parent = nullptr);
	void setData(const QString &centerTop, const QString &centerSub, const QVector<DonutSlice> &slices);

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	QString m_title;
	QString m_centerTop = "0";
	QString m_centerSub;
	QVector<DonutSlice> m_slices;
};

struct CurvePoint {
	QString label;
	double value = 0.0;
	bool isYouTube = false;
};

class AudienceCurveWidget : public QWidget {
	Q_OBJECT
public:
	explicit AudienceCurveWidget(QWidget *parent = nullptr);
	void setSeries(const QVector<CurvePoint> &points, double avgValue);

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	QVector<CurvePoint> m_points;
	double m_avgValue = 0.0;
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
	explicit StatsDockWidget(EngineManager *engine, QWidget *parent = nullptr);
	~StatsDockWidget() override = default;

private slots:
	void refreshStats();

private:
	void fetchOverview();

	EngineManager *m_engine = nullptr;
	QNetworkAccessManager *m_net = nullptr;
	QTimer *m_refreshTimer = nullptr;

	QString m_period = "30d";
	QString m_channelLogin;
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
