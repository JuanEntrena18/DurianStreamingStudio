/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Multistream RTMP Dock
    Broadcast-grade UI with edit mode, key visibility toggle & in-place updates
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QHash>
#include <QJsonObject>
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

	void refreshTargets();

private:
	struct TargetCardWidgets {
		QWidget *card = nullptr;
		QLabel *pill = nullptr;
		QLabel *titleLbl = nullptr;
		QLabel *metaLbl = nullptr;
		QLabel *errLbl = nullptr;
		QPushButton *actionBtn = nullptr;
		QPushButton *editBtn = nullptr;

		QString platform;
		QString name;
		QString server;
		bool autoStart = true;
		bool vertical = false;
		bool starting = false;
		bool active = false;
	};

	TargetCardWidgets createTargetCard(const QString &id);
	void updateTargetCard(TargetCardWidgets &w, const QJsonObject &o, bool mainLive);
	void handleSaveTarget();
	void openFormForEdit(const QString &id, const QString &platform, const QString &name, const QString &server,
			     bool autoStart, bool vertical);
	void resetForm();

	MultistreamManager *m_manager = nullptr;
	QLabel *m_mainStreamLbl = nullptr;
	QLabel *m_feedbackLbl = nullptr;
	QLabel *m_emptyLbl = nullptr;
	QPushButton *m_toggleAddBtn = nullptr;
	QPushButton *m_startAllBtn = nullptr;
	QPushButton *m_stopAllBtn = nullptr;

	QWidget *m_listContainer = nullptr;
	QVBoxLayout *m_listLayout = nullptr;
	QWidget *m_addPanel = nullptr;

	QComboBox *m_platformCombo = nullptr;
	QComboBox *m_orientationCombo = nullptr;
	QComboBox *m_verticalLayoutCombo = nullptr;
	QComboBox *m_verticalBitrateCombo = nullptr;
	QLineEdit *m_nameEdit = nullptr;
	QLineEdit *m_serverEdit = nullptr;
	QLineEdit *m_keyEdit = nullptr;
	QCheckBox *m_autoCheck = nullptr;
	QPushButton *m_saveBtn = nullptr;

	QString m_editingId;
	QHash<QString, TargetCardWidgets> m_cards;
	QTimer *m_pollTimer = nullptr;
};

} // namespace durian
