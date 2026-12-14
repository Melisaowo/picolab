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
#include <QFontDatabase>
#include <QStandardPaths>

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
    parser.addPositionalArgument("project-file", "Open a PicoLab project file.", "[project-file]");

    QCommandLineOption configOption("config", "Use custom config directory", "path");
    parser.addOption(configOption);

    QCommandLineOption logLevelOption("log-level", "Set log level (trace, debug, info, warning, error, critical)", "level", "info");
    parser.addOption(logLevelOption);

    parser.process(app);

    // Initialize paths first (before config)
    QString configDir = parser.value(configOption);
    if (configDir.isEmpty() && qEnvironmentVariableIsSet("APPIMAGE")) {
        configDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    }
    picolab::Paths::initialize(configDir);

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

    // Load application stylesheet (DESIGN_PLAN dark theme)
    {
        QString style;
        QFile styleFile(":/styles/picolab.qss");
        if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
            style = QTextStream(&styleFile).readAll();
            LOG_INFO("Stylesheet loaded from resources");
        } else {
            // Fallback: filesystem location (development builds)
            QString devStylePath = picolab::Paths::appDataDir() + "/../resources/styles/picolab.qss";
            QFile devStyleFile(devStylePath);
            if (devStyleFile.open(QFile::ReadOnly | QFile::Text)) {
                style = QTextStream(&devStyleFile).readAll();
                LOG_INFO_F("Stylesheet loaded from filesystem: %s", qPrintable(devStylePath));
            } else {
                LOG_WARNING("Stylesheet not found; using default Qt style");
            }
        }
        if (!style.isEmpty()) {
            app.setStyleSheet(style);
        }
    }

    LOG_INFO("=== PicoLab Starting ===");
    LOG_INFO_F("Version: %s", qPrintable(picolab::versionString()));
    LOG_INFO_F("Build Date: %s", qPrintable(picolab::buildDate()));
    LOG_INFO_F("Git Commit: %s", qPrintable(picolab::gitCommit()));
    LOG_INFO_F("Qt Version: %s", qPrintable(qVersion()));
    LOG_INFO_F("App Data Dir: %s", qPrintable(picolab::Paths::appDataDir()));
    LOG_INFO_F("Config Dir: %s", qPrintable(picolab::Paths::configDir()));
    LOG_INFO_F("Logs Dir: %s", qPrintable(picolab::Paths::logsDir()));

    // Create main window (no splash for debugging)
    picolab::MainWindow mainWindow;

    // Initialize subsystems
    mainWindow.initialize();
    app.setWindowIcon(QIcon(":/icons/picolab.svg"));

    // Both --project and the desktop launcher's file argument use this path.
    const QString projectPath = parser.isSet(projectOption)
        ? parser.value(projectOption) : parser.positionalArguments().value(0);
    if (!projectPath.isEmpty()) {
        if (QFile::exists(projectPath)) {
            QTimer::singleShot(0, [&mainWindow, projectPath]() {
                mainWindow.projectManager()->openProject(projectPath);
            });
        } else {
            LOG_WARNING_F("Project file not found: %s", qPrintable(projectPath));
        }
    }

    // Show main window
    mainWindow.show();
    mainWindow.raise();
    mainWindow.activateWindow();

    LOG_INFO("PicoLab started successfully");

    int result = app.exec();

    LOG_INFO("=== PicoLab Exiting ===");
    picolab::Logger::shutdown();

    return result;
}
