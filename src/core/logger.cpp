#include "logger.h"
#include "paths.h"
#include <QDir>
#include <QStandardPaths>
#include <QCoreApplication>
#include <cstdio>

namespace picolab {

static std::unique_ptr<Logger> s_instance;
static bool s_initialized = false;

Logger& Logger::instance() {
    if (!s_instance) {
        s_instance = std::make_unique<Logger>();
    }
    return *s_instance;
}

void Logger::initialize(const QString& logDir, LogLevel level) {
    if (s_initialized) {
        return; // Already initialized, don't reinitialize
    }
    if (s_instance) {
        // Instance exists but somehow not marked initialized - clean up first
        s_instance.reset();
    }

    QString dir = logDir;
    if (dir.isEmpty()) {
        dir = Paths::logsDir();
    }

    QDir().mkpath(dir);
    QString logFile = dir + "/picolab-" + QDateTime::currentDateTime().toString("yyyy-MM-dd") + ".log";

    s_instance = std::make_unique<Logger>();
    s_instance->m_logFile = std::make_unique<QFile>(logFile);
    if (s_instance->m_logFile->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        s_instance->m_logStream = std::make_unique<QTextStream>(s_instance->m_logFile.get());
        s_instance->m_logStream->setEncoding(QStringConverter::Utf8);
    }
    s_instance->m_level = level;
    s_instance->m_logDir = dir;
    s_initialized = true;

    // Log startup message
    s_instance->info(__FILE__, __LINE__, __FUNCTION__,
        QString("Logger initialized. Log file: %1").arg(logFile));
}

bool Logger::isInitialized() {
    return s_initialized;
}

void Logger::shutdown() {
    if (s_instance) {
        s_instance->info(__FILE__, __LINE__, __FUNCTION__, "Logger shutting down");
        s_instance.reset();
    }
}

// Destructor is defaulted in header

void Logger::setLevel(LogLevel level) {
    QMutexLocker locker(&m_mutex);
    m_level = level;
}

LogLevel Logger::level() const {
    return m_level;
}

void Logger::log(LogLevel level, const char* file, int line, const char* function, const QString& message) {
    if (level < m_level) return;

    QString fileName = QString(file).section('/', -1); // Just filename, not full path

    writeToFile(level, message, fileName, line, function);
    writeToConsole(level, message, fileName, line, function);
    callHandler(level, message, fileName, line, function);
}

void Logger::trace(const char* file, int line, const char* function, const QString& message) {
    log(LogLevel::Trace, file, line, function, message);
}

void Logger::debug(const char* file, int line, const char* function, const QString& message) {
    log(LogLevel::Debug, file, line, function, message);
}

void Logger::info(const char* file, int line, const char* function, const QString& message) {
    log(LogLevel::Info, file, line, function, message);
}

void Logger::warning(const char* file, int line, const char* function, const QString& message) {
    log(LogLevel::Warning, file, line, function, message);
}

void Logger::error(const char* file, int line, const char* function, const QString& message) {
    log(LogLevel::Error, file, line, function, message);
}

void Logger::critical(const char* file, int line, const char* function, const QString& message) {
    log(LogLevel::Critical, file, line, function, message);
}

void Logger::setHandler(LogHandler handler) {
    QMutexLocker locker(&m_mutex);
    m_handler = std::move(handler);
}

void Logger::clearHandler() {
    QMutexLocker locker(&m_mutex);
    m_handler = nullptr;
}

void Logger::writeToFile(LogLevel level, const QString& message, const QString& file, int line, const char* function) {
    if (!m_logStream) return;

    QMutexLocker locker(&m_mutex);
    *m_logStream << formatMessage(level, message, file, line, function) << "\n";
    m_logStream->flush();
}

void Logger::writeToConsole(LogLevel level, const QString& message, const QString& file, int line, const char* function) {
    // Only output Warning and above to console by default
    if (level < LogLevel::Warning) return;

    QMutexLocker locker(&m_mutex);
    fprintf(stderr, "%s\n", qPrintable(formatMessage(level, message, file, line, function)));
}

void Logger::callHandler(LogLevel level, const QString& message, const QString& file, int line, const char* function) {
    if (m_handler) {
        m_handler(level, message, file, line, function);
    }
}

QString Logger::levelToString(LogLevel level) const {
    switch (level) {
        case LogLevel::Trace: return "TRACE";
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info: return "INFO ";
        case LogLevel::Warning: return "WARN ";
        case LogLevel::Error: return "ERROR";
        case LogLevel::Critical: return "CRIT ";
    }
    return "UNKN ";
}

QString Logger::formatMessage(LogLevel level, const QString& message, const QString& file, int line, const char* function) const {
    QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
    QString threadId = QString::number(reinterpret_cast<quintptr>(QThread::currentThreadId()), 16).right(4);
    return QString("[%1] [%2] [%3] %4:%5 %6() - %7")
        .arg(timestamp)
        .arg(levelToString(level))
        .arg(threadId)
        .arg(file)
        .arg(line)
        .arg(function)
        .arg(message);
}

} // namespace picolab