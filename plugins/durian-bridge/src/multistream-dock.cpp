/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Multistream RTMP Dock
    Broadcast-grade UI with edit mode, key visibility toggle & no-flicker sync
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "multistream-dock.hpp"
#include "multistream-manager.hpp"

#include <obs-frontend-api.h>

#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QScrollArea>

namespace durian {

MultistreamDockWidget::MultistreamDockWidget(MultistreamManager *manager, QWidget *parent)
	: QWidget(parent),
	  m_manager(manager)
{
	setObjectName("msRoot");
	setMinimumSize(260, 240);
	setStyleSheet(
		"QWidget#msRoot { background: #0a0c14; color: #f1f5f9; font-family: 'Segoe UI', sans-serif; }"
		"QWidget#msCard { background: #121624; border: 1px solid #21273c; border-radius: 9px; }"
		"QWidget#msCardLive { background: #102420; border: 1.5px solid #10b981; border-radius: 9px; }"
		"QLabel#msTitle { color: #f8fafc; font-size: 12px; font-weight: 800; }"
		"QLabel#msSub { color: #94a3b8; font-size: 10px; font-weight: 600; }"
		"QLabel#msErr { color: #fca5a5; font-size: 10px; font-weight: 700; }"
		"QLabel#pillLive { background: #10b981; color: #052e16; border-radius: 4px; padding: 2px 6px; font-size: 9px; font-weight: 900; }"
		"QLabel#pillWarn { background: #f59e0b; color: #1c1917; border-radius: 4px; padding: 2px 6px; font-size: 9px; font-weight: 900; }"
		"QLabel#pillIdle { background: #1e2438; color: #94a3b8; border-radius: 4px; padding: 2px 6px; font-size: 9px; font-weight: 800; }"
		"QLineEdit, QComboBox { background: #0e111d; color: #f8fafc; border: 1px solid #27304a; border-radius: 6px; padding: 6px 8px; font-size: 11px; }"
		"QLineEdit:focus, QComboBox:focus { border-color: #8b5cf6; }"
		"QPushButton { background: #161b2c; color: #e2e8f0; border: 1px solid #29314a; border-radius: 7px; padding: 6px 9px; font-size: 11px; font-weight: 800; }"
		"QPushButton:hover { background: #1f263d; border-color: #8b5cf6; color: #ffffff; }"
		"QPushButton#primary { background: #6d28d9; border-color: #a78bfa; color: #ffffff; }"
		"QPushButton#primary:hover { background: #7c3aed; }"
		"QPushButton#startBtn { background: #0f3d2e; border: 1px solid #10b981; color: #d1fae5; }"
		"QPushButton#startBtn:hover { background: #14533e; color: #ffffff; }"
		"QPushButton#startBtn:disabled { background: #141827; border-color: #21273c; color: #475569; }"
		"QPushButton#stopBtn { background: #5c141d; border: 1px solid #ef4444; color: #fecaca; }"
		"QPushButton#stopBtn:hover { background: #7f1d1d; color: #ffffff; }");

	auto *rootLayout = new QVBoxLayout(this);
	rootLayout->setContentsMargins(10, 10, 10, 10);
	rootLayout->setSpacing(8);

	// ── 1. HEADER ──
	auto *headerRow = new QHBoxLayout();
	headerRow->setSpacing(6);
	auto *titleCol = new QVBoxLayout();
	titleCol->setSpacing(1);
	auto *title = new QLabel("MULTISTREAM RTMP", this);
	title->setObjectName("msTitle");
	titleCol->addWidget(title);

	m_mainStreamLbl = new QLabel("Encoder GPU compartido · 0% carga extra", this);
	m_mainStreamLbl->setObjectName("msSub");
	titleCol->addWidget(m_mainStreamLbl);
	headerRow->addLayout(titleCol, 1);

	m_toggleAddBtn = new QPushButton("+ Destino", this);
	m_toggleAddBtn->setObjectName("primary");
	m_toggleAddBtn->setCheckable(true);
	connect(m_toggleAddBtn, &QPushButton::toggled, this, [this](bool on) {
		if (!on) resetForm();
		m_addPanel->setVisible(on);
	});
	headerRow->addWidget(m_toggleAddBtn);
	rootLayout->addLayout(headerRow);

	// Global Start All / Stop All bar
	auto *bulkRow = new QHBoxLayout();
	bulkRow->setSpacing(6);
	m_startAllBtn = new QPushButton("▶ Iniciar todos", this);
	m_startAllBtn->setObjectName("startBtn");
	connect(m_startAllBtn, &QPushButton::clicked, this, [this]() {
		if (!m_manager) return;
		m_manager->startAllTargets();
		refreshTargets(true);
	});
	bulkRow->addWidget(m_startAllBtn, 1);

	m_stopAllBtn = new QPushButton("■ Detener todos", this);
	m_stopAllBtn->setObjectName("stopBtn");
	connect(m_stopAllBtn, &QPushButton::clicked, this, [this]() {
		if (!m_manager) return;
		m_manager->stopAllTargets();
		refreshTargets(true);
	});
	bulkRow->addWidget(m_stopAllBtn, 1);
	rootLayout->addLayout(bulkRow);

	// ── 2. ADD / EDIT TARGET FORM ──
	m_addPanel = new QWidget(this);
	m_addPanel->setObjectName("msCard");
	auto *formLay = new QVBoxLayout(m_addPanel);
	formLay->setContentsMargins(9, 9, 9, 9);
	formLay->setSpacing(6);

	m_platformCombo = new QComboBox(m_addPanel);
	m_platformCombo->addItem("YouTube Live", "youtube");
	m_platformCombo->addItem("Twitch", "twitch");
	m_platformCombo->addItem("Kick", "kick");
	m_platformCombo->addItem("RTMP Personalizado", "custom");
	connect(m_platformCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
		if (!m_editingId.isEmpty()) return;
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
	m_serverEdit->setPlaceholderText("URL del servidor RTMP (rtmp://... o rtmps://...)");
	formLay->addWidget(m_serverEdit);

	auto *keyRow = new QHBoxLayout();
	keyRow->setSpacing(4);
	m_keyEdit = new QLineEdit(m_addPanel);
	m_keyEdit->setEchoMode(QLineEdit::Password);
	m_keyEdit->setPlaceholderText("Clave de emisión (Stream Key)");
	keyRow->addWidget(m_keyEdit, 1);

	auto *eyeBtn = new QPushButton("👁", m_addPanel);
	eyeBtn->setCheckable(true);
	eyeBtn->setFixedWidth(30);
	eyeBtn->setToolTip("Mostrar / Ocultar Stream Key");
	connect(eyeBtn, &QPushButton::toggled, this, [this](bool show) {
		m_keyEdit->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
	});
	keyRow->addWidget(eyeBtn);
	formLay->addLayout(keyRow);

	m_autoCheck = new QCheckBox("Auto-iniciar con la transmisión principal", m_addPanel);
	m_autoCheck->setChecked(true);
	m_autoCheck->setStyleSheet("color: #cbd5e1; font-size: 11px;");
	formLay->addWidget(m_autoCheck);

	auto *formBtns = new QHBoxLayout();
	formBtns->setSpacing(6);
	m_saveBtn = new QPushButton("Guardar destino", m_addPanel);
	m_saveBtn->setObjectName("primary");
	connect(m_saveBtn, &QPushButton::clicked, this, &MultistreamDockWidget::handleSaveTarget);
	formBtns->addWidget(m_saveBtn, 1);

	auto *cancelBtn = new QPushButton("Cancelar", m_addPanel);
	connect(cancelBtn, &QPushButton::clicked, this, [this]() {
		resetForm();
		m_toggleAddBtn->setChecked(false);
		m_addPanel->hide();
	});
	formBtns->addWidget(cancelBtn);
	formLay->addLayout(formBtns);

	m_addPanel->hide();
	rootLayout->addWidget(m_addPanel);

	// ── 3. TARGETS LIST ──
	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_listContainer = new QWidget(scroll);
	m_listContainer->setObjectName("msRoot");
	m_listLayout = new QVBoxLayout(m_listContainer);
	m_listLayout->setContentsMargins(0, 0, 0, 0);
	m_listLayout->setSpacing(7);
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
	connect(m_pollTimer, &QTimer::timeout, this, [this]() { refreshTargets(false); });
	m_pollTimer->start();

	refreshTargets(true);
}

void MultistreamDockWidget::resetForm()
{
	m_editingId.clear();
	m_keyEdit->clear();
	m_keyEdit->setPlaceholderText("Clave de emisión (Stream Key)");
	m_saveBtn->setText("Guardar destino");
}

void MultistreamDockWidget::openFormForEdit(const QString &id, const QString &platform, const QString &name,
					    const QString &server, bool autoStart)
{
	m_editingId = id;
	const int idx = m_platformCombo->findData(platform.toLower());
	if (idx >= 0) m_platformCombo->setCurrentIndex(idx);
	m_nameEdit->setText(name);
	m_serverEdit->setText(server);
	m_keyEdit->clear();
	m_keyEdit->setPlaceholderText("Dejar vacío para mantener la clave actual");
	m_autoCheck->setChecked(autoStart);
	m_saveBtn->setText("Actualizar destino");
	m_toggleAddBtn->setChecked(true);
	m_addPanel->show();
}

void MultistreamDockWidget::handleSaveTarget()
{
	if (!m_manager) return;
	QJsonObject obj;
	if (!m_editingId.isEmpty()) obj["id"] = m_editingId;
	obj["platform"] = m_platformCombo->currentData().toString();
	obj["name"] = m_nameEdit->text().trimmed();
	obj["server"] = m_serverEdit->text().trimmed();
	obj["key"] = m_keyEdit->text().trimmed();
	obj["autoStart"] = m_autoCheck->isChecked();

	QString err;
	if (!m_manager->upsertTarget(obj, &err)) {
		m_feedbackLbl->setText("⚠ " + err);
		m_feedbackLbl->show();
		return;
	}
	const bool wasEdit = !m_editingId.isEmpty();
	resetForm();
	m_toggleAddBtn->setChecked(false);
	m_addPanel->hide();
	m_feedbackLbl->setText(wasEdit ? "✓ Destino RTMP actualizado." : "✓ Destino RTMP guardado.");
	m_feedbackLbl->show();
	refreshTargets(true);
}

void MultistreamDockWidget::refreshTargets(bool force)
{
	if (!m_manager) return;

	const bool mainLive = obs_frontend_streaming_active();
	m_mainStreamLbl->setText(mainLive ? "● Emisión principal ACTIVA · 0% carga GPU extra"
					  : "Inicia la emisión principal para activar destinos");

	const QJsonArray arr = m_manager->statusJson();
	m_startAllBtn->setEnabled(mainLive && !arr.isEmpty());
	m_stopAllBtn->setEnabled(!arr.isEmpty());

	// Compute compact state signature to avoid destroying buttons while user is clicking
	QString sig = mainLive ? "1|" : "0|";
	for (const QJsonValue &v : arr) {
		const QJsonObject o = v.toObject();
		const double mb = o.value("totalBytes").toDouble() / (1024.0 * 1024.0);
		sig += QString("%1:%2:%3:%4:%5:%6:%7|")
			       .arg(o.value("id").toString())
			       .arg(o.value("name").toString())
			       .arg(o.value("active").toBool())
			       .arg(o.value("reconnecting").toBool())
			       .arg(QString::number(mb, 'f', 1))
			       .arg(o.value("droppedFrames").toInt())
			       .arg(o.value("lastError").toString());
	}
	if (!force && sig == m_lastSignature) {
		return;
	}
	m_lastSignature = sig;

	while (m_listLayout->count() > 1) {
		QLayoutItem *it = m_listLayout->takeAt(0);
		if (QWidget *w = it->widget()) w->deleteLater();
		delete it;
	}

	if (arr.isEmpty()) {
		auto *empty = new QLabel(
			"Sin destinos RTMP secundarios.\nPulsa '+ Destino' para añadir YouTube Live, Kick o Twitch.",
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
		const QString platRaw = o.value("platform").toString();
		const QString plat = platRaw.toUpper();
		const QString server = o.value("server").toString();
		const bool hasKey = o.value("hasKey").toBool();
		const bool active = o.value("active").toBool();
		const bool reconnecting = o.value("reconnecting").toBool();
		const bool autoStart = o.value("autoStart").toBool();
		const double mb = o.value("totalBytes").toDouble() / (1024.0 * 1024.0);
		const int dropped = o.value("droppedFrames").toInt();
		const QString lastErr = o.value("lastError").toString();

		auto *card = new QWidget(m_listContainer);
		card->setObjectName(active ? "msCardLive" : "msCard");
		auto *cLay = new QVBoxLayout(card);
		cLay->setContentsMargins(9, 8, 9, 8);
		cLay->setSpacing(5);

		auto *topRow = new QHBoxLayout();
		topRow->setSpacing(5);

		auto *pill = new QLabel(active ? "● LIVE" : (reconnecting ? "● RECON." : "LISTO"), card);
		pill->setObjectName(active ? "pillLive" : (reconnecting ? "pillWarn" : "pillIdle"));
		topRow->addWidget(pill);

		auto *lbl = new QLabel(QString("[%1] %2").arg(plat, name), card);
		lbl->setObjectName("msTitle");
		topRow->addWidget(lbl, 1);

		if (active) {
			auto *stopBtn = new QPushButton("Detener", card);
			stopBtn->setObjectName("stopBtn");
			connect(stopBtn, &QPushButton::clicked, this, [this, id]() {
				m_manager->stopTarget(id);
				refreshTargets(true);
			});
			topRow->addWidget(stopBtn);
		} else {
			auto *startBtn = new QPushButton("Iniciar", card);
			startBtn->setObjectName("startBtn");
			startBtn->setEnabled(mainLive && hasKey);
			connect(startBtn, &QPushButton::clicked, this, [this, id]() {
				QString err;
				if (!m_manager->startTarget(id, &err)) {
					m_feedbackLbl->setText("⚠ " + err);
					m_feedbackLbl->show();
				}
				refreshTargets(true);
			});
			topRow->addWidget(startBtn);
		}

		auto *editBtn = new QPushButton("✎", card);
		editBtn->setFixedWidth(26);
		editBtn->setToolTip("Editar destino");
		editBtn->setEnabled(!active);
		connect(editBtn, &QPushButton::clicked, this, [this, id, platRaw, name, server, autoStart]() {
			openFormForEdit(id, platRaw, name, server, autoStart);
		});
		topRow->addWidget(editBtn);

		auto *delBtn = new QPushButton("✕", card);
		delBtn->setFixedWidth(26);
		delBtn->setToolTip("Eliminar destino");
		connect(delBtn, &QPushButton::clicked, this, [this, id]() {
			m_manager->removeTarget(id);
			refreshTargets(true);
		});
		topRow->addWidget(delBtn);
		cLay->addLayout(topRow);

		const QString meta =
			active ? QString("%1 MB enviados · %2 frames perdidos").arg(QString::number(mb, 'f', 1)).arg(dropped)
			       : (!hasKey ? "⚠ Falta Stream Key (pulsa ✎ para añadirla)"
					  : (autoStart ? "Auto-inicio activado · " + server : "Inicio manual · " + server));
		auto *metaLbl = new QLabel(meta, card);
		metaLbl->setObjectName("msSub");
		cLay->addWidget(metaLbl);

		if (!lastErr.isEmpty()) {
			auto *errLbl = new QLabel("⚠ " + lastErr, card);
			errLbl->setObjectName("msErr");
			errLbl->setWordWrap(true);
			cLay->addWidget(errLbl);
		}

		m_listLayout->insertWidget(rowIdx++, card);
	}
}

} // namespace durian
