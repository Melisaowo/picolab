#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMap>
#include <memory>
#include <QProcess>

#include "project.h"
#include "buildparser.h"

namespace picolab {

class BuildProcess;

class BuildManager : public QObject {
    Q_OBJECT

public:
    enum class BuildAction {
        Configure,
        Build,
        Clean,
        Rebuild,
        Install
    };

    enum class BuildStatus {
        Idle,
        Configuring,
        Building,
        Cleaning,
        Installing,
        Success,
        Failed,
        Cancelled
    };

    struct BuildResult {
        BuildStatus status = BuildStatus::Idle;
        int exitCode = 0;
        QString output;
        QString errorOutput;
        qint64 durationMs = 0;
        QStringList artifacts; // Generated files (.elf, .uf2, etc.)
    };

    explicit BuildManager(QObject* parent = nullptr);
    ~BuildManager() override;

    // Build operations
    void build(Project* project, BuildAction action = BuildAction::Build);
    void cancel();

    // Status
    BuildStatus status() const;
    const BuildResult& lastResult() const;
    bool isBuilding() const;

    // Configuration
    void setBuildDirectory(const QString& dir);
    QString buildDirectory() const;

    void setToolchain(const QString& cmake, const QString& ninja, const QString& armGcc);
    bool setPicoSdkPath(const QString& path); // Returns true if path is valid
    void setBuildJobs(int jobs);
    void setBuildType(const QString& type); // Debug, Release, etc.
    void setVerbose(bool verbose);
    void addCmakeArg(const QString& arg);

    // Artifact locations
    QString findElfFile(const QString& targetName) const;
    QString findUf2File(const QString& targetName) const;
    QStringList findAllArtifacts() const;

    // Pico SDK management
    static QString autoDetectPicoSdkPath();
    static bool validatePicoSdk(const QString& sdkPath, QString* version = nullptr, QString* error = nullptr);

    // Environment self-check for fresh-machine onboarding: detects the
    // external tools PicoLab needs and reports green/red status per tool.
    struct EnvironmentItem {
        QString name;
        bool ok = false;
        QString detail; // resolved path / version, or how to fix when missing
    };
    // Empty path arguments fall back to auto-detection / default tool names.
    static QList<EnvironmentItem> checkEnvironment(const QString& picoSdkPath = QString(),
                                                   const QString& armGccPath = QString(),
                                                   const QString& cmakePath = QString(),
                                                   const QString& ninjaPath = QString());
    static QString generatePicoSdkImportCmake(const QString& sdkPath, const QString& projectDir);
    static QString getPicoSdkVersion(const QString& sdkPath);
    static QString quotePathStatic(const QString& path);

    // Flash/Upload
    enum class FlashMethod {
        UF2,        // Drag-and-drop to RPI-RP2 mass storage
        SWD,        // Via picoprobe/OpenOCD
        Picotool    // Via picotool (USB)
    };

    struct DeviceInfo {
        QString serial;
        QString boardId;
        QString flashSize;
        QString version;
        bool isBootloader = false;
    };

    static QString autoDetectPicotoolPath();
    static bool flashViaUf2(const QString& uf2Path, QString* error = nullptr);
    static bool flashViaPicotool(const QString& elfPath, QString* error = nullptr);
    static QList<DeviceInfo> listDevices(QString* error = nullptr);
    static bool verifyFlash(const QString& elfPath, QString* error = nullptr);

    // Size report
    struct SizeReport {
        qint64 flashUsed = 0;
        qint64 flashTotal = 2 * 1024 * 1024; // 2MB default
        qint64 ramUsed = 0;
        qint64 ramTotal = 264 * 1024; // 264KB default
        qint64 xipRamUsed = 0;
        qint64 xipRamTotal = 16 * 1024; // 16KB default
        QString toString() const;
    };

    static SizeReport parseSizeReport(const QString& buildDir, const QString& targetName);

signals:
    void buildStarted(BuildAction action);
    void buildProgress(const QString& message, int progressPercent);
    void buildOutput(const QString& line, bool isError);
    void buildFinished(const BuildResult& result);
    void statusChanged(BuildStatus status);
    void picoSdkValidationError(const QString& error);
    void messageParsed(const BuildParser::ParsedMessage& msg);

private slots:
    void onProcessOutput(const QString& line, bool isError);
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onProcessError(const QString& error);
    void onMessageParsed(const BuildParser::ParsedMessage& msg);
    void onProgressUpdated(int percent, const QString& message);

private:
    void runBuild(Project* project, BuildAction action);
    QString generateCMakeCommand(Project* project, BuildAction action) const;
    QString generateBuildCommand(BuildAction action) const;

    std::unique_ptr<BuildProcess> m_process;
    std::unique_ptr<BuildParser> m_parser;

    BuildStatus m_status = BuildStatus::Idle;
    BuildResult m_lastResult;
    Project* m_currentProject = nullptr;
    BuildAction m_currentAction = BuildAction::Build;

    // Configuration
    QString m_buildDir;
    QString m_cmakePath = "cmake";
    QString m_ninjaPath = "ninja";
    QString m_armGccPath = "arm-none-eabi-gcc";
    QString m_picoSdkPath;
    int m_buildJobs = 2;
    QString m_buildType = "Release";
    bool m_verbose = false;
    QStringList m_cmakeArgs;
};

} // namespace picolab