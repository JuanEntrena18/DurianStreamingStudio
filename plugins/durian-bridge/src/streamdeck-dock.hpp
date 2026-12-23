/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Elgato Stream Deck Dock
    1-Click Plugin & Profile Auto-Import + Live QPainter Audio VU Meters
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>

namespace durian {

class StreamDeckBridge;
class VuBarWidget;

class StreamDeckDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit StreamDeckDockWidget(StreamDeckBridge *bridge, QWidget *parent = nullptr);
	~StreamDeckDockWidget() override = default;

private:
	struct MeterRowUi {
		QString sourceName;
		VuBarWidget *bar = nullptr;
		QLabel *dbLabel = nullptr;
		QPushButton *muteBtn = nullptr;
		QSlider *volSlider = nullptr;
	};

	void refreshStatusBadges();
	void rebuildAudioMetersUi();
	void tickMeters();
	void flashStatus(const QString &msg, bool isAlert = false);

	StreamDeckBridge *m_bridge = nullptr;

	QLabel *m_elgatoPill = nullptr;
	QLabel *m_pluginPill = nullptr;
	QWidget *m_metersHost = nullptr;
	QVBoxLayout *m_metersLayout = nullptr;
	QVector<MeterRowUi> m_meterRows;

	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusTimer = nullptr;
	QTimer *m_meterTimer = nullptr;
};

} // namespace durian
