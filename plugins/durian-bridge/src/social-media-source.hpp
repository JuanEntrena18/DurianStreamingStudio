/******************************************************************************
    Durian Streaming Studio — Native GPU Social Media Alert Source (libobs)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QImage>
#include <QString>

namespace durian::social_media {

constexpr const char *kSourceId = "durian_social_media";
constexpr const char *kDefaultSourceName = "Durian Social Media";
constexpr int kCanvasWidth = 1920;
constexpr int kCanvasHeight = 1080;

// Must be called once during obs_module_load()
void registerSourceType();

// Uploads a 1920x1080 QImage (ARGB32_Premultiplied) directly to GPU texture
void submitFrame(const QImage &image);

// Clears the GPU texture to fully transparent (when alert finishes)
void clearFrame();

// Ensures "Durian Social Media" exists and is placed on top of the active OBS scene
bool ensureInCurrentScene(QString *statusOut = nullptr);

} // namespace durian::social_media
