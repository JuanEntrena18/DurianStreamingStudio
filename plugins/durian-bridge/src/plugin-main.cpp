/******************************************************************************
    Durian Streaming Studio — Native Bridge Plugin Entrypoint
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "durian-config.hpp"
#include "dock-manager.hpp"
#include "engine-manager.hpp"
#include "scene-injector.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>

#include <memory>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("durian-bridge", "en-US")

namespace {

std::unique_ptr<durian::EngineManager> g_engine;
std::unique_ptr<durian::SceneInjector> g_injector;
std::unique_ptr<durian::DockManager> g_docks;

void on_frontend_event(enum obs_frontend_event event, void *)
{
	if (event == OBS_FRONTEND_EVENT_FINISHED_LOADING) {
		if (g_engine) {
			g_engine->start();
		}
		if (g_injector) {
			g_injector->start(durian::kDefaultBridgePort);
		}
	} else if (event == OBS_FRONTEND_EVENT_EXIT) {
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
	return "Durian Streaming Studio native integration bridge (Engine, Docks, 1-Click Overlays, Telemetry)";
}

bool obs_module_load(void)
{
	blog(LOG_INFO, "[durian-bridge] Loading %s v%s (%s)", durian::kProductName, durian::kVersion, durian::kEdition);

	g_engine = std::make_unique<durian::EngineManager>();
	g_injector = std::make_unique<durian::SceneInjector>(g_engine.get());
	g_docks = std::make_unique<durian::DockManager>(g_engine.get());

	g_docks->registerToolsMenu();
	obs_frontend_add_event_callback(on_frontend_event, nullptr);

	return true;
}

void obs_module_unload(void)
{
	obs_frontend_remove_event_callback(on_frontend_event, nullptr);

	if (g_injector) {
		g_injector->stop();
		g_injector.reset();
	}
	if (g_engine) {
		g_engine->stop();
		g_engine.reset();
	}
	g_docks.reset();

	blog(LOG_INFO, "[durian-bridge] Unloaded cleanly.");
}
