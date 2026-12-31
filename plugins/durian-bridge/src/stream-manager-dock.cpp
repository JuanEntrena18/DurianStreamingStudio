/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Broadcast Control Desk
    ("Durian: Gestor del Stream" — compact audiovisual control center)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "stream-manager-dock.hpp"
#include "audio-ducking.hpp"
#include "durian-api-client.hpp"
#include "durian-ui-kit.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QAbstractItemView>
#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QMetaObject>
#include <QNetworkReply>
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

StreamManagerDockWidget::StreamManagerDockWidget(DurianApiClient *api, std::function<void()> onToggleTransparentChat,
						 QWidget *parent)
	: QWidget(parent),
	  m_api(api),
	  m_onToggleTransparentChat(std::move(onToggleTransparentChat))
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);

	setStyleSheet(
		ui::consoleBaseStyleSheet() +
		// Broadcast Tally Strip (focal point of the console)
		"QFrame#tallyOffline { background: #13161F; border: 1px solid #262C3D; border-radius: 7px; }"
		"QFrame#tallyLive { background: #221318; border: 1px solid #F04E4E; border-radius: 7px; }"
		"QLabel#uptimeLbl { color: #F3EFE6; font-size: 22px; font-weight: 700; }"
		// Compact recessed telemetry strip
		"QFrame#teleStrip { background: #13161F; border: 1px solid #262C3D; border-radius: 7px; }"
		"QLabel#teleKey { color: #8F98AC; font-size: 11px; font-weight: 500; }"
		"QLabel#teleVal { color: #F3EFE6; font-size: 15px; font-weight: 700; }"
		"QLabel#teleSub { color: #6E768A; font-size: 10px; }"
		// Primary broadcast controls
		"QPushButton#btnGoLive { background: #E8B93C; border: 1px solid #F2C956; color: #0C0E13; "
		"  font-size: 13px; font-weight: 700; min-height: 32px; border-radius: 6px; }"
		"QPushButton#btnGoLive:hover { background: #F2C956; }"
		"QPushButton#btnStopLive { background: #D1383D; border: 1px solid #F04E4E; color: #FFFFFF; "
		"  font-size: 13px; font-weight: 700; min-height: 32px; border-radius: 6px; }"
		"QPushButton#btnStopLive:hover { background: #E04449; }"
		"QPushButton#btnRecIdle { min-height: 28px; }"
		"QPushButton#btnRecActive { background: #3D151B; border: 1px solid #F04E4E; color: #FFD8D9; min-height: 28px; }"
		"QPushButton#btnStudioOn { background: rgba(232,185,60,30); border: 1px solid #E8B93C; color: #FBE49E; }"
		// Audio mute switches
		"QPushButton#audioOn { background: #132822; border: 1px solid #27C281; color: #C8F5E1; min-height: 26px; }"
		"QPushButton#audioOn:hover { background: #19362E; color: #FFFFFF; }"
		"QPushButton#audioMuted { background: #3D151B; border: 1px solid #F04E4E; color: #FFD8D9; min-height: 26px; }"
		"QPushButton#audioMuted:hover { background: #521C24; color: #FFFFFF; }"
		// Scene matrix (Program tally coral)
		"QPushButton#sceneBtn { background: #13161F; border: 1px solid #262C3D; color: #C8D0E0; "
		"  padding: 7px 6px; font-size: 12px; font-weight: 600; border-radius: 6px; }"
		"QPushButton#sceneBtn:hover { background: #191D29; border-color: #46506B; color: #F3EFE6; }"
		"QPushButton#sceneProgram { background: #30151A; border: 1px solid #F04E4E; color: #FFFFFF; "
		"  padding: 7px 6px; font-size: 12px; font-weight: 700; border-radius: 6px; }");

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	auto *content = new QWidget(scroll);
	content->setProperty("durianRoot", true);
	auto *root = new QVBoxLayout(content);
	root->setContentsMargins(10, 10, 10, 10);
	root->setSpacing(10);

	// ── 1. TALLY BAR (FOCAL ELEMENT: STATE + TABULAR UPTIME + GO LIVE) ──
	auto *tallyFrame = new QFrame(content);
	m_tallyBar = tallyFrame;
	m_tallyBar->setObjectName("tallyOffline");
	auto *tallyLay = new QVBoxLayout(m_tallyBar);
	tallyLay->setContentsMargins(10, 9, 10, 10);
	tallyLay->setSpacing(8);

	auto *tallyTop = new QHBoxLayout();
	tallyTop->setSpacing(6);
	m_livePill = new QLabel("En espera", m_tallyBar);
	m_livePill->setObjectName("pillIdle");
	tallyTop->addWidget(m_livePill);
	tallyTop->addStretch(1);

	m_recBadge = new QLabel("Rec", m_tallyBar);
	m_recBadge->setObjectName("pillIdle");
	tallyTop->addWidget(m_recBadge);

	m_replayBadge = new QLabel("Replay", m_tallyBar);
	m_replayBadge->setObjectName("pillIdle");
	tallyTop->addWidget(m_replayBadge);
	tallyLay->addLayout(tallyTop);

	m_uptimeLabel = new QLabel("00:00:00", m_tallyBar);
	m_uptimeLabel->setObjectName("uptimeLbl");
	m_uptimeLabel->setFont(ui::monoFont(16, QFont::Bold));
	m_uptimeLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
	tallyLay->addWidget(m_uptimeLabel);

	m_streamBtn = new QPushButton("Iniciar directo", m_tallyBar);
	m_streamBtn->setIcon(ui::svgIcon(ui::icons::kPlay, QColor("#111216"), 14));
	m_streamBtn->setObjectName("btnGoLive");
	m_streamBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	connect(m_streamBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::toggleStreaming);
	tallyLay->addWidget(m_streamBtn);
	root->addWidget(m_tallyBar);

	// ── 2. RECESSED TELEMETRY STRIP (2x2 COMPACT READOUTS) ──
	auto *teleStrip = new QFrame(content);
	teleStrip->setObjectName("teleStrip");
	auto *kpiGrid = new QGridLayout(teleStrip);
	kpiGrid->setContentsMargins(10, 8, 10, 8);
	kpiGrid->setHorizontalSpacing(12);
	kpiGrid->setVerticalSpacing(8);

	auto addTeleCell = [&](int r, int c, const QString &label, QLabel *&valOut, QLabel **subOut = nullptr) {
		auto *cell = new QVBoxLayout();
		cell->setSpacing(1);
		auto *k = new QLabel(label, teleStrip);
		k->setObjectName("teleKey");
		cell->addWidget(k);

		valOut = new QLabel("—", teleStrip);
		valOut->setObjectName("teleVal");
		valOut->setFont(ui::monoFont(11, QFont::Bold));
		cell->addWidget(valOut);

		if (subOut) {
			auto *s = new QLabel("Twitch / YouTube", teleStrip);
			s->setObjectName("teleSub");
			cell->addWidget(s);
			*subOut = s;
		}
		kpiGrid->addLayout(cell, r, c);
	};

	addTeleCell(0, 0, "Espectadores", m_viewersVal, &m_viewersSub);
	addTeleCell(0, 1, "FPS", m_fpsVal);
	addTeleCell(1, 0, "Bitrate", m_bitrateVal);
	addTeleCell(1, 1, "Perdidos", m_droppedVal);
	root->addWidget(teleStrip);

	// ── 3. REALIZACIÓN CONTROLS ──
	auto *ctrlLbl = new QLabel("Realización", content);
	ctrlLbl->setObjectName("secTitle");
	root->addWidget(ctrlLbl);

	auto *ctrlGrid = new QGridLayout();
	ctrlGrid->setSpacing(6);

	m_recordBtn = new QPushButton("Grabar", content);
	m_recordBtn->setIcon(ui::svgIcon(ui::icons::kRecord, QColor("#E5484D"), 13));
	m_recordBtn->setObjectName("btnRecIdle");
	connect(m_recordBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::toggleRecording);
	ctrlGrid->addWidget(m_recordBtn, 0, 0);

	m_replayBtn = new QPushButton("Guardar clip", content);
	m_replayBtn->setIcon(ui::svgIcon(ui::icons::kBolt, QColor("#7CC0FA"), 14));
	m_replayBtn->setObjectName("btnInfo");
	connect(m_replayBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::triggerSaveReplay);
	ctrlGrid->addWidget(m_replayBtn, 0, 1);

	m_studioModeBtn = new QPushButton("Modo estudio", content);
	m_studioModeBtn->setIcon(ui::svgIcon(ui::icons::kSliders, QColor("#ECEEF2"), 14));
	connect(m_studioModeBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::toggleStudioMode);
	ctrlGrid->addWidget(m_studioModeBtn, 1, 0);

	m_transitionBtn = new QPushButton("Transición", content);
	m_transitionBtn->setIcon(ui::svgIcon(ui::icons::kSwap, QColor("#ECEEF2"), 14));
	connect(m_transitionBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::triggerTransition);
	ctrlGrid->addWidget(m_transitionBtn, 1, 1);

	m_chatBtn = new QPushButton("Chat transparente (Ctrl+Shift+T)", content);
	m_chatBtn->setIcon(ui::svgIcon(ui::icons::kChat, QColor("#ECEEF2"), 14));
	connect(m_chatBtn, &QPushButton::clicked, this, [this]() {
		if (m_onToggleTransparentChat) m_onToggleTransparentChat();
		flashStatus("Chat transparente alternado");
	});
	ctrlGrid->addWidget(m_chatBtn, 2, 0, 1, 2);
	root->addLayout(ctrlGrid);

	// ── 4. AUDIO MUTE SWITCHES ──
	auto *audioLbl = new QLabel("Audio", content);
	audioLbl->setObjectName("secTitle");
	root->addWidget(audioLbl);

	auto *audioRow = new QHBoxLayout();
	audioRow->setSpacing(6);

	m_micBtn = new QPushButton("Mic activo", content);
	m_micBtn->setIcon(ui::svgIcon(ui::icons::kMicOn, QColor("#C8F5E1"), 14));
	m_micBtn->setObjectName("audioOn");
	connect(m_micBtn, &QPushButton::clicked, this, [this]() {
		toggleAudioSourceMute(m_micSourceName, m_micBtn, "Mic activo", "Mic silenciado");
	});
	audioRow->addWidget(m_micBtn, 1);

	m_desktopBtn = new QPushButton("Audio activo", content);
	m_desktopBtn->setIcon(ui::svgIcon(ui::icons::kSpeakerOn, QColor("#C8F5E1"), 14));
	m_desktopBtn->setObjectName("audioOn");
	connect(m_desktopBtn, &QPushButton::clicked, this, [this]() {
		toggleAudioSourceMute(m_desktopSourceName, m_desktopBtn, "Audio activo", "Audio silenciado");
	});
	audioRow->addWidget(m_desktopBtn, 1);
	root->addLayout(audioRow);

	// 1-Click Audio Ducking (sidechain compressor: Mic ducks Desktop Audio)
	auto *duckRow = new QHBoxLayout();
	duckRow->setSpacing(6);

	m_duckBtn = new QPushButton("Audio Ducking: OFF", content);
	m_duckBtn->setIcon(ui::svgIcon(ui::icons::kDucking, QColor("#ECEEF2"), 14));
	m_duckBtn->setToolTip("Baja automáticamente el audio del escritorio/juego al hablar por el micrófono");
	connect(m_duckBtn, &QPushButton::clicked, this, &StreamManagerDockWidget::toggleAudioDucking);
	duckRow->addWidget(m_duckBtn, 1);

	m_duckPresetCombo = new QComboBox(content);
	m_duckPresetCombo->setFixedWidth(96);
	m_duckPresetCombo->setToolTip("Intensidad de reducción del Audio Ducking");
	m_duckPresetCombo->addItem("Suave", static_cast<int>(audio_ducking::Preset::Soft));
	m_duckPresetCombo->addItem("Estándar", static_cast<int>(audio_ducking::Preset::Balanced));
	m_duckPresetCombo->addItem("Fuerte", static_cast<int>(audio_ducking::Preset::Strong));
	m_duckPresetCombo->setCurrentIndex(1);
	connect(m_duckPresetCombo, &QComboBox::currentIndexChanged, this,
		&StreamManagerDockWidget::applyAudioDuckingPreset);
	duckRow->addWidget(m_duckPresetCombo);
	root->addLayout(duckRow);

	// ── 5. SCENES (PROGRAM TALLY GRID) ──
	auto *scenesLbl = new QLabel("Escenas", content);
	scenesLbl->setObjectName("secTitle");
	root->addWidget(scenesLbl);

	m_scenesContainer = new QWidget(content);
	m_scenesGrid = new QGridLayout(m_scenesContainer);
	m_scenesGrid->setContentsMargins(0, 0, 0, 0);
	m_scenesGrid->setSpacing(5);
	root->addWidget(m_scenesContainer);

	// ── 6. STREAM METADATA (TITLE + TWITCH GAME SEARCH + YOUTUBE CATEGORY) ──
	auto *metaLbl = new QLabel("Información del directo", content);
	metaLbl->setObjectName("secTitle");
	root->addWidget(metaLbl);

	m_titleEdit = new QLineEdit(content);
	m_titleEdit->setPlaceholderText("Título para Twitch y YouTube");
	connect(m_titleEdit, &QLineEdit::returnPressed, this, &StreamManagerDockWidget::applyStreamMetadata);
	root->addWidget(m_titleEdit);

	auto *gameRow = new QHBoxLayout();
	gameRow->setSpacing(4);
	m_gameEdit = new QLineEdit(content);
	m_gameEdit->setPlaceholderText("Juego / Categoría Twitch (escribe para buscar)");
	connect(m_gameEdit, &QLineEdit::returnPressed, this, &StreamManagerDockWidget::applyStreamMetadata);

	const QStringList defaultGames = {
		"Just Chatting",      "Valorant",       "Fortnite",          "League of Legends",
		"Minecraft",          "Counter-Strike 2", "Grand Theft Auto V", "Apex Legends",
		"World of Warcraft",  "Call of Duty: Warzone", "IRL",        "Music",
		"Software and Game Development",
	};
	m_gameModel = new QStringListModel(defaultGames, this);
	m_gameCompleter = new QCompleter(m_gameModel, this);
	m_gameCompleter->setCaseSensitivity(Qt::CaseInsensitive);
	m_gameCompleter->setFilterMode(Qt::MatchContains);
	m_gameCompleter->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
	m_gameCompleter->setMaxVisibleItems(8);
	m_gameCompleter->popup()->setStyleSheet(
		"QListView { background: #181A20; color: #ECEEF2; border: 1px solid #D4A72C; "
		"  border-radius: 4px; padding: 2px; font-size: 12px; outline: none; }"
		"QListView::item { padding: 5px 8px; border-radius: 3px; }"
		"QListView::item:hover { background: #242731; }"
		"QListView::item:selected { background: rgba(212,167,44,45); color: #FFFFFF; }");
	m_gameEdit->setCompleter(m_gameCompleter);

	m_gameSearchTimer = new QTimer(this);
	m_gameSearchTimer->setSingleShot(true);
	m_gameSearchTimer->setInterval(260);
	connect(m_gameSearchTimer, &QTimer::timeout, this, &StreamManagerDockWidget::searchTwitchCategories);

	connect(m_gameEdit, &QLineEdit::textEdited, this, [this](const QString &txt) {
		if (m_suppressGameSearch) return;
		if (txt.trimmed().size() >= 2) {
			m_gameSearchTimer->start();
		} else {
			m_gameSearchTimer->stop();
			m_gameCompleter->complete();
		}
	});
	connect(m_gameCompleter, QOverload<const QString &>::of(&QCompleter::activated), this, [this](const QString &sel) {
		m_suppressGameSearch = true;
		m_gameEdit->setText(sel);
		m_suppressGameSearch = false;
	});
	gameRow->addWidget(m_gameEdit, 1);

	auto *gameDropBtn = new QPushButton("▾", content);
	gameDropBtn->setFixedWidth(28);
	gameDropBtn->setToolTip("Desplegar categorías de Twitch");
	connect(gameDropBtn, &QPushButton::clicked, this, [this]() {
		m_gameEdit->setFocus();
		if (m_gameEdit->text().trimmed().size() >= 2) {
			searchTwitchCategories();
		} else {
			m_gameCompleter->complete();
		}
	});
	gameRow->addWidget(gameDropBtn);
	root->addLayout(gameRow);

	// YouTube Category selector
	m_ytCategoryCombo = new QComboBox(content);
	m_ytCategoryCombo->setToolTip("Categoría de emisión en YouTube Live");
	const QVector<std::pair<QString, QString>> ytDefaults = {
		{"20", "YouTube: Videojuegos (Gaming)"},
		{"24", "YouTube: Entretenimiento"},
		{"22", "YouTube: Personas y blogs"},
		{"10", "YouTube: Música"},
		{"28", "YouTube: Ciencia y tecnología"},
		{"17", "YouTube: Deportes"},
		{"23", "YouTube: Comedia"},
		{"27", "YouTube: Educación"},
		{"25", "YouTube: Noticias y política"},
		{"26", "YouTube: Consejos y estilo"},
		{"1", "YouTube: Cine y animación"},
		{"2", "YouTube: Motor y vehículos"},
	};
	for (const auto &c : ytDefaults) {
		m_ytCategoryCombo->addItem(c.second, c.first);
	}
	root->addWidget(m_ytCategoryCombo);

	m_applyMetaBtn = new QPushButton("Guardar título y categoría", content);
	m_applyMetaBtn->setObjectName("btnAccent");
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

	// 1 Hz timer ONLY for continuous telemetry (uptime, FPS, bitrate, dropped)
	m_obsTimer = new QTimer(this);
	m_obsTimer->setInterval(1000);
	connect(m_obsTimer, &QTimer::timeout, this, &StreamManagerDockWidget::pollObsTelemetry);
	m_obsTimer->start();

	// Light 4s fallback for external audio mute changes
	m_audioTimer = new QTimer(this);
	m_audioTimer->setInterval(4000);
	connect(m_audioTimer, &QTimer::timeout, this, &StreamManagerDockWidget::refreshAudioControls);
	m_audioTimer->start();

	// 12 s backend HUD poll (viewers, title, category)
	m_hudTimer = new QTimer(this);
	m_hudTimer->setInterval(12000);
	connect(m_hudTimer, &QTimer::timeout, this, &StreamManagerDockWidget::pollBackendHud);
	m_hudTimer->start();

	obs_frontend_add_event_callback(&StreamManagerDockWidget::onObsFrontendEvent, this);

	syncObsStateButtons();
	refreshScenes();
	refreshAudioControls();
	pollObsTelemetry();
	if (m_api) {
		connect(m_api, &DurianApiClient::channelLoginResolved, this,
			[this](const QString &) { pollBackendHud(); });
		connect(m_api, &DurianApiClient::engineReady, this, [this]() {
			pollBackendHud();
			loadYouTubeCategories();
		});
		if (m_api->isEngineReady()) {
			pollBackendHud();
			loadYouTubeCategories();
		}
	}
}

StreamManagerDockWidget::~StreamManagerDockWidget()
{
	obs_frontend_remove_event_callback(&StreamManagerDockWidget::onObsFrontendEvent, this);
}

void StreamManagerDockWidget::onObsFrontendEvent(enum obs_frontend_event event, void *data)
{
	auto *self = static_cast<StreamManagerDockWidget *>(data);
	if (!self) return;
	QMetaObject::invokeMethod(self, [self, event]() { self->handleObsEvent(event); }, Qt::QueuedConnection);
}

void StreamManagerDockWidget::handleObsEvent(enum obs_frontend_event event)
{
	switch (event) {
	case OBS_FRONTEND_EVENT_STREAMING_STARTING:
	case OBS_FRONTEND_EVENT_STREAMING_STARTED:
	case OBS_FRONTEND_EVENT_STREAMING_STOPPING:
	case OBS_FRONTEND_EVENT_STREAMING_STOPPED:
	case OBS_FRONTEND_EVENT_RECORDING_STARTING:
	case OBS_FRONTEND_EVENT_RECORDING_STARTED:
	case OBS_FRONTEND_EVENT_RECORDING_STOPPING:
	case OBS_FRONTEND_EVENT_RECORDING_STOPPED:
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTING:
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED:
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPING:
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED:
	case OBS_FRONTEND_EVENT_STUDIO_MODE_ENABLED:
	case OBS_FRONTEND_EVENT_STUDIO_MODE_DISABLED:
		syncObsStateButtons();
		break;
	case OBS_FRONTEND_EVENT_SCENE_CHANGED:
	case OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED:
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
		refreshScenes();
		refreshAudioControls();
		break;
	default:
		break;
	}
}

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
		isAlert ? "background: #2C1518; color: #FFD8D9; border-top: 1px solid #E5484D; "
			  "padding: 6px 10px; font-size: 11px; font-weight: 600;"
			: "background: #1C1D24; color: #F7E19C; border-top: 1px solid #D4A72C; "
			  "padding: 6px 10px; font-size: 11px; font-weight: 600;");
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

	ui::setWidgetRole(m_tallyBar, streaming ? QStringLiteral("tallyLive") : QStringLiteral("tallyOffline"));

	m_livePill->setText(streaming ? QStringLiteral("En directo") : QStringLiteral("En espera"));
	ui::setWidgetRole(m_livePill, streaming ? QStringLiteral("pillLive") : QStringLiteral("pillIdle"));

	m_uptimeLabel->setText(streaming ? formatDuration(m_streamClock.elapsed() / 1000) : QStringLiteral("00:00:00"));

	ui::setWidgetRole(m_recBadge, recording ? QStringLiteral("pillLive") : QStringLiteral("pillIdle"));
	ui::setWidgetRole(m_replayBadge, replay ? QStringLiteral("pillInfo") : QStringLiteral("pillIdle"));

	// Stream button
	m_streamBtn->setText(streaming ? QStringLiteral("Detener directo") : QStringLiteral("Iniciar directo"));
	const QString streamObj = streaming ? QStringLiteral("btnStopLive") : QStringLiteral("btnGoLive");
	if (m_streamBtn->objectName() != streamObj) {
		m_streamBtn->setIcon(ui::svgIcon(streaming ? ui::icons::kStop : ui::icons::kPlay,
						 streaming ? QColor("#FFFFFF") : QColor("#111216"), 14));
		ui::setWidgetRole(m_streamBtn, streamObj);
	}

	// Record button
	m_recordBtn->setText(recording ? QStringLiteral("Detener grabación") : QStringLiteral("Grabar"));
	const QString recObj = recording ? QStringLiteral("btnRecActive") : QStringLiteral("btnRecIdle");
	if (m_recordBtn->objectName() != recObj) {
		m_recordBtn->setIcon(ui::svgIcon(recording ? ui::icons::kStop : ui::icons::kRecord,
						 recording ? QColor("#FFD8D9") : QColor("#E5484D"), 13));
		ui::setWidgetRole(m_recordBtn, recObj);
	}

	// Replay button
	m_replayBtn->setText(replay ? QStringLiteral("Guardar clip") : QStringLiteral("Activar replay"));

	// Studio mode button
	m_studioModeBtn->setText(studio ? QStringLiteral("Estudio activo") : QStringLiteral("Modo estudio"));
	ui::setWidgetRole(m_studioModeBtn, studio ? QStringLiteral("btnStudioOn") : QString());
	m_transitionBtn->setEnabled(studio);
}

void StreamManagerDockWidget::pollObsTelemetry()
{
	// Only update uptime clock every second when live (state changes are event-driven)
	if (obs_frontend_streaming_active()) {
		if (!m_wasStreaming) {
			syncObsStateButtons();
		} else {
			m_uptimeLabel->setText(formatDuration(m_streamClock.elapsed() / 1000));
		}
	}

	// FPS (only update stylesheet when color tier changes!)
	const double fps = obs_get_active_fps();
	m_fpsVal->setText(QString::number(fps, 'f', 1));
	const int fpsTier = fps >= 55.0 ? 2 : (fps >= 29.0 ? 1 : 0);
	if (fpsTier != m_lastFpsTier) {
		m_lastFpsTier = fpsTier;
		m_fpsVal->setStyleSheet(fpsTier == 2 ? "color: #34d399;"
						     : (fpsTier == 1 ? "color: #fbbf24;" : "color: #f87171;"));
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
		const int dropTier = pct > 1.0 ? 3 : (dropped > 0 ? 2 : 1);
		if (dropTier != m_lastDroppedTier) {
			m_lastDroppedTier = dropTier;
			m_droppedVal->setStyleSheet(
				dropTier == 3 ? "color: #f87171;" : (dropTier == 2 ? "color: #fbbf24;" : "color: #34d399;"));
		}
	} else {
		m_bitrateVal->setText("—");
		m_droppedVal->setText("0 (0.0%)");
		if (m_lastDroppedTier != 0) {
			m_lastDroppedTier = 0;
			m_droppedVal->setStyleSheet("color: #94a3b8;");
		}
		m_prevBytesSent = 0;
		m_prevBytesTimeMs = 0;
	}
	if (out) {
		obs_output_release(out);
	}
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

	auto updateAudioBtn = [](QPushButton *btn, const QString &srcName, const QString &onLbl, const QString &muteLbl,
				 const char *onIcon, const char *muteIcon) {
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
			btn->setIcon(ui::svgIcon(muted ? muteIcon : onIcon,
						 muted ? QColor("#fecaca") : QColor("#a7f3d0"), 15));
			btn->setObjectName(obj);
			btn->style()->unpolish(btn);
			btn->style()->polish(btn);
		}
	};

	updateAudioBtn(m_micBtn, m_micSourceName, "Mic activo", "Mic silenciado", ui::icons::kMicOn, ui::icons::kMicOff);
	updateAudioBtn(m_desktopBtn, m_desktopSourceName, "Audio activo", "Audio silenciado", ui::icons::kSpeakerOn,
		       ui::icons::kSpeakerOff);

	// Sync 1-click Audio Ducking button state
	if (m_duckBtn) {
		const bool ready = !m_micSourceName.isEmpty() && !m_desktopSourceName.isEmpty();
		m_duckBtn->setEnabled(ready);
		if (m_duckPresetCombo) m_duckPresetCombo->setEnabled(ready);
		m_duckingActive = ready && audio_ducking::isEnabled(m_desktopSourceName);
		m_duckBtn->setText(m_duckingActive ? QStringLiteral("Audio Ducking: ON")
						   : QStringLiteral("Audio Ducking: OFF"));
		const QString duckObj = m_duckingActive ? QStringLiteral("audioOn") : QString();
		if (m_duckBtn->objectName() != duckObj) {
			m_duckBtn->setIcon(ui::svgIcon(ui::icons::kDucking,
						       m_duckingActive ? QColor("#a7f3d0") : QColor("#ECEEF2"), 14));
			m_duckBtn->setObjectName(duckObj);
			m_duckBtn->style()->unpolish(m_duckBtn);
			m_duckBtn->style()->polish(m_duckBtn);
		}
		if (m_duckingActive && m_duckPresetCombo) {
			const int pIdx = static_cast<int>(audio_ducking::currentPreset(m_desktopSourceName));
			if (m_duckPresetCombo->currentIndex() != pIdx) {
				m_duckPresetCombo->blockSignals(true);
				m_duckPresetCombo->setCurrentIndex(pIdx);
				m_duckPresetCombo->blockSignals(false);
			}
		}
	}
}

void StreamManagerDockWidget::toggleAudioDucking()
{
	const bool next = !m_duckingActive;
	const auto preset = static_cast<audio_ducking::Preset>(m_duckPresetCombo ? m_duckPresetCombo->currentData().toInt()
										 : 1);
	QString err;
	if (!audio_ducking::setEnabled(m_desktopSourceName, m_micSourceName, next, preset, &err)) {
		flashStatus(err.isEmpty() ? QStringLiteral("No se pudo activar Audio Ducking") : err, true);
		return;
	}
	refreshAudioControls();
	flashStatus(next ? QStringLiteral("✓ Audio Ducking activado (%1 → %2)")
				   .arg(m_micSourceName, m_desktopSourceName)
			 : QStringLiteral("Audio Ducking desactivado"));
}

void StreamManagerDockWidget::applyAudioDuckingPreset()
{
	if (!m_duckingActive) return;
	const auto preset = static_cast<audio_ducking::Preset>(m_duckPresetCombo->currentData().toInt());
	QString err;
	if (audio_ducking::setEnabled(m_desktopSourceName, m_micSourceName, true, preset, &err)) {
		flashStatus(QStringLiteral("✓ Ducking ajustado: %1").arg(m_duckPresetCombo->currentText()));
	}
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

	const bool isMic = (btn == m_micBtn);
	btn->setText(nextMuted ? mutedLabel : activeLabel);
	btn->setIcon(ui::svgIcon(nextMuted ? (isMic ? ui::icons::kMicOff : ui::icons::kSpeakerOff)
					   : (isMic ? ui::icons::kMicOn : ui::icons::kSpeakerOn),
				 nextMuted ? QColor("#fecaca") : QColor("#a7f3d0"), 15));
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
	if (!m_api || !m_api->isEngineReady()) return;

	const QString login = m_api->channelLogin();
	if (login.isEmpty()) {
		m_api->refreshChannelLogin();
		return;
	}

	QNetworkReply *reply = m_api->get(QStringLiteral("/hud/") + login);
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

void StreamManagerDockWidget::searchTwitchCategories()
{
	const QString q = m_gameEdit->text().trimmed();
	if (q.size() < 2) {
		m_gameCompleter->complete();
		return;
	}
	if (!m_api || !m_api->isEngineReady()) {
		m_gameCompleter->complete();
		return;
	}

	const QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(q));
	QNetworkReply *r = m_api->get(QStringLiteral("/hud/games/search?query=") + encoded);
	connect(r, &QNetworkReply::finished, this, [this, r]() {
		if (r->error() == QNetworkReply::NoError) {
			const QJsonDocument doc = QJsonDocument::fromJson(r->readAll());
			if (doc.isArray()) {
				QStringList games;
				for (const QJsonValue &v : doc.array()) {
					const QString name = v.toObject().value(QStringLiteral("name")).toString().trimmed();
					if (!name.isEmpty() && !games.contains(name)) {
						games.push_back(name);
					}
				}
				if (!games.isEmpty()) {
					m_gameModel->setStringList(games);
					if (m_gameEdit->hasFocus()) {
						m_gameCompleter->complete();
					}
				}
			}
		}
		r->deleteLater();
	});
}

void StreamManagerDockWidget::loadYouTubeCategories()
{
	if (!m_api || !m_api->isEngineReady()) return;

	QNetworkReply *r = m_api->get(QStringLiteral("/youtube/broadcast/info"));
	connect(r, &QNetworkReply::finished, this, [this, r]() {
		if (r->error() == QNetworkReply::NoError) {
			const QJsonObject obj = QJsonDocument::fromJson(r->readAll()).object();
			const QJsonArray cats = obj.value(QStringLiteral("categories")).toArray();
			if (!cats.isEmpty() && !m_ytCategoriesLoaded) {
				m_ytCategoryCombo->clear();
				for (const QJsonValue &v : cats) {
					const QJsonObject c = v.toObject();
					const QString id = c.value(QStringLiteral("id")).toString();
					const QString name = c.value(QStringLiteral("name")).toString();
					if (!id.isEmpty() && !name.isEmpty()) {
						m_ytCategoryCombo->addItem(QStringLiteral("YouTube: ") + name, id);
					}
				}
				m_ytCategoriesLoaded = true;
			}
			const QString curCat = obj.value(QStringLiteral("categoryId")).toString();
			if (!curCat.isEmpty()) {
				const int idx = m_ytCategoryCombo->findData(curCat);
				if (idx >= 0) m_ytCategoryCombo->setCurrentIndex(idx);
			}
		}
		r->deleteLater();
	});
}

void StreamManagerDockWidget::applyStreamMetadata()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	const QString title = m_titleEdit->text().trimmed();
	const QString game = m_gameEdit->text().trimmed();
	const QString ytCatId = m_ytCategoryCombo ? m_ytCategoryCombo->currentData().toString() : QString();
	if (title.isEmpty() && game.isEmpty() && ytCatId.isEmpty()) {
		flashStatus("Introduce un título o categoría");
		return;
	}

	QJsonObject twBody;
	const QString login = m_api->channelLogin();
	if (!login.isEmpty()) twBody["channel"] = login;
	if (!title.isEmpty()) twBody["title"] = title;
	if (!game.isEmpty()) twBody["gameName"] = game;

	auto sendPut = [&](const QString &path, const QJsonObject &body, bool trackResult) {
		QNetworkReply *r = m_api->putJson(path, body);
		connect(r, &QNetworkReply::finished, this, [this, r, trackResult]() {
			if (trackResult) {
				if (r->error() == QNetworkReply::NoError) {
					flashStatus("Título y categoría guardados");
				} else {
					flashStatus("Conecta Twitch o YouTube en Configuración", true);
				}
			}
			r->deleteLater();
		});
	};

	if (!title.isEmpty() || !game.isEmpty()) {
		sendPut(QStringLiteral("/hud/stream/info"), twBody, true);
	}
	QJsonObject ytBody;
	if (!title.isEmpty()) ytBody["title"] = title;
	if (!ytCatId.isEmpty()) ytBody["categoryId"] = ytCatId;
	if (!ytBody.isEmpty()) {
		sendPut(QStringLiteral("/youtube/broadcast/info"), ytBody, title.isEmpty() && game.isEmpty());
	}
}

} // namespace durian
