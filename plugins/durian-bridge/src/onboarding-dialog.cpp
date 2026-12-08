/******************************************************************************
    Durian Streaming Studio — Quick Onboarding & Setup Assistant Dialog
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "onboarding-dialog.hpp"
#include "durian-config.hpp"
#include "engine-manager.hpp"

#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace durian {

OnboardingDialog::OnboardingDialog(EngineManager *engine, Callbacks callbacks, QWidget *parent) : QDialog(parent)
{
	setWindowTitle("Durian Streaming Studio · Inicio Rápido");
	setMinimumWidth(480);
	setStyleSheet(
		"QDialog { background: #090814; color: #f1f5f9; }"
		"QLabel#title { font-size: 18px; font-weight: 800; color: #ffffff; }"
		"QLabel#subtitle { font-size: 12px; color: #94a3b8; }"
		"QLabel#pill { background: rgba(124,58,237,55); color: #d8b4fe; border: 1px solid rgba(139,92,246,120); border-radius: 10px; padding: 3px 10px; font-size: 11px; font-weight: 700; }"
		"QPushButton { background: #16142a; color: #f1f5f9; border: 1px solid #2e2950; border-radius: 8px; padding: 10px 14px; font-size: 12px; font-weight: 600; text-align: left; }"
		"QPushButton:hover { background: #231f42; border-color: #8b5cf6; }"
		"QPushButton#primary { background: #7c3aed; border-color: #a78bfa; color: #ffffff; text-align: center; }");

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(22, 20, 22, 20);
	layout->setSpacing(12);

	auto *headerRow = new QHBoxLayout();
	headerRow->setSpacing(10);
	auto *logoLbl = new QLabel(this);
	const QPixmap logoPix = QIcon(":/res/images/obs.png").pixmap(34, 34);
	if (!logoPix.isNull()) {
		logoLbl->setPixmap(logoPix);
		logoLbl->setFixedSize(34, 34);
		headerRow->addWidget(logoLbl);
	}
	auto *titleLbl = new QLabel(QString::fromUtf8(kProductName), this);
	titleLbl->setObjectName("title");
	headerRow->addWidget(titleLbl);
	headerRow->addStretch(1);

	auto *pill = new QLabel(QString("v%1 · %2").arg(kVersion, QString::fromUtf8(kEdition).toUpper()), this);
	pill->setObjectName("pill");
	headerRow->addWidget(pill);
	layout->addLayout(headerRow);

	const QString engineStatus =
		(engine && engine->isRunning())
			? QString("Motor local activo en %1 · Tema recomendado: Ajustes → Apariencia → Durian Obsidian")
				  .arg(engine->baseUrl())
			: QString("Motor local listo · Activa el tema 'Durian Obsidian' en Ajustes → Apariencia");
	auto *subLbl = new QLabel(engineStatus, this);
	subLbl->setObjectName("subtitle");
	subLbl->setWordWrap(true);
	layout->addWidget(subLbl);

	auto *btnImport = new QPushButton("1. Importar escenas y perfiles desde OBS Studio (sin sobrescribir nada)", this);
	connect(btnImport, &QPushButton::clicked, this, [cb = callbacks.onImportObs]() {
		if (cb) cb();
	});
	layout->addWidget(btnImport);

	auto *btnAuth = new QPushButton("2. Conectar Twitch y YouTube Live (Configuración)", this);
	connect(btnAuth, &QPushButton::clicked, this, [cb = callbacks.onOpenConfig]() {
		if (cb) cb();
	});
	layout->addWidget(btnAuth);

	auto *btnChat = new QPushButton("3. Abrir / Cerrar Chat Transparente sobre juegos (Ctrl+Shift+T)", this);
	connect(btnChat, &QPushButton::clicked, this, [cb = callbacks.onToggleTransparentChat]() {
		if (cb) cb();
	});
	layout->addWidget(btnChat);

	auto *btnHub = new QPushButton("4. Abrir Durian Studio Hub completo", this);
	connect(btnHub, &QPushButton::clicked, this, [cb = callbacks.onOpenHub]() {
		if (cb) cb();
	});
	layout->addWidget(btnHub);

	auto *closeBtn = new QPushButton("Empezar a emitir", this);
	closeBtn->setObjectName("primary");
	connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
	layout->addSpacing(6);
	layout->addWidget(closeBtn);
}

} // namespace durian
