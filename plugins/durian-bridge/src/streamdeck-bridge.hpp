/******************************************************************************
    Durian Streaming Studio — Native Elgato Stream Deck Bridge & Audio Meters
    Live obs_volmeter_t peak/magnitude telemetry, 1-click .sdPlugin installer,
    auto-generated .streamDeckProfile importer & obs-websocket quick setup
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <obs.h>

#include <QByteArray>
#include <QJsonObject>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QVector>

namespace durian {

class DockManager;
class EngineManager;
class MultistreamManager;

struct AudioMeterSnapshot {
	QString name;
	bool muted = false;
	int volumePct = 100; // 0..100
	float peakDb = -60.0f;
	float magDb = -60.0f;
};

class StreamDeckBridge : public QObject {
	Q_OBJECT

public:
	explicit StreamDeckBridge(EngineManager *engine, MultistreamManager *multistream, DockManager *docks,
				  QObject *parent = nullptr);
	~StreamDeckBridge() override;

	void startMeters();
	void stopMeters();
	void refreshAudioSources();

	QVector<AudioMeterSnapshot> audioSnapshots() const;
	QJsonObject buildStateJson() const;
	QJsonObject executeAction(const QJsonObject &req);
	QJsonObject adjustVolume(const QJsonObject &req);

	// Elgato Stream Deck auto-detection & 1-click setup
	bool isElgatoInstalled() const;
	bool isDurianPluginInstalled() const;
	QString elgatoBaseDir() const;
	QString durianPluginDir() const;

	bool installElgatoPlugin(QString *statusOut = nullptr);
	bool generateAndImportProfile(QString *statusOut = nullptr);
	bool ensureObsWebSocketEnabled(QString *statusOut = nullptr);

private:
	struct MeterEntry {
		QString name;
		obs_source_t *source = nullptr;
		obs_volmeter_t *volmeter = nullptr;
		float peakDb = -60.0f;
		float magDb = -60.0f;
	};

	static void onVolmeterUpdated(void *param, const float magnitude[MAX_AUDIO_CHANNELS],
				      const float peak[MAX_AUDIO_CHANNELS], const float inputPeak[MAX_AUDIO_CHANNELS]);

	void clearMetersLocked();

	EngineManager *m_engine = nullptr;
	MultistreamManager *m_multistream = nullptr;
	DockManager *m_docks = nullptr;

	mutable QMutex m_mutex;
	QVector<MeterEntry *> m_meters;
};

} // namespace durian
