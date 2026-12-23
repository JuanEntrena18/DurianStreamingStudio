/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Broadcast Macro Deck
    Custom QPainter tactile Stream-Deck keycaps, bank tabs (Directo/Chat/Escenas),
    live LED states, ad cooldowns & true responsive layout at any dock geometry
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "quick-actions-dock.hpp"
#include "durian-api-client.hpp"
#include "durian-ui-kit.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QFontMetrics>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLinearGradient>
#include <QMetaObject>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QSizePolicy>
#include <QVBoxLayout>

#include <algorithm>

namespace durian {

namespace {

struct AudioTargets {
	QString micName;
	QString desktopName;
};

bool probeAudioCb(void *param, obs_source_t *source)
{
	if (!source) return true;
	auto *out = static_cast<AudioTargets *>(param);
	if ((obs_source_get_output_flags(source) & OBS_SOURCE_AUDIO) == 0) return true;

	const char *id = obs_source_get_id(source);
	const char *name = obs_source_get_name(source);
	if (!id || !name) return true;

	const QString qId = QString::fromUtf8(id);
	const QString qName = QString::fromUtf8(name);

	if (out->micName.isEmpty() &&
	    (qId.contains("input", Qt::CaseInsensitive) || qName.contains("mic", Qt::CaseInsensitive) ||
	     qName.contains("micro", Qt::CaseInsensitive))) {
		out->micName = qName;
	} else if (out->desktopName.isEmpty() &&
		   (qId.contains("output", Qt::CaseInsensitive) || qName.contains("desktop", Qt::CaseInsensitive) ||
		    qName.contains("escritorio", Qt::CaseInsensitive) || qName.contains("audio", Qt::CaseInsensitive))) {
		out->desktopName = qName;
	}
	return true;
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// DeckPadButton — Custom QPainter Hardware Stream-Deck Keycap
// ─────────────────────────────────────────────────────────────────────────────

DeckPadButton::DeckPadButton(const QString &title, const QString &subLabel, const char *svgData,
			     const QColor &accentColor, DeckBank bank, QWidget *parent)
	: QAbstractButton(parent),
	  m_title(title),
	  m_subLabel(subLabel),
	  m_accent(accentColor),
	  m_ledColor(accentColor),
	  m_bank(bank)
{
	setCursor(Qt::PointingHandCursor);
	setFocusPolicy(Qt::StrongFocus);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	if (svgData) {
		m_icon = ui::svgIcon(svgData, m_accent, 20);
	}
}

void DeckPadButton::setTitleText(const QString &title)
{
	if (m_title != title) {
		m_title = title;
		update();
	}
}

void DeckPadButton::setSubLabel(const QString &sub)
{
	if (m_subLabel != sub) {
		m_subLabel = sub;
		update();
	}
}

void DeckPadButton::setSvgIcon(const char *svgData, const QColor &tint)
{
	if (svgData) {
		m_icon = ui::svgIcon(svgData, tint, 20);
		update();
	}
}

void DeckPadButton::setAccentColor(const QColor &color)
{
	if (m_accent != color) {
		m_accent = color;
		update();
	}
}

void DeckPadButton::setActiveLed(bool active, const QColor &ledColor)
{
	m_activeLed = active;
	if (ledColor.isValid()) {
		m_ledColor = ledColor;
	}
	update();
}

void DeckPadButton::setCompactMode(bool compact)
{
	if (m_compact != compact) {
		m_compact = compact;
		updateGeometry();
		update();
	}
}

QSize DeckPadButton::sizeHint() const
{
	return m_compact ? QSize(124, 38) : QSize(104, 68);
}

QSize DeckPadButton::minimumSizeHint() const
{
	return m_compact ? QSize(86, 36) : QSize(78, 62);
}

void DeckPadButton::enterEvent(QEnterEvent *event)
{
	QAbstractButton::enterEvent(event);
	m_hovered = true;
	update();
}

void DeckPadButton::leaveEvent(QEvent *event)
{
	QAbstractButton::leaveEvent(event);
	m_hovered = false;
	update();
}

void DeckPadButton::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	const bool pressed = isDown();
	const bool active = m_activeLed || isChecked();
	const bool enabled = isEnabled();
	const QColor stateCol = m_ledColor.isValid() ? m_ledColor : m_accent;

	QRectF r = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
	if (pressed) {
		r.translate(0.0, 1.0);
	}

	// Hardware keycap bevel surface
	QPainterPath cap;
	cap.addRoundedRect(r, 6.0, 6.0);

	QLinearGradient grad(r.topLeft(), r.bottomLeft());
	if (!enabled) {
		grad.setColorAt(0.0, QColor("#14161B"));
		grad.setColorAt(1.0, QColor("#121318"));
	} else if (active) {
		QColor topTint = stateCol.darker(420);
		QColor botTint = stateCol.darker(560);
		grad.setColorAt(0.0, topTint);
		grad.setColorAt(1.0, botTint);
	} else if (m_hovered) {
		grad.setColorAt(0.0, QColor("#232732"));
		grad.setColorAt(1.0, QColor("#1A1D25"));
	} else {
		grad.setColorAt(0.0, QColor("#1C1F27"));
		grad.setColorAt(1.0, QColor("#15171D"));
	}
	p.fillPath(cap, grad);

	// Subtle top keycap specular highlight
	if (enabled && !pressed) {
		p.setPen(QPen(QColor(255, 255, 255, active ? 32 : 16), 1.0));
		p.drawLine(QPointF(r.left() + 6, r.top() + 1.0), QPointF(r.right() - 6, r.top() + 1.0));
	}

	// Outer border
	QColor borderCol = !enabled ? QColor("#20232B")
				    : (active ? stateCol : (m_hovered ? QColor("#454B5E") : QColor("#282C38")));
	p.setPen(QPen(borderCol, active ? 1.4 : 1.0));
	p.drawPath(cap);

	// Bottom subtle semantic LED bar when active (hardware console look)
	if (active && enabled) {
		p.save();
		p.setClipPath(cap);
		p.fillRect(QRectF(r.left(), r.bottom() - 2.5, r.width(), 2.5), stateCol);
		p.restore();
	}

	// Top-right corner LED dot (lit when active, dim recessed LED when checkable/off)
	if (active || isCheckable()) {
		const QPointF ledPt(r.right() - 8.5, r.top() + 8.5);
		p.setPen(Qt::NoPen);
		if (active && enabled) {
			QColor glow = stateCol;
			glow.setAlpha(75);
			p.setBrush(glow);
			p.drawEllipse(ledPt, 5.0, 5.0);
			p.setBrush(stateCol);
			p.drawEllipse(ledPt, 2.7, 2.7);
		} else {
			p.setBrush(QColor("#2E3342"));
			p.drawEllipse(ledPt, 2.3, 2.3);
		}
	}

	const QColor ink = !enabled ? QColor("#565C6B") : (active ? QColor("#FFFFFF") : QColor("#ECEEF2"));
	const QColor subInk = !enabled ? QColor("#454A56") : (active ? stateCol.lighter(135) : QColor("#8E94A3"));

	if (m_compact) {
		// ── HORIZONTAL COMPACT STRIP MODE (Icon left + Title + Sub-label right) ──
		const int iconSz = 16;
		const QRect iconRect(static_cast<int>(r.left() + 9), static_cast<int>(r.center().y() - iconSz / 2.0),
				     iconSz, iconSz);
		if (!m_icon.isNull()) {
			m_icon.paint(&p, iconRect, Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
		}

		QFont tf = ui::uiFont(8, QFont::DemiBold);
		p.setFont(tf);
		p.setPen(ink);
		const qreal textL = iconRect.right() + 7.0;
		const qreal textR = r.right() - (active || isCheckable() ? 16.0 : 8.0);
		const QString elided =
			QFontMetrics(tf).elidedText(m_title, Qt::ElideRight, std::max(20, static_cast<int>(textR - textL)));
		p.drawText(QRectF(textL, r.top(), textR - textL, r.height()), Qt::AlignLeft | Qt::AlignVCenter, elided);
	} else {
		// ── VERTICAL STREAM-DECK KEYCAP MODE (Centered Icon + Title + Tabular Sub-label) ──
		const int iconSz = 20;
		const qreal iconY = m_subLabel.isEmpty() ? (r.top() + 13.0) : (r.top() + 9.0);
		const QRect iconRect(static_cast<int>(r.center().x() - iconSz / 2.0), static_cast<int>(iconY), iconSz,
				     iconSz);
		if (!m_icon.isNull()) {
			m_icon.paint(&p, iconRect, Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
		}

		QFont tf = ui::uiFont(8, QFont::DemiBold);
		p.setFont(tf);
		p.setPen(ink);
		const qreal padX = 6.0;
		const qreal titleW = std::max<qreal>(20.0, r.width() - padX * 2.0);
		const QString elidedTitle =
			QFontMetrics(tf).elidedText(m_title, Qt::ElideRight, static_cast<int>(titleW));
		const qreal titleY = iconRect.bottom() + 4.0;
		p.drawText(QRectF(r.left() + padX, titleY, titleW, 16.0), Qt::AlignCenter, elidedTitle);

		if (!m_subLabel.isEmpty()) {
			QFont sf = ui::monoFont(7, QFont::Normal);
			p.setFont(sf);
			p.setPen(subInk);
			const QString elidedSub =
				QFontMetrics(sf).elidedText(m_subLabel, Qt::ElideRight, static_cast<int>(titleW));
			p.drawText(QRectF(r.left() + padX, titleY + 14.0, titleW, 13.0), Qt::AlignCenter, elidedSub);
		}
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// QuickActionsDockWidget — Responsive Broadcast Macro Console
// ─────────────────────────────────────────────────────────────────────────────

QuickActionsDockWidget::QuickActionsDockWidget(DurianApiClient *api, std::function<void()> onToggleTransparentChat,
					       QWidget *parent)
	: QWidget(parent),
	  m_api(api),
	  m_onToggleTransparentChat(std::move(onToggleTransparentChat))
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 120);
	setStyleSheet(ui::consoleBaseStyleSheet());

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// ── 1. SLIM CONSOLE HEADER WITH BANK TABS + TITLE BAR TOGGLE ──
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(8, 6, 8, 6);
	hLay->setSpacing(4);

	const QVector<std::pair<DeckBank, QString>> banks = {
		{DeckBank::All, "Todos"},
		{DeckBank::Broadcast, "Directo"},
		{DeckBank::Chat, "Chat"},
		{DeckBank::Scenes, "Escenas"},
	};
	for (const auto &b : banks) {
		auto *btn = new QPushButton(b.second, header);
		btn->setObjectName("segBtn");
		btn->setCheckable(true);
		btn->setChecked(b.first == m_activeBank);
		connect(btn, &QPushButton::clicked, this, [this, bank = b.first, btn]() {
			m_activeBank = bank;
			for (QPushButton *x : m_bankBtns) x->setChecked(x == btn);
			if (bank == DeckBank::Scenes) {
				refreshScenePads();
			}
			rebuildGrid();
		});
		m_bankBtns.push_back(btn);
		hLay->addWidget(btn);
	}
	hLay->addStretch(1);

	auto *titleToggle = new QPushButton("Título", header);
	titleToggle->setObjectName("btnQuiet");
	titleToggle->setCheckable(true);
	titleToggle->setToolTip("Mostrar u ocultar barra de título rápido (Twitch + YouTube)");
	connect(titleToggle, &QPushButton::toggled, this, [this](bool on) { m_titleBar->setVisible(on); });
	hLay->addWidget(titleToggle);
	outer->addWidget(header);

	// ── 2. COLLAPSIBLE QUICK TITLE BAR ──
	m_titleBar = new QWidget(this);
	m_titleBar->setObjectName("durianHeader");
	auto *titleRow = new QHBoxLayout(m_titleBar);
	titleRow->setContentsMargins(8, 5, 8, 6);
	titleRow->setSpacing(6);
	m_titleEdit = new QLineEdit(m_titleBar);
	m_titleEdit->setPlaceholderText("Cambiar título en Twitch y YouTube");
	connect(m_titleEdit, &QLineEdit::returnPressed, this, &QuickActionsDockWidget::updateQuickTitle);
	titleRow->addWidget(m_titleEdit, 1);

	auto *applyTitleBtn = new QPushButton("Guardar", m_titleBar);
	applyTitleBtn->setObjectName("btnAccent");
	connect(applyTitleBtn, &QPushButton::clicked, this, &QuickActionsDockWidget::updateQuickTitle);
	titleRow->addWidget(applyTitleBtn);
	m_titleBar->hide();
	outer->addWidget(m_titleBar);

	// ── 3. SCROLLABLE RESPONSIVE PAD DECK ──
	m_scroll = new QScrollArea(this);
	m_scroll->setWidgetResizable(true);
	m_scroll->setFrameShape(QFrame::NoFrame);
	m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	m_gridContainer = new QWidget(m_scroll);
	m_gridContainer->setProperty("durianRoot", true);
	auto *containerLay = new QVBoxLayout(m_gridContainer);
	containerLay->setContentsMargins(8, 8, 8, 8);
	containerLay->setSpacing(0);

	m_btnGrid = new QGridLayout();
	m_btnGrid->setContentsMargins(0, 0, 0, 0);
	m_btnGrid->setSpacing(6);
	containerLay->addLayout(m_btnGrid);
	containerLay->addStretch(1);

	m_scroll->setWidget(m_gridContainer);
	outer->addWidget(m_scroll, 1);

	auto makePad = [&](const QString &title, const QString &sub, const char *svg, const QColor &accent, DeckBank bank,
			   bool checkable = false) {
		auto *pad = new DeckPadButton(title, sub, svg, accent, bank, m_gridContainer);
		pad->setCheckable(checkable);
		m_fixedPads.push_back(pad);
		return pad;
	};

	// ── BROADCAST / OBS BANK ──
	m_recPad = makePad("Grabar", "Listo", ui::icons::kRecord, QColor("#E5484D"), DeckBank::Broadcast);
	connect(m_recPad, &QAbstractButton::clicked, this, [this]() {
		if (obs_frontend_recording_active()) {
			obs_frontend_recording_stop();
			flashStatus("Grabación detenida");
		} else {
			obs_frontend_recording_start();
			flashStatus("Grabación iniciada");
		}
	});

	m_replayPad = makePad("Clip", "Replay", ui::icons::kBolt, QColor("#4EA1F3"), DeckBank::Broadcast);
	connect(m_replayPad, &QAbstractButton::clicked, this, [this]() {
		if (obs_frontend_replay_buffer_active()) {
			obs_frontend_replay_buffer_save();
			flashStatus("Clip guardado desde Replay Buffer");
		} else {
			obs_frontend_replay_buffer_start();
			flashStatus("Replay Buffer activado");
		}
	});

	m_micPad = makePad("Micrófono", "Activo", ui::icons::kMicOn, QColor("#2EB67D"), DeckBank::Broadcast);
	connect(m_micPad, &QAbstractButton::clicked, this, [this]() {
		if (m_micSourceName.isEmpty()) {
			flashStatus("No se encontró fuente de micrófono", true);
			return;
		}
		if (obs_source_t *src = obs_get_source_by_name(m_micSourceName.toUtf8().constData())) {
			const bool nextMuted = !obs_source_muted(src);
			obs_source_set_muted(src, nextMuted);
			obs_source_release(src);
			flashStatus(nextMuted ? "Micrófono silenciado" : "Micrófono activo", nextMuted);
			syncObsStates();
		}
	});

	m_desktopPad = makePad("Audio PC", "Activo", ui::icons::kSpeakerOn, QColor("#2EB67D"), DeckBank::Broadcast);
	connect(m_desktopPad, &QAbstractButton::clicked, this, [this]() {
		if (m_desktopSourceName.isEmpty()) {
			flashStatus("No se encontró fuente de audio de escritorio", true);
			return;
		}
		if (obs_source_t *src = obs_get_source_by_name(m_desktopSourceName.toUtf8().constData())) {
			const bool nextMuted = !obs_source_muted(src);
			obs_source_set_muted(src, nextMuted);
			obs_source_release(src);
			flashStatus(nextMuted ? "Audio PC silenciado" : "Audio PC activo", nextMuted);
			syncObsStates();
		}
	});

	m_studioPad = makePad("Estudio", "OFF", ui::icons::kSliders, QColor("#D4A72C"), DeckBank::Broadcast, true);
	connect(m_studioPad, &QAbstractButton::clicked, this, [this]() {
		const bool next = !obs_frontend_preview_program_mode_active();
		obs_frontend_set_preview_program_mode(next);
		flashStatus(next ? "Modo estudio activado" : "Modo estudio desactivado");
		syncObsStates();
	});

	m_transitionPad = makePad("Transición", "Estudio", ui::icons::kSwap, QColor("#D4A72C"), DeckBank::Broadcast);
	connect(m_transitionPad, &QAbstractButton::clicked, this, [this]() {
		if (!obs_frontend_preview_program_mode_active()) {
			flashStatus("Activa Modo estudio para usar Transición");
			return;
		}
		obs_frontend_preview_program_trigger_transition();
		flashStatus("Transición ejecutada");
	});

	auto *chatFloat = makePad("Chat HUD", "Ctrl+Shift+T", ui::icons::kChat, QColor("#4EA1F3"), DeckBank::Broadcast);
	connect(chatFloat, &QAbstractButton::clicked, this, [this]() {
		if (m_onToggleTransparentChat) m_onToggleTransparentChat();
		flashStatus("Chat transparente alternado");
	});

	auto *markerPad = makePad("Marcador", "Twitch", ui::icons::kFlag, QColor("#4EA1F3"), DeckBank::Broadcast);
	connect(markerPad, &QAbstractButton::clicked, this,
		[this]() { sendChatCommand("/marker Durian Studio", "Marcador guardado en Twitch"); });

	m_ad30Pad = makePad("Anuncio", "30s", ui::icons::kTv, QColor("#D4A72C"), DeckBank::Broadcast);
	connect(m_ad30Pad, &QAbstractButton::clicked, this, [this]() { triggerAd(30); });

	m_ad60Pad = makePad("Anuncio", "60s", ui::icons::kTv, QColor("#D4A72C"), DeckBank::Broadcast);
	connect(m_ad60Pad, &QAbstractButton::clicked, this, [this]() { triggerAd(60); });

	// ── CHAT / MODERATION BANK ──
	m_emotePad = makePad("Emotes", "OFF", ui::icons::kSmile, QColor("#2EB67D"), DeckBank::Chat, true);
	connect(m_emotePad, &QAbstractButton::toggled, this, [this](bool on) {
		m_emotePad->setSubLabel(on ? "ON" : "OFF");
		m_emotePad->setActiveLed(on, QColor("#2EB67D"));
		sendChatCommand(on ? "/emoteonly" : "/emoteonlyoff", on ? "Solo emotes activado" : "Solo emotes desactivado");
	});

	m_slowPad = makePad("Modo lento", "15s", ui::icons::kClock, QColor("#2EB67D"), DeckBank::Chat, true);
	connect(m_slowPad, &QAbstractButton::toggled, this, [this](bool on) {
		m_slowPad->setSubLabel(on ? "15s ON" : "15s");
		m_slowPad->setActiveLed(on, QColor("#2EB67D"));
		sendChatCommand(on ? "/slow 15" : "/slowoff", on ? "Modo lento (15s) activado" : "Modo lento desactivado");
	});

	m_followersPad = makePad("Seguidores", "10m", ui::icons::kHeart, QColor("#2EB67D"), DeckBank::Chat, true);
	connect(m_followersPad, &QAbstractButton::toggled, this, [this](bool on) {
		m_followersPad->setSubLabel(on ? "10m ON" : "10m");
		m_followersPad->setActiveLed(on, QColor("#2EB67D"));
		sendChatCommand(on ? "/followers 10m" : "/followersoff",
				on ? "Solo seguidores activado" : "Solo seguidores desactivado");
	});

	m_subsPad = makePad("Solo Subs", "OFF", ui::icons::kStar, QColor("#D4A72C"), DeckBank::Chat, true);
	connect(m_subsPad, &QAbstractButton::toggled, this, [this](bool on) {
		m_subsPad->setSubLabel(on ? "ON" : "OFF");
		m_subsPad->setActiveLed(on, QColor("#D4A72C"));
		sendChatCommand(on ? "/subscribers" : "/subscribersoff", on ? "Solo subs activado" : "Solo subs desactivado");
	});

	m_shieldPad = makePad("Escudo", "Pánico", ui::icons::kShield, QColor("#E5484D"), DeckBank::Chat, true);
	connect(m_shieldPad, &QAbstractButton::clicked, this, &QuickActionsDockWidget::triggerShieldMode);

	auto *clearChat = makePad("Limpiar", "/clear", ui::icons::kTrash, QColor("#E5484D"), DeckBank::Chat);
	connect(clearChat, &QAbstractButton::clicked, this,
		[this]() { sendChatCommand("/clear", "Chat limpiado en Twitch"); });

	// ── 4. STATUS TOAST ──
	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->setWordWrap(true);
	m_statusLabel->hide();
	outer->addWidget(m_statusLabel);

	m_statusClearTimer = new QTimer(this);
	m_statusClearTimer->setSingleShot(true);
	connect(m_statusClearTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	m_adTimer = new QTimer(this);
	m_adTimer->setInterval(1000);
	connect(m_adTimer, &QTimer::timeout, this, &QuickActionsDockWidget::onAdCooldownTick);

	m_obsSyncTimer = new QTimer(this);
	m_obsSyncTimer->setInterval(4000);
	connect(m_obsSyncTimer, &QTimer::timeout, this, &QuickActionsDockWidget::syncObsStates);
	m_obsSyncTimer->start();

	obs_frontend_add_event_callback(&QuickActionsDockWidget::onObsFrontendEvent, this);

	refreshScenePads();
	syncObsStates();
	rebuildGrid();
}

QuickActionsDockWidget::~QuickActionsDockWidget()
{
	obs_frontend_remove_event_callback(&QuickActionsDockWidget::onObsFrontendEvent, this);
}

void QuickActionsDockWidget::onObsFrontendEvent(enum obs_frontend_event event, void *data)
{
	auto *self = static_cast<QuickActionsDockWidget *>(data);
	if (!self) return;
	switch (event) {
	case OBS_FRONTEND_EVENT_RECORDING_STARTED:
	case OBS_FRONTEND_EVENT_RECORDING_STOPPED:
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED:
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED:
	case OBS_FRONTEND_EVENT_STUDIO_MODE_ENABLED:
	case OBS_FRONTEND_EVENT_STUDIO_MODE_DISABLED:
		QMetaObject::invokeMethod(self, [self]() { self->syncObsStates(); }, Qt::QueuedConnection);
		break;
	case OBS_FRONTEND_EVENT_SCENE_CHANGED:
	case OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED:
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
	case OBS_FRONTEND_EVENT_PREVIEW_SCENE_CHANGED:
		QMetaObject::invokeMethod(
			self,
			[self]() {
				self->refreshScenePads();
				if (self->m_activeBank == DeckBank::Scenes) {
					self->rebuildGrid();
				}
			},
			Qt::QueuedConnection);
		break;
	default:
		break;
	}
}

void QuickActionsDockWidget::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	const int w = event->size().width();
	const int h = event->size().height();
	const bool compact = (h < 220 && w >= 420);
	const int targetPadW = compact ? 116 : 96;
	const int cols = std::clamp((w - 24) / targetPadW, 2, 8);

	if (cols != m_lastCols || compact != m_lastCompact) {
		m_lastCols = cols;
		m_lastCompact = compact;
		rebuildGrid();
	}
}

void QuickActionsDockWidget::rebuildGrid()
{
	const int w = std::max(210, width());
	const int h = std::max(120, height());
	const bool compact = (h < 220 && w >= 420);
	const int targetPadW = compact ? 116 : 96;
	const int cols = std::clamp((w - 24) / targetPadW, 2, 8);
	m_lastCols = cols;
	m_lastCompact = compact;

	while (QLayoutItem *item = m_btnGrid->takeAt(0)) {
		delete item;
	}

	QVector<DeckPadButton *> visiblePads;
	if (m_activeBank == DeckBank::Scenes) {
		for (DeckPadButton *p : m_fixedPads) p->hide();
		for (DeckPadButton *p : m_scenePads) {
			p->setCompactMode(compact);
			p->show();
			visiblePads.push_back(p);
		}
	} else {
		for (DeckPadButton *p : m_scenePads) p->hide();
		for (DeckPadButton *p : m_fixedPads) {
			const bool match = (m_activeBank == DeckBank::All) || (p->bank() == m_activeBank);
			p->setCompactMode(compact);
			p->setVisible(match);
			if (match) visiblePads.push_back(p);
		}
	}

	for (int i = 0; i < visiblePads.size(); ++i) {
		m_btnGrid->addWidget(visiblePads[i], i / cols, i % cols);
	}
	for (int c = 0; c < 8; ++c) {
		m_btnGrid->setColumnStretch(c, c < cols ? 1 : 0);
	}
}

void QuickActionsDockWidget::refreshScenePads()
{
	QString programName;
	if (obs_source_t *cur = obs_frontend_get_current_scene()) {
		programName = QString::fromUtf8(obs_source_get_name(cur));
		obs_source_release(cur);
	}
	QString previewName;
	if (obs_frontend_preview_program_mode_active()) {
		if (obs_source_t *prev = obs_frontend_get_current_preview_scene()) {
			previewName = QString::fromUtf8(obs_source_get_name(prev));
			obs_source_release(prev);
		}
	}

	char **names = obs_frontend_get_scene_names();
	if (!names) return;
	QStringList scenes;
	for (char **p = names; *p != nullptr; ++p) {
		scenes.push_back(QString::fromUtf8(*p));
	}
	bfree(names);

	const QString sig = programName + "|" + previewName + "|" + scenes.join(";");
	if (sig == m_lastSceneSignature) return;
	m_lastSceneSignature = sig;

	for (DeckPadButton *p : m_scenePads) {
		m_btnGrid->removeWidget(p);
		p->deleteLater();
	}
	m_scenePads.clear();

	for (const QString &sc : scenes) {
		const bool isProgram = (sc == programName);
		const bool isPreview = (!isProgram && sc == previewName);
		const QColor col = isProgram ? QColor("#E5484D") : (isPreview ? QColor("#D4A72C") : QColor("#8E94A3"));
		const QString sub = isProgram ? QStringLiteral("Programa")
					      : (isPreview ? QStringLiteral("Previo") : QStringLiteral("Escena"));

		auto *pad = new DeckPadButton(sc, sub, ui::icons::kLayers, col, DeckBank::Scenes, m_gridContainer);
		pad->setActiveLed(isProgram || isPreview, col);
		pad->setVisible(m_activeBank == DeckBank::Scenes);
		connect(pad, &QAbstractButton::clicked, this, [this, sc]() {
			if (obs_source_t *target = obs_get_source_by_name(sc.toUtf8().constData())) {
				if (obs_frontend_preview_program_mode_active()) {
					obs_frontend_set_current_preview_scene(target);
					flashStatus("Vista previa: " + sc);
				} else {
					obs_frontend_set_current_scene(target);
					flashStatus("Escena activa: " + sc);
				}
				obs_source_release(target);
			}
		});
		m_scenePads.push_back(pad);
	}
}

void QuickActionsDockWidget::syncObsStates()
{
	const bool rec = obs_frontend_recording_active();
	m_recPad->setTitleText(rec ? QStringLiteral("Parar REC") : QStringLiteral("Grabar"));
	m_recPad->setSubLabel(rec ? QStringLiteral("Grabando") : QStringLiteral("Listo"));
	m_recPad->setSvgIcon(rec ? ui::icons::kStop : ui::icons::kRecord, rec ? QColor("#FFFFFF") : QColor("#E5484D"));
	m_recPad->setActiveLed(rec, QColor("#E5484D"));

	const bool rep = obs_frontend_replay_buffer_active();
	m_replayPad->setTitleText(rep ? QStringLiteral("Guardar Clip") : QStringLiteral("Replay"));
	m_replayPad->setSubLabel(rep ? QStringLiteral("Activo") : QStringLiteral("Activar"));
	m_replayPad->setActiveLed(rep, QColor("#4EA1F3"));

	const bool studio = obs_frontend_preview_program_mode_active();
	m_studioPad->setChecked(studio);
	m_studioPad->setSubLabel(studio ? QStringLiteral("ON") : QStringLiteral("OFF"));
	m_studioPad->setActiveLed(studio, QColor("#D4A72C"));
	m_transitionPad->setEnabled(studio);

	AudioTargets audio;
	obs_enum_sources(probeAudioCb, &audio);
	m_micSourceName = audio.micName;
	m_desktopSourceName = audio.desktopName;

	auto syncAudioPad = [](DeckPadButton *pad, const QString &srcName, const char *onIcon, const char *muteIcon) {
		if (srcName.isEmpty()) {
			pad->setEnabled(false);
			pad->setSubLabel(QStringLiteral("Sin fuente"));
			return;
		}
		pad->setEnabled(true);
		if (obs_source_t *src = obs_get_source_by_name(srcName.toUtf8().constData())) {
			const bool muted = obs_source_muted(src);
			obs_source_release(src);
			pad->setSubLabel(muted ? QStringLiteral("Silenciado") : QStringLiteral("Activo"));
			pad->setSvgIcon(muted ? muteIcon : onIcon, muted ? QColor("#FFFFFF") : QColor("#2EB67D"));
			pad->setActiveLed(muted, QColor("#E5484D"));
		}
	};
	syncAudioPad(m_micPad, m_micSourceName, ui::icons::kMicOn, ui::icons::kMicOff);
	syncAudioPad(m_desktopPad, m_desktopSourceName, ui::icons::kSpeakerOn, ui::icons::kSpeakerOff);
}

void QuickActionsDockWidget::triggerAd(int seconds)
{
	if (m_adCooldownSec > 0) {
		flashStatus(QStringLiteral("Anuncio en curso (%1s restantes)").arg(m_adCooldownSec));
		return;
	}
	sendChatCommand(QStringLiteral("/commercial %1").arg(seconds),
			QStringLiteral("Anuncio de %1s lanzado").arg(seconds));
	m_adCooldownSec = seconds;
	m_ad30Pad->setActiveLed(true, QColor("#D4A72C"));
	m_ad60Pad->setActiveLed(true, QColor("#D4A72C"));
	m_adTimer->start();
	onAdCooldownTick();
}

void QuickActionsDockWidget::onAdCooldownTick()
{
	if (m_adCooldownSec > 0) {
		const QString rem = QStringLiteral("%1s").arg(m_adCooldownSec);
		m_ad30Pad->setSubLabel(rem);
		m_ad60Pad->setSubLabel(rem);
		--m_adCooldownSec;
	} else {
		m_adTimer->stop();
		m_ad30Pad->setSubLabel("30s");
		m_ad60Pad->setSubLabel("60s");
		m_ad30Pad->setActiveLed(false);
		m_ad60Pad->setActiveLed(false);
	}
}

void QuickActionsDockWidget::triggerShieldMode()
{
	m_shieldActive = !m_shieldActive;
	m_shieldPad->setChecked(m_shieldActive);
	m_shieldPad->setSubLabel(m_shieldActive ? QStringLiteral("ACTIVO") : QStringLiteral("Pánico"));
	m_shieldPad->setActiveLed(m_shieldActive, QColor("#E5484D"));

	if (m_shieldActive) {
		sendChatCommand("/followers 30m", "Modo Escudo activado (Seguidores 30m + Lento + Clear)");
		sendChatCommand("/slow 30", QString());
		sendChatCommand("/clear", QString());
	} else {
		sendChatCommand("/followersoff", "Modo Escudo desactivado");
		sendChatCommand("/slowoff", QString());
	}
}

void QuickActionsDockWidget::flashStatus(const QString &msg, bool isAlert)
{
	if (msg.isEmpty()) return;
	m_statusLabel->setStyleSheet(
		isAlert ? "background: #2C1518; color: #FFD8D9; border-top: 1px solid #E5484D; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;"
			: "background: #1C1D24; color: #F7E19C; border-top: 1px solid #D4A72C; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;");
	m_statusLabel->setText(msg);
	m_statusLabel->show();
	m_statusClearTimer->start(2500);
}

void QuickActionsDockWidget::sendChatCommand(const QString &cmd, const QString &feedbackLabel)
{
	if (!m_api || !m_api->isEngineReady()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	QJsonObject body;
	body["text"] = cmd;

	QNetworkReply *reply = m_api->postJson(QStringLiteral("/chat/send"), body);
	connect(reply, &QNetworkReply::finished, this, [this, reply, feedbackLabel]() {
		if (reply->error() == QNetworkReply::NoError) {
			if (!feedbackLabel.isEmpty()) flashStatus(feedbackLabel);
		} else {
			flashStatus("Conecta tu canal en Configuración primero", true);
		}
		reply->deleteLater();
	});
}

void QuickActionsDockWidget::updateQuickTitle()
{
	const QString title = m_titleEdit->text().trimmed();
	if (title.isEmpty() || !m_api || !m_api->isEngineReady()) return;

	const QJsonObject payload{{"title", title}};
	auto sendPut = [&](const QString &path) {
		QNetworkReply *r = m_api->putJson(path, payload);
		connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
	};

	sendPut(QStringLiteral("/hud/stream/info"));
	sendPut(QStringLiteral("/youtube/broadcast/info"));
	m_titleEdit->clear();
	flashStatus("Título actualizado en Twitch y YouTube");
}

} // namespace durian
