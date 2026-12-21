/******************************************************************************
    Durian Streaming Studio — Native Qt6 + CEF Dock Manager
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "dock-manager.hpp"
#include "activity-feed-dock.hpp"
#include "durian-config.hpp"
#include "engine-manager.hpp"
#include "github-updater.hpp"
#include "multistream-dock.hpp"
#include "multistream-manager.hpp"
#include "obs-importer.hpp"
#include "onboarding-dialog.hpp"
#include "quick-actions-dock.hpp"
#include "stats-dock.hpp"
#include "stream-manager-dock.hpp"
#include "transparent-chat.hpp"

#include <obs.h>
#include <obs-frontend-api.h>
#include <browser-panel.hpp>

#include <QAction>
#include <QDesktopServices>
#include <QTimer>
#include <QUrl>
#include <QWidget>

namespace durian {

DockManager::DockManager(EngineManager *engine, MultistreamManager *multistream, QObject *parent)
	: QObject(parent),
	  m_engine(engine),
	  m_multistream(multistream)
{
	m_updater = new GitHubUpdater(this);
}

DockManager::~DockManager()
{
	shutdownDocks();
}

QString DockManager::buildDockUrl(const QString &dockParam) const
{
	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	if (dockParam == QStringLiteral("studio")) {
		return QStringLiteral("%1/?host=durian&bridgePort=%2").arg(base).arg(kDefaultBridgePort);
	}
	return QStringLiteral("%1/?dock=%2&host=durian&bridgePort=%3").arg(base, dockParam).arg(kDefaultBridgePort);
}

QString DockManager::buildStartupScript() const
{
	const QString token = m_engine ? m_engine->localApiToken() : QString();
	return QStringLiteral(
		       "window.__DURIAN_LOCAL_TOKEN__ = '%1';"
		       "window.__DURIAN_EDITION__ = '%2';"
		       "window.__DURIAN_VERSION__ = '%3';"
		       "window.__DURIAN_BRIDGE_PORT__ = %4;")
		.arg(token, QString::fromUtf8(kEdition), QString::fromUtf8(kVersion))
		.arg(kDefaultBridgePort);
}

void DockManager::registerToolsMenu()
{
	auto *onboardingAction =
		static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian: Asistente de Inicio Rápido"));
	if (onboardingAction) {
		connect(onboardingAction, &QAction::triggered, this, [this]() { showOnboardingDialog(); });
	}

	auto *chatOverlayAction =
		static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian: Chat Transparente (Ctrl+Shift+T)"));
	if (chatOverlayAction) {
		connect(chatOverlayAction, &QAction::triggered, this, [this]() { toggleTransparentChat(); });
	}

	auto *openHub = static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian Studio Hub (Navegador)"));
	if (openHub) {
		connect(openHub, &QAction::triggered, this, [this]() { openDockInBrowser("studio"); });
	}

	auto *reloadAction = static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian: Recargar paneles web"));
	if (reloadAction) {
		connect(reloadAction, &QAction::triggered, this, [this]() { reloadAllDocks(); });
	}

	auto *importAction =
		static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian: Importar escenas desde OBS Studio"));
	if (importAction) {
		connect(importAction, &QAction::triggered, this, []() { ObsImporter::runInteractiveImport(); });
	}

	auto *updateAction =
		static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian: Buscar actualizaciones (GitHub)"));
	if (updateAction) {
		connect(updateAction, &QAction::triggered, this, [this]() { checkUpdates(true); });
	}

	blog(LOG_INFO, "[durian-bridge] Durian Studio tools menu registered (edition=%s)", kEdition);
}

void DockManager::registerNativeDocks()
{
	if (!m_registeredDockIds.isEmpty()) {
		return;
	}

	// ── 1. 100% NATIVE QT 6 DOCKS (0 CEF processes, < 10 MB RAM total) ──
	m_streamManagerDock = new StreamManagerDockWidget(m_engine, [this]() { toggleTransparentChat(); });
	if (obs_frontend_add_dock_by_id("durian_dock_dashboard", "Durian: Gestor del Stream", m_streamManagerDock)) {
		m_registeredDockIds.push_back("durian_dock_dashboard");
		blog(LOG_INFO, "[durian-bridge] Registered native Qt 6 dock: Gestor del Stream (Broadcast Control Desk)");
	} else {
		delete m_streamManagerDock;
		m_streamManagerDock = nullptr;
	}

	m_activityDock = new ActivityFeedDockWidget(m_engine);
	if (obs_frontend_add_dock_by_id("durian_dock_activity", "Durian: Feed de Actividad (TW + YT)", m_activityDock)) {
		m_registeredDockIds.push_back("durian_dock_activity");
		blog(LOG_INFO, "[durian-bridge] Registered native Qt 6 dock: Feed de Actividad");
	} else {
		delete m_activityDock;
		m_activityDock = nullptr;
	}

	m_quickActionsDock = new QuickActionsDockWidget(m_engine, [this]() { toggleTransparentChat(); });
	if (obs_frontend_add_dock_by_id("durian_dock_quickactions", "Durian: Acciones Rápidas", m_quickActionsDock)) {
		m_registeredDockIds.push_back("durian_dock_quickactions");
		blog(LOG_INFO, "[durian-bridge] Registered native Qt 6 dock: Acciones Rápidas");
	} else {
		delete m_quickActionsDock;
		m_quickActionsDock = nullptr;
	}

	m_multistreamDock = new MultistreamDockWidget(m_multistream);
	if (obs_frontend_add_dock_by_id("durian_dock_multistream", "Durian: Multistream RTMP", m_multistreamDock)) {
		m_registeredDockIds.push_back("durian_dock_multistream");
		blog(LOG_INFO, "[durian-bridge] Registered native Qt 6 dock: Multistream RTMP");
	} else {
		delete m_multistreamDock;
		m_multistreamDock = nullptr;
	}

	m_statsDock = new StatsDockWidget(m_engine);
	if (obs_frontend_add_dock_by_id("durian_dock_kpi", "Durian: Estadísticas", m_statsDock)) {
		m_registeredDockIds.push_back("durian_dock_kpi");
		blog(LOG_INFO, "[durian-bridge] Registered native Qt 6 dock: Estadísticas visuales");
	} else {
		delete m_statsDock;
		m_statsDock = nullptr;
	}

	// Silent background GitHub update check 5s after startup
	QTimer::singleShot(5000, this, [this]() { checkUpdates(false); });

	// ── 2. RICH WEB/CEF DOCKS (Overlays, KPIs, Dashboard, Chat, Giveaways, etc.) ──
	m_cef = obs_browser_init_panel();
	if (!m_cef) {
		blog(LOG_WARNING, "[durian-bridge] obs-browser QCef panel API unavailable; skipping web CEF docks.");
		return;
	}

	if (!m_cef->init_browser()) {
		blog(LOG_INFO, "[durian-bridge] Waiting for QCef browser subsystem initialization...");
		if (!m_cef->wait_for_browser_init()) {
			blog(LOG_WARNING, "[durian-bridge] Timed out waiting for QCef browser subsystem.");
			return;
		}
	}

	const bool isLite = QString::fromUtf8(kEdition).compare("lite", Qt::CaseInsensitive) == 0;

	const QVector<DockDescriptor> docks = {
		{"durian_dock_chat", "Durian: Chat Multistream", "chat", false},
		{"durian_dock_overlays", "Durian: Game Overlays (+57)", "obs", false},
		{"durian_dock_giveaway", "Durian: Sorteos", "giveaway", false},
		{"durian_dock_prediction", "Durian: Predicciones", "prediction", false},
		{"durian_dock_vibe", "Durian: Vibe Daemons", "vibedaemon", true},
		{"durian_dock_config", "Durian: Configuración", "config", false},
	};

	const std::string startupScript = buildStartupScript().toStdString();

	for (const DockDescriptor &desc : docks) {
		if (isLite && desc.standardOnly) {
			continue;
		}

		const std::string url = buildDockUrl(desc.dockParam).toStdString();
		QCefWidget *widget = m_cef->create_widget(nullptr, url);
		if (!widget) {
			blog(LOG_WARNING, "[durian-bridge] Could not create QCefWidget for dock '%s'",
			     qPrintable(desc.id));
			continue;
		}

		widget->setStartupScript(startupScript);
		widget->allowAllPopups(true);
		widget->setMinimumSize(320, 260);

		const bool added = obs_frontend_add_dock_by_id(desc.id.toUtf8().constData(),
							       desc.title.toUtf8().constData(), widget);
		if (added) {
			m_registeredDockIds.push_back(desc.id);
			m_cefWidgets.push_back(widget);
			blog(LOG_INFO, "[durian-bridge] Registered CEF dock: %s", qPrintable(desc.title));
		} else {
			widget->closeBrowser();
			widget->deleteLater();
		}
	}

	// Reload web docks briefly after startup in case durian-engine needed a second to bind HTTP
	QTimer::singleShot(2500, this, [this]() { reloadAllDocks(); });
}

void DockManager::reloadAllDocks()
{
	const std::string startupScript = buildStartupScript().toStdString();
	for (QCefWidget *w : m_cefWidgets) {
		if (w) {
			w->setStartupScript(startupScript);
			w->reloadPage();
		}
	}
}

void DockManager::shutdownDocks()
{
	if (m_transparentChat) {
		m_transparentChat->closeChat();
		delete m_transparentChat;
		m_transparentChat = nullptr;
	}

	if (m_activityDock) {
		m_activityDock->stopStream();
		m_activityDock = nullptr; // owned/freed by obs_frontend_remove_dock
	}
	m_streamManagerDock = nullptr;
	m_statsDock = nullptr;
	m_quickActionsDock = nullptr;
	m_multistreamDock = nullptr;

	for (QCefWidget *w : m_cefWidgets) {
		if (w) {
			w->closeBrowser();
		}
	}
	m_cefWidgets.clear();

	for (const QString &id : m_registeredDockIds) {
		obs_frontend_remove_dock(id.toUtf8().constData());
	}
	m_registeredDockIds.clear();

	if (m_cef) {
		delete m_cef;
		m_cef = nullptr;
	}
}

void DockManager::toggleTransparentChat()
{
	if (!m_transparentChat) {
		m_transparentChat = new TransparentChatWindow(m_engine);
	}
	m_transparentChat->toggleChat();
}

void DockManager::setTransparentChatOpen(bool open)
{
	if (!m_transparentChat) {
		m_transparentChat = new TransparentChatWindow(m_engine);
	}
	if (open) {
		m_transparentChat->openChat();
	} else {
		m_transparentChat->closeChat();
	}
}

void DockManager::showOnboardingDialog()
{
	auto *mainWin = static_cast<QWidget *>(obs_frontend_get_main_window());
	OnboardingDialog::Callbacks cbs;
	cbs.onImportObs = []() { ObsImporter::runInteractiveImport(); };
	cbs.onOpenConfig = [this]() { openDockInBrowser("config"); };
	cbs.onToggleTransparentChat = [this]() { toggleTransparentChat(); };
	cbs.onOpenHub = [this]() { openDockInBrowser("studio"); };

	OnboardingDialog dlg(m_engine, std::move(cbs), mainWin);
	dlg.exec();
}

void DockManager::checkUpdates(bool interactive)
{
	if (m_updater) {
		m_updater->checkForUpdates(interactive);
	}
}

void DockManager::openDockInBrowser(const QString &dockId)
{
	QDesktopServices::openUrl(QUrl(buildDockUrl(dockId)));
}

} // namespace durian
