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

class TestEmulatorMvp : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        // Use Debug level to enable debug logging during emulation
        Logger::initialize(QTemporaryDir().path(), LogLevel::Debug);
        // Enable warnings to see BKPT/SVC
        QLoggingCategory::setFilterRules("picolab.emulator.debug=false\npicolab.emulator.warning=true");
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void testLoadRealElfAndReadMpu6050WhoAmI() {
        // Load a real compiled ELF (Pico SDK firmware)
        Emulator emu;
        // Use local test fixture
        QString elfPath = QFINDTESTDATA("fixtures/firmware_mvp.elf");
        if (elfPath.isEmpty()) {
            // Fallback for running from build directory
            elfPath = QString(TEST_SOURCE_DIR) + "/fixtures/firmware_mvp.elf";
        }
        if (!QFile::exists(elfPath)) {
            QSKIP("firmware_mvp.elf fixture not built - see tests/emulator/fixtures/firmware_mvp/");
        }

        bool loaded = emu.loadFirmware(elfPath);
        QVERIFY2(loaded, qPrintable("Failed to load ELF: " + emu.lastError()));
        QVERIFY(emu.lastError().isEmpty());

        // Verify CPU state after loading
        Emulator::Registers regs = emu.registers();
        // PC should be reset vector address + thumb bit (just verify it's non-zero)
        QVERIFY(regs.r[15] != 0);
        std::cout << "After loadFirmware: PC=0x" << std::hex << (regs.r[15] & ~1u) << std::dec << std::endl;

        // Start emulator and run for enough cycles to execute the firmware
        emu.start();
        // Run for enough cycles - firmware does data_cpy, bss_fill, I2C init + read which takes many cycles
        // data_copy: ~360 bytes / 4 = 90 iterations * ~8 instructions = 720 cycles
        // bss_fill: ~3800 bytes / 4 = 950 iterations * ~6 instructions = 5700 cycles
        // main() I2C init + read: ~20000 cycles
        // Total: ~27000+ cycles, use 10000000 for safety
        emu.run(10000000);

        // Check if we reached main (0x10000280)
        uint32_t pc = emu.registers().r[15] & ~1u;
        std::cout << "Final PC: 0x" << std::hex << pc << std::dec << std::endl;

        // Check memory around result address (only log non-zero)
        for (uint32_t addr = 0x20000200; addr < 0x20000300; addr += 4) {
            uint32_t val = 0;
            if (emu.readMemory(addr, reinterpret_cast<uint8_t*>(&val), 4) && val != 0) {
                std::cout << "RAM at 0x" << std::hex << addr << " = 0x" << val << std::dec << std::endl;
            }
        }

        // Check buffer at sp+15 (0x2004200b) - where i2c_read_blocking puts data
        uint8_t bufVal = 0;
        emu.readMemory(0x2004200b, &bufVal, 1);
        std::cout << "DEBUG: Buffer at 0x2004200b (sp+15) = 0x" << std::hex << (int)bufVal << std::dec << std::endl;

        // Read g_who_am_i_result via its ELF symbol (build-independent)
        uint32_t resultAddr = emu.symbolAddress("g_who_am_i_result");
        QVERIFY2(resultAddr != 0, "g_who_am_i_result symbol missing from fixture ELF");
        uint8_t resultValue = 0;
        bool result = emu.readMemory(resultAddr, &resultValue, 1);
        QVERIFY(result);

        // Debug: check final PC and result value
        std::cout << "TEST: Final PC = 0x" << std::hex << pc << std::dec << " resultValue=0x" << std::hex << (int)resultValue << std::dec << std::endl;

        // Also dump memory around result
        for (uint32_t addr = 0x200001c0; addr < 0x200001d0; addr++) {
            uint8_t val = 0;
            emu.readMemory(addr, &val, 1);
            if (val != 0) {
                std::cout << "RAM at 0x" << std::hex << addr << " = 0x" << std::hex << (int)val << std::dec << std::endl;
            }
        }

        // The firmware should have read WHO_AM_I (0x68) from MPU6050
        // and stored it in g_who_am_i_result (looked up via its symbol)
        QCOMPARE(resultValue, 0x68);
    }

    void testMpu6050Directly() {
        // Direct test of MPU6050 device
        MPU6050Device mpu;
        uint8_t data = 0;

        // Read WHO_AM_I
        bool result = mpu.handleTransaction(true, static_cast<uint8_t>(MPU6050Device::Reg::WHO_AM_I), &data, 1);
        QVERIFY(result);
        QCOMPARE(data, 0x68);

        // Read PWR_MGMT_1 (should be 0x40 - sleep mode)
        result = mpu.handleTransaction(true, static_cast<uint8_t>(MPU6050Device::Reg::PWR_MGMT_1), &data, 1);
        QVERIFY(result);
        QCOMPARE(data, 0x40);

        // Write to PWR_MGMT_1 to wake up
        uint8_t writeData = 0x00;  // Clear sleep bit
        result = mpu.handleTransaction(false, static_cast<uint8_t>(MPU6050Device::Reg::PWR_MGMT_1), &writeData, 1);
        QVERIFY(result);

        // Verify it's now 0
        result = mpu.handleTransaction(true, static_cast<uint8_t>(MPU6050Device::Reg::PWR_MGMT_1), &data, 1);
        QVERIFY(result);
        QCOMPARE(data, 0x00);
    }
};

QTEST_MAIN(TestEmulatorMvp)
#include "test_emulator_mvp.moc"