/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Configuration & Accounts Dock
    Twitch + YouTube OAuth status, Studio tools & Local Engine diagnostics
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "config-dock.hpp"
#include "durian-api-client.hpp"
#include "durian-config.hpp"
#include "durian-ui-kit.hpp"
#include "engine-manager.hpp"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QNetworkReply>
#include <QScrollArea>
#include <QStandardPaths>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

namespace durian {

namespace {

void setBadgeState(QLabel *lbl, const QString &text, const QString &objName)
{
	if (!lbl) return;
	lbl->setText(text);
	if (lbl->objectName() != objName) {
		lbl->setObjectName(objName);
		lbl->style()->unpolish(lbl);
		lbl->style()->polish(lbl);
	}
}

} // namespace

ConfigDockWidget::ConfigDockWidget(EngineManager *engine, DurianApiClient *api, Callbacks callbacks, QWidget *parent)
	: QWidget(parent),
	  m_engine(engine),
	  m_api(api),
	  m_callbacks(std::move(callbacks))
{
	setProperty("durianRoot", true);
	setMinimumSize(270, 300);

	setStyleSheet(
		ui::consoleBaseStyleSheet() +
		"QPushButton#btnTwitch { background: #2D1E52; border: 1px solid #7B4CE2; color: #FFFFFF; font-weight: 700; }"
		"QPushButton#btnTwitch:hover { background: #3B286B; }"
		"QPushButton#btnYouTube { background: #3A1619; border: 1px solid #E5484D; color: #FFFFFF; font-weight: 700; }"
		"QPushButton#btnYouTube:hover { background: #4F1D21; }");

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// Header
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	auto *title = new QLabel("Configuración", header);
	title->setObjectName("dockTitle");
	hLay->addWidget(title);
	hLay->addStretch(1);

	auto *refreshBtn = new QPushButton("Comprobar", header);
	refreshBtn->setObjectName("btnQuiet");
	connect(refreshBtn, &QPushButton::clicked, this, [this]() {
		refreshStatus();
		flashStatus("Estado sincronizado con el motor local");
	});
	hLay->addWidget(refreshBtn);
	outer->addWidget(header);

	// Tabs
	m_tabs = new QTabWidget(this);
	m_tabs->setDocumentMode(true);
	outer->addWidget(m_tabs, 1);

	auto wrapScroll = [](QWidget *inner, QWidget *parentTab) {
		auto *scroll = new QScrollArea(parentTab);
		scroll->setWidgetResizable(true);
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		inner->setProperty("durianRoot", true);
		scroll->setWidget(inner);
		return scroll;
	};

	// ── TAB 1: CUENTAS (TWITCH + YOUTUBE) ──
	{
		auto *content = new QWidget();
		auto *lay = new QVBoxLayout(content);
		lay->setContentsMargins(10, 10, 10, 10);
		lay->setSpacing(9);

		// Twitch strip
		auto *twCard = new QFrame(content);
		twCard->setObjectName("durianStrip");
		auto *twLay = new QVBoxLayout(twCard);
		twLay->setContentsMargins(10, 9, 10, 9);
		twLay->setSpacing(6);

		auto *twTop = new QHBoxLayout();
		auto *twTitle = new QLabel("Twitch", twCard);
		twTitle->setObjectName("dockTitle");
		twTop->addWidget(twTitle);
		twTop->addStretch(1);
		m_twitchBadge = new QLabel("Desconectado", twCard);
		m_twitchBadge->setObjectName("pillIdle");
		twTop->addWidget(m_twitchBadge);
		twLay->addLayout(twTop);

		m_twitchDetail = new QLabel("Conecta tu cuenta para chat, eventos, título y estadísticas.", twCard);
		m_twitchDetail->setObjectName("mutedText");
		m_twitchDetail->setWordWrap(true);
		twLay->addWidget(m_twitchDetail);

		auto *twBtn = new QPushButton("Conectar Twitch", twCard);
		twBtn->setObjectName("btnTwitch");
		connect(twBtn, &QPushButton::clicked, this, &ConfigDockWidget::startTwitchDeviceLogin);
		twLay->addWidget(twBtn);

		m_twitchCodeLabel = new QLabel(twCard);
		m_twitchCodeLabel->setFont(ui::monoFont(10, QFont::Bold));
		m_twitchCodeLabel->setStyleSheet(
			"background: #111216; border: 1px solid #D4A72C; border-radius: 4px; "
			"padding: 5px 8px; color: #FDE68A;");
		m_twitchCodeLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
		m_twitchCodeLabel->hide();
		twLay->addWidget(m_twitchCodeLabel);
		lay->addWidget(twCard);

		// YouTube strip
		auto *ytCard = new QFrame(content);
		ytCard->setObjectName("durianStrip");
		auto *ytLay = new QVBoxLayout(ytCard);
		ytLay->setContentsMargins(10, 9, 10, 9);
		ytLay->setSpacing(6);

		auto *ytTop = new QHBoxLayout();
		auto *ytTitle = new QLabel("YouTube Live", ytCard);
		ytTitle->setObjectName("dockTitle");
		ytTop->addWidget(ytTitle);
		ytTop->addStretch(1);
		m_ytBadge = new QLabel("Desconectado", ytCard);
		m_ytBadge->setObjectName("pillIdle");
		ytTop->addWidget(m_ytBadge);
		ytLay->addLayout(ytTop);

		m_ytDetail = new QLabel("Conecta YouTube para chat multistream, Super Chats y estadísticas.", ytCard);
		m_ytDetail->setObjectName("mutedText");
		m_ytDetail->setWordWrap(true);
		ytLay->addWidget(m_ytDetail);

		auto *ytBtn = new QPushButton("Conectar YouTube", ytCard);
		ytBtn->setObjectName("btnYouTube");
		connect(ytBtn, &QPushButton::clicked, this, &ConfigDockWidget::startYouTubeConnect);
		ytLay->addWidget(ytBtn);

		auto *ytDetectRow = new QHBoxLayout();
		ytDetectRow->setSpacing(5);
		auto *ytUrlEdit = new QLineEdit(ytCard);
		ytUrlEdit->setPlaceholderText("URL o ID del directo YT (opcional si es oculto)");
		ytDetectRow->addWidget(ytUrlEdit, 1);

		auto *ytDetectBtn = new QPushButton("Detectar chat", ytCard);
		connect(ytDetectBtn, &QPushButton::clicked, this, [this, ytUrlEdit]() {
			if (!m_api || !m_api->isEngineReady()) {
				flashStatus("Motor local no disponible", true);
				return;
			}
			QJsonObject body;
			const QString v = ytUrlEdit->text().trimmed();
			if (!v.isEmpty()) body["videoIdOrUrl"] = v;
			flashStatus("Buscando chat en directo de YouTube...");
			QNetworkReply *r = m_api->postJson(QStringLiteral("/youtube/broadcast/detect"), body);
			connect(r, &QNetworkReply::finished, this, [this, r]() {
				if (r->error() == QNetworkReply::NoError) {
					const QJsonObject obj = QJsonDocument::fromJson(r->readAll()).object();
					if (obj.value("ok").toBool(false) && !obj.value("liveChatId").toString().isEmpty()) {
						flashStatus("Chat de YouTube enlazado correctamente");
					} else {
						flashStatus("No se detectó un directo activo de YouTube (pega la URL si es oculto)",
							    true);
					}
				} else {
					flashStatus("Conecta tu cuenta de YouTube primero", true);
				}
				r->deleteLater();
			});
		});
		ytDetectRow->addWidget(ytDetectBtn);
		ytLay->addLayout(ytDetectRow);
		lay->addWidget(ytCard);

		auto *webCfgBtn = new QPushButton("Abrir configuración avanzada en navegador", content);
		connect(webCfgBtn, &QPushButton::clicked, this, [this]() {
			if (m_callbacks.onOpenWebConfig) m_callbacks.onOpenWebConfig();
		});
		lay->addWidget(webCfgBtn);

		lay->addStretch(1);
		m_tabs->addTab(wrapScroll(content, m_tabs), "Cuentas");
	}

	// ── TAB 2: ESTUDIO & HERRAMIENTAS ──
	{
		auto *content = new QWidget();
		auto *lay = new QVBoxLayout(content);
		lay->setContentsMargins(10, 10, 10, 10);
		lay->setSpacing(7);

		auto addActionBtn = [&](const QString &label, std::function<void()> fn, bool primary = false) {
			auto *btn = new QPushButton(label, content);
			if (primary) btn->setObjectName("btnAccent");
			connect(btn, &QPushButton::clicked, this, [fn = std::move(fn)]() {
				if (fn) fn();
			});
			lay->addWidget(btn);
		};

		addActionBtn("Alternar chat transparente (Ctrl+Shift+T)", m_callbacks.onToggleTransparentChat, true);
		addActionBtn("Importar escenas y perfiles de OBS Studio", m_callbacks.onImportObs);
		addActionBtn("Abrir asistente de inicio rápido", m_callbacks.onShowOnboarding);
		addActionBtn("Buscar actualizaciones en GitHub", m_callbacks.onCheckUpdates);
		addActionBtn("Abrir Durian Studio Hub en navegador", m_callbacks.onOpenHub);

		auto *dataDirBtn = new QPushButton("Abrir carpeta de datos locales", content);
		connect(dataDirBtn, &QPushButton::clicked, this, [this]() {
			const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
			const QString durianDir = QDir(appDataRoot).filePath("../DurianStreamingStudio");
			QDir().mkpath(durianDir);
			QDesktopServices::openUrl(QUrl::fromLocalFile(QDir(durianDir).canonicalPath()));
		});
		lay->addWidget(dataDirBtn);

		auto *themeHint = new QLabel(
			"Tema oficial: Ajustes → Apariencia → Durian Obsidian.\n"
			"Tus claves RTMP se cifran con DPAPI en este equipo.",
			content);
		themeHint->setObjectName("mutedText");
		themeHint->setWordWrap(true);
		lay->addWidget(themeHint);

		lay->addStretch(1);
		m_tabs->addTab(wrapScroll(content, m_tabs), "Estudio");
	}

	// ── TAB 3: MOTOR & DIAGNÓSTICO ──
	{
		auto *content = new QWidget();
		auto *lay = new QVBoxLayout(content);
		lay->setContentsMargins(10, 10, 10, 10);
		lay->setSpacing(9);

		auto *engCard = new QFrame(content);
		engCard->setObjectName("durianStrip");
		auto *eLay = new QVBoxLayout(engCard);
		eLay->setContentsMargins(10, 9, 10, 9);
		eLay->setSpacing(5);

		auto *eTop = new QHBoxLayout();
		auto *eTitle = new QLabel("Motor local (durian-engine)", engCard);
		eTitle->setObjectName("dockTitle");
		eTop->addWidget(eTitle);
		eTop->addStretch(1);
		m_engineBadge = new QLabel("Iniciando", engCard);
		m_engineBadge->setObjectName("pillWarn");
		eTop->addWidget(m_engineBadge);
		eLay->addLayout(eTop);

		m_engineDetail = new QLabel("http://127.0.0.1:3000", engCard);
		m_engineDetail->setObjectName("mutedText");
		eLay->addWidget(m_engineDetail);

		auto *sseRow = new QHBoxLayout();
		auto *sseLbl = new QLabel("Stream en tiempo real (SSE)", engCard);
		sseLbl->setObjectName("mutedText");
		sseRow->addWidget(sseLbl);
		sseRow->addStretch(1);
		m_sseBadge = new QLabel("Conectando", engCard);
		m_sseBadge->setObjectName("pillIdle");
		sseRow->addWidget(m_sseBadge);
		eLay->addLayout(sseRow);

		m_bridgeDetail = new QLabel(
			QStringLiteral("Bridge nativo 127.0.0.1:%1 — %2 v%3 (%4)")
				.arg(kDefaultBridgePort)
				.arg(QString::fromUtf8(kProductName), QString::fromUtf8(kVersion), QString::fromUtf8(kEdition)),
			engCard);
		m_bridgeDetail->setObjectName("mutedText");
		m_bridgeDetail->setWordWrap(true);
		eLay->addWidget(m_bridgeDetail);

		lay->addWidget(engCard);

		auto *restartBtn = new QPushButton("Reiniciar motor local", content);
		connect(restartBtn, &QPushButton::clicked, this, [this]() {
			if (!m_engine) return;
			flashStatus("Reiniciando motor local");
			m_engine->stop();
			if (!m_engine->start()) {
				flashStatus("No se pudo iniciar durian-engine", true);
			}
			updateSystemBadges();
		});
		lay->addWidget(restartBtn);

		auto *reloadBtn = new QPushButton("Re-escanear overlays locales", content);
		connect(reloadBtn, &QPushButton::clicked, this, [this]() {
			if (m_callbacks.onReloadWebDocks) m_callbacks.onReloadWebDocks();
			flashStatus("Catálogo de overlays locales actualizado");
		});
		lay->addWidget(reloadBtn);

		lay->addStretch(1);
		m_tabs->addTab(wrapScroll(content, m_tabs), "Sistema");
	}

	// Status toast
	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->setWordWrap(true);
	m_statusLabel->hide();
	outer->addWidget(m_statusLabel);

	m_statusTimer = new QTimer(this);
	m_statusTimer->setSingleShot(true);
	connect(m_statusTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	m_twitchPollTimer = new QTimer(this);
	m_twitchPollTimer->setInterval(5000);
	connect(m_twitchPollTimer, &QTimer::timeout, this, &ConfigDockWidget::pollTwitchDeviceLogin);

	if (m_engine) {
		connect(m_engine, &EngineManager::engineReady, this, [this](uint16_t) { refreshStatus(); });
		connect(m_engine, &EngineManager::engineStopped, this, [this]() { updateSystemBadges(); });
	}
	if (m_api) {
		connect(m_api, &DurianApiClient::sseConnectionChanged, this, [this](bool) { updateSystemBadges(); });
		connect(m_api, &DurianApiClient::channelLoginResolved, this, [this](const QString &) { fetchAuthStatus(); });
	}

	refreshStatus();
}

void ConfigDockWidget::flashStatus(const QString &msg, bool isAlert)
{
	m_statusLabel->setStyleSheet(
		isAlert ? "background: #2C1518; color: #FFD8D9; border-top: 1px solid #E5484D; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;"
			: "background: #1C1D24; color: #F7E19C; border-top: 1px solid #D4A72C; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;");
	m_statusLabel->setText(msg);
	m_statusLabel->show();
	m_statusTimer->start(2800);
}

void ConfigDockWidget::openUrl(const QString &url)
{
	QDesktopServices::openUrl(QUrl(url));
}

void ConfigDockWidget::refreshStatus()
{
	updateSystemBadges();
	fetchAuthStatus();
}

void ConfigDockWidget::updateSystemBadges()
{
	const bool running = m_engine && m_engine->isRunning();
	const bool ready = m_engine && m_engine->isReady();

	if (ready) {
		setBadgeState(m_engineBadge, QStringLiteral("Listo"), QStringLiteral("pillOk"));
	} else if (running) {
		setBadgeState(m_engineBadge, QStringLiteral("Iniciando"), QStringLiteral("pillWarn"));
	} else {
		setBadgeState(m_engineBadge, QStringLiteral("Detenido"), QStringLiteral("pillIdle"));
	}

	if (m_engine) {
		m_engineDetail->setText(QStringLiteral("Endpoint local: %1").arg(m_engine->baseUrl()));
	}

	const bool sseOn = m_api && m_api->isSseConnected();
	setBadgeState(m_sseBadge, sseOn ? QStringLiteral("En vivo") : QStringLiteral("Conectando"),
		      sseOn ? QStringLiteral("pillOk") : QStringLiteral("pillWarn"));
}

void ConfigDockWidget::fetchAuthStatus()
{
	if (!m_api || !m_api->isEngineReady()) {
		return;
	}

	QNetworkReply *reply = m_api->get(QStringLiteral("/auth/status"));
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		if (reply->error() == QNetworkReply::NoError) {
			const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
			const QJsonObject user = obj.value("user").toObject();
			const QString login = user.value("login").toString();
			const QString displayName = user.value("displayName").toString(login);

			if (!login.isEmpty()) {
				setBadgeState(m_twitchBadge, QStringLiteral("Conectado"), QStringLiteral("pillOk"));
				m_twitchDetail->setText(QStringLiteral("Canal activo: %1 (@%2)").arg(displayName, login));
			} else {
				setBadgeState(m_twitchBadge, QStringLiteral("Desconectado"), QStringLiteral("pillIdle"));
				m_twitchDetail->setText("Conecta tu cuenta para chat, eventos, título y estadísticas.");
			}

			const QJsonObject yt = obj.value("youtube").toObject();
			const bool ytConnected = yt.value("connected").toBool(false) || obj.value("youtubeConnected").toBool(false);
			if (ytConnected) {
				const QString ytTitle = yt.value("channelTitle").toString("Canal conectado");
				setBadgeState(m_ytBadge, QStringLiteral("Conectado"), QStringLiteral("pillOk"));
				m_ytDetail->setText(QStringLiteral("Canal YouTube: %1").arg(ytTitle));
			}
		}
		reply->deleteLater();
	});

	QNetworkReply *ytReply = m_api->get(QStringLiteral("/youtube/status"));
	connect(ytReply, &QNetworkReply::finished, this, [this, ytReply]() {
		if (ytReply->error() == QNetworkReply::NoError) {
			const QJsonObject obj = QJsonDocument::fromJson(ytReply->readAll()).object();
			const bool connected = obj.value("authenticated").toBool(false);
			if (connected) {
				const QJsonObject u = obj.value("user").toObject();
				const QString title = u.value("displayName").toString(
					u.value("login").toString("Canal conectado"));
				setBadgeState(m_ytBadge, QStringLiteral("Conectado"), QStringLiteral("pillOk"));
				m_ytDetail->setText(QStringLiteral("Canal YouTube: %1").arg(title));
			} else {
				setBadgeState(m_ytBadge, QStringLiteral("Desconectado"), QStringLiteral("pillIdle"));
				m_ytDetail->setText("Conecta YouTube para chat multistream, Super Chats y estadísticas.");
			}
		}
		ytReply->deleteLater();
	});
}

void ConfigDockWidget::startTwitchDeviceLogin()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	flashStatus("Solicitando código de activación a Twitch...");
	QNetworkReply *reply = m_api->postJson(QStringLiteral("/auth/device"), QJsonObject{});
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		const QByteArray raw = reply->readAll();
		const auto err = reply->error();
		reply->deleteLater();

		const QJsonObject obj = QJsonDocument::fromJson(raw).object();
		const QString deviceCode = obj.value("device_code").toString();
		const QString userCode = obj.value("user_code").toString();
		const QString verifyUri = obj.value("verification_uri").toString("https://www.twitch.tv/activate");
		const int intervalSec = qMax(5, obj.value("interval").toInt(5));

		if (err != QNetworkReply::NoError || deviceCode.isEmpty() || userCode.isEmpty()) {
			flashStatus(obj.value("error").toString("Error solicitando código a Twitch"), true);
			return;
		}
		m_twitchDeviceCode = deviceCode;
		m_twitchCodeLabel->setText(QString("Código: %1 (copiado) — pégalo en Twitch").arg(userCode));
		m_twitchCodeLabel->show();
		if (QClipboard *cb = QApplication::clipboard()) {
			cb->setText(userCode);
		}
		openUrl(verifyUri);
		flashStatus(QString("Código %1 copiado. Autoriza en twitch.tv/activate").arg(userCode));
		m_twitchPollTimer->setInterval(intervalSec * 1000);
		m_twitchPollTimer->start();
	});
}

void ConfigDockWidget::pollTwitchDeviceLogin()
{
	if (!m_api || !m_api->isEngineReady() || m_twitchDeviceCode.isEmpty()) {
		m_twitchPollTimer->stop();
		return;
	}
	QJsonObject body;
	body["device_code"] = m_twitchDeviceCode;
	QNetworkReply *reply = m_api->postJson(QStringLiteral("/auth/device/poll"), body);
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
		reply->deleteLater();
		const QString status = obj.value("status").toString();
		if (status == "authenticated") {
			m_twitchPollTimer->stop();
			m_twitchDeviceCode.clear();
			m_twitchCodeLabel->hide();
			if (m_api) m_api->refreshChannelLogin();
			fetchAuthStatus();
			flashStatus("¡Twitch conectado correctamente!");
		} else if (status == "pending") {
			const QString errType = obj.value("error").toString();
			if (errType == "expired_token" || errType == "access_denied") {
				m_twitchPollTimer->stop();
				m_twitchDeviceCode.clear();
				m_twitchCodeLabel->hide();
				flashStatus("Código caducado o cancelado", true);
			}
		}
	});
}

void ConfigDockWidget::startYouTubeConnect()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	flashStatus("Iniciando conexión con YouTube...");
	QNetworkReply *reply = m_api->postJson(QStringLiteral("/auth/youtube/start"), QJsonObject{});
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		const QByteArray raw = reply->readAll();
		const auto err = reply->error();
		reply->deleteLater();
		const QJsonObject obj = QJsonDocument::fromJson(raw).object();
		const QString authUrl = obj.value("authUrl").toString();
		if (err == QNetworkReply::NoError && !authUrl.isEmpty()) {
			openUrl(authUrl);
			flashStatus("Abriendo inicio de sesión de Google / YouTube");
			return;
		}
		if (m_callbacks.onOpenWebConfig) {
			m_callbacks.onOpenWebConfig();
		} else {
			const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
			openUrl(base + "/?dock=config&host=durian");
		}
		flashStatus("Configura tu API Key o Google OAuth de YouTube en el navegador");
	});
}

} // namespace durian
