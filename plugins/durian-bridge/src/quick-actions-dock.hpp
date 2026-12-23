/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Broadcast Macro Deck
    Custom QPainter tactile Stream-Deck keycaps, bank tabs (Directo/Chat/Escenas),
    live LED states, ad cooldowns & true responsive layout at any dock geometry
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <obs-frontend-api.h>

#include <QAbstractButton>
#include <QColor>
#include <QGridLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include <functional>

namespace durian {

class DurianApiClient;

enum class DeckBank : int {
	All = 0,
	Broadcast = 1,
	Chat = 2,
	Scenes = 3,
};

// Tactile hardware Stream-Deck keycap button rendered with QPainter
class DeckPadButton : public QAbstractButton {
	Q_OBJECT

public:
	explicit DeckPadButton(const QString &title, const QString &subLabel, const char *svgData,
			       const QColor &accentColor, DeckBank bank, QWidget *parent = nullptr);

	void setTitleText(const QString &title);
	void setSubLabel(const QString &sub);
	void setSvgIcon(const char *svgData, const QColor &tint);
	void setAccentColor(const QColor &color);
	void setActiveLed(bool active, const QColor &ledColor = QColor());
	void setCompactMode(bool compact);

	DeckBank bank() const { return m_bank; }
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

protected:
	void paintEvent(QPaintEvent *event) override;
	void enterEvent(QEnterEvent *event) override;
	void leaveEvent(QEvent *event) override;

private:
	QString m_title;
	QString m_subLabel;
	QColor m_accent;
	QColor m_ledColor;
	QIcon m_icon;
	DeckBank m_bank = DeckBank::Broadcast;
	bool m_activeLed = false;
	bool m_compact = false;
	bool m_hovered = false;
};

class QuickActionsDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit QuickActionsDockWidget(DurianApiClient *api, std::function<void()> onToggleTransparentChat,
					QWidget *parent = nullptr);
	~QuickActionsDockWidget() override;

protected:
	void resizeEvent(QResizeEvent *event) override;

private:
	static void onObsFrontendEvent(enum obs_frontend_event event, void *data);
	void rebuildGrid();
	void refreshScenePads();
	void syncObsStates();
	void onAdCooldownTick();
	void triggerAd(int seconds);
	void triggerShieldMode();
	void sendChatCommand(const QString &cmd, const QString &feedbackLabel);
	void updateQuickTitle();
	void flashStatus(const QString &msg, bool isAlert = false);

	DurianApiClient *m_api = nullptr;
	std::function<void()> m_onToggleTransparentChat;

	// Header bank tabs + collapsible title bar
	QVector<QPushButton *> m_bankBtns;
	DeckBank m_activeBank = DeckBank::All;
	QWidget *m_titleBar = nullptr;
	QLineEdit *m_titleEdit = nullptr;

	// Responsive scrollable pad deck
	QScrollArea *m_scroll = nullptr;
	QWidget *m_gridContainer = nullptr;
	QGridLayout *m_btnGrid = nullptr;
	QVector<DeckPadButton *> m_fixedPads;
	QVector<DeckPadButton *> m_scenePads;
	QString m_lastSceneSignature;
	int m_lastCols = 0;
	bool m_lastCompact = false;

	// Stateful broadcast pads
	DeckPadButton *m_recPad = nullptr;
	DeckPadButton *m_replayPad = nullptr;
	DeckPadButton *m_micPad = nullptr;
	DeckPadButton *m_desktopPad = nullptr;
	DeckPadButton *m_studioPad = nullptr;
	DeckPadButton *m_transitionPad = nullptr;
	DeckPadButton *m_ad30Pad = nullptr;
	DeckPadButton *m_ad60Pad = nullptr;
	DeckPadButton *m_emotePad = nullptr;
	DeckPadButton *m_slowPad = nullptr;
	DeckPadButton *m_followersPad = nullptr;
	DeckPadButton *m_subsPad = nullptr;
	DeckPadButton *m_shieldPad = nullptr;

	QString m_micSourceName;
	QString m_desktopSourceName;

	// Status toast & timers
	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusClearTimer = nullptr;
	QTimer *m_obsSyncTimer = nullptr;
	QTimer *m_adTimer = nullptr;
	int m_adCooldownSec = 0;
	bool m_shieldActive = false;
};

} // namespace durian
