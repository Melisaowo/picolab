#include <QtTest/QtTest>
#include <QTemporaryDir>
#include <QStandardPaths>
#include "config.h"
#include "logger.h"

using namespace picolab;

class TestConfig : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;

private slots:
    void initTestCase() {
        // Initialize logger
        QVERIFY(m_tempDir.isValid());
        Logger::initialize(m_tempDir.path(), LogLevel::Debug);
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void init() {
        // Create unique config for each test
        QVERIFY(m_tempDir.isValid());
        Config::initializeWithPath(m_tempDir.path(), "PicoLabTest", "Test");
    }

    void cleanup() {
        Config::instance().sync();
    }

    void testDefaultValues() {
        Config& config = Config::instance();

        // Editor defaults
        QCOMPARE(config.get("editor/fontSize").toInt(), 12);
        QCOMPARE(config.get("editor/fontFamily").toString(), QString("Monospace"));
        QCOMPARE(config.get("editor/showLineNumbers").toBool(), true);
        QCOMPARE(config.get("editor/tabSize").toInt(), 4);
        QCOMPARE(config.get("editor/useSpacesForTabs").toBool(), true);

        // Build defaults
        QCOMPARE(config.get("build/buildJobs").toInt(), 2);
        QCOMPARE(config.get("build/buildType").toString(), QString("Release"));

        // UI defaults
        QCOMPARE(config.get("ui/showStatusBar").toBool(), true);
        QCOMPARE(config.get("ui/showToolBar").toBool(), true);
    }

    void testSetAndGet() {
        Config& config = Config::instance();

        config.set("test/int", 42);
        QCOMPARE(config.get("test/int").toInt(), 42);

        config.set("test/string", QString("hello"));
        QCOMPARE(config.get("test/string").toString(), QString("hello"));

        config.set("test/bool", true);
        QCOMPARE(config.get("test/bool").toBool(), true);

        config.set("test/double", 3.14);
        QCOMPARE(config.get("test/double").toDouble(), 3.14);
    }

    void testTypedAccessors() {
        Config& config = Config::instance();

        config.set("typed/int", 100);
        QCOMPARE(config.get<int>("typed/int"), 100);

        config.set("typed/string", QString("typed"));
        QCOMPARE(config.get<QString>("typed/string"), QString("typed"));

        // Default value
        QCOMPARE(config.get<int>("typed/nonexistent", 999), 999);
    }

    void testEditorSettings() {
        Config& config = Config::instance();

        Config::EditorSettings settings;
        settings.fontSize = 14;
        settings.fontFamily = QString("Fira Code");
        settings.showLineNumbers = false;
        settings.tabSize = 2;
        settings.useSpacesForTabs = false;
        settings.colorScheme = QString("dark");

        config.setEditorSettings(settings);

        Config::EditorSettings loaded = config.editorSettings();
        QCOMPARE(loaded.fontSize, 14);
        QCOMPARE(loaded.fontFamily, QString("Fira Code"));
        QCOMPARE(loaded.showLineNumbers, false);
        QCOMPARE(loaded.tabSize, 2);
        QCOMPARE(loaded.useSpacesForTabs, false);
        QCOMPARE(loaded.colorScheme, QString("dark"));
    }

    void testBuildSettings() {
        Config& config = Config::instance();

        Config::BuildSettings settings;
        settings.picoSdkPath = QString("/custom/pico-sdk");
        settings.armGccPath = QString("/custom/arm-none-eabi-gcc");
        settings.buildJobs = 4;
        settings.buildType = QString("Debug");
        settings.verboseBuild = true;
        settings.customCmakeArgs = {QString("-DCUSTOM=ON")};

        config.setBuildSettings(settings);

        Config::BuildSettings loaded = config.buildSettings();
        QCOMPARE(loaded.picoSdkPath, QString("/custom/pico-sdk"));
        QCOMPARE(loaded.armGccPath, QString("/custom/arm-none-eabi-gcc"));
        QCOMPARE(loaded.buildJobs, 4);
        QCOMPARE(loaded.buildType, QString("Debug"));
        QCOMPARE(loaded.verboseBuild, true);
        QCOMPARE(loaded.customCmakeArgs, QStringList({QString("-DCUSTOM=ON")}));
    }

    void testPersistence() {
        Config& config = Config::instance();
        config.set("persist/test", QString("value123"));
        config.sync();

        // Create new config instance (simulates restart)
        Config::initializeWithPath(m_tempDir.path(), "PicoLabTest", "Test");
        Config& config2 = Config::instance();

        QCOMPARE(config2.get("persist/test").toString(), QString("value123"));
    }
};

QTEST_MAIN(TestConfig)
#include "test_config.moc"