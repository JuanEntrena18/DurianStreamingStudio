/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Per-Pixel Alpha Transparent Chat
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "transparent-chat.hpp"
#include "durian-api-client.hpp"
#include "tts-engine.hpp"

#include <obs.h>

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <algorithm>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace durian {

namespace {
constexpr int kDurianClickThroughHotkeyId = 0xD041;
constexpr int kMaxOverlayMessages = 35;
} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// ChatCanvasWidget — Per-Pixel Alpha QPainter Renderer (3 Professional Styles)
// ─────────────────────────────────────────────────────────────────────────────

ChatCanvasWidget::ChatCanvasWidget(QWidget *parent) : QWidget(parent)
{
	setAttribute(Qt::WA_TranslucentBackground, true);
	setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void ChatCanvasWidget::addItem(const OverlayChatItem &item)
{
	m_items.push_back(item);
	while (m_items.size() > kMaxOverlayMessages) {
		m_items.removeFirst();
	}
	update();
}

void ChatCanvasWidget::setVisualStyle(ChatVisualStyle style)
{
	m_style = style;
	update();
}

void ChatCanvasWidget::setFontSizePx(int px)
{
	m_fontSizePx = std::clamp(px, 11, 26);
	update();
}

void ChatCanvasWidget::setCardOpacity(int percent)
{
	m_cardOpacity = std::clamp(percent, 0, 95);
	update();
}

void ChatCanvasWidget::setFadeSeconds(int seconds)
{
	m_fadeSeconds = std::max(0, seconds);
	update();
}

void ChatCanvasWidget::setEditChromeVisible(bool visible)
{
	m_editChromeVisible = visible;
	update();
}

bool ChatCanvasWidget::hasActiveFade(qint64 nowMs) const
{
	if (m_fadeSeconds <= 0 || m_items.isEmpty()) {
		return false;
	}
	const qint64 fadeTotalMs = static_cast<qint64>(m_fadeSeconds) * 1000;
	for (const OverlayChatItem &it : m_items) {
		if ((nowMs - it.timestampMs) <= fadeTotalMs + 250) {
			return true;
		}
	}
	return false;
}

double ChatCanvasWidget::computeItemAlpha(const OverlayChatItem &item, qint64 nowMs) const
{
	if (m_fadeSeconds <= 0) {
		return 1.0;
	}
	const qint64 ageMs = nowMs - item.timestampMs;
	const qint64 fadeTotalMs = static_cast<qint64>(m_fadeSeconds) * 1000;
	if (ageMs <= fadeTotalMs - 1400) {
		return 1.0;
	}
	if (ageMs >= fadeTotalMs) {
		return 0.0;
	}
	return static_cast<double>(fadeTotalMs - ageMs) / 1400.0;
}

void ChatCanvasWidget::drawOutlinedText(QPainter &p, const QRectF &rect, int flags, const QString &text,
					const QColor &color, double opacity) const
{
	QColor shadow(0, 0, 0, static_cast<int>(225 * opacity));
	p.setPen(shadow);
	p.drawText(rect.translated(1.2, 1.2), flags, text);
	p.drawText(rect.translated(-0.8, 0.0), flags, text);
	p.drawText(rect.translated(0.8, 0.0), flags, text);
	p.drawText(rect.translated(0.0, -0.8), flags, text);
	p.drawText(rect.translated(0.0, 0.8), flags, text);

	QColor fg = color;
	fg.setAlpha(static_cast<int>(fg.alpha() * opacity));
	p.setPen(fg);
	p.drawText(rect, flags, text);
}

void ChatCanvasWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setRenderHint(QPainter::TextAntialiasing, true);

	const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
	const int w = width();
	const int h = height();

	// Collect visible items (newest at bottom, flowing upward)
	QVector<std::pair<const OverlayChatItem *, double>> visible;
	for (int i = m_items.size() - 1; i >= 0; --i) {
		const double alpha = computeItemAlpha(m_items[i], nowMs);
		if (alpha > 0.01) {
			visible.push_back({&m_items[i], alpha});
		}
	}

	if (visible.isEmpty()) {
		if (m_editChromeVisible) {
			QFont hintFont("Segoe UI", 10);
			hintFont.setWeight(QFont::DemiBold);
			p.setFont(hintFont);
			const QRectF box(16, h / 2.0 - 34, w - 32, 68);
			p.setPen(QPen(QColor(139, 92, 246, 130), 1));
			p.setBrush(QColor(10, 9, 22, 175));
			p.drawRoundedRect(box, 10, 10);
			p.setPen(QColor(226, 232, 240));
			p.drawText(box.adjusted(10, 8, -10, -8), Qt::AlignCenter | Qt::TextWordWrap,
				   "Chat Transparente Nativo listo\nPulsa '+' para previsualizar estilos o Ctrl+Shift+T para modo juego");
		}
		return;
	}

	QFont bodyFont("Segoe UI");
	bodyFont.setPixelSize(m_fontSizePx);
	QFont authorFont("Segoe UI");
	authorFont.setPixelSize(m_fontSizePx);
	authorFont.setWeight(QFont::Bold);
	QFont badgeFont("Segoe UI");
	badgeFont.setPixelSize(std::max(9, m_fontSizePx - 4));
	badgeFont.setWeight(QFont::ExtraBold);

	const QFontMetrics bodyFm(bodyFont);
	const QFontMetrics authorFm(authorFont);
	const QFontMetrics badgeFm(badgeFont);

	int cursorY = h - 8;
	const int sideMargin = 8;
	const int contentW = std::max(120, w - sideMargin * 2);

	for (const auto &entry : visible) {
		const OverlayChatItem &item = *entry.first;
		const double alpha = entry.second;

		const QString platLabel = item.platform == "youtube" ? "YT" : item.platform == "event" ? "★" : "TW";
		const QColor platBg = item.platform == "youtube" ? QColor(255, 0, 51)
				      : item.platform == "event" ? item.accentColor
								 : QColor(145, 70, 255);

		if (m_style == ChatVisualStyle::Compact) {
			// ── STYLE 3: COMPACTO (Single-line dense broadcast strip) ──
			const QString prefix = QString("[%1] %2: ").arg(platLabel, item.author);
			const int prefixW = authorFm.horizontalAdvance(prefix) + 6;
			const int textAvailW = std::max(60, contentW - 18 - prefixW);
			const QRect textBounds = bodyFm.boundingRect(0, 0, textAvailW, 400, Qt::TextWordWrap, item.text);
			const int rowH = std::max(bodyFm.height() + 8, textBounds.height() + 8);

			cursorY -= rowH;
			if (cursorY < 2) break;

			const QRectF bgRect(sideMargin, cursorY, contentW, rowH);
			const int bgAlpha = static_cast<int>((m_cardOpacity * 2.15) * alpha);
			if (bgAlpha > 2) {
				p.setPen(Qt::NoPen);
				p.setBrush(QColor(8, 7, 18, std::clamp(bgAlpha, 0, 240)));
				p.drawRoundedRect(bgRect, 5, 5);
			}

			// Thin left accent
			QColor barCol = item.isSuperChat || item.isEvent ? item.accentColor : platBg;
			barCol.setAlpha(static_cast<int>(235 * alpha));
			p.setBrush(barCol);
			p.setPen(Qt::NoPen);
			p.drawRoundedRect(QRectF(sideMargin, cursorY + 2, 3, rowH - 4), 1.5, 1.5);

			p.setFont(authorFont);
			drawOutlinedText(p, QRectF(sideMargin + 9, cursorY + 4, prefixW, rowH - 6),
					 Qt::AlignLeft | Qt::AlignTop, prefix, item.authorColor, alpha);

			p.setFont(bodyFont);
			drawOutlinedText(p, QRectF(sideMargin + 9 + prefixW, cursorY + 4, textAvailW, rowH - 6),
					 Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, item.text,
					 QColor(248, 250, 252), alpha);

			cursorY -= 3;
			continue;
		}

		// ── STYLE 1 (TextPro) & STYLE 2 (GlassCards) ──
		const int padX = (m_style == ChatVisualStyle::GlassCards) ? 11 : 4;
		const int padY = (m_style == ChatVisualStyle::GlassCards) ? 7 : 3;
		const int innerW = std::max(80, contentW - padX * 2 - 4);

		const int headerH = std::max(authorFm.height(), badgeFm.height() + 4);
		const QRect msgRect = bodyFm.boundingRect(0, 0, innerW, 600, Qt::TextWordWrap, item.text);
		const int cardH = padY * 2 + headerH + 3 + msgRect.height();

		cursorY -= cardH;
		if (cursorY < 2) break;

		const QRectF cardRect(sideMargin, cursorY, contentW, cardH);

		if (m_style == ChatVisualStyle::GlassCards) {
			const int bgAlpha = static_cast<int>((m_cardOpacity * 2.55) * alpha);
			QColor cardBg = item.isSuperChat ? QColor(45, 24, 12, std::clamp(bgAlpha + 35, 0, 245))
					: item.isEvent   ? QColor(22, 16, 44, std::clamp(bgAlpha + 30, 0, 245))
							 : QColor(10, 9, 22, std::clamp(bgAlpha, 0, 245));
			p.setBrush(cardBg);
			p.setPen(QPen(QColor(255, 255, 255, static_cast<int>(24 * alpha)), 1));
			p.drawRoundedRect(cardRect, 9, 9);

			// Crisp 3px left platform / SuperChat accent
			QColor barCol = (item.isSuperChat || item.isEvent) ? item.accentColor : platBg;
			barCol.setAlpha(static_cast<int>(255 * alpha));
			p.setBrush(barCol);
			p.setPen(Qt::NoPen);
			p.drawRoundedRect(QRectF(sideMargin, cursorY + 4, 3.5, cardH - 8), 2, 2);
		}

		// Header row: Platform badge + optional SuperChat/Event badge + Author
		qreal x = sideMargin + padX + (m_style == ChatVisualStyle::GlassCards ? 4 : 0);
		const qreal yHeader = cursorY + padY;

		// Platform pill
		const int platW = badgeFm.horizontalAdvance(platLabel) + 10;
		const int pillH = badgeFm.height() + 4;
		QColor pBg = platBg;
		pBg.setAlpha(static_cast<int>(235 * alpha));
		p.setBrush(pBg);
		p.setPen(Qt::NoPen);
		p.drawRoundedRect(QRectF(x, yHeader + (headerH - pillH) / 2.0, platW, pillH), 4, 4);
		p.setFont(badgeFont);
		p.setPen(QColor(255, 255, 255, static_cast<int>(255 * alpha)));
		p.drawText(QRectF(x, yHeader + (headerH - pillH) / 2.0, platW, pillH), Qt::AlignCenter, platLabel);
		x += platW + 6;

		// Optional badge (Super Chat / Event)
		if (!item.badgeText.isEmpty()) {
			const int bW = badgeFm.horizontalAdvance(item.badgeText) + 10;
			QColor bBg = item.accentColor;
			bBg.setAlpha(static_cast<int>(240 * alpha));
			p.setBrush(bBg);
			p.setPen(Qt::NoPen);
			p.drawRoundedRect(QRectF(x, yHeader + (headerH - pillH) / 2.0, bW, pillH), 4, 4);
			p.setFont(badgeFont);
			p.setPen(QColor(10, 9, 20, static_cast<int>(255 * alpha)));
			p.drawText(QRectF(x, yHeader + (headerH - pillH) / 2.0, bW, pillH), Qt::AlignCenter,
				   item.badgeText);
			x += bW + 6;
		}

		// Author name
		p.setFont(authorFont);
		drawOutlinedText(p, QRectF(x, yHeader, cardRect.right() - x - padX, headerH),
				 Qt::AlignLeft | Qt::AlignVCenter, item.author, item.authorColor, alpha);

		// Message body (100% crisp outlined text)
		p.setFont(bodyFont);
		const qreal textX = sideMargin + padX + (m_style == ChatVisualStyle::GlassCards ? 4 : 0);
		drawOutlinedText(p, QRectF(textX, yHeader + headerH + 3, innerW, msgRect.height() + 4),
				 Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, item.text, QColor(248, 250, 252),
				 alpha);

		cursorY -= (m_style == ChatVisualStyle::GlassCards) ? 6 : 5;
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// TransparentChatWindow — Frameless Native Qt 6 + Win32 Click-Through Overlay
// ─────────────────────────────────────────────────────────────────────────────

TransparentChatWindow::TransparentChatWindow(DurianApiClient *api, QWidget *parent)
	: QWidget(parent),
	  m_api(api)
{
	setWindowTitle("Durian · Chat Transparente");
	setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
	setAttribute(Qt::WA_TranslucentBackground, true);
	setMinimumSize(300, 240);
	resize(420, 560);

	auto *rootLayout = new QVBoxLayout(this);
	rootLayout->setContentsMargins(0, 0, 0, 0);
	rootLayout->setSpacing(0);

	// Compact single Edit-Mode toolbar (auto-hides completely in Game Mode / Click-Through!)
	m_toolbar = new QWidget(this);
	m_toolbar->setFixedHeight(34);
	m_toolbar->setStyleSheet(
		"QWidget#durianBar { background: rgba(17, 18, 22, 236); border: 1px solid rgba(212, 167, 44, 140); "
		"border-top-left-radius: 6px; border-top-right-radius: 6px; }"
		"QComboBox { background: #181A20; color: #ECEEF2; border: 1px solid #2A2E3A; "
		"border-radius: 4px; padding: 1px 5px; font-size: 10px; font-weight: 600; }"
		"QComboBox QAbstractItemView { background: #181A20; color: #ECEEF2; selection-background-color: #D4A72C; selection-color: #111216; }"
		"QPushButton { background: #181A20; color: #ECEEF2; border: 1px solid #2A2E3A; "
		"border-radius: 4px; font-size: 10px; font-weight: 600; padding: 2px 6px; }"
		"QPushButton:hover { background: #20232B; border-color: #D4A72C; }");
	m_toolbar->setObjectName("durianBar");

	auto *barLayout = new QHBoxLayout(m_toolbar);
	barLayout->setContentsMargins(6, 3, 6, 3);
	barLayout->setSpacing(4);

	m_styleCombo = new QComboBox(m_toolbar);
	m_styleCombo->addItem("Solo Texto Pro", static_cast<int>(ChatVisualStyle::TextPro));
	m_styleCombo->addItem("Tarjetas Cristal", static_cast<int>(ChatVisualStyle::GlassCards));
	m_styleCombo->addItem("Compacto", static_cast<int>(ChatVisualStyle::Compact));
	m_styleCombo->setToolTip("Estilo visual del chat");
	connect(m_styleCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
		m_style = static_cast<ChatVisualStyle>(m_styleCombo->itemData(idx).toInt());
		m_canvas->setVisualStyle(m_style);
		saveSettings();
	});
	barLayout->addWidget(m_styleCombo);

	m_fontCombo = new QComboBox(m_toolbar);
	for (int sz : {12, 13, 14, 16, 18, 20, 22}) {
		m_fontCombo->addItem(QString("%1px").arg(sz), sz);
	}
	m_fontCombo->setToolTip("Tamaño de texto");
	connect(m_fontCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
		m_fontSizePx = m_fontCombo->itemData(idx).toInt();
		m_canvas->setFontSizePx(m_fontSizePx);
		saveSettings();
	});
	barLayout->addWidget(m_fontCombo);

	m_fadeCombo = new QComboBox(m_toolbar);
	m_fadeCombo->addItem("15s", 15);
	m_fadeCombo->addItem("30s", 30);
	m_fadeCombo->addItem("60s", 60);
	m_fadeCombo->addItem("Fijo", 0);
	m_fadeCombo->setToolTip("Auto-ocultar mensajes tras inactividad");
	connect(m_fadeCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
		m_fadeSeconds = m_fadeCombo->itemData(idx).toInt();
		m_canvas->setFadeSeconds(m_fadeSeconds);
		if (m_fadeSeconds > 0 && isVisible() && m_canvas->hasActiveFade(QDateTime::currentMSecsSinceEpoch())) {
			m_animTimer->start();
		} else if (m_fadeSeconds <= 0) {
			m_animTimer->stop();
		}
		saveSettings();
	});
	barLayout->addWidget(m_fadeCombo);

	m_opacitySlider = new QSlider(Qt::Horizontal, m_toolbar);
	m_opacitySlider->setRange(0, 95);
	m_opacitySlider->setValue(m_cardOpacity);
	m_opacitySlider->setFixedWidth(48);
	m_opacitySlider->setToolTip("Opacidad de fondo de tarjetas (el texto siempre al 100%)");
	connect(m_opacitySlider, &QSlider::valueChanged, this, [this](int val) {
		m_cardOpacity = val;
		m_canvas->setCardOpacity(val);
		saveSettings();
	});
	barLayout->addWidget(m_opacitySlider);

	m_tts = new DurianTtsEngine(m_api, this);

	m_eventsBtn = new QPushButton("🔔", m_toolbar);
	m_eventsBtn->setCheckable(true);
	m_eventsBtn->setChecked(true);
	m_eventsBtn->setFixedSize(24, 22);
	m_eventsBtn->setToolTip("Mostrar eventos (Follows, Subs, Raids, Super Chats)");
	connect(m_eventsBtn, &QPushButton::toggled, this, [this](bool on) {
		m_showEvents = on;
		m_eventsBtn->setStyleSheet(on ? "background: rgba(212,167,44,65); border-color: #D4A72C; color: #F7E19C;" : "");
		saveSettings();
	});
	barLayout->addWidget(m_eventsBtn);

	m_ttsBtn = new QPushButton("TTS", m_toolbar);
	m_ttsBtn->setCheckable(true);
	m_ttsBtn->setFixedHeight(22);
	m_ttsBtn->setToolTip("Activar / desactivar lectura por voz (TTS) del chat");
	connect(m_ttsBtn, &QPushButton::toggled, this, [this](bool on) {
		m_ttsEnabled = on;
		m_tts->setEnabled(on);
		m_ttsBtn->setStyleSheet(on ? "background: #D4A72C; border-color: #E2B944; color: #111216; font-weight: 800;" : "");
		saveSettings();
	});
	barLayout->addWidget(m_ttsBtn);

	m_ttsCfgBtn = new QPushButton("⚙", m_toolbar);
	m_ttsCfgBtn->setCheckable(true);
	m_ttsCfgBtn->setFixedSize(22, 22);
	m_ttsCfgBtn->setToolTip("Opciones de voz TTS (Piper Neural, volumen, velocidad, filtros)");
	connect(m_ttsCfgBtn, &QPushButton::toggled, this, [this](bool on) {
		m_ttsPanelOpen = on;
		updateEditChrome();
	});
	barLayout->addWidget(m_ttsCfgBtn);

	auto *testBtn = new QPushButton("+", m_toolbar);
	testBtn->setFixedSize(22, 22);
	testBtn->setToolTip("Insertar mensaje de prueba para ver el estilo");
	connect(testBtn, &QPushButton::clicked, this, &TransparentChatWindow::addSampleMessage);
	barLayout->addWidget(testBtn);

	auto *lockBtn = new QPushButton("🔒", m_toolbar);
	lockBtn->setFixedSize(24, 22);
	lockBtn->setToolTip("Entrar en Modo Juego Click-Through (Ctrl+Shift+T para volver)");
	lockBtn->setStyleSheet("background: rgba(46,182,125,55); color: #C8F5E1; border-color: #2EB67D;");
	connect(lockBtn, &QPushButton::clicked, this, &TransparentChatWindow::toggleClickThrough);
	barLayout->addWidget(lockBtn);

	auto *closeBtn = new QPushButton("✕", m_toolbar);
	closeBtn->setFixedSize(22, 22);
	closeBtn->setToolTip("Cerrar chat transparente");
	closeBtn->setStyleSheet("background: rgba(229,72,77,55); color: #FFD8D9; border-color: #E5484D;");
	connect(closeBtn, &QPushButton::clicked, this, &TransparentChatWindow::closeChat);
	barLayout->addWidget(closeBtn);

	rootLayout->addWidget(m_toolbar);

	// Collapsible TTS options strip (auto-hides in Game Mode / Click-Through!)
	m_ttsPanel = new QWidget(this);
	m_ttsPanel->setObjectName("durianTtsBar");
	m_ttsPanel->setStyleSheet(
		"QWidget#durianTtsBar { background: rgba(24, 26, 32, 240); border-left: 1px solid #262933; "
		"  border-right: 1px solid #262933; border-bottom: 1px solid #D4A72C; }"
		"QComboBox { background: #111216; color: #ECEEF2; border: 1px solid #2A2E3A; border-radius: 4px; "
		"  padding: 2px 5px; font-size: 10px; font-weight: 600; }"
		"QComboBox QAbstractItemView { background: #181A20; color: #ECEEF2; selection-background-color: #D4A72C; selection-color: #111216; }"
		"QCheckBox { color: #C5C9D3; font-size: 10px; spacing: 4px; }"
		"QLabel { color: #8E94A3; font-size: 10px; font-weight: 600; }"
		"QPushButton { background: #111216; color: #ECEEF2; border: 1px solid #2A2E3A; border-radius: 4px; "
		"  font-size: 10px; font-weight: 600; padding: 2px 7px; }"
		"QPushButton:hover { border-color: #D4A72C; }");
	auto *ttsLay = new QVBoxLayout(m_ttsPanel);
	ttsLay->setContentsMargins(8, 6, 8, 6);
	ttsLay->setSpacing(5);

	auto *ttsRow1 = new QHBoxLayout();
	ttsRow1->setSpacing(5);
	m_ttsVoiceCombo = new QComboBox(m_ttsPanel);
	m_ttsVoiceCombo->addItem("Piper Neural (ES)", static_cast<int>(TtsVoiceMode::PiperEs));
	m_ttsVoiceCombo->addItem("Piper Neural (EN)", static_cast<int>(TtsVoiceMode::PiperEn));
	m_ttsVoiceCombo->addItem("Sistema (Windows)", static_cast<int>(TtsVoiceMode::SystemVoice));
	connect(m_ttsVoiceCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
		m_ttsVoiceMode = m_ttsVoiceCombo->itemData(idx).toInt();
		m_tts->setVoiceMode(static_cast<TtsVoiceMode>(m_ttsVoiceMode));
		saveSettings();
	});
	ttsRow1->addWidget(m_ttsVoiceCombo, 1);

	m_ttsRateCombo = new QComboBox(m_ttsPanel);
	m_ttsRateCombo->addItem("0.85x", 0.85);
	m_ttsRateCombo->addItem("1.0x", 1.0);
	m_ttsRateCombo->addItem("1.15x", 1.15);
	m_ttsRateCombo->addItem("1.3x", 1.3);
	m_ttsRateCombo->addItem("1.5x", 1.5);
	connect(m_ttsRateCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
		m_ttsRate = m_ttsRateCombo->itemData(idx).toDouble();
		m_tts->setRate(m_ttsRate);
		saveSettings();
	});
	ttsRow1->addWidget(m_ttsRateCombo);

	auto *volLbl = new QLabel("Vol", m_ttsPanel);
	ttsRow1->addWidget(volLbl);
	m_ttsVolSlider = new QSlider(Qt::Horizontal, m_ttsPanel);
	m_ttsVolSlider->setRange(0, 100);
	m_ttsVolSlider->setValue(m_ttsVolume);
	m_ttsVolSlider->setFixedWidth(56);
	connect(m_ttsVolSlider, &QSlider::valueChanged, this, [this](int v) {
		m_ttsVolume = v;
		m_tts->setVolumePercent(v);
		saveSettings();
	});
	ttsRow1->addWidget(m_ttsVolSlider);
	ttsLay->addLayout(ttsRow1);

	auto *ttsRow2 = new QHBoxLayout();
	ttsRow2->setSpacing(6);
	m_ttsAuthorChk = new QCheckBox("Leer nombre", m_ttsPanel);
	m_ttsAuthorChk->setChecked(true);
	connect(m_ttsAuthorChk, &QCheckBox::toggled, this, [this](bool on) {
		m_ttsReadAuthor = on;
		m_tts->setReadAuthor(on);
		saveSettings();
	});
	ttsRow2->addWidget(m_ttsAuthorChk);

	m_ttsEventsChk = new QCheckBox("Eventos", m_ttsPanel);
	m_ttsEventsChk->setChecked(true);
	connect(m_ttsEventsChk, &QCheckBox::toggled, this, [this](bool on) {
		m_ttsReadEvents = on;
		m_tts->setReadEvents(on);
		saveSettings();
	});
	ttsRow2->addWidget(m_ttsEventsChk);

	m_ttsIgnoreCmdChk = new QCheckBox("Sin !cmd", m_ttsPanel);
	m_ttsIgnoreCmdChk->setChecked(true);
	connect(m_ttsIgnoreCmdChk, &QCheckBox::toggled, this, [this](bool on) {
		m_ttsIgnoreCommands = on;
		m_tts->setIgnoreCommands(on);
		saveSettings();
	});
	ttsRow2->addWidget(m_ttsIgnoreCmdChk);
	ttsRow2->addStretch(1);

	auto *ttsTestBtn = new QPushButton("Probar", m_ttsPanel);
	connect(ttsTestBtn, &QPushButton::clicked, this, [this]() {
		m_tts->speakDirect("Hola, la lectura por voz de Durian Streaming Studio está activa.");
	});
	ttsRow2->addWidget(ttsTestBtn);

	auto *ttsStopBtn = new QPushButton("Silenciar", m_ttsPanel);
	connect(ttsStopBtn, &QPushButton::clicked, this, [this]() { m_tts->stopAndClear(); });
	ttsRow2->addWidget(ttsStopBtn);
	ttsLay->addLayout(ttsRow2);

	m_ttsPanel->hide();
	rootLayout->addWidget(m_ttsPanel);

	// Per-pixel alpha canvas
	m_canvas = new ChatCanvasWidget(this);
	rootLayout->addWidget(m_canvas, 1);

	// Native resize grip at bottom-right (hidden in Game Mode)
	auto *gripRow = new QHBoxLayout();
	gripRow->setContentsMargins(0, 0, 2, 2);
	gripRow->addStretch(1);
	m_sizeGrip = new QSizeGrip(this);
	m_sizeGrip->setFixedSize(16, 16);
	gripRow->addWidget(m_sizeGrip);
	rootLayout->addLayout(gripRow);

	// Shared SSE subscription + Fade animation timer
	if (m_api) {
		connect(m_api, &DurianApiClient::sseEventReceived, this, &TransparentChatWindow::handleSseEvent);
	}

	m_animTimer = new QTimer(this);
	m_animTimer->setInterval(120);
	connect(m_animTimer, &QTimer::timeout, this, [this]() {
		if (!m_canvas->hasActiveFade(QDateTime::currentMSecsSinceEpoch())) {
			m_animTimer->stop();
			m_canvas->update();
			return;
		}
		m_canvas->update();
	});

	if (QScreen *screen = QApplication::primaryScreen()) {
		const QRect geo = screen->availableGeometry();
		move(geo.right() - width() - 28, geo.top() + 90);
	}

	loadSettings();
	updateEditChrome();

	qApp->installNativeEventFilter(this);
	registerGlobalHotkey();
}

TransparentChatWindow::~TransparentChatWindow()
{
	unregisterGlobalHotkey();
	qApp->removeNativeEventFilter(this);
}

QString TransparentChatWindow::configFilePath() const
{
	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	const QString dirPath = QDir(appDataRoot).filePath("../DurianStreamingStudio");
	QDir().mkpath(dirPath);
	return QDir(dirPath).filePath("transparent-chat.json");
}

void TransparentChatWindow::loadSettings()
{
	m_loadingSettings = true;
	QFile f(configFilePath());
	if (f.open(QIODevice::ReadOnly)) {
		const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
		if (doc.isObject()) {
			const QJsonObject o = doc.object();
			if (o.contains("x") && o.contains("y")) {
				move(o.value("x").toInt(x()), o.value("y").toInt(y()));
			}
			if (o.contains("width") && o.contains("height")) {
				resize(std::max(300, o.value("width").toInt(420)),
				       std::max(240, o.value("height").toInt(560)));
			}
			m_style = static_cast<ChatVisualStyle>(
				std::clamp(o.value("style").toInt(1), 0, 2));
			m_fontSizePx = std::clamp(o.value("fontSize").toInt(14), 11, 26);
			m_cardOpacity = std::clamp(o.value("cardOpacity").toInt(68), 0, 95);
			m_fadeSeconds = std::max(0, o.value("fadeSeconds").toInt(30));
			m_showEvents = o.value("showEvents").toBool(true);
			m_ttsEnabled = o.value("ttsEnabled").toBool(false);
			m_ttsVoiceMode = std::clamp(o.value("ttsVoiceMode").toInt(0), 0, 2);
			m_ttsVolume = std::clamp(o.value("ttsVolume").toInt(85), 0, 100);
			m_ttsRate = std::clamp(o.value("ttsRate").toDouble(1.0), 0.75, 1.75);
			m_ttsReadAuthor = o.value("ttsReadAuthor").toBool(true);
			m_ttsReadEvents = o.value("ttsReadEvents").toBool(true);
			m_ttsIgnoreCommands = o.value("ttsIgnoreCommands").toBool(true);
		}
	}

	const int sIdx = m_styleCombo->findData(static_cast<int>(m_style));
	if (sIdx >= 0) m_styleCombo->setCurrentIndex(sIdx);
	const int fIdx = m_fontCombo->findData(m_fontSizePx);
	if (fIdx >= 0) m_fontCombo->setCurrentIndex(fIdx);
	const int fadeIdx = m_fadeCombo->findData(m_fadeSeconds);
	if (fadeIdx >= 0) m_fadeCombo->setCurrentIndex(fadeIdx);
	m_opacitySlider->setValue(m_cardOpacity);
	m_eventsBtn->setChecked(m_showEvents);

	m_ttsBtn->setChecked(m_ttsEnabled);
	const int vIdx = m_ttsVoiceCombo->findData(m_ttsVoiceMode);
	if (vIdx >= 0) m_ttsVoiceCombo->setCurrentIndex(vIdx);
	const int rIdx = m_ttsRateCombo->findData(m_ttsRate);
	m_ttsRateCombo->setCurrentIndex(rIdx >= 0 ? rIdx : 1);
	m_ttsVolSlider->setValue(m_ttsVolume);
	m_ttsAuthorChk->setChecked(m_ttsReadAuthor);
	m_ttsEventsChk->setChecked(m_ttsReadEvents);
	m_ttsIgnoreCmdChk->setChecked(m_ttsIgnoreCommands);

	m_tts->setEnabled(m_ttsEnabled);
	m_tts->setVoiceMode(static_cast<TtsVoiceMode>(m_ttsVoiceMode));
	m_tts->setVolumePercent(m_ttsVolume);
	m_tts->setRate(m_ttsRate);
	m_tts->setReadAuthor(m_ttsReadAuthor);
	m_tts->setReadEvents(m_ttsReadEvents);
	m_tts->setIgnoreCommands(m_ttsIgnoreCommands);

	m_canvas->setVisualStyle(m_style);
	m_canvas->setFontSizePx(m_fontSizePx);
	m_canvas->setCardOpacity(m_cardOpacity);
	m_canvas->setFadeSeconds(m_fadeSeconds);
	m_loadingSettings = false;
}

void TransparentChatWindow::saveSettings() const
{
	if (m_loadingSettings) {
		return;
	}
	QJsonObject o;
	o["x"] = x();
	o["y"] = y();
	o["width"] = width();
	o["height"] = height();
	o["style"] = static_cast<int>(m_style);
	o["fontSize"] = m_fontSizePx;
	o["cardOpacity"] = m_cardOpacity;
	o["fadeSeconds"] = m_fadeSeconds;
	o["showEvents"] = m_showEvents;
	o["ttsEnabled"] = m_ttsEnabled;
	o["ttsVoiceMode"] = m_ttsVoiceMode;
	o["ttsVolume"] = m_ttsVolume;
	o["ttsRate"] = m_ttsRate;
	o["ttsReadAuthor"] = m_ttsReadAuthor;
	o["ttsReadEvents"] = m_ttsReadEvents;
	o["ttsIgnoreCommands"] = m_ttsIgnoreCommands;

	QFile f(configFilePath());
	if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
	}
}

void TransparentChatWindow::handleSseEvent(const QString &ev, const QJsonObject &p)
{
	auto detectPlatform = [](const QJsonObject &payload, const QJsonObject &userObj) -> QString {
		const QString plat = payload.value("platform").toString().trimmed();
		if (plat.compare("youtube", Qt::CaseInsensitive) == 0) {
			return QStringLiteral("youtube");
		}
		for (const QJsonValue &b : userObj.value("badges").toArray()) {
			if (b.toString().compare("youtube", Qt::CaseInsensitive) == 0) {
				return QStringLiteral("youtube");
			}
		}
		return QStringLiteral("twitch");
	};

	if (ev == "chat:message") {
		const QJsonObject userObj = p.value("user").toObject();
		const QJsonObject scObj = p.value("superChat").toObject();

		OverlayChatItem item;
		item.platform = detectPlatform(p, userObj);
		item.author = userObj.value("displayName").toString(userObj.value("username").toString("Viewer"));
		const QString hexCol = userObj.value("color").toString();
		item.authorColor = QColor::isValidColorName(hexCol)
					   ? QColor(hexCol)
					   : (item.platform == "youtube" ? QColor("#fda4af") : QColor("#c4b5fd"));
		item.text = p.value("text").toString();
		item.timestampMs = QDateTime::currentMSecsSinceEpoch();

		if (!scObj.isEmpty() && !scObj.value("formattedAmount").toString().isEmpty()) {
			item.isSuperChat = true;
			item.badgeText = QString("SC %1").arg(scObj.value("formattedAmount").toString());
			const QString tc = scObj.value("tierColor").toString("#f59e0b");
			item.accentColor = QColor::isValidColorName(tc) ? QColor(tc) : QColor("#f59e0b");
		}
		if (!item.text.isEmpty()) {
			m_canvas->addItem(item);
			if (isVisible() && m_fadeSeconds > 0 && !m_animTimer->isActive()) {
				m_animTimer->start();
			}
			// Speak live Twitch & YouTube messages (skip initial history batch to avoid flood)
			if (m_tts && !p.value("isHistory").toBool(false)) {
				m_tts->enqueueChatMessage(item.author, item.text, false);
			}
		}
		return;
	}

	if (!m_showEvents) {
		return;
	}

	OverlayChatItem item;
	item.isEvent = true;
	item.timestampMs = QDateTime::currentMSecsSinceEpoch();
	item.platform = p.value("platform").toString().compare("youtube", Qt::CaseInsensitive) == 0
				? QStringLiteral("youtube")
				: QStringLiteral("twitch");

	if (ev == "channel:follow") {
		item.author = p.value("userDisplayName").toString("Nuevo seguidor");
		item.badgeText = "FOLLOW";
		item.accentColor = QColor("#22d3ee");
		item.authorColor = QColor("#67e8f9");
		item.text = item.platform == "youtube" ? "¡Nuevo suscriptor en YouTube!" : "¡Nuevo seguidor en el canal!";
	} else if (ev == "channel:subscribe" || ev == "channel:subscription-message") {
		item.author = p.value("userDisplayName").toString("Suscriptor");
		item.badgeText = "SUB";
		item.accentColor = QColor("#a855f7");
		item.authorColor = QColor("#e9d5ff");
		const QString msg = p.value("messageText").toString();
		item.text = msg.isEmpty() ? "¡Se ha suscrito al canal!" : msg;
	} else if (ev == "channel:subgift") {
		item.author = p.value("gifterDisplayName").toString("Anónimo");
		item.badgeText = "GIFT";
		item.accentColor = QColor("#f472b6");
		item.authorColor = QColor("#fbcfe8");
		item.text = QString("¡Ha regalado %1 suscripción(es)!").arg(p.value("amount").toInt(1));
	} else if (ev == "channel:cheer") {
		item.author = p.value("userDisplayName").toString("Anónimo");
		item.badgeText = p.value("formattedAmount").toString(QString("%1 BITS").arg(p.value("bits").toInt(100)));
		item.accentColor = QColor("#f59e0b");
		item.authorColor = QColor("#fde68a");
		item.text = p.value("message").toString("¡Gracias por el apoyo!");
	} else if (ev == "channel:raid") {
		item.author = p.value("fromDisplayName").toString("Raid");
		item.badgeText = "RAID";
		item.accentColor = QColor("#10b981");
		item.authorColor = QColor("#6ee7b7");
		item.text = QString("¡Raid entrante con %1 espectadores!").arg(p.value("viewerCount").toInt(1));
	} else {
		return;
	}

	m_canvas->addItem(item);
	if (isVisible() && m_fadeSeconds > 0 && !m_animTimer->isActive()) {
		m_animTimer->start();
	}
	if (m_tts) {
		m_tts->enqueueChatMessage(item.author, item.text, true);
	}
}

void TransparentChatWindow::addSampleMessage()
{
	const QVector<OverlayChatItem> samples = {
		{"twitch", "AlexGG", QColor("#a78bfa"),
		 "¡Qué nítido se ve este chat transparente nativo encima del juego!", "", QColor("#9146ff"), false,
		 false, 0},
		{"youtube", "MinaLive", QColor("#fda4af"),
		 "¡Saludos desde YouTube Live! Sin cajas feas ni fondo borroso.", "", QColor("#ff0033"), false, false,
		 0},
		{"youtube", "KuroYT", QColor("#fde68a"), "¡Brutal la partida, sigue así!", "SC 20,00 €",
		 QColor("#f59e0b"), false, true, 0},
		{"twitch", "NovaMod", QColor("#6ee7b7"), "¡Nuevo seguidor en el canal!", "FOLLOW", QColor("#22d3ee"),
		 true, false, 0},
	};
	OverlayChatItem item = samples[m_demoIdx % samples.size()];
	item.timestampMs = QDateTime::currentMSecsSinceEpoch();
	++m_demoIdx;
	m_canvas->addItem(item);
	if (isVisible() && m_fadeSeconds > 0 && !m_animTimer->isActive()) {
		m_animTimer->start();
	}
	if (m_tts) {
		m_tts->enqueueChatMessage(item.author, item.text, true);
	}
}

void TransparentChatWindow::openChat()
{
	show();
	raise();
	if (m_fadeSeconds > 0 && m_canvas->hasActiveFade(QDateTime::currentMSecsSinceEpoch())) {
		m_animTimer->start();
	}
	updateEditChrome();

	// Trigger immediate YouTube active broadcast/chat discovery so messages appear without waiting 60s
	if (m_api && m_api->isEngineReady()) {
		QNetworkReply *r = m_api->postJson(QStringLiteral("/youtube/broadcast/detect"), QJsonObject{});
		connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
	}
}

void TransparentChatWindow::closeChat()
{
	setClickThrough(false);
	m_animTimer->stop();
	saveSettings();
	hide();
}

void TransparentChatWindow::toggleChat()
{
	if (isVisible()) {
		closeChat();
	} else {
		openChat();
	}
}

void TransparentChatWindow::setClickThrough(bool enabled)
{
	m_clickThrough = enabled;
#ifdef _WIN32
	HWND hwnd = reinterpret_cast<HWND>(winId());
	if (hwnd) {
		LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
		if (enabled) {
			exStyle |= (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
		} else {
			exStyle &= ~(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
		}
		SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);
	}
#endif
	updateEditChrome();
}

void TransparentChatWindow::toggleClickThrough()
{
	setClickThrough(!m_clickThrough);
}

void TransparentChatWindow::updateEditChrome()
{
	const bool editMode = !m_clickThrough;
	m_toolbar->setVisible(editMode);
	if (m_ttsPanel) {
		m_ttsPanel->setVisible(editMode && m_ttsPanelOpen);
	}
	m_sizeGrip->setVisible(editMode);
	m_canvas->setEditChromeVisible(editMode);
	update();
}

void TransparentChatWindow::paintEvent(QPaintEvent *)
{
	if (m_clickThrough) {
		// 100% invisible window chrome in Game Mode — ONLY messages float over the game!
		return;
	}
	// Subtle dashed outline in Edit Mode so you can position & resize effortlessly
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setBrush(QColor(8, 7, 18, 42));
	QPen pen(QColor(139, 92, 246, 145), 1.5, Qt::DashLine);
	p.setPen(pen);
	p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 9, 9);
}

void TransparentChatWindow::registerGlobalHotkey()
{
#ifdef _WIN32
	if (m_hotkeyRegistered) {
		return;
	}
	if (RegisterHotKey(nullptr, kDurianClickThroughHotkeyId, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, 'T')) {
		m_hotkeyRegistered = true;
		blog(LOG_INFO, "[durian-bridge] Global hotkey Ctrl+Shift+T registered for Native Transparent Chat.");
	}
#endif
}

void TransparentChatWindow::unregisterGlobalHotkey()
{
#ifdef _WIN32
	if (m_hotkeyRegistered) {
		UnregisterHotKey(nullptr, kDurianClickThroughHotkeyId);
		m_hotkeyRegistered = false;
	}
#endif
}

bool TransparentChatWindow::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *)
{
#ifdef _WIN32
	if (eventType == "windows_generic_MSG" || eventType == "windows_dispatcher_MSG") {
		MSG *msg = static_cast<MSG *>(message);
		if (msg && msg->message == WM_HOTKEY && msg->wParam == kDurianClickThroughHotkeyId) {
			if (isVisible()) {
				toggleClickThrough();
			}
			return true;
		}
	}
#else
	Q_UNUSED(eventType);
	Q_UNUSED(message);
#endif
	return false;
}

void TransparentChatWindow::mousePressEvent(QMouseEvent *event)
{
	if (!m_clickThrough && event->button() == Qt::LeftButton) {
		m_dragging = true;
		m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
		event->accept();
		return;
	}
	QWidget::mousePressEvent(event);
}

void TransparentChatWindow::mouseMoveEvent(QMouseEvent *event)
{
	if (m_dragging && (event->buttons() & Qt::LeftButton)) {
		move(event->globalPosition().toPoint() - m_dragOffset);
		event->accept();
		return;
	}
	QWidget::mouseMoveEvent(event);
}

void TransparentChatWindow::mouseReleaseEvent(QMouseEvent *event)
{
	if (m_dragging) {
		m_dragging = false;
		saveSettings();
	}
	QWidget::mouseReleaseEvent(event);
}

void TransparentChatWindow::moveEvent(QMoveEvent *event)
{
	QWidget::moveEvent(event);
}

void TransparentChatWindow::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	saveSettings();
}

} // namespace durian
