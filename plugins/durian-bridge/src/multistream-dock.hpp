/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Multistream RTMP Dock
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

namespace durian {

class MultistreamManager;

class MultistreamDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit MultistreamDockWidget(MultistreamManager *manager, QWidget *parent = nullptr);
	~MultistreamDockWidget() override = default;

	void refreshTargets();

private:
	void handleAddTarget();

	MultistreamManager *m_manager = nullptr;
	QLabel *m_mainStreamLbl = nullptr;
	QLabel *m_feedbackLbl = nullptr;
	QWidget *m_listContainer = nullptr;
	QVBoxLayout *m_listLayout = nullptr;
	QWidget *m_addPanel = nullptr;

	QComboBox *m_platformCombo = nullptr;
	QLineEdit *m_nameEdit = nullptr;
	QLineEdit *m_serverEdit = nullptr;
	QLineEdit *m_keyEdit = nullptr;
	QCheckBox *m_autoCheck = nullptr;
	QTimer *m_pollTimer = nullptr;
};

} // namespace durian
