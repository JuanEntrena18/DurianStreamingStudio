/******************************************************************************
    Durian Streaming Studio — Native Qt 6 GitHub Releases Updater
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "github-updater.hpp"
#include "durian-config.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QDesktopServices>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QUrl>
#include <QWidget>

namespace durian {

GitHubUpdater::GitHubUpdater(QObject *parent) : QObject(parent)
{
	m_net = new QNetworkAccessManager(this);
}

int GitHubUpdater::compareSemver(const QString &a, const QString &b)
{
	auto parse = [](QString v) {
		v = v.trimmed();
		if (v.startsWith('v', Qt::CaseInsensitive)) v.remove(0, 1);
		const int dash = v.indexOf('-');
		if (dash >= 0) v = v.left(dash);
		const QStringList parts = v.split('.');
		QVector<int> nums(3, 0);
		for (int i = 0; i < std::min<int>(3, parts.size()); ++i) {
			nums[i] = parts[i].toInt();
		}
		return nums;
	};
	const auto pa = parse(a);
	const auto pb = parse(b);
	for (int i = 0; i < 3; ++i) {
		if (pa[i] != pb[i]) return pa[i] - pb[i];
	}
	return 0;
}

void GitHubUpdater::checkForUpdates(bool interactive)
{
	const bool isBeta = QString::fromUtf8(kEdition).compare("beta", Qt::CaseInsensitive) == 0;
	if (isBeta) {
		fetchReleasesFallback(interactive);
		return;
	}

	const QString url = QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(kGitHubRepo);
	QNetworkRequest req((QUrl(url)));
	req.setRawHeader("Accept", "application/vnd.github+json");
	req.setRawHeader("User-Agent", "DurianStreamingStudio-Updater");

	QNetworkReply *reply = m_net->get(req);
	connect(reply, &QNetworkReply::finished, this, [this, reply, interactive]() {
		const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray body = reply->readAll();
		const auto err = reply->error();
		reply->deleteLater();

		if (status == 404) {
			fetchReleasesFallback(interactive);
			return;
		}
		if (err != QNetworkReply::NoError) {
			if (interactive) {
				auto *mainWin = static_cast<QWidget *>(obs_frontend_get_main_window());
				QMessageBox::warning(mainWin, "Actualizaciones · Durian Streaming Studio",
						     "No se pudo comprobar actualizaciones en GitHub en este momento.");
			}
			return;
		}

		const QJsonObject obj = QJsonDocument::fromJson(body).object();
		evaluateRelease(obj.value("tag_name").toString(), obj.value("body").toString(),
				obj.value("html_url").toString(), interactive);
	});
}

void GitHubUpdater::fetchReleasesFallback(bool interactive)
{
	const QString url = QStringLiteral("https://api.github.com/repos/%1/releases?per_page=10").arg(kGitHubRepo);
	QNetworkRequest req((QUrl(url)));
	req.setRawHeader("Accept", "application/vnd.github+json");
	req.setRawHeader("User-Agent", "DurianStreamingStudio-Updater");

	QNetworkReply *reply = m_net->get(req);
	connect(reply, &QNetworkReply::finished, this, [this, reply, interactive]() {
		const QByteArray body = reply->readAll();
		const auto err = reply->error();
		reply->deleteLater();

		if (err != QNetworkReply::NoError) {
			if (interactive) {
				auto *mainWin = static_cast<QWidget *>(obs_frontend_get_main_window());
				QMessageBox::information(
					mainWin, "Actualizaciones · Durian Streaming Studio",
					QString("Estás usando Durian Streaming Studio v%1 (%2).\nAún no hay releases publicadas en GitHub.")
						.arg(kVersion, kEdition));
			}
			return;
		}

		const QJsonArray arr = QJsonDocument::fromJson(body).array();
		const bool isBeta = QString::fromUtf8(kEdition).compare("beta", Qt::CaseInsensitive) == 0;
		QJsonObject best;
		for (const QJsonValue &v : arr) {
			const QJsonObject o = v.toObject();
			if (o.value("draft").toBool(false)) continue;
			if (!isBeta && o.value("prerelease").toBool(false)) continue;
			if (best.isEmpty() ||
			    compareSemver(o.value("tag_name").toString(), best.value("tag_name").toString()) > 0) {
				best = o;
			}
		}

		if (best.isEmpty()) {
			if (interactive) {
				auto *mainWin = static_cast<QWidget *>(obs_frontend_get_main_window());
				QMessageBox::information(
					mainWin, "Actualizaciones · Durian Streaming Studio",
					QString("Estás al día con Durian Streaming Studio v%1 (%2).").arg(kVersion, kEdition));
			}
			return;
		}

		evaluateRelease(best.value("tag_name").toString(), best.value("body").toString(),
				best.value("html_url").toString(), interactive);
	});
}

void GitHubUpdater::evaluateRelease(const QString &tagName, const QString &notes, const QString &htmlUrl,
				    bool interactive)
{
	const QString current = QString::fromUtf8(kVersion);
	const bool hasUpdate = !tagName.isEmpty() && compareSemver(tagName, current) > 0;
	auto *mainWin = static_cast<QWidget *>(obs_frontend_get_main_window());

	if (!hasUpdate) {
		if (interactive) {
			QMessageBox::information(
				mainWin, "Actualizaciones · Durian Streaming Studio",
				QString("¡Estás al día! Tienes instalada la última versión: v%1 (%2).")
					.arg(current, kEdition));
		}
		return;
	}

	const QString targetUrl =
		htmlUrl.isEmpty() ? QStringLiteral("https://github.com/%1/releases").arg(kGitHubRepo) : htmlUrl;

	QMessageBox box(mainWin);
	box.setIcon(QMessageBox::Information);
	box.setWindowTitle("Nueva actualización disponible · Durian Streaming Studio");
	box.setText(QString("Hay una nueva versión disponible: %1\nTu versión actual es v%2 (%3).")
			    .arg(tagName, current, kEdition));
	if (!notes.trimmed().isEmpty()) {
		box.setInformativeText(notes.trimmed().left(360));
	}
	QPushButton *downloadBtn = box.addButton("Descargar en GitHub", QMessageBox::AcceptRole);
	box.addButton("Más tarde", QMessageBox::RejectRole);
	box.exec();

	if (box.clickedButton() == downloadBtn) {
		QDesktopServices::openUrl(QUrl(targetUrl));
	}
}

} // namespace durian
