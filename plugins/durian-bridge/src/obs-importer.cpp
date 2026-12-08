/******************************************************************************
    Durian Streaming Studio — OBS Studio Scene & Profile Importer
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "obs-importer.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QStandardPaths>
#include <QWidget>

namespace durian {

namespace {

int copyDirectoryFiles(const QString &srcDirPath, const QString &dstDirPath, bool recursive)
{
	QDir srcDir(srcDirPath);
	if (!srcDir.exists()) {
		return 0;
	}
	QDir().mkpath(dstDirPath);
	int copied = 0;

	const QFileInfoList entries = srcDir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
	for (const QFileInfo &info : entries) {
		const QString targetPath = QDir(dstDirPath).filePath(info.fileName());
		if (info.isDir()) {
			if (recursive) {
				copied += copyDirectoryFiles(info.absoluteFilePath(), targetPath, true);
			}
		} else if (!QFileInfo::exists(targetPath)) {
			if (QFile::copy(info.absoluteFilePath(), targetPath)) {
				++copied;
			}
		}
	}
	return copied;
}

} // namespace

void ObsImporter::runInteractiveImport()
{
	auto *mainWin = static_cast<QWidget *>(obs_frontend_get_main_window());

	const QString roaming = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	const QDir appDataParent(QDir(roaming).filePath(".."));
	const QString obsBasicDir = appDataParent.filePath("obs-studio/basic");
	const QString durianBackupDir = appDataParent.filePath("DurianStreamingStudio/imported-obs-backup");

	if (!QDir(obsBasicDir).exists()) {
		QMessageBox::information(
			mainWin, "Importar desde OBS Studio",
			"No se encontró ninguna instalación previa de OBS Studio en:\n" + QDir::toNativeSeparators(obsBasicDir));
		return;
	}

	const QString srcScenes = QDir(obsBasicDir).filePath("scenes");
	const QString srcProfiles = QDir(obsBasicDir).filePath("profiles");
	const QString dstScenes = QDir(durianBackupDir).filePath("scenes");
	const QString dstProfiles = QDir(durianBackupDir).filePath("profiles");

	const int sceneFiles = copyDirectoryFiles(srcScenes, dstScenes, false);
	const int profileFiles = copyDirectoryFiles(srcProfiles, dstProfiles, true);

	blog(LOG_INFO, "[durian-bridge] Imported %d scene files and %d profile files from OBS Studio.", sceneFiles,
	     profileFiles);

	QMessageBox::information(
		mainWin, "Importación completada · Durian Streaming Studio",
		QString("Se han copiado de forma segura (sin modificar tu OBS Studio original):\n\n"
			"• Archivos de colecciones de escenas: %1\n"
			"• Archivos de perfiles: %2\n\n"
			"Carpeta de respaldo:\n%3")
			.arg(sceneFiles)
			.arg(profileFiles)
			.arg(QDir::toNativeSeparators(durianBackupDir)));
}

} // namespace durian
