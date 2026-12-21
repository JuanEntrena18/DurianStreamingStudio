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

struct MultistreamTarget {
	QString id;
	QString name;
	QString platform; // "youtube" | "twitch" | "kick" | "custom"
	QString server;
	QString key;
	bool autoStart = true;

	obs_output_t *output = nullptr;
	obs_service_t *service = nullptr;
	bool active = false;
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
	void startAllTargets();
	void startAutoTargets();
	void stopAllTargets();

private:
	QString configFilePath() const;
	MultistreamTarget *findTarget(const QString &id);
	void releaseTargetHandles(MultistreamTarget &target);

	QVector<MultistreamTarget> m_targets;
};

} // namespace durian
