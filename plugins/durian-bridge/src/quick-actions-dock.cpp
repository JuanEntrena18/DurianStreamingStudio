/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Quick Actions Dock
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "quick-actions-dock.hpp"
#include "engine-manager.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScrollArea>
#include <QUrl>
#include <QVBoxLayout>

namespace durian {

QuickActionsDockWidget::QuickActionsDockWidget(EngineManager *engine, std::function<void()> onToggleTransparentChat,
					       QWidget *parent)
	: QWidget(parent),
	  m_engine(engine),
	  m_onToggleTransparentChat(std::move(onToggleTransparentChat))
{
	setMinimumSize(250, 260);
	setStyleSheet(
		"QWidget#qaRoot { background: #090814; color: #f1f5f9; }"
		"QLabel#secLbl { color: #94a3b8; font-size: 11px; font-weight: 700; }"
		"QLineEdit { background: #141226; color: #f8fafc; border: 1px solid #2e2950; border-radius: 6px; padding: 5px 8px; font-size: 12px; }"
		"QLineEdit:focus { border-color: #8b5cf6; }"
		"QPushButton { background: #151328; color: #e2e8f0; border: 1px solid #2a2648; border-radius: 7px; padding: 7px 8px; font-size: 11px; font-weight: 700; text-align: left; }"
		"QPushButton:hover { background: #211d3d; border-color: #8b5cf6; color: #ffffff; }"
		"QPushButton:checked { background: rgba(16, 185, 129, 55); border-color: #10b981; color: #d1fae5; }"
		"QPushButton#primary { background: #7c3aed; border-color: #a78bfa; color: #ffffff; text-align: center; }"
		"QPushButton#amber { background: rgba(245, 158, 11, 32); border-color: rgba(245, 158, 11, 95); color: #fde68a; }"
		"QPushButton#cyan { background: rgba(34, 211, 238, 28); border-color: rgba(34, 211, 238, 95); color: #a5f3fc; }"
		"QPushButton#purple { background: rgba(124, 58, 237, 48); border-color: rgba(139, 92, 246, 130); color: #e9d5ff; }"
		"QPushButton#danger { background: rgba(239, 68, 68, 30); border-color: rgba(239, 68, 68, 100); color: #fca5a5; text-align: center; }"
		"QPushButton#sceneActive { background: rgba(124, 58, 237, 85); border-color: #a78bfa; color: #ffffff; }");
	setObjectName("qaRoot");

	m_net = new QNetworkAccessManager(this);

	auto *outerLayout = new QVBoxLayout(this);
	outerLayout->setContentsMargins(0, 0, 0, 0);
	outerLayout->setSpacing(0);

	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);

	auto *content = new QWidget(scroll);
	content->setObjectName("qaRoot");
	auto *layout = new QVBoxLayout(content);
	layout->setContentsMargins(10, 10, 10, 10);
	layout->setSpacing(10);

	// 1. Quick Title (Twitch + YouTube)
	auto *titleLbl = new QLabel("Título rápido (Twitch + YT)", content);
	titleLbl->setObjectName("secLbl");
	layout->addWidget(titleLbl);

	auto *titleRow = new QHBoxLayout();
	titleRow->setSpacing(6);
	m_titleEdit = new QLineEdit(content);
	m_titleEdit->setPlaceholderText("Nuevo título del directo...");
	connect(m_titleEdit, &QLineEdit::returnPressed, this, &QuickActionsDockWidget::updateQuickTitle);
	titleRow->addWidget(m_titleEdit, 1);

	auto *applyTitleBtn = new QPushButton("Aplicar", content);
	applyTitleBtn->setObjectName("primary");
	connect(applyTitleBtn, &QPushButton::clicked, this, &QuickActionsDockWidget::updateQuickTitle);
	titleRow->addWidget(applyTitleBtn);
	layout->addLayout(titleRow);

	// 2. Stream & Chat Action Grid
	auto *actionsLbl = new QLabel("Emisión y Chat", content);
	actionsLbl->setObjectName("secLbl");
	layout->addWidget(actionsLbl);

	auto *grid = new QGridLayout();
	grid->setSpacing(6);

	auto makeBtn = [&](const QString &text, const QString &objName, bool checkable = false) {
		auto *btn = new QPushButton(text, content);
		if (!objName.isEmpty()) btn->setObjectName(objName);
		btn->setCheckable(checkable);
		return btn;
	};

	auto *ad30Btn = makeBtn("📺 Anuncio 30s", "amber");
	connect(ad30Btn, &QPushButton::clicked, this, [this]() { sendChatCommand("/commercial 30", "Anuncio 30s lanzado"); });
	grid->addWidget(ad30Btn, 0, 0);

	auto *ad60Btn = makeBtn("📺 Anuncio 60s", "amber");
	connect(ad60Btn, &QPushButton::clicked, this, [this]() { sendChatCommand("/commercial 60", "Anuncio 60s lanzado"); });
	grid->addWidget(ad60Btn, 0, 1);

	auto *markerBtn = makeBtn("🚩 Marcador", "cyan");
	connect(markerBtn, &QPushButton::clicked, this, [this]() { sendChatCommand("/marker Durian Studio", "Marcador guardado"); });
	grid->addWidget(markerBtn, 1, 0);

	auto *chatFloatBtn = makeBtn("💬 Chat Flotante", "purple");
	connect(chatFloatBtn, &QPushButton::clicked, this, [this]() {
		if (m_onToggleTransparentChat) m_onToggleTransparentChat();
		flashStatus("✓ Chat Transparente alternado");
	});
	grid->addWidget(chatFloatBtn, 1, 1);

	auto *emoteBtn = makeBtn("😄 Solo Emotes", "", true);
	connect(emoteBtn, &QPushButton::toggled, this, [this](bool on) {
		m_emoteOnly = on;
		sendChatCommand(on ? "/emoteonly" : "/emoteonlyoff", on ? "Solo Emotes ON" : "Solo Emotes OFF");
	});
	grid->addWidget(emoteBtn, 2, 0);

	auto *slowBtn = makeBtn("🐢 Modo Lento", "", true);
	connect(slowBtn, &QPushButton::toggled, this, [this](bool on) {
		m_slowMode = on;
		sendChatCommand(on ? "/slow 30" : "/slowoff", on ? "Modo Lento 30s ON" : "Modo Lento OFF");
	});
	grid->addWidget(slowBtn, 2, 1);

	auto *followBtn = makeBtn("♥ Solo Follows", "", true);
	connect(followBtn, &QPushButton::toggled, this, [this](bool on) {
		m_followersOnly = on;
		sendChatCommand(on ? "/followers 10m" : "/followersoff", on ? "Solo Seguidores ON" : "Solo Seguidores OFF");
	});
	grid->addWidget(followBtn, 3, 0);

	auto *subBtn = makeBtn("★ Solo Subs", "", true);
	connect(subBtn, &QPushButton::toggled, this, [this](bool on) {
		m_subsOnly = on;
		sendChatCommand(on ? "/subscribers" : "/subscribersoff", on ? "Solo Subs ON" : "Solo Subs OFF");
	});
	grid->addWidget(subBtn, 3, 1);

	auto *recBtn = makeBtn("⏺ Grabar", "cyan");
	connect(recBtn, &QPushButton::clicked, this, [this]() {
		if (obs_frontend_recording_active()) {
			obs_frontend_recording_stop();
			flashStatus("⏹ Grabación detenida");
		} else {
			obs_frontend_recording_start();
			flashStatus("⏺ Grabación iniciada");
		}
	});
	grid->addWidget(recBtn, 4, 0);

	auto *replayBtn = makeBtn("⏪ Guardar Clip", "cyan");
	connect(replayBtn, &QPushButton::clicked, this, [this]() {
		if (obs_frontend_replay_buffer_active()) {
			obs_frontend_replay_buffer_save();
			flashStatus("✓ Replay Buffer guardado");
		} else {
			flashStatus("Activa primero el Búfer de reproducción");
		}
	});
	grid->addWidget(replayBtn, 4, 1);

	layout->addLayout(grid);

	auto *clearBtn = makeBtn("🧹 Limpiar chat", "danger");
	connect(clearBtn, &QPushButton::clicked, this, [this]() { sendChatCommand("/clear", "Chat limpiado"); });
	layout->addWidget(clearBtn);

	// 3. Direct 1-Click Scenes (libobs)
	auto *scenesLbl = new QLabel("Escenas (1 clic · libobs)", content);
	scenesLbl->setObjectName("secLbl");
	layout->addWidget(scenesLbl);

	m_scenesContainer = new QWidget(content);
	m_scenesGrid = new QGridLayout(m_scenesContainer);
	m_scenesGrid->setContentsMargins(0, 0, 0, 0);
	m_scenesGrid->setSpacing(5);
	layout->addWidget(m_scenesContainer);
	layout->addStretch(1);

	scroll->setWidget(content);
	outerLayout->addWidget(scroll, 1);

	// Bottom status toast
	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->setStyleSheet(
		"background: #1a1736; color: #e9d5ff; border-top: 1px solid rgba(139,92,246,120); "
		"padding: 5px 8px; font-size: 11px; font-weight: 600;");
	m_statusLabel->hide();
	outerLayout->addWidget(m_statusLabel);

	m_statusClearTimer = new QTimer(this);
	m_statusClearTimer->setSingleShot(true);
	connect(m_statusClearTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	m_sceneRefreshTimer = new QTimer(this);
	m_sceneRefreshTimer->setInterval(3000);
	connect(m_sceneRefreshTimer, &QTimer::timeout, this, &QuickActionsDockWidget::refreshScenes);
	m_sceneRefreshTimer->start();

	refreshScenes();
}

void QuickActionsDockWidget::flashStatus(const QString &msg)
{
	m_statusLabel->setText(msg);
	m_statusLabel->show();
	m_statusClearTimer->start(2600);
}

void QuickActionsDockWidget::sendChatCommand(const QString &cmd, const QString &feedbackLabel)
{
	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	QNetworkRequest req(QUrl(QStringLiteral("%1/chat/send").arg(base)));
	req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
	if (m_engine && !m_engine->localApiToken().isEmpty()) {
		req.setRawHeader("x-local-token", m_engine->localApiToken().toUtf8());
	}

	QJsonObject body;
	body["text"] = cmd;

	QNetworkReply *reply = m_net->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
	connect(reply, &QNetworkReply::finished, this, [this, reply, feedbackLabel]() {
		if (reply->error() == QNetworkReply::NoError) {
			flashStatus("✓ " + feedbackLabel);
		} else {
			flashStatus("Conecta tu canal en Configuración primero");
		}
		reply->deleteLater();
	});
}

void QuickActionsDockWidget::updateQuickTitle()
{
	const QString title = m_titleEdit->text().trimmed();
	if (title.isEmpty()) {
		return;
	}
	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	const QByteArray payload = QJsonDocument(QJsonObject{{"title", title}}).toJson(QJsonDocument::Compact);

	auto sendPut = [&](const QString &path) {
		QNetworkRequest req(QUrl(base + path));
		req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
		if (m_engine && !m_engine->localApiToken().isEmpty()) {
			req.setRawHeader("x-local-token", m_engine->localApiToken().toUtf8());
		}
		QNetworkReply *r = m_net->put(req, payload);
		connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
	};

	sendPut("/hud/stream/info");
	sendPut("/youtube/broadcast/info");
	m_titleEdit->clear();
	flashStatus("✓ Título actualizado en Twitch / YouTube");
}

void QuickActionsDockWidget::refreshScenes()
{
	while (QLayoutItem *child = m_scenesGrid->takeAt(0)) {
		if (QWidget *w = child->widget()) {
			w->deleteLater();
		}
		delete child;
	}

	QString activeName;
	if (obs_source_t *cur = obs_frontend_get_current_scene()) {
		activeName = QString::fromUtf8(obs_source_get_name(cur));
		obs_source_release(cur);
	}

	char **names = obs_frontend_get_scene_names();
	if (!names) {
		return;
	}

	int idx = 0;
	for (char **p = names; *p != nullptr; ++p) {
		const QString sc = QString::fromUtf8(*p);
		auto *btn = new QPushButton(sc, m_scenesContainer);
		if (sc == activeName) {
			btn->setObjectName("sceneActive");
		}
		connect(btn, &QPushButton::clicked, this, [this, sc]() {
			if (obs_source_t *src = obs_get_source_by_name(sc.toUtf8().constData())) {
				obs_frontend_set_current_scene(src);
				obs_source_release(src);
				flashStatus("✓ Escena: " + sc);
				refreshScenes();
			}
		});
		m_scenesGrid->addWidget(btn, idx / 2, idx % 2);
		++idx;
	}
	bfree(names);
}

} // namespace durian
