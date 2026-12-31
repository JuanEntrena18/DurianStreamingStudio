/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Custom Commands Manager Dock
    Full CRUD (Twitch + YouTube), variables helper, aliases, cooldowns, JSON I/O
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "commands-dock.hpp"
#include "durian-api-client.hpp"
#include "durian-ui-kit.hpp"

#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QNetworkReply>
#include <QScrollArea>

namespace durian {

CommandsDockWidget::CommandsDockWidget(DurianApiClient *api, QWidget *parent) : QWidget(parent), m_api(api)
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);
	setStyleSheet(
		ui::consoleBaseStyleSheet() +
		"QLabel#cmdTrigger { color: #FBE49E; font-size: 13px; font-weight: 700; }"
		"QPushButton#varChip { background: #13161F; color: #8F98AC; border: 1px solid #262C3D; "
		"  border-radius: 4px; padding: 2px 6px; font-size: 10px; font-weight: 600; }"
		"QPushButton#varChip:hover { color: #FBE49E; border-color: #E8B93C; }");

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// ── 1. HEADER STRIP ──
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kTerminal, QColor("#D4A72C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Comandos", header);
	title->setObjectName("dockTitle");
	hLay->addWidget(title);

	m_countBadge = new QLabel("0", header);
	m_countBadge->setObjectName("monoCount");
	m_countBadge->setFont(ui::monoFont(9, QFont::Bold));
	hLay->addWidget(m_countBadge);
	hLay->addStretch(1);

	auto *ioBtn = new QPushButton("JSON", header);
	ioBtn->setObjectName("btnQuiet");
	ioBtn->setToolTip("Importar o exportar comandos en JSON");
	connect(ioBtn, &QPushButton::clicked, this, [this, ioBtn]() {
		QMenu menu(this);
		menu.addAction("Importar comandos (JSON)...", this, &CommandsDockWidget::importCommandsJson);
		menu.addAction("Exportar comandos (JSON)...", this, &CommandsDockWidget::exportCommandsJson);
		menu.exec(ioBtn->mapToGlobal(QPoint(0, ioBtn->height())));
	});
	hLay->addWidget(ioBtn);

	auto *refBtn = new QPushButton(header);
	refBtn->setIcon(ui::svgIcon(ui::icons::kRefresh, QColor("#8F98AC"), 13));
	refBtn->setObjectName("btnQuiet");
	refBtn->setToolTip("Recargar lista de comandos");
	connect(refBtn, &QPushButton::clicked, this, &CommandsDockWidget::refreshCommands);
	hLay->addWidget(refBtn);

	m_newBtn = new QPushButton("Nuevo", header);
	m_newBtn->setIcon(ui::svgIcon(ui::icons::kPlus, QColor("#0C0E13"), 13));
	m_newBtn->setObjectName("btnAccent");
	m_newBtn->setCheckable(true);
	connect(m_newBtn, &QPushButton::toggled, this, [this](bool on) {
		if (!on) resetForm();
		m_formPanel->setVisible(on);
		if (on && m_editingId.isEmpty()) {
			m_nameEdit->setFocus();
		}
	});
	hLay->addWidget(m_newBtn);
	outer->addWidget(header);

	// ── 2. BODY ──
	auto *body = new QWidget(this);
	body->setProperty("durianRoot", true);
	auto *lay = new QVBoxLayout(body);
	lay->setContentsMargins(10, 9, 10, 9);
	lay->setSpacing(8);

	// ── COLLAPSIBLE ADD / EDIT FORM ──
	m_formPanel = new QFrame(body);
	m_formPanel->setObjectName("durianStrip");
	auto *fLay = new QVBoxLayout(m_formPanel);
	fLay->setContentsMargins(9, 9, 9, 9);
	fLay->setSpacing(6);

	m_nameEdit = new QLineEdit(m_formPanel);
	m_nameEdit->setPlaceholderText("Comando sin ! (ej. discord, redes, uptime)");
	fLay->addWidget(m_nameEdit);

	m_responseEdit = new QLineEdit(m_formPanel);
	m_responseEdit->setPlaceholderText("Respuesta (ej. ¡Hola {user}! Únete a nuestro Discord...)");
	connect(m_responseEdit, &QLineEdit::returnPressed, this, &CommandsDockWidget::handleSaveCommand);
	fLay->addWidget(m_responseEdit);

	// Quick variable chips
	auto *varsRow = new QHBoxLayout();
	varsRow->setSpacing(4);
	const QStringList vars = {"{user}", "{game}", "{uptime}", "{viewers}", "{count}", "{random:1-100}"};
	for (const QString &v : vars) {
		auto *chip = new QPushButton(v, m_formPanel);
		chip->setObjectName("varChip");
		chip->setToolTip("Insertar variable " + v);
		connect(chip, &QPushButton::clicked, this, [this, v]() {
			m_responseEdit->insert(v);
			m_responseEdit->setFocus();
		});
		varsRow->addWidget(chip);
	}
	varsRow->addStretch(1);
	fLay->addLayout(varsRow);

	// Aliases + Cooldown + Mod only
	auto *advRow = new QHBoxLayout();
	advRow->setSpacing(6);
	m_aliasesEdit = new QLineEdit(m_formPanel);
	m_aliasesEdit->setPlaceholderText("Alias (ej. dc, server)");
	advRow->addWidget(m_aliasesEdit, 1);

	m_cooldownSpin = new QSpinBox(m_formPanel);
	m_cooldownSpin->setRange(0, 600);
	m_cooldownSpin->setSuffix("s");
	m_cooldownSpin->setToolTip("Cooldown en segundos (0 = sin espera)");
	m_cooldownSpin->setFixedWidth(68);
	advRow->addWidget(m_cooldownSpin);

	m_modOnlyCheck = new QCheckBox("Solo Mods", m_formPanel);
	advRow->addWidget(m_modOnlyCheck);
	fLay->addLayout(advRow);

	auto *formBtns = new QHBoxLayout();
	formBtns->setSpacing(6);
	m_saveBtn = new QPushButton("Crear comando", m_formPanel);
	m_saveBtn->setObjectName("btnAccent");
	connect(m_saveBtn, &QPushButton::clicked, this, &CommandsDockWidget::handleSaveCommand);
	formBtns->addWidget(m_saveBtn, 1);

	auto *cancelBtn = new QPushButton("Cancelar", m_formPanel);
	connect(cancelBtn, &QPushButton::clicked, this, [this]() {
		resetForm();
		m_newBtn->setChecked(false);
		m_formPanel->hide();
	});
	formBtns->addWidget(cancelBtn);
	fLay->addLayout(formBtns);

	m_formPanel->hide();
	lay->addWidget(m_formPanel);

	// ── SEARCH + FILTER BAR ──
	auto *searchRow = new QHBoxLayout();
	searchRow->setSpacing(5);
	m_searchEdit = new QLineEdit(body);
	m_searchEdit->setPlaceholderText("Buscar comando o respuesta");
	m_searchEdit->setClearButtonEnabled(true);
	connect(m_searchEdit, &QLineEdit::textChanged, this, &CommandsDockWidget::rebuildList);
	searchRow->addWidget(m_searchEdit, 1);

	const QVector<std::pair<QString, QString>> filters = {
		{"all", "Todos"}, {"enabled", "Activos"}, {"disabled", "Pausados"},
	};
	for (const auto &f : filters) {
		auto *btn = new QPushButton(f.second, body);
		btn->setObjectName("segBtn");
		btn->setCheckable(true);
		btn->setChecked(f.first == "all");
		connect(btn, &QPushButton::clicked, this, [this, key = f.first, btn]() {
			m_filterState = key;
			for (QPushButton *b : m_filterBtns) b->setChecked(b == btn);
			rebuildList();
		});
		m_filterBtns.push_back(btn);
		searchRow->addWidget(btn);
	}
	lay->addLayout(searchRow);

	// ── SCROLLABLE COMMANDS LIST ──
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
		"Sin comandos personalizados todavía.\nPulsa '+ Nuevo' para crear tu primer !comando (funciona en Twitch y YouTube).",
		m_listContainer);
	m_emptyLbl->setObjectName("emptyState");
	m_emptyLbl->setAlignment(Qt::AlignCenter);
	m_emptyLbl->setWordWrap(true);
	m_listLayout->addWidget(m_emptyLbl);
	m_listLayout->addStretch(1);

	scroll->setWidget(m_listContainer);
	lay->addWidget(scroll, 1);
	outer->addWidget(body, 1);

	// ── STATUS TOAST ──
	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->setWordWrap(true);
	m_statusLabel->hide();
	outer->addWidget(m_statusLabel);

	m_statusTimer = new QTimer(this);
	m_statusTimer->setSingleShot(true);
	connect(m_statusTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	if (m_api) {
		connect(m_api, &DurianApiClient::channelLoginResolved, this,
			[this](const QString &) { refreshCommands(); });
		connect(m_api, &DurianApiClient::engineReady, this, &CommandsDockWidget::refreshCommands);
		if (m_api->isEngineReady()) {
			refreshCommands();
		}
	}
}

QString CommandsDockWidget::resolvedChannel() const
{
	if (m_api && !m_api->channelLogin().isEmpty()) {
		return m_api->channelLogin().toLower();
	}
	return QString();
}

void CommandsDockWidget::flashStatus(const QString &msg, bool isAlert)
{
	m_statusLabel->setStyleSheet(
		isAlert ? "background: #2C1518; color: #FFD8D9; border-top: 1px solid #E5484D; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;"
			: "background: #1C1D24; color: #F7E19C; border-top: 1px solid #D4A72C; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;");
	m_statusLabel->setText(msg);
	m_statusLabel->show();
	m_statusTimer->start(2800);
}

void CommandsDockWidget::resetForm()
{
	m_editingId.clear();
	m_nameEdit->clear();
	m_nameEdit->setEnabled(true);
	m_responseEdit->clear();
	m_aliasesEdit->clear();
	m_cooldownSpin->setValue(0);
	m_modOnlyCheck->setChecked(false);
	m_saveBtn->setText("Crear comando");
}

void CommandsDockWidget::openFormForEdit(const CustomCommandItem &cmd)
{
	m_editingId = cmd.id;
	m_nameEdit->setText(cmd.name);
	m_nameEdit->setEnabled(false);
	m_responseEdit->setText(cmd.response);
	m_aliasesEdit->setText(cmd.aliases.join(", "));
	m_cooldownSpin->setValue(cmd.cooldown);
	m_modOnlyCheck->setChecked(cmd.modOnly);
	m_saveBtn->setText("Guardar cambios");
	m_newBtn->setChecked(true);
	m_formPanel->show();
	m_responseEdit->setFocus();
}

void CommandsDockWidget::refreshCommands()
{
	if (!m_api || !m_api->isEngineReady()) return;

	const QString ch = resolvedChannel();
	if (ch.isEmpty()) {
		m_api->refreshChannelLogin();
		return;
	}

	QNetworkReply *reply = m_api->get(QStringLiteral("/commands/") + ch);
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		if (reply->error() == QNetworkReply::NoError) {
			const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
			if (doc.isArray()) {
				m_commands.clear();
				for (const QJsonValue &v : doc.array()) {
					if (!v.isObject()) continue;
					const QJsonObject o = v.toObject();
					CustomCommandItem c;
					c.id = o.value("id").toString();
					c.name = o.value("name").toString();
					c.response = o.value("response").toString();
					c.enabled = o.value("enabled").toBool(true);
					c.cooldown = o.value("cooldown").toInt(0);
					c.modOnly = o.value("modOnly").toBool(false);
					c.count = o.value("count").toInt(0);
					for (const QJsonValue &a : o.value("aliases").toArray()) {
						const QString s = a.toString().trimmed();
						if (!s.isEmpty()) c.aliases.push_back(s);
					}
					if (!c.id.isEmpty() && !c.name.isEmpty()) {
						m_commands.push_back(c);
					}
				}
				rebuildList();
			}
		}
		reply->deleteLater();
	});
}

void CommandsDockWidget::handleSaveCommand()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashStatus("Motor local no disponible", true);
		return;
	}
	const QString ch = resolvedChannel();
	if (ch.isEmpty()) {
		flashStatus("Conecta tu cuenta de Twitch en Configuración primero", true);
		return;
	}

	QString name = m_nameEdit->text().trimmed().toLower();
	while (name.startsWith('!')) name.remove(0, 1);
	const QString response = m_responseEdit->text().trimmed();

	if (name.isEmpty() || response.isEmpty()) {
		flashStatus("Completa el nombre del comando y su respuesta", true);
		return;
	}

	QJsonArray aliasesArr;
	for (const QString &part : m_aliasesEdit->text().split(',', Qt::SkipEmptyParts)) {
		QString a = part.trimmed().toLower();
		while (a.startsWith('!')) a.remove(0, 1);
		if (!a.isEmpty()) aliasesArr.push_back(a);
	}
	const int cooldown = m_cooldownSpin->value();
	const bool modOnly = m_modOnlyCheck->isChecked();

	if (m_editingId.isEmpty()) {
		// 1. Add command
		QJsonObject addBody;
		addBody["channel"] = ch;
		addBody["name"] = name;
		addBody["response"] = response;

		QNetworkReply *r = m_api->postJson(QStringLiteral("/commands/add"), addBody);
		connect(r, &QNetworkReply::finished, this, [this, r, ch, aliasesArr, cooldown, modOnly]() {
			const QByteArray raw = r->readAll();
			if (r->error() == QNetworkReply::NoError) {
				const QJsonObject created = QJsonDocument::fromJson(raw).object();
				const QString newId = created.value("id").toString();

				// Apply optional aliases / cooldown / modOnly immediately if set
				if (!newId.isEmpty() && (!aliasesArr.isEmpty() || cooldown > 0 || modOnly)) {
					QJsonObject upd;
					upd["channel"] = ch;
					upd["commandId"] = newId;
					upd["aliases"] = aliasesArr;
					upd["cooldown"] = cooldown;
					upd["modOnly"] = modOnly;
					QNetworkReply *ur = m_api->putJson(QStringLiteral("/commands/update"), upd);
					connect(ur, &QNetworkReply::finished, this, [this, ur]() {
						ur->deleteLater();
						refreshCommands();
					});
				} else {
					refreshCommands();
				}

				resetForm();
				m_newBtn->setChecked(false);
				m_formPanel->hide();
				flashStatus("Comando creado correctamente");
			} else {
				const QString err = QJsonDocument::fromJson(raw).object().value("error").toString();
				flashStatus(err.isEmpty() ? "No se pudo crear el comando" : err, true);
			}
			r->deleteLater();
		});
	} else {
		// 2. Update existing command
		QJsonObject upd;
		upd["channel"] = ch;
		upd["commandId"] = m_editingId;
		upd["response"] = response;
		upd["aliases"] = aliasesArr;
		upd["cooldown"] = cooldown;
		upd["modOnly"] = modOnly;

		QNetworkReply *r = m_api->putJson(QStringLiteral("/commands/update"), upd);
		connect(r, &QNetworkReply::finished, this, [this, r]() {
			if (r->error() == QNetworkReply::NoError) {
				resetForm();
				m_newBtn->setChecked(false);
				m_formPanel->hide();
				flashStatus("Comando actualizado");
				refreshCommands();
			} else {
				flashStatus("No se pudo actualizar el comando", true);
			}
			r->deleteLater();
		});
	}
}

void CommandsDockWidget::toggleCommand(const QString &commandId, bool enabled)
{
	const QString ch = resolvedChannel();
	if (!m_api || ch.isEmpty()) return;

	QJsonObject body;
	body["channel"] = ch;
	body["commandId"] = commandId;
	body["enabled"] = enabled;

	QNetworkReply *r = m_api->putJson(QStringLiteral("/commands/toggle"), body);
	connect(r, &QNetworkReply::finished, this, [this, r, enabled]() {
		if (r->error() == QNetworkReply::NoError) {
			flashStatus(enabled ? "Comando activado" : "Comando pausado");
			refreshCommands();
		}
		r->deleteLater();
	});
}

void CommandsDockWidget::deleteCommand(const QString &commandId)
{
	const QString ch = resolvedChannel();
	if (!m_api || ch.isEmpty()) return;

	QJsonObject body;
	body["channel"] = ch;
	body["commandId"] = commandId;

	QNetworkReply *r = m_api->postJson(QStringLiteral("/commands/delete"), body);
	connect(r, &QNetworkReply::finished, this, [this, r]() {
		if (r->error() == QNetworkReply::NoError) {
			flashStatus("Comando eliminado");
			refreshCommands();
		}
		r->deleteLater();
	});
}

void CommandsDockWidget::testCommandInChat(const QString &cmdName)
{
	if (!m_api || !m_api->isEngineReady()) return;
	const QString trigger = QStringLiteral("!") + cmdName;
	QNetworkReply *r = m_api->postJson(QStringLiteral("/chat/send"), QJsonObject{{"text", trigger}});
	connect(r, &QNetworkReply::finished, this, [this, r, trigger]() {
		if (r->error() == QNetworkReply::NoError) {
			flashStatus("Enviado al chat: " + trigger);
		} else {
			flashStatus("Conecta Twitch en Configuración para probar en el chat", true);
		}
		r->deleteLater();
	});
}

void CommandsDockWidget::exportCommandsJson()
{
	const QString ch = resolvedChannel();
	if (!m_api || ch.isEmpty()) {
		flashStatus("Conecta tu canal antes de exportar", true);
		return;
	}
	const QString path = QFileDialog::getSaveFileName(this, "Exportar comandos", "durian-commands.json",
							  "JSON (*.json)");
	if (path.isEmpty()) return;

	QNetworkReply *r = m_api->get(QStringLiteral("/commands/%1/export").arg(ch));
	connect(r, &QNetworkReply::finished, this, [this, r, path]() {
		if (r->error() == QNetworkReply::NoError) {
			QFile f(path);
			if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
				f.write(r->readAll());
				flashStatus("Comandos exportados correctamente");
			}
		} else {
			flashStatus("Error al exportar comandos", true);
		}
		r->deleteLater();
	});
}

void CommandsDockWidget::importCommandsJson()
{
	const QString ch = resolvedChannel();
	if (!m_api || ch.isEmpty()) {
		flashStatus("Conecta tu canal antes de importar", true);
		return;
	}
	const QString path = QFileDialog::getOpenFileName(this, "Importar comandos", QString(), "JSON (*.json)");
	if (path.isEmpty()) return;

	QFile f(path);
	if (!f.open(QIODevice::ReadOnly)) {
		flashStatus("No se pudo abrir el archivo", true);
		return;
	}
	const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
	QJsonArray arr;
	if (doc.isObject() && doc.object().value("commands").isArray()) {
		arr = doc.object().value("commands").toArray();
	} else if (doc.isArray()) {
		arr = doc.array();
	}
	if (arr.isEmpty()) {
		flashStatus("El archivo no contiene comandos válidos", true);
		return;
	}

	QNetworkReply *r = m_api->postJson(QStringLiteral("/commands/%1/import").arg(ch), QJsonObject{{"commands", arr}});
	connect(r, &QNetworkReply::finished, this, [this, r]() {
		if (r->error() == QNetworkReply::NoError) {
			const QJsonObject res = QJsonDocument::fromJson(r->readAll()).object();
			flashStatus(QStringLiteral("Importados %1 comandos (%2 omitidos)")
					    .arg(res.value("imported").toInt())
					    .arg(res.value("skipped").toInt()));
			refreshCommands();
		} else {
			flashStatus("Error al importar comandos", true);
		}
		r->deleteLater();
	});
}

void CommandsDockWidget::rebuildList()
{
	// Clear previous command cards (keep m_emptyLbl at 0 and trailing stretch at end)
	while (m_listLayout->count() > 2) {
		QLayoutItem *it = m_listLayout->takeAt(1);
		if (QWidget *w = it->widget()) w->deleteLater();
		delete it;
	}

	const QString q = m_searchEdit->text().trimmed();
	int visible = 0;

	for (const CustomCommandItem &cmd : m_commands) {
		if (m_filterState == "enabled" && !cmd.enabled) continue;
		if (m_filterState == "disabled" && cmd.enabled) continue;
		if (!q.isEmpty() && !cmd.name.contains(q, Qt::CaseInsensitive) &&
		    !cmd.response.contains(q, Qt::CaseInsensitive)) {
			continue;
		}

		auto *card = new QFrame(m_listContainer);
		card->setObjectName(cmd.enabled ? "durianStrip" : "durianStrip");
		auto *cLay = new QVBoxLayout(card);
		cLay->setContentsMargins(9, 8, 9, 8);
		cLay->setSpacing(5);

		auto *topRow = new QHBoxLayout();
		topRow->setSpacing(6);

		auto *trigLbl = new QLabel(QStringLiteral("!") + cmd.name, card);
		trigLbl->setObjectName("cmdTrigger");
		trigLbl->setFont(ui::monoFont(10, QFont::Bold));
		topRow->addWidget(trigLbl);

		auto *statePill = new QLabel(cmd.enabled ? "Activo" : "Pausado", card);
		statePill->setObjectName(cmd.enabled ? "pillOk" : "pillIdle");
		topRow->addWidget(statePill);

		if (cmd.modOnly) {
			auto *modPill = new QLabel("Mod", card);
			modPill->setObjectName("pillWarn");
			topRow->addWidget(modPill);
		}

		topRow->addStretch(1);

		auto *usesLbl = new QLabel(QStringLiteral("%1 usos").arg(cmd.count), card);
		usesLbl->setObjectName("mutedText");
		topRow->addWidget(usesLbl);

		auto *testBtn = new QPushButton(card);
		testBtn->setIcon(ui::svgIcon(ui::icons::kPlay, QColor("#D4A72C"), 12));
		testBtn->setFixedWidth(26);
		testBtn->setToolTip("Probar !" + cmd.name + " en el chat");
		connect(testBtn, &QPushButton::clicked, this, [this, name = cmd.name]() { testCommandInChat(name); });
		topRow->addWidget(testBtn);

		auto *toggleBtn = new QPushButton(cmd.enabled ? "Pausar" : "Activar", card);
		toggleBtn->setObjectName("btnQuiet");
		connect(toggleBtn, &QPushButton::clicked, this,
			[this, id = cmd.id, next = !cmd.enabled]() { toggleCommand(id, next); });
		topRow->addWidget(toggleBtn);

		auto *editBtn = new QPushButton(card);
		editBtn->setIcon(ui::svgIcon(ui::icons::kEdit, QColor("#ECEEF2"), 12));
		editBtn->setFixedWidth(26);
		editBtn->setToolTip("Editar comando");
		connect(editBtn, &QPushButton::clicked, this, [this, cmd]() { openFormForEdit(cmd); });
		topRow->addWidget(editBtn);

		auto *delBtn = new QPushButton(card);
		delBtn->setIcon(ui::svgIcon(ui::icons::kClose, QColor("#E5484D"), 11));
		delBtn->setFixedWidth(26);
		delBtn->setToolTip("Eliminar comando");
		connect(delBtn, &QPushButton::clicked, this, [this, id = cmd.id]() { deleteCommand(id); });
		topRow->addWidget(delBtn);

		cLay->addLayout(topRow);

		auto *respLbl = new QLabel(cmd.response, card);
		respLbl->setWordWrap(true);
		respLbl->setStyleSheet("color: #D7DBE3; font-size: 12px;");
		cLay->addWidget(respLbl);

		if (!cmd.aliases.isEmpty() || cmd.cooldown > 0) {
			QStringList metaParts;
			if (!cmd.aliases.isEmpty()) {
				metaParts.push_back(QStringLiteral("Alias: !") + cmd.aliases.join(", !"));
			}
			if (cmd.cooldown > 0) {
				metaParts.push_back(QStringLiteral("Cooldown: %1s").arg(cmd.cooldown));
			}
			auto *metaLbl = new QLabel(metaParts.join(" — "), card);
			metaLbl->setObjectName("mutedText");
			cLay->addWidget(metaLbl);
		}

		m_listLayout->insertWidget(1 + visible, card);
		++visible;
	}

	m_countBadge->setText(QString::number(visible));
	m_emptyLbl->setVisible(visible == 0);
}

} // namespace durian
