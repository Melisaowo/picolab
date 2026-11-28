// UI wiring smoke tests for the Debug menu, Debugger dock and GDB server
// lifecycle. Runs headless via the offscreen Qt platform (see main()).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QMenu>
#include <QMenuBar>
#include <QTcpSocket>

#include "mainwindow.h"
#include "config.h"
#include "logger.h"
#include "paths.h"

class TestDebugWiring : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        const QString base = QDir::temp().filePath("picolab-test-debug-wiring");
        picolab::Paths::initialize(base + "/data");
        picolab::Logger::initialize(base + "/logs", picolab::LogLevel::Warning);
        picolab::Config::initializeWithPath(base + "/config", "PicoLabTest", "PicoLabTest");
    }

    void testDebugMenuAndDebuggerDock() {
        picolab::MainWindow w;
        w.initialize();

        // The menu bar must offer a Debug menu with the GDB Server action
        bool hasDebugMenu = false;
        QAction* gdbAction = nullptr;
        for (QAction* a : w.menuBar()->actions()) {
            if (a->menu() && a->text().remove('&') == QLatin1String("Debug")) {
                hasDebugMenu = true;
                for (QAction* ma : a->menu()->actions()) {
                    if (ma->text().remove('&') == QLatin1String("GDB Server")) {
                        gdbAction = ma;
                    }
                }
            }
        }
        QVERIFY2(hasDebugMenu, "Debug menu missing from the menu bar");
        QVERIFY2(gdbAction, "GDB Server action missing from the Debug menu");
        QVERIFY(gdbAction->isCheckable());

        // The Debugger dock must exist
        bool hasDebugDock = false;
        for (QDockWidget* d : w.findChildren<QDockWidget*>()) {
            if (d->objectName() == QLatin1String("debuggerViewDock")) {
                hasDebugDock = true;
            }
        }
        QVERIFY2(hasDebugDock, "Debugger dock missing");
    }

    void testGdbServerToggle() {
        picolab::MainWindow w;
        w.initialize();

        QAction* gdbAction = nullptr;
        for (QAction* a : w.findChildren<QAction*>()) {
            if (a->text().remove('&') == QLatin1String("GDB Server")) {
                gdbAction = a;
                break;
            }
        }
        QVERIFY(gdbAction);

        // Start: the RSP port must accept a TCP connection
        gdbAction->trigger();
        QVERIFY(gdbAction->isChecked());
        QTcpSocket probe;
        probe.connectToHost("127.0.0.1", 3333);
        QVERIFY2(probe.waitForConnected(2000),
                 "GDB server did not accept a connection on port 3333");
        probe.disconnectFromHost();

        // Stop: the port must close again
        gdbAction->trigger();
        QVERIFY(!gdbAction->isChecked());
        QTest::qWait(100);
        QTcpSocket probe2;
        probe2.connectToHost("127.0.0.1", 3333);
        QVERIFY(!probe2.waitForConnected(500));
    }
};

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    TestDebugWiring tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "test_debug_wiring.moc"
