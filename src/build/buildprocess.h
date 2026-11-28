#pragma once

#include <QObject>
#include <QProcess>
#include <QString>

namespace picolab {

class BuildProcess : public QObject {
    Q_OBJECT

public:
    explicit BuildProcess(QObject* parent = nullptr);
    ~BuildProcess() override;

    void setWorkingDirectory(const QString& dir);
    QString workingDirectory() const;

    void start(const QString& program, const QStringList& arguments);
    void start(const QString& command); // Shell command
    void terminate();
    bool isRunning() const;

    int exitCode() const;
    QProcess::ExitStatus exitStatus() const;

signals:
    void outputReady(const QString& line, bool isError);
    void finished(int exitCode, QProcess::ExitStatus exitStatus);
    void errorOccurred(const QString& error);
    void stateChanged(QProcess::ProcessState state);

private slots:
    void onReadyReadStandardOutput();
    void onReadyReadStandardError();
    void onFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onErrorOccurred(QProcess::ProcessError error);
    void onStateChanged(QProcess::ProcessState state);

private:
    QProcess m_process;
    QString m_workingDir;
};

} // namespace picolab