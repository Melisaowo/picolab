#pragma once

#include <QString>
#include <QDateTime>
#include <QFile>
#include <QTextStream>
#include <QMutex>
#include <QThread>
#include <memory>
#include <functional>

namespace picolab {

enum class LogLevel {
    Trace = 0,
    Debug = 1,
    Info = 2,
    Warning = 3,
    Error = 4,
    Critical = 5
};

class Logger {
public:
    // Singleton access
    static Logger& instance();
    static void initialize(const QString& logDir = QString(), LogLevel level = LogLevel::Info);
    static void shutdown();
    static bool isInitialized();

    // Prevent copying
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    // Set minimum log level
    void setLevel(LogLevel level);
    LogLevel level() const;

    // Log with source location
    void log(LogLevel level, const char* file, int line, const char* function, const QString& message);

    // Convenience methods
    void trace(const char* file, int line, const char* function, const QString& message);
    void debug(const char* file, int line, const char* function, const QString& message);
    void info(const char* file, int line, const char* function, const QString& message);
    void warning(const char* file, int line, const char* function, const QString& message);
    void error(const char* file, int line, const char* function, const QString& message);
    void critical(const char* file, int line, const char* function, const QString& message);

    // Custom log handler (for UI integration)
    using LogHandler = std::function<void(LogLevel, const QString&, const QString&, int, const char*)>;
    void setHandler(LogHandler handler);
    void clearHandler();

public:
    Logger() = default;
    ~Logger() = default;

private:

    void writeToFile(LogLevel level, const QString& message, const QString& file, int line, const char* function);
    void writeToConsole(LogLevel level, const QString& message, const QString& file, int line, const char* function);
    void callHandler(LogLevel level, const QString& message, const QString& file, int line, const char* function);

    QString levelToString(LogLevel level) const;
    QString formatMessage(LogLevel level, const QString& message, const QString& file, int line, const char* function) const;

    LogLevel m_level = LogLevel::Info;
    std::unique_ptr<QFile> m_logFile;
    std::unique_ptr<QTextStream> m_logStream;
    LogHandler m_handler;
    QMutex m_mutex;
    QString m_logDir;
};

// Macros for convenient logging with source location
#define LOG_TRACE(msg) picolab::Logger::instance().trace(__FILE__, __LINE__, __FUNCTION__, msg)
#define LOG_DEBUG(msg) picolab::Logger::instance().debug(__FILE__, __LINE__, __FUNCTION__, msg)
#define LOG_INFO(msg) picolab::Logger::instance().info(__FILE__, __LINE__, __FUNCTION__, msg)
#define LOG_WARNING(msg) picolab::Logger::instance().warning(__FILE__, __LINE__, __FUNCTION__, msg)
#define LOG_ERROR(msg) picolab::Logger::instance().error(__FILE__, __LINE__, __FUNCTION__, msg)
#define LOG_CRITICAL(msg) picolab::Logger::instance().critical(__FILE__, __LINE__, __FUNCTION__, msg)

// Formatted logging macros
#define LOG_TRACE_F(fmt, ...) LOG_TRACE(QString::asprintf(fmt, __VA_ARGS__))
#define LOG_DEBUG_F(fmt, ...) LOG_DEBUG(QString::asprintf(fmt, __VA_ARGS__))
#define LOG_INFO_F(fmt, ...) LOG_INFO(QString::asprintf(fmt, __VA_ARGS__))
#define LOG_WARNING_F(fmt, ...) LOG_WARNING(QString::asprintf(fmt, __VA_ARGS__))
#define LOG_ERROR_F(fmt, ...) LOG_ERROR(QString::asprintf(fmt, __VA_ARGS__))
#define LOG_CRITICAL_F(fmt, ...) LOG_CRITICAL(QString::asprintf(fmt, __VA_ARGS__))

} // namespace picolab