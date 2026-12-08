/******************************************************************************
    Durian Streaming Studio — Native Qt 6 GitHub Releases Updater
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

namespace durian {

class GitHubUpdater : public QObject {
	Q_OBJECT

public:
	explicit GitHubUpdater(QObject *parent = nullptr);
	~GitHubUpdater() override = default;

	void checkForUpdates(bool interactive);

private:
	static int compareSemver(const QString &a, const QString &b);
	void fetchReleasesFallback(bool interactive);
	void evaluateRelease(const QString &tagName, const QString &notes, const QString &htmlUrl, bool interactive);

	QNetworkAccessManager *m_net = nullptr;
};

} // namespace durian
