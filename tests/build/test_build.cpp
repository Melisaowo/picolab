#include <QtTest/QtTest>
#include <QTemporaryDir>
#include <QDir>
#include "buildmanager.h"
#include "cmakegenerator.h"
#include "project.h"
#include "config.h"
#include "logger.h"
#include "paths.h"

using namespace picolab;

class TestBuild : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        Logger::initialize(QTemporaryDir().path(), LogLevel::Debug);
        Config::initialize("PicoLabTest", "Test");
        Paths::initialize();
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void testCMakeGenerator() {
        QString toolchain = CMakeGenerator::generateToolchainFile("/usr/bin/arm-none-eabi-gcc", "/test/pico-sdk");
        QVERIFY(toolchain.contains("arm-none-eabi-gcc"));
        QVERIFY(toolchain.contains("arm-none-eabi-g++"));
        QVERIFY(toolchain.contains("arm-none-eabi-objcopy"));
        QVERIFY(toolchain.contains("/test/pico-sdk"));

        QString picoImport = CMakeGenerator::generatePicoSdkImport("/custom/pico-sdk");
        QVERIFY(picoImport.contains("/custom/pico-sdk"));
        QVERIFY(picoImport.contains("pico_sdk_init.cmake"));

        QString presets = CMakeGenerator::generateCMakePresets("/build", "Ninja");
        QVERIFY(presets.contains("/build"));
        QVERIFY(presets.contains("Ninja"));
        QVERIFY(presets.contains("configurePresets"));
    }

    void testBuildManagerBasics() {
        BuildManager manager;
        QCOMPARE(manager.status(), BuildManager::BuildStatus::Idle);
        QVERIFY(!manager.isBuilding());

        manager.setBuildJobs(4);
        manager.setBuildType("Debug");
        manager.setVerbose(true);
        manager.addCmakeArg("-DCUSTOM=ON");

        BuildManager::BuildResult result = manager.lastResult();
        QCOMPARE(result.status, BuildManager::BuildStatus::Idle);
    }

    void testPicoSdkAutoDetect() {
        QString detected = BuildManager::autoDetectPicoSdkPath();
        // May or may not find SDK depending on environment
        // Just verify the function doesn't crash
        if (!detected.isEmpty()) {
            QVERIFY(QFileInfo::exists(detected + "/pico_sdk_init.cmake"));
        }
    }

    void testPicoSdkValidation() {
        QString version, error;
        QString sdkPath = "/test/pico-sdk";
        // Valid SDK (test code path - may not find SDK)
        BuildManager::validatePicoSdk(sdkPath, &version, &error);

        // Invalid path
        QVERIFY(!BuildManager::validatePicoSdk("/nonexistent/path", nullptr, &error));
        QVERIFY(!error.isEmpty());
    }

    void testPicoSdkImportGeneration() {
        QString cmake = BuildManager::generatePicoSdkImportCmake("/test/pico-sdk", "/project");
        QVERIFY(cmake.contains("/test/pico-sdk"));
        QVERIFY(cmake.contains("PICO_SDK_PATH"));
        QVERIFY(cmake.contains("pico_sdk_init.cmake"));
    }

    void testPicoSdkVersion() {
        // Missing SDK -> empty version (never a bogus "unknown" string)
        QCOMPARE(BuildManager::getPicoSdkVersion("/nonexistent/pico-sdk"), QString());

        // Self-contained: fake SDK directory with a version file
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QFile versionFile(tmp.path() + "/pico_sdk_version.cmake");
        QVERIFY(versionFile.open(QIODevice::WriteOnly | QIODevice::Text));
        versionFile.write("set(PICO_SDK_VERSION_STRING \"2.1.1\")\n");
        versionFile.close();

        QString version = BuildManager::getPicoSdkVersion(tmp.path());
        QCOMPARE(version, QString("2.1.1"));
        QRegularExpression re(R"(\d+\.\d+\.\d+)");
        QVERIFY(re.match(version).hasMatch());
    }

    void testPicotoolAutoDetect() {
        QString picotool = BuildManager::autoDetectPicotoolPath();
        if (picotool.isEmpty()) {
            QSKIP("picotool not installed on this machine - auto-detection correctly returns empty");
        }
        QVERIFY(QFileInfo::exists(picotool));
        QVERIFY(QFileInfo(picotool).isExecutable());
    }

    void testListDevices() {
        QString error;
        QList<BuildManager::DeviceInfo> devices = BuildManager::listDevices(&error);
        // May or may not find devices depending on hardware
        // Just verify the function doesn't crash
        Q_UNUSED(devices);
        Q_UNUSED(error);
    }

    void testCheckEnvironment() {
        // Every entry carries a name and a usable detail message
        const auto items = picolab::BuildManager::checkEnvironment();
        QVERIFY(items.size() >= 5);
        for (const auto& item : items) {
            QVERIFY(!item.name.isEmpty());
            QVERIFY(!item.detail.isEmpty());
        }

        // An explicitly invalid SDK path must show up red
        const auto bad = picolab::BuildManager::checkEnvironment("/nonexistent-pico-sdk");
        QVERIFY(!bad.isEmpty());
        QVERIFY(!bad.first().ok);
    }

    void testSizeReport() {
        // Self-contained: synthesize a linker map file so this test is portable
        // and does not depend on build artifacts from another machine.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QString buildDir = tmp.path() + "/build";
        QVERIFY(QDir().mkpath(buildDir));

        const QString mapContent =
            "Memory Configuration\n"
            "\n"
            "Name             Origin             Length             Attributes\n"
            "FLASH            0x0000000000000000 0x0000000000200000 xr\n"
            "RAM              0x0000000020000000 0x0000000000042000 xw\n"
            "XIP_RAM          0x0000000014000000 0x0000000000004000 xw\n"
            "\n"
            "Linker script and memory map\n"
            "\n"
            " .text          0x0000000000000100       0x50\n"
            " .rodata        0x0000000000000150       0x20\n"
            " .data          0x0000000020000000       0x10\n"
            " .bss           0x0000000020000010       0x40\n";

        QFile mapFile(buildDir + "/test_blink.elf.map");
        QVERIFY(mapFile.open(QIODevice::WriteOnly | QIODevice::Text));
        mapFile.write(mapContent.toUtf8());
        mapFile.close();

        BuildManager::SizeReport report = BuildManager::parseSizeReport(buildDir, "test_blink");
        QCOMPARE(report.flashUsed, 0x50 + 0x20 + 0x10); // text + rodata + data
        QCOMPARE(report.ramUsed, 0x10 + 0x40);         // data + bss
        QCOMPARE(report.flashTotal, 0x200000);
        QCOMPARE(report.ramTotal, 0x42000);
        QCOMPARE(report.xipRamTotal, 0x4000);

        QString str = report.toString();
        QVERIFY(str.contains("Flash"));
        QVERIFY(str.contains("RAM"));
        QVERIFY(str.contains("XIP RAM"));
    }
};

QTEST_MAIN(TestBuild)
#include "test_build.moc"