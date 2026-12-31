/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Social Media Alerts Loop Dock
    Configurable interval (seconds/minutes), 6 built-in 3D graphics + custom PNGs,
    60 FPS GPU alert animations & 1-click libobs injection
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "social-media-dock.hpp"
#include "durian-ui-kit.hpp"
#include "social-media-source.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPixmap>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace durian {

namespace {

double easeOutBack(double t)
{
	const double c1 = 1.70158;
	const double c3 = c1 + 1.0;
	const double x = t - 1.0;
	return 1.0 + c3 * x * x * x + c1 * x * x;
}

double easeOutCubic(double t)
{
	const double x = 1.0 - t;
	return 1.0 - x * x * x;
}

double easeInCubic(double t)
{
	return t * t * t;
}

} // namespace

SocialMediaDockWidget::SocialMediaDockWidget(QWidget *parent)
	: QWidget(parent),
	  m_offscreen(social_media::kCanvasWidth, social_media::kCanvasHeight, QImage::Format_ARGB32_Premultiplied)
{
	Q_INIT_RESOURCE(resources);
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);
	setStyleSheet(ui::consoleBaseStyleSheet());

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// ── Header ──
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	auto *titleCol = new QVBoxLayout();
	titleCol->setSpacing(1);
	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kMegaphone, QColor("#E8B93C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Social Media", header);
	title->setObjectName("dockTitle");
	titleCol->addWidget(title);
	auto *sub = new QLabel("Alertas automáticas en bucle (GPU)", header);
	sub->setObjectName("mutedText");
	titleCol->addWidget(sub);
	hLay->addLayout(titleCol, 1);

	m_statusPill = new QLabel("En pausa", header);
	m_statusPill->setObjectName("pillIdle");
	hLay->addWidget(m_statusPill);

	auto *injectBtn = new QPushButton("Escena", header);
	injectBtn->setIcon(ui::svgIcon(ui::icons::kPlus, QColor("#0C0E13"), 13));
	injectBtn->setObjectName("btnAccent");
	injectBtn->setToolTip("Añadir fuente GPU 'Durian Social Media' a la escena actual de OBS");
	connect(injectBtn, &QPushButton::clicked, this, [this]() {
		QString msg;
		const bool ok = social_media::ensureInCurrentScene(&msg);
		flashStatus(msg, !ok);
	});
	hLay->addWidget(injectBtn);
	outer->addWidget(header);

	// Scrollable workspace
	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	auto *body = new QWidget(scroll);
	body->setProperty("durianRoot", true);
	auto *lay = new QVBoxLayout(body);
	lay->setContentsMargins(10, 10, 10, 10);
	lay->setSpacing(9);

	// ── Section 1: Loop & Timing Controls ──
	auto *ctrlStrip = new QFrame(body);
	ctrlStrip->setObjectName("durianStrip");
	auto *cLay = new QVBoxLayout(ctrlStrip);
	cLay->setContentsMargins(10, 9, 10, 9);
	cLay->setSpacing(7);

	// Play/Pause + Trigger Next
	auto *playRow = new QHBoxLayout();
	playRow->setSpacing(6);
	m_loopBtn = new QPushButton("Iniciar Loop", ctrlStrip);
	m_loopBtn->setObjectName("btnAccent");
	m_loopBtn->setIcon(ui::svgIcon(ui::icons::kPlay, QColor("#111216"), 13));
	m_loopBtn->setMinimumHeight(30);
	connect(m_loopBtn, &QPushButton::clicked, this, [this]() { setLoopRunning(!m_loopRunning); });
	playRow->addWidget(m_loopBtn, 2);

	auto *nowBtn = new QPushButton("Lanzar ahora", ctrlStrip);
	nowBtn->setIcon(ui::svgIcon(ui::icons::kBolt, QColor("#E8B93C"), 13));
	nowBtn->setMinimumHeight(30);
	connect(nowBtn, &QPushButton::clicked, this, [this]() { triggerNextAlert(); });
	playRow->addWidget(nowBtn, 1);
	cLay->addLayout(playRow);

	// Interval (each X seconds or minutes) + Duration
	auto *timeRow = new QHBoxLayout();
	timeRow->setSpacing(5);
	auto *cadaLbl = new QLabel("Cada", ctrlStrip);
	cadaLbl->setObjectName("mutedText");
	timeRow->addWidget(cadaLbl);

	m_intervalSpin = new QSpinBox(ctrlStrip);
	m_intervalSpin->setRange(1, 180);
	m_intervalSpin->setValue(5);
	m_intervalSpin->setFixedWidth(56);
	connect(m_intervalSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this]() {
		saveSettings();
		if (m_loopRunning) rescheduleLoopTimer();
	});
	timeRow->addWidget(m_intervalSpin);

	m_unitCombo = new QComboBox(ctrlStrip);
	m_unitCombo->addItem("Minutos", 60);
	m_unitCombo->addItem("Segundos", 1);
	connect(m_unitCombo, &QComboBox::currentIndexChanged, this, [this]() {
		saveSettings();
		if (m_loopRunning) rescheduleLoopTimer();
	});
	timeRow->addWidget(m_unitCombo, 1);

	auto *durLbl = new QLabel("Dur.", ctrlStrip);
	durLbl->setObjectName("mutedText");
	timeRow->addWidget(durLbl);

	m_durationSpin = new QSpinBox(ctrlStrip);
	m_durationSpin->setRange(3, 20);
	m_durationSpin->setValue(6);
	m_durationSpin->setSuffix("s");
	m_durationSpin->setFixedWidth(56);
	connect(m_durationSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this]() { saveSettings(); });
	timeRow->addWidget(m_durationSpin);
	cLay->addLayout(timeRow);

	// Position + Animation
	auto *posRow = new QHBoxLayout();
	posRow->setSpacing(6);
	m_positionCombo = new QComboBox(ctrlStrip);
	m_positionCombo->addItem("Abajo centro", static_cast<int>(AlertPosition::BottomCenter));
	m_positionCombo->addItem("Abajo izquierda", static_cast<int>(AlertPosition::BottomLeft));
	m_positionCombo->addItem("Abajo derecha", static_cast<int>(AlertPosition::BottomRight));
	m_positionCombo->addItem("Arriba centro", static_cast<int>(AlertPosition::TopCenter));
	m_positionCombo->addItem("Arriba izquierda", static_cast<int>(AlertPosition::TopLeft));
	m_positionCombo->addItem("Arriba derecha", static_cast<int>(AlertPosition::TopRight));
	connect(m_positionCombo, &QComboBox::currentIndexChanged, this, [this]() { saveSettings(); });
	posRow->addWidget(m_positionCombo, 1);

	m_animCombo = new QComboBox(ctrlStrip);
	m_animCombo->addItem("Pop elástico", static_cast<int>(AlertAnim::ElasticPop));
	m_animCombo->addItem("Slide abajo", static_cast<int>(AlertAnim::SlideUp));
	m_animCombo->addItem("Slide lateral", static_cast<int>(AlertAnim::SlideLeft));
	m_animCombo->addItem("Fade suave", static_cast<int>(AlertAnim::SmoothFade));
	connect(m_animCombo, &QComboBox::currentIndexChanged, this, [this]() { saveSettings(); });
	posRow->addWidget(m_animCombo, 1);
	cLay->addLayout(posRow);

	// Scale + Random order
	auto *scaleRow = new QHBoxLayout();
	scaleRow->setSpacing(6);
	auto *sLbl = new QLabel("Tamaño", ctrlStrip);
	sLbl->setObjectName("mutedText");
	scaleRow->addWidget(sLbl);

	m_scaleSlider = new QSlider(Qt::Horizontal, ctrlStrip);
	m_scaleSlider->setRange(35, 110);
	m_scaleSlider->setValue(65);
	m_scaleLbl = new QLabel("65%", ctrlStrip);
	m_scaleLbl->setObjectName("mutedText");
	m_scaleLbl->setFixedWidth(34);
	connect(m_scaleSlider, &QSlider::valueChanged, this, [this](int v) {
		m_scaleLbl->setText(QString("%1%").arg(v));
		saveSettings();
	});
	scaleRow->addWidget(m_scaleSlider, 1);
	scaleRow->addWidget(m_scaleLbl);

	m_randomCheck = new QCheckBox("Aleatorio", ctrlStrip);
	connect(m_randomCheck, &QCheckBox::toggled, this, [this]() { saveSettings(); });
	scaleRow->addWidget(m_randomCheck);
	cLay->addLayout(scaleRow);

	// Clear OBS source status hint (auto-setup info so user never has to configure OBS manually)
	m_obsSourceInfoLbl = new QLabel(
		"Fuente OBS 'Durian Social Media': se añade automáticamente a tu escena al iniciar el loop o probar.",
		ctrlStrip);
	m_obsSourceInfoLbl->setObjectName("mutedText");
	m_obsSourceInfoLbl->setWordWrap(true);
	cLay->addWidget(m_obsSourceInfoLbl);
	lay->addWidget(ctrlStrip);

	// ── Section 2: Graphics Library (6 Built-in 3D + Custom PNGs) ──
	auto *libHdr = new QHBoxLayout();
	auto *libTitle = new QLabel("Gráficos del bucle", body);
	libTitle->setObjectName("dockTitle");
	libHdr->addWidget(libTitle);
	libHdr->addStretch(1);

	auto *addCustomBtn = new QPushButton("+ Añadir PNG", body);
	addCustomBtn->setObjectName("btnQuiet");
	addCustomBtn->setToolTip("Añadir tu propio gráfico PNG (Instagram, TikTok, Discord, etc.)");
	connect(addCustomBtn, &QPushButton::clicked, this, &SocialMediaDockWidget::importCustomGraphic);
	libHdr->addWidget(addCustomBtn);
	lay->addLayout(libHdr);

	m_cardsHost = new QWidget(body);
	m_cardsHost->setProperty("durianRoot", true);
	m_cardsLayout = new QVBoxLayout(m_cardsHost);
	m_cardsLayout->setContentsMargins(0, 0, 0, 0);
	m_cardsLayout->setSpacing(7);
	lay->addWidget(m_cardsHost);

	lay->addStretch(1);
	scroll->setWidget(body);
	outer->addWidget(scroll, 1);

	// Status bar
	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->setWordWrap(true);
	m_statusLabel->hide();
	outer->addWidget(m_statusLabel);

	m_statusTimer = new QTimer(this);
	m_statusTimer->setSingleShot(true);
	connect(m_statusTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	m_loopTimer = new QTimer(this);
	m_loopTimer->setSingleShot(true);
	connect(m_loopTimer, &QTimer::timeout, this, [this]() {
		if (!m_loopRunning) return;
		triggerNextAlert();
		rescheduleLoopTimer();
	});

	m_countdownTimer = new QTimer(this);
	m_countdownTimer->setInterval(500);
	connect(m_countdownTimer, &QTimer::timeout, this, &SocialMediaDockWidget::updateCountdownBadge);

	m_animTimer = new QTimer(this);
	m_animTimer->setInterval(16); // ~60 FPS GPU upload during alert
	connect(m_animTimer, &QTimer::timeout, this, &SocialMediaDockWidget::renderAnimationFrame);

	initDefaultGraphics();
	loadSettings();
	rebuildCardsUi();
	updateObsSourceBadge();
}

SocialMediaDockWidget::~SocialMediaDockWidget()
{
	m_animTimer->stop();
	m_loopTimer->stop();
	m_countdownTimer->stop();
	social_media::clearFrame();
}

QString SocialMediaDockWidget::configFilePath() const
{
	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	const QString dirPath = QDir::cleanPath(QDir(appDataRoot).filePath(QStringLiteral("../DurianStreamingStudio")));
	QDir().mkpath(dirPath);
	return QDir(dirPath).filePath(QStringLiteral("social-media.json"));
}

void SocialMediaDockWidget::initDefaultGraphics()
{
	m_items = {
		{"twitch_follow", "Twitch · Follow Me", ":/durian/social/twitch_follow.png", "", true, false},
		{"twitch_subscribe", "Twitch · Subscribe", ":/durian/social/twitch_subscribe.png", "", true, false},
		{"twitch_prime", "Twitch · Sub With Prime", ":/durian/social/twitch_prime.png", "", true, false},
		{"twitter_follow", "Twitter / X · Follow Me", ":/durian/social/twitter_follow.png", "", true, false},
		{"youtube_member", "YouTube · Become a Member", ":/durian/social/youtube_member.png", "", true, false},
		{"youtube_subscribe", "YouTube · Subscribe", ":/durian/social/youtube_subscribe.png", "", true, false},
	};
}

void SocialMediaDockWidget::loadSettings()
{
	m_loading = true;
	QFile f(configFilePath());
	if (f.open(QIODevice::ReadOnly)) {
		const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
		m_intervalSpin->setValue(qBound(1, o.value("intervalValue").toInt(5), 180));
		const int unitVal = o.value("intervalUnit").toInt(60);
		const int uIdx = m_unitCombo->findData(unitVal);
		if (uIdx >= 0) m_unitCombo->setCurrentIndex(uIdx);
		m_durationSpin->setValue(qBound(3, o.value("durationSec").toInt(6), 20));
		const int pIdx = m_positionCombo->findData(o.value("position").toInt(0));
		if (pIdx >= 0) m_positionCombo->setCurrentIndex(pIdx);
		const int aIdx = m_animCombo->findData(o.value("animation").toInt(0));
		if (aIdx >= 0) m_animCombo->setCurrentIndex(aIdx);
		m_scaleSlider->setValue(qBound(35, o.value("scalePct").toInt(65), 110));
		m_randomCheck->setChecked(o.value("randomOrder").toBool(false));

		const QJsonArray arr = o.value("items").toArray();
		for (const QJsonValue &v : arr) {
			const QJsonObject io = v.toObject();
			const QString id = io.value("id").toString();
			bool found = false;
			for (SocialGraphicItem &it : m_items) {
				if (it.id == id) {
					it.enabled = io.value("enabled").toBool(true);
					it.subtitle = io.value("subtitle").toString();
					found = true;
					break;
				}
			}
			if (!found && io.value("isCustom").toBool(false)) {
				const QString path = io.value("imagePath").toString();
				if (QFileInfo::exists(path)) {
					m_items.push_back(SocialGraphicItem{
						id, io.value("name").toString("Gráfico propio"), path,
						io.value("subtitle").toString(), io.value("enabled").toBool(true), true});
				}
			}
		}
	}
	m_loading = false;
}

void SocialMediaDockWidget::saveSettings() const
{
	if (m_loading) return;
	QJsonObject o;
	o["intervalValue"] = m_intervalSpin->value();
	o["intervalUnit"] = m_unitCombo->currentData().toInt();
	o["durationSec"] = m_durationSpin->value();
	o["position"] = m_positionCombo->currentData().toInt();
	o["animation"] = m_animCombo->currentData().toInt();
	o["scalePct"] = m_scaleSlider->value();
	o["randomOrder"] = m_randomCheck->isChecked();

	QJsonArray arr;
	for (const SocialGraphicItem &it : m_items) {
		arr.push_back(QJsonObject{
			{"id", it.id},
			{"name", it.name},
			{"imagePath", it.imagePath},
			{"subtitle", it.subtitle},
			{"enabled", it.enabled},
			{"isCustom", it.isCustom},
		});
	}
	o["items"] = arr;

	QFile f(configFilePath());
	if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
	}
}

void SocialMediaDockWidget::rebuildCardsUi()
{
	while (QLayoutItem *it = m_cardsLayout->takeAt(0)) {
		if (QWidget *w = it->widget()) w->deleteLater();
		delete it;
	}

	for (int i = 0; i < m_items.size(); ++i) {
		const SocialGraphicItem &item = m_items[i];
		auto *card = new QFrame(m_cardsHost);
		card->setObjectName("durianStrip");
		auto *cLay = new QVBoxLayout(card);
		cLay->setContentsMargins(8, 7, 8, 7);
		cLay->setSpacing(6);

		auto *topRow = new QHBoxLayout();
		topRow->setSpacing(8);

		auto *chk = new QCheckBox(card);
		chk->setChecked(item.enabled);
		chk->setToolTip("Incluir en el bucle automático");
		connect(chk, &QCheckBox::toggled, this, [this, i](bool on) {
			if (i >= 0 && i < m_items.size()) {
				m_items[i].enabled = on;
				saveSettings();
			}
		});
		topRow->addWidget(chk);

		// Crisp thumbnail preview of the 3D graphic
		auto *thumb = new QLabel(card);
		thumb->setFixedSize(96, 40);
		thumb->setAlignment(Qt::AlignCenter);
		thumb->setStyleSheet("background: #111216; border: 1px solid #262933; border-radius: 4px;");
		const QPixmap px(item.imagePath);
		if (!px.isNull()) {
			thumb->setPixmap(px.scaled(90, 36, Qt::KeepAspectRatio, Qt::SmoothTransformation));
		}
		topRow->addWidget(thumb);

		auto *nameLbl = new QLabel(item.name, card);
		nameLbl->setObjectName("dockTitle");
		nameLbl->setWordWrap(true);
		topRow->addWidget(nameLbl, 1);

		auto *testBtn = new QPushButton("Probar", card);
		testBtn->setObjectName("btnQuiet");
		connect(testBtn, &QPushButton::clicked, this, [this, i]() { triggerAlertByIndex(i); });
		topRow->addWidget(testBtn);

		if (item.isCustom) {
			auto *delBtn = new QPushButton("✕", card);
			delBtn->setObjectName("btnQuiet");
			delBtn->setFixedWidth(26);
			connect(delBtn, &QPushButton::clicked, this, [this, i]() {
				if (i >= 0 && i < m_items.size()) {
					m_items.removeAt(i);
					saveSettings();
					rebuildCardsUi();
				}
			});
			topRow->addWidget(delBtn);
		}
		cLay->addLayout(topRow);

		// Optional handle / subtitle input
		auto *subEdit = new QLineEdit(card);
		subEdit->setText(item.subtitle);
		subEdit->setPlaceholderText("Texto inferior opcional (ej: @tu_canal o twitch.tv/tu_canal)");
		connect(subEdit, &QLineEdit::editingFinished, this, [this, i, subEdit]() {
			if (i >= 0 && i < m_items.size()) {
				m_items[i].subtitle = subEdit->text().trimmed();
				saveSettings();
			}
		});
		cLay->addWidget(subEdit);

		m_cardsLayout->addWidget(card);
	}
}

int SocialMediaDockWidget::intervalSeconds() const
{
	const int val = m_intervalSpin ? m_intervalSpin->value() : 5;
	const int mult = m_unitCombo ? m_unitCombo->currentData().toInt() : 60;
	const int dur = m_durationSpin ? m_durationSpin->value() : 6;
	return std::max(dur + 2, val * mult);
}

void SocialMediaDockWidget::rescheduleLoopTimer()
{
	if (!m_loopRunning) return;
	const int sec = intervalSeconds();
	m_loopTimer->start(sec * 1000);
	m_nextTriggerMs = QDateTime::currentMSecsSinceEpoch() + static_cast<qint64>(sec) * 1000;
	updateCountdownBadge();
}

void SocialMediaDockWidget::updateObsSourceBadge()
{
	if (!m_obsSourceInfoLbl) return;
	obs_source_t *sceneSrc = obs_frontend_get_current_scene();
	if (!sceneSrc) {
		m_obsSourceInfoLbl->setText(
			"Fuente OBS: se añadirá automáticamente en cuanto haya una escena activa.");
		return;
	}
	const QString sceneName = QString::fromUtf8(obs_source_get_name(sceneSrc));
	obs_scene_t *scene = obs_scene_from_source(sceneSrc);
	const bool present = scene && obs_scene_find_source(scene, social_media::kDefaultSourceName) != nullptr;
	obs_source_release(sceneSrc);

	const int effSec = intervalSeconds();
	const int durSec = m_durationSpin ? m_durationSpin->value() : 6;
	if (present) {
		m_obsSourceInfoLbl->setStyleSheet("color: #2EB67D; font-size: 11px; font-weight: 600;");
		m_obsSourceInfoLbl->setText(
			QStringLiteral("✓ Fuente 'Durian Social Media' lista en '%1' (cada %2s, visible %3s)")
				.arg(sceneName)
				.arg(effSec)
				.arg(durSec));
	} else {
		m_obsSourceInfoLbl->setStyleSheet("color: #8E94A3; font-size: 11px;");
		m_obsSourceInfoLbl->setText(
			QStringLiteral("Al pulsar 'Iniciar Loop' o 'Probar' se añade automáticamente a '%1'.").arg(sceneName));
	}
}

void SocialMediaDockWidget::setLoopRunning(bool running)
{
	m_loopRunning = running;
	if (running) {
		QString injMsg;
		social_media::ensureInCurrentScene(&injMsg);
		updateObsSourceBadge();

		m_loopBtn->setText("Pausar Loop");
		ui::setWidgetRole(m_loopBtn, QStringLiteral("btnDanger"));
		m_loopBtn->setIcon(ui::svgIcon(ui::icons::kStop, QColor("#FFD8D9"), 12));

		m_countdownTimer->start();
		// Fire first alert right away so the streamer sees it live immediately, then schedule next!
		triggerNextAlert();
		rescheduleLoopTimer();
	} else {
		m_loopTimer->stop();
		m_countdownTimer->stop();
		m_loopBtn->setText("Iniciar Loop");
		ui::setWidgetRole(m_loopBtn, QStringLiteral("btnAccent"));
		m_loopBtn->setIcon(ui::svgIcon(ui::icons::kPlay, QColor("#111216"), 13));
		m_statusPill->setText("En pausa");
		ui::setWidgetRole(m_statusPill, QStringLiteral("pillIdle"));
	}
}

void SocialMediaDockWidget::updateCountdownBadge()
{
	if (!m_loopRunning) return;
	const qint64 remSec = std::max<qint64>(0, (m_nextTriggerMs - QDateTime::currentMSecsSinceEpoch()) / 1000);
	const int m = static_cast<int>(remSec / 60);
	const int s = static_cast<int>(remSec % 60);
	m_statusPill->setText(QString("Loop · %1:%2").arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0')));
	ui::setWidgetRole(m_statusPill, QStringLiteral("pillOk"));
}

void SocialMediaDockWidget::triggerNextAlert()
{
	QVector<int> enabledIdx;
	for (int i = 0; i < m_items.size(); ++i) {
		if (m_items[i].enabled) enabledIdx.push_back(i);
	}
	if (enabledIdx.isEmpty()) {
		flashStatus("Activa al menos un gráfico para lanzar la alerta", true);
		return;
	}

	int chosen = enabledIdx.first();
	if (m_randomCheck && m_randomCheck->isChecked()) {
		chosen = enabledIdx[QRandomGenerator::global()->bounded(enabledIdx.size())];
	} else {
		chosen = enabledIdx[m_nextIndex % enabledIdx.size()];
		m_nextIndex = (m_nextIndex + 1) % enabledIdx.size();
	}
	triggerAlertByIndex(chosen);
}

void SocialMediaDockWidget::triggerAlertByIndex(int index)
{
	if (index < 0 || index >= m_items.size()) return;
	QString err;
	if (!social_media::ensureInCurrentScene(&err)) {
		flashStatus(err, true);
		return;
	}
	updateObsSourceBadge();
	startAlertAnimation(m_items[index]);
	flashStatus(QString("Mostrando alerta: %1").arg(m_items[index].name));
}

void SocialMediaDockWidget::startAlertAnimation(const SocialGraphicItem &item)
{
	QImage img(item.imagePath);
	if (img.isNull()) {
		flashStatus(QString("No se pudo cargar la imagen: %1").arg(item.imagePath), true);
		return;
	}
	m_activeGraphic = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
	m_activeSubtitle = item.subtitle.trimmed();
	m_animStartMs = QDateTime::currentMSecsSinceEpoch();
	m_animTotalMs = std::max(3000, m_durationSpin->value() * 1000);
	m_animTimer->start();
	renderAnimationFrame();
}

void SocialMediaDockWidget::renderAnimationFrame()
{
	const qint64 elapsed = QDateTime::currentMSecsSinceEpoch() - m_animStartMs;
	if (elapsed >= m_animTotalMs || m_activeGraphic.isNull()) {
		m_animTimer->stop();
		social_media::clearFrame();
		return;
	}

	constexpr double kInMs = 460.0;
	constexpr double kOutMs = 380.0;
	const double total = static_cast<double>(m_animTotalMs);
	const double t = static_cast<double>(elapsed);

	const auto anim = static_cast<AlertAnim>(m_animCombo->currentData().toInt());
	const auto pos = static_cast<AlertPosition>(m_positionCombo->currentData().toInt());

	double opacity = 1.0;
	double scaleMult = 1.0;
	double offsetX = 0.0;
	double offsetY = 0.0;

	if (t < kInMs) {
		const double p = std::clamp(t / kInMs, 0.0, 1.0);
		opacity = std::min(1.0, p * 1.4);
		if (anim == AlertAnim::ElasticPop) {
			scaleMult = 0.4 + 0.6 * easeOutBack(p);
		} else if (anim == AlertAnim::SlideUp) {
			offsetY = (1.0 - easeOutCubic(p)) * 180.0;
		} else if (anim == AlertAnim::SlideLeft) {
			offsetX = -(1.0 - easeOutCubic(p)) * 320.0;
		}
	} else if (t > total - kOutMs) {
		const double p = std::clamp((t - (total - kOutMs)) / kOutMs, 0.0, 1.0);
		opacity = 1.0 - easeInCubic(p);
		if (anim == AlertAnim::ElasticPop) {
			scaleMult = 1.0 - 0.18 * easeInCubic(p);
		} else if (anim == AlertAnim::SlideUp) {
			offsetY = easeInCubic(p) * 140.0;
		} else if (anim == AlertAnim::SlideLeft) {
			offsetX = -easeInCubic(p) * 260.0;
		}
	} else {
		// Subtle gentle broadcast float while holding on screen
		offsetY = std::sin((t - kInMs) / 480.0) * 5.0;
	}

	m_offscreen.fill(Qt::transparent);
	QPainter p(&m_offscreen);
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setRenderHint(QPainter::SmoothPixmapTransform, true);
	p.setOpacity(std::clamp(opacity, 0.0, 1.0));

	const double userScale = static_cast<double>(m_scaleSlider->value()) / 100.0;
	const double targetW = 920.0 * userScale * scaleMult;
	const double aspect = static_cast<double>(m_activeGraphic.height()) / std::max(1, m_activeGraphic.width());
	const double targetH = targetW * aspect;

	const double marginX = 72.0;
	const double marginY = 74.0;
	const double subExtraH = m_activeSubtitle.isEmpty() ? 0.0 : 54.0;

	double cx = social_media::kCanvasWidth * 0.5;
	double cy = social_media::kCanvasHeight - marginY - (targetH + subExtraH) * 0.5;

	switch (pos) {
	case AlertPosition::BottomLeft:
		cx = marginX + targetW * 0.5;
		cy = social_media::kCanvasHeight - marginY - (targetH + subExtraH) * 0.5;
		break;
	case AlertPosition::BottomRight:
		cx = social_media::kCanvasWidth - marginX - targetW * 0.5;
		cy = social_media::kCanvasHeight - marginY - (targetH + subExtraH) * 0.5;
		break;
	case AlertPosition::TopCenter:
		cx = social_media::kCanvasWidth * 0.5;
		cy = marginY + (targetH + subExtraH) * 0.5;
		break;
	case AlertPosition::TopLeft:
		cx = marginX + targetW * 0.5;
		cy = marginY + (targetH + subExtraH) * 0.5;
		break;
	case AlertPosition::TopRight:
		cx = social_media::kCanvasWidth - marginX - targetW * 0.5;
		cy = marginY + (targetH + subExtraH) * 0.5;
		break;
	case AlertPosition::BottomCenter:
	default:
		break;
	}

	const QRectF imgRect(cx - targetW * 0.5 + offsetX, cy - (targetH + subExtraH) * 0.5 + offsetY, targetW, targetH);
	p.drawImage(imgRect, m_activeGraphic);

	if (!m_activeSubtitle.isEmpty()) {
		QFont f = ui::uiFont(22, QFont::Bold);
		p.setFont(f);
		const QFontMetrics fm(f);
		const int txtW = fm.horizontalAdvance(m_activeSubtitle) + 42;
		const QRectF pillRect(cx - txtW * 0.5 + offsetX, imgRect.bottom() - 8.0, txtW, 44.0);
		p.setBrush(QColor(17, 18, 22, 225));
		p.setPen(QPen(QColor("#D4A72C"), 2.0));
		p.drawRoundedRect(pillRect, 10.0, 10.0);
		p.setPen(QColor("#ECEEF2"));
		p.drawText(pillRect, Qt::AlignCenter, m_activeSubtitle);
	}

	p.end();
	social_media::submitFrame(m_offscreen);
}

void SocialMediaDockWidget::importCustomGraphic()
{
	const QString path = QFileDialog::getOpenFileName(this, "Seleccionar gráfico Social Media (PNG)", QString(),
							  "Imágenes (*.png *.webp *.jpg)");
	if (path.isEmpty()) return;

	const QFileInfo fi(path);
	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	const QString customDir =
		QDir::cleanPath(QDir(appDataRoot).filePath(QStringLiteral("../DurianStreamingStudio/social-custom")));
	QDir().mkpath(customDir);

	const QString id = QStringLiteral("custom_%1").arg(QUuid::createUuid().toString(QUuid::Id128).left(10));
	const QString dstPath = QDir(customDir).filePath(id + QStringLiteral(".") + fi.suffix().toLower());
	QFile::remove(dstPath);
	if (!QFile::copy(path, dstPath)) {
		flashStatus("No se pudo copiar la imagen seleccionada", true);
		return;
	}

	m_items.push_back(SocialGraphicItem{id, fi.completeBaseName(), dstPath, "", true, true});
	saveSettings();
	rebuildCardsUi();
	flashStatus(QString("✓ Gráfico '%1' añadido al bucle").arg(fi.completeBaseName()));
}

void SocialMediaDockWidget::flashStatus(const QString &msg, bool isAlert)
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

} // namespace durian
