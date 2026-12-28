/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Social Media Alerts Loop Dock
    Configurable interval (seconds/minutes), 6 built-in 3D graphics + custom PNGs,
    60 FPS GPU alert animations & 1-click libobs injection
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QString>
#include <QTimer>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>

namespace durian {

struct SocialGraphicItem {
	QString id;
	QString name;
	QString imagePath; // ":/durian/social/..." or local PNG path
	QString subtitle;  // optional "@handle" shown beneath the graphic
	bool enabled = true;
	bool isCustom = false;
};

class SocialMediaDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit SocialMediaDockWidget(QWidget *parent = nullptr);
	~SocialMediaDockWidget() override;

	void triggerNextAlert();
	void triggerAlertByIndex(int index);

private:
	enum class AlertPosition : int {
		BottomCenter = 0,
		BottomLeft = 1,
		BottomRight = 2,
		TopCenter = 3,
		TopLeft = 4,
		TopRight = 5,
	};

	enum class AlertAnim : int {
		ElasticPop = 0,
		SlideUp = 1,
		SlideLeft = 2,
		SmoothFade = 3,
	};

	QString configFilePath() const;
	void initDefaultGraphics();
	void loadSettings();
	void saveSettings() const;
	void rebuildCardsUi();

	void setLoopRunning(bool running);
	void rescheduleLoopTimer();
	void updateObsSourceBadge();
	void startAlertAnimation(const SocialGraphicItem &item);
	void renderAnimationFrame();
	void updateCountdownBadge();
	void importCustomGraphic();
	void flashStatus(const QString &msg, bool isAlert = false);
	int intervalSeconds() const;

	QVector<SocialGraphicItem> m_items;
	int m_nextIndex = 0;

	// Header & loop controls
	QLabel *m_statusPill = nullptr;
	QLabel *m_obsSourceInfoLbl = nullptr;
	QPushButton *m_loopBtn = nullptr;
	QSpinBox *m_intervalSpin = nullptr;
	QComboBox *m_unitCombo = nullptr; // 0 = Segundos, 1 = Minutos
	QSpinBox *m_durationSpin = nullptr;
	QComboBox *m_positionCombo = nullptr;
	QComboBox *m_animCombo = nullptr;
	QSlider *m_scaleSlider = nullptr;
	QLabel *m_scaleLbl = nullptr;
	QCheckBox *m_randomCheck = nullptr;

	// Cards container
	QWidget *m_cardsHost = nullptr;
	QVBoxLayout *m_cardsLayout = nullptr;

	// Toast
	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusTimer = nullptr;

	// Loop & 60 FPS GPU animation timers
	QTimer *m_loopTimer = nullptr;
	QTimer *m_countdownTimer = nullptr;
	QTimer *m_animTimer = nullptr;
	qint64 m_nextTriggerMs = 0;
	qint64 m_animStartMs = 0;
	int m_animTotalMs = 6000;
	bool m_loopRunning = false;
	bool m_loading = false;

	QImage m_offscreen;
	QImage m_activeGraphic;
	QString m_activeSubtitle;
};

} // namespace durian
