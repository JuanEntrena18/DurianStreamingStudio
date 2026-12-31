/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Multistream RTMP Dock
    Broadcast-grade UI with edit mode, key visibility toggle & in-place updates
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "multistream-dock.hpp"
#include "durian-ui-kit.hpp"
#include "multistream-manager.hpp"
#include "vertical-canvas.hpp"

#include <obs-frontend-api.h>

#include <QHBoxLayout>
#include <QJsonArray>
#include <QScrollArea>
#include <QSet>
#include <QStyle>

namespace durian {

namespace {

void setObjectNameRepolish(QWidget *w, const QString &objName)
{
	if (w && w->objectName() != objName) {
		w->setObjectName(objName);
		w->style()->unpolish(w);
		w->style()->polish(w);
	}
}

} // namespace

MultistreamDockWidget::MultistreamDockWidget(MultistreamManager *manager, QWidget *parent)
	: QWidget(parent),
	  m_manager(manager)
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);
	setStyleSheet(ui::consoleBaseStyleSheet());

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// ── 1. HEADER STRIP ──
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *headerRow = new QHBoxLayout(header);
	headerRow->setContentsMargins(10, 8, 10, 8);
	headerRow->setSpacing(6);
	auto *titleCol = new QVBoxLayout();
	titleCol->setSpacing(1);
	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kBroadcast, QColor("#E8B93C"), 15).pixmap(15, 15));
	headerRow->addWidget(icLbl);
	auto *title = new QLabel("Multistream RTMP", header);
	title->setObjectName("dockTitle");
	titleCol->addWidget(title);

	m_mainStreamLbl = new QLabel("Encoder GPU compartido", header);
	m_mainStreamLbl->setObjectName("mutedText");
	titleCol->addWidget(m_mainStreamLbl);
	headerRow->addLayout(titleCol, 1);

	m_toggleAddBtn = new QPushButton("Destino", header);
	m_toggleAddBtn->setIcon(ui::svgIcon(ui::icons::kPlus, QColor("#0C0E13"), 13));
	m_toggleAddBtn->setObjectName("btnAccent");
	m_toggleAddBtn->setCheckable(true);
	connect(m_toggleAddBtn, &QPushButton::toggled, this, [this](bool on) {
		if (!on) resetForm();
		m_addPanel->setVisible(on);
	});
	headerRow->addWidget(m_toggleAddBtn);
	outer->addWidget(header);

	auto *body = new QWidget(this);
	body->setProperty("durianRoot", true);
	auto *rootLayout = new QVBoxLayout(body);
	rootLayout->setContentsMargins(10, 9, 10, 9);
	rootLayout->setSpacing(8);

	// Global Start All / Stop All bar
	auto *bulkRow = new QHBoxLayout();
	bulkRow->setSpacing(6);
	m_startAllBtn = new QPushButton("Iniciar todos", body);
	m_startAllBtn->setIcon(ui::svgIcon(ui::icons::kPlay, QColor("#C8F5E1"), 12));
	m_startAllBtn->setObjectName("btnStart");
	connect(m_startAllBtn, &QPushButton::clicked, this, [this]() {
		if (!m_manager) return;
		const QString err = m_manager->startAllTargets();
		if (!err.isEmpty()) {
			m_feedbackLbl->setText(err);
			m_feedbackLbl->show();
		} else {
			m_feedbackLbl->hide();
		}
		refreshTargets();
	});
	bulkRow->addWidget(m_startAllBtn, 1);

	m_stopAllBtn = new QPushButton("Detener todos", body);
	m_stopAllBtn->setIcon(ui::svgIcon(ui::icons::kStop, QColor("#FFD8D9"), 12));
	m_stopAllBtn->setObjectName("btnDanger");
	connect(m_stopAllBtn, &QPushButton::clicked, this, [this]() {
		if (!m_manager) return;
		m_manager->stopAllTargets();
		refreshTargets();
	});
	bulkRow->addWidget(m_stopAllBtn, 1);
	rootLayout->addLayout(bulkRow);

	// ── 1b. NATIVE VERTICAL 9:16 CANVAS STRIP ──
	auto *vertStrip = new QFrame(body);
	vertStrip->setObjectName("durianStrip");
	auto *vertLay = new QVBoxLayout(vertStrip);
	vertLay->setContentsMargins(9, 7, 9, 7);
	vertLay->setSpacing(5);

	auto *vertHdr = new QHBoxLayout();
	vertHdr->setSpacing(6);
	auto *vertIconLbl = new QLabel(vertStrip);
	vertIconLbl->setPixmap(ui::svgIcon(ui::icons::kSmartphone, QColor("#D4A72C"), 14).pixmap(14, 14));
	vertHdr->addWidget(vertIconLbl);
	auto *vertTitle = new QLabel("Lienzo Vertical 9:16 (1080×1920)", vertStrip);
	vertTitle->setObjectName("dockTitle");
	vertHdr->addWidget(vertTitle, 1);
	vertLay->addLayout(vertHdr);

	auto *vertCtrlRow = new QHBoxLayout();
	vertCtrlRow->setSpacing(5);
	m_verticalLayoutCombo = new QComboBox(vertStrip);
	m_verticalLayoutCombo->setToolTip("Encuadre automático de la escena activa para destinos 9:16");
	m_verticalLayoutCombo->addItem("Centro 9:16 (Zoom)", static_cast<int>(VerticalLayoutMode::CenterCrop));
	m_verticalLayoutCombo->addItem("Completo 16:9 (Bandas)", static_cast<int>(VerticalLayoutMode::FitLetterbox));
	m_verticalLayoutCombo->addItem("Dividido: Cam + Juego", static_cast<int>(VerticalLayoutMode::SplitCamTop));
	connect(m_verticalLayoutCombo, &QComboBox::currentIndexChanged, this, [this](int) {
		if (!m_manager || !m_manager->verticalCanvas()) return;
		const auto mode = static_cast<VerticalLayoutMode>(m_verticalLayoutCombo->currentData().toInt());
		m_manager->verticalCanvas()->setLayoutMode(mode);
	});
	vertCtrlRow->addWidget(m_verticalLayoutCombo, 1);

	m_verticalBitrateCombo = new QComboBox(vertStrip);
	m_verticalBitrateCombo->setFixedWidth(92);
	m_verticalBitrateCombo->setToolTip("Bitrate del encoder H.264 vertical");
	m_verticalBitrateCombo->addItem("3500 kbps", 3500);
	m_verticalBitrateCombo->addItem("4500 kbps", 4500);
	m_verticalBitrateCombo->addItem("6000 kbps", 6000);
	m_verticalBitrateCombo->setCurrentIndex(1);
	connect(m_verticalBitrateCombo, &QComboBox::currentIndexChanged, this, [this](int) {
		if (!m_manager || !m_manager->verticalCanvas()) return;
		m_manager->verticalCanvas()->setBitrateKbps(m_verticalBitrateCombo->currentData().toInt());
	});
	vertCtrlRow->addWidget(m_verticalBitrateCombo);
	vertLay->addLayout(vertCtrlRow);
	rootLayout->addWidget(vertStrip);

	// ── 2. ADD / EDIT TARGET FORM ──
	m_addPanel = new QFrame(body);
	m_addPanel->setObjectName("durianStrip");
	auto *formLay = new QVBoxLayout(m_addPanel);
	formLay->setContentsMargins(9, 9, 9, 9);
	formLay->setSpacing(6);

	m_platformCombo = new QComboBox(m_addPanel);
	m_platformCombo->addItem(ui::svgIcon(ui::icons::kYouTube, QColor("#FF3B3F"), 15), "YouTube Live", "youtube");
	m_platformCombo->addItem(ui::svgIcon(ui::icons::kYouTube, QColor("#FF3B3F"), 15), "YouTube Shorts Live (9:16)", "shorts");
	m_platformCombo->addItem("TikTok Live (9:16)", "tiktok");
	m_platformCombo->addItem(ui::svgIcon(ui::icons::kTwitch, QColor("#A970FF"), 14), "Twitch", "twitch");
	m_platformCombo->addItem(ui::svgIcon(ui::icons::kKick, QColor("#53FC18"), 14), "Kick", "kick");
	m_platformCombo->addItem(ui::svgIcon(ui::icons::kKick, QColor("#53FC18"), 14), "Kick Vertical (9:16)", "kick_vertical");
	m_platformCombo->addItem("RTMP Personalizado", "custom");
	connect(m_platformCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
		if (!m_editingId.isEmpty()) return;
		const QString p = m_platformCombo->itemData(idx).toString();
		if (p == "youtube") {
			m_nameEdit->setText("YouTube Live");
			m_serverEdit->setText("rtmp://a.rtmp.youtube.com/live2");
			if (m_orientationCombo) m_orientationCombo->setCurrentIndex(0);
		} else if (p == "shorts") {
			m_nameEdit->setText("YouTube Shorts 9:16");
			m_serverEdit->setText("rtmp://a.rtmp.youtube.com/live2");
			if (m_orientationCombo) m_orientationCombo->setCurrentIndex(1);
		} else if (p == "tiktok") {
			m_nameEdit->setText("TikTok Live 9:16");
			m_serverEdit->setText("rtmp://push-rtmp-l11-va01.tiktokcdn.com/stage");
			if (m_orientationCombo) m_orientationCombo->setCurrentIndex(1);
		} else if (p == "twitch") {
			m_nameEdit->setText("Twitch");
			m_serverEdit->setText("rtmp://live.twitch.tv/app");
			if (m_orientationCombo) m_orientationCombo->setCurrentIndex(0);
		} else if (p == "kick") {
			m_nameEdit->setText("Kick");
			m_serverEdit->setText("rtmps://fa723fc1b171.global-contribute.live-video.net/app");
			if (m_orientationCombo) m_orientationCombo->setCurrentIndex(0);
		} else if (p == "kick_vertical") {
			m_nameEdit->setText("Kick Vertical 9:16");
			m_serverEdit->setText("rtmps://fa723fc1b171.global-contribute.live-video.net/app");
			if (m_orientationCombo) m_orientationCombo->setCurrentIndex(1);
		} else {
			m_nameEdit->setText("Destino RTMP");
			m_serverEdit->clear();
		}
	});
	formLay->addWidget(m_platformCombo);

	m_orientationCombo = new QComboBox(m_addPanel);
	m_orientationCombo->addItem("Horizontal 16:9 (Encoder GPU compartido)", false);
	m_orientationCombo->addItem("Vertical 9:16 (Lienzo nativo 1080×1920)", true);
	formLay->addWidget(m_orientationCombo);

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

	auto *eyeBtn = new QPushButton(m_addPanel);
	eyeBtn->setIcon(ui::svgIcon(ui::icons::kEye, QColor("#e2e8f0"), 14));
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
	formLay->addWidget(m_autoCheck);

	auto *formBtns = new QHBoxLayout();
	formBtns->setSpacing(6);
	m_saveBtn = new QPushButton("Guardar destino", m_addPanel);
	m_saveBtn->setObjectName("btnAccent");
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

	// ── 3. TARGETS LIST (IN-PLACE UPDATED STRIPS) ──
	auto *scroll = new QScrollArea(body);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_listContainer = new QWidget(scroll);
	m_listContainer->setProperty("durianRoot", true);
	m_listLayout = new QVBoxLayout(m_listContainer);
	m_listLayout->setContentsMargins(0, 0, 0, 0);
	m_listLayout->setSpacing(6);

	m_emptyLbl = new QLabel(
		"Sin destinos RTMP secundarios.\nAñade YouTube Live, Kick o Twitch con '+ Destino'.",
		m_listContainer);
	m_emptyLbl->setObjectName("emptyState");
	m_emptyLbl->setAlignment(Qt::AlignCenter);
	m_emptyLbl->setWordWrap(true);
	m_listLayout->addWidget(m_emptyLbl);
	m_listLayout->addStretch(1);

	scroll->setWidget(m_listContainer);
	rootLayout->addWidget(scroll, 1);

	m_feedbackLbl = new QLabel(body);
	m_feedbackLbl->setObjectName("mutedText");
	m_feedbackLbl->setWordWrap(true);
	m_feedbackLbl->hide();
	rootLayout->addWidget(m_feedbackLbl);

	outer->addWidget(body, 1);

	if (m_manager) {
		connect(m_manager, &MultistreamManager::targetsChanged, this, &MultistreamDockWidget::refreshTargets);
	}

	m_pollTimer = new QTimer(this);
	m_pollTimer->setInterval(2000);
	connect(m_pollTimer, &QTimer::timeout, this, &MultistreamDockWidget::refreshTargets);
	m_pollTimer->start();

	refreshTargets();
}

void MultistreamDockWidget::resetForm()
{
	m_editingId.clear();
	m_keyEdit->clear();
	m_keyEdit->setPlaceholderText("Clave de emisión (Stream Key)");
	m_saveBtn->setText("Guardar destino");
}

void MultistreamDockWidget::openFormForEdit(const QString &id, const QString &platform, const QString &name,
					    const QString &server, bool autoStart, bool vertical)
{
	m_editingId = id;
	const int idx = m_platformCombo->findData(platform.toLower());
	if (idx >= 0) m_platformCombo->setCurrentIndex(idx);
	if (m_orientationCombo) m_orientationCombo->setCurrentIndex(vertical ? 1 : 0);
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
	obj["vertical"] = m_orientationCombo ? m_orientationCombo->currentData().toBool() : false;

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
	refreshTargets();
}

MultistreamDockWidget::TargetCardWidgets MultistreamDockWidget::createTargetCard(const QString &id)
{
	TargetCardWidgets w;
	w.card = new QFrame(m_listContainer);
	w.card->setObjectName("durianStrip");

	auto *cLay = new QVBoxLayout(w.card);
	cLay->setContentsMargins(9, 8, 9, 8);
	cLay->setSpacing(5);

	auto *topRow = new QHBoxLayout();
	topRow->setSpacing(6);

	w.pill = new QLabel("Listo", w.card);
	w.pill->setObjectName("pillIdle");
	topRow->addWidget(w.pill);

	w.titleLbl = new QLabel(w.card);
	w.titleLbl->setObjectName("dockTitle");
	topRow->addWidget(w.titleLbl, 1);

	w.actionBtn = new QPushButton("Iniciar", w.card);
	w.actionBtn->setObjectName("btnStart");
	connect(w.actionBtn, &QPushButton::clicked, this, [this, id]() {
		if (!m_manager || !m_cards.contains(id)) return;
		if (m_cards[id].active || m_cards[id].starting) {
			m_manager->stopTarget(id);
			m_feedbackLbl->hide();
		} else {
			QString err;
			if (!m_manager->startTarget(id, &err)) {
				m_feedbackLbl->setText(err);
				m_feedbackLbl->show();
			} else {
				m_feedbackLbl->hide();
			}
		}
		refreshTargets();
	});
	topRow->addWidget(w.actionBtn);

	w.editBtn = new QPushButton(w.card);
	w.editBtn->setIcon(ui::svgIcon(ui::icons::kEdit, QColor("#e2e8f0"), 13));
	w.editBtn->setFixedWidth(28);
	w.editBtn->setToolTip("Editar destino");
	connect(w.editBtn, &QPushButton::clicked, this, [this, id]() {
		if (!m_cards.contains(id)) return;
		const TargetCardWidgets &card = m_cards[id];
		openFormForEdit(id, card.platform, card.name, card.server, card.autoStart, card.vertical);
	});
	topRow->addWidget(w.editBtn);

	auto *delBtn = new QPushButton(w.card);
	delBtn->setIcon(ui::svgIcon(ui::icons::kClose, QColor("#fca5a5"), 12));
	delBtn->setFixedWidth(28);
	delBtn->setToolTip("Eliminar destino");
	connect(delBtn, &QPushButton::clicked, this, [this, id]() {
		if (!m_manager) return;
		m_manager->removeTarget(id);
		refreshTargets();
	});
	topRow->addWidget(delBtn);
	cLay->addLayout(topRow);

	w.metaLbl = new QLabel(w.card);
	w.metaLbl->setObjectName("mutedText");
	cLay->addWidget(w.metaLbl);

	w.errLbl = new QLabel(w.card);
	w.errLbl->setObjectName("errText");
	w.errLbl->setWordWrap(true);
	w.errLbl->hide();
	cLay->addWidget(w.errLbl);

	return w;
}

void MultistreamDockWidget::updateTargetCard(TargetCardWidgets &w, const QJsonObject &o, bool mainLive)
{
	w.platform = o.value("platform").toString();
	w.name = o.value("name").toString();
	w.server = o.value("server").toString();
	w.autoStart = o.value("autoStart").toBool();
	w.vertical = o.value("vertical").toBool();
	w.starting = o.value("starting").toBool();
	w.active = o.value("active").toBool();

	const bool hasKey = o.value("hasKey").toBool();
	const bool reconnecting = o.value("reconnecting").toBool();
	const double mb = o.value("totalBytes").toDouble() / (1024.0 * 1024.0);
	const int dropped = o.value("droppedFrames").toInt();
	const QString lastErr = o.value("lastError").toString();

	setObjectNameRepolish(w.card, w.active ? QStringLiteral("durianStripOk") : QStringLiteral("durianStrip"));

	w.pill->setText(w.active ? QStringLiteral("En directo")
				 : (w.starting ? QStringLiteral("Conectando")
					       : (reconnecting ? QStringLiteral("Reconectando") : QStringLiteral("Listo"))));
	setObjectNameRepolish(w.pill, w.active ? QStringLiteral("pillOk")
					       : ((w.starting || reconnecting) ? QStringLiteral("pillWarn")
									       : QStringLiteral("pillIdle")));

	w.titleLbl->setText(w.name);

	if (w.active || w.starting) {
		w.actionBtn->setText(QStringLiteral("Detener"));
		w.actionBtn->setEnabled(true);
		setObjectNameRepolish(w.actionBtn, QStringLiteral("btnDanger"));
	} else {
		w.actionBtn->setText(QStringLiteral("Iniciar"));
		w.actionBtn->setEnabled(hasKey);
		w.actionBtn->setToolTip(mainLive ? QStringLiteral("Iniciar emisión RTMP secundaria")
						 : QStringLiteral("Inicia primero la emisión principal en OBS"));
		setObjectNameRepolish(w.actionBtn, QStringLiteral("btnStart"));
	}

	w.editBtn->setEnabled(!w.active && !w.starting);

	const QString aspectTag = w.vertical ? QStringLiteral("[9:16] ") : QStringLiteral("[16:9] ");
	const QString meta =
		aspectTag +
		(w.active ? QStringLiteral("%1 MB enviados, %2 frames perdidos").arg(QString::number(mb, 'f', 1)).arg(dropped)
			  : (w.starting ? QStringLiteral("Conectando a ") + w.server
					: (!hasKey ? QStringLiteral("Falta la Stream Key (edita este destino)")
						   : (w.autoStart ? QStringLiteral("Auto-inicio — ") + w.server
								  : QStringLiteral("Manual — ") + w.server))));
	w.metaLbl->setText(meta);

	if (lastErr.isEmpty()) {
		w.errLbl->hide();
	} else {
		w.errLbl->setText(lastErr);
		w.errLbl->show();
	}
}

void MultistreamDockWidget::refreshTargets()
{
	if (!m_manager) return;

	const bool mainLive = obs_frontend_streaming_active();
	m_mainStreamLbl->setText(mainLive ? "Emisión principal activa, encoder GPU compartido"
					  : "Inicia la emisión principal para activar destinos");

	const QJsonArray arr = m_manager->statusJson();
	m_startAllBtn->setEnabled(!arr.isEmpty());
	m_stopAllBtn->setEnabled(!arr.isEmpty());
	m_emptyLbl->setVisible(arr.isEmpty());

	QSet<QString> seenIds;
	seenIds.reserve(arr.size());

	for (const QJsonValue &v : arr) {
		const QJsonObject o = v.toObject();
		const QString id = o.value("id").toString();
		if (id.isEmpty()) continue;
		seenIds.insert(id);

		auto it = m_cards.find(id);
		if (it == m_cards.end()) {
			TargetCardWidgets created = createTargetCard(id);
			// Insert before trailing stretch (last item in m_listLayout)
			m_listLayout->insertWidget(m_listLayout->count() - 1, created.card);
			it = m_cards.insert(id, created);
		}
		updateTargetCard(it.value(), o, mainLive);
	}

	// Remove cards for deleted targets only
	for (auto it = m_cards.begin(); it != m_cards.end();) {
		if (!seenIds.contains(it.key())) {
			m_listLayout->removeWidget(it.value().card);
			it.value().card->deleteLater();
			it = m_cards.erase(it);
		} else {
			++it;
		}
	}
}

} // namespace durian
