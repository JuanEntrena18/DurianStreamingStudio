/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Predictions Dock
    Live binary predictions (!1 / !2) via shared SSE + custom QPainter split bar
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSet>
#include <QSpinBox>
#include <QString>
#include <QTimer>
#include <QWidget>

namespace durian {

class DurianApiClient;

class PredictionBarWidget : public QWidget {
	Q_OBJECT

public:
	explicit PredictionBarWidget(QWidget *parent = nullptr);
	void setStats(const QString &labelA, int votesA, const QString &labelB, int votesB, int winnerIdx);

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	QString m_labelA = QStringLiteral("Opción 1");
	QString m_labelB = QStringLiteral("Opción 2");
	int m_votesA = 0;
	int m_votesB = 0;
	int m_winnerIdx = 0; // 0 = none, 1 = A, 2 = B
};

class PredictionDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit PredictionDockWidget(DurianApiClient *api, QWidget *parent = nullptr);
	~PredictionDockWidget() override = default;

private:
	enum class State { Idle, Open, Locked, Resolved };

	void handleSseEvent(const QString &eventName, const QJsonObject &payload);
	void startPrediction();
	void lockPrediction();
	void resolvePrediction(int winnerIdx);
	void resetPrediction();
	void onCountdownTick();
	void updateUiState();
	void announceInChat(const QString &text);
	void flashStatus(const QString &msg, bool isAlert = false);

	DurianApiClient *m_api = nullptr;
	State m_state = State::Idle;

	QLabel *m_stateBadge = nullptr;
	QLabel *m_timerLbl = nullptr;
	QLineEdit *m_titleEdit = nullptr;
	QLineEdit *m_optAEdit = nullptr;
	QLineEdit *m_optBEdit = nullptr;
	QSpinBox *m_durationSpin = nullptr;

	PredictionBarWidget *m_bar = nullptr;
	QPushButton *m_startBtn = nullptr;
	QPushButton *m_lockBtn = nullptr;
	QPushButton *m_winABtn = nullptr;
	QPushButton *m_winBBtn = nullptr;
	QPushButton *m_resetBtn = nullptr;

	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusTimer = nullptr;
	QTimer *m_countdownTimer = nullptr;

	int m_remainingSec = 0;
	int m_votesA = 0;
	int m_votesB = 0;
	int m_winnerIdx = 0;
	QSet<QString> m_voters;
};

} // namespace durian
