#include "utils.h"
#include "logger.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFileInfo>
#include <QDirIterator>
#include <QProcess>
#include <QSysInfo>
#include <QThread>
#include <QOperatingSystemVersion>
#include <algorithm>

namespace picolab {
namespace utils {

QStringList splitLines(const QString& text, bool keepEmpty) {
    QStringList lines = text.split('\n', keepEmpty ? Qt::KeepEmptyParts : Qt::SkipEmptyParts);
    for (QString& line : lines) {
        if (line.endsWith('\r')) {
            line.chop(1);
        }
    }
    return lines;
}

QString trim(const QString& str) {
    return str.trimmed();
}

QString toKebabCase(const QString& str) {
    QString result = str;
    // Insert separator before uppercase letters (camelCase/PascalCase)
    result.replace(QRegularExpression("([a-z0-9])([A-Z])"), "\\1-\\2");
    // Replace non-alphanumeric with separator
    result.replace(QRegularExpression("[^a-zA-Z0-9]+"), "-");
    result = result.toLower();
    result.remove(QRegularExpression("^-|-$"));
    return result;
}

QString toPascalCase(const QString& str) {
    QString result = str;
    QStringList parts = result.split(QRegularExpression("[^a-zA-Z0-9]+"), Qt::SkipEmptyParts);
    for (QString& part : parts) {
        if (!part.isEmpty()) {
            part[0] = part[0].toUpper();
        }
    }
    return parts.join("");
}

QString toSnakeCase(const QString& str) {
    QString result = str;
    // Insert separator before uppercase letters (camelCase/PascalCase)
    result.replace(QRegularExpression("([a-z0-9])([A-Z])"), "\\1_\\2");
    // Replace non-alphanumeric with separator
    result.replace(QRegularExpression("[^a-zA-Z0-9]+"), "_");
    result = result.toLower();
    result.remove(QRegularExpression("^_|_$"));
    return result;
}

QString escapeHtml(const QString& str) {
    QString result = str;
    result.replace("&", "&amp;");
    result.replace("<", "&lt;");
    result.replace(">", "&gt;");
    result.replace("\"", "&quot;");
    result.replace("'", "&#39;");
    return result;
}

QString escapeJson(const QString& str) {
    QString result = str;
    result.replace("\\", "\\\\");
    result.replace("\"", "\\\"");
    result.replace("\n", "\\n");
    result.replace("\r", "\\r");
    result.replace("\t", "\\t");
    result.replace("\b", "\\b");
    result.replace("\f", "\\f");
    return result;
}

bool readFile(const QString& path, QString& content) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        LOG_ERROR_F("Failed to open file for reading: %s", qPrintable(path));
        return false;
    }
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    content = stream.readAll();
    return true;
}

bool writeFile(const QString& path, const QString& content, bool createDirs) {
    if (createDirs) {
        QFileInfo info(path);
        QDir().mkpath(info.absolutePath());
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        LOG_ERROR_F("Failed to open file for writing: %s", qPrintable(path));
        return false;
    }
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << content;
    return true;
}

bool copyFile(const QString& src, const QString& dst, bool overwrite) {
    QFileInfo dstInfo(dst);
    QDir().mkpath(dstInfo.absolutePath());
    if (QFile::exists(dst) && !overwrite) {
        return false;
    }
    return QFile::copy(src, dst);
}

bool removeFile(const QString& path) {
    if (!QFile::exists(path)) {
        return true;
    }
    return QFile::remove(path);
}

qint64 fileSize(const QString& path) {
    QFileInfo info(path);
    return info.size();
}

QString fileExtension(const QString& path) {
    QFileInfo info(path);
    return info.suffix().toLower();
}

QString fileName(const QString& path) {
    QFileInfo info(path);
    return info.fileName();
}

QString fileBaseName(const QString& path) {
    QFileInfo info(path);
    return info.baseName();
}

QString parentDir(const QString& path) {
    QFileInfo info(path);
    return info.absolutePath();
}

bool isAbsolutePath(const QString& path) {
    return QDir::isAbsolutePath(path);
}

QString resolvePath(const QString& base, const QString& relative) {
    if (isAbsolutePath(relative)) {
        return QDir::cleanPath(relative);
    }
    return QDir::cleanPath(base + "/" + relative);
}

ProcessResult runProcess(const QString& program, const QStringList& arguments,
    const QString& workingDir, int timeoutMs,
    const std::function<void(const QString&)>& stdoutCallback,
    const std::function<void(const QString&)>& stderrCallback) {

    ProcessResult result;
    QProcess process;

    if (!workingDir.isEmpty()) {
        process.setWorkingDirectory(workingDir);
    }

    process.start(program, arguments);

    if (!process.waitForStarted(5000)) {
        result.exitCode = -1;
        result.stderrOutput = "Failed to start process: " + program;
        return result;
    }

    QString stdoutBuffer;
    QString stderrBuffer;

    auto readStdout = [&]() {
        QString output = QString::fromUtf8(process.readAllStandardOutput());
        stdoutBuffer += output;
        if (stdoutCallback) stdoutCallback(output);
    };

    auto readStderr = [&]() {
        QString output = QString::fromUtf8(process.readAllStandardError());
        stderrBuffer += output;
        if (stderrCallback) stderrCallback(output);
    };

    while (process.state() == QProcess::Running) {
        if (!process.waitForReadyRead(100)) {
            if (process.waitForFinished(timeoutMs)) {
                break;
            } else {
                process.kill();
                process.waitForFinished(1000);
                result.timedOut = true;
                break;
            }
        }
        readStdout();
        readStderr();
    }

    // Read any remaining output
    readStdout();
    readStderr();

    result.exitCode = process.exitCode();
    result.stdoutOutput = stdoutBuffer;
    result.stderrOutput = stderrBuffer;

    return result;
}

ProcessResult runShellCommand(const QString& command, const QString& workingDir, int timeoutMs) {
    #ifdef Q_OS_WIN
    return runProcess("cmd.exe", {"/c", command}, workingDir, timeoutMs);
    #else
    return runProcess("sh", {"-c", command}, workingDir, timeoutMs);
    #endif
}

std::optional<QJsonDocument> parseJson(const QString& json, QString* error) {
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error) *error = parseError.errorString();
        return std::nullopt;
    }
    return doc;
}

QString jsonToString(const QJsonDocument& doc, bool compact) {
    return QString::fromUtf8(doc.toJson(compact ? QJsonDocument::Compact : QJsonDocument::Indented));
}

bool Version::isValid() const {
    return major >= 0 && minor >= 0 && patch >= 0;
}

QString Version::toString() const {
    QString result = QString("%1.%2.%3").arg(major).arg(minor).arg(patch);
    if (!suffix.isEmpty()) {
        result += "-" + suffix;
    }
    return result;
}

std::optional<Version> Version::fromString(const QString& str) {
    Version v;
    QRegularExpression re(R"(^(\d+)\.(\d+)\.(\d+)(?:-([a-zA-Z0-9.+-]+))?$)");
    QRegularExpressionMatch match = re.match(str);
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    v.major = match.captured(1).toInt();
    v.minor = match.captured(2).toInt();
    v.patch = match.captured(3).toInt();
    v.suffix = match.captured(4);
    return v;
}

bool Version::operator<(const Version& other) const {
    if (major != other.major) return major < other.major;
    if (minor != other.minor) return minor < other.minor;
    if (patch != other.patch) return patch < other.patch;
    return suffix < other.suffix;
}

bool Version::operator==(const Version& other) const {
    return major == other.major && minor == other.minor && patch == other.patch && suffix == other.suffix;
}

bool Version::operator!=(const Version& other) const {
    return !(*this == other);
}

QStringList findFiles(const QString& dir, const QStringList& nameFilters,
    QDir::Filters filters, bool recursive) {
    QStringList results;
    QDirIterator it(dir, nameFilters, filters,
        recursive ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
    while (it.hasNext()) {
        it.next();
        results.append(it.filePath());
    }
    return results;
}

QString formatDuration(qint64 milliseconds) {
    if (milliseconds < 1000) {
        return QString("%1 ms").arg(milliseconds);
    }
    qint64 seconds = milliseconds / 1000;
    if (seconds < 60) {
        return QString("%1 s").arg(seconds);
    }
    qint64 minutes = seconds / 60;
    seconds %= 60;
    if (minutes < 60) {
        return QString("%1 min %2 s").arg(minutes).arg(seconds);
    }
    qint64 hours = minutes / 60;
    minutes %= 60;
    return QString("%1 h %2 min").arg(hours).arg(minutes);
}

QString formatBytes(qint64 bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    int unit = 0;
    double size = bytes;
    while (size >= 1024 && unit < 4) {
        size /= 1024;
        unit++;
    }
    return QString("%1 %2").arg(size, 0, 'f', unit == 0 ? 0 : 1).arg(units[unit]);
}

QString cpuArchitecture() {
    return QSysInfo::currentCpuArchitecture();
}

int cpuCoreCount() {
    return QThread::idealThreadCount();
}

qint64 totalMemory() {
    // Linux-specific: read from /proc/meminfo
    QFile file("/proc/meminfo");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream stream(&file);
        while (!stream.atEnd()) {
            QString line = stream.readLine();
            if (line.startsWith("MemTotal:")) {
                QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
                if (parts.size() >= 2) {
                    return parts[1].toLongLong() * 1024; // Convert from KB to bytes
                }
            }
        }
    }
    return -1;
}

qint64 availableMemory() {
    QFile file("/proc/meminfo");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream stream(&file);
        while (!stream.atEnd()) {
            QString line = stream.readLine();
            if (line.startsWith("MemAvailable:")) {
                QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
                if (parts.size() >= 2) {
                    return parts[1].toLongLong() * 1024; // Convert from KB to bytes
                }
            }
        }
    }
    return -1;
}

QString osName() {
    return QSysInfo::prettyProductName();
}

QString osVersion() {
    return QSysInfo::kernelVersion();
}

} // namespace utils
} // namespace picolab