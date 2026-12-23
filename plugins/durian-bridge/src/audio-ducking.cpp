/******************************************************************************
    Durian Streaming Studio — 1-Click Audio Ducking (OBS Compressor Sidechain)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "audio-ducking.hpp"

#include <obs.h>

namespace durian::audio_ducking {

namespace {

struct PresetParams {
	double ratio;
	double threshold;
	int attackMs;
	int releaseMs;
};

PresetParams paramsForPreset(Preset p)
{
	switch (p) {
	case Preset::Soft:
		return {3.0, -26.0, 20, 300};
	case Preset::Strong:
		return {8.5, -34.0, 8, 220};
	case Preset::Balanced:
	default:
		return {5.0, -30.0, 12, 250};
	}
}

} // namespace

bool isEnabled(const QString &desktopSourceName)
{
	if (desktopSourceName.isEmpty()) return false;
	obs_source_t *desktop = obs_get_source_by_name(desktopSourceName.toUtf8().constData());
	if (!desktop) return false;

	obs_source_t *filter = obs_source_get_filter_by_name(desktop, kFilterName);
	const bool enabled = filter && obs_source_enabled(filter);
	if (filter) obs_source_release(filter);
	obs_source_release(desktop);
	return enabled;
}

Preset currentPreset(const QString &desktopSourceName)
{
	if (desktopSourceName.isEmpty()) return Preset::Balanced;
	obs_source_t *desktop = obs_get_source_by_name(desktopSourceName.toUtf8().constData());
	if (!desktop) return Preset::Balanced;

	obs_source_t *filter = obs_source_get_filter_by_name(desktop, kFilterName);
	Preset res = Preset::Balanced;
	if (filter) {
		obs_data_t *s = obs_source_get_settings(filter);
		if (s) {
			const double ratio = obs_data_get_double(s, "ratio");
			if (ratio <= 3.8) {
				res = Preset::Soft;
			} else if (ratio >= 6.8) {
				res = Preset::Strong;
			} else {
				res = Preset::Balanced;
			}
			obs_data_release(s);
		}
		obs_source_release(filter);
	}
	obs_source_release(desktop);
	return res;
}

bool setEnabled(const QString &desktopSourceName, const QString &micSourceName, bool enabled, Preset preset,
		QString *errorOut)
{
	if (desktopSourceName.isEmpty()) {
		if (errorOut) *errorOut = QStringLiteral("No se detectó fuente de Audio de Escritorio");
		return false;
	}

	obs_source_t *desktop = obs_get_source_by_name(desktopSourceName.toUtf8().constData());
	if (!desktop) {
		if (errorOut) *errorOut = QStringLiteral("Fuente de audio no encontrada: ") + desktopSourceName;
		return false;
	}

	obs_source_t *filter = obs_source_get_filter_by_name(desktop, kFilterName);

	if (!enabled) {
		if (filter) {
			obs_source_set_enabled(filter, false);
			obs_source_release(filter);
		}
		obs_source_release(desktop);
		blog(LOG_INFO, "[durian-bridge] Audio Ducking disabled on '%s'", qPrintable(desktopSourceName));
		return true;
	}

	if (micSourceName.isEmpty()) {
		if (filter) obs_source_release(filter);
		obs_source_release(desktop);
		if (errorOut) *errorOut = QStringLiteral("No se detectó fuente de Micrófono para sidechain");
		return false;
	}

	const PresetParams p = paramsForPreset(preset);
	obs_data_t *settings = obs_data_create();
	obs_data_set_double(settings, "ratio", p.ratio);
	obs_data_set_double(settings, "threshold", p.threshold);
	obs_data_set_int(settings, "attack_time", p.attackMs);
	obs_data_set_int(settings, "release_time", p.releaseMs);
	obs_data_set_double(settings, "output_gain", 0.0);
	obs_data_set_string(settings, "sidechain_source", micSourceName.toUtf8().constData());

	if (!filter) {
		filter = obs_source_create("compressor_filter", kFilterName, settings, nullptr);
		if (!filter) {
			obs_data_release(settings);
			obs_source_release(desktop);
			if (errorOut) *errorOut = QStringLiteral("No se pudo crear el filtro compressor_filter");
			return false;
		}
		obs_source_filter_add(desktop, filter);
	} else {
		obs_source_update(filter, settings);
	}

	obs_source_set_enabled(filter, true);
	obs_data_release(settings);
	obs_source_release(filter);
	obs_source_release(desktop);

	blog(LOG_INFO, "[durian-bridge] Audio Ducking enabled: '%s' ducks '%s' (ratio=%.1f, thr=%.1f dB)",
	     qPrintable(micSourceName), qPrintable(desktopSourceName), p.ratio, p.threshold);
	return true;
}

} // namespace durian::audio_ducking
