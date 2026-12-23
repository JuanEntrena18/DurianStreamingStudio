/******************************************************************************
    Durian Streaming Studio — 1-Click Audio Ducking (OBS Compressor Sidechain)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QString>

namespace durian::audio_ducking {

enum class Preset : int {
	Soft = 0,     // Suave (3:1, -26 dB)
	Balanced = 1, // Estándar (5:1, -30 dB)
	Strong = 2,   // Fuerte (8.5:1, -34 dB)
};

constexpr const char *kFilterName = "Durian Audio Ducking";

bool isEnabled(const QString &desktopSourceName);
Preset currentPreset(const QString &desktopSourceName);
bool setEnabled(const QString &desktopSourceName, const QString &micSourceName, bool enabled,
		Preset preset = Preset::Balanced, QString *errorOut = nullptr);

} // namespace durian::audio_ducking
