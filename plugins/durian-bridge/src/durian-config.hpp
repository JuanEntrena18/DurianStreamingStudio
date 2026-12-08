/******************************************************************************
    Durian Streaming Studio — Native Bridge Plugin
    Copyright (C) 2026 Cyber Haute Couture

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 2 of the License, or
    (at your option) any later version.
******************************************************************************/

#pragma once

#include <cstdint>

namespace durian {

#ifndef DURIAN_EDITION_STR
#define DURIAN_EDITION_STR "beta"
#endif

#ifndef DURIAN_VERSION_STR
#define DURIAN_VERSION_STR "0.9.0-beta.1"
#endif

constexpr const char *kProductName = "Durian Streaming Studio";
constexpr const char *kEdition = DURIAN_EDITION_STR;
constexpr const char *kVersion = DURIAN_VERSION_STR;
constexpr const char *kGitHubRepo = "JuanEntrena18/DurianStreamingStudio";
constexpr uint16_t kDefaultEnginePort = 3000;
constexpr uint16_t kDefaultBridgePort = 4466;

} // namespace durian
