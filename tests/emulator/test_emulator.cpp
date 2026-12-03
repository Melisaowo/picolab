#include <QtTest/QtTest>
#include "emulator.h"
#include "logger.h"
#include "peripherals/pwm.h"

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

    void testPeripheralRegisterMaps() {
        // Locks the RP2040 peripheral register maps and semantics that the
        // real-firmware tests depend on. Wrong offsets here (CLOCK block
        // missing its per-GPOUT SELECTED registers, TIMER shifted by 12,
        // XOSC/PLL at non-existent addresses) made every Pico SDK firmware
        // hang in clocks_init() / sleep_ms() before reaching main().
        Emulator emu;
        auto w32 = [&emu](uint32_t addr, uint32_t v) {
            QVERIFY(emu.writeMemory(addr, reinterpret_cast<const uint8_t*>(&v), 4));
        };
        auto r32 = [&emu](uint32_t addr) -> uint32_t {
            uint32_t v = 0xFFFFFFFFu;
            emu.readMemory(addr, reinterpret_cast<uint8_t*>(&v), 4);
            return v;
        };

        // XOSC: STATUS (0x40024004) reports STABLE (bit 31) - xosc_init()
        // spins on it
        QVERIFY(r32(0x40024004) & 0x80000000u);

        // PLL_SYS at 0x40028000: PLL_CS (offset 0x10) reports LOCK (bit 8)
        QVERIFY(r32(0x40028010) & 0x100u);
        // PLL_USB at 0x4002C000
        QVERIFY(r32(0x4002C010) & 0x100u);

        // CLOCKS: glitchless muxes track CTRL.SRC in SELECTED
        w32(0x40008030, 2); // CLK_REF_CTRL = XOSC
        QCOMPARE(r32(0x40008038), 0x4u); // CLK_REF_SELECTED
        w32(0x4000803C, 1); // CLK_SYS_CTRL = aux
        QCOMPARE(r32(0x40008044), 0x2u); // CLK_SYS_SELECTED
        w32(0x4000B03C, 1); // CLR alias: back to clk_ref
        QCOMPARE(r32(0x40008044), 0x1u);
        w32(0x4000A03C, 1); // SET alias: select aux
        QCOMPARE(r32(0x40008044), 0x2u);
        w32(0x4000903C, 1); // XOR alias: toggle back to clk_ref
        QCOMPARE(r32(0x40008044), 0x1u);
        w32(0x4000F000, 0x01FFFFFF); // CLR alias: release all peripheral resets
        QCOMPARE(r32(0x4000C008), 0x01FFFFFFu);

        // TIMER: 1 us per 125 CPU cycles; TIMELR (0x0C) latches TIMEHR (0x08)
        emu.start();
        emu.run(125 * 100); // 100 us
        uint32_t lo1 = r32(0x4005400C);
        uint32_t hi1 = r32(0x40054008);
        emu.run(125 * 50);
        uint32_t lo2 = r32(0x4005400C);
        uint32_t hi2 = r32(0x40054008);
        QCOMPARE(hi1, 0u);
        QCOMPARE(hi2, 0u);
        QVERIFY2(lo2 > lo1, "TIMER did not advance with CPU cycles");
        QVERIFY(r32(0x40054028) >= lo2); // TIMERAWL consistent with latch

        // I2C0 at 0x40044000: the Pico SDK blocking flow (TX_EMPTY per
        // DATA_CMD, STOP_DET, RX_FULL + auto-increment on multi-byte reads)
        emu.reset();
        w32(0x4004406C, 0);      // IC_ENABLE = 0
        w32(0x40044000, 0x165);  // IC_CON: master | fast | TX_EMPTY_CTRL
        w32(0x40044004, 0x68);   // IC_TAR = MPU6050
        w32(0x4004406C, 1);      // IC_ENABLE = 1

        w32(0x40044010, 0x6B);   // write reg 0x6B (no STOP: nostop write)
        QVERIFY(r32(0x40044034) & 0x10);  // TX_EMPTY
        w32(0x40044010, 0x00 | 0x200);    // data 0x00 + STOP
        QVERIFY(r32(0x40044034) & 0x10);
        QVERIFY(r32(0x40044034) & 0x200); // STOP_DET
        w32(0x40044060, 0);      // clear STOP_DET

        // Write a 14-byte pattern to regs 0x3B..0x48, then read it back with
        // a combined write-addr + repeated-start read (auto-increment)
        w32(0x40044010, 0x3B);
        QVERIFY(r32(0x40044034) & 0x10);
        for (uint32_t i = 0; i < 14; ++i) {
            uint32_t cmd = 0xA0 + i | (i == 13 ? 0x200u : 0u);
            w32(0x40044010, cmd);
            QVERIFY(r32(0x40044034) & 0x10);
        }
        QVERIFY(r32(0x40044034) & 0x200);
        w32(0x40044060, 0);

        w32(0x40044010, 0x3B);   // register address (nostop)
        QVERIFY(r32(0x40044034) & 0x10);
        for (uint32_t i = 0; i < 14; ++i) {
            uint32_t cmd = 0x100u | (i == 0 ? 0x400u : 0u) | (i == 13 ? 0x200u : 0u);
            w32(0x40044010, cmd);
            QVERIFY(r32(0x40044034) & 0x04); // RX_FULL
            uint32_t byte = r32(0x40044010) & 0xFF;
            QCOMPARE(byte, 0xA0 + i);        // auto-increment across registers
        }

        // WHO_AM_I (0x75) reads 0x68 through the emulated MPU6050
        w32(0x40044010, 0x75);
        QVERIFY(r32(0x40044034) & 0x10);
        w32(0x40044010, 0x100u | 0x400u | 0x200u);
        QVERIFY(r32(0x40044034) & 0x04);
        QCOMPARE(r32(0x40044010) & 0xFF, 0x68u);

        // PWM at 0x40050000: CH0 TOP/CC/CSR and the global EN feed the
        // EmulatorBridge motor mapping
        w32(0x40050010, 255);            // CH0_TOP
        w32(0x4005100C, 0x80 | (0x40u << 16)); // CH0_CC XOR alias
        w32(0x40052000, 0x01);           // CH0_CSR SET alias: EN
        QVERIFY(emu.pwm() != nullptr);
        QCOMPARE(emu.pwm()->sliceTop(0), uint16_t(255));
        QCOMPARE(emu.pwm()->channelLevel(0, 0), uint16_t(0x80));
        QCOMPARE(emu.pwm()->channelLevel(0, 1), uint16_t(0x40));
        QVERIFY(emu.pwm()->sliceEnabled(0));
    }
};

QTEST_MAIN(TestEmulatorStubs)
#include "test_emulator.moc"
