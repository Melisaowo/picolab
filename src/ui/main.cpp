#include "mainwindow.h"
#include "config.h"
#include "paths.h"
#include "logger.h"
#include "version.h"
#include "projectmanager.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QCommandLineOption>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QMessageBox>
#include <QSplashScreen>
#include <QPixmap>
#include <QTimer>
#include <QPainter>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("PicoLab");
    app.setApplicationVersion(picolab::versionString());
    app.setOrganizationName("PicoLab");
    app.setOrganizationDomain("github.io");

    // Command line parser
    QCommandLineParser parser;
    parser.setApplicationDescription("PicoLab - Professional development environment for Raspberry Pi Pico");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption projectOption("project", "Open project file", "path");
    parser.addOption(projectOption);

    QCommandLineOption configOption("config", "Use custom config directory", "path");
    parser.addOption(configOption);

    QCommandLineOption logLevelOption("log-level", "Set log level (trace, debug, info, warning, error, critical)", "level", "info");
    parser.addOption(logLevelOption);

    parser.process(app);

    // Initialize paths first (before config)
    QString configDir = parser.value(configOption);
    if (configDir.isEmpty()) {
        picolab::Paths::initialize();
    } else {
        picolab::Paths::initialize(configDir);
    }

    // Initialize logger
    picolab::LogLevel logLevel = picolab::LogLevel::Info;
    QString logLevelStr = parser.value(logLevelOption).toLower();
    if (logLevelStr == "trace") logLevel = picolab::LogLevel::Trace;
    else if (logLevelStr == "debug") logLevel = picolab::LogLevel::Debug;
    else if (logLevelStr == "info") logLevel = picolab::LogLevel::Info;
    else if (logLevelStr == "warning") logLevel = picolab::LogLevel::Warning;
    else if (logLevelStr == "error") logLevel = picolab::LogLevel::Error;
    else if (logLevelStr == "critical") logLevel = picolab::LogLevel::Critical;

    picolab::Logger::initialize(picolab::Paths::logsDir(), logLevel);

    // Initialize config
    picolab::Config::initialize("PicoLab", "PicoLab");

    LOG_INFO("=== PicoLab Starting ===");
    LOG_INFO_F("Version: %s", qPrintable(picolab::versionString()));
    LOG_INFO_F("Build Date: %s", qPrintable(picolab::buildDate()));
    LOG_INFO_F("Git Commit: %s", qPrintable(picolab::gitCommit()));
    LOG_INFO_F("Qt Version: %s", qPrintable(qVersion()));
    LOG_INFO_F("App Data Dir: %s", qPrintable(picolab::Paths::appDataDir()));
    LOG_INFO_F("Config Dir: %s", qPrintable(picolab::Paths::configDir()));
    LOG_INFO_F("Logs Dir: %s", qPrintable(picolab::Paths::logsDir()));

    // Show splash screen
    QSplashScreen splash;
    QPixmap splashPixmap(400, 200);
    splashPixmap.fill(Qt::white);
    {
        QPainter painter(&splashPixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.drawText(splashPixmap.rect(), Qt::AlignCenter,
            "PicoLab\nVersion " + picolab::versionString() + "\n\nLoading...");
    }
    splash.setPixmap(splashPixmap);
    splash.show();
    app.processEvents();

    // Create main window
    picolab::MainWindow mainWindow;

    // Initialize subsystems
    mainWindow.initialize();

    // Handle command line project
    if (parser.isSet(projectOption)) {
        QString projectPath = parser.value(projectOption);
        if (QFile::exists(projectPath)) {
            QTimer::singleShot(0, [&mainWindow, projectPath]() {
                mainWindow.projectManager()->openProject(projectPath);
            });
        } else {
            LOG_WARNING_F("Project file not found: %s", qPrintable(projectPath));
        }
    }

    // Finish splash
    splash.finish(&mainWindow);

    // Show main window
    mainWindow.show();

    LOG_INFO("PicoLab started successfully");

    int result = app.exec();

    LOG_INFO("=== PicoLab Exiting ===");
    picolab::Logger::shutdown();

    return result;
}