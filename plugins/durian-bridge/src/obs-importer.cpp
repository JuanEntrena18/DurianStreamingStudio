/******************************************************************************
    Durian Streaming Studio — OBS Studio Scene & Profile Importer
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "obs-importer.hpp"

#include <obs.h>
#include <obs-frontend-api.h>

#include <QCoreApplication>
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

	const int backupScenes = copyDirectoryFiles(srcScenes, dstScenes, false);
	const int backupProfiles = copyDirectoryFiles(srcProfiles, dstProfiles, true);

	// Detect if running in portable mode (config/obs-studio/basic alongside the app)
	const QString appDir = QCoreApplication::applicationDirPath();
	const QString portableBasic = QDir(appDir).filePath("../../config/obs-studio/basic");
	const bool isPortable = QFileInfo::exists(QDir(appDir).filePath("../../portable_mode.txt")) ||
				QDir(portableBasic).exists();

	int importedActiveScenes = 0;
	int importedActiveProfiles = 0;
	if (isPortable && QFileInfo(portableBasic).canonicalFilePath() != QFileInfo(obsBasicDir).canonicalFilePath()) {
		importedActiveScenes = copyDirectoryFiles(srcScenes, QDir(portableBasic).filePath("scenes"), false);
		importedActiveProfiles = copyDirectoryFiles(srcProfiles, QDir(portableBasic).filePath("profiles"), true);
	}

	blog(LOG_INFO,
	     "[durian-bridge] OBS import: backup=(%d scenes, %d profiles), portableActive=(%d scenes, %d profiles)",
	     backupScenes, backupProfiles, importedActiveScenes, importedActiveProfiles);

	QString summary;
	if (isPortable) {
		summary = QString("Importación completada en modo portable (sin sobrescribir archivos existentes):\n\n"
				  "• Colecciones de escenas importadas al estudio: %1\n"
				  "• Perfiles importados al estudio: %2\n"
				  "• Copia de respaldo segura en:\n%3\n\n"
				  "Reinicia Durian Streaming Studio para ver las colecciones importadas en el menú Escenas.")
				  .arg(importedActiveScenes)
				  .arg(importedActiveProfiles)
				  .arg(QDir::toNativeSeparators(durianBackupDir));
	} else {
		summary = QString("Durian Streaming Studio ya comparte directamente tus colecciones y perfiles de OBS Studio.\n\n"
				  "Se ha creado una copia de respaldo segura sin modificar tu OBS original:\n"
				  "• Archivos de escenas respaldados: %1\n"
				  "• Archivos de perfiles respaldados: %2\n\n"
				  "Carpeta de respaldo:\n%3")
				  .arg(backupScenes)
				  .arg(backupProfiles)
				  .arg(QDir::toNativeSeparators(durianBackupDir));
	}

	QMessageBox::information(mainWin, "Importación completada · Durian Streaming Studio", summary);
}

} // namespace durian
