/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Multistream RTMP Dock
    Broadcast-grade UI with edit mode, key visibility toggle & no-flicker sync
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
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

	void refreshTargets(bool force = false);

private:
	void handleSaveTarget();
	void openFormForEdit(const QString &id, const QString &platform, const QString &name, const QString &server,
			     bool autoStart);
	void resetForm();

	MultistreamManager *m_manager = nullptr;
	QLabel *m_mainStreamLbl = nullptr;
	QLabel *m_feedbackLbl = nullptr;
	QPushButton *m_toggleAddBtn = nullptr;
	QPushButton *m_startAllBtn = nullptr;
	QPushButton *m_stopAllBtn = nullptr;

	QWidget *m_listContainer = nullptr;
	QVBoxLayout *m_listLayout = nullptr;
	QWidget *m_addPanel = nullptr;

	QComboBox *m_platformCombo = nullptr;
	QLineEdit *m_nameEdit = nullptr;
	QLineEdit *m_serverEdit = nullptr;
	QLineEdit *m_keyEdit = nullptr;
	QCheckBox *m_autoCheck = nullptr;
	QPushButton *m_saveBtn = nullptr;

	QString m_editingId;
	QString m_lastSignature;
	QTimer *m_pollTimer = nullptr;
};

} // namespace durian
