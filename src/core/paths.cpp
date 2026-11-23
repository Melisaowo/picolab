#include "paths.h"
#include "logger.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace picolab {

QString Paths::s_appDataDir;
bool Paths::s_initialized = false;

void Paths::initialize(const QString& appDataDir) {
    if (s_initialized) return;

    if (appDataDir.isEmpty()) {
        // Use directory containing the executable (portable/self-contained mode)
        QString exePath = QCoreApplication::applicationFilePath();
        QFileInfo exeInfo(exePath);
        s_appDataDir = exeInfo.absolutePath() + "/data";
    } else {
        s_appDataDir = appDataDir;
    }

    s_initialized = true;

    // Ensure all directories exist
    QStringList dirs = {
        configDir(), dataDir(), cacheDir(), logsDir(),
        projectsDir(), templatesDir(), resourcesDir(), buildsDir()
    };

    for (const QString& dir : dirs) {
        ensureDir(dir);
    }

    LOG_INFO(QString("Paths initialized. App data: %1").arg(s_appDataDir));
}

QString Paths::appDataDir() {
    if (!s_initialized) initialize();
    return s_appDataDir;
}

QString Paths::configDir() {
    if (!s_initialized) initialize();
    return s_appDataDir + "/config";
}

QString Paths::dataDir() {
    if (!s_initialized) initialize();
    return s_appDataDir;
}

QString Paths::cacheDir() {
    if (!s_initialized) initialize();
    return s_appDataDir + "/cache";
}

QString Paths::logsDir() {
    if (!s_initialized) initialize();
    return s_appDataDir + "/logs";
}

QString Paths::projectsDir() {
    if (!s_initialized) initialize();
    return s_appDataDir + "/projects";
}

QString Paths::templatesDir() {
    if (!s_initialized) initialize();
    return s_appDataDir + "/templates";
}

QString Paths::resourcesDir() {
    if (!s_initialized) initialize();
    return s_appDataDir + "/resources";
}

QString Paths::buildsDir() {
    if (!s_initialized) initialize();
    return s_appDataDir + "/builds";
}

QString Paths::projectDir(const QString& projectName) {
    return projectsDir() + "/" + projectName;
}

QString Paths::projectBuildDir(const QString& projectName) {
    return buildsDir() + "/" + projectName;
}

QString Paths::projectConfigFile(const QString& projectName) {
    return projectDir(projectName) + "/project.json";
}

QString Paths::firmwareOutputDir(const QString& projectName) {
    return projectBuildDir(projectName) + "/firmware";
}

QString Paths::firmwareElfPath(const QString& projectName, const QString& targetName) {
    return firmwareOutputDir(projectName) + "/" + targetName + ".elf";
}

QString Paths::firmwareUf2Path(const QString& projectName, const QString& targetName) {
    return firmwareOutputDir(projectName) + "/" + targetName + ".uf2";
}

QString Paths::normalizePath(const QString& path) {
    return QDir::cleanPath(path);
}

QString Paths::relativePath(const QString& from, const QString& to) {
    return QDir(from).relativeFilePath(to);
}

bool Paths::ensureDir(const QString& path) {
    QDir dir;
    if (!dir.exists(path)) {
        if (dir.mkpath(path)) {
            LOG_DEBUG(QString("Created directory: %1").arg(path));
            return true;
        } else {
            LOG_ERROR(QString("Failed to create directory: %1").arg(path));
            return false;
        }
    }
    return true;
}

} // namespace picolab