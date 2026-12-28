/******************************************************************************
    Durian Streaming Studio — Native GPU Social Media Alert Source (libobs)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "social-media-source.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>
#include <graphics/graphics.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>

namespace durian::social_media {

namespace {

std::mutex g_frameMutex;
std::vector<uint8_t> g_pixels;
uint32_t g_width = kCanvasWidth;
uint32_t g_height = kCanvasHeight;
std::atomic<uint64_t> g_generation{0};
std::atomic<bool> g_hasVisibleContent{false};

struct SocialMediaContext {
	obs_source_t *source = nullptr;
	gs_texture_t *texture = nullptr;
	uint32_t texWidth = 0;
	uint32_t texHeight = 0;
	uint64_t uploadedGen = 0;
};

const char *sm_get_name(void *)
{
	return "Durian: Social Media Alerts";
}

void *sm_create(obs_data_t *, obs_source_t *source)
{
	auto *ctx = new SocialMediaContext();
	ctx->source = source;
	return ctx;
}

void sm_destroy(void *data)
{
	auto *ctx = static_cast<SocialMediaContext *>(data);
	if (!ctx) return;
	if (ctx->texture) {
		obs_enter_graphics();
		gs_texture_destroy(ctx->texture);
		obs_leave_graphics();
		ctx->texture = nullptr;
	}
	delete ctx;
}

uint32_t sm_get_width(void *data)
{
	auto *ctx = static_cast<SocialMediaContext *>(data);
	return (ctx && ctx->texWidth > 0) ? ctx->texWidth : static_cast<uint32_t>(kCanvasWidth);
}

uint32_t sm_get_height(void *data)
{
	auto *ctx = static_cast<SocialMediaContext *>(data);
	return (ctx && ctx->texHeight > 0) ? ctx->texHeight : static_cast<uint32_t>(kCanvasHeight);
}

void sm_video_render(void *data, gs_effect_t *effect)
{
	auto *ctx = static_cast<SocialMediaContext *>(data);
	if (!ctx) return;

	if (!g_hasVisibleContent.load(std::memory_order_acquire)) {
		return; // 0% GPU work when between loop alerts!
	}

	const uint64_t curGen = g_generation.load(std::memory_order_acquire);
	if (ctx->uploadedGen != curGen) {
		std::lock_guard<std::mutex> lock(g_frameMutex);
		if (!g_pixels.empty() && g_width > 0 && g_height > 0) {
			if (!ctx->texture || ctx->texWidth != g_width || ctx->texHeight != g_height) {
				if (ctx->texture) {
					gs_texture_destroy(ctx->texture);
					ctx->texture = nullptr;
				}
				ctx->texture = gs_texture_create(g_width, g_height, GS_BGRA, 1, nullptr, GS_DYNAMIC);
				ctx->texWidth = g_width;
				ctx->texHeight = g_height;
			}
			if (ctx->texture) {
				gs_texture_set_image(ctx->texture, g_pixels.data(), g_width * 4, false);
			}
			ctx->uploadedGen = curGen;
		}
	}

	if (!ctx->texture) return;

	const bool previous = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(true);
	gs_blend_state_push();
	gs_blend_function_separate(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA, GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);

	gs_effect_t *defEffect = obs_get_base_effect(OBS_EFFECT_DEFAULT);
	gs_eparam_t *imageParam = gs_effect_get_param_by_name(defEffect, "image");
	gs_effect_set_texture_srgb(imageParam, ctx->texture);
	while (gs_effect_loop(defEffect, "Draw")) {
		gs_draw_sprite(ctx->texture, 0, ctx->texWidth, ctx->texHeight);
	}

	gs_blend_state_pop();
	gs_enable_framebuffer_srgb(previous);
}

obs_source_info makeSourceInfo()
{
	obs_source_info info{};
	info.id = kSourceId;
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_SRGB;
	info.get_name = sm_get_name;
	info.create = sm_create;
	info.destroy = sm_destroy;
	info.get_width = sm_get_width;
	info.get_height = sm_get_height;
	info.video_render = sm_video_render;
	return info;
}

} // namespace

void registerSourceType()
{
	obs_source_info info = makeSourceInfo();
	obs_register_source(&info);
	blog(LOG_INFO, "[durian-bridge] Registered native GPU source '%s'", kSourceId);
}

void submitFrame(const QImage &image)
{
	if (image.isNull()) return;
	QImage bgra = image.format() == QImage::Format_ARGB32_Premultiplied
			      ? image
			      : image.convertToFormat(QImage::Format_ARGB32_Premultiplied);

	const uint32_t w = static_cast<uint32_t>(bgra.width());
	const uint32_t h = static_cast<uint32_t>(bgra.height());
	const size_t rowBytes = static_cast<size_t>(w) * 4;

	{
		std::lock_guard<std::mutex> lock(g_frameMutex);
		g_width = w;
		g_height = h;
		g_pixels.resize(rowBytes * h);
		for (uint32_t y = 0; y < h; ++y) {
			std::memcpy(g_pixels.data() + static_cast<size_t>(y) * rowBytes,
				    bgra.constScanLine(static_cast<int>(y)), rowBytes);
		}
	}
	g_hasVisibleContent.store(true, std::memory_order_release);
	g_generation.fetch_add(1, std::memory_order_release);
}

void clearFrame()
{
	g_hasVisibleContent.store(false, std::memory_order_release);
	g_generation.fetch_add(1, std::memory_order_release);
}

bool ensureInCurrentScene(QString *statusOut)
{
	obs_source_t *sceneSrc = obs_frontend_get_current_scene();
	if (!sceneSrc) {
		if (statusOut) *statusOut = QStringLiteral("No hay una escena activa en OBS");
		return false;
	}
	obs_scene_t *scene = obs_scene_from_source(sceneSrc);
	if (!scene) {
		obs_source_release(sceneSrc);
		if (statusOut) *statusOut = QStringLiteral("La fuente activa no es una escena");
		return false;
	}

	obs_sceneitem_t *existingItem = obs_scene_find_source(scene, kDefaultSourceName);
	if (existingItem) {
		obs_sceneitem_set_visible(existingItem, true);
		obs_sceneitem_set_order(existingItem, OBS_ORDER_MOVE_TOP);
		obs_source_release(sceneSrc);
		if (statusOut) *statusOut = QStringLiteral("✓ 'Durian Social Media' activa en la escena actual");
		return true;
	}

	obs_source_t *src = obs_get_source_by_name(kDefaultSourceName);
	bool createdNew = false;
	if (!src) {
		src = obs_source_create(kSourceId, kDefaultSourceName, nullptr, nullptr);
		createdNew = true;
	}
	if (!src) {
		obs_source_release(sceneSrc);
		if (statusOut) *statusOut = QStringLiteral("No se pudo crear la fuente Durian Social Media");
		return false;
	}

	obs_sceneitem_t *item = obs_scene_add(scene, src);
	if (item) {
		obs_video_info ovi{};
		const float baseW = obs_get_video_info(&ovi) ? static_cast<float>(ovi.base_width)
							     : static_cast<float>(kCanvasWidth);
		const float baseH = obs_get_video_info(&ovi) ? static_cast<float>(ovi.base_height)
							     : static_cast<float>(kCanvasHeight);
		vec2 pos{0.0f, 0.0f};
		vec2 bounds{baseW, baseH};
		obs_sceneitem_set_pos(item, &pos);
		obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_STRETCH);
		obs_sceneitem_set_bounds(item, &bounds);
		obs_sceneitem_set_order(item, OBS_ORDER_MOVE_TOP);
		obs_sceneitem_set_visible(item, true);
	}

	obs_source_release(src);
	obs_source_release(sceneSrc);

	if (statusOut) {
		*statusOut = createdNew ? QStringLiteral("✓ Fuente 'Durian Social Media' inyectada en escena")
					: QStringLiteral("✓ 'Durian Social Media' añadida a esta escena");
	}
	blog(LOG_INFO, "[durian-bridge] Social Media GPU source injected into active scene");
	return true;
}

} // namespace durian::social_media
