#include "buildmanager.h"
#include "buildprocess.h"
#include "buildparser.h"
#include "config.h"
#include "logger.h"
#include "paths.h"
#include "utils.h"
#include <QDir>
#include <QFileInfo>
#include <QDateTime>
#include <QFile>
#include <QProcess>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QCoreApplication>
#include <QStorageInfo>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(buildLog, "picolab.build")

namespace picolab {

BuildManager::BuildManager(QObject* parent)
    : QObject(parent) {
    m_process = std::make_unique<BuildProcess>();
    m_parser = std::make_unique<BuildParser>();

    connect(m_process.get(), &BuildProcess::outputReady,
            this, &BuildManager::onProcessOutput);
    connect(m_process.get(), &BuildProcess::finished,
            this, &BuildManager::onProcessFinished);
    connect(m_process.get(), &BuildProcess::errorOccurred,
            this, &BuildManager::onProcessError);

    connect(m_parser.get(), &BuildParser::messageParsed,
            this, &BuildManager::onMessageParsed);
    connect(m_parser.get(), &BuildParser::progressUpdated,
            this, &BuildManager::onProgressUpdated);
}

BuildManager::~BuildManager() {
    cancel();
}

void BuildManager::build(Project* project, BuildAction action) {
    if (isBuilding()) {
        LOG_WARNING("Build already in progress, ignoring new request");
        return;
    }

    if (!project) {
        emit buildFinished(BuildResult{BuildStatus::Failed, -1, "", "No project provided", 0, {}});
        return;
    }

    m_activeBuildDir = m_buildDir.isEmpty() ? project->buildDir() : m_buildDir;
    m_activeBuildTarget = project->activeBuildTarget();
    m_status = BuildStatus::Configuring;
    m_lastResult = BuildResult();
    m_lastResult.status = BuildStatus::Configuring;

    emit buildStarted(action);
    emit statusChanged(m_status);

    runBuild(project, action);
}

void BuildManager::cancel() {
    if (m_process) {
        m_process->terminate();
    }
    m_status = BuildStatus::Cancelled;
    emit statusChanged(m_status);
}

BuildManager::BuildStatus BuildManager::status() const {
    return m_status;
}

const BuildManager::BuildResult& BuildManager::lastResult() const {
    return m_lastResult;
}

bool BuildManager::isBuilding() const {
    return m_status == BuildStatus::Configuring ||
           m_status == BuildStatus::Building ||
           m_status == BuildStatus::Cleaning ||
           m_status == BuildStatus::Installing;
}

void BuildManager::setBuildDirectory(const QString& dir) {
    m_buildDir = dir;
}

QString BuildManager::buildDirectory() const {
    if (!m_activeBuildDir.isEmpty()) return m_activeBuildDir;
    if (!m_buildDir.isEmpty()) return m_buildDir;
    return Paths::buildsDir();
}

void BuildManager::setToolchain(const QString& cmake, const QString& ninja, const QString& armGcc) {
    if (!cmake.isEmpty()) m_cmakePath = cmake;
    if (!ninja.isEmpty()) m_ninjaPath = ninja;
    if (!armGcc.isEmpty()) m_armGccPath = armGcc;
}

bool BuildManager::setPicoSdkPath(const QString& path) {
    QString version, error;
    bool valid = validatePicoSdk(path, &version, &error);
    if (valid) {
        m_picoSdkPath = path;
        return true;
    } else {
        m_picoSdkPath.clear();
        emit picoSdkValidationError(error);
        return false;
    }
}

void BuildManager::setBuildJobs(int jobs) {
    m_buildJobs = qMax(1, jobs);
}

void BuildManager::setBuildType(const QString& type) {
    m_buildType = type;
}

void BuildManager::setVerbose(bool verbose) {
    m_verbose = verbose;
}

void BuildManager::addCmakeArg(const QString& arg) {
    if (!m_cmakeArgs.contains(arg)) {
        m_cmakeArgs.append(arg);
    }
}

QString BuildManager::findElfFile(const QString& targetName) const {
    QString buildDir = buildDirectory();
    QStringList candidates = {
        buildDir + "/" + targetName + ".elf",
        buildDir + "/src/" + targetName + ".elf",
        buildDir + "/" + targetName + "/" + targetName + ".elf"
    };

    for (const QString& path : candidates) {
        if (QFileInfo::exists(path)) return path;
    }

    // Search recursively
    QDir dir(buildDir);
    QStringList files = dir.entryList(QStringList() << "*.elf", QDir::Files, QDir::Name);
    for (const QString& file : files) {
        if (file.startsWith(targetName)) {
            return buildDir + "/" + file;
        }
    }

    return QString();
}

QString BuildManager::findUf2File(const QString& targetName) const {
    QString buildDir = buildDirectory();
    QStringList candidates = {
        buildDir + "/" + targetName + ".uf2",
        buildDir + "/src/" + targetName + ".uf2",
        buildDir + "/" + targetName + "/" + targetName + ".uf2"
    };

    for (const QString& path : candidates) {
        if (QFileInfo::exists(path)) return path;
    }

    // Search recursively
    QDir dir(buildDir);
    QStringList files = dir.entryList(QStringList() << "*.uf2", QDir::Files, QDir::Name);
    for (const QString& file : files) {
        if (file.startsWith(targetName)) {
            return buildDir + "/" + file;
        }
    }

    return QString();
}

QStringList BuildManager::findAllArtifacts() const {
    QStringList artifacts;
    QString buildDir = buildDirectory();

    QDir dir(buildDir);
    QStringList filters = {"*.elf", "*.uf2", "*.bin", "*.hex", "*.map"};
    QStringList files = dir.entryList(filters, QDir::Files | QDir::NoDotAndDotDot, QDir::Name);

    for (const QString& file : files) {
        artifacts.append(buildDir + "/" + file);
    }

    return artifacts;
}

void BuildManager::runBuild(Project* project, BuildAction action) {
    QString buildDir = buildDirectory();
    QDir().mkpath(buildDir);

    QString cmakeCmd = generateCMakeCommand(project, action);
    QString buildCmd = generateBuildCommand(action);

    LOG_INFO_F("Build directory: %s", qPrintable(buildDir));
    LOG_INFO_F("CMake command: %s", qPrintable(cmakeCmd));
    LOG_INFO_F("Build command: %s", qPrintable(buildCmd));

    m_process->setWorkingDirectory(buildDir);

    if (action == BuildAction::Clean) {
        m_status = BuildStatus::Cleaning;
        emit statusChanged(m_status);
        m_process->start(m_cmakePath, {"--build", ".", "--target", "clean"});
    } else if (action == BuildAction::Configure) {
        m_process->start("sh", {"-c", cmakeCmd});
    } else {
        // Configure first, then build
        m_process->start("sh", {"-c", cmakeCmd + " && " + buildCmd});
    }
}

QString BuildManager::generateCMakeCommand(Project* project, BuildAction action) const {
    QStringList args;

    args << "-S" << project->projectDir();
    args << "-B" << buildDirectory();
    args << "-G" << "Ninja";

    // Build type
    args << "-DCMAKE_BUILD_TYPE=" + m_buildType;

    // Pico SDK path
    QString sdkPath = m_picoSdkPath;
    if (sdkPath.isEmpty() && project) {
        sdkPath = project->picoSdkPath();
    }
    if (sdkPath.isEmpty()) {
        sdkPath = Config::instance().buildSettings().picoSdkPath;
    }
    if (!sdkPath.isEmpty()) {
        args << "-DPICO_SDK_PATH=" + sdkPath;
    }

    // ARM GCC toolchain
    const auto compilerPath = [](const QString& name) {
        const QString resolved = QStandardPaths::findExecutable(name);
        QString path = resolved.isEmpty() ? name : resolved;
        return "'" + path.replace("'", "'\\''") + "'";
    };
    args << "-DCMAKE_C_COMPILER=" + compilerPath(m_armGccPath);
    QString cxxCompiler = m_armGccPath;
    cxxCompiler.replace("gcc", "g++");
    args << "-DCMAKE_CXX_COMPILER=" + compilerPath(cxxCompiler);

    // Custom args
    for (const QString& arg : m_cmakeArgs) {
        args << arg;
    }

    // Add project-specific CMake args
    if (project) {
        for (const QString& arg : Config::instance().buildSettings().customCmakeArgs) {
            args << arg;
        }
    }

    return m_cmakePath + " " + args.join(" ");
}

QString BuildManager::generateBuildCommand(BuildAction action) const {
    QStringList args;

    args << "--build" << buildDirectory();
    args << "-j" << QString::number(m_buildJobs);

    if (m_verbose) {
        args << "-v";
    }

    if (action == BuildAction::Install) {
        args << "--target" << "install";
    }

    return m_cmakePath + " " + args.join(" ");
}

void BuildManager::onProcessOutput(const QString& line, bool isError) {
    if (m_parser) {
        m_parser->parseLine(line, isError);
    }
    emit buildOutput(line, isError);
}

void BuildManager::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus) {
    m_lastResult.exitCode = exitCode;
    m_lastResult.durationMs = 0; // Would track from start time

    // Collect artifacts
    if (!m_activeBuildDir.isEmpty()) {
        const QString targetName = m_activeBuildTarget;
        if (!targetName.isEmpty()) {
            QString elf = findElfFile(targetName);
            QString uf2 = findUf2File(targetName);
            if (!elf.isEmpty()) m_lastResult.artifacts.append(elf);
            if (!uf2.isEmpty()) m_lastResult.artifacts.append(uf2);
        }
        m_lastResult.artifacts += findAllArtifacts();
    }

    m_activeBuildDir.clear();
    m_activeBuildTarget.clear();

    if (exitStatus == QProcess::NormalExit && exitCode == 0) {
        m_status = BuildStatus::Success;
        m_lastResult.status = BuildStatus::Success;
        LOG_INFO("Build completed successfully");
    } else {
        m_status = BuildStatus::Failed;
        m_lastResult.status = BuildStatus::Failed;
        LOG_ERROR_F("Build failed with exit code %d", exitCode);
    }

    emit statusChanged(m_status);
    emit buildFinished(m_lastResult);
}

void BuildManager::onProcessError(const QString& error) {
    m_lastResult.errorOutput += error + "\n";
    LOG_ERROR_F("Build process error: %s", qPrintable(error));
}

void BuildManager::onMessageParsed(const BuildParser::ParsedMessage& msg) {
    emit messageParsed(msg);
}

void BuildManager::onProgressUpdated(int percent, const QString& message) {
    emit buildProgress(message, percent);
}

// Pico SDK Management
QString BuildManager::autoDetectPicoSdkPath() {
    // Common installation locations
    QStringList candidates;
    candidates << "/opt/pico-sdk"
               << "/usr/local/pico-sdk"
               << QCoreApplication::applicationDirPath() + "/../pico-sdk"
               << Paths::dataDir() + "/pico-sdk"
               << qEnvironmentVariable("PICO_SDK_PATH")
               << qEnvironmentVariable("PICO_SDK");

    for (const QString& path : candidates) {
        if (!path.isEmpty() && validatePicoSdk(path)) {
            return QDir::cleanPath(path);
        }
    }

    return QString();
}

bool BuildManager::validatePicoSdk(const QString& sdkPath, QString* version, QString* error) {
    QDir dir(sdkPath);
    if (!dir.exists()) {
        if (error) *error = "Directory does not exist: " + sdkPath;
        return false;
    }

    // Check for required files
    QStringList requiredFiles = {
        "pico_sdk_init.cmake",
        "pico_sdk_version.cmake",
        "external/pico_sdk_import.cmake"
    };

    for (const QString& file : requiredFiles) {
        if (!QFile::exists(sdkPath + "/" + file)) {
            if (error) *error = "Missing required file: " + file;
            return false;
        }
    }

    // Check for source directories
    QStringList requiredDirs = {
        "src/common",
        "src/rp2_common",
        "src/rp2040",
        "src/rp2350"
    };

    for (const QString& d : requiredDirs) {
        if (!dir.exists(d)) {
            if (error) *error = "Missing required directory: " + d;
            return false;
        }
    }

    // Get version
    QString ver = getPicoSdkVersion(sdkPath);
    if (version) *version = ver;

    // Check minimum version (2.0.0)
    QRegularExpression re(R"((\d+)\.(\d+)\.(\d+))");
    QRegularExpressionMatch match = re.match(ver);
    if (match.hasMatch()) {
        int major = match.captured(1).toInt();
        int minor = match.captured(2).toInt();
        // int patch = match.captured(3).toInt(); // unused
        (void)match;
        if (major < 2 || (major == 2 && minor < 0)) {
            if (error) *error = QString("Pico SDK version %1 is too old (minimum 2.0.0)").arg(ver);
            return false;
        }
    }

    return true;
}

QString BuildManager::getPicoSdkVersion(const QString& sdkPath) {
    // Returns an empty string when the version cannot be determined
    // (missing SDK or unparsable version file).
    QString versionFile = sdkPath + "/pico_sdk_version.cmake";
    QFile file(versionFile);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }

    QString content = file.readAll();
    file.close();

    QRegularExpression re(R"(PICO_SDK_VERSION_STRING\s+\"(\d+\.\d+\.\d+))");
    QRegularExpressionMatch match = re.match(content);
    if (match.hasMatch()) {
        return match.captured(1);
    }

    // Fallback: try to parse individual components
    int major = 0, minor = 0, patch = 0;
    QRegularExpression reMajor(R"(PICO_SDK_VERSION_MAJOR\s+(\d+))");
    QRegularExpressionMatch m = reMajor.match(content);
    if (m.hasMatch()) major = m.captured(1).toInt();

    QRegularExpression reMinor(R"(PICO_SDK_VERSION_MINOR\s+(\d+))");
    m = reMinor.match(content);
    if (m.hasMatch()) minor = m.captured(1).toInt();

    QRegularExpression rePatch(R"(PICO_SDK_VERSION_REVISION\s+(\d+))");
    m = rePatch.match(content);
    if (m.hasMatch()) patch = m.captured(1).toInt();

    if (major > 0 || minor > 0 || patch > 0) {
        return QString("%1.%2.%3").arg(major).arg(minor).arg(patch);
    }

    return QString();
}

QString BuildManager::generatePicoSdkImportCmake(const QString& sdkPath, const QString& projectDir) {
    Q_UNUSED(projectDir);
    QString result = R"(# Pico SDK Import - Generated by PicoLab
# This file allows using Pico SDK without setting PICO_SDK_PATH environment variable

if(NOT DEFINED PICO_SDK_PATH)
    set(PICO_SDK_PATH )";
    result += quotePathStatic(sdkPath);
    result += R"( CACHE PATH "Path to Pico SDK")
endif()

if(NOT EXISTS "${PICO_SDK_PATH}/pico_sdk_init.cmake")
    message(FATAL_ERROR "Pico SDK not found at ${PICO_SDK_PATH}. Please set PICO_SDK_PATH or configure in PicoLab settings.")
endif()

include("${PICO_SDK_PATH}/pico_sdk_init.cmake")
)";
    return result;
}

QString BuildManager::quotePathStatic(const QString& path) {
    QString result = path;
    result.replace("\\", "/");
    if (result.contains(' ') || result.contains('"')) {
        result.replace("\"", "\\\"");
        return "\"" + result + "\"";
    }
    return result;
}

// Flash/Upload Implementation
QString BuildManager::autoDetectPicotoolPath() {
    // Common locations for picotool
    QStringList candidates = {
        "/usr/local/bin/picotool",
        "/usr/bin/picotool",
        QCoreApplication::applicationDirPath() + "/../picotool",
        qEnvironmentVariable("PICOTOOL_PATH")
    };

    for (const QString& path : candidates) {
        if (!path.isEmpty() && QFileInfo::exists(path) && QFileInfo(path).isExecutable()) {
            return QDir::cleanPath(path);
        }
    }

    // Fall back to whatever is on PATH (works on any user's machine)
    QString fromPath = QStandardPaths::findExecutable("picotool");
    if (!fromPath.isEmpty()) {
        return fromPath;
    }

    return QString();
}

QList<BuildManager::EnvironmentItem> BuildManager::checkEnvironment(
        const QString& picoSdkPath, const QString& armGccPath,
        const QString& cmakePath, const QString& ninjaPath) {
    QList<EnvironmentItem> items;

    // Pico SDK
    EnvironmentItem sdk;
    sdk.name = "Pico SDK";
    const QString sdkPath = picoSdkPath.isEmpty() ? autoDetectPicoSdkPath() : picoSdkPath;
    QString version, error;
    if (!sdkPath.isEmpty() && validatePicoSdk(sdkPath, &version, &error)) {
        sdk.ok = true;
        sdk.detail = version.isEmpty() ? sdkPath : (version + " - " + sdkPath);
    } else {
        sdk.ok = false;
        sdk.detail = error.isEmpty()
                ? "not found - clone https://github.com/raspberrypi/pico-sdk and set the path"
                : error;
    }
    items.append(sdk);

    auto addExecutable = [&items](const QString& name, const QString& requested,
                                  const QString& fallback, const QString& hint) {
        EnvironmentItem item;
        item.name = name;
        const QString probe = requested.isEmpty() ? fallback : requested;
        QString found;
        if (QFileInfo::exists(probe) && QFileInfo(probe).isExecutable()) {
            found = QDir::cleanPath(probe);
        } else {
            found = QStandardPaths::findExecutable(probe);
        }
        if (!found.isEmpty()) {
            item.ok = true;
            item.detail = found;
        } else {
            item.ok = false;
            item.detail = hint;
        }
        items.append(item);
    };

    addExecutable("ARM GCC (arm-none-eabi-gcc)", armGccPath, "arm-none-eabi-gcc",
                  "not found - install the GNU Arm Embedded toolchain (gcc-arm-none-eabi)");
    addExecutable("CMake", cmakePath, "cmake",
                  "not found - install cmake (needed to build firmware)");
    addExecutable("Ninja", ninjaPath, "ninja",
                  "not found - install ninja-build (used by the project generator)");

    // picotool (flash over USB); optional - UF2 drag-and-drop works without it
    EnvironmentItem picotool;
    picotool.name = "picotool";
    const QString picotoolPath = autoDetectPicotoolPath();
    if (!picotoolPath.isEmpty()) {
        picotool.ok = true;
        picotool.detail = picotoolPath;
    } else {
        picotool.ok = false;
        picotool.detail = "not found - optional, needed to flash over USB (BOOTSEL mode)";
    }
    items.append(picotool);

    return items;
}

bool BuildManager::flashViaUf2(const QString& uf2Path, QString* error) {
    if (!QFileInfo::exists(uf2Path)) {
        if (error) *error = "UF2 file not found: " + uf2Path;
        return false;
    }

    // Find RPI-RP2 mount point (Pico in bootloader mode) - cross-platform
    // Use QStorageInfo to enumerate all mounted volumes
    QString targetMount;
    const auto volumes = QStorageInfo::mountedVolumes();
    for (const QStorageInfo& vol : volumes) {
        if (vol.isValid() && vol.isReady() && !vol.rootPath().isEmpty()) {
            QString infoPath = vol.rootPath() + "/INFO_UF2.TXT";
            if (QFileInfo::exists(infoPath)) {
                targetMount = vol.rootPath();
                break;
            }
        }
    }

    if (targetMount.isEmpty()) {
        if (error) *error = "No Pico in bootloader mode found (RPI-RP2 not mounted). Hold BOOTSEL while connecting USB.";
        return false;
    }

    // Copy UF2 file to mount point
    QString destPath = targetMount + "/" + QFileInfo(uf2Path).fileName();
    if (!QFile::copy(uf2Path, destPath)) {
        if (error) *error = "Failed to copy UF2 to " + targetMount;
        return false;
    }

    // Sync to ensure write completes
    QProcess syncProc;
    syncProc.start("sync");
    syncProc.waitForFinished(5000);

    // Verify copy by comparing file sizes
    QFileInfo srcInfo(uf2Path);
    QFileInfo destInfo(destPath);
    if (srcInfo.size() != destInfo.size()) {
        if (error) *error = "UF2 copy verification failed: size mismatch (source=" + QString::number(srcInfo.size()) + ", dest=" + QString::number(destInfo.size()) + ")";
        return false;
    }

    return true;
}

bool BuildManager::flashViaPicotool(const QString& elfPath, QString* error) {
    QString picotool = autoDetectPicotoolPath();
    if (picotool.isEmpty()) {
        if (error) *error = "picotool not found. Install Pico SDK examples or set PICOTOOL_PATH.";
        return false;
    }

    if (!QFileInfo::exists(elfPath)) {
        if (error) *error = "ELF file not found: " + elfPath;
        return false;
    }

    QProcess process;
    process.start(picotool, {"load", "-v", elfPath});
    if (!process.waitForStarted(5000)) {
        if (error) *error = "Failed to start picotool";
        return false;
    }

    if (!process.waitForFinished(30000)) {
        process.kill();
        process.waitForFinished(1000);
        if (error) *error = "picotool load timed out";
        return false;
    }

    if (process.exitCode() != 0) {
        QString err = QString::fromUtf8(process.readAllStandardError());
        if (error) *error = "picotool load failed: " + err.trimmed();
        return false;
    }

    return true;
}

QList<BuildManager::DeviceInfo> BuildManager::listDevices(QString* error) {
    QList<DeviceInfo> devices;
    QString picotool = autoDetectPicotoolPath();

    if (picotool.isEmpty()) {
        if (error) *error = "picotool not found";
        return devices;
    }

    QProcess process;
    process.start(picotool, {"info", "-a"});
    if (!process.waitForStarted(5000)) {
        if (error) *error = "Failed to start picotool";
        return devices;
    }

    if (!process.waitForFinished(10000)) {
        process.kill();
        process.waitForFinished(1000);
        if (error) *error = "picotool info timed out";
        return devices;
    }

    QString output = QString::fromUtf8(process.readAllStandardOutput());

    // Parse output for device info
    // picotool info output format varies, but typically shows device info
    DeviceInfo info;
    info.serial = "unknown";
    info.boardId = "unknown";
    info.flashSize = "unknown";
    info.version = "unknown";

    // Simple parsing - in reality would need more robust parsing
    if (output.contains("RP2040") || output.contains("RP2350")) {
        info.boardId = output.contains("RP2350") ? "RP2350" : "RP2040";
        info.isBootloader = output.contains("bootloader") || output.contains("BOOTSEL");
        devices.append(info);
    }

    return devices;
}

bool BuildManager::verifyFlash(const QString& elfPath, QString* error) {
    QString picotool = autoDetectPicotoolPath();
    if (picotool.isEmpty()) {
        if (error) *error = "picotool not found";
        return false;
    }

    QProcess process;
    process.start(picotool, {"verify", elfPath});
    if (!process.waitForStarted(5000)) {
        if (error) *error = "Failed to start picotool";
        return false;
    }

    if (!process.waitForFinished(30000)) {
        process.kill();
        process.waitForFinished(1000);
        if (error) *error = "picotool verify timed out";
        return false;
    }

    if (process.exitCode() != 0) {
        QString err = QString::fromUtf8(process.readAllStandardError());
        if (error) *error = "picotool verify failed: " + err.trimmed();
        return false;
    }

    return true;
}

// Size Report
QString BuildManager::SizeReport::toString() const {
    QString result = "=== Size Report ===\n";
    double flashPct = flashTotal > 0 ? (double)flashUsed / flashTotal * 100.0 : 0.0;
    double ramPct = ramTotal > 0 ? (double)ramUsed / ramTotal * 100.0 : 0.0;
    double xipPct = xipRamTotal > 0 ? (double)xipRamUsed / xipRamTotal * 100.0 : 0.0;

    result += QString("Flash:  %1 / %2 bytes (%3%)\n")
        .arg(utils::formatBytes(flashUsed))
        .arg(utils::formatBytes(flashTotal))
        .arg(flashPct, 0, 'f', 1);
    result += QString("RAM:    %1 / %2 bytes (%3%)\n")
        .arg(utils::formatBytes(ramUsed))
        .arg(utils::formatBytes(ramTotal))
        .arg(ramPct, 0, 'f', 1);
    result += QString("XIP RAM: %1 / %2 bytes (%3%)\n")
        .arg(utils::formatBytes(xipRamUsed))
        .arg(utils::formatBytes(xipRamTotal))
        .arg(xipPct, 0, 'f', 1);
    return result;
}

BuildManager::SizeReport BuildManager::parseSizeReport(const QString& buildDir, const QString& targetName) {
    SizeReport report;
    QString mapFile = buildDir + "/" + targetName + ".elf.map";
    QString elfFile = buildDir + "/" + targetName + ".elf";

    // Try to parse .map file first
    if (QFileInfo::exists(mapFile)) {
        QFile file(mapFile);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream stream(&file);
            QString content = stream.readAll();
            file.close();

            // Parse memory configuration section
            QRegularExpression memRe(R"(^\s*(\w+)\s+(0x[0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+)\s+\w+)", QRegularExpression::MultilineOption);
            QRegularExpressionMatchIterator it = memRe.globalMatch(content);

            while (it.hasNext()) {
                QRegularExpressionMatch match = it.next();
                QString name = match.captured(1);
                QString origin = match.captured(2);
                QString length = match.captured(3);
                bool ok1, ok2;
                qint64 orig = origin.toLongLong(&ok1, 16);
                qint64 len = length.toLongLong(&ok2, 16);

                if (ok1 && ok2) {
                    if (name == "FLASH") {
                        report.flashTotal = len;
                    } else if (name == "RAM") {
                        report.ramTotal = len;
                    } else if (name == "XIP_RAM") {
                        report.xipRamTotal = len;
                    }
                }
            }

            // Parse section sizes
            QRegularExpression sectionRe(R"(^\s*\.(\w+)\s+(0x[0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+))", QRegularExpression::MultilineOption);
            it = sectionRe.globalMatch(content);
            qint64 textSize = 0, dataSize = 0, bssSize = 0, rodataSize = 0;

            while (it.hasNext()) {
                QRegularExpressionMatch match = it.next();
                QString section = match.captured(1);
                QString origin = match.captured(2);
                QString size = match.captured(3);
                bool ok;
                qint64 sz = size.toLongLong(&ok, 16);

                if (ok) {
                    if (section == "text" || section == "rodata" || section == "init" || section == "fini") {
                        textSize += sz;
                    } else if (section == "data" || section == "sdata" || section == "sdata2") {
                        dataSize += sz;
                    } else if (section == "bss" || section == "sbss" || section == "sbss2" || section == "COMMON") {
                        bssSize += sz;
                    }
                }
            }

            report.flashUsed = textSize + dataSize + rodataSize;
            report.ramUsed = dataSize + bssSize;
        }
    }

    // Fallback: use arm-none-eabi-size on ELF file
    if (report.flashUsed == 0 && report.ramUsed == 0 && QFileInfo::exists(elfFile)) {
        QProcess process;
        process.start("arm-none-eabi-size", {"-A", elfFile});
        if (process.waitForStarted(5000) && process.waitForFinished(10000)) {
            QString output = QString::fromUtf8(process.readAllStandardOutput());
            QRegularExpression sizeRe(R"(^\s*(\w+)\s+(\d+))", QRegularExpression::MultilineOption);
            QRegularExpressionMatchIterator it = sizeRe.globalMatch(output);
            qint64 textSize = 0, dataSize = 0, bssSize = 0;

            while (it.hasNext()) {
                QRegularExpressionMatch match = it.next();
                QString section = match.captured(1);
                bool ok;
                qint64 sz = match.captured(2).toLongLong(&ok);
                if (ok) {
                    if (section == ".text" || section == ".rodata" || section == ".init" || section == ".fini" ||
                        section == ".ARM.exidx" || section == ".ARM.extab") {
                        textSize += sz;
                    } else if (section == ".data" || section == ".sdata" || section == ".sdata2") {
                        dataSize += sz;
                    } else if (section == ".bss" || section == ".sbss" || section == ".sbss2" || section == "COMMON") {
                        bssSize += sz;
                    }
                }
            }

            report.flashUsed = textSize + dataSize;
            report.ramUsed = dataSize + bssSize;
        }
    }

    // Validate parsed results
    if (report.flashUsed == 0 && report.ramUsed == 0) {
        qCWarning(buildLog) << "Size report parsing failed: flashUsed=0, ramUsed=0. .map file:" << mapFile << " ELF file:" << elfFile;
        // Don't fail silently - log warning so user knows
    } else if (report.flashTotal == 0 || report.ramTotal == 0) {
        qCWarning(buildLog) << "Size report missing memory totals (FLASH/RAM in .map). Used: flash=" << report.flashUsed << " ram=" << report.ramUsed;
    }

    return report;
}

} // namespace picolab
