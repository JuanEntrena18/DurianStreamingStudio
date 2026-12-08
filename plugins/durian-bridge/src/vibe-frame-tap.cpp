/******************************************************************************
    Durian Streaming Studio — Low-Overhead libobs Video Frame Tap (Vibe CV)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "vibe-frame-tap.hpp"

#include <obs.h>

#include <QMutexLocker>
#include <cmath>

namespace durian {

namespace {
constexpr uint64_t kSampleIntervalNs = 500'000'000ULL; // 2 FPS max (ultra-lightweight)
} // namespace

VibeFrameTap::VibeFrameTap(QObject *parent) : QObject(parent) {}

VibeFrameTap::~VibeFrameTap()
{
	setEnabled(false);
}

bool VibeFrameTap::setEnabled(bool enabled)
{
	const bool currently = m_enabled.load();
	if (currently == enabled) {
		return true;
	}

	video_t *video = obs_get_video();
	if (!video) {
		m_enabled.store(false);
		return false;
	}

	if (enabled) {
		struct video_scale_info info{};
		info.format = VIDEO_FORMAT_NV12;
		info.width = m_width;
		info.height = m_height;
		info.range = VIDEO_RANGE_PARTIAL;
		info.colorspace = VIDEO_CS_709;

		if (!video_output_connect(video, &info, &VibeFrameTap::onRawVideoFrame, this)) {
			blog(LOG_WARNING, "[durian-bridge] Failed to attach VibeFrameTap to libobs video output.");
			return false;
		}
		m_enabled.store(true);
		blog(LOG_INFO, "[durian-bridge] VibeFrameTap attached to libobs canvas (%ux%u @ 2 FPS).", m_width,
		     m_height);
		return true;
	}

	video_output_disconnect(video, &VibeFrameTap::onRawVideoFrame, this);
	m_enabled.store(false);
	blog(LOG_INFO, "[durian-bridge] VibeFrameTap detached from libobs canvas.");
	return true;
}

void VibeFrameTap::onRawVideoFrame(void *param, struct video_data *frame)
{
	if (!param || !frame) {
		return;
	}
	static_cast<VibeFrameTap *>(param)->processFrame(frame);
}

void VibeFrameTap::processFrame(const struct video_data *frame)
{
	if (!frame->data[0] || frame->linesize[0] == 0) {
		return;
	}

	const uint64_t ts = frame->timestamp;
	if (m_lastSampleNs > 0 && ts > m_lastSampleNs && (ts - m_lastSampleNs) < kSampleIntervalNs) {
		return;
	}

	// Fast luma plane (Y) subsampled average (stride 4x4) — practically 0% CPU
	const uint8_t *yPlane = frame->data[0];
	const uint32_t stride = frame->linesize[0];
	uint64_t sum = 0;
	uint32_t count = 0;

	for (uint32_t y = 0; y < m_height; y += 4) {
		const uint8_t *row = yPlane + (y * stride);
		for (uint32_t x = 0; x < m_width; x += 4) {
			sum += row[x];
			++count;
		}
	}

	const double luma = count > 0 ? static_cast<double>(sum) / static_cast<double>(count) : 0.0;

	QMutexLocker lock(&m_mutex);
	m_motionDelta = std::abs(luma - m_avgLuma);
	m_avgLuma = luma;
	m_lastSampleNs = ts;
	++m_samplesCount;
}

QJsonObject VibeFrameTap::statusJson() const
{
	QMutexLocker lock(&m_mutex);
	QJsonObject obj;
	obj["ok"] = true;
	obj["enabled"] = m_enabled.load();
	obj["width"] = static_cast<int>(m_width);
	obj["height"] = static_cast<int>(m_height);
	obj["samplesCount"] = static_cast<qint64>(m_samplesCount);
	obj["avgLuma"] = m_avgLuma;
	obj["motionDelta"] = m_motionDelta;
	return obj;
}

} // namespace durian
