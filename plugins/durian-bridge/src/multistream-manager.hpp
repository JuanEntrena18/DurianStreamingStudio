/******************************************************************************
    Durian Streaming Studio — Native Multistream RTMP Manager (Shared Encoder)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <obs.h>

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

namespace durian {

class VerticalCanvasManager;

struct MultistreamTarget {
	QString id;
	QString name;
	QString platform; // "youtube" | "twitch" | "kick" | "tiktok" | "shorts" | "custom"
	QString server;
	QString key;
	bool autoStart = true;
	bool vertical = false; // false = 16:9 shared encoder, true = 9:16 Vertical Canvas

	obs_output_t *output = nullptr;
	obs_service_t *service = nullptr;
	bool usingVerticalEncoder = false;
	bool starting = false;
	bool active = false;
	bool reconnecting = false;
	QString lastError;
};

class MultistreamManager : public QObject {
	Q_OBJECT

public:
	explicit MultistreamManager(QObject *parent = nullptr);
	~MultistreamManager() override;

	void loadConfig();
	void saveConfig() const;

	QJsonArray statusJson();
	bool upsertTarget(const QJsonObject &obj, QString *errorOut = nullptr);
	bool removeTarget(const QString &id);

	bool startTarget(const QString &id, QString *errorOut = nullptr);
	void stopTarget(const QString &id);
	QString startAllTargets();
	void startAutoTargets();
	void stopAllTargets();

	VerticalCanvasManager *verticalCanvas() const { return m_verticalCanvas; }

signals:
	void targetsChanged();

private:
	static void onOutputStarting(void *data, calldata_t *cd);
	static void onOutputStart(void *data, calldata_t *cd);
	static void onOutputStop(void *data, calldata_t *cd);
	static void onOutputReconnect(void *data, calldata_t *cd);
	static void onOutputReconnectSuccess(void *data, calldata_t *cd);
	void handleOutputStoppedOnMainThread(obs_output_t *output, int code, const QString &errMsg);

	QString configFilePath() const;
	static QString protectKeyForStorage(const QString &plainKey);
	static QString unprotectKeyFromStorage(const QString &storedKey, bool *wasPlaintextOut = nullptr);
	MultistreamTarget *findTarget(const QString &id);
	MultistreamTarget *findTargetByOutput(obs_output_t *output);
	void disconnectOutputSignals(obs_output_t *output);
	void releaseTargetHandles(MultistreamTarget &target);

	QVector<MultistreamTarget> m_targets;
	VerticalCanvasManager *m_verticalCanvas = nullptr;
};

} // namespace durian
