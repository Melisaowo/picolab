#include "buildprocess.h"
#include "logger.h"
#include <QDir>

namespace picolab {

BuildProcess::BuildProcess(QObject* parent)
    : QObject(parent) {
    connect(&m_process, &QProcess::readyReadStandardOutput,
            this, &BuildProcess::onReadyReadStandardOutput);
    connect(&m_process, &QProcess::readyReadStandardError,
            this, &BuildProcess::onReadyReadStandardError);
    connect(&m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &BuildProcess::onFinished);
    connect(&m_process, QOverload<QProcess::ProcessError>::of(&QProcess::errorOccurred),
            this, &BuildProcess::onErrorOccurred);
    connect(&m_process, &QProcess::stateChanged,
            this, &BuildProcess::onStateChanged);
}

BuildProcess::~BuildProcess() {
    if (m_process.state() != QProcess::NotRunning) {
        m_process.terminate();
        m_process.waitForFinished(3000);
        if (m_process.state() != QProcess::NotRunning) {
            m_process.kill();
            m_process.waitForFinished(1000);
        }
    }
}

void BuildProcess::setWorkingDirectory(const QString& dir) {
    m_workingDir = dir;
    m_process.setWorkingDirectory(dir);
}

QString BuildProcess::workingDirectory() const {
    return m_workingDir;
}

void BuildProcess::start(const QString& program, const QStringList& arguments) {
    if (m_process.state() != QProcess::NotRunning) {
        LOG_WARNING("Process already running, terminating first");
        terminate();
    }

    m_process.start(program, arguments);
    if (!m_process.waitForStarted(5000)) {
        emit errorOccurred("Failed to start process: " + program);
    }
}

void BuildProcess::start(const QString& command) {
    if (m_process.state() != QProcess::NotRunning) {
        LOG_WARNING("Process already running, terminating first");
        terminate();
    }

    #ifdef Q_OS_WIN
    m_process.start("cmd.exe", {"/c", command});
    #else
    m_process.start("sh", {"-c", command});
    #endif

    if (!m_process.waitForStarted(5000)) {
        emit errorOccurred("Failed to start shell command");
    }
}

void BuildProcess::terminate() {
    if (m_process.state() != QProcess::NotRunning) {
        m_process.terminate();
        if (!m_process.waitForFinished(3000)) {
            m_process.kill();
            m_process.waitForFinished(1000);
        }
    }
}

bool BuildProcess::isRunning() const {
    return m_process.state() != QProcess::NotRunning;
}

int BuildProcess::exitCode() const {
    return m_process.exitCode();
}

QProcess::ExitStatus BuildProcess::exitStatus() const {
    return m_process.exitStatus();
}

void BuildProcess::onReadyReadStandardOutput() {
    QByteArray data = m_process.readAllStandardOutput();
    QString text = QString::fromUtf8(data);

    // Split by lines and emit each
    QStringList lines = text.split('\n', Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        emit outputReady(line.trimmed(), false);
    }
}

void BuildProcess::onReadyReadStandardError() {
    QByteArray data = m_process.readAllStandardError();
    QString text = QString::fromUtf8(data);

    QStringList lines = text.split('\n', Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        emit outputReady(line.trimmed(), true);
    }
}

void BuildProcess::onFinished(int exitCode, QProcess::ExitStatus exitStatus) {
    LOG_DEBUG_F("Process finished: exitCode=%d, status=%d", exitCode, exitStatus);
    emit finished(exitCode, exitStatus);
}

void BuildProcess::onErrorOccurred(QProcess::ProcessError error) {
    QString errorStr;
    switch (error) {
        case QProcess::FailedToStart: errorStr = "Failed to start"; break;
        case QProcess::Crashed: errorStr = "Process crashed"; break;
        case QProcess::Timedout: errorStr = "Process timed out"; break;
        case QProcess::WriteError: errorStr = "Write error"; break;
        case QProcess::ReadError: errorStr = "Read error"; break;
        case QProcess::UnknownError: errorStr = "Unknown error"; break;
    }
    emit errorOccurred(errorStr);
}

void BuildProcess::onStateChanged(QProcess::ProcessState state) {
    emit stateChanged(state);
}

} // namespace picolab