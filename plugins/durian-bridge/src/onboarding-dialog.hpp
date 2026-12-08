/******************************************************************************
    Durian Streaming Studio — Quick Onboarding & Setup Assistant Dialog
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QDialog>
#include <functional>

namespace durian {

class EngineManager;

class OnboardingDialog : public QDialog {
	Q_OBJECT

public:
	struct Callbacks {
		std::function<void()> onImportObs;
		std::function<void()> onOpenConfig;
		std::function<void()> onToggleTransparentChat;
		std::function<void()> onOpenHub;
	};

	explicit OnboardingDialog(EngineManager *engine, Callbacks callbacks, QWidget *parent = nullptr);
};

} // namespace durian
