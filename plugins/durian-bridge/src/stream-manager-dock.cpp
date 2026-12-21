/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Broadcast Control Desk
    ("Durian: Gestor del Stream" — compact audiovisual control center)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "stream-manager-dock.hpp"
#include "engine-manager.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScrollArea>
#include <QSizePolicy>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

namespace durian {

namespace {

// Find the first active audio source matching mic (input) or desktop (output)
struct AudioProbe {
	QString micName;
	QString desktopName;
};

bool probeAudioSourcesCb(void *param, obs_source_t *source)
{
	if (!source) return true;
	auto *probe = static_cast<AudioProbe *>(param);
	const uint32_t flags = obs_source_get_output_flags(source);
	if ((flags & OBS_SOURCE_AUDIO) == 0) return true;

	const char *id = obs_source_get_id(source);
	const char *name = obs_source_get_name(source);
	if (!id || !name) return true;

	const QString qId = QString::fromUtf8(id);
	const QString qName = QString::fromUtf8(name);

	if (probe->micName.isEmpty() &&
	    (qId.contains("input", Qt::CaseInsensitive) || qName.contains("mic", Qt::CaseInsensitive) ||
	     qName.contains("micro", Qt::CaseInsensitive))) {
		probe->micName = qName;
	} else if (probe->desktopName.isEmpty() &&
		   (qId.contains("output", Qt::CaseInsensitive) || qName.contains("desktop", Qt::CaseInsensitive) ||
		    qName.contains("escritorio", Qt::CaseInsensitive) || qName.contains("audio", Qt::CaseInsensitive))) {
		probe->desktopName = qName;
	}
	return true;
}

} // namespace

StreamManagerDockWidget::StreamManagerDockWidget(EngineManager *engine, std::function<void()> onToggleTransparentChat,
						 QWidget *parent)
	: QWidget(parent),
	  m_engine(engine),
	  m_onToggleTransparentChat(std::move(onToggleTransparentChat))
{
	setObjectName("bcRoot");
	setMinimumSize(255, 320);

	setStyleSheet(
		"QWidget#bcRoot { background: #0a0c14; color: #f1f5f9; font-family: 'Segoe UI', sans-serif; }"
		// Tally header bar
		"QWidget#tallyOffline { background: #121624; border: 1px solid #242b42; border-radius: 10px; }"
		"QWidget#tallyLive { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #3a0d16, stop:1 #1a1020); "
		"  border: 1px solid #ef4444; border-radius: 10px; }"
		"QLabel#pillOffline { background: #1e2438; color: #94a3b8; border-radius: 6px; padding: 4px 9px; "
		"  font-size: 11px; font-weight: 800; letter-spacing: 0.6px; }"
		"QLabel#pillLive { background: #ef4444; color: #ffffff; border-radius: 6px; padding: 4px 9px; "
		"  font-size: 11px; font-weight: 900; letter-spacing: 0.6px; }"
		"QLabel#uptimeLbl { color: #f8fafc; font-family: 'Cascadia Mono', 'Consolas', monospace; "
		"  font-size: 20px; font-weight: 800; }"
		"QLabel#badgeOff { background: #171b2b; color: #475569; border: 1px solid #232940; border-radius: 5px; "
		"  padding: 2px 6px; font-size: 10px; font-weight: 800; }"
		"QLabel#badgeRecOn { background: rgba(239,68,68,45); color: #fca5a5; border: 1px solid #ef4444; "
		"  border-radius: 5px; padding: 2px 6px; font-size: 10px; font-weight: 900; }"
		"QLabel#badgeReplayOn { background: rgba(34,211,238,38); color: #67e8f9; border: 1px solid #22d3ee; "
		"  border-radius: 5px; padding: 2px 6px; font-size: 10px; font-weight: 900; }"
		// Telemetry cards
		"QFrame#kpiCard { background: #121624; border: 1px solid #21273c; border-radius: 8px; }"
		"QLabel#kpiTitle { color: #8492a6; font-size: 10px; font-weight: 800; letter-spacing: 0.5px; }"
		"QLabel#kpiVal { color: #f8fafc; font-family: 'Cascadia Mono', 'Consolas', monospace; "
		"  font-size: 17px; font-weight: 800; }"
		"QLabel#kpiSub { color: #64748b; font-size: 10px; font-weight: 600; }"
		// Section headers
		"QLabel#secHdr { color: #94a3b8; font-size: 10px; font-weight: 800; letter-spacing: 0.8px; "
		"  padding-top: 2px; }"
		// Big broadcast buttons
		"QPushButton { background: #161b2c; color: #e2e8f0; border: 1px solid #29314a; border-radius: 9px; "
		"  padding: 10px 8px; font-size: 12px; font-weight: 800; min-height: 24px; }"
		"QPushButton:hover { background: #1f263d; border-color: #6366f1; color: #ffffff; }"
		"QPushButton:pressed { background: #111524; }"
		// Stream button (Start = emerald, Stop = tally red)
		"QPushButton#btnGoLive { background: #0f3d2e; border: 1.5px solid #10b981; color: #d1fae5; "
		"  font-size: 13px; min-height: 28px; }"
		"QPushButton#btnGoLive:hover { background: #14533e; border-color: #34d399; color: #ffffff; }"
		"QPushButton#btnStopLive { background: #7f1d1d; border: 1.5px solid #ef4444; color: #ffffff; "
		"  font-size: 13px; min-height: 28px; }"
		"QPushButton#btnStopLive:hover { background: #991b1b; border-color: #f87171; }"
		// Record button
		"QPushButton#btnRecIdle { background: #191d30; border: 1.5px solid #3b4668; color: #e2e8f0; "
		"  font-size: 13px; min-height: 28px; }"
		"QPushButton#btnRecIdle:hover { background: #232944; border-color: #f87171; color: #ffffff; }"
		"QPushButton#btnRecActive { background: #6b1525; border: 1.5px solid #f43f5e; color: #ffe4e6; "
		"  font-size: 13px; min-height: 28px; }"
		// Replay / Clip button
		"QPushButton#btnReplay { background: #0e2c3a; border: 1px solid #22d3ee; color: #cffafe; min-height: 24px; }"
		"QPushButton#btnReplay:hover { background: #144156; color: #ffffff; }"
		// Studio mode / Transition / Chat
		"QPushButton#btnStudioOn { background: #3b1f6e; border: 1.5px solid #a78bfa; color: #ffffff; }"
		"QPushButton#btnTransition { background: #2c204d; border: 1px solid #8b5cf6; color: #ede9fe; }"
		"QPushButton#btnTransition:hover { background: #3f2b70; color: #ffffff; }"
		"QPushButton#btnChat { background: #1b2440; border: 1px solid #60a5fa; color: #dbeafe; }"
		"QPushButton#btnChat:hover { background: #26345c; color: #ffffff; }"
		// Audio mute buttons
		"QPushButton#audioOn { background: #122624; border: 1px solid #10b981; color: #a7f3d0; min-height: 22px; }"
		"QPushButton#audioOn:hover { background: #173633; color: #ffffff; }"
		"QPushButton#audioMuted { background: #5c141d; border: 1.5px solid #ef4444; color: #fecaca; min-height: 22px; }"
		"QPushButton#audioMuted:hover { background: #7a1b27; color: #ffffff; }"
		// Scene buttons (Program tally)
		"QPushButton#sceneBtn { background: #141827; border: 1px solid #262e47; color: #cbd5e1; "
		"  padding: 9px 6px; font-size: 12px; font-weight: 700; min-height: 18px; }"
		"QPushButton#sceneBtn:hover { background: #1e253b; border-color: #8b5cf6; color: #ffffff; }"
		"QPushButton#sceneProgram { background: #4c1124; border: 1.5px solid #f43f5e; color: #ffffff; "
		"  padding: 9px 6px; font-size: 12px; font-weight: 900; min-height: 18px; }"
		// Metadata inputs
		"QLineEdit { background: #121624; color: #f8fafc; border: 1px solid #28304a; border-radius: 7px; "
		"  padding: 7px 9px; font-size: 12px; }"
		"QLineEdit:focus { border-color: #8b5cf6; }"
		"QPushButton#btnApply { background: #6d28d9; border: 1px solid #a78bfa; color: #ffffff; "
		"  font-size: 12px; font-weight: 800; min-height: 20px; }"
		"QPushButton#btnApply:hover { background: #7c3aed; }");

	m_net = new QNetworkAccessManager(this);

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	auto *content = new QWidget(scroll);
	content->setObjectName("bcRoot");
	auto *root = new QVBoxLayout(content);
	root->setContentsMargins(10, 10, 10, 10);
	root->setSpacing(10);

	// ── 1. TALLY HEADER (ON AIR / OFFLINE + UPTIME + REC/REPLAY BADGES) ──
	m_tallyBar = new QWidget(content);
	m_tallyBar->setObjectName("tallyOffline");
	auto *tallyLay = new QVBoxLayout(m_tallyBar);
	tallyLay->setContentsMargins(10, 9, 10, 9);
	tallyLay->setSpacing(6);

	auto *tallyTop = new QHBoxLayout();
	tallyTop->setSpacing(8);
	m_livePill = new QLabel("● EN ESPERA", m_tallyBar);
	m_livePill->setObjectName("pillOffline");
	tallyTop->addWidget(m_livePill);
	tallyTop->addStretch(1);

	m_recBadge = new QLabel("REC", m_tallyBar);
	m_recBadge->setObjectName("badgeOff");
	tallyTop->addWidget(m_recBadge);

	m_replayBadge = new QLabel("REPLAY", m_tallyBar);
	m_replayBadge->setObjectName("badgeOff");
	tallyTop->addWidget(m_replayBadge);
	tallyLay->addLayout(tallyTop);

	m_uptimeLabel = new QLabel("00:00:00", m_tallyBar);
	m_uptimeLabel->setObjectName("uptimeLbl");
	m_uptimeLabel->setAlignment(Qt::AlignCenter);
	tallyLay->addWidget(m_uptimeLabel);
	root->addWidget(m_tallyBar);

	// ── 2. TELEMETRY 2x2 GRID (CLEAR BROADCAST READOUTS) ──
	auto *kpiGrid = new QGridLayout();
	kpiGrid->setSpacing(6);

	auto makeKpiCard = [&](const QString &title, QLabel *&valOut, QLabel **subOut = nullptr) {
		auto *card = new QFrame(content);
		card->setObjectName("kpiCard");
		auto *cl = new QVBoxLayout(card);
		cl->setContentsMargins(9, 7, 9, 7);
		cl->setSpacing(1);

		auto *t = new QLabel(title, card);
		t->setObjectName("kpiTitle");
		cl->addWidget(t);

		valOut = new QLabel("—", card);
		valOut->setObjectName("kpiVal");
		cl->addWidget(valOut);

		if (subOut) {
			auto *s = new QLabel("TW + YT", card);
			s->setObjectName("kpiSub");
			cl->addWidget(s);
			*subOut = s;
		}
		return card;
	};

	kpiGrid->addWidget(makeKpiCard("ESPECTADORES", m_viewersVal, &m_viewersSub), 0, 0);
	kpiGrid->addWidget(makeKpiCard("FPS", m_fpsVal), 0, 1);
	kpiGrid->addWidget(makeKpiCard("BITRATE", m_bitrateVal), 1, 0);
	kpiGrid->addWidget(makeKpiCard("DROPPED", m_droppedVal), 1, 1);
	root->addLayout(kpiGrid);

	// ── 3. MAIN BROADCAST CONTROLS (BIG TACTILE BUTTONS) ──
	auto *ctrlLbl = new QLabel("CONTROL DE REALIZACIÓN", content);
	ctrlLbl->setObjectName("secHdr");
	root->addWidget(ctrlLbl);

	auto *ctrlGrid = new QGridLayout();
	ctrlGrid->setSpacing(7);

	m_streamBtn = new QPushButton("▶  INICIAR DIRECTO", content);
	m_streamBtn->setObjectName("btnGoLive");
	m_streamBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	connect(m_streamBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::toggleStreaming);
	ctrlGrid->addWidget(m_streamBtn, 0, 0, 1, 2);

	m_recordBtn = new QPushButton("● GRABAR", content);
	m_recordBtn->setObjectName("btnRecIdle");
	connect(m_recordBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::toggleRecording);
	ctrlGrid->addWidget(m_recordBtn, 1, 0);

	m_replayBtn = new QPushButton("⚡ GUARDAR CLIP", content);
	m_replayBtn->setObjectName("btnReplay");
	connect(m_replayBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::triggerSaveReplay);
	ctrlGrid->addWidget(m_replayBtn, 1, 1);

	m_studioModeBtn = new QPushButton("🎛 MODO ESTUDIO", content);
	connect(m_studioModeBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::toggleStudioMode);
	ctrlGrid->addWidget(m_studioModeBtn, 2, 0);

	m_transitionBtn = new QPushButton("⇄ TRANSICIÓN", content);
	m_transitionBtn->setObjectName("btnTransition");
	connect(m_transitionBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::triggerTransition);
	ctrlGrid->addWidget(m_transitionBtn, 2, 1);

	m_chatBtn = new QPushButton("💬 CHAT TRANSPARENTE (Ctrl+Shift+T)", content);
	m_chatBtn->setObjectName("btnChat");
	connect(m_chatBtn, &QPushButton::clicked, this, [this]() {
		if (m_onToggleTransparentChat) m_onToggleTransparentChat();
		flashStatus("✓ Chat Transparente alternado");
	});
	ctrlGrid->addWidget(m_chatBtn, 3, 0, 1, 2);
	root->addLayout(ctrlGrid);

	// ── 4. QUICK AUDIO MUTE (MIC + DESKTOP) ──
	auto *audioLbl = new QLabel("AUDIO RÁPIDO", content);
	audioLbl->setObjectName("secHdr");
	root->addWidget(audioLbl);

	auto *audioRow = new QHBoxLayout();
	audioRow->setSpacing(7);

	m_micBtn = new QPushButton("🎙 MIC", content);
	m_micBtn->setObjectName("audioOn");
	connect(m_micBtn, &QPushButton::clicked, this, [this]() {
		toggleAudioSourceMute(m_micSourceName, m_micBtn, "🎙 MIC ON", "🎙 MIC MUTE");
	});
	audioRow->addWidget(m_micBtn, 1);

	m_desktopBtn = new QPushButton("🔊 AUDIO", content);
	m_desktopBtn->setObjectName("audioOn");
	connect(m_desktopBtn, &QPushButton::clicked, this, [this]() {
		toggleAudioSourceMute(m_desktopSourceName, m_desktopBtn, "🔊 AUDIO ON", "🔇 AUDIO MUTE");
	});
	audioRow->addWidget(m_desktopBtn, 1);
	root->addLayout(audioRow);

	// ── 5. SCENE SWITCHER (PROGRAM TALLY GRID) ──
	auto *scenesLbl = new QLabel("ESCENAS (PROGRAMA)", content);
	scenesLbl->setObjectName("secHdr");
	root->addWidget(scenesLbl);

	m_scenesContainer = new QWidget(content);
	m_scenesGrid = new QGridLayout(m_scenesContainer);
	m_scenesGrid->setContentsMargins(0, 0, 0, 0);
	m_scenesGrid->setSpacing(6);
	root->addWidget(m_scenesContainer);

	// ── 6. STREAM INFO (TITLE + CATEGORY) ──
	auto *metaLbl = new QLabel("DATOS DEL DIRECTO (TWITCH + YT)", content);
	metaLbl->setObjectName("secHdr");
	root->addWidget(metaLbl);

	m_titleEdit = new QLineEdit(content);
	m_titleEdit->setPlaceholderText("Título del directo...");
	connect(m_titleEdit, &QLineEdit::returnPressed, this, &StreamManagerDockWidget::applyStreamMetadata);
	root->addWidget(m_titleEdit);

	m_gameEdit = new QLineEdit(content);
	m_gameEdit->setPlaceholderText("Categoría / Juego (ej. Just Chatting)...");
	connect(m_gameEdit, &QLineEdit::returnPressed, this, &StreamManagerDockWidget::applyStreamMetadata);
	root->addWidget(m_gameEdit);

	m_applyMetaBtn = new QPushButton("ACTUALIZAR TÍTULO Y CATEGORÍA", content);
	m_applyMetaBtn->setObjectName("btnApply");
	connect(m_applyMetaBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::applyStreamMetadata);
	root->addWidget(m_applyMetaBtn);

	root->addStretch(1);

	scroll->setWidget(content);
	outer->addWidget(scroll, 1);

	// Bottom status toast
	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->setWordWrap(true);
	m_statusLabel->hide();
	outer->addWidget(m_statusLabel);

	m_statusTimer = new QTimer(this);
	m_statusTimer->setSingleShot(true);
	connect(m_statusTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	// 1 Hz native OBS telemetry & button sync
	m_obsTimer = new QTimer(this);
	m_obsTimer->setInterval(1000);
	connect(m_obsTimer, &QTimer::timeout, this, &StreamManagerDockWidget::pollObsTelemetry);
	m_obsTimer->start();

	// 12 s backend HUD poll (viewers, title, category)
	m_hudTimer = new QTimer(this);
	m_hudTimer->setInterval(12000);
	connect(m_hudTimer, &QTimer::timeout, this, &StreamManagerDockWidget::pollBackendHud);
	m_hudTimer->start();

	pollObsTelemetry();
	QTimer::singleShot(1500, this, &StreamManagerDockWidget::pollBackendHud);
}

StreamManagerDockWidget::~StreamManagerDockWidget() = default;

QString StreamManagerDockWidget::formatDuration(qint64 totalSeconds) const
{
	if (totalSeconds < 0) totalSeconds = 0;
	const qint64 h = totalSeconds / 3600;
	const qint64 m = (totalSeconds % 3600) / 60;
	const qint64 s = totalSeconds % 60;
	return QStringLiteral("%1:%2:%3")
		.arg(h, 2, 10, QChar('0'))
		.arg(m, 2, 10, QChar('0'))
		.arg(s, 2, 10, QChar('0'));
}

void StreamManagerDockWidget::flashStatus(const QString &msg, bool isAlert)
{
	m_statusLabel->setStyleSheet(
		isAlert ? "background: #450a0a; color: #fecaca; border-top: 1px solid #ef4444; "
			  "padding: 6px 8px; font-size: 11px; font-weight: 700;"
			: "background: #171430; color: #e9d5ff; border-top: 1px solid #8b5cf6; "
			  "padding: 6px 8px; font-size: 11px; font-weight: 700;");
	m_statusLabel->setText(msg);
	m_statusLabel->show();
	m_statusTimer->start(2800);
}

void StreamManagerDockWidget::syncObsStateButtons()
{
	const bool streaming = obs_frontend_streaming_active();
	const bool recording = obs_frontend_recording_active();
	const bool replay = obs_frontend_replay_buffer_active();
	const bool studio = obs_frontend_preview_program_mode_active();

	// Tally header
	if (streaming != m_wasStreaming) {
		m_wasStreaming = streaming;
		if (streaming) {
			m_streamClock.restart();
			m_prevBytesSent = 0;
			m_prevBytesTimeMs = 0;
		}
	}

	const QString targetTally = streaming ? "tallyLive" : "tallyOffline";
	if (m_tallyBar->objectName() != targetTally) {
		m_tallyBar->setObjectName(targetTally);
		m_tallyBar->style()->unpolish(m_tallyBar);
		m_tallyBar->style()->polish(m_tallyBar);
	}

	m_livePill->setText(streaming ? "● EN DIRECTO" : "● EN ESPERA");
	const QString targetPill = streaming ? "pillLive" : "pillOffline";
	if (m_livePill->objectName() != targetPill) {
		m_livePill->setObjectName(targetPill);
		m_livePill->style()->unpolish(m_livePill);
		m_livePill->style()->polish(m_livePill);
	}

	m_uptimeLabel->setText(streaming ? formatDuration(m_streamClock.elapsed() / 1000) : QStringLiteral("00:00:00"));

	// REC / REPLAY badges
	auto setBadge = [](QLabel *lbl, const QString &objName) {
		if (lbl->objectName() != objName) {
			lbl->setObjectName(objName);
			lbl->style()->unpolish(lbl);
			lbl->style()->polish(lbl);
		}
	};
	setBadge(m_recBadge, recording ? "badgeRecOn" : "badgeOff");
	setBadge(m_replayBadge, replay ? "badgeReplayOn" : "badgeOff");

	// Stream button
	m_streamBtn->setText(streaming ? "■  DETENER DIRECTO" : "▶  INICIAR DIRECTO");
	const QString streamObj = streaming ? "btnStopLive" : "btnGoLive";
	if (m_streamBtn->objectName() != streamObj) {
		m_streamBtn->setObjectName(streamObj);
		m_streamBtn->style()->unpolish(m_streamBtn);
		m_streamBtn->style()->polish(m_streamBtn);
	}

	// Record button
	m_recordBtn->setText(recording ? "■ PARAR REC" : "● GRABAR");
	const QString recObj = recording ? "btnRecActive" : "btnRecIdle";
	if (m_recordBtn->objectName() != recObj) {
		m_recordBtn->setObjectName(recObj);
		m_recordBtn->style()->unpolish(m_recordBtn);
		m_recordBtn->style()->polish(m_recordBtn);
	}

	// Replay button
	m_replayBtn->setText(replay ? "⚡ GUARDAR CLIP" : "⚡ ACTIVAR REPLAY");

	// Studio mode button
	m_studioModeBtn->setText(studio ? "🎛 ESTUDIO: ON" : "🎛 MODO ESTUDIO");
	const QString studioObj = studio ? "btnStudioOn" : "";
	if (m_studioModeBtn->objectName() != studioObj) {
		m_studioModeBtn->setObjectName(studioObj);
		m_studioModeBtn->style()->unpolish(m_studioModeBtn);
		m_studioModeBtn->style()->polish(m_studioModeBtn);
	}
	m_transitionBtn->setEnabled(studio);
}

void StreamManagerDockWidget::pollObsTelemetry()
{
	syncObsStateButtons();

	// FPS
	const double fps = obs_get_active_fps();
	m_fpsVal->setText(QString::number(fps, 'f', 1));
	if (fps >= 55.0) {
		m_fpsVal->setStyleSheet("color: #34d399;");
	} else if (fps >= 29.0) {
		m_fpsVal->setStyleSheet("color: #fbbf24;");
	} else {
		m_fpsVal->setStyleSheet("color: #f87171;");
	}

	// Stream output bitrate + dropped frames
	obs_output_t *out = obs_frontend_get_streaming_output();
	if (out && obs_output_active(out)) {
		const uint64_t bytes = obs_output_get_total_bytes(out);
		const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
		if (m_prevBytesTimeMs > 0 && nowMs > m_prevBytesTimeMs && bytes >= m_prevBytesSent) {
			const double dtSec = static_cast<double>(nowMs - m_prevBytesTimeMs) / 1000.0;
			const double kbps = (static_cast<double>(bytes - m_prevBytesSent) * 8.0) / (dtSec * 1000.0);
			m_bitrateVal->setText(QStringLiteral("%1 kbps").arg(static_cast<int>(kbps)));
		} else {
			m_bitrateVal->setText("0 kbps");
		}
		m_prevBytesSent = bytes;
		m_prevBytesTimeMs = nowMs;

		const int dropped = obs_output_get_frames_dropped(out);
		const int total = obs_output_get_total_frames(out);
		const double pct = total > 0 ? (100.0 * dropped / total) : 0.0;
		m_droppedVal->setText(QStringLiteral("%1 (%2%)").arg(dropped).arg(pct, 0, 'f', 1));
		m_droppedVal->setStyleSheet(pct > 1.0 ? "color: #f87171;" : (dropped > 0 ? "color: #fbbf24;" : "color: #34d399;"));
	} else {
		m_bitrateVal->setText("—");
		m_droppedVal->setText("0 (0.0%)");
		m_droppedVal->setStyleSheet("color: #94a3b8;");
		m_prevBytesSent = 0;
		m_prevBytesTimeMs = 0;
	}
	if (out) {
		obs_output_release(out);
	}

	refreshScenes();
	refreshAudioControls();
}

void StreamManagerDockWidget::refreshScenes()
{
	QString activeName;
	if (obs_source_t *cur = obs_frontend_get_current_scene()) {
		activeName = QString::fromUtf8(obs_source_get_name(cur));
		obs_source_release(cur);
	}

	char **names = obs_frontend_get_scene_names();
	if (!names) return;

	QStringList sceneList;
	for (char **p = names; *p != nullptr; ++p) {
		sceneList.push_back(QString::fromUtf8(*p));
	}
	bfree(names);

	const QString signature = activeName + "|" + sceneList.join(";");
	if (signature == m_lastSceneSignature) {
		return;
	}
	m_lastSceneSignature = signature;

	while (QLayoutItem *child = m_scenesGrid->takeAt(0)) {
		if (QWidget *w = child->widget()) w->deleteLater();
		delete child;
	}

	int idx = 0;
	for (const QString &sc : sceneList) {
		auto *btn = new QPushButton(sc, m_scenesContainer);
		btn->setObjectName(sc == activeName ? "sceneProgram" : "sceneBtn");
		btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		connect(btn, &QPushButton::clicked, this, [this, sc]() {
			if (obs_source_t *target = obs_get_source_by_name(sc.toUtf8().constData())) {
				if (obs_frontend_preview_program_mode_active()) {
					obs_frontend_set_current_preview_scene(target);
					flashStatus("Vista previa: " + sc);
				} else {
					obs_frontend_set_current_scene(target);
					flashStatus("Programa: " + sc);
				}
				obs_source_release(target);
				m_lastSceneSignature.clear();
				refreshScenes();
			}
		});
		m_scenesGrid->addWidget(btn, idx / 2, idx % 2);
		++idx;
	}
}

void StreamManagerDockWidget::refreshAudioControls()
{
	AudioProbe probe;
	obs_enum_sources(probeAudioSourcesCb, &probe);
	m_micSourceName = probe.micName;
	m_desktopSourceName = probe.desktopName;

	auto updateAudioBtn = [](QPushButton *btn, const QString &srcName, const QString &onLbl, const QString &muteLbl) {
		if (srcName.isEmpty()) {
			btn->setEnabled(false);
			btn->setText(onLbl + " —");
			return;
		}
		btn->setEnabled(true);
		obs_source_t *src = obs_get_source_by_name(srcName.toUtf8().constData());
		if (!src) return;
		const bool muted = obs_source_muted(src);
		obs_source_release(src);

		btn->setText(muted ? muteLbl : onLbl);
		const QString obj = muted ? "audioMuted" : "audioOn";
		if (btn->objectName() != obj) {
			btn->setObjectName(obj);
			btn->style()->unpolish(btn);
			btn->style()->polish(btn);
		}
	};

	updateAudioBtn(m_micBtn, m_micSourceName, "🎙 MIC ON", "🎙 MIC MUTE");
	updateAudioBtn(m_desktopBtn, m_desktopSourceName, "🔊 AUDIO ON", "🔇 AUDIO MUTE");
}

void StreamManagerDockWidget::toggleAudioSourceMute(const QString &sourceName, QPushButton *btn,
						    const QString &activeLabel, const QString &mutedLabel)
{
	if (sourceName.isEmpty()) return;
	obs_source_t *src = obs_get_source_by_name(sourceName.toUtf8().constData());
	if (!src) return;
	const bool nextMuted = !obs_source_muted(src);
	obs_source_set_muted(src, nextMuted);
	obs_source_release(src);

	btn->setText(nextMuted ? mutedLabel : activeLabel);
	btn->setObjectName(nextMuted ? "audioMuted" : "audioOn");
	btn->style()->unpolish(btn);
	btn->style()->polish(btn);
	flashStatus(nextMuted ? ("Silenciado: " + sourceName) : ("Activado: " + sourceName), nextMuted);
}

void StreamManagerDockWidget::toggleStreaming()
{
	if (obs_frontend_streaming_active()) {
		const auto res = QMessageBox::question(
			this, "Detener directo", "¿Seguro que quieres finalizar la emisión en directo?",
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
		if (res != QMessageBox::Yes) return;
		obs_frontend_streaming_stop();
		flashStatus("Deteniendo emisión...", true);
	} else {
		obs_frontend_streaming_start();
		flashStatus("✓ Iniciando emisión en directo...");
	}
	QTimer::singleShot(350, this, &StreamManagerDockWidget::syncObsStateButtons);
}

void StreamManagerDockWidget::toggleRecording()
{
	if (obs_frontend_recording_active()) {
		obs_frontend_recording_stop();
		flashStatus("Grabación detenida");
	} else {
		obs_frontend_recording_start();
		flashStatus("✓ Grabación iniciada");
	}
	QTimer::singleShot(350, this, &StreamManagerDockWidget::syncObsStateButtons);
}

void StreamManagerDockWidget::triggerSaveReplay()
{
	if (obs_frontend_replay_buffer_active()) {
		obs_frontend_replay_buffer_save();
		flashStatus("✓ Clip guardado desde Replay Buffer");
	} else {
		obs_frontend_replay_buffer_start();
		flashStatus("✓ Replay Buffer activado");
	}
	QTimer::singleShot(350, this, &StreamManagerDockWidget::syncObsStateButtons);
}

void StreamManagerDockWidget::toggleStudioMode()
{
	const bool next = !obs_frontend_preview_program_mode_active();
	obs_frontend_set_preview_program_mode(next);
	flashStatus(next ? "Modo Estudio activado" : "Modo Estudio desactivado");
	syncObsStateButtons();
}

void StreamManagerDockWidget::triggerTransition()
{
	if (!obs_frontend_preview_program_mode_active()) {
		flashStatus("Activa Modo Estudio para usar Transición");
		return;
	}
	obs_frontend_preview_program_trigger_transition();
	flashStatus("✓ Transición ejecutada");
	QTimer::singleShot(250, this, &StreamManagerDockWidget::refreshScenes);
}

void StreamManagerDockWidget::pollBackendHud()
{
	if (!m_engine || !m_engine->isRunning()) return;
	const QString base = m_engine->baseUrl();

	auto makeReq = [&](const QString &path) {
		QNetworkRequest req(QUrl(base + path));
		if (!m_engine->localApiToken().isEmpty()) {
			req.setRawHeader("x-local-token", m_engine->localApiToken().toUtf8());
		}
		return req;
	};

	// First resolve channel login if unknown
	if (m_channelLogin.isEmpty()) {
		QNetworkReply *r = m_net->get(makeReq("/auth/status"));
		connect(r, &QNetworkReply::finished, this, [this, r]() {
			if (r->error() == QNetworkReply::NoError) {
				const QJsonObject obj = QJsonDocument::fromJson(r->readAll()).object();
				const QJsonObject user = obj.value("user").toObject();
				const QString login = user.value("login").toString();
				if (!login.isEmpty()) {
					m_channelLogin = login;
					pollBackendHud();
				}
			}
			r->deleteLater();
		});
		return;
	}

	QNetworkReply *reply = m_net->get(makeReq("/hud/" + m_channelLogin));
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		if (reply->error() == QNetworkReply::NoError) {
			const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
			const int viewers = obj.value("viewers").toInt(0);
			m_viewersVal->setText(QString::number(viewers));

			const QJsonObject breakdown = obj.value("platformBreakdown").toObject();
			const int twV = breakdown.value("twitch").toObject().value("viewers").toInt(0);
			const int ytV = breakdown.value("youtube").toObject().value("viewers").toInt(0);
			if (breakdown.contains("youtube")) {
				m_viewersSub->setText(QStringLiteral("TW %1 · YT %2").arg(twV).arg(ytV));
			} else {
				m_viewersSub->setText(QStringLiteral("Twitch · %1 seg.").arg(obj.value("followers").toInt(0)));
			}

			if (!m_metaLoadedOnce) {
				const QString t = obj.value("streamTitle").toString();
				const QString g = obj.value("gameName").toString();
				if (!t.isEmpty() && !m_titleEdit->hasFocus()) m_titleEdit->setText(t);
				if (!g.isEmpty() && !m_gameEdit->hasFocus()) m_gameEdit->setText(g);
				m_metaLoadedOnce = true;
			}
		}
		reply->deleteLater();
	});
}

void StreamManagerDockWidget::applyStreamMetadata()
{
	if (!m_engine || !m_engine->isRunning()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	const QString title = m_titleEdit->text().trimmed();
	const QString game = m_gameEdit->text().trimmed();
	if (title.isEmpty() && game.isEmpty()) {
		flashStatus("Introduce un título o categoría");
		return;
	}

	const QString base = m_engine->baseUrl();
	QJsonObject twBody;
	if (!m_channelLogin.isEmpty()) twBody["channel"] = m_channelLogin;
	if (!title.isEmpty()) twBody["title"] = title;
	if (!game.isEmpty()) twBody["gameName"] = game;

	auto sendPut = [&](const QString &path, const QJsonObject &body, bool trackResult) {
		QNetworkRequest req(QUrl(base + path));
		req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
		if (!m_engine->localApiToken().isEmpty()) {
			req.setRawHeader("x-local-token", m_engine->localApiToken().toUtf8());
		}
		QNetworkReply *r = m_net->put(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
		connect(r, &QNetworkReply::finished, this, [this, r, trackResult]() {
			if (trackResult) {
				if (r->error() == QNetworkReply::NoError) {
					flashStatus("✓ Título y categoría actualizados");
				} else {
					flashStatus("Conecta Twitch/YouTube en Configuración", true);
				}
			}
			r->deleteLater();
		});
	};

	sendPut("/hud/stream/info", twBody, true);
	if (!title.isEmpty()) {
		sendPut("/youtube/broadcast/info", QJsonObject{{"title", title}}, false);
	}
}

} // namespace durian
