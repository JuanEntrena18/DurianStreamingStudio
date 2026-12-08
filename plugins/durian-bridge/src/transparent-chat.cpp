/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Per-Pixel Alpha Transparent Chat
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "transparent-chat.hpp"
#include "engine-manager.hpp"

#include <obs.h>

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QStandardPaths>
#include <QUrl>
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

TransparentChatWindow::TransparentChatWindow(EngineManager *engine, QWidget *parent)
	: QWidget(parent),
	  m_engine(engine)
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
		"QWidget#durianBar { background: rgba(11, 10, 24, 232); border: 1px solid rgba(139, 92, 246, 130); "
		"border-top-left-radius: 9px; border-top-right-radius: 9px; }"
		"QComboBox { background: rgba(25, 22, 46, 220); color: #f1f5f9; border: 1px solid rgba(255,255,255,35); "
		"border-radius: 4px; padding: 1px 5px; font-size: 10px; font-weight: 600; }"
		"QComboBox QAbstractItemView { background: #141226; color: #f1f5f9; selection-background-color: #7c3aed; }"
		"QPushButton { background: rgba(255,255,255,14); color: #e2e8f0; border: 1px solid rgba(255,255,255,32); "
		"border-radius: 4px; font-size: 10px; font-weight: 700; padding: 2px 6px; }"
		"QPushButton:hover { background: rgba(124, 58, 237, 120); border-color: #a78bfa; }");
	m_toolbar->setObjectName("durianBar");

	auto *barLayout = new QHBoxLayout(m_toolbar);
	barLayout->setContentsMargins(6, 3, 6, 3);
	barLayout->setSpacing(4);

	m_styleCombo = new QComboBox(m_toolbar);
	m_styleCombo->addItem("Solo Texto Pro", static_cast<int>(ChatVisualStyle::TextPro));
	m_styleCombo->addItem("Tarjetas Cristal", static_cast<int>(ChatVisualStyle::GlassCards));
	m_styleCombo->addItem("Compacto", static_cast<int>(ChatVisualStyle::Compact));
	m_styleCombo->setToolTip("Estilo visual del chat");
	connect(m_styleCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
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
	connect(m_fontCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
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
	connect(m_fadeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
		m_fadeSeconds = m_fadeCombo->itemData(idx).toInt();
		m_canvas->setFadeSeconds(m_fadeSeconds);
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

	m_eventsBtn = new QPushButton("🔔", m_toolbar);
	m_eventsBtn->setCheckable(true);
	m_eventsBtn->setChecked(true);
	m_eventsBtn->setFixedSize(24, 22);
	m_eventsBtn->setToolTip("Mostrar eventos (Follows, Subs, Raids, Super Chats)");
	connect(m_eventsBtn, &QPushButton::toggled, this, [this](bool on) {
		m_showEvents = on;
		m_eventsBtn->setStyleSheet(on ? "background: rgba(124,58,237,110); border-color: #a78bfa;" : "");
		saveSettings();
	});
	barLayout->addWidget(m_eventsBtn);

	auto *testBtn = new QPushButton("+", m_toolbar);
	testBtn->setFixedSize(22, 22);
	testBtn->setToolTip("Insertar mensaje de prueba para ver el estilo");
	connect(testBtn, &QPushButton::clicked, this, &TransparentChatWindow::addSampleMessage);
	barLayout->addWidget(testBtn);

	auto *lockBtn = new QPushButton("🔒", m_toolbar);
	lockBtn->setFixedSize(24, 22);
	lockBtn->setToolTip("Entrar en Modo Juego Click-Through (Ctrl+Shift+T para volver)");
	lockBtn->setStyleSheet("background: rgba(16,185,129,65); color: #6ee7b7; border-color: rgba(16,185,129,140);");
	connect(lockBtn, &QPushButton::clicked, this, &TransparentChatWindow::toggleClickThrough);
	barLayout->addWidget(lockBtn);

	auto *closeBtn = new QPushButton("✕", m_toolbar);
	closeBtn->setFixedSize(22, 22);
	closeBtn->setToolTip("Cerrar chat transparente");
	closeBtn->setStyleSheet("background: rgba(239,68,68,65); color: #fca5a5; border-color: rgba(239,68,68,140);");
	connect(closeBtn, &QPushButton::clicked, this, &TransparentChatWindow::closeChat);
	barLayout->addWidget(closeBtn);

	rootLayout->addWidget(m_toolbar);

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

	// Networking (SSE) + Fade animation timer
	m_net = new QNetworkAccessManager(this);
	m_reconnectTimer = new QTimer(this);
	m_reconnectTimer->setSingleShot(true);
	connect(m_reconnectTimer, &QTimer::timeout, this, &TransparentChatWindow::connectSseStream);

	m_animTimer = new QTimer(this);
	m_animTimer->setInterval(120);
	connect(m_animTimer, &QTimer::timeout, m_canvas, QOverload<>::of(&QWidget::update));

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
	disconnectSseStream();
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

	QFile f(configFilePath());
	if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
	}
}

void TransparentChatWindow::connectSseStream()
{
	disconnectSseStream();
	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	QNetworkRequest req(QUrl(QStringLiteral("%1/chat/stream").arg(base)));
	req.setRawHeader("Accept", "text/event-stream");
	if (m_engine && !m_engine->localApiToken().isEmpty()) {
		req.setRawHeader("x-local-token", m_engine->localApiToken().toUtf8());
	}

	m_sseReply = m_net->get(req);
	connect(m_sseReply, &QNetworkReply::readyRead, this, &TransparentChatWindow::handleSseChunk);
	connect(m_sseReply, &QNetworkReply::finished, this, [this]() {
		if (m_sseReply) {
			m_sseReply->deleteLater();
			m_sseReply = nullptr;
		}
		if (isVisible()) {
			m_reconnectTimer->start(2500);
		}
	});
}

void TransparentChatWindow::disconnectSseStream()
{
	m_reconnectTimer->stop();
	if (m_sseReply) {
		m_sseReply->disconnect(this);
		m_sseReply->abort();
		m_sseReply->deleteLater();
		m_sseReply = nullptr;
	}
	m_sseBuffer.clear();
}

void TransparentChatWindow::handleSseChunk()
{
	if (!m_sseReply) {
		return;
	}
	m_sseBuffer.append(m_sseReply->readAll());

	int nlIdx = -1;
	while ((nlIdx = m_sseBuffer.indexOf('\n')) >= 0) {
		QByteArray line = m_sseBuffer.left(nlIdx).trimmed();
		m_sseBuffer.remove(0, nlIdx + 1);
		if (line.startsWith("data:")) {
			handleSseEventJson(line.mid(5).trimmed());
		}
	}
}

void TransparentChatWindow::handleSseEventJson(const QByteArray &jsonBytes)
{
	const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
	if (!doc.isObject()) {
		return;
	}
	const QJsonObject root = doc.object();
	const QString ev = root.value("event").toString();
	const QJsonObject p = root.value("payload").toObject();

	if (ev == "chat:message") {
		if (p.value("isHistory").toBool(false)) {
			return;
		}
		const QJsonObject userObj = p.value("user").toObject();
		const QJsonObject scObj = p.value("superChat").toObject();

		OverlayChatItem item;
		item.platform = p.value("platform").toString() == "youtube" ? "youtube" : "twitch";
		item.author = userObj.value("displayName").toString("Viewer");
		const QString hexCol = userObj.value("color").toString();
		item.authorColor = QColor::isValidColorName(hexCol) ? QColor(hexCol) : QColor("#c4b5fd");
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
		}
		return;
	}

	if (!m_showEvents) {
		return;
	}

	OverlayChatItem item;
	item.isEvent = true;
	item.timestampMs = QDateTime::currentMSecsSinceEpoch();
	item.platform = p.value("platform").toString() == "youtube" ? "youtube" : "twitch";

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
}

void TransparentChatWindow::openChat()
{
	show();
	raise();
	connectSseStream();
	m_animTimer->start();
	updateEditChrome();
}

void TransparentChatWindow::closeChat()
{
	setClickThrough(false);
	m_animTimer->stop();
	disconnectSseStream();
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
