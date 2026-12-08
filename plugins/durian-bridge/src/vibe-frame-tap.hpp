/******************************************************************************
    Durian Streaming Studio — Low-Overhead libobs Video Frame Tap (Vibe CV)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <media-io/video-io.h>

#include <QJsonObject>
#include <QMutex>
#include <QObject>
#include <atomic>
#include <cstdint>

namespace durian {

class VibeFrameTap : public QObject {
	Q_OBJECT

public:
	explicit VibeFrameTap(QObject *parent = nullptr);
	~VibeFrameTap() override;

	bool setEnabled(bool enabled);
	bool isEnabled() const { return m_enabled.load(); }
	QJsonObject statusJson() const;

private:
	static void onRawVideoFrame(void *param, struct video_data *frame);
	void processFrame(const struct video_data *frame);

	std::atomic<bool> m_enabled{false};
	mutable QMutex m_mutex;
	uint64_t m_lastSampleNs = 0;
	uint64_t m_samplesCount = 0;
	double m_avgLuma = 0.0;
	double m_motionDelta = 0.0;
	uint32_t m_width = 160;
	uint32_t m_height = 90;
};

} // namespace durian
