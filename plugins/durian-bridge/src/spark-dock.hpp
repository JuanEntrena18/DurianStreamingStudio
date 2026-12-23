/******************************************************************************
    Durian Streaming Studio — "Durian Spark" Local / BYOK AI Overlay Generator
    Generates live SSE-connected HTML/CSS/JS overlays via Ollama or BYOK APIs
    (OpenAI, Gemini, OpenRouter, Anthropic, Custom) + 1-Click OBS Injection
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>

namespace durian {

class EngineManager;

struct SparkItem {
	QString id;          // filename stem e.g. "alerta_cyberpunk_1734900"
	QString title;       // Human title
	QString prompt;      // Last prompt used
	QString filePath;    // Full path to .html in AppData/DurianStreamingStudio/sparks/
	bool isVertical = false;
	qint64 updatedMs = 0;
};

class SparkDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit SparkDockWidget(EngineManager *engine, QWidget *parent = nullptr);
	~SparkDockWidget() override;

private:
	enum class Provider : int {
		Ollama = 0,
		OpenAI = 1,
		Gemini = 2,
		OpenRouter = 3,
		Anthropic = 4,
		Custom = 5,
	};

	QString sparksDirPath() const;
	QString configFilePath() const;
	QString indexFilePath() const;

	void loadConfig();
	void saveConfig() const;
	void loadLibrary();
	void saveLibrary() const;
	void rebuildLibraryList();

	void onProviderChanged(int index);
	void detectOllamaModels();
	void startGeneration();
	void cancelGeneration();
	void handleGenerationReply(QNetworkReply *reply, Provider provider);

	QString buildSystemPrompt(bool isVertical) const;
	static QString extractHtmlFromResponse(const QString &rawText);
	static QString encryptSecretDpapi(const QString &plain);
	static QString decryptSecretDpapi(const QString &cipherB64);

	bool injectSparkIntoObs(const SparkItem &item, QString *statusOut = nullptr);
	void openCodeEditor(int itemIndex);
	void flashStatus(const QString &msg, bool isAlert = false);
	int currentSelectedSparkIndex() const;

	EngineManager *m_engine = nullptr;
	QNetworkAccessManager *m_net = nullptr;
	QNetworkReply *m_activeReply = nullptr;

	// Collapsible AI provider config panel
	QWidget *m_cfgPanel = nullptr;
	QPushButton *m_cfgToggleBtn = nullptr;
	QComboBox *m_providerCombo = nullptr;
	QComboBox *m_modelCombo = nullptr;
	QPushButton *m_detectOllamaBtn = nullptr;
	QLineEdit *m_endpointEdit = nullptr;
	QLineEdit *m_apiKeyEdit = nullptr;
	QLabel *m_providerBadge = nullptr;

	// Prompt & generation workspace
	QLineEdit *m_titleEdit = nullptr;
	QPlainTextEdit *m_promptEdit = nullptr;
	QComboBox *m_orientCombo = nullptr;
	QCheckBox *m_refineCheck = nullptr;
	QCheckBox *m_autoInjectCheck = nullptr;
	QPushButton *m_generateBtn = nullptr;
	QPushButton *m_cancelBtn = nullptr;

	// Saved Sparks library
	QListWidget *m_libraryList = nullptr;
	QPushButton *m_injectBtn = nullptr;
	QPushButton *m_previewBtn = nullptr;
	QPushButton *m_codeBtn = nullptr;
	QPushButton *m_deleteBtn = nullptr;

	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusTimer = nullptr;
	QTimer *m_elapsedTimer = nullptr;
	qint64 m_genStartedMs = 0;

	QVector<SparkItem> m_sparks;
	QString m_pendingTitle;
	QString m_pendingPrompt;
	bool m_pendingVertical = false;
	QString m_pendingRefineId;
	bool m_loadingConfig = false;
};

} // namespace durian
