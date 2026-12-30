/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Elgato Stream Deck Dock
    1-Click Plugin & Profile Auto-Import + Live QPainter Audio VU Meters
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "streamdeck-dock.hpp"
#include "durian-config.hpp"
#include "durian-ui-kit.hpp"
#include "streamdeck-bridge.hpp"

#include <QDesktopServices>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QImage>
#include <QJsonObject>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <cmath>

namespace durian {

namespace {

struct SdIconSpec {
	const char *fileName;
	const char *label;
	const char *svgPath;
	const char *accentHex;
};

bool exportStreamDeckIconPack(QString *outDirPath, int *outCount)
{
	const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
	const QString targetDir = QDir(docs.isEmpty() ? QDir::homePath() : docs)
					  .filePath(QStringLiteral("DurianOBS_StreamDeck_Icons"));
	QDir dir;
	if (!dir.mkpath(targetDir)) return false;

	static const SdIconSpec kPack[] = {
		{"01_directo_onair.png", "ON AIR", ui::icons::kBroadcast, "#E5484D"},
		{"02_grabar_rec.png", "GRABAR", ui::icons::kRecord, "#E5484D"},
		{"03_microfono_on.png", "MIC ON", ui::icons::kMicOn, "#2EB67D"},
		{"04_microfono_mute.png", "MIC MUTE", ui::icons::kMicOff, "#E5484D"},
		{"05_audio_pc.png", "AUDIO PC", ui::icons::kSpeakerOn, "#4EA1F3"},
		{"06_audio_ducking.png", "DUCKING", ui::icons::kDucking, "#D4A72C"},
		{"07_chat_overlay.png", "CHAT HUD", ui::icons::kChat, "#D4A72C"},
		{"08_screen_draw.png", "DRAW GPU", ui::icons::kPen, "#F5A623"},
		{"09_multistream.png", "MULTI 9:16", ui::icons::kSmartphone, "#4EA1F3"},
		{"10_social_media.png", "SOCIAL", ui::icons::kMegaphone, "#A970FF"},
		{"11_overlays.png", "OVERLAYS", ui::icons::kLayers, "#D4A72C"},
		{"12_radio_spotify.png", "RADIO FM", ui::icons::kMusic, "#1DB954"},
		{"13_sorteo_giveaway.png", "SORTEO", ui::icons::kGift, "#F5C542"},
		{"14_twitch.png", "TWITCH", ui::icons::kTwitch, "#9146FF"},
		{"15_youtube.png", "YOUTUBE", ui::icons::kYouTube, "#FF3B3F"},
		{"16_kick.png", "KICK", ui::icons::kKick, "#53FC18"},
	};

	int saved = 0;
	for (const auto &spec : kPack) {
		QImage img(144, 144, QImage::Format_ARGB32_Premultiplied);
		img.fill(Qt::transparent);

		QPainter p(&img);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);

		const QColor accent(spec.accentHex);

		// Matte Durian Obsidian key background
		QPainterPath bg;
		bg.addRoundedRect(QRectF(4, 4, 136, 136), 20.0, 20.0);
		QLinearGradient grad(0, 4, 0, 140);
		grad.setColorAt(0.0, QColor("#1D2029"));
		grad.setColorAt(1.0, QColor("#0E1015"));
		p.fillPath(bg, grad);

		// Subtle colored radial aura behind glyph
		QRadialGradient aura(72, 58, 54);
		QColor auraCol = accent;
		auraCol.setAlpha(46);
		aura.setColorAt(0.0, auraCol);
		aura.setColorAt(1.0, Qt::transparent);
		p.fillPath(bg, aura);

		// Crisp semantic rim border
		QColor rim = accent;
		rim.setAlpha(185);
		p.setPen(QPen(rim, 3.0));
		p.drawPath(bg);

		// Top specular hairline
		p.setPen(QPen(QColor(255, 255, 255, 36), 1.5));
		p.drawLine(QPointF(26, 7), QPointF(118, 7));

		// Centered crisp vector glyph (64x64)
		const QPixmap glyph = ui::svgIcon(spec.svgPath, accent, 64).pixmap(64, 64);
		p.drawPixmap(40, 22, glyph);

		// Clean broadcast key label
		p.setPen(QColor("#F2EDE4"));
		p.setFont(QFont("Segoe UI", 13, QFont::Bold));
		p.drawText(QRectF(8, 96, 128, 36), Qt::AlignCenter, QString::fromUtf8(spec.label));
		p.end();

		if (img.save(QDir(targetDir).filePath(QString::fromLatin1(spec.fileName)), "PNG")) {
			++saved;
		}
	}

	if (outDirPath) *outDirPath = targetDir;
	if (outCount) *outCount = saved;
	return saved > 0;
}

} // namespace

// Smooth Broadcast VU Peak + Magnitude Bar (Green -> Durian Gold -> Tally Red)
class VuBarWidget : public QWidget {
public:
	explicit VuBarWidget(QWidget *parent = nullptr) : QWidget(parent)
	{
		setFixedHeight(14);
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	}

	void setLevels(float peakDb, float magDb, bool muted)
	{
		m_peakDb = peakDb;
		m_magDb = magDb;
		m_muted = muted;
		update();
	}

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing, true);

		const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
		p.setBrush(QColor("#0E1015"));
		p.setPen(QPen(QColor("#262933"), 1.0));
		p.drawRoundedRect(r, 3.0, 3.0);

		const QRectF inner = r.adjusted(2, 2, -2, -2);
		if (m_muted || inner.width() <= 2.0) {
			return;
		}

		const double peakFrac = std::clamp((static_cast<double>(m_peakDb) + 60.0) / 60.0, 0.0, 1.0);
		const double magFrac = std::clamp((static_cast<double>(m_magDb) + 60.0) / 60.0, 0.0, 1.0);

		QLinearGradient grad(inner.topLeft(), inner.topRight());
		grad.setColorAt(0.0, QColor("#2EB67D"));
		grad.setColorAt(0.68, QColor("#D4A72C"));
		grad.setColorAt(0.92, QColor("#E5484D"));
		grad.setColorAt(1.0, QColor("#FF4D4F"));

		if (magFrac > 0.01) {
			QRectF bar = inner;
			bar.setWidth(inner.width() * magFrac);
			p.setPen(Qt::NoPen);
			p.setBrush(grad);
			p.drawRoundedRect(bar, 2.0, 2.0);
		}

		if (peakFrac > 0.02) {
			const qreal px = inner.left() + inner.width() * peakFrac;
			p.setPen(QPen(QColor("#ECEEF2"), 2.0));
			p.drawLine(QPointF(px, inner.top()), QPointF(px, inner.bottom()));
		}
	}

private:
	float m_peakDb = -60.0f;
	float m_magDb = -60.0f;
	bool m_muted = false;
};

StreamDeckDockWidget::StreamDeckDockWidget(StreamDeckBridge *bridge, QWidget *parent)
	: QWidget(parent),
	  m_bridge(bridge)
{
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

	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kGrid, QColor("#D4A72C"), 15).pixmap(15, 15));
	hLay->addWidget(icLbl);

	auto *titleCol = new QVBoxLayout();
	titleCol->setSpacing(1);
	auto *title = new QLabel("Stream Deck", header);
	title->setObjectName("dockTitle");
	titleCol->addWidget(title);
	auto *sub = new QLabel(QString("Puente nativo en 127.0.0.1:%1").arg(kDefaultBridgePort), header);
	sub->setObjectName("mutedText");
	titleCol->addWidget(sub);
	hLay->addLayout(titleCol, 1);

	m_elgatoPill = new QLabel("Detectando...", header);
	m_elgatoPill->setObjectName("pillIdle");
	hLay->addWidget(m_elgatoPill);
	outer->addWidget(header);

	// Scrollable body
	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	auto *body = new QWidget(scroll);
	body->setProperty("durianRoot", true);
	auto *lay = new QVBoxLayout(body);
	lay->setContentsMargins(10, 10, 10, 10);
	lay->setSpacing(10);

	// ── Section 1: 1-Click Elgato Setup & Auto-Import ──
	auto *setupStrip = new QFrame(body);
	setupStrip->setObjectName("durianStrip");
	auto *sLay = new QVBoxLayout(setupStrip);
	sLay->setContentsMargins(10, 9, 10, 9);
	sLay->setSpacing(7);

	auto *sTop = new QHBoxLayout();
	auto *sTitle = new QLabel("Configuración en 1 clic", setupStrip);
	sTitle->setObjectName("dockTitle");
	sTop->addWidget(sTitle);
	sTop->addStretch(1);
	m_pluginPill = new QLabel("Sin instalar", setupStrip);
	m_pluginPill->setObjectName("pillIdle");
	sTop->addWidget(m_pluginPill);
	sLay->addLayout(sTop);

	auto *sHint = new QLabel(
		"Instala el plugin de Durian OBS con medidores de volumen en vivo e importa automáticamente tus escenas, Audio Ducking, Screen Draw y Multistream 9:16.",
		setupStrip);
	sHint->setObjectName("mutedText");
	sHint->setWordWrap(true);
	sLay->addWidget(sHint);

	auto *installBtn = new QPushButton("1. Instalar plugin en Stream Deck", setupStrip);
	installBtn->setObjectName("btnAccent");
	installBtn->setMinimumHeight(30);
	connect(installBtn, &QPushButton::clicked, this, [this]() {
		if (!m_bridge) return;
		QString msg;
		const bool ok = m_bridge->installElgatoPlugin(&msg);
		refreshStatusBadges();
		flashStatus(msg, !ok);
	});
	sLay->addWidget(installBtn);

	auto *profileBtn = new QPushButton("2. Importar perfil automático (Escenas + Audio)", setupStrip);
	profileBtn->setMinimumHeight(30);
	connect(profileBtn, &QPushButton::clicked, this, [this]() {
		if (!m_bridge) return;
		QString msg;
		const bool ok = m_bridge->generateAndImportProfile(&msg);
		refreshStatusBadges();
		flashStatus(msg, !ok);
	});
	sLay->addWidget(profileBtn);

	auto *iconPackBtn = new QPushButton("3. Exportar pack de iconos (16 PNG 144×144)", setupStrip);
	iconPackBtn->setIcon(ui::svgIcon(ui::icons::kDownload, QColor("#D4A72C"), 14));
	iconPackBtn->setMinimumHeight(28);
	connect(iconPackBtn, &QPushButton::clicked, this, [this]() {
		QString outDir;
		int count = 0;
		if (exportStreamDeckIconPack(&outDir, &count)) {
			QDesktopServices::openUrl(QUrl::fromLocalFile(outDir));
			flashStatus(QStringLiteral("✓ %1 iconos 144×144 exportados en %2").arg(count).arg(outDir));
		} else {
			flashStatus("No se pudo exportar el pack de iconos de Stream Deck", true);
		}
	});
	sLay->addWidget(iconPackBtn);

	auto *wsRow = new QHBoxLayout();
	wsRow->setSpacing(6);
	auto *wsBtn = new QPushButton("Activar obs-websocket (4455)", setupStrip);
	wsBtn->setObjectName("btnQuiet");
	connect(wsBtn, &QPushButton::clicked, this, [this]() {
		if (!m_bridge) return;
		QString msg;
		const bool ok = m_bridge->ensureObsWebSocketEnabled(&msg);
		flashStatus(msg, !ok);
	});
	wsRow->addWidget(wsBtn, 1);

	auto *openDirBtn = new QPushButton("Plugins", setupStrip);
	openDirBtn->setObjectName("btnQuiet");
	connect(openDirBtn, &QPushButton::clicked, this, [this]() {
		if (!m_bridge) return;
		QDesktopServices::openUrl(QUrl::fromLocalFile(m_bridge->elgatoBaseDir()));
	});
	wsRow->addWidget(openDirBtn);
	sLay->addLayout(wsRow);
	lay->addWidget(setupStrip);

	// ── Section 2: Live Audio Volume Meters (mirrored to Stream Deck keys & dials) ──
	auto *audioHdr = new QHBoxLayout();
	auto *audioTitle = new QLabel("Medidores de volumen en vivo", body);
	audioTitle->setObjectName("dockTitle");
	audioHdr->addWidget(audioTitle);
	audioHdr->addStretch(1);

	auto *rescanBtn = new QPushButton("Actualizar", body);
	rescanBtn->setObjectName("btnQuiet");
	connect(rescanBtn, &QPushButton::clicked, this, [this]() {
		if (m_bridge) m_bridge->refreshAudioSources();
		rebuildAudioMetersUi();
		flashStatus("Fuentes de audio sincronizadas con Stream Deck");
	});
	audioHdr->addWidget(rescanBtn);
	lay->addLayout(audioHdr);

	m_metersHost = new QWidget(body);
	m_metersHost->setProperty("durianRoot", true);
	m_metersLayout = new QVBoxLayout(m_metersHost);
	m_metersLayout->setContentsMargins(0, 0, 0, 0);
	m_metersLayout->setSpacing(7);
	lay->addWidget(m_metersHost);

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

	m_meterTimer = new QTimer(this);
	m_meterTimer->setInterval(50); // 20 Hz crisp live VU meters
	connect(m_meterTimer, &QTimer::timeout, this, &StreamDeckDockWidget::tickMeters);
	m_meterTimer->start();

	refreshStatusBadges();
	rebuildAudioMetersUi();
}

void StreamDeckDockWidget::refreshStatusBadges()
{
	if (!m_bridge) return;
	const bool elgato = m_bridge->isElgatoInstalled();
	m_elgatoPill->setText(elgato ? "Elgato detectado" : "Modo API local");
	ui::setWidgetRole(m_elgatoPill, elgato ? QStringLiteral("pillOk") : QStringLiteral("pillWarn"));

	const bool installed = m_bridge->isDurianPluginInstalled();
	m_pluginPill->setText(installed ? "Plugin instalado" : "Sin instalar");
	ui::setWidgetRole(m_pluginPill, installed ? QStringLiteral("pillOk") : QStringLiteral("pillIdle"));
}

void StreamDeckDockWidget::rebuildAudioMetersUi()
{
	m_meterRows.clear();
	while (QLayoutItem *it = m_metersLayout->takeAt(0)) {
		if (QWidget *w = it->widget()) w->deleteLater();
		delete it;
	}

	if (!m_bridge) return;
	const QVector<AudioMeterSnapshot> snaps = m_bridge->audioSnapshots();
	if (snaps.isEmpty()) {
		auto *empty = new QLabel("No se detectaron fuentes de audio activas. Pulsa 'Actualizar' cuando cargue tu escena.",
					 m_metersHost);
		empty->setObjectName("mutedText");
		empty->setWordWrap(true);
		m_metersLayout->addWidget(empty);
		return;
	}

	for (const AudioMeterSnapshot &s : snaps) {
		auto *card = new QFrame(m_metersHost);
		card->setObjectName("durianStrip");
		auto *cLay = new QVBoxLayout(card);
		cLay->setContentsMargins(9, 7, 9, 7);
		cLay->setSpacing(5);

		auto *topRow = new QHBoxLayout();
		topRow->setSpacing(6);
		auto *nameLbl = new QLabel(s.name, card);
		nameLbl->setObjectName("dockTitle");
		topRow->addWidget(nameLbl, 1);

		auto *dbLbl = new QLabel("-60.0 dB", card);
		dbLbl->setFont(ui::monoFont(8, QFont::Bold));
		dbLbl->setObjectName("mutedText");
		dbLbl->setFixedWidth(56);
		dbLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
		topRow->addWidget(dbLbl);
		cLay->addLayout(topRow);

		auto *vu = new VuBarWidget(card);
		vu->setLevels(s.peakDb, s.magDb, s.muted);
		cLay->addWidget(vu);

		auto *ctrlRow = new QHBoxLayout();
		ctrlRow->setSpacing(6);
		auto *muteBtn = new QPushButton(s.muted ? "Silenciado" : "Activo", card);
		muteBtn->setCheckable(true);
		muteBtn->setChecked(s.muted);
		muteBtn->setFixedWidth(78);
		ui::setWidgetRole(muteBtn, s.muted ? QStringLiteral("btnDanger") : QStringLiteral("btnQuiet"));
		connect(muteBtn, &QPushButton::clicked, this, [this, src = s.name]() {
			if (!m_bridge) return;
			m_bridge->executeAction(QJsonObject{{"action", "toggle_mute"}, {"source", src}});
		});
		ctrlRow->addWidget(muteBtn);

		auto *slider = new QSlider(Qt::Horizontal, card);
		slider->setRange(0, 100);
		slider->setValue(s.volumePct);
		connect(slider, &QSlider::sliderMoved, this, [this, src = s.name](int val) {
			if (!m_bridge) return;
			m_bridge->adjustVolume(QJsonObject{{"source", src}, {"volumePct", val}});
		});
		ctrlRow->addWidget(slider, 1);
		cLay->addLayout(ctrlRow);

		m_metersLayout->addWidget(card);
		m_meterRows.push_back(MeterRowUi{s.name, vu, dbLbl, muteBtn, slider});
	}
}

void StreamDeckDockWidget::tickMeters()
{
	if (!m_bridge || !isVisible()) return;
	const QVector<AudioMeterSnapshot> snaps = m_bridge->audioSnapshots();
	if (snaps.size() != m_meterRows.size()) {
		rebuildAudioMetersUi();
		return;
	}

	for (int i = 0; i < snaps.size(); ++i) {
		const AudioMeterSnapshot &s = snaps[i];
		MeterRowUi &row = m_meterRows[i];
		if (row.sourceName != s.name) {
			rebuildAudioMetersUi();
			return;
		}
		row.bar->setLevels(s.peakDb, s.magDb, s.muted);
		row.dbLabel->setText(s.muted ? QStringLiteral("MUTE")
					     : QStringLiteral("%1 dB").arg(static_cast<double>(s.peakDb), 0, 'f', 1));
		if (row.muteBtn->isChecked() != s.muted) {
			row.muteBtn->setChecked(s.muted);
			row.muteBtn->setText(s.muted ? QStringLiteral("Silenciado") : QStringLiteral("Activo"));
			ui::setWidgetRole(row.muteBtn, s.muted ? QStringLiteral("btnDanger") : QStringLiteral("btnQuiet"));
		}
		if (!row.volSlider->isSliderDown() && row.volSlider->value() != s.volumePct) {
			row.volSlider->setValue(s.volumePct);
		}
	}
}

void StreamDeckDockWidget::flashStatus(const QString &msg, bool isAlert)
{
	m_statusLabel->setStyleSheet(
		isAlert ? "background: #2C1518; color: #FFD8D9; border-top: 1px solid #E5484D; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;"
			: "background: #1C1D24; color: #F7E19C; border-top: 1px solid #D4A72C; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;");
	m_statusLabel->setText(msg);
	m_statusLabel->show();
	m_statusTimer->start(3600);
}

} // namespace durian
