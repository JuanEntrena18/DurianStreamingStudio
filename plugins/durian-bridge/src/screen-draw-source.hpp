/******************************************************************************
    Durian Streaming Studio — Native GPU Screen Draw Source (libobs)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QImage>
#include <QString>

namespace durian::screen_draw {

constexpr const char *kSourceId = "durian_screen_draw";
constexpr const char *kDefaultSourceName = "Durian Screen Draw";
constexpr int kCanvasWidth = 1920;
constexpr int kCanvasHeight = 1080;

// Must be called once during obs_module_load()
void registerSourceType();

// Uploads a 1920x1080 (or any size) QImage (Format_ARGB32 / Premultiplied) to the OBS GPU source
void submitFrame(const QImage &image);

// Clears the GPU texture to fully transparent
void clearFrame();

// Ensures "Durian Screen Draw" exists and is placed on top of the active OBS scene
bool ensureInCurrentScene(QString *statusOut = nullptr);

} // namespace durian::screen_draw
