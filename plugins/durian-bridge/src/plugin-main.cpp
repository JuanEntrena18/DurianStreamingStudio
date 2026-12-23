/******************************************************************************
    Durian Streaming Studio — Native Bridge Plugin Entrypoint
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "durian-api-client.hpp"
#include "durian-config.hpp"
#include "dock-manager.hpp"
#include "engine-manager.hpp"
#include "multistream-manager.hpp"
#include "scene-injector.hpp"
#include "screen-draw-source.hpp"
#include "social-media-source.hpp"
#include "streamdeck-bridge.hpp"
#include "vibe-frame-tap.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>

#include <memory>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("durian-bridge", "en-US")

namespace {

std::unique_ptr<durian::EngineManager> g_engine;
std::unique_ptr<durian::DurianApiClient> g_apiClient;
std::unique_ptr<durian::MultistreamManager> g_multistream;
std::unique_ptr<durian::VibeFrameTap> g_vibeTap;
std::unique_ptr<durian::DockManager> g_docks;
std::unique_ptr<durian::StreamDeckBridge> g_streamDeck;
std::unique_ptr<durian::SceneInjector> g_injector;

void on_frontend_event(enum obs_frontend_event event, void *)
{
	if (event == OBS_FRONTEND_EVENT_FINISHED_LOADING) {
		if (g_engine) {
			g_engine->start();
		}
		if (g_injector) {
			g_injector->start(durian::kDefaultBridgePort);
		}
		if (g_docks) {
			g_docks->registerNativeDocks();
		}
		if (g_streamDeck) {
			g_streamDeck->startMeters();
		}
	} else if (event == OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED) {
		if (g_streamDeck) {
			g_streamDeck->refreshAudioSources();
		}
	} else if (event == OBS_FRONTEND_EVENT_STREAMING_STARTED) {
		if (g_multistream) {
			g_multistream->startAutoTargets();
		}
	} else if (event == OBS_FRONTEND_EVENT_STREAMING_STOPPING || event == OBS_FRONTEND_EVENT_STREAMING_STOPPED) {
		if (g_multistream) {
			g_multistream->stopAllTargets();
		}
	} else if (event == OBS_FRONTEND_EVENT_EXIT) {
		if (g_streamDeck) {
			g_streamDeck->stopMeters();
		}
		if (g_vibeTap) {
			g_vibeTap->setEnabled(false);
		}
		if (g_multistream) {
			g_multistream->stopAllTargets();
		}
		if (g_docks) {
			g_docks->shutdownDocks();
		}
		if (g_apiClient) {
			g_apiClient->stopSse();
		}
		if (g_injector) {
			g_injector->stop();
		}
		if (g_engine) {
			g_engine->stop();
		}
	}
}

} // namespace

MODULE_EXPORT const char *obs_module_description(void)
{
	return "Durian Streaming Studio native integration bridge (Engine, Docks, 1-Click Overlays, Multistream RTMP, Telemetry, Vibe CV Tap)";
}

bool obs_module_load(void)
{
	blog(LOG_INFO, "[durian-bridge] Loading %s v%s (%s)", durian::kProductName, durian::kVersion, durian::kEdition);

	durian::screen_draw::registerSourceType();
	durian::social_media::registerSourceType();

	g_engine = std::make_unique<durian::EngineManager>();
	g_apiClient = std::make_unique<durian::DurianApiClient>(g_engine.get());
	g_multistream = std::make_unique<durian::MultistreamManager>();
	g_vibeTap = std::make_unique<durian::VibeFrameTap>();
	g_docks = std::make_unique<durian::DockManager>(g_engine.get(), g_apiClient.get(), g_multistream.get(),
							g_vibeTap.get());
	g_streamDeck = std::make_unique<durian::StreamDeckBridge>(g_engine.get(), g_multistream.get(), g_docks.get());
	g_docks->setStreamDeckBridge(g_streamDeck.get());
	g_injector = std::make_unique<durian::SceneInjector>(g_engine.get(), g_multistream.get(), g_vibeTap.get(),
							     g_docks.get(), g_streamDeck.get());

	g_docks->registerToolsMenu();
	obs_frontend_add_event_callback(on_frontend_event, nullptr);

	return true;
}

void obs_module_unload(void)
{
	obs_frontend_remove_event_callback(on_frontend_event, nullptr);

	if (g_streamDeck) {
		g_streamDeck->stopMeters();
		g_streamDeck.reset();
	}
	if (g_vibeTap) {
		g_vibeTap->setEnabled(false);
		g_vibeTap.reset();
	}
	if (g_multistream) {
		g_multistream->stopAllTargets();
		g_multistream.reset();
	}
	if (g_injector) {
		g_injector->stop();
		g_injector.reset();
	}
	if (g_apiClient) {
		g_apiClient->stopSse();
		g_apiClient.reset();
	}
	if (g_engine) {
		g_engine->stop();
		g_engine.reset();
	}
	g_docks.reset();

	blog(LOG_INFO, "[durian-bridge] Unloaded cleanly.");
}
