/******************************************************************************
    Durian Streaming Studio — "Durian Spark" Local / BYOK AI Overlay Generator
    Generates live SSE-connected HTML/CSS/JS overlays via Ollama or BYOK APIs
    (OpenAI, Gemini, OpenRouter, Anthropic, Custom) + 1-Click OBS Injection
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "spark-dock.hpp"
#include "durian-ui-kit.hpp"
#include "engine-manager.hpp"
#include "scene-injector.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QFrame>
#include <QScrollArea>
#include <QVBoxLayout>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#endif

namespace durian {

namespace {

QString defaultEndpointFor(int provider)
{
	switch (provider) {
	case 0: // Ollama
		return QStringLiteral("http://127.0.0.1:11434/api/chat");
	case 1: // OpenAI
		return QStringLiteral("https://api.openai.com/v1/chat/completions");
	case 2: // Gemini (OpenAI-compatible)
		return QStringLiteral("https://generativelanguage.googleapis.com/v1beta/openai/chat/completions");
	case 3: // OpenRouter
		return QStringLiteral("https://openrouter.ai/api/v1/chat/completions");
	case 4: // Anthropic
		return QStringLiteral("https://api.anthropic.com/v1/messages");
	default: // Custom (LM Studio / Groq / vLLM)
		return QStringLiteral("http://127.0.0.1:1234/v1/chat/completions");
	}
}

QStringList defaultModelsFor(int provider)
{
	switch (provider) {
	case 0: // Ollama
		return {QStringLiteral("qwen2.5-coder:7b"), QStringLiteral("qwen2.5:7b"), QStringLiteral("llama3.1:8b"),
			QStringLiteral("deepseek-coder-v2:latest"), QStringLiteral("gemma3:12b")};
	case 1: // OpenAI
		return {QStringLiteral("gpt-4o-mini"), QStringLiteral("gpt-4.1-mini"), QStringLiteral("gpt-4o")};
	case 2: // Gemini
		return {QStringLiteral("gemini-2.5-flash"), QStringLiteral("gemini-2.5-pro")};
	case 3: // OpenRouter
		return {QStringLiteral("google/gemini-2.5-flash"), QStringLiteral("anthropic/claude-3.5-sonnet"),
			QStringLiteral("deepseek/deepseek-chat-v3-0324")};
	case 4: // Anthropic
		return {QStringLiteral("claude-sonnet-4-20250514"), QStringLiteral("claude-3-5-haiku-latest")};
	default:
		return {QStringLiteral("local-model")};
	}
}

QString slugifyTitle(const QString &title)
{
	QString s = title.toLower().trimmed();
	s.replace(QRegularExpression(QStringLiteral(R"([^a-z0-9]+)")), QStringLiteral("_"));
	s.remove(QRegularExpression(QStringLiteral(R"(^_+|_+$)")));
	if (s.isEmpty()) s = QStringLiteral("spark");
	return s.left(32);
}

} // namespace

SparkDockWidget::SparkDockWidget(EngineManager *engine, QWidget *parent) : QWidget(parent), m_engine(engine)
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 200);
	setStyleSheet(
		ui::consoleBaseStyleSheet() +
		"QPushButton#chipBtn { background: #181A20; color: #C7CBD6; border: 1px solid #262933; "
		"  border-radius: 4px; padding: 3px 7px; font-size: 10px; font-weight: 600; }"
		"QPushButton#chipBtn:hover { border-color: #D4A72C; color: #FDE68A; background: #20232C; }"
		"QListWidget { background: #111216; border: 1px solid #262933; border-radius: 5px; color: #ECEEF2; }"
		"QListWidget::item { padding: 6px 8px; border-bottom: 1px solid #1C1E26; }"
		"QListWidget::item:selected { background: #232734; color: #FDE68A; }");

	m_net = new QNetworkAccessManager(this);

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// ── Header ──
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	auto *titleCol = new QVBoxLayout();
	titleCol->setSpacing(1);
	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kSpark, QColor("#D4A72C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Durian Spark", header);
	title->setObjectName("dockTitle");
	titleCol->addWidget(title);
	auto *sub = new QLabel("Generador de overlays con IA (Local / BYOK)", header);
	sub->setObjectName("mutedText");
	titleCol->addWidget(sub);
	hLay->addLayout(titleCol, 1);

	m_providerBadge = new QLabel("Ollama", header);
	m_providerBadge->setObjectName("pillOk");
	hLay->addWidget(m_providerBadge);

	m_cfgToggleBtn = new QPushButton("IA", header);
	m_cfgToggleBtn->setObjectName("btnQuiet");
	m_cfgToggleBtn->setCheckable(true);
	m_cfgToggleBtn->setIcon(ui::svgIcon(ui::icons::kSliders, QColor("#ECEEF2"), 13));
	m_cfgToggleBtn->setToolTip("Configurar proveedor local (Ollama) o API Key propia (BYOK)");
	connect(m_cfgToggleBtn, &QPushButton::toggled, this, [this](bool on) { m_cfgPanel->setVisible(on); });
	hLay->addWidget(m_cfgToggleBtn);
	outer->addWidget(header);

	// ── Collapsible Provider & BYOK Config Strip ──
	m_cfgPanel = new QFrame(this);
	m_cfgPanel->setObjectName("durianStrip");
	auto *cLay = new QVBoxLayout(m_cfgPanel);
	cLay->setContentsMargins(10, 8, 10, 8);
	cLay->setSpacing(6);

	auto *provRow = new QHBoxLayout();
	provRow->setSpacing(5);
	m_providerCombo = new QComboBox(m_cfgPanel);
	m_providerCombo->addItem("Ollama (Local · Gratis)", static_cast<int>(Provider::Ollama));
	m_providerCombo->addItem("OpenAI (BYOK)", static_cast<int>(Provider::OpenAI));
	m_providerCombo->addItem("Google Gemini (BYOK)", static_cast<int>(Provider::Gemini));
	m_providerCombo->addItem("OpenRouter (BYOK)", static_cast<int>(Provider::OpenRouter));
	m_providerCombo->addItem("Anthropic Claude (BYOK)", static_cast<int>(Provider::Anthropic));
	m_providerCombo->addItem("Personalizado (LM Studio / Groq)", static_cast<int>(Provider::Custom));
	connect(m_providerCombo, &QComboBox::currentIndexChanged, this, &SparkDockWidget::onProviderChanged);
	provRow->addWidget(m_providerCombo, 1);

	m_detectOllamaBtn = new QPushButton("Detectar", m_cfgPanel);
	m_detectOllamaBtn->setToolTip("Detectar modelos instalados en Ollama local (127.0.0.1:11434)");
	connect(m_detectOllamaBtn, &QPushButton::clicked, this, &SparkDockWidget::detectOllamaModels);
	provRow->addWidget(m_detectOllamaBtn);
	cLay->addLayout(provRow);

	auto *modelRow = new QHBoxLayout();
	modelRow->setSpacing(5);
	auto *mLbl = new QLabel("Modelo", m_cfgPanel);
	mLbl->setObjectName("mutedText");
	modelRow->addWidget(mLbl);
	m_modelCombo = new QComboBox(m_cfgPanel);
	m_modelCombo->setEditable(true);
	connect(m_modelCombo, &QComboBox::currentTextChanged, this, [this]() { saveConfig(); });
	modelRow->addWidget(m_modelCombo, 1);
	cLay->addLayout(modelRow);

	m_endpointEdit = new QLineEdit(m_cfgPanel);
	m_endpointEdit->setPlaceholderText("URL del endpoint de chat completions");
	connect(m_endpointEdit, &QLineEdit::editingFinished, this, [this]() { saveConfig(); });
	cLay->addWidget(m_endpointEdit);

	m_apiKeyEdit = new QLineEdit(m_cfgPanel);
	m_apiKeyEdit->setEchoMode(QLineEdit::Password);
	m_apiKeyEdit->setPlaceholderText("API Key (cifrada con Windows DPAPI · vacía para Ollama)");
	connect(m_apiKeyEdit, &QLineEdit::editingFinished, this, [this]() { saveConfig(); });
	cLay->addWidget(m_apiKeyEdit);

	m_cfgPanel->hide();
	outer->addWidget(m_cfgPanel);

	// ── Main Creative Workspace ──
	auto *body = new QWidget(this);
	body->setProperty("durianRoot", true);
	auto *lay = new QVBoxLayout(body);
	lay->setContentsMargins(10, 8, 10, 8);
	lay->setSpacing(7);

	// Quick starter prompt chips
	auto *chipsRow = new QHBoxLayout();
	chipsRow->setSpacing(4);
	struct Starter {
		const char *label;
		const char *title;
		const char *prompt;
	};
	static constexpr Starter kStarters[] = {
		{"Alerta Sub", "Alerta Sub Cyberpunk",
		 "Crea una alerta animada de suscripciones y follows estilo cyberpunk neón dorado y cian en la parte superior central, con entrada elástica y brillo sutil que desaparece a los 6 segundos."},
		{"Meta Subs", "Meta de Suscriptores",
		 "Crea una barra de progreso compacta de Meta de Suscriptores (0/50) en la esquina inferior izquierda estilo Broadcast oscuro con acento dorado #D4A72C que sube automáticamente con cada evento channel:subscribe y channel:subgift."},
		{"Chat Live", "Chat Flotante Spark",
		 "Crea un widget de chat flotante minimalista en la derecha mostrando los últimos 6 mensajes de Twitch y YouTube (chat:message) con badges de plataforma y animaciones suaves de entrada."},
		{"Hype Vibe", "Medidor de Hype",
		 "Crea un medidor visual de Hype / Energía del directo en la esquina superior derecha que reacciona a la actividad del chat, cheers y eventos vibe:update con barra animada y pulso cuando hay pico."},
	};
	for (const auto &st : kStarters) {
		auto *chip = new QPushButton(QString::fromUtf8(st.label), body);
		chip->setObjectName("chipBtn");
		connect(chip, &QPushButton::clicked, this, [this, t = QString::fromUtf8(st.title), p = QString::fromUtf8(st.prompt)]() {
			m_titleEdit->setText(t);
			m_promptEdit->setPlainText(p);
		});
		chipsRow->addWidget(chip);
	}
	lay->addLayout(chipsRow);

	// Title + Orientation row
	auto *topRow = new QHBoxLayout();
	topRow->setSpacing(6);
	m_titleEdit = new QLineEdit(body);
	m_titleEdit->setPlaceholderText("Nombre del overlay (ej: Alerta Sub Dorada)");
	topRow->addWidget(m_titleEdit, 1);

	m_orientCombo = new QComboBox(body);
	m_orientCombo->addItem("16:9", false);
	m_orientCombo->addItem("9:16", true);
	m_orientCombo->setFixedWidth(68);
	m_orientCombo->setToolTip("Resolución objetivo del overlay (1920×1080 o 1080×1920)");
	topRow->addWidget(m_orientCombo);
	lay->addLayout(topRow);

	// Prompt editor
	m_promptEdit = new QPlainTextEdit(body);
	m_promptEdit->setPlaceholderText(
		"Describe el overlay que quieres crear o cómo mejorar el seleccionado...\n"
		"Se conectará automáticamente a los eventos en vivo de Durian (chat, subs, follows, bits, raids y Vibe Daemons).");
	m_promptEdit->setFixedHeight(84);
	lay->addWidget(m_promptEdit);

	// Options row
	auto *optRow = new QHBoxLayout();
	optRow->setSpacing(8);
	m_refineCheck = new QCheckBox("Refinar seleccionado", body);
	m_refineCheck->setToolTip("Envía el código HTML del Spark seleccionado para modificarlo iterativamente");
	optRow->addWidget(m_refineCheck);

	m_autoInjectCheck = new QCheckBox("Inyectar al terminar", body);
	m_autoInjectCheck->setChecked(true);
	optRow->addWidget(m_autoInjectCheck);
	optRow->addStretch(1);
	lay->addLayout(optRow);

	// Generate / Cancel row
	auto *genRow = new QHBoxLayout();
	genRow->setSpacing(6);
	m_generateBtn = new QPushButton("Generar overlay con IA", body);
	m_generateBtn->setObjectName("btnAccent");
	m_generateBtn->setIcon(ui::svgIcon(ui::icons::kBolt, QColor("#111216"), 14));
	m_generateBtn->setMinimumHeight(32);
	connect(m_generateBtn, &QPushButton::clicked, this, &SparkDockWidget::startGeneration);
	genRow->addWidget(m_generateBtn, 1);

	m_cancelBtn = new QPushButton("Cancelar", body);
	m_cancelBtn->setObjectName("btnDanger");
	m_cancelBtn->setMinimumHeight(32);
	m_cancelBtn->hide();
	connect(m_cancelBtn, &QPushButton::clicked, this, &SparkDockWidget::cancelGeneration);
	genRow->addWidget(m_cancelBtn);
	lay->addLayout(genRow);

	// Saved Sparks Library
	auto *libHdr = new QHBoxLayout();
	auto *libLbl = new QLabel("Mis Sparks guardados", body);
	libLbl->setObjectName("dockTitle");
	libHdr->addWidget(libLbl);
	libHdr->addStretch(1);
	auto *openDirBtn = new QPushButton("Carpeta", body);
	openDirBtn->setObjectName("btnQuiet");
	connect(openDirBtn, &QPushButton::clicked, this, [this]() {
		QDir().mkpath(sparksDirPath());
		QDesktopServices::openUrl(QUrl::fromLocalFile(sparksDirPath()));
	});
	libHdr->addWidget(openDirBtn);
	lay->addLayout(libHdr);

	m_libraryList = new QListWidget(body);
	m_libraryList->setMinimumHeight(95);
	connect(m_libraryList, &QListWidget::currentRowChanged, this, [this](int row) {
		const bool hasSel = (row >= 0 && row < m_sparks.size());
		m_injectBtn->setEnabled(hasSel);
		m_previewBtn->setEnabled(hasSel);
		m_codeBtn->setEnabled(hasSel);
		m_deleteBtn->setEnabled(hasSel);
		if (hasSel && m_refineCheck->isChecked()) {
			m_titleEdit->setText(m_sparks[row].title);
		}
	});
	connect(m_libraryList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) {
		const int idx = currentSelectedSparkIndex();
		if (idx >= 0) {
			QString msg;
			const bool ok = injectSparkIntoObs(m_sparks[idx], &msg);
			flashStatus(msg, !ok);
		}
	});
	lay->addWidget(m_libraryList, 1);

	// Library actions
	auto *libActRow = new QHBoxLayout();
	libActRow->setSpacing(5);

	m_injectBtn = new QPushButton("Inyectar en OBS", body);
	m_injectBtn->setObjectName("btnAccent");
	m_injectBtn->setEnabled(false);
	connect(m_injectBtn, &QPushButton::clicked, this, [this]() {
		const int idx = currentSelectedSparkIndex();
		if (idx < 0) return;
		QString msg;
		const bool ok = injectSparkIntoObs(m_sparks[idx], &msg);
		flashStatus(msg, !ok);
	});
	libActRow->addWidget(m_injectBtn, 2);

	m_previewBtn = new QPushButton("Ver", body);
	m_previewBtn->setEnabled(false);
	connect(m_previewBtn, &QPushButton::clicked, this, [this]() {
		const int idx = currentSelectedSparkIndex();
		if (idx < 0) return;
		QDesktopServices::openUrl(QUrl::fromLocalFile(m_sparks[idx].filePath));
	});
	libActRow->addWidget(m_previewBtn);

	m_codeBtn = new QPushButton("Código", body);
	m_codeBtn->setEnabled(false);
	connect(m_codeBtn, &QPushButton::clicked, this, [this]() {
		const int idx = currentSelectedSparkIndex();
		if (idx >= 0) openCodeEditor(idx);
	});
	libActRow->addWidget(m_codeBtn);

	m_deleteBtn = new QPushButton("Borrar", body);
	m_deleteBtn->setObjectName("btnQuiet");
	m_deleteBtn->setEnabled(false);
	connect(m_deleteBtn, &QPushButton::clicked, this, [this]() {
		const int idx = currentSelectedSparkIndex();
		if (idx < 0) return;
		QFile::remove(m_sparks[idx].filePath);
		m_sparks.removeAt(idx);
		saveLibrary();
		rebuildLibraryList();
		flashStatus("Spark eliminado");
	});
	libActRow->addWidget(m_deleteBtn);
	lay->addLayout(libActRow);

	auto *scroll = new QScrollArea(this);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidget(body);
	outer->addWidget(scroll, 1);

	// Status bar
	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->setWordWrap(true);
	m_statusLabel->hide();
	outer->addWidget(m_statusLabel);

	m_statusTimer = new QTimer(this);
	m_statusTimer->setSingleShot(true);
	connect(m_statusTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	m_elapsedTimer = new QTimer(this);
	m_elapsedTimer->setInterval(500);
	connect(m_elapsedTimer, &QTimer::timeout, this, [this]() {
		if (!m_activeReply) {
			m_elapsedTimer->stop();
			return;
		}
		const qint64 sec = (QDateTime::currentMSecsSinceEpoch() - m_genStartedMs) / 1000;
		m_generateBtn->setText(QString("Generando... (%1s)").arg(sec));
	});

	loadConfig();
	loadLibrary();
}

SparkDockWidget::~SparkDockWidget()
{
	cancelGeneration();
}

QString SparkDockWidget::sparksDirPath() const
{
	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	return QDir::cleanPath(QDir(appDataRoot).filePath(QStringLiteral("../DurianStreamingStudio/sparks")));
}

QString SparkDockWidget::configFilePath() const
{
	const QString appDataRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	const QString dirPath = QDir::cleanPath(QDir(appDataRoot).filePath(QStringLiteral("../DurianStreamingStudio")));
	QDir().mkpath(dirPath);
	return QDir(dirPath).filePath(QStringLiteral("spark-config.json"));
}

QString SparkDockWidget::indexFilePath() const
{
	QDir().mkpath(sparksDirPath());
	return QDir(sparksDirPath()).filePath(QStringLiteral("sparks.json"));
}

QString SparkDockWidget::encryptSecretDpapi(const QString &plain)
{
	if (plain.isEmpty()) return {};
#ifdef _WIN32
	const QByteArray utf8 = plain.toUtf8();
	DATA_BLOB inBlob{};
	inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(utf8.data()));
	inBlob.cbData = static_cast<DWORD>(utf8.size());
	DATA_BLOB outBlob{};
	if (CryptProtectData(&inBlob, L"DurianSparkApiKey", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
			     &outBlob)) {
		const QByteArray enc(reinterpret_cast<const char *>(outBlob.pbData), static_cast<int>(outBlob.cbData));
		LocalFree(outBlob.pbData);
		return QStringLiteral("dpapi:") + QString::fromLatin1(enc.toBase64());
	}
#endif
	return plain;
}

QString SparkDockWidget::decryptSecretDpapi(const QString &stored)
{
	if (stored.isEmpty()) return {};
#ifdef _WIN32
	if (stored.startsWith(QStringLiteral("dpapi:"))) {
		const QByteArray enc = QByteArray::fromBase64(stored.mid(6).toLatin1());
		DATA_BLOB inBlob{};
		inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(enc.data()));
		inBlob.cbData = static_cast<DWORD>(enc.size());
		DATA_BLOB outBlob{};
		if (CryptUnprotectData(&inBlob, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
			const QString plain = QString::fromUtf8(reinterpret_cast<const char *>(outBlob.pbData),
								static_cast<int>(outBlob.cbData));
			LocalFree(outBlob.pbData);
			return plain;
		}
		return {};
	}
#endif
	return stored;
}

void SparkDockWidget::loadConfig()
{
	m_loadingConfig = true;
	int prov = 0;
	QString savedModel;
	QString savedEndpoint;
	QString savedKey;

	QFile f(configFilePath());
	if (f.open(QIODevice::ReadOnly)) {
		const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
		prov = qBound(0, o.value("provider").toInt(0), 5);
		savedModel = o.value("model").toString();
		savedEndpoint = o.value("endpoint").toString();
		savedKey = decryptSecretDpapi(o.value("apiKey").toString());
	}

	m_providerCombo->setCurrentIndex(prov);
	onProviderChanged(prov);
	if (!savedModel.isEmpty()) m_modelCombo->setCurrentText(savedModel);
	if (!savedEndpoint.isEmpty()) m_endpointEdit->setText(savedEndpoint);
	if (!savedKey.isEmpty()) m_apiKeyEdit->setText(savedKey);
	m_loadingConfig = false;
}

void SparkDockWidget::saveConfig() const
{
	if (m_loadingConfig) return;
	QJsonObject o;
	o["provider"] = m_providerCombo->currentIndex();
	o["model"] = m_modelCombo->currentText().trimmed();
	o["endpoint"] = m_endpointEdit->text().trimmed();
	o["apiKey"] = encryptSecretDpapi(m_apiKeyEdit->text().trimmed());

	QFile f(configFilePath());
	if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
	}
}

void SparkDockWidget::onProviderChanged(int index)
{
	const bool isOllama = (index == static_cast<int>(Provider::Ollama));
	m_detectOllamaBtn->setVisible(isOllama);
	m_apiKeyEdit->setVisible(!isOllama);
	m_endpointEdit->setText(defaultEndpointFor(index));

	const bool prevBlock = m_modelCombo->blockSignals(true);
	m_modelCombo->clear();
	for (const QString &m : defaultModelsFor(index)) {
		m_modelCombo->addItem(m);
	}
	m_modelCombo->blockSignals(prevBlock);

	static constexpr const char *kShortNames[] = {"Ollama Local", "OpenAI", "Gemini", "OpenRouter", "Claude", "Custom"};
	m_providerBadge->setText(QString::fromUtf8(kShortNames[qBound(0, index, 5)]));
	ui::setWidgetRole(m_providerBadge, isOllama ? QStringLiteral("pillOk") : QStringLiteral("pillWarn"));

	if (!m_loadingConfig) {
		saveConfig();
	}
}

void SparkDockWidget::detectOllamaModels()
{
	flashStatus("Buscando modelos en Ollama local (127.0.0.1:11434)...");
	QNetworkRequest req{QUrl(QStringLiteral("http://127.0.0.1:11434/api/tags"))};
	QNetworkReply *reply = m_net->get(req);
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		const auto err = reply->error();
		const QByteArray raw = reply->readAll();
		reply->deleteLater();

		if (err != QNetworkReply::NoError) {
			flashStatus("Ollama no responde en 127.0.0.1:11434. Inícialo o usa BYOK.", true);
			return;
		}
		const QJsonArray models = QJsonDocument::fromJson(raw).object().value("models").toArray();
		if (models.isEmpty()) {
			flashStatus("Ollama activo pero sin modelos. Ejecuta: ollama pull qwen2.5-coder:7b", true);
			return;
		}
		const bool prevBlock = m_modelCombo->blockSignals(true);
		m_modelCombo->clear();
		for (const QJsonValue &v : models) {
			const QString name = v.toObject().value("name").toString();
			if (!name.isEmpty()) m_modelCombo->addItem(name);
		}
		m_modelCombo->blockSignals(prevBlock);
		saveConfig();
		flashStatus(QString("✓ %1 modelos detectados en Ollama local").arg(models.size()));
	});
}

void SparkDockWidget::loadLibrary()
{
	m_sparks.clear();
	QFile f(indexFilePath());
	if (f.open(QIODevice::ReadOnly)) {
		const QJsonArray arr = QJsonDocument::fromJson(f.readAll()).array();
		for (const QJsonValue &v : arr) {
			const QJsonObject o = v.toObject();
			SparkItem it;
			it.id = o.value("id").toString();
			it.title = o.value("title").toString();
			it.prompt = o.value("prompt").toString();
			it.filePath = o.value("filePath").toString();
			it.isVertical = o.value("isVertical").toBool(false);
			it.updatedMs = o.value("updatedMs").toVariant().toLongLong();
			if (!it.id.isEmpty() && QFileInfo::exists(it.filePath)) {
				m_sparks.push_back(std::move(it));
			}
		}
	}
	rebuildLibraryList();
}

void SparkDockWidget::saveLibrary() const
{
	QJsonArray arr;
	for (const SparkItem &it : m_sparks) {
		QJsonObject o;
		o["id"] = it.id;
		o["title"] = it.title;
		o["prompt"] = it.prompt;
		o["filePath"] = it.filePath;
		o["isVertical"] = it.isVertical;
		o["updatedMs"] = it.updatedMs;
		arr.push_back(o);
	}
	QFile f(indexFilePath());
	if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
	}
}

void SparkDockWidget::rebuildLibraryList()
{
	m_libraryList->clear();
	for (const SparkItem &it : m_sparks) {
		const QString orient = it.isVertical ? QStringLiteral("[9:16]") : QStringLiteral("[16:9]");
		auto *row = new QListWidgetItem(QString("%1  %2").arg(orient, it.title), m_libraryList);
		row->setToolTip(it.prompt);
	}
	if (!m_sparks.isEmpty()) {
		m_libraryList->setCurrentRow(0);
	}
}

int SparkDockWidget::currentSelectedSparkIndex() const
{
	const int row = m_libraryList->currentRow();
	return (row >= 0 && row < m_sparks.size()) ? row : -1;
}

QString SparkDockWidget::buildSystemPrompt(bool isVertical) const
{
	const QString baseUrl = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	const QString dims = isVertical ? QStringLiteral("1080x1920 (vertical 9:16, márgenes seguros >= 36px)")
					: QStringLiteral("1920x1080 (horizontal 16:9, márgenes seguros >= 48px)");

	return QStringLiteral(
		"Eres Durian Spark, director creativo senior especializado en overlays interactivos de broadcast para OBS Studio.\n"
		"Responde EXCLUSIVAMENTE con un único documento HTML5 completo y autocontenido (<!DOCTYPE html>...) con <style> y <script> inline.\n"
		"PROHIBIDO incluir explicaciones, saludos o texto fuera del HTML.\n\n"
		"=== SKILL DE DISEÑO BROADCAST E INTERACTIVIDAD ===\n"
		"1. DIRECCIÓN VISUAL CON PERSONALIDAD (cero estética genérica):\n"
		"   - Define una paleta intencional de 2-3 colores coherentes + texto de alto contraste (#F8FAFC) con text-shadow/drop-shadow nítido para leerse sobre videojuegos rápidos.\n"
		"   - Evita clichés genéricos (nada de arcoíris neón descontrolado, cajas SaaS idénticas o etiquetas ALL-CAPS decorativas innecesarias).\n"
		"   - Usa iconos vectoriales <svg> inline nítidos, jerarquía tipográfica clara ('Segoe UI', system-ui, sans-serif; monospace tabular-nums para contadores/metas) y micro-detalles geométricos (líneas hairline 1px, esquinas biseladas o acentos tally).\n"
		"   - Respeta el lienzo objetivo: %1. Deja libre el centro de acción salvo que el prompt pida una alerta centrada temporal.\n\n"
		"2. RENDIMIENTO GPU EN OBS BROWSER SOURCE (60 FPS):\n"
		"   - html, body DEBEN tener: margin:0; padding:0; overflow:hidden; width:100vw; height:100vh; background:transparent !important;\n"
		"   - 100%% autocontenido y offline-ready: NO dependas de CDNs externos ni Google Fonts que puedan fallar.\n"
		"   - Anima SOLO propiedades aceleradas por GPU (transform, opacity, clip-path) con curvas cubic-bezier(0.22, 1, 0.36, 1) para entradas firmes y salidas limpias.\n\n"
		"3. ARQUITECTURA INTERACTIVA EN TIEMPO REAL (DURIAN SSE):\n"
		"   - Conecta con reconexión automática a Durian Engine:\n"
		"     function connectDurian() {\n"
		"       const es = new EventSource('%2/chat/stream');\n"
		"       es.onmessage = (e) => { try { const { event, payload } = JSON.parse(e.data); handleDurianEvent(event, payload); } catch {} };\n"
		"       es.onerror = () => { es.close(); setTimeout(connectDurian, 3000); };\n"
		"     }\n"
		"   - Eventos reales disponibles en handleDurianEvent(event, payload):\n"
		"     * 'chat:message': payload.text, payload.platform ('twitch'|'youtube'), payload.user.{displayName,color}, payload.superChat.{formattedAmount,tierColor}\n"
		"     * 'channel:follow': payload.userDisplayName\n"
		"     * 'channel:subscribe' / 'channel:subscription-message': payload.userDisplayName, payload.messageText\n"
		"     * 'channel:subgift': payload.gifterDisplayName, payload.amount\n"
		"     * 'channel:cheer': payload.userDisplayName, payload.bits, payload.message\n"
		"     * 'channel:raid': payload.fromDisplayName, payload.viewerCount\n"
		"     * 'vibe:update': payload.energy (0..1), payload.mood (string)\n"
		"   - Seguridad XSS: usa SIEMPRE textContent (nunca innerHTML con texto de usuarios del chat).\n"
		"   - Cola de eventos (alertQueue): si el overlay es de alertas/popups, encola eventos consecutivos para reproducirlos uno tras otro sin solaparse.\n"
		"   - Previsualización inmediata: al cargar la página, dispara 1 evento demo elegante a los 400ms (y mantén widgets persistentes visibles desde el primer frame) para que el streamer vea el resultado al instante en OBS y navegador.")
		.arg(dims, baseUrl);
}

QString SparkDockWidget::extractHtmlFromResponse(const QString &rawText)
{
	QString s = rawText.trimmed();
	// Strip markdown fenced blocks ```html ... ``` if present
	static const QRegularExpression fenceRe(QStringLiteral(R"(```(?:html|HTML)?\s*\n([\s\S]*?)```)"));
	const QRegularExpressionMatch m = fenceRe.match(s);
	if (m.hasMatch()) {
		s = m.captured(1).trimmed();
	}
	const qsizetype docIdx = s.indexOf(QStringLiteral("<!DOCTYPE"), 0, Qt::CaseInsensitive);
	if (docIdx > 0) {
		s = s.mid(docIdx);
	} else {
		const qsizetype htmlIdx = s.indexOf(QStringLiteral("<html"), 0, Qt::CaseInsensitive);
		if (htmlIdx > 0) {
			s = s.mid(htmlIdx);
		}
	}
	return s.trimmed();
}

void SparkDockWidget::startGeneration()
{
	if (m_activeReply) return;

	const QString prompt = m_promptEdit->toPlainText().trimmed();
	if (prompt.isEmpty()) {
		flashStatus("Escribe una descripción del overlay que quieres generar", true);
		return;
	}

	const auto provider = static_cast<Provider>(m_providerCombo->currentIndex());
	const QString endpoint = m_endpointEdit->text().trimmed();
	const QString model = m_modelCombo->currentText().trimmed();
	const QString apiKey = m_apiKeyEdit->text().trimmed();

	if (endpoint.isEmpty() || model.isEmpty()) {
		m_cfgToggleBtn->setChecked(true);
		flashStatus("Configura el proveedor y modelo de IA primero", true);
		return;
	}
	if (provider != Provider::Ollama && provider != Provider::Custom && apiKey.isEmpty()) {
		m_cfgToggleBtn->setChecked(true);
		flashStatus("Introduce tu API Key (BYOK) o cambia a Ollama local", true);
		return;
	}

	saveConfig();

	m_pendingPrompt = prompt;
	m_pendingVertical = m_orientCombo->currentData().toBool();
	m_pendingTitle = m_titleEdit->text().trimmed().isEmpty() ? prompt.left(34) : m_titleEdit->text().trimmed();
	m_pendingRefineId.clear();

	QString userMessage = prompt;
	if (m_refineCheck->isChecked()) {
		const int idx = currentSelectedSparkIndex();
		if (idx >= 0) {
			QFile prevFile(m_sparks[idx].filePath);
			if (prevFile.open(QIODevice::ReadOnly)) {
				const QString prevHtml = QString::fromUtf8(prevFile.readAll());
				m_pendingRefineId = m_sparks[idx].id;
				m_pendingTitle = m_sparks[idx].title;
				userMessage = QStringLiteral("Modifica el siguiente overlay HTML según esta instrucción:\n%1\n\n"
							     "Código HTML actual:\n%2")
						      .arg(prompt, prevHtml);
			}
		}
	}

	const QString sysPrompt = buildSystemPrompt(m_pendingVertical);
	QNetworkRequest req{QUrl(endpoint)};
	req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
	req.setTransferTimeout(180000); // Allow up to 3 min for large local Ollama models

	QJsonObject payload;
	if (provider == Provider::Ollama) {
		payload["model"] = model;
		payload["stream"] = false;
		payload["options"] = QJsonObject{
			{"temperature", 0.45},
			{"num_ctx", 8192},
		};
		QJsonArray msgs;
		msgs.push_back(QJsonObject{{"role", "system"}, {"content", sysPrompt}});
		msgs.push_back(QJsonObject{{"role", "user"}, {"content", userMessage}});
		payload["messages"] = msgs;
	} else if (provider == Provider::Anthropic) {
		req.setRawHeader("x-api-key", apiKey.toUtf8());
		req.setRawHeader("anthropic-version", "2023-06-01");
		payload["model"] = model;
		payload["max_tokens"] = 8192;
		payload["system"] = sysPrompt;
		QJsonArray msgs;
		msgs.push_back(QJsonObject{{"role", "user"}, {"content", userMessage}});
		payload["messages"] = msgs;
	} else {
		// OpenAI / Gemini / OpenRouter / Custom OpenAI-compatible
		if (!apiKey.isEmpty()) {
			req.setRawHeader("Authorization", QByteArray("Bearer ") + apiKey.toUtf8());
		}
		if (provider == Provider::OpenRouter) {
			req.setRawHeader("HTTP-Referer", "https://github.com/JuanEntrena18/DurianStreamingStudio");
			req.setRawHeader("X-Title", "Durian Streaming Studio");
		}
		payload["model"] = model;
		payload["temperature"] = 0.6;
		QJsonArray msgs;
		msgs.push_back(QJsonObject{{"role", "system"}, {"content", sysPrompt}});
		msgs.push_back(QJsonObject{{"role", "user"}, {"content", userMessage}});
		payload["messages"] = msgs;
	}

	m_generateBtn->setEnabled(false);
	m_cancelBtn->show();
	m_genStartedMs = QDateTime::currentMSecsSinceEpoch();
	m_elapsedTimer->start();
	flashStatus(QString("Generando overlay con %1...").arg(model));

	m_activeReply = m_net->post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
	connect(m_activeReply, &QNetworkReply::finished, this,
		[this, reply = m_activeReply, provider]() { handleGenerationReply(reply, provider); });
}

void SparkDockWidget::cancelGeneration()
{
	if (m_activeReply) {
		m_activeReply->abort();
		m_activeReply->deleteLater();
		m_activeReply = nullptr;
	}
	m_elapsedTimer->stop();
	m_generateBtn->setEnabled(true);
	m_generateBtn->setText("Generar overlay con IA");
	m_cancelBtn->hide();
}

void SparkDockWidget::handleGenerationReply(QNetworkReply *reply, Provider provider)
{
	const auto err = reply->error();
	const QString errStr = reply->errorString();
	const QByteArray raw = reply->readAll();
	if (m_activeReply == reply) {
		m_activeReply = nullptr;
	}
	reply->deleteLater();

	m_elapsedTimer->stop();
	m_generateBtn->setEnabled(true);
	m_generateBtn->setText("Generar overlay con IA");
	m_cancelBtn->hide();

	if (err == QNetworkReply::OperationCanceledError) {
		flashStatus("Generación cancelada");
		return;
	}
	if (err != QNetworkReply::NoError) {
		const QJsonObject errObj = QJsonDocument::fromJson(raw).object();
		const QString apiMsg = errObj.value("error").toObject().value("message").toString(
			errObj.value("error").toString(errStr));
		flashStatus(QString("Error de IA: %1").arg(apiMsg), true);
		return;
	}

	const QJsonObject root = QJsonDocument::fromJson(raw).object();
	QString content;
	if (provider == Provider::Ollama) {
		content = root.value("message").toObject().value("content").toString();
	} else if (provider == Provider::Anthropic) {
		const QJsonArray arr = root.value("content").toArray();
		if (!arr.isEmpty()) content = arr.first().toObject().value("text").toString();
	} else {
		const QJsonArray choices = root.value("choices").toArray();
		if (!choices.isEmpty()) {
			content = choices.first().toObject().value("message").toObject().value("content").toString();
		}
	}

	const QString html = extractHtmlFromResponse(content);
	if (html.size() < 40 || !html.contains('<')) {
		flashStatus("El modelo no devolvió un HTML válido. Prueba con otro prompt o modelo.", true);
		return;
	}

	QDir().mkpath(sparksDirPath());
	QString id = m_pendingRefineId;
	if (id.isEmpty()) {
		id = QStringLiteral("%1_%2").arg(slugifyTitle(m_pendingTitle)).arg(QDateTime::currentSecsSinceEpoch());
	}
	const QString filePath = QDir(sparksDirPath()).filePath(id + QStringLiteral(".html"));

	QFile out(filePath);
	if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		flashStatus("No se pudo guardar el archivo HTML del Spark", true);
		return;
	}
	out.write(html.toUtf8());
	out.close();

	SparkItem item;
	item.id = id;
	item.title = m_pendingTitle;
	item.prompt = m_pendingPrompt;
	item.filePath = filePath;
	item.isVertical = m_pendingVertical;
	item.updatedMs = QDateTime::currentMSecsSinceEpoch();

	bool replaced = false;
	for (int i = 0; i < m_sparks.size(); ++i) {
		if (m_sparks[i].id == id) {
			m_sparks[i] = item;
			replaced = true;
			break;
		}
	}
	if (!replaced) {
		m_sparks.prepend(item);
	}
	saveLibrary();
	rebuildLibraryList();

	if (m_autoInjectCheck->isChecked()) {
		QString injMsg;
		const bool ok = injectSparkIntoObs(item, &injMsg);
		flashStatus(ok ? QString("✓ Spark generado e inyectado: %1").arg(item.title) : injMsg, !ok);
	} else {
		flashStatus(QString("✓ Spark guardado: %1").arg(item.title));
	}
}

bool SparkDockWidget::injectSparkIntoObs(const SparkItem &item, QString *statusOut)
{
	const QString sourceName = QStringLiteral("Durian Spark · %1").arg(item.title);
	const QString fileUrl = QUrl::fromLocalFile(item.filePath).toString() +
				QStringLiteral("?v=%1").arg(QDateTime::currentMSecsSinceEpoch());
	const int w = item.isVertical ? 1080 : 1920;
	const int h = item.isVertical ? 1920 : 1080;

	// If this Spark already exists in OBS, update its URL in place so it reloads live!
	if (obs_source_t *existing = obs_get_source_by_name(sourceName.toUtf8().constData())) {
		obs_data_t *s = obs_source_get_settings(existing);
		if (s) {
			obs_data_set_string(s, "url", fileUrl.toUtf8().constData());
			obs_data_set_int(s, "width", w);
			obs_data_set_int(s, "height", h);
			obs_source_update(existing, s);
			obs_data_release(s);
		}
		obs_source_release(existing);
		if (statusOut) *statusOut = QStringLiteral("✓ Overlay '%1' actualizado en directo en OBS").arg(item.title);
		return true;
	}

	QString err;
	if (SceneInjector::injectBrowserSource(sourceName, fileUrl, w, h, 60, false, &err)) {
		if (statusOut) {
			*statusOut = QStringLiteral("✓ '%1' añadido a la escena activa (%2×%3)").arg(item.title).arg(w).arg(h);
		}
		return true;
	}
	if (statusOut) *statusOut = err;
	return false;
}

void SparkDockWidget::openCodeEditor(int itemIndex)
{
	if (itemIndex < 0 || itemIndex >= m_sparks.size()) return;
	SparkItem &item = m_sparks[itemIndex];

	QFile f(item.filePath);
	QString currentHtml;
	if (f.open(QIODevice::ReadOnly)) {
		currentHtml = QString::fromUtf8(f.readAll());
		f.close();
	}

	QDialog dlg(this);
	dlg.setWindowTitle(QString("Durian Spark — Código de %1").arg(item.title));
	dlg.resize(740, 520);
	dlg.setStyleSheet(ui::consoleBaseStyleSheet() + "QDialog { background: #111216; color: #ECEEF2; }");

	auto *lay = new QVBoxLayout(&dlg);
	lay->setContentsMargins(12, 12, 12, 12);
	lay->setSpacing(8);

	auto *editor = new QPlainTextEdit(&dlg);
	editor->setFont(ui::monoFont(9, QFont::Normal));
	editor->setPlainText(currentHtml);
	lay->addWidget(editor, 1);

	auto *btnRow = new QHBoxLayout();
	btnRow->addStretch(1);
	auto *cancelBtn = new QPushButton("Cerrar", &dlg);
	cancelBtn->setObjectName("btnQuiet");
	connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
	btnRow->addWidget(cancelBtn);

	auto *saveBtn = new QPushButton("Guardar y recargar en OBS", &dlg);
	saveBtn->setObjectName("btnAccent");
	connect(saveBtn, &QPushButton::clicked, &dlg, [&]() {
		QFile out(item.filePath);
		if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			out.write(editor->toPlainText().toUtf8());
			out.close();
			item.updatedMs = QDateTime::currentMSecsSinceEpoch();
			saveLibrary();
			QString msg;
			injectSparkIntoObs(item, &msg);
			flashStatus(msg);
			dlg.accept();
		}
	});
	btnRow->addWidget(saveBtn);
	lay->addLayout(btnRow);

	dlg.exec();
}

void SparkDockWidget::flashStatus(const QString &msg, bool isAlert)
{
	m_statusLabel->setStyleSheet(
		isAlert ? "background: #2C1518; color: #FFD8D9; border-top: 1px solid #E5484D; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;"
			: "background: #1C1D24; color: #F7E19C; border-top: 1px solid #D4A72C; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;");
	m_statusLabel->setText(msg);
	m_statusLabel->show();
	m_statusTimer->start(3600);
}

} // namespace durian
