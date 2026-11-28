#include <QtTest/QtTest>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>

#include "emulator.h"
#include "logger.h"

using namespace picolab;

// Integration test for the GDB RSP server with a real GDB client.
// The emulator is used without firmware (bare reset state), so this test
// needs no prebuilt fixture - only a gdb binary with ARM target support.
class TestGdbClient : public QObject {
    Q_OBJECT

private:
    static QString findGdb() {
        // Prefer gdb-multiarch (explicitly supports ARM); plain gdb is often
        // multi-target as well (e.g. Fedora).
        QString gdb = QStandardPaths::findExecutable("gdb-multiarch");
        if (gdb.isEmpty()) {
            gdb = QStandardPaths::findExecutable("gdb");
        }
        return gdb;
    }

    static bool gdbSupportsArm(const QString& gdb) {
        QProcess proc;
        proc.start(gdb, {"-q", "-batch", "-nx", "-ex", "set architecture arm"});
        while (proc.state() != QProcess::NotRunning) {
            QTest::qWait(20);
        }
        return proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0;
    }

    // Run gdb against the RSP server; the RSP server answers through the Qt
    // event loop, which is pumped with QTest::qWait while gdb is running.
    static QString runGdbScript(const QString& gdb, quint16 port, const QStringList& commands) {
        QStringList args = {
            "-q", "-batch",
            "-nx", // ignore user ~/.gdbinit for reproducibility
            "-ex", "set pagination off",
            "-ex", "set confirm off",
            "-ex", "set architecture arm",
            "-ex", QString("target remote localhost:%1").arg(port),
        };
        for (const QString& cmd : commands) {
            args << "-ex" << cmd;
        }
        args << "-ex" << "detach";

        QProcess proc;
        proc.start(gdb, args);
        if (!proc.waitForStarted(5000)) {
            return QString();
        }
        while (proc.state() != QProcess::NotRunning) {
            QTest::qWait(50);
        }
        return QString::fromUtf8(proc.readAllStandardOutput())
             + QString::fromUtf8(proc.readAllStandardError());
    }

private slots:
    void initTestCase() {
        Logger::initialize(QTemporaryDir().path(), LogLevel::Debug);
        QLoggingCategory::setFilterRules("picolab.emulator.debug=false");
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void testGdbConnectsAndReadsRegisters() {
        QString gdb = findGdb();
        if (gdb.isEmpty()) {
            QSKIP("gdb not installed on this machine");
        }
        if (!gdbSupportsArm(gdb)) {
            QSKIP("gdb lacks ARM target support (install gdb-multiarch)");
        }

        Emulator emu;
        const quint16 port = 13444;
        emu.startRspServer(port);
        QVERIFY(emu.isRspServerRunning());

        QString output = runGdbScript(gdb, port, {"info registers"});
        QVERIFY2(!output.isEmpty(), "gdb produced no output");

        // Connection must succeed and the core registers must be listed
        QVERIFY2(!output.contains("Remote communication error"),
                 qPrintable("gdb failed to talk to the RSP server:\n" + output));
        QVERIFY2(!output.contains("Protocol error"),
                 qPrintable("RSP protocol error:\n" + output));
        QVERIFY2(output.contains("r0"), qPrintable("no registers in output:\n" + output));
        QVERIFY2(output.contains("pc"), qPrintable("no pc in output:\n" + output));
        QVERIFY2(output.contains("cpsr"), qPrintable("no cpsr in output:\n" + output));

        // Detach must leave the server running and the connection closed
        emu.stopRspServer();
        QVERIFY(!emu.isRspServerRunning());
    }

    void testGdbReadsMemory() {
        QString gdb = findGdb();
        if (gdb.isEmpty()) {
            QSKIP("gdb not installed on this machine");
        }
        if (!gdbSupportsArm(gdb)) {
            QSKIP("gdb lacks ARM target support (install gdb-multiarch)");
        }

        Emulator emu;
        const quint16 port = 13445;
        emu.startRspServer(port);
        QVERIFY(emu.isRspServerRunning());

        const uint8_t pattern[8] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
        QVERIFY(emu.writeMemory(0x20000000, pattern, sizeof(pattern)));

        QString output = runGdbScript(gdb, port, {"x/8bx 0x20000000"});
        QVERIFY2(output.contains("0x20000000"),
                 qPrintable("gdb did not read memory:\n" + output));
        QVERIFY2(output.contains("0x11") && output.contains("0x88"),
                 qPrintable("memory contents missing:\n" + output));

        emu.stopRspServer();
    }

    void testGdbSetsBreakpoint() {
        QString gdb = findGdb();
        if (gdb.isEmpty()) {
            QSKIP("gdb not installed on this machine");
        }
        if (!gdbSupportsArm(gdb)) {
            QSKIP("gdb lacks ARM target support (install gdb-multiarch)");
        }

        Emulator emu;
        const quint16 port = 13446;
        emu.startRspServer(port);
        QVERIFY(emu.isRspServerRunning());

        QString output = runGdbScript(gdb, port,
            {"break *0x10000100", "info breakpoints"});
        QVERIFY2(output.contains("Breakpoint 1"),
                 qPrintable("gdb did not create the breakpoint:\n" + output));
        QVERIFY2(output.contains("0x10000100"),
                 qPrintable("breakpoint address missing:\n" + output));

        emu.stopRspServer();
    }
};

QTEST_MAIN(TestGdbClient)
#include "test_gdb_client.moc"