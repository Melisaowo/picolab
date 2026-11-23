#pragma once

#include <QString>
#include <QStringList>
#include <QByteArray>
#include <QFile>
#include <QDir>
#include <QProcess>
#include <QRegularExpression>
#include <optional>
#include <functional>

namespace picolab {

namespace utils {

// String utilities
QStringList splitLines(const QString& text, bool keepEmpty = false);
QString trim(const QString& str);
QString toKebabCase(const QString& str);
QString toPascalCase(const QString& str);
QString toSnakeCase(const QString& str);
QString escapeHtml(const QString& str);
QString escapeJson(const QString& str);

// File utilities
bool readFile(const QString& path, QString& content);
bool writeFile(const QString& path, const QString& content, bool createDirs = true);
bool copyFile(const QString& src, const QString& dst, bool overwrite = false);
bool removeFile(const QString& path);
qint64 fileSize(const QString& path);
QString fileExtension(const QString& path);
QString fileName(const QString& path);
QString fileBaseName(const QString& path);
QString parentDir(const QString& path);
bool isAbsolutePath(const QString& path);
QString resolvePath(const QString& base, const QString& relative);

// Process utilities
struct ProcessResult {
    int exitCode = -1;
    QString stdoutOutput;
    QString stderrOutput;
    bool timedOut = false;
};

ProcessResult runProcess(const QString& program, const QStringList& arguments,
    const QString& workingDir = QString(),
    int timeoutMs = 30000,
    const std::function<void(const QString&)>& stdoutCallback = nullptr,
    const std::function<void(const QString&)>& stderrCallback = nullptr);

ProcessResult runShellCommand(const QString& command,
    const QString& workingDir = QString(),
    int timeoutMs = 30000);

// JSON utilities
std::optional<QJsonDocument> parseJson(const QString& json, QString* error = nullptr);
QString jsonToString(const QJsonDocument& doc, bool compact = false);

// Version utilities
struct Version {
    int major = 0;
    int minor = 0;
    int patch = 0;
    QString suffix; // e.g., "alpha", "beta", "rc1"

    bool isValid() const;
    QString toString() const;
    static std::optional<Version> fromString(const QString& str);
    bool operator<(const Version& other) const;
    bool operator==(const Version& other) const;
    bool operator!=(const Version& other) const;
};

// Path utilities
QStringList findFiles(const QString& dir, const QStringList& nameFilters,
    QDir::Filters filters = QDir::Files | QDir::NoDotAndDotDot,
    bool recursive = true);

// Time utilities
QString formatDuration(qint64 milliseconds);
QString formatBytes(qint64 bytes);

// System utilities
QString cpuArchitecture();
int cpuCoreCount();
qint64 totalMemory();
qint64 availableMemory();
QString osName();
QString osVersion();

// Error handling
class Result {
public:
    Result() = default;
    Result(const QString& error) : m_error(error) {}
    Result(QString&& error) : m_error(std::move(error)) {}

    bool ok() const { return m_error.isEmpty(); }
    const QString& error() const { return m_error; }
    explicit operator bool() const { return ok(); }

private:
    QString m_error;
};

template<typename T>
class ResultValue {
public:
    ResultValue() = default;
    ResultValue(const T& value) : m_value(value), m_hasValue(true) {}
    ResultValue(T&& value) : m_value(std::move(value)), m_hasValue(true) {}
    ResultValue(const QString& error) : m_error(error) {}

    bool ok() const { return m_hasValue && m_error.isEmpty(); }
    const QString& error() const { return m_error; }
    const T& value() const { return m_value; }
    T& value() { return m_value; }
    const T* operator->() const { return &m_value; }
    T* operator->() { return &m_value; }
    explicit operator bool() const { return ok(); }

private:
    T m_value;
    bool m_hasValue = false;
    QString m_error;
};

} // namespace utils

} // namespace picolab