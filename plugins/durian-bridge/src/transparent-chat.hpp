/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Per-Pixel Alpha Transparent Chat
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QAbstractNativeEventFilter>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QJsonObject>
#include <QLabel>
#include <QPoint>
#include <QPushButton>
#include <QSizeGrip>
#include <QSlider>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>
#include <cstdint>

namespace durian {

class DurianApiClient;
class DurianTtsEngine;

enum class ChatVisualStyle : int {
	TextPro = 0,    // Solo Texto Pro (sin cajas, texto con contorno/sombra AAA)
	GlassCards = 1, // Tarjetas Cristal (burbujas translúcidas + acento lateral)
	Compact = 2,    // Compacto (una sola línea densa)
};

struct OverlayChatItem {
	QString platform; // "twitch" | "youtube" | "event"
	QString author;
	QColor authorColor;
	QString text;
	QString badgeText; // e.g. "SC 20€", "SUB", "RAID", "FOLLOW"
	QColor accentColor;
	bool isEvent = false;
	bool isSuperChat = false;
	qint64 timestampMs = 0;
};

class ChatCanvasWidget : public QWidget {
	Q_OBJECT

public:
	explicit ChatCanvasWidget(QWidget *parent = nullptr);

	void addItem(const OverlayChatItem &item);
	void setVisualStyle(ChatVisualStyle style);
	void setFontSizePx(int px);
	void setCardOpacity(int percent); // 0..95
	void setFadeSeconds(int seconds); // 0 = never
	void setEditChromeVisible(bool visible);
	bool hasActiveFade(qint64 nowMs) const;

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	double computeItemAlpha(const OverlayChatItem &item, qint64 nowMs) const;
	void drawOutlinedText(QPainter &p, const QRectF &rect, int flags, const QString &text, const QColor &color,
			      double opacity) const;

	QVector<OverlayChatItem> m_items;
	ChatVisualStyle m_style = ChatVisualStyle::GlassCards;
	int m_fontSizePx = 14;
	int m_cardOpacity = 68;
	int m_fadeSeconds = 30;
	bool m_editChromeVisible = true;
};

class TransparentChatWindow : public QWidget, public QAbstractNativeEventFilter {
	Q_OBJECT

public:
	explicit TransparentChatWindow(DurianApiClient *api, QWidget *parent = nullptr);
	~TransparentChatWindow() override;

	void openChat();
	void closeChat();
	void toggleChat();
	void setClickThrough(bool enabled);
	void toggleClickThrough();
	bool isClickThrough() const { return m_clickThrough; }

	void registerGlobalHotkey();
	void unregisterGlobalHotkey();

protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void mouseReleaseEvent(QMouseEvent *event) override;
	void moveEvent(QMoveEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

private:
	void handleSseEvent(const QString &eventName, const QJsonObject &payload);
	void addSampleMessage();
	void refreshVoiceCombo();
	void openVoiceManagerDialog();

	QString configFilePath() const;
	void loadSettings();
	void saveSettings() const;
	void updateEditChrome();

	DurianApiClient *m_api = nullptr;
	DurianTtsEngine *m_tts = nullptr;
	ChatCanvasWidget *m_canvas = nullptr;
	QWidget *m_toolbar = nullptr;
	QWidget *m_ttsPanel = nullptr;
	QComboBox *m_styleCombo = nullptr;
	QComboBox *m_fontCombo = nullptr;
	QComboBox *m_fadeCombo = nullptr;
	QSlider *m_opacitySlider = nullptr;
	QPushButton *m_eventsBtn = nullptr;
	QPushButton *m_ttsBtn = nullptr;
	QPushButton *m_ttsCfgBtn = nullptr;
	QComboBox *m_ttsVoiceCombo = nullptr;
	QComboBox *m_ttsRateCombo = nullptr;
	QSlider *m_ttsVolSlider = nullptr;
	QLabel *m_ttsVolPctLabel = nullptr;
	QLabel *m_ttsStatusLabel = nullptr;
	QCheckBox *m_ttsAuthorChk = nullptr;
	QCheckBox *m_ttsEventsChk = nullptr;
	QCheckBox *m_ttsIgnoreCmdChk = nullptr;
	QSizeGrip *m_sizeGrip = nullptr;

	QTimer *m_animTimer = nullptr;

	ChatVisualStyle m_style = ChatVisualStyle::GlassCards;
	int m_fontSizePx = 14;
	int m_cardOpacity = 68;
	int m_fadeSeconds = 30;
	bool m_showEvents = true;
	bool m_ttsEnabled = false;
	bool m_ttsPanelOpen = false;
	QString m_ttsVoiceId = QStringLiteral("piper:es_ES-davefx-medium");
	int m_ttsVolume = 85;
	double m_ttsRate = 1.0;
	bool m_ttsReadAuthor = true;
	bool m_ttsReadEvents = true;
	bool m_ttsIgnoreCommands = true;
	bool m_clickThrough = false;
	bool m_dragging = false;
	bool m_hotkeyRegistered = false;
	bool m_loadingSettings = false;
	QPoint m_dragOffset;
	int m_demoIdx = 0;
};

} // namespace durian
