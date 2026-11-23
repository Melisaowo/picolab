#include <QtTest/QtTest>
#include "emulator.h"
#include "logger.h"

using namespace picolab;

class TestEmulatorStubs : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        Logger::initialize(QTemporaryDir().path(), LogLevel::Debug);
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void testStateTransitions() {
        Emulator emu;
        QCOMPARE(emu.state(), Emulator::State::Stopped);

        emu.start();
        QCOMPARE(emu.state(), Emulator::State::Running);

        emu.pause();
        QCOMPARE(emu.state(), Emulator::State::Paused);

        emu.resume();
        QCOMPARE(emu.state(), Emulator::State::Running);

        emu.stop();
        QCOMPARE(emu.state(), Emulator::State::Stopped);

        emu.reset();
        QCOMPARE(emu.state(), Emulator::State::Stopped);
    }

    void testLoadFirmware_NotFound_ReturnsFalse() {
        Emulator emu;
        bool result = emu.loadFirmware("/nonexistent/path/firmware.elf");
        QVERIFY(!result);
        QVERIFY(emu.lastError().contains("not found"));
    }

    void testLoadFirmware_InvalidElf_ReturnsFalse() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        QString dummyElf = tempDir.path() + "/dummy.elf";
        QFile(dummyElf).open(QIODevice::WriteOnly);
        QFile(dummyElf).close();

        Emulator emu;
        bool result = emu.loadFirmware(dummyElf);
        QVERIFY(!result);
        QVERIFY(emu.lastError().contains("ELF"));
    }

    void testMemoryAccess_Works() {
        Emulator emu;
        uint8_t data[4] = {0x12, 0x34, 0x56, 0x78};
        // RAM at 0x20000000 is available
        bool result = emu.writeMemory(0x20000000, data, 4);
        QVERIFY(result);
        QVERIFY(emu.lastError().isEmpty());

        uint8_t readData[4] = {0};
        result = emu.readMemory(0x20000000, readData, 4);
        QVERIFY(result);
        QCOMPARE(readData[0], 0x12);
        QCOMPARE(readData[1], 0x34);
        QCOMPARE(readData[2], 0x56);
        QCOMPARE(readData[3], 0x78);
    }

    void testRegisters_Work() {
        Emulator emu;
        Emulator::Registers regs = emu.registers();
        // Registers should be zero-initialized (CPU not started yet)
        for (int i = 0; i < 16; ++i) {
            QCOMPARE(regs.r[i], 0u);
        }
        QVERIFY(emu.lastError().isEmpty());
    }

    void testPeripheralAccess_StubPeripheralsReturnNull() {
        Emulator emu;
        // Timer is now implemented
        QVERIFY(emu.timer() != nullptr);
        // UART, SPI, ADC, PWM are also implemented now
        QVERIFY(emu.uart() != nullptr);
        QVERIFY(emu.spi() != nullptr);
        QVERIFY(emu.adc() != nullptr);
        QVERIFY(emu.pwm() != nullptr);
    }

    void testPeripheralAccess_I2C_Works() {
        Emulator emu;
        // I2C is implemented
        QVERIFY(emu.i2c() != nullptr);
        QVERIFY(emu.lastError().isEmpty());
    }

    void testPeripheralAccess_MPU6050_Works() {
        Emulator emu;
        // MPU6050 is implemented
        QVERIFY(emu.mpu6050() != nullptr);
        QVERIFY(emu.lastError().isEmpty());
    }

    void testPeripheralAccess_GPIO_Works() {
        Emulator emu;
        // GPIO is now implemented
        QVERIFY(emu.gpio() != nullptr);
        QVERIFY(emu.lastError().isEmpty());
    }

    void testPeripheralAccess_Clocks_Works() {
        Emulator emu;
        // Clocks is now implemented
        QVERIFY(emu.clocks() != nullptr);
        QVERIFY(emu.lastError().isEmpty());
    }

    void testPeripheralAccess_Resets_Works() {
        Emulator emu;
        // Resets is now implemented
        QVERIFY(emu.resets() != nullptr);
        QVERIFY(emu.lastError().isEmpty());
    }

    void testStep_Works() {
        Emulator emu;
        emu.start();
        emu.step();  // Should not error - CPU runs a step
        QVERIFY(emu.lastError().isEmpty());
    }
};

QTEST_MAIN(TestEmulatorStubs)
#include "test_emulator.moc"