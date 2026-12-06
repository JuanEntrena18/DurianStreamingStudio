/******************************************************************************
    Durian Streaming Studio — Native Tools Menu & Dock Launcher
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "dock-manager.hpp"
#include "durian-config.hpp"
#include "engine-manager.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QAction>
#include <QDesktopServices>
#include <QUrl>

namespace durian {

DockManager::DockManager(EngineManager *engine, QObject *parent) : QObject(parent), m_engine(engine) {}

DockManager::~DockManager() = default;

void DockManager::registerToolsMenu()
{
	auto *openHub = static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian Studio Hub"));
	if (openHub) {
		connect(openHub, &QAction::triggered, this, [this]() { openDockInBrowser("studio"); });
	}

	auto *openChat = static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian: Chat Multistream"));
	if (openChat) {
		connect(openChat, &QAction::triggered, this, [this]() { openDockInBrowser("chat"); });
	}

	auto *openOverlays = static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian: Game Overlays (+57)"));
	if (openOverlays) {
		connect(openOverlays, &QAction::triggered, this, [this]() { openDockInBrowser("obs"); });
	}

	auto *openDashboard = static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian: Gestor del Stream"));
	if (openDashboard) {
		connect(openDashboard, &QAction::triggered, this, [this]() { openDockInBrowser("dashboard"); });
	}

	blog(LOG_INFO, "[durian-bridge] Durian Studio tools menu registered (edition=%s)", kEdition);
}

void DockManager::openDockInBrowser(const QString &dockId)
{
	if (!m_engine) {
		return;
	}
	const QString url = QStringLiteral("%1/?dock=%2&host=durian&bridgePort=%3")
				    .arg(m_engine->baseUrl(), dockId)
				    .arg(kDefaultBridgePort);
	QDesktopServices::openUrl(QUrl(url));
}

} // namespace durian
