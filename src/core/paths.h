#pragma once

#include <QString>
#include <QDir>

namespace picolab {

class Paths {
public:
    // Initialize paths (call early in main)
    static void initialize(const QString& appDataDir = QString());

    // Get standard directories
    static QString appDataDir();
    static QString configDir();
    static QString dataDir();
    static QString cacheDir();
    static QString logsDir();
    static QString projectsDir();
    static QString templatesDir();
    static QString resourcesDir();
    static QString buildsDir();

    // Project-specific paths
    static QString projectDir(const QString& projectName);
    static QString projectBuildDir(const QString& projectName);
    static QString projectConfigFile(const QString& projectName);

    // Firmware paths
    static QString firmwareOutputDir(const QString& projectName);
    static QString firmwareElfPath(const QString& projectName, const QString& targetName);
    static QString firmwareUf2Path(const QString& projectName, const QString& targetName);

    // Utility
    static QString normalizePath(const QString& path);
    static QString relativePath(const QString& from, const QString& to);
    static bool ensureDir(const QString& path);

private:
    Paths() = default;
    static QString s_appDataDir;
    static bool s_initialized;
};

} // namespace picolab