/******************************************************************************
    Durian Streaming Studio — Native Qt6/CEF Dock Manager
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QObject>
#include <QString>
#include <QVector>

struct QCef;
class QCefWidget;

namespace durian {

class ActivityFeedDockWidget;
class EngineManager;
class GitHubUpdater;
class MultistreamDockWidget;
class MultistreamManager;
class QuickActionsDockWidget;
class StatsDockWidget;
class StreamManagerDockWidget;
class TransparentChatWindow;

struct DockDescriptor {
	QString id;
	QString title;
	QString dockParam;
	bool standardOnly = false;
};

class DockManager : public QObject {
	Q_OBJECT

public:
	explicit DockManager(EngineManager *engine, MultistreamManager *multistream, QObject *parent = nullptr);
	~DockManager() override;

	void registerToolsMenu();
	void registerNativeDocks();
	void reloadAllDocks();
	void shutdownDocks();

	void openDockInBrowser(const QString &dockId);
	void toggleTransparentChat();
	void setTransparentChatOpen(bool open);
	void showOnboardingDialog();
	void checkUpdates(bool interactive);

private:
	QString buildDockUrl(const QString &dockParam) const;
	QString buildStartupScript() const;

	EngineManager *m_engine = nullptr;
	MultistreamManager *m_multistream = nullptr;
	QCef *m_cef = nullptr;
	TransparentChatWindow *m_transparentChat = nullptr;
	ActivityFeedDockWidget *m_activityDock = nullptr;
	QuickActionsDockWidget *m_quickActionsDock = nullptr;
	MultistreamDockWidget *m_multistreamDock = nullptr;
	StatsDockWidget *m_statsDock = nullptr;
	StreamManagerDockWidget *m_streamManagerDock = nullptr;
	GitHubUpdater *m_updater = nullptr;
	QVector<QString> m_registeredDockIds;
	QVector<QCefWidget *> m_cefWidgets;
};

} // namespace durian
