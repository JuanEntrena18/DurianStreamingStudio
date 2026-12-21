/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Adaptive Quick Actions Dock
    Stream-Deck style responsive grid (Horizontal 6x2 / 4x3 / 3x4 & Vertical 2x6)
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
#include <QSizePolicy>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

namespace durian {

namespace {

bool findFirstMicCb(void *param, obs_source_t *source)
{
	if (!source) return true;
	auto *outName = static_cast<QString *>(param);
	if (!outName->isEmpty()) return false;
	if ((obs_source_get_output_flags(source) & OBS_SOURCE_AUDIO) == 0) return true;
	const char *id = obs_source_get_id(source);
	const char *name = obs_source_get_name(source);
	if (!id || !name) return true;
	const QString qId = QString::fromUtf8(id);
	const QString qName = QString::fromUtf8(name);
	if (qId.contains("input", Qt::CaseInsensitive) || qName.contains("mic", Qt::CaseInsensitive) ||
	    qName.contains("micro", Qt::CaseInsensitive)) {
		*outName = qName;
		return false;
	}
	return true;
}

} // namespace

QuickActionsDockWidget::QuickActionsDockWidget(EngineManager *engine, std::function<void()> onToggleTransparentChat,
					       QWidget *parent)
	: QWidget(parent),
	  m_engine(engine),
	  m_onToggleTransparentChat(std::move(onToggleTransparentChat))
{
	setObjectName("qaRoot");
	setMinimumSize(240, 150);

	setStyleSheet(
		"QWidget#qaRoot { background: #0a0c14; color: #f1f5f9; font-family: 'Segoe UI', sans-serif; }"
		"QLineEdit { background: #121624; color: #f8fafc; border: 1px solid #262e47; border-radius: 7px; "
		"  padding: 6px 10px; font-size: 12px; font-weight: 600; }"
		"QLineEdit:focus { border-color: #8b5cf6; }"
		"QPushButton#applyTitle { background: #6d28d9; border: 1px solid #a78bfa; border-radius: 7px; "
		"  color: #ffffff; padding: 6px 14px; font-size: 12px; font-weight: 800; }"
		"QPushButton#applyTitle:hover { background: #7c3aed; }"
		// Large Stream-Deck style action pads
		"QPushButton#padDefault { background: #141827; color: #e2e8f0; border: 1.5px solid #27304a; "
		"  border-radius: 10px; padding: 8px 6px; font-size: 12px; font-weight: 800; min-height: 46px; }"
		"QPushButton#padDefault:hover { background: #1f263e; border-color: #8b5cf6; color: #ffffff; }"
		"QPushButton#padDefault:checked { background: #113a2d; border-color: #10b981; color: #d1fae5; }"
		"QPushButton#padAmber { background: #291e0c; color: #fde68a; border: 1.5px solid #d97706; "
		"  border-radius: 10px; padding: 8px 6px; font-size: 12px; font-weight: 800; min-height: 46px; }"
		"QPushButton#padAmber:hover { background: #3b2a10; border-color: #f59e0b; color: #ffffff; }"
		"QPushButton#padCyan { background: #0d2734; color: #a5f3fc; border: 1.5px solid #06b6d4; "
		"  border-radius: 10px; padding: 8px 6px; font-size: 12px; font-weight: 800; min-height: 46px; }"
		"QPushButton#padCyan:hover { background: #12394c; border-color: #22d3ee; color: #ffffff; }"
		"QPushButton#padPurple { background: #211542; color: #e9d5ff; border: 1.5px solid #8b5cf6; "
		"  border-radius: 10px; padding: 8px 6px; font-size: 12px; font-weight: 800; min-height: 46px; }"
		"QPushButton#padPurple:hover { background: #301f61; border-color: #a78bfa; color: #ffffff; }"
		"QPushButton#padDanger { background: #331018; color: #fecaca; border: 1.5px solid #dc2626; "
		"  border-radius: 10px; padding: 8px 6px; font-size: 12px; font-weight: 800; min-height: 46px; }"
		"QPushButton#padDanger:hover { background: #4c1522; border-color: #ef4444; color: #ffffff; }"
		"QPushButton#padActiveRed { background: #7f1d1d; color: #ffffff; border: 1.5px solid #ef4444; "
		"  border-radius: 10px; padding: 8px 6px; font-size: 12px; font-weight: 900; min-height: 46px; }");

	m_net = new QNetworkAccessManager(this);

	auto *root = new QVBoxLayout(this);
	root->setContentsMargins(10, 8, 10, 8);
	root->setSpacing(8);

	// ── 1. COMPACT TOP BAR: QUICK TITLE (TWITCH + YOUTUBE) ──
	auto *titleRow = new QHBoxLayout();
	titleRow->setSpacing(6);
	m_titleEdit = new QLineEdit(this);
	m_titleEdit->setPlaceholderText("Título rápido en directo (Twitch + YouTube)...");
	connect(m_titleEdit, &QLineEdit::returnPressed, this, &QuickActionsDockWidget::updateQuickTitle);
	titleRow->addWidget(m_titleEdit, 1);

	auto *applyTitleBtn = new QPushButton("Aplicar", this);
	applyTitleBtn->setObjectName("applyTitle");
	connect(applyTitleBtn, &QPushButton::clicked, this, &QuickActionsDockWidget::updateQuickTitle);
	titleRow->addWidget(applyTitleBtn);
	root->addLayout(titleRow);

	// ── 2. RESPONSIVE STREAM-DECK BUTTON MATRIX (12 BIG PADS) ──
	m_gridContainer = new QWidget(this);
	m_btnGrid = new QGridLayout(m_gridContainer);
	m_btnGrid->setContentsMargins(0, 0, 0, 0);
	m_btnGrid->setSpacing(7);
	root->addWidget(m_gridContainer, 1);

	auto makePad = [&](const QString &label, const QString &styleId, bool checkable = false) {
		auto *btn = new QPushButton(label, m_gridContainer);
		btn->setObjectName(styleId);
		btn->setCheckable(checkable);
		btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
		m_actionButtons.push_back(btn);
		return btn;
	};

	// Row 1 (Broadcast & Alerts)
	auto *ad30 = makePad("📺\nAnuncio 30s", "padAmber");
	connect(ad30, &QPushButton::clicked, this, [this]() { sendChatCommand("/commercial 30", "Anuncio 30s lanzado"); });

	auto *ad60 = makePad("📺\nAnuncio 60s", "padAmber");
	connect(ad60, &QPushButton::clicked, this, [this]() { sendChatCommand("/commercial 60", "Anuncio 60s lanzado"); });

	auto *marker = makePad("🚩\nMarcador", "padCyan");
	connect(marker, &QPushButton::clicked, this, [this]() { sendChatCommand("/marker Durian Studio", "Marcador guardado"); });

	auto *chatFloat = makePad("💬\nChat Flotante", "padPurple");
	connect(chatFloat, &QPushButton::clicked, this, [this]() {
		if (m_onToggleTransparentChat) m_onToggleTransparentChat();
		flashStatus("✓ Chat Transparente alternado");
	});

	m_replayBtn = makePad("⚡\nGuardar Clip", "padCyan");
	connect(m_replayBtn, &QPushButton::clicked, this, [this]() {
		if (obs_frontend_replay_buffer_active()) {
			obs_frontend_replay_buffer_save();
			flashStatus("✓ Clip guardado desde Replay Buffer");
		} else {
			obs_frontend_replay_buffer_start();
			flashStatus("✓ Replay Buffer activado");
		}
		QTimer::singleShot(300, this, &QuickActionsDockWidget::syncObsStates);
	});

	m_recBtn = makePad("●\nGrabar", "padDefault");
	connect(m_recBtn, &QPushButton::clicked, this, [this]() {
		if (obs_frontend_recording_active()) {
			obs_frontend_recording_stop();
			flashStatus("Grabación detenida");
		} else {
			obs_frontend_recording_start();
			flashStatus("✓ Grabación iniciada");
		}
		QTimer::singleShot(300, this, &QuickActionsDockWidget::syncObsStates);
	});

	// Row 2 (Chat Moderation & Audio)
	auto *emote = makePad("😄\nSolo Emotes", "padDefault", true);
	connect(emote, &QPushButton::toggled, this, [this](bool on) {
		m_emoteOnly = on;
		sendChatCommand(on ? "/emoteonly" : "/emoteonlyoff", on ? "Solo Emotes ON" : "Solo Emotes OFF");
	});

	auto *slow = makePad("🐢\nModo Lento", "padDefault", true);
	connect(slow, &QPushButton::toggled, this, [this](bool on) {
		m_slowMode = on;
		sendChatCommand(on ? "/slow 15" : "/slowoff", on ? "Modo Lento (15s) ON" : "Modo Lento OFF");
	});

	auto *followers = makePad("♥\nSeguidores", "padDefault", true);
	connect(followers, &QPushButton::toggled, this, [this](bool on) {
		m_followersOnly = on;
		sendChatCommand(on ? "/followers 10m" : "/followersoff", on ? "Solo Seguidores ON" : "Solo Seguidores OFF");
	});

	auto *subs = makePad("★\nSolo Subs", "padDefault", true);
	connect(subs, &QPushButton::toggled, this, [this](bool on) {
		m_subsOnly = on;
		sendChatCommand(on ? "/subscribers" : "/subscribersoff", on ? "Solo Subs ON" : "Solo Subs OFF");
	});

	m_micBtn = makePad("🎙\nMicrófono", "padDefault");
	connect(m_micBtn, &QPushButton::clicked, this, [this]() {
		QString micName;
		obs_enum_sources(findFirstMicCb, &micName);
		if (micName.isEmpty()) {
			flashStatus("No se encontró fuente de micrófono");
			return;
		}
		if (obs_source_t *src = obs_get_source_by_name(micName.toUtf8().constData())) {
			const bool nextMuted = !obs_source_muted(src);
			obs_source_set_muted(src, nextMuted);
			obs_source_release(src);
			flashStatus(nextMuted ? "Micrófono silenciado" : "✓ Micrófono activo");
			syncObsStates();
		}
	});

	auto *clearChat = makePad("🧹\nLimpiar Chat", "padDanger");
	connect(clearChat, &QPushButton::clicked, this, [this]() { sendChatCommand("/clear", "Chat limpiado"); });

	// Bottom toast
	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->setStyleSheet(
		"background: #171430; color: #e9d5ff; border: 1px solid #8b5cf6; border-radius: 6px; "
		"padding: 4px 8px; font-size: 11px; font-weight: 700;");
	m_statusLabel->hide();
	root->addWidget(m_statusLabel);

	m_statusClearTimer = new QTimer(this);
	m_statusClearTimer->setSingleShot(true);
	connect(m_statusClearTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	m_obsSyncTimer = new QTimer(this);
	m_obsSyncTimer->setInterval(1500);
	connect(m_obsSyncTimer, &QTimer::timeout, this, &QuickActionsDockWidget::syncObsStates);
	m_obsSyncTimer->start();

	relayoutButtons(4);
	syncObsStates();
}

void QuickActionsDockWidget::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	const int w = event->size().width();
	// Horizontal-first responsive breakpoints for 12 pads:
	// >= 760px -> 6x2 (wide broadcast bar)
	// >= 520px -> 4x3 (horizontal dock)
	// >= 360px -> 3x4 (square dock)
	// <  360px -> 2x6 (vertical dock)
	int cols = 2;
	if (w >= 760) {
		cols = 6;
	} else if (w >= 520) {
		cols = 4;
	} else if (w >= 360) {
		cols = 3;
	}
	if (cols != m_currentCols) {
		relayoutButtons(cols);
	}
}

void QuickActionsDockWidget::relayoutButtons(int columns)
{
	m_currentCols = columns;
	// Remove widgets from layout without deleting them
	while (QLayoutItem *item = m_btnGrid->takeAt(0)) {
		delete item;
	}
	for (int i = 0; i < m_actionButtons.size(); ++i) {
		m_btnGrid->addWidget(m_actionButtons[i], i / columns, i % columns);
	}
	for (int c = 0; c < 6; ++c) {
		m_btnGrid->setColumnStretch(c, c < columns ? 1 : 0);
	}
	const int rows = (m_actionButtons.size() + columns - 1) / columns;
	for (int r = 0; r < 6; ++r) {
		m_btnGrid->setRowStretch(r, r < rows ? 1 : 0);
	}
}

void QuickActionsDockWidget::syncObsStates()
{
	auto applyStyle = [](QPushButton *btn, const QString &objName, const QString &text) {
		btn->setText(text);
		if (btn->objectName() != objName) {
			btn->setObjectName(objName);
			btn->style()->unpolish(btn);
			btn->style()->polish(btn);
		}
	};

	const bool rec = obs_frontend_recording_active();
	applyStyle(m_recBtn, rec ? "padActiveRed" : "padDefault", rec ? "■\nParar REC" : "●\nGrabar");

	const bool rep = obs_frontend_replay_buffer_active();
	m_replayBtn->setText(rep ? "⚡\nGuardar Clip" : "⚡\nActivar Replay");

	QString micName;
	obs_enum_sources(findFirstMicCb, &micName);
	if (!micName.isEmpty()) {
		if (obs_source_t *src = obs_get_source_by_name(micName.toUtf8().constData())) {
			const bool muted = obs_source_muted(src);
			obs_source_release(src);
			applyStyle(m_micBtn, muted ? "padActiveRed" : "padDefault",
				   muted ? "🔇\nMic MUTE" : "🎙\nMic ON");
		}
	}
}

void QuickActionsDockWidget::flashStatus(const QString &msg)
{
	m_statusLabel->setText(msg);
	m_statusLabel->show();
	m_statusClearTimer->start(2500);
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
	if (title.isEmpty()) return;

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
	flashStatus("✓ Título actualizado en Twitch y YouTube");
}

} // namespace durian
