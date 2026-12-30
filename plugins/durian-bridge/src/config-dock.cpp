/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Configuration & Accounts Dock
    Native Twitch Device Code, Native YouTube Quick Connect (API Key + @Canal)
    & OAuth 2.0 (Google Cloud), Studio Tools & Local Engine Diagnostics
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
	setMinimumSize(210, 180);

	setStyleSheet(
		ui::consoleBaseStyleSheet() +
		"QPushButton#btnTwitch { background: #2D1E52; border: 1px solid #7B4CE2; color: #FFFFFF; font-weight: 700; min-height: 28px; }"
		"QPushButton#btnTwitch:hover { background: #3B286B; }"
		"QPushButton#btnYouTube { background: #3A1619; border: 1px solid #E5484D; color: #FFFFFF; font-weight: 700; min-height: 28px; }"
		"QPushButton#btnYouTube:hover { background: #4F1D21; }"
		"QPushButton#btnKick { background: #133619; border: 1px solid #53FC18; color: #FFFFFF; font-weight: 700; min-height: 28px; }"
		"QPushButton#btnKick:hover { background: #1D4F25; }"
		"QPushButton#btnBmc { background: #332A12; border: 1px solid #D4A72C; color: #FDE68A; font-weight: 700; }"
		"QPushButton#btnBmc:hover { background: #453816; }"
		"QPushButton#btnPayPal { background: #12263D; border: 1px solid #2B82D9; color: #DCEEFF; font-weight: 700; }"
		"QPushButton#btnPayPal:hover { background: #193554; }");

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// Header
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kSettings, QColor("#D4A72C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Configuración", header);
	title->setObjectName("dockTitle");
	hLay->addWidget(title);
	hLay->addStretch(1);

	auto *refreshBtn = new QPushButton("Sincronizar", header);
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

	// ── TAB 1: CUENTAS (TWITCH + YOUTUBE 100% NATIVO EN OBS) ──
	{
		auto *content = new QWidget();
		auto *lay = new QVBoxLayout(content);
		lay->setContentsMargins(10, 10, 10, 10);
		lay->setSpacing(10);

		// 1. Twitch Card
		auto *twCard = new QFrame(content);
		twCard->setObjectName("durianStrip");
		auto *twLay = new QVBoxLayout(twCard);
		twLay->setContentsMargins(10, 10, 10, 10);
		twLay->setSpacing(7);

		auto *twTop = new QHBoxLayout();
		twTop->setSpacing(6);
		auto *twIconLbl = new QLabel(twCard);
		twIconLbl->setPixmap(ui::svgIcon(ui::icons::kTwitch, QColor("#A970FF"), 16).pixmap(16, 16));
		twTop->addWidget(twIconLbl);
		auto *twTitle = new QLabel("Twitch", twCard);
		twTitle->setObjectName("dockTitle");
		twTop->addWidget(twTitle);
		twTop->addStretch(1);
		m_twitchBadge = new QLabel("Desconectado", twCard);
		m_twitchBadge->setObjectName("pillIdle");
		twTop->addWidget(m_twitchBadge);
		twLay->addLayout(twTop);

		m_twitchDetail = new QLabel("Conecta tu cuenta en 2 pasos (código automático) para chat, comandos, alertas y título.", twCard);
		m_twitchDetail->setObjectName("mutedText");
		m_twitchDetail->setWordWrap(true);
		twLay->addWidget(m_twitchDetail);

		auto *twActRow = new QHBoxLayout();
		twActRow->setSpacing(6);
		auto *twBtn = new QPushButton("Conectar Twitch", twCard);
		twBtn->setObjectName("btnTwitch");
		twBtn->setIcon(ui::svgIcon(ui::icons::kTwitch, QColor("#FFFFFF"), 15));
		connect(twBtn, &QPushButton::clicked, this, &ConfigDockWidget::startTwitchDeviceLogin);
		twActRow->addWidget(twBtn, 1);

		m_twitchLogoutBtn = new QPushButton("Desconectar", twCard);
		m_twitchLogoutBtn->setObjectName("btnQuiet");
		m_twitchLogoutBtn->hide();
		connect(m_twitchLogoutBtn, &QPushButton::clicked, this, &ConfigDockWidget::logoutTwitch);
		twActRow->addWidget(m_twitchLogoutBtn);

		auto *twCredsToggle = new QPushButton("Avanzado", twCard);
		twCredsToggle->setObjectName("btnQuiet");
		twCredsToggle->setToolTip("Opcional: usar tu propio Twitch Client ID");
		connect(twCredsToggle, &QPushButton::clicked, this, [this]() {
			if (m_twitchCredsBox) m_twitchCredsBox->setVisible(!m_twitchCredsBox->isVisible());
		});
		twActRow->addWidget(twCredsToggle);
		twLay->addLayout(twActRow);

		// Optional Advanced Twitch Override Box (hidden by default — built-in Public Client ID works out of the box)
		m_twitchCredsBox = new QFrame(twCard);
		m_twitchCredsBox->setObjectName("modCard");
		auto *twCredLay = new QVBoxLayout(m_twitchCredsBox);
		twCredLay->setContentsMargins(8, 7, 8, 7);
		twCredLay->setSpacing(5);

		auto *twCredHint = new QLabel(
			"Opcional (avanzado): Durian OBS ya incluye conexión directa sin registro. Solo rellena esto si quieres usar tu propia app de Twitch.",
			m_twitchCredsBox);
		twCredHint->setObjectName("mutedText");
		twCredHint->setWordWrap(true);
		twCredLay->addWidget(twCredHint);

		m_twitchClientIdEdit = new QLineEdit(m_twitchCredsBox);
		m_twitchClientIdEdit->setPlaceholderText("Twitch Client ID personalizado (opcional)");
		twCredLay->addWidget(m_twitchClientIdEdit);

		m_twitchClientSecretEdit = new QLineEdit(m_twitchCredsBox);
		m_twitchClientSecretEdit->setEchoMode(QLineEdit::Password);
		m_twitchClientSecretEdit->setPlaceholderText("Twitch Client Secret (opcional)");
		twCredLay->addWidget(m_twitchClientSecretEdit);

		m_twitchCredsSavedLbl = new QLabel("", m_twitchCredsBox);
		m_twitchCredsSavedLbl->setStyleSheet("color: #2EB67D; font-size: 11px; font-weight: 600;");
		m_twitchCredsSavedLbl->hide();
		twCredLay->addWidget(m_twitchCredsSavedLbl);

		auto *twCredBtns = new QHBoxLayout();
		twCredBtns->setSpacing(6);
		auto *openTwDevBtn = new QPushButton("dev.twitch.tv", m_twitchCredsBox);
		openTwDevBtn->setObjectName("btnQuiet");
		connect(openTwDevBtn, &QPushButton::clicked, this, [this]() {
			openUrl(QStringLiteral("https://dev.twitch.tv/console/apps"));
		});
		twCredBtns->addWidget(openTwDevBtn);

		auto *saveTwCredsBtn = new QPushButton("Guardar claves", m_twitchCredsBox);
		saveTwCredsBtn->setObjectName("btnAccent");
		connect(saveTwCredsBtn, &QPushButton::clicked, this, &ConfigDockWidget::saveTwitchCredentials);
		twCredBtns->addWidget(saveTwCredsBtn, 1);
		twCredLay->addLayout(twCredBtns);
		m_twitchCredsBox->hide();
		twLay->addWidget(m_twitchCredsBox);

		// Device Code Box
		m_twitchCodeBox = new QWidget(twCard);
		m_twitchCodeBox->setStyleSheet("background: #111216; border: 1px solid #D4A72C; border-radius: 5px;");
		auto *codeLay = new QVBoxLayout(m_twitchCodeBox);
		codeLay->setContentsMargins(8, 7, 8, 7);
		codeLay->setSpacing(5);

		m_twitchCodeLabel = new QLabel(m_twitchCodeBox);
		m_twitchCodeLabel->setFont(ui::monoFont(11, QFont::Bold));
		m_twitchCodeLabel->setStyleSheet("color: #FDE68A; border: none;");
		m_twitchCodeLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
		codeLay->addWidget(m_twitchCodeLabel);

		auto *codeBtns = new QHBoxLayout();
		auto *copyCodeBtn = new QPushButton("Copiar código", m_twitchCodeBox);
		copyCodeBtn->setObjectName("btnQuiet");
		connect(copyCodeBtn, &QPushButton::clicked, this, [this]() {
			if (QClipboard *cb = QApplication::clipboard()) {
				cb->setText(m_twitchCodeLabel->property("rawCode").toString());
				flashStatus("Código copiado al portapapeles");
			}
		});
		codeBtns->addWidget(copyCodeBtn);

		auto *openTwBtn = new QPushButton("Abrir twitch.tv/activate", m_twitchCodeBox);
		openTwBtn->setObjectName("btnAccent");
		connect(openTwBtn, &QPushButton::clicked, this, [this]() {
			openUrl(m_twitchVerifyUrl.isEmpty() ? QStringLiteral("https://www.twitch.tv/activate") : m_twitchVerifyUrl);
		});
		codeBtns->addWidget(openTwBtn, 1);
		codeLay->addLayout(codeBtns);
		m_twitchCodeBox->hide();
		twLay->addWidget(m_twitchCodeBox);
		lay->addWidget(twCard);

		// 2. YouTube Live Card (100% Native: Quick Connect + Full OAuth 2.0)
		auto *ytCard = new QFrame(content);
		ytCard->setObjectName("durianStrip");
		auto *ytLay = new QVBoxLayout(ytCard);
		ytLay->setContentsMargins(10, 10, 10, 10);
		ytLay->setSpacing(8);

		auto *ytTop = new QHBoxLayout();
		ytTop->setSpacing(6);
		auto *ytIconLbl = new QLabel(ytCard);
		ytIconLbl->setPixmap(ui::svgIcon(ui::icons::kYouTube, QColor("#FF3B3F"), 18).pixmap(18, 18));
		ytTop->addWidget(ytIconLbl);
		auto *ytTitle = new QLabel("YouTube Live", ytCard);
		ytTitle->setObjectName("dockTitle");
		ytTop->addWidget(ytTitle);
		ytTop->addStretch(1);
		m_ytBadge = new QLabel("Desconectado", ytCard);
		m_ytBadge->setObjectName("pillIdle");
		ytTop->addWidget(m_ytBadge);
		ytLay->addLayout(ytTop);

		m_ytDetail = new QLabel("Solo escribe tu @canal o pega el enlace de tu canal para recibir el chat en directo (sin API Key).", ytCard);
		m_ytDetail->setObjectName("mutedText");
		m_ytDetail->setWordWrap(true);
		ytLay->addWidget(m_ytDetail);

		// Simple 1-step YouTube Live Chat connection (Zero API Key!)
		auto *ytSimpleRow = new QHBoxLayout();
		ytSimpleRow->setSpacing(6);
		m_ytHandleEdit = new QLineEdit(ytCard);
		m_ytHandleEdit->setPlaceholderText("@tu_canal o enlace de YouTube");
		connect(m_ytHandleEdit, &QLineEdit::returnPressed, this, &ConfigDockWidget::quickConnectYouTube);
		ytSimpleRow->addWidget(m_ytHandleEdit, 1);
		ytLay->addLayout(ytSimpleRow);

		auto *ytBtnRow = new QHBoxLayout();
		ytBtnRow->setSpacing(6);
		auto *quickBtn = new QPushButton("Conectar YouTube", ytCard);
		quickBtn->setObjectName("btnYouTube");
		quickBtn->setIcon(ui::svgIcon(ui::icons::kYouTube, QColor("#FFFFFF"), 16));
		connect(quickBtn, &QPushButton::clicked, this, &ConfigDockWidget::quickConnectYouTube);
		ytBtnRow->addWidget(quickBtn, 1);

		m_ytLogoutBtn = new QPushButton("Desconectar", ytCard);
		m_ytLogoutBtn->setObjectName("btnQuiet");
		m_ytLogoutBtn->hide();
		connect(m_ytLogoutBtn, &QPushButton::clicked, this, &ConfigDockWidget::logoutYouTube);
		ytBtnRow->addWidget(m_ytLogoutBtn);

		auto *ytAdvToggle = new QPushButton("Avanzado", ytCard);
		ytAdvToggle->setObjectName("btnQuiet");
		ytAdvToggle->setToolTip("Opcional: API Key o Google OAuth 2.0 para editar título/categoría");
		ytBtnRow->addWidget(ytAdvToggle);
		ytLay->addLayout(ytBtnRow);

		// Collapsible Advanced YouTube Options (API Key / Google OAuth 2.0) — hidden by default
		auto *ytAdvBox = new QFrame(ytCard);
		ytAdvBox->setObjectName("modCard");
		auto *ytAdvLay = new QVBoxLayout(ytAdvBox);
		ytAdvLay->setContentsMargins(8, 7, 8, 7);
		ytAdvLay->setSpacing(6);

		auto *modeRow = new QHBoxLayout();
		modeRow->setSpacing(5);
		m_ytModeQuickBtn = new QPushButton("API Key (opcional)", ytAdvBox);
		m_ytModeQuickBtn->setCheckable(true);
		m_ytModeQuickBtn->setChecked(true);
		m_ytModeQuickBtn->setObjectName("btnAccent");
		m_ytModeOAuthBtn = new QPushButton("OAuth 2.0 (Google)", ytAdvBox);
		m_ytModeOAuthBtn->setCheckable(true);
		m_ytModeOAuthBtn->setObjectName("btnQuiet");

		auto switchYtMode = [this](int idx) {
			m_ytModeStack->setCurrentIndex(idx);
			m_ytModeQuickBtn->setChecked(idx == 0);
			m_ytModeOAuthBtn->setChecked(idx == 1);
			ui::setWidgetRole(m_ytModeQuickBtn, idx == 0 ? QStringLiteral("btnAccent") : QStringLiteral("btnQuiet"));
			ui::setWidgetRole(m_ytModeOAuthBtn, idx == 1 ? QStringLiteral("btnAccent") : QStringLiteral("btnQuiet"));
		};
		connect(m_ytModeQuickBtn, &QPushButton::clicked, this, [switchYtMode]() { switchYtMode(0); });
		connect(m_ytModeOAuthBtn, &QPushButton::clicked, this, [switchYtMode]() { switchYtMode(1); });
		modeRow->addWidget(m_ytModeQuickBtn, 1);
		modeRow->addWidget(m_ytModeOAuthBtn, 1);
		ytAdvLay->addLayout(modeRow);

		m_ytModeStack = new QStackedWidget(ytAdvBox);

		// Page 0: Optional YouTube Data API v3 Key
		{
			auto *p0 = new QWidget(m_ytModeStack);
			auto *p0Lay = new QVBoxLayout(p0);
			p0Lay->setContentsMargins(0, 2, 0, 0);
			p0Lay->setSpacing(6);

			m_ytApiKeyEdit = new QLineEdit(p0);
			m_ytApiKeyEdit->setEchoMode(QLineEdit::Password);
			m_ytApiKeyEdit->setPlaceholderText("YouTube Data API v3 Key (opcional)");
			p0Lay->addWidget(m_ytApiKeyEdit);

			m_ytApiKeySavedLbl = new QLabel("", p0);
			m_ytApiKeySavedLbl->setStyleSheet("color: #2EB67D; font-size: 11px; font-weight: 600;");
			m_ytApiKeySavedLbl->hide();
			p0Lay->addWidget(m_ytApiKeySavedLbl);
			m_ytModeStack->addWidget(p0);
		}

		// Page 1: Full Google OAuth 2.0
		{
			auto *p1 = new QWidget(m_ytModeStack);
			auto *p1Lay = new QVBoxLayout(p1);
			p1Lay->setContentsMargins(0, 2, 0, 0);
			p1Lay->setSpacing(6);

			m_ytClientIdEdit = new QLineEdit(p1);
			m_ytClientIdEdit->setPlaceholderText("Google OAuth Client ID");
			p1Lay->addWidget(m_ytClientIdEdit);

			m_ytClientSecretEdit = new QLineEdit(p1);
			m_ytClientSecretEdit->setEchoMode(QLineEdit::Password);
			m_ytClientSecretEdit->setPlaceholderText("Google OAuth Client Secret");
			p1Lay->addWidget(m_ytClientSecretEdit);

			m_ytCredsSavedLbl = new QLabel("", p1);
			m_ytCredsSavedLbl->setStyleSheet("color: #2EB67D; font-size: 11px; font-weight: 600;");
			m_ytCredsSavedLbl->hide();
			p1Lay->addWidget(m_ytCredsSavedLbl);

			const QString base =
				(m_engine ? m_engine->baseUrl() : QStringLiteral("http://localhost:3000")).replace("127.0.0.1", "localhost");
			const QString redir = base + QStringLiteral("/auth/youtube/callback");
			auto *redirRow = new QHBoxLayout();
			redirRow->setSpacing(5);
			m_ytRedirectLbl = new QLabel(QString("Redirect URI: %1").arg(redir), p1);
			m_ytRedirectLbl->setObjectName("mutedText");
			m_ytRedirectLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
			m_ytRedirectLbl->setWordWrap(true);
			redirRow->addWidget(m_ytRedirectLbl, 1);
			auto *copyYtUriBtn = new QPushButton("Copiar URI", p1);
			copyYtUriBtn->setObjectName("btnQuiet");
			connect(copyYtUriBtn, &QPushButton::clicked, this, [this]() {
				const QString b =
					(m_engine ? m_engine->baseUrl() : QStringLiteral("http://localhost:3000")).replace("127.0.0.1", "localhost");
				if (QClipboard *cb = QApplication::clipboard()) cb->setText(b + QStringLiteral("/auth/youtube/callback"));
				flashStatus("Redirect URI de YouTube copiada al portapapeles");
			});
			redirRow->addWidget(copyYtUriBtn);
			p1Lay->addLayout(redirRow);

			auto *oBtns = new QHBoxLayout();
			oBtns->setSpacing(6);
			auto *saveCredsBtn = new QPushButton("Guardar claves", p1);
			connect(saveCredsBtn, &QPushButton::clicked, this, &ConfigDockWidget::saveYouTubeOAuthCredentials);
			oBtns->addWidget(saveCredsBtn);

			auto *oauthBtn = new QPushButton("Iniciar con Google", p1);
			oauthBtn->setObjectName("btnYouTube");
			connect(oauthBtn, &QPushButton::clicked, this, &ConfigDockWidget::startYouTubeOAuth);
			oBtns->addWidget(oauthBtn, 1);
			p1Lay->addLayout(oBtns);
			m_ytModeStack->addWidget(p1);
		}
		ytAdvLay->addWidget(m_ytModeStack);
		ytAdvBox->hide();
		connect(ytAdvToggle, &QPushButton::clicked, this, [ytAdvBox]() {
			ytAdvBox->setVisible(!ytAdvBox->isVisible());
		});
		ytLay->addWidget(ytAdvBox);

		// Live chat detect row
		auto *ytDetectRow = new QHBoxLayout();
		ytDetectRow->setSpacing(5);
		auto *ytUrlEdit = new QLineEdit(ytCard);
		ytUrlEdit->setPlaceholderText("URL de directo oculto YT (opcional)");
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
						flashStatus("✓ Chat de YouTube enlazado correctamente");
					} else {
						flashStatus("No se detectó un directo activo de YouTube (pega la URL si es oculto)", true);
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

		// 3. Kick.com Card (100% Native 1-Step Connect — Zero API Key)
		auto *kickCard = new QFrame(content);
		kickCard->setObjectName("durianStrip");
		auto *kickLay = new QVBoxLayout(kickCard);
		kickLay->setContentsMargins(10, 10, 10, 10);
		kickLay->setSpacing(7);

		auto *kickTop = new QHBoxLayout();
		kickTop->setSpacing(6);
		auto *kickIconLbl = new QLabel(kickCard);
		kickIconLbl->setPixmap(ui::svgIcon(ui::icons::kKick, QColor("#53FC18"), 15).pixmap(15, 15));
		kickTop->addWidget(kickIconLbl);
		auto *kickTitle = new QLabel("Kick.com", kickCard);
		kickTitle->setObjectName("dockTitle");
		kickTop->addWidget(kickTitle);
		kickTop->addStretch(1);
		m_kickBadge = new QLabel("Desconectado", kickCard);
		m_kickBadge->setObjectName("pillIdle");
		kickTop->addWidget(m_kickBadge);
		kickLay->addLayout(kickTop);

		m_kickDetail = new QLabel("Solo escribe tu canal de Kick para integrar chat en vivo, subs, regalos, raids y espectadores en todos tus overlays.", kickCard);
		m_kickDetail->setObjectName("mutedText");
		m_kickDetail->setWordWrap(true);
		kickLay->addWidget(m_kickDetail);

		m_kickSlugEdit = new QLineEdit(kickCard);
		m_kickSlugEdit->setPlaceholderText("Tu canal de Kick (ej: jentrena o kick.com/jentrena)");
		connect(m_kickSlugEdit, &QLineEdit::returnPressed, this, &ConfigDockWidget::connectKick);
		kickLay->addWidget(m_kickSlugEdit);

		auto *kickBtnRow = new QHBoxLayout();
		kickBtnRow->setSpacing(6);
		auto *kickConnectBtn = new QPushButton("Conectar Kick", kickCard);
		kickConnectBtn->setObjectName("btnKick");
		kickConnectBtn->setIcon(ui::svgIcon(ui::icons::kKick, QColor("#53FC18"), 14));
		connect(kickConnectBtn, &QPushButton::clicked, this, &ConfigDockWidget::connectKick);
		kickBtnRow->addWidget(kickConnectBtn, 1);

		m_kickLogoutBtn = new QPushButton("Desconectar", kickCard);
		m_kickLogoutBtn->setObjectName("btnQuiet");
		m_kickLogoutBtn->hide();
		connect(m_kickLogoutBtn, &QPushButton::clicked, this, &ConfigDockWidget::logoutKick);
		kickBtnRow->addWidget(m_kickLogoutBtn);

		auto *kickAdvToggle = new QPushButton("Avanzado", kickCard);
		kickAdvToggle->setObjectName("btnQuiet");
		kickBtnRow->addWidget(kickAdvToggle);
		kickLay->addLayout(kickBtnRow);

		// 2-click Cloudflare assistant (auto-shown if Kick returns 403)
		m_kickCfBox = new QFrame(kickCard);
		m_kickCfBox->setObjectName("modCard");
		auto *cfLay = new QVBoxLayout(m_kickCfBox);
		cfLay->setContentsMargins(8, 7, 8, 7);
		cfLay->setSpacing(6);

		auto *cfHint = new QLabel(
			"Cloudflare protegió la consulta automática. Conéctalo en 2 clics (1 sola vez):\n"
			"1) Pulsa 'Abrir datos del canal' · 2) En el navegador pulsa Ctrl+A y Ctrl+C · 3) Pulsa 'Pegar y conectar'.",
			m_kickCfBox);
		cfHint->setObjectName("mutedText");
		cfHint->setWordWrap(true);
		cfLay->addWidget(cfHint);

		auto *cfBtns = new QHBoxLayout();
		cfBtns->setSpacing(6);
		auto *openKickJsonBtn = new QPushButton("1. Abrir datos del canal", m_kickCfBox);
		openKickJsonBtn->setObjectName("btnQuiet");
		connect(openKickJsonBtn, &QPushButton::clicked, this, [this]() {
			QString slug = m_kickSlugEdit ? m_kickSlugEdit->text().trimmed() : QString();
			slug.remove(QStringLiteral("https://kick.com/"), Qt::CaseInsensitive);
			slug.remove(QStringLiteral("http://kick.com/"), Qt::CaseInsensitive);
			slug.remove(QStringLiteral("@"));
			const QString url = !m_kickApiUrl.isEmpty()
						    ? m_kickApiUrl
						    : QStringLiteral("https://kick.com/api/v2/channels/%1").arg(slug.toLower());
			openUrl(url);
			flashStatus("En el navegador pulsa Ctrl+A, luego Ctrl+C, y vuelve aquí a pulsar '2. Pegar y conectar'");
		});
		cfBtns->addWidget(openKickJsonBtn);

		auto *pasteKickBtn = new QPushButton("2. Pegar y conectar", m_kickCfBox);
		pasteKickBtn->setObjectName("btnKick");
		connect(pasteKickBtn, &QPushButton::clicked, this, [this]() {
			if (!m_api || !m_api->isEngineReady()) return;
			const QString clip = QApplication::clipboard() ? QApplication::clipboard()->text().trimmed() : QString();
			if (clip.isEmpty()) {
				flashStatus("El portapapeles está vacío. Copia primero el texto de la página de Kick (Ctrl+A, Ctrl+C).", true);
				return;
			}
			QJsonObject body{{"rawChannelJson", clip}};
			if (m_kickSlugEdit && !m_kickSlugEdit->text().trimmed().isEmpty()) {
				body["channelSlug"] = m_kickSlugEdit->text().trimmed();
			}
			flashStatus("Leyendo datos de Kick desde el portapapeles...");
			QNetworkReply *r = m_api->postJson(QStringLiteral("/auth/kick/connect"), body);
			connect(r, &QNetworkReply::finished, this, [this, r]() {
				const QByteArray raw = r->readAll();
				const bool ok = (r->error() == QNetworkReply::NoError);
				r->deleteLater();
				if (ok) {
					if (m_kickCfBox) m_kickCfBox->hide();
					fetchAuthStatus();
					flashStatus("✓ ¡Kick.com conectado y guardado para siempre!");
				} else {
					const QJsonObject obj = QJsonDocument::fromJson(raw).object();
					flashStatus(obj.value("error").toString("No se pudo leer el JSON de Kick"), true);
				}
			});
		});
		cfBtns->addWidget(pasteKickBtn, 1);
		cfLay->addLayout(cfBtns);
		m_kickCfBox->hide();
		kickLay->addWidget(m_kickCfBox);

		auto *kickAdvBox = new QFrame(kickCard);
		kickAdvBox->setObjectName("modCard");
		auto *kickAdvLay = new QVBoxLayout(kickAdvBox);
		kickAdvLay->setContentsMargins(8, 7, 8, 7);
		kickAdvLay->setSpacing(5);

		m_kickChatroomEdit = new QLineEdit(kickAdvBox);
		m_kickChatroomEdit->setPlaceholderText("Chatroom ID manual (opcional, solo si Cloudflare bloquea la consulta)");
		kickAdvLay->addWidget(m_kickChatroomEdit);

		auto *kickSimRow = new QHBoxLayout();
		auto *kickKeyBtn = new QPushButton("Stream Key Kick", kickAdvBox);
		kickKeyBtn->setObjectName("btnQuiet");
		connect(kickKeyBtn, &QPushButton::clicked, this, [this]() {
			openUrl(QStringLiteral("https://dashboard.kick.com/channel/stream-key"));
		});
		kickSimRow->addWidget(kickKeyBtn);

		auto *kickTestBtn = new QPushButton("Probar mensaje Kick", kickAdvBox);
		kickTestBtn->setObjectName("btnQuiet");
		connect(kickTestBtn, &QPushButton::clicked, this, [this]() {
			if (!m_api || !m_api->isEngineReady()) return;
			QNetworkReply *r = m_api->postJson(QStringLiteral("/kick/simulate-event"),
							   QJsonObject{{"type", "chat"}, {"user", "KickFan"}, {"message", "¡Probando chat de Kick en Durian OBS!"}});
			connect(r, &QNetworkReply::finished, this, [this, r]() {
				r->deleteLater();
				flashStatus("✓ Mensaje de prueba enviado desde Kick");
			});
		});
		kickSimRow->addWidget(kickTestBtn, 1);
		kickAdvLay->addLayout(kickSimRow);

		kickAdvBox->hide();
		connect(kickAdvToggle, &QPushButton::clicked, this, [kickAdvBox]() {
			kickAdvBox->setVisible(!kickAdvBox->isVisible());
		});
		kickLay->addWidget(kickAdvBox);
		lay->addWidget(kickCard);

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

		addActionBtn("Alternar chat transparente + TTS (Ctrl+Shift+T)", m_callbacks.onToggleTransparentChat, true);
		addActionBtn("Importar escenas y perfiles de OBS Studio", m_callbacks.onImportObs);
		addActionBtn("Abrir tutorial interactivo de inicio", m_callbacks.onShowOnboarding);
		addActionBtn("Buscar actualizaciones en GitHub", m_callbacks.onCheckUpdates);

		auto *dataDirBtn = new QPushButton("Abrir carpeta de datos locales", content);
		connect(dataDirBtn, &QPushButton::clicked, this, [this]() {
			const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
			const QString durianDir = QDir(appDataRoot).filePath("../DurianStreamingStudio");
			QDir().mkpath(durianDir);
			QDesktopServices::openUrl(QUrl::fromLocalFile(QDir(durianDir).canonicalPath()));
		});
		lay->addWidget(dataDirBtn);

		// Support strip (native, same as web ConfigPanel)
		auto *supCard = new QFrame(content);
		supCard->setObjectName("durianStrip");
		auto *supLay = new QVBoxLayout(supCard);
		supLay->setContentsMargins(10, 9, 10, 9);
		supLay->setSpacing(6);
		auto *supTitle = new QLabel("Apoya el desarrollo (Open-Source)", supCard);
		supTitle->setObjectName("dockTitle");
		supLay->addWidget(supTitle);
		auto *supRow = new QHBoxLayout();
		auto *bmcBtn = new QPushButton("Invítame un café", supCard);
		bmcBtn->setObjectName("btnBmc");
		connect(bmcBtn, &QPushButton::clicked, this, [this]() { openUrl("https://buymeacoffee.com/jentrena"); });
		auto *ppBtn = new QPushButton("Donar con PayPal", supCard);
		ppBtn->setObjectName("btnPayPal");
		connect(ppBtn, &QPushButton::clicked, this, [this]() { openUrl("https://paypal.me/jentrena"); });
		supRow->addWidget(bmcBtn, 1);
		supRow->addWidget(ppBtn, 1);
		supLay->addLayout(supRow);
		lay->addWidget(supCard);

		auto *themeHint = new QLabel(
			"Tema oficial: Ajustes → Apariencia → Durian Obsidian.\n"
			"Tus claves RTMP y API Keys se cifran con Windows DPAPI.",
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
		lay->setSpacing(8);

		auto *engCard = new QFrame(content);
		engCard->setObjectName("durianStrip");
		auto *eLay = new QVBoxLayout(engCard);
		eLay->setContentsMargins(10, 9, 10, 9);
		eLay->setSpacing(5);

		auto *eTop = new QHBoxLayout();
		auto *eTitle = new QLabel("Durian Engine (Local)", engCard);
		eTitle->setObjectName("dockTitle");
		eTop->addWidget(eTitle);
		eTop->addStretch(1);
		m_engineBadge = new QLabel("Detenido", engCard);
		m_engineBadge->setObjectName("pillIdle");
		eTop->addWidget(m_engineBadge);
		eLay->addLayout(eTop);

		m_engineDetail = new QLabel("Endpoint local: http://127.0.0.1:3000", engCard);
		m_engineDetail->setObjectName("mutedText");
		eLay->addWidget(m_engineDetail);

		auto *sTop = new QHBoxLayout();
		auto *sLbl = new QLabel("Stream de eventos SSE", engCard);
		sLbl->setObjectName("mutedText");
		sTop->addWidget(sLbl);
		sTop->addStretch(1);
		m_sseBadge = new QLabel("Conectando", engCard);
		m_sseBadge->setObjectName("pillWarn");
		sTop->addWidget(m_sseBadge);
		eLay->addLayout(sTop);

		m_bridgeDetail = new QLabel(
			QString("Puente nativo libobs: http://127.0.0.1:%1 · v%2").arg(kDefaultBridgePort).arg(kVersion), engCard);
		m_bridgeDetail->setObjectName("mutedText");
		eLay->addWidget(m_bridgeDetail);
		lay->addWidget(engCard);

		auto *restartBtn = new QPushButton("Reiniciar motor local", content);
		connect(restartBtn, &QPushButton::clicked, this, [this]() {
			if (!m_engine) return;
			flashStatus("Reiniciando motor local...");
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
	m_statusTimer->start(3200);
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

	if (ready) setBadgeState(m_engineBadge, QStringLiteral("Listo"), QStringLiteral("pillOk"));
	else if (running) setBadgeState(m_engineBadge, QStringLiteral("Iniciando"), QStringLiteral("pillWarn"));
	else setBadgeState(m_engineBadge, QStringLiteral("Detenido"), QStringLiteral("pillIdle"));

	if (m_engine) {
		m_engineDetail->setText(QStringLiteral("Endpoint local: %1").arg(m_engine->baseUrl()));
		if (m_ytRedirectLbl) {
			const QString localBase = QString(m_engine->baseUrl()).replace("127.0.0.1", "localhost");
			m_ytRedirectLbl->setText(QStringLiteral("Redirect URI: %1/auth/youtube/callback").arg(localBase));
		}
	}

	const bool sseOn = m_api && m_api->isSseConnected();
	setBadgeState(m_sseBadge, sseOn ? QStringLiteral("En vivo") : QStringLiteral("Conectando"),
		      sseOn ? QStringLiteral("pillOk") : QStringLiteral("pillWarn"));
}

void ConfigDockWidget::fetchAuthStatus()
{
	if (!m_api || !m_api->isEngineReady()) return;

	QNetworkReply *reply = m_api->get(QStringLiteral("/auth/status"));
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		if (reply->error() == QNetworkReply::NoError) {
			const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
			const bool twAuth = obj.value("twitchAuthenticated").toBool(false);
			const QJsonObject user = obj.value("twitchUser").toObject();
			const QString login = user.value("login").toString();
			const QString displayName = user.value("displayName").toString(login);
			const QJsonObject twCreds = obj.value("twitchCredentials").toObject();
			const bool hasTwId = twCreds.value("hasClientId").toBool(false);

			if (m_twitchCredsSavedLbl) {
				if (hasTwId) {
					m_twitchCredsSavedLbl->setText(
						QStringLiteral("✓ Twitch Client ID activo (%1)")
							.arg(twCreds.value("clientIdPreview").toString()));
					m_twitchCredsSavedLbl->show();
				} else {
					m_twitchCredsSavedLbl->hide();
				}
			}

			if (twAuth && !login.isEmpty()) {
				setBadgeState(m_twitchBadge, QStringLiteral("Conectado"), QStringLiteral("pillOk"));
				m_twitchDetail->setText(QStringLiteral("Canal activo: %1 (@%2)").arg(displayName, login));
				m_twitchLogoutBtn->show();
			} else {
				setBadgeState(m_twitchBadge, QStringLiteral("Desconectado"), QStringLiteral("pillIdle"));
				m_twitchDetail->setText("Pulsa 'Conectar Twitch' para vincular tu canal en 2 clics (chat, comandos, alertas y título).");
				m_twitchLogoutBtn->hide();
			}
		}
		reply->deleteLater();
	});

	QNetworkReply *ytReply = m_api->get(QStringLiteral("/youtube/status"));
	connect(ytReply, &QNetworkReply::finished, this, [this, ytReply]() {
		if (ytReply->error() == QNetworkReply::NoError) {
			const QJsonObject obj = QJsonDocument::fromJson(ytReply->readAll()).object();
			const bool connected = obj.value("authenticated").toBool(false);
			const QJsonObject creds = obj.value("credentials").toObject();

			if (creds.value("hasApiKey").toBool(false)) {
				m_ytApiKeySavedLbl->setText("✓ YouTube API Key guardada en este equipo");
				m_ytApiKeySavedLbl->show();
			} else {
				m_ytApiKeySavedLbl->hide();
			}
			if (creds.value("hasClientId").toBool(false) && creds.value("hasClientSecret").toBool(false)) {
				m_ytCredsSavedLbl->setText("✓ Credenciales Google OAuth 2.0 guardadas");
				m_ytCredsSavedLbl->show();
			} else {
				m_ytCredsSavedLbl->hide();
			}

			if (connected) {
				const QJsonObject u = obj.value("user").toObject();
				const QString title = u.value("displayName").toString(u.value("login").toString("Canal conectado"));
				const QString rawMode = obj.value("authMode").toString();
				const QString mode = rawMode == "oauth" ? "OAuth 2.0" : (rawMode == "apikey" ? "API Key" : "Directo");
				setBadgeState(m_ytBadge, QStringLiteral("Conectado · %1").arg(mode), QStringLiteral("pillOk"));
				m_ytDetail->setText(QStringLiteral("Canal YouTube: %1").arg(title));
				m_ytLogoutBtn->show();
			} else {
				setBadgeState(m_ytBadge, QStringLiteral("Desconectado"), QStringLiteral("pillIdle"));
				m_ytDetail->setText("Solo escribe tu @canal o pega el enlace de tu canal para recibir el chat en directo (sin API Key).");
				m_ytLogoutBtn->hide();
			}
		}
		ytReply->deleteLater();
	});

	QNetworkReply *kickReply = m_api->get(QStringLiteral("/kick/status"));
	connect(kickReply, &QNetworkReply::finished, this, [this, kickReply]() {
		if (kickReply->error() == QNetworkReply::NoError) {
			const QJsonObject obj = QJsonDocument::fromJson(kickReply->readAll()).object();
			const bool auth = obj.value("authenticated").toBool(false);
			if (auth) {
				const QJsonObject u = obj.value("user").toObject();
				const QString name = u.value("displayName").toString(u.value("login").toString("Kick"));
				const bool wsOk = obj.value("connected").toBool(false);
				setBadgeState(m_kickBadge, wsOk ? QStringLiteral("Conectado · Live") : QStringLiteral("Conectado"),
					      QStringLiteral("pillOk"));
				m_kickDetail->setText(QStringLiteral("Canal Kick: %1 (chat y overlays activos)").arg(name));
				m_kickLogoutBtn->show();
			} else {
				setBadgeState(m_kickBadge, QStringLiteral("Desconectado"), QStringLiteral("pillIdle"));
				m_kickDetail->setText("Solo escribe tu canal de Kick para integrar chat en vivo, subs, regalos, raids y espectadores en todos tus overlays.");
				m_kickLogoutBtn->hide();
			}
		}
		kickReply->deleteLater();
	});
}

void ConfigDockWidget::saveTwitchCredentials()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	const QString cid = m_twitchClientIdEdit ? m_twitchClientIdEdit->text().trimmed() : QString();
	const QString csec = m_twitchClientSecretEdit ? m_twitchClientSecretEdit->text().trimmed() : QString();
	if (cid.isEmpty() && csec.isEmpty()) {
		flashStatus("Introduce tu Twitch Client ID", true);
		return;
	}
	QJsonObject body;
	if (!cid.isEmpty()) body["clientId"] = cid;
	if (!csec.isEmpty()) body["clientSecret"] = csec;

	QNetworkReply *r = m_api->putJson(QStringLiteral("/auth/credentials"), body);
	connect(r, &QNetworkReply::finished, this, [this, r]() {
		const bool ok = (r->error() == QNetworkReply::NoError);
		r->deleteLater();
		if (ok) {
			if (m_twitchClientSecretEdit) m_twitchClientSecretEdit->clear();
			fetchAuthStatus();
			flashStatus("✓ Claves de Twitch guardadas. Pulsa 'Conectar Twitch'.");
		} else {
			flashStatus("Error guardando claves de Twitch", true);
		}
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
		m_twitchVerifyUrl = verifyUri;
		m_twitchCodeLabel->setProperty("rawCode", userCode);
		m_twitchCodeLabel->setText(QString("Código: %1 (copiado)").arg(userCode));
		m_twitchCodeBox->show();
		if (QClipboard *cb = QApplication::clipboard()) cb->setText(userCode);
		openUrl(verifyUri);
		flashStatus(QString("Código %1 copiado. Pégalo en twitch.tv/activate").arg(userCode));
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
	QJsonObject body{{"device_code", m_twitchDeviceCode}};
	QNetworkReply *reply = m_api->postJson(QStringLiteral("/auth/device/poll"), body);
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
		reply->deleteLater();
		const QString status = obj.value("status").toString();
		if (status == "authenticated") {
			m_twitchPollTimer->stop();
			m_twitchDeviceCode.clear();
			m_twitchCodeBox->hide();
			if (m_api) m_api->refreshChannelLogin();
			fetchAuthStatus();
			flashStatus("✓ Twitch conectado correctamente");
		} else if (status == "pending") {
			const QString errType = obj.value("error").toString();
			if (errType == "expired_token" || errType == "access_denied") {
				m_twitchPollTimer->stop();
				m_twitchDeviceCode.clear();
				m_twitchCodeBox->hide();
				flashStatus("Código caducado o cancelado", true);
			}
		}
	});
}

void ConfigDockWidget::logoutTwitch()
{
	if (!m_api || !m_api->isEngineReady()) return;
	QNetworkReply *r = m_api->postJson(QStringLiteral("/auth/logout"), QJsonObject{});
	connect(r, &QNetworkReply::finished, this, [this, r]() {
		r->deleteLater();
		fetchAuthStatus();
		flashStatus("Cuenta de Twitch desconectada");
	});
}

void ConfigDockWidget::quickConnectYouTube()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	const QString handle = m_ytHandleEdit->text().trimmed();
	if (handle.isEmpty()) {
		flashStatus("Introduce tu @canal o ID de canal de YouTube", true);
		return;
	}
	QJsonObject body{{"channelHandleOrId", handle}};
	const QString key = m_ytApiKeyEdit->text().trimmed();
	if (!key.isEmpty()) body["apiKey"] = key;

	flashStatus("Conectando canal de YouTube...");
	QNetworkReply *r = m_api->postJson(QStringLiteral("/auth/youtube/quick-connect"), body);
	connect(r, &QNetworkReply::finished, this, [this, r]() {
		const QByteArray raw = r->readAll();
		const bool ok = (r->error() == QNetworkReply::NoError);
		r->deleteLater();
		if (ok) {
			m_ytApiKeyEdit->clear();
			fetchAuthStatus();
			flashStatus("✓ Canal de YouTube conectado correctamente");
		} else {
			const QJsonObject errObj = QJsonDocument::fromJson(raw).object();
			flashStatus(errObj.value("message").toString(errObj.value("error").toString("Error al conectar YouTube")),
				    true);
		}
	});
}

void ConfigDockWidget::saveYouTubeOAuthCredentials()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	QJsonObject body;
	if (!m_ytClientIdEdit->text().trimmed().isEmpty()) body["clientId"] = m_ytClientIdEdit->text().trimmed();
	if (!m_ytClientSecretEdit->text().trimmed().isEmpty()) body["clientSecret"] = m_ytClientSecretEdit->text().trimmed();
	if (body.isEmpty()) {
		flashStatus("Introduce tu Google Client ID y Client Secret", true);
		return;
	}

	QNetworkReply *r = m_api->putJson(QStringLiteral("/youtube/credentials"), body);
	connect(r, &QNetworkReply::finished, this, [this, r]() {
		const bool ok = (r->error() == QNetworkReply::NoError);
		r->deleteLater();
		if (ok) {
			m_ytClientSecretEdit->clear();
			fetchAuthStatus();
			flashStatus("✓ Credenciales Google OAuth guardadas. Pulsa 'Iniciar con Google'.");
		} else {
			flashStatus("Error guardando credenciales de Google OAuth", true);
		}
	});
}

void ConfigDockWidget::startYouTubeOAuth()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	flashStatus("Iniciando login con Google / YouTube...");
	QNetworkReply *reply = m_api->postJson(QStringLiteral("/auth/youtube/start"), QJsonObject{});
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		const QByteArray raw = reply->readAll();
		const auto err = reply->error();
		reply->deleteLater();
		const QJsonObject obj = QJsonDocument::fromJson(raw).object();
		const QString authUrl = obj.value("authUrl").toString();
		if (err == QNetworkReply::NoError && !authUrl.isEmpty()) {
			openUrl(authUrl);
			flashStatus("Abriendo inicio de sesión de Google en tu navegador");
		} else {
			flashStatus(obj.value("message").toString("Guarda primero tu Google Client ID y Client Secret arriba"),
				    true);
		}
	});
}

void ConfigDockWidget::logoutYouTube()
{
	if (!m_api || !m_api->isEngineReady()) return;
	QNetworkReply *r = m_api->postJson(QStringLiteral("/auth/youtube/logout"), QJsonObject{});
	connect(r, &QNetworkReply::finished, this, [this, r]() {
		r->deleteLater();
		fetchAuthStatus();
		flashStatus("Cuenta de YouTube desconectada");
	});
}

void ConfigDockWidget::connectKick()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	const QString slug = m_kickSlugEdit ? m_kickSlugEdit->text().trimmed() : QString();
	if (slug.isEmpty()) {
		flashStatus("Escribe tu canal de Kick (ej: jentrena)", true);
		return;
	}
	QJsonObject body{{"channelSlug", slug}};
	if (m_kickChatroomEdit && !m_kickChatroomEdit->text().trimmed().isEmpty()) {
		body["chatroomId"] = m_kickChatroomEdit->text().trimmed().toInt();
	}
	flashStatus("Conectando canal de Kick.com...");
	QNetworkReply *r = m_api->postJson(QStringLiteral("/auth/kick/connect"), body);
	connect(r, &QNetworkReply::finished, this, [this, r]() {
		const QByteArray raw = r->readAll();
		const bool ok = (r->error() == QNetworkReply::NoError);
		r->deleteLater();
		if (ok) {
			if (m_kickCfBox) m_kickCfBox->hide();
			fetchAuthStatus();
			flashStatus("✓ Canal de Kick.com conectado (chat y overlays activos)");
		} else {
			const QJsonObject obj = QJsonDocument::fromJson(raw).object();
			if (obj.value("cloudflareBlocked").toBool(false)) {
				m_kickApiUrl = obj.value("channelApiUrl").toString();
				if (m_kickCfBox) m_kickCfBox->show();
				flashStatus("Cloudflare bloqueó la consulta directa: usa los 2 botones de abajo (1 sola vez).", true);
			} else {
				flashStatus(obj.value("error").toString("No se pudo conectar con Kick.com"), true);
			}
		}
	});
}

void ConfigDockWidget::logoutKick()
{
	if (!m_api || !m_api->isEngineReady()) return;
	QNetworkReply *r = m_api->postJson(QStringLiteral("/auth/kick/logout"), QJsonObject{});
	connect(r, &QNetworkReply::finished, this, [this, r]() {
		r->deleteLater();
		fetchAuthStatus();
		flashStatus("Cuenta de Kick.com desconectada");
	});
}

} // namespace durian
