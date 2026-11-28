#include <QtTest/QtTest>
#include "emulator.h"
#include "peripherals/i2c_bus.h"
#include "devices/mpu6050.h"
#include "logger.h"
#include <QFile>
#include <QLoggingCategory>
#include <iostream>
#include <chrono>

using namespace picolab;

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

class TestI2CDebug : public QObject {
    Q_OBJECT

private slots:
    void testI2CAccess() {
        // Enable debug logging for I2C
        Logger::initialize(QTemporaryDir().path(), LogLevel::Debug);
        QLoggingCategory::setFilterRules("picolab.emulator.debug=true\npicolab.emulator.warning=true");

        Emulator emu;
        QString elfPath = qEnvironmentVariable("PICOLAB_TEST_ELF_PATH");
        if (elfPath.isEmpty()) {
            QStringList candidates = {
                QString(TEST_FIXTURES_DIR) + "/firmware_mvp.elf",
                "build/bin/fixtures/firmware_mvp.elf",
                "../build/bin/fixtures/firmware_mvp.elf",
                "../../build/bin/fixtures/firmware_mvp.elf",
            };
            for (const QString& candidate : candidates) {
                if (QFile::exists(candidate)) {
                    elfPath = candidate;
                    break;
                }
            }
        }
        if (!QFile::exists(elfPath)) {
            QSKIP("firmware_mvp.elf fixture not built - see tests/emulator/fixtures/firmware_mvp/ (or set PICOLAB_TEST_ELF_PATH)");
        }

        bool loaded = emu.loadFirmware(elfPath);
        QVERIFY2(loaded, qPrintable("Failed to load ELF: " + emu.lastError()));

        emu.start();

        // Step through slowly to see I2C operations
        for (int i = 0; i < 2000000; i += 10000) {
            auto result = emu.run(10000, std::chrono::milliseconds(5000));
            uint32_t pc = emu.registers().r[15] & ~1u;

            // Check if we're in I2C code
            if (pc >= 0x10000c00 && pc <= 0x10000e00) {
                std::cout << "CYCLE " << i + result.cyclesExecuted << ": PC=0x" << std::hex << pc << std::dec << std::endl;
            }
        }

        auto result = emu.run(2000000, std::chrono::milliseconds(30000));

        std::cout << "Run result: cycles=" << result.cyclesExecuted << " PC=0x" << std::hex << result.finalPc << std::dec
                  << " success=" << result.success << std::endl;

        // Check memory around result address
        for (uint32_t addr = 0x20000200; addr < 0x20000300; addr += 4) {
            uint32_t val = 0;
            if (emu.readMemory(addr, reinterpret_cast<uint8_t*>(&val), 4) && val != 0) {
                std::cout << "RAM at 0x" << std::hex << addr << " = 0x" << val << std::dec << std::endl;
            }
        }

        // Check result at fixed RAM address 0x20000270
        uint8_t resultValue = 0;
        bool memResult = emu.readMemory(0x20000270, &resultValue, 1);
        std::cout << "TEST: Final PC = 0x" << std::hex << (emu.registers().r[15] & ~1u) << std::dec
                  << " resultValue=0x" << std::hex << (int)resultValue << std::dec << std::endl;
    }
};

QTEST_MAIN(TestI2CDebug)
#include "test_i2c_debug.moc"