/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Custom Commands Manager Dock
    Full CRUD (Twitch + YouTube), variables helper, aliases, cooldowns, JSON I/O
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QCheckBox>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>

namespace durian {

class DurianApiClient;

struct CustomCommandItem {
	QString id;
	QString name;
	QString response;
	bool enabled = true;
	QStringList aliases;
	int cooldown = 0;
	bool modOnly = false;
	int count = 0;
};

class CommandsDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit CommandsDockWidget(DurianApiClient *api, QWidget *parent = nullptr);
	~CommandsDockWidget() override = default;

	void refreshCommands();

private:
	QString resolvedChannel() const;
	void rebuildList();
	void resetForm();
	void openFormForEdit(const CustomCommandItem &cmd);
	void handleSaveCommand();
	void toggleCommand(const QString &commandId, bool enabled);
	void deleteCommand(const QString &commandId);
	void testCommandInChat(const QString &cmdName);
	void exportCommandsJson();
	void importCommandsJson();
	void flashStatus(const QString &msg, bool isAlert = false);

	DurianApiClient *m_api = nullptr;

	QLabel *m_countBadge = nullptr;
	QPushButton *m_newBtn = nullptr;
	QLineEdit *m_searchEdit = nullptr;
	QVector<QPushButton *> m_filterBtns;
	QString m_filterState = QStringLiteral("all"); // "all" | "enabled" | "disabled"

	// Collapsible Add / Edit form
	QWidget *m_formPanel = nullptr;
	QLineEdit *m_nameEdit = nullptr;
	QLineEdit *m_responseEdit = nullptr;
	QLineEdit *m_aliasesEdit = nullptr;
	QSpinBox *m_cooldownSpin = nullptr;
	QCheckBox *m_modOnlyCheck = nullptr;
	QPushButton *m_saveBtn = nullptr;
	QString m_editingId;

	// Commands list container
	QWidget *m_listContainer = nullptr;
	QVBoxLayout *m_listLayout = nullptr;
	QLabel *m_emptyLbl = nullptr;

	// Status toast
	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusTimer = nullptr;

	QVector<CustomCommandItem> m_commands;
};

} // namespace durian
