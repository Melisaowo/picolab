// Theme switching tests: the light theme is the base stylesheet with the
// DESIGN_PLAN palette substituted (see MainWindow::loadStylesheet).
#include <QtTest/QtTest>
#include <QApplication>
#include <QDir>

#include "mainwindow.h"
#include "config.h"
#include "logger.h"
#include "paths.h"

class TestThemeSwitch : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        const QString base = QDir::temp().filePath("picolab-test-theme");
        picolab::Paths::initialize(base + "/data");
        picolab::Logger::initialize(base + "/logs", picolab::LogLevel::Warning);
        picolab::Config::initializeWithPath(base + "/config", "PicoLabTestTheme", "PicoLabTestTheme");
    }

    void testLightPaletteSubstitution() {
        const QString light = picolab::MainWindow::loadStylesheet("light");
        QVERIFY(!light.isEmpty());
        // Light palette present, dark palette fully substituted away
        QVERIFY(light.contains("#F5F6F7"));  // bg-deep (light)
        QVERIFY(light.contains("#A05E2E"));  // accent-copper (light)
        QVERIFY(!light.contains("#0D0F11")); // bg-deep (dark)
        QVERIFY(!light.contains("#C87A3E")); // accent-copper (dark)
    }

    void testDarkPaletteIsBase() {
        const QString dark = picolab::MainWindow::loadStylesheet("dark");
        QVERIFY(dark.contains("#0D0F11"));
        QVERIFY(dark.contains("#C87A3E"));
        QVERIFY(!dark.contains("#F5F6F7"));
    }

    void testApplyTheme() {
        picolab::MainWindow w;
        w.initialize();

        w.applyTheme("light");
        QCOMPARE(qApp->property("theme").toString(), QString("light"));
        QVERIFY(qApp->styleSheet().contains("#F5F6F7"));

        w.applyTheme("dark");
        QCOMPARE(qApp->property("theme").toString(), QString("dark"));
        QVERIFY(qApp->styleSheet().contains("#0D0F11"));

        // "system" resolves to dark (DESIGN_PLAN: dark-theme native)
        w.applyTheme("system");
        QCOMPARE(qApp->property("theme").toString(), QString("dark"));
    }
};

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    TestThemeSwitch tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "test_theme.moc"
