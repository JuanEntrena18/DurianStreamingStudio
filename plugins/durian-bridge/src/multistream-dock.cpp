/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Multistream RTMP Dock
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "multistream-dock.hpp"
#include "multistream-manager.hpp"

#include <obs-frontend-api.h>

#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QPushButton>
#include <QScrollArea>

namespace durian {

MultistreamDockWidget::MultistreamDockWidget(MultistreamManager *manager, QWidget *parent)
	: QWidget(parent),
	  m_manager(manager)
{
	setMinimumSize(260, 220);
	setStyleSheet(
		"QWidget#msRoot { background: #090814; color: #f1f5f9; }"
		"QWidget#msCard { background: #131126; border: 1px solid #2a2648; border-radius: 8px; }"
		"QLabel#msTitle { color: #f8fafc; font-size: 12px; font-weight: 700; }"
		"QLabel#msSub { color: #94a3b8; font-size: 10px; }"
		"QLabel#msErr { color: #fca5a5; font-size: 10px; }"
		"QLineEdit, QComboBox { background: #0d0b1a; color: #f8fafc; border: 1px solid #2e2950; border-radius: 6px; padding: 4px 7px; font-size: 11px; }"
		"QPushButton { background: #1a1733; color: #e2e8f0; border: 1px solid #2e2950; border-radius: 6px; padding: 4px 8px; font-size: 11px; font-weight: 700; }"
		"QPushButton:hover { border-color: #8b5cf6; color: #ffffff; }"
		"QPushButton#primary { background: #7c3aed; border-color: #a78bfa; color: #ffffff; }"
		"QPushButton#startBtn { background: #10b981; border-color: #34d399; color: #052e16; }"
		"QPushButton#startBtn:disabled { background: #1f2937; border-color: #374151; color: #6b7280; }"
		"QPushButton#stopBtn { background: rgba(239,68,68,45); border-color: rgba(239,68,68,120); color: #fca5a5; }");
	setObjectName("msRoot");

	auto *rootLayout = new QVBoxLayout(this);
	rootLayout->setContentsMargins(10, 10, 10, 10);
	rootLayout->setSpacing(8);

	// Header
	auto *headerRow = new QHBoxLayout();
	auto *titleCol = new QVBoxLayout();
	titleCol->setSpacing(1);
	auto *title = new QLabel("Multistream RTMP", this);
	title->setObjectName("msTitle");
	titleCol->addWidget(title);

	m_mainStreamLbl = new QLabel("Encoder GPU compartido · 0% carga extra", this);
	m_mainStreamLbl->setObjectName("msSub");
	titleCol->addWidget(m_mainStreamLbl);
	headerRow->addLayout(titleCol, 1);

	auto *toggleAddBtn = new QPushButton("+ Destino", this);
	toggleAddBtn->setObjectName("primary");
	toggleAddBtn->setCheckable(true);
	connect(toggleAddBtn, &QPushButton::toggled, this, [this](bool on) { m_addPanel->setVisible(on); });
	headerRow->addWidget(toggleAddBtn);
	rootLayout->addLayout(headerRow);

	// Add Target Form
	m_addPanel = new QWidget(this);
	m_addPanel->setObjectName("msCard");
	auto *formLay = new QVBoxLayout(m_addPanel);
	formLay->setContentsMargins(8, 8, 8, 8);
	formLay->setSpacing(6);

	m_platformCombo = new QComboBox(m_addPanel);
	m_platformCombo->addItem("YouTube Live", "youtube");
	m_platformCombo->addItem("Twitch", "twitch");
	m_platformCombo->addItem("Kick", "kick");
	m_platformCombo->addItem("RTMP Personalizado", "custom");
	connect(m_platformCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
		const QString p = m_platformCombo->itemData(idx).toString();
		if (p == "youtube") {
			m_nameEdit->setText("YouTube Live");
			m_serverEdit->setText("rtmp://a.rtmp.youtube.com/live2");
		} else if (p == "twitch") {
			m_nameEdit->setText("Twitch");
			m_serverEdit->setText("rtmp://live.twitch.tv/app");
		} else if (p == "kick") {
			m_nameEdit->setText("Kick");
			m_serverEdit->setText("rtmps://fa723fc1b171.global-contribute.live-video.net/app");
		} else {
			m_nameEdit->setText("Destino RTMP");
			m_serverEdit->clear();
		}
	});
	formLay->addWidget(m_platformCombo);

	m_nameEdit = new QLineEdit("YouTube Live", m_addPanel);
	m_nameEdit->setPlaceholderText("Nombre del destino");
	formLay->addWidget(m_nameEdit);

	m_serverEdit = new QLineEdit("rtmp://a.rtmp.youtube.com/live2", m_addPanel);
	m_serverEdit->setPlaceholderText("URL del servidor RTMP");
	formLay->addWidget(m_serverEdit);

	m_keyEdit = new QLineEdit(m_addPanel);
	m_keyEdit->setEchoMode(QLineEdit::Password);
	m_keyEdit->setPlaceholderText("Clave de emisión (Stream Key)");
	formLay->addWidget(m_keyEdit);

	m_autoCheck = new QCheckBox("Auto-iniciar con la transmisión principal", m_addPanel);
	m_autoCheck->setChecked(true);
	m_autoCheck->setStyleSheet("color: #cbd5e1; font-size: 11px;");
	formLay->addWidget(m_autoCheck);

	auto *saveBtn = new QPushButton("Guardar destino", m_addPanel);
	saveBtn->setObjectName("primary");
	connect(saveBtn, &QPushButton::clicked, this, &MultistreamDockWidget::handleAddTarget);
	formLay->addWidget(saveBtn);

	m_addPanel->hide();
	rootLayout->addWidget(m_addPanel);

	// Targets Scroll Area
	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	m_listContainer = new QWidget(scroll);
	m_listContainer->setObjectName("msRoot");
	m_listLayout = new QVBoxLayout(m_listContainer);
	m_listLayout->setContentsMargins(0, 0, 0, 0);
	m_listLayout->setSpacing(6);
	m_listLayout->addStretch(1);
	scroll->setWidget(m_listContainer);
	rootLayout->addWidget(scroll, 1);

	m_feedbackLbl = new QLabel(this);
	m_feedbackLbl->setObjectName("msSub");
	m_feedbackLbl->setWordWrap(true);
	m_feedbackLbl->hide();
	rootLayout->addWidget(m_feedbackLbl);

	m_pollTimer = new QTimer(this);
	m_pollTimer->setInterval(2000);
	connect(m_pollTimer, &QTimer::timeout, this, &MultistreamDockWidget::refreshTargets);
	m_pollTimer->start();

	refreshTargets();
}

void MultistreamDockWidget::handleAddTarget()
{
	if (!m_manager) return;
	QJsonObject obj;
	obj["platform"] = m_platformCombo->currentData().toString();
	obj["name"] = m_nameEdit->text().trimmed();
	obj["server"] = m_serverEdit->text().trimmed();
	obj["key"] = m_keyEdit->text().trimmed();
	obj["autoStart"] = m_autoCheck->isChecked();

	QString err;
	if (!m_manager->upsertTarget(obj, &err)) {
		m_feedbackLbl->setText(err);
		m_feedbackLbl->show();
		return;
	}
	m_keyEdit->clear();
	m_addPanel->hide();
	m_feedbackLbl->setText("✓ Destino RTMP guardado.");
	m_feedbackLbl->show();
	refreshTargets();
}

void MultistreamDockWidget::refreshTargets()
{
	if (!m_manager) return;

	const bool mainLive = obs_frontend_streaming_active();
	m_mainStreamLbl->setText(mainLive ? "● Emisión principal ACTIVA · 0% carga GPU extra"
					  : "Inicia la emisión principal para activar destinos");

	while (m_listLayout->count() > 1) {
		QLayoutItem *it = m_listLayout->takeAt(0);
		if (QWidget *w = it->widget()) w->deleteLater();
		delete it;
	}

	const QJsonArray arr = m_manager->statusJson();
	if (arr.isEmpty()) {
		auto *empty = new QLabel("Sin destinos RTMP secundarios.\nPulsa '+ Destino' para añadir YouTube Live o Kick.",
					 m_listContainer);
		empty->setObjectName("msSub");
		empty->setAlignment(Qt::AlignCenter);
		empty->setWordWrap(true);
		m_listLayout->insertWidget(0, empty);
		return;
	}

	int rowIdx = 0;
	for (const QJsonValue &v : arr) {
		const QJsonObject o = v.toObject();
		const QString id = o.value("id").toString();
		const QString name = o.value("name").toString();
		const QString plat = o.value("platform").toString().toUpper();
		const bool active = o.value("active").toBool();
		const bool autoStart = o.value("autoStart").toBool();
		const double mb = o.value("totalBytes").toDouble() / (1024.0 * 1024.0);
		const int dropped = o.value("droppedFrames").toInt();
		const QString lastErr = o.value("lastError").toString();

		auto *card = new QWidget(m_listContainer);
		card->setObjectName("msCard");
		auto *cLay = new QVBoxLayout(card);
		cLay->setContentsMargins(8, 7, 8, 7);
		cLay->setSpacing(4);

		auto *topRow = new QHBoxLayout();
		auto *lbl = new QLabel(QString("[%1] %2").arg(plat, name), card);
		lbl->setObjectName("msTitle");
		topRow->addWidget(lbl, 1);

		if (active) {
			auto *stopBtn = new QPushButton("Detener", card);
			stopBtn->setObjectName("stopBtn");
			connect(stopBtn, &QPushButton::clicked, this, [this, id]() {
				m_manager->stopTarget(id);
				refreshTargets();
			});
			topRow->addWidget(stopBtn);
		} else {
			auto *startBtn = new QPushButton("Iniciar", card);
			startBtn->setObjectName("startBtn");
			startBtn->setEnabled(mainLive);
			connect(startBtn, &QPushButton::clicked, this, [this, id]() {
				QString err;
				if (!m_manager->startTarget(id, &err)) {
					m_feedbackLbl->setText(err);
					m_feedbackLbl->show();
				}
				refreshTargets();
			});
			topRow->addWidget(startBtn);
		}

		auto *delBtn = new QPushButton("✕", card);
		delBtn->setFixedWidth(24);
		connect(delBtn, &QPushButton::clicked, this, [this, id]() {
			m_manager->removeTarget(id);
			refreshTargets();
		});
		topRow->addWidget(delBtn);
		cLay->addLayout(topRow);

		const QString meta = active
					     ? QString("● EN VIVO · %1 MB · %2 frames perdidos")
						       .arg(QString::number(mb, 'f', 1))
						       .arg(dropped)
					     : (autoStart ? "Auto-inicio activado" : "Inicio manual");
		auto *metaLbl = new QLabel(meta, card);
		metaLbl->setObjectName("msSub");
		cLay->addWidget(metaLbl);

		if (!lastErr.isEmpty()) {
			auto *errLbl = new QLabel(lastErr, card);
			errLbl->setObjectName("msErr");
			errLbl->setWordWrap(true);
			cLay->addWidget(errLbl);
		}

		m_listLayout->insertWidget(rowIdx++, card);
	}
}

} // namespace durian
