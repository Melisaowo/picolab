#include <QtTest/QtTest>
#include "emulator.h"
#include "peripherals/i2c_bus.h"
#include "devices/mpu6050.h"
#include "logger.h"
#include <QFile>
#include <QLoggingCategory>
#include <iostream>

using namespace picolab;

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

class TestEmulatorMvpDebug : public QObject {
    Q_OBJECT

private slots:
    void testLoadRealElfAndReadMpu6050WhoAmI() {
        Emulator emu;
        QString elfPath = QFINDTESTDATA("fixtures/firmware_mvp.elf");
        if (elfPath.isEmpty()) {
            elfPath = QString(TEST_SOURCE_DIR) + "/fixtures/firmware_mvp.elf";
        }
        if (!QFile::exists(elfPath)) {
            QSKIP("firmware_mvp.elf fixture not built - see tests/emulator/fixtures/firmware_mvp/");
        }

        bool loaded = emu.loadFirmware(elfPath);
        QVERIFY2(loaded, qPrintable("Failed to load ELF: " + emu.lastError()));

        emu.start();
        emu.run(10000000);

        uint32_t pc = emu.registers().r[15] & ~1u;
        std::cout << "Final PC: 0x" << std::hex << pc << std::dec << std::endl;

        // Check buffer at sp+15 (0x2004200b)
        uint8_t bufVal = 0;
        emu.readMemory(0x2004200b, &bufVal, 1);
        std::cout << "Buffer at 0x2004200b (sp+15): 0x" << std::hex << (int)bufVal << std::dec << std::endl;

        // Check result via its ELF symbol (build-independent)
        uint32_t resultAddr = emu.symbolAddress("g_who_am_i_result");
        QVERIFY2(resultAddr != 0, "g_who_am_i_result symbol missing from fixture ELF");
        uint8_t resultValue = 0;
        emu.readMemory(resultAddr, &resultValue, 1);
        std::cout << "Result at 0x" << std::hex << resultAddr << ": 0x" << (int)resultValue << std::dec << std::endl;

        // Check a range around result
        for (uint32_t addr = 0x200001c0; addr < 0x200001d0; addr++) {
            uint8_t val = 0;
            emu.readMemory(addr, &val, 1);
            if (val != 0) {
                std::cout << "RAM at 0x" << std::hex << addr << " = 0x" << std::hex << (int)val << std::dec << std::endl;
            }
        }

        QCOMPARE(resultValue, 0x68);
    }
};

QTEST_MAIN(TestEmulatorMvpDebug)
#include "test_emulator_mvp_debug.moc"
