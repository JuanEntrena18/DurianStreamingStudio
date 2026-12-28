/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Dock Manager (0 CEF Docks)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "dock-manager.hpp"
#include "activity-feed-dock.hpp"
#include "chat-dock.hpp"
#include "commands-dock.hpp"
#include "config-dock.hpp"
#include "durian-api-client.hpp"
#include "durian-config.hpp"
#include "engine-manager.hpp"
#include "github-updater.hpp"
#include "giveaway-dock.hpp"
#include "multistream-dock.hpp"
#include "multistream-manager.hpp"
#include "obs-importer.hpp"
#include "onboarding-dialog.hpp"
#include "overlays-dock.hpp"
#include "prediction-dock.hpp"
#include "quick-actions-dock.hpp"
#include "screen-draw-dock.hpp"
#include "social-media-dock.hpp"
#include "spark-dock.hpp"
#include "stats-dock.hpp"
#include "streamdeck-dock.hpp"
#include "stream-manager-dock.hpp"
#include "transparent-chat.hpp"
#include "vibe-dock.hpp"
#include "vibe-frame-tap.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QAction>
#include <QDesktopServices>
#include <QDockWidget>
#include <QMetaObject>
#include <QTimer>
#include <QUrl>
#include <QWidget>

namespace durian {

DockManager::DockManager(EngineManager *engine, DurianApiClient *api, MultistreamManager *multistream,
			 VibeFrameTap *vibeTap, QObject *parent)
	: QObject(parent),
	  m_engine(engine),
	  m_api(api),
	  m_multistream(multistream),
	  m_vibeTap(vibeTap)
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

void DockManager::registerToolsMenu()
{
	auto *onboardingAction =
		static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian: Tutorial interactivo de inicio"));
	if (onboardingAction) {
		connect(onboardingAction, &QAction::triggered, this, [this]() { showOnboardingDialog(); });
	}

	auto *chatOverlayAction =
		static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian: Chat Transparente (Ctrl+Shift+T)"));
	if (chatOverlayAction) {
		connect(chatOverlayAction, &QAction::triggered, this, [this]() { toggleTransparentChat(); });
	}

	auto *screenDrawAction =
		static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian: Screen Draw en pantalla"));
	if (screenDrawAction) {
		connect(screenDrawAction, &QAction::triggered, this, [this]() {
			if (m_screenDrawDock) m_screenDrawDock->toggleFullscreenDraw();
		});
	}

	auto *openHub = static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Durian Studio Hub (Navegador)"));
	if (openHub) {
		connect(openHub, &QAction::triggered, this, [this]() { openDockInBrowser("studio"); });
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

	auto registerDock = [this](const char *id, const char *title, QWidget *widget) -> bool {
		if (obs_frontend_add_dock_by_id(id, title, widget)) {
			m_registeredDockIds.push_back(QString::fromUtf8(id));
			blog(LOG_INFO, "[durian-bridge] Registered native Qt 6 dock: %s", title);
			return true;
		}
		delete widget;
		return false;
	};

	// ── 100% NATIVE QT 6 DOCKS (0 CEF processes at startup!) ──
	m_streamManagerDock = new StreamManagerDockWidget(m_api, [this]() { toggleTransparentChat(); });
	if (!registerDock("durian_dock_dashboard", "Durian: Gestor del Stream", m_streamManagerDock)) {
		m_streamManagerDock = nullptr;
	}

	m_activityDock = new ActivityFeedDockWidget(m_api);
	if (!registerDock("durian_dock_activity", "Durian: Feed de Actividad (TW + YT)", m_activityDock)) {
		m_activityDock = nullptr;
	}

	m_quickActionsDock = new QuickActionsDockWidget(m_api, [this]() { toggleTransparentChat(); });
	if (!registerDock("durian_dock_quickactions", "Durian: Acciones Rápidas", m_quickActionsDock)) {
		m_quickActionsDock = nullptr;
	}

	m_screenDrawDock = new ScreenDrawDockWidget();
	if (!registerDock("durian_dock_screendraw", "Durian: Screen Draw", m_screenDrawDock)) {
		m_screenDrawDock = nullptr;
	}

	m_socialMediaDock = new SocialMediaDockWidget();
	if (!registerDock("durian_dock_socialmedia", "Durian: Social Media", m_socialMediaDock)) {
		m_socialMediaDock = nullptr;
	}

	m_sparkDock = new SparkDockWidget(m_engine);
	if (!registerDock("durian_dock_spark", "Durian: Spark AI (Local / BYOK)", m_sparkDock)) {
		m_sparkDock = nullptr;
	}

	m_streamDeckDock = new StreamDeckDockWidget(m_streamDeck);
	if (!registerDock("durian_dock_streamdeck", "Durian: Stream Deck", m_streamDeckDock)) {
		m_streamDeckDock = nullptr;
	}

	m_multistreamDock = new MultistreamDockWidget(m_multistream);
	if (!registerDock("durian_dock_multistream", "Durian: Multistream RTMP", m_multistreamDock)) {
		m_multistreamDock = nullptr;
	}

	m_statsDock = new StatsDockWidget(m_api);
	if (!registerDock("durian_dock_kpi", "Durian: Estadísticas", m_statsDock)) {
		m_statsDock = nullptr;
	}

	m_chatDock = new MultistreamChatDockWidget(m_api, [this]() { toggleTransparentChat(); });
	if (!registerDock("durian_dock_chat", "Durian: Chat Multistream", m_chatDock)) {
		m_chatDock = nullptr;
	}

	m_commandsDock = new CommandsDockWidget(m_api);
	if (!registerDock("durian_dock_commands", "Durian: Comandos", m_commandsDock)) {
		m_commandsDock = nullptr;
	}

	m_overlaysDock = new OverlaysDockWidget(m_engine, m_api, [this]() { openDockInBrowser("obs"); });
	if (!registerDock("durian_dock_overlays", "Durian: Game Overlays (+130)", m_overlaysDock)) {
		m_overlaysDock = nullptr;
	}

	m_giveawayDock = new GiveawayDockWidget(m_api);
	if (!registerDock("durian_dock_giveaway", "Durian: Sorteos", m_giveawayDock)) {
		m_giveawayDock = nullptr;
	}

	m_predictionDock = new PredictionDockWidget(m_api);
	if (!registerDock("durian_dock_prediction", "Durian: Predicciones", m_predictionDock)) {
		m_predictionDock = nullptr;
	}

	const bool isLite = QString::fromUtf8(kEdition).compare("lite", Qt::CaseInsensitive) == 0;
	if (!isLite) {
		m_vibeDock = new VibeDockWidget(m_vibeTap, [this]() { openDockInBrowser("vibedaemon"); });
		if (!registerDock("durian_dock_vibe", "Durian: Vibe Daemons", m_vibeDock)) {
			m_vibeDock = nullptr;
		}
	}

	ConfigDockWidget::Callbacks cfgCbs;
	cfgCbs.onToggleTransparentChat = [this]() { toggleTransparentChat(); };
	cfgCbs.onImportObs = []() { ObsImporter::runInteractiveImport(); };
	cfgCbs.onShowOnboarding = [this]() { showOnboardingDialog(); };
	cfgCbs.onCheckUpdates = [this]() { checkUpdates(true); };
	cfgCbs.onReloadWebDocks = [this]() {
		if (m_overlaysDock) m_overlaysDock->scanLocalOverlays();
	};
	cfgCbs.onOpenHub = [this]() { openDockInBrowser("studio"); };
	cfgCbs.onOpenWebConfig = [this]() { openDockInBrowser("config"); };
	m_configDock = new ConfigDockWidget(m_engine, m_api, std::move(cfgCbs));
	if (!registerDock("durian_dock_config", "Durian: Configuración", m_configDock)) {
		m_configDock = nullptr;
	}

	// Pre-create hidden TransparentChatWindow so it buffers live Twitch & YouTube SSE messages immediately
	if (!m_transparentChat) {
		m_transparentChat = new TransparentChatWindow(m_api);
	}

	// Register customizable OBS frontend hotkeys (Ajustes -> Atajos)
	if (m_hotkeyToggleChat == OBS_INVALID_HOTKEY_ID) {
		m_hotkeyToggleChat = obs_hotkey_register_frontend(
			"durian_transparent_chat_toggle", "Durian: Mostrar / Ocultar Chat Transparente",
			&DockManager::onToggleChatHotkey, this);
		m_hotkeyClickThrough = obs_hotkey_register_frontend(
			"durian_transparent_chat_clickthrough", "Durian: Modo Juego Click-Through del Chat",
			&DockManager::onClickThroughHotkey, this);
		m_hotkeyToggleScreenDraw = obs_hotkey_register_frontend(
			"durian_screen_draw_toggle", "Durian: Activar / Salir Screen Draw en pantalla",
			&DockManager::onToggleScreenDrawHotkey, this);
		m_hotkeyClearScreenDraw = obs_hotkey_register_frontend(
			"durian_screen_draw_clear", "Durian: Limpiar trazos de Screen Draw",
			&DockManager::onClearScreenDrawHotkey, this);
		obs_frontend_add_save_callback(&DockManager::onSaveHotkeys, this);
	}

	// Silent background GitHub update check 5s after startup
	QTimer::singleShot(5000, this, [this]() { checkUpdates(false); });

	// Show interactive onboarding tutorial on first launch (unless user checked "Don't show again")
	if (OnboardingDialog::shouldShowOnStartup()) {
		QTimer::singleShot(1400, this, [this]() { showOnboardingDialog(); });
	}
}

void DockManager::onToggleChatHotkey(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (!pressed || !data) return;
	auto *self = static_cast<DockManager *>(data);
	QMetaObject::invokeMethod(self, [self]() { self->toggleTransparentChat(); }, Qt::QueuedConnection);
}

void DockManager::onClickThroughHotkey(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (!pressed || !data) return;
	auto *self = static_cast<DockManager *>(data);
	QMetaObject::invokeMethod(
		self,
		[self]() {
			if (self->m_transparentChat && self->m_transparentChat->isVisible()) {
				self->m_transparentChat->toggleClickThrough();
			}
		},
		Qt::QueuedConnection);
}

void DockManager::onToggleScreenDrawHotkey(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (!pressed || !data) return;
	auto *self = static_cast<DockManager *>(data);
	QMetaObject::invokeMethod(
		self,
		[self]() {
			if (self->m_screenDrawDock) {
				self->m_screenDrawDock->toggleFullscreenDraw();
			}
		},
		Qt::QueuedConnection);
}

void DockManager::onClearScreenDrawHotkey(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (!pressed || !data) return;
	auto *self = static_cast<DockManager *>(data);
	QMetaObject::invokeMethod(
		self,
		[self]() {
			if (self->m_screenDrawDock) {
				self->m_screenDrawDock->clearCanvas();
			}
		},
		Qt::QueuedConnection);
}

void DockManager::onSaveHotkeys(obs_data_t *saveData, bool saving, void *data)
{
	auto *self = static_cast<DockManager *>(data);
	if (!self || !saveData) return;

	if (saving) {
		if (self->m_hotkeyToggleChat != OBS_INVALID_HOTKEY_ID) {
			obs_data_array_t *arr = obs_hotkey_save(self->m_hotkeyToggleChat);
			obs_data_set_array(saveData, "durian_hotkey_toggle_chat", arr);
			obs_data_array_release(arr);
		}
		if (self->m_hotkeyClickThrough != OBS_INVALID_HOTKEY_ID) {
			obs_data_array_t *arr = obs_hotkey_save(self->m_hotkeyClickThrough);
			obs_data_set_array(saveData, "durian_hotkey_clickthrough_chat", arr);
			obs_data_array_release(arr);
		}
		if (self->m_hotkeyToggleScreenDraw != OBS_INVALID_HOTKEY_ID) {
			obs_data_array_t *arr = obs_hotkey_save(self->m_hotkeyToggleScreenDraw);
			obs_data_set_array(saveData, "durian_hotkey_toggle_screendraw", arr);
			obs_data_array_release(arr);
		}
		if (self->m_hotkeyClearScreenDraw != OBS_INVALID_HOTKEY_ID) {
			obs_data_array_t *arr = obs_hotkey_save(self->m_hotkeyClearScreenDraw);
			obs_data_set_array(saveData, "durian_hotkey_clear_screendraw", arr);
			obs_data_array_release(arr);
		}
	} else {
		if (self->m_hotkeyToggleChat != OBS_INVALID_HOTKEY_ID) {
			obs_data_array_t *arr = obs_data_get_array(saveData, "durian_hotkey_toggle_chat");
			obs_hotkey_load(self->m_hotkeyToggleChat, arr);
			obs_data_array_release(arr);
		}
		if (self->m_hotkeyClickThrough != OBS_INVALID_HOTKEY_ID) {
			obs_data_array_t *arr = obs_data_get_array(saveData, "durian_hotkey_clickthrough_chat");
			obs_hotkey_load(self->m_hotkeyClickThrough, arr);
			obs_data_array_release(arr);
		}
		if (self->m_hotkeyToggleScreenDraw != OBS_INVALID_HOTKEY_ID) {
			obs_data_array_t *arr = obs_data_get_array(saveData, "durian_hotkey_toggle_screendraw");
			obs_hotkey_load(self->m_hotkeyToggleScreenDraw, arr);
			obs_data_array_release(arr);
		}
		if (self->m_hotkeyClearScreenDraw != OBS_INVALID_HOTKEY_ID) {
			obs_data_array_t *arr = obs_data_get_array(saveData, "durian_hotkey_clear_screendraw");
			obs_hotkey_load(self->m_hotkeyClearScreenDraw, arr);
			obs_data_array_release(arr);
		}
	}
}

void DockManager::shutdownDocks()
{
	obs_frontend_remove_save_callback(&DockManager::onSaveHotkeys, this);
	if (m_hotkeyToggleChat != OBS_INVALID_HOTKEY_ID) {
		obs_hotkey_unregister(m_hotkeyToggleChat);
		m_hotkeyToggleChat = OBS_INVALID_HOTKEY_ID;
	}
	if (m_hotkeyClickThrough != OBS_INVALID_HOTKEY_ID) {
		obs_hotkey_unregister(m_hotkeyClickThrough);
		m_hotkeyClickThrough = OBS_INVALID_HOTKEY_ID;
	}
	if (m_hotkeyToggleScreenDraw != OBS_INVALID_HOTKEY_ID) {
		obs_hotkey_unregister(m_hotkeyToggleScreenDraw);
		m_hotkeyToggleScreenDraw = OBS_INVALID_HOTKEY_ID;
	}
	if (m_hotkeyClearScreenDraw != OBS_INVALID_HOTKEY_ID) {
		obs_hotkey_unregister(m_hotkeyClearScreenDraw);
		m_hotkeyClearScreenDraw = OBS_INVALID_HOTKEY_ID;
	}

	if (m_onboardingDialog) {
		m_onboardingDialog->close();
		m_onboardingDialog = nullptr;
	}

	if (m_transparentChat) {
		m_transparentChat->closeChat();
		delete m_transparentChat;
		m_transparentChat = nullptr;
	}

	// Dock widgets are owned/freed by obs_frontend_remove_dock
	m_activityDock = nullptr;
	m_chatDock = nullptr;
	m_commandsDock = nullptr;
	m_configDock = nullptr;
	m_giveawayDock = nullptr;
	m_predictionDock = nullptr;
	m_overlaysDock = nullptr;
	m_vibeDock = nullptr;
	m_streamManagerDock = nullptr;
	m_statsDock = nullptr;
	m_quickActionsDock = nullptr;
	m_screenDrawDock = nullptr;
	m_socialMediaDock = nullptr;
	m_sparkDock = nullptr;
	m_streamDeckDock = nullptr;
	m_multistreamDock = nullptr;

	for (const QString &id : m_registeredDockIds) {
		obs_frontend_remove_dock(id.toUtf8().constData());
	}
	m_registeredDockIds.clear();
}

void DockManager::toggleTransparentChat()
{
	if (!m_transparentChat) {
		m_transparentChat = new TransparentChatWindow(m_api);
	}
	m_transparentChat->toggleChat();
}

void DockManager::setTransparentChatOpen(bool open)
{
	if (!m_transparentChat) {
		m_transparentChat = new TransparentChatWindow(m_api);
	}
	if (open) {
		m_transparentChat->openChat();
	} else {
		m_transparentChat->closeChat();
	}
}

void DockManager::toggleScreenDraw()
{
	if (m_screenDrawDock) {
		m_screenDrawDock->toggleFullscreenDraw();
	}
}

void DockManager::clearScreenDraw()
{
	if (m_screenDrawDock) {
		m_screenDrawDock->clearCanvas();
	}
}

void DockManager::revealDock(const QString &dockId)
{
	QWidget *target = nullptr;
	if (dockId == "durian_dock_dashboard") target = m_streamManagerDock;
	else if (dockId == "durian_dock_chat") target = m_chatDock;
	else if (dockId == "durian_dock_activity") target = m_activityDock;
	else if (dockId == "durian_dock_quickactions") target = m_quickActionsDock;
	else if (dockId == "durian_dock_screendraw") target = m_screenDrawDock;
	else if (dockId == "durian_dock_socialmedia") target = m_socialMediaDock;
	else if (dockId == "durian_dock_spark") target = m_sparkDock;
	else if (dockId == "durian_dock_streamdeck") target = m_streamDeckDock;
	else if (dockId == "durian_dock_commands") target = m_commandsDock;
	else if (dockId == "durian_dock_multistream") target = m_multistreamDock;
	else if (dockId == "durian_dock_overlays") target = m_overlaysDock;
	else if (dockId == "durian_dock_giveaway") target = m_giveawayDock;
	else if (dockId == "durian_dock_prediction") target = m_predictionDock;
	else if (dockId == "durian_dock_kpi") target = m_statsDock;
	else if (dockId == "durian_dock_vibe") target = m_vibeDock;
	else if (dockId == "durian_dock_config") target = m_configDock;

	if (!target) return;
	QWidget *w = target;
	while (w && !qobject_cast<QDockWidget *>(w)) {
		w = w->parentWidget();
	}
	if (auto *dock = qobject_cast<QDockWidget *>(w)) {
		dock->show();
		dock->raise();
		if (target == m_configDock && m_configDock) {
			m_configDock->refreshStatus();
		}
	}
}

void DockManager::showOnboardingDialog()
{
	if (m_onboardingDialog) {
		m_onboardingDialog->show();
		m_onboardingDialog->raise();
		m_onboardingDialog->activateWindow();
		return;
	}

	auto *mainWin = static_cast<QWidget *>(obs_frontend_get_main_window());
	OnboardingDialog::Callbacks cbs;
	cbs.onImportObs = []() { ObsImporter::runInteractiveImport(); };
	cbs.onOpenConfig = [this]() { revealDock(QStringLiteral("durian_dock_config")); };
	cbs.onToggleTransparentChat = [this]() { toggleTransparentChat(); };
	cbs.onOpenHub = [this]() { openDockInBrowser("studio"); };
	cbs.onRevealDock = [this](const QString &dockId) { revealDock(dockId); };

	auto *dlg = new OnboardingDialog(m_engine, m_api, std::move(cbs), mainWin);
	dlg->setAttribute(Qt::WA_DeleteOnClose, true);
	m_onboardingDialog = dlg;
	dlg->show();
	dlg->raise();
	dlg->activateWindow();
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
