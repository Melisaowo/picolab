#pragma once

#include <QWidget>
#include <QList>
#include <QStringList>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTreeWidget;
class QTreeWidgetItem;
class QTimer;

namespace picolab {

class Emulator;

// Live debugger view used by the Debug menu and the Debugger dock: CPU
// register state, a small hex memory viewer and a session log with emulator
// and GDB server events. The GDB server itself lives in the Emulator
// (RspServer); this widget only displays state and reports events.
class DebuggerView : public QWidget {
    Q_OBJECT

public:
    explicit DebuggerView(QWidget* parent = nullptr);

    void setEmulator(Emulator* emulator);
    Emulator* emulator() const;

    // GDB server status line, e.g. "GDB server: listening on :3333"
    void setServerStatus(const QString& text);
    // Append a timestamped line to the session log
    void log(const QString& message);

public slots:
    // Re-read registers and the visible memory dump
    void refresh();
    // Periodic refresh while emulation runs
    void startLiveUpdates();
    void stopLiveUpdates();

private slots:
    void onLiveTick();
    void refreshMemory();

private:
    Emulator* m_emulator = nullptr;

    QLabel* m_serverStatus = nullptr;

    QTreeWidget* m_registers = nullptr;
    QList<QTreeWidgetItem*> m_registerRows;
    QStringList m_registerNames;

    QLineEdit* m_memoryAddress = nullptr;
    QPlainTextEdit* m_memoryDump = nullptr;

    QPlainTextEdit* m_sessionLog = nullptr;

    QTimer* m_liveTimer = nullptr;
};

} // namespace picolab
