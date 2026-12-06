/******************************************************************************
    Durian Streaming Studio — Native Tools Menu & Dock Launcher
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QObject>
#include <QString>

namespace durian {

class EngineManager;

class DockManager : public QObject {
	Q_OBJECT

public:
	explicit DockManager(EngineManager *engine, QObject *parent = nullptr);
	~DockManager() override;

	void registerToolsMenu();
	void openDockInBrowser(const QString &dockId);

private:
	EngineManager *m_engine = nullptr;
};

} // namespace durian
