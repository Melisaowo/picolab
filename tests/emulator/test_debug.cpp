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

class TestDebug : public QObject {
    Q_OBJECT

private slots:
    void testStepDebug() {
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

        // Check flash instructions at data_cpy loop and beyond
        std::cout << "=== Flash instructions around data_cpy ===" << std::endl;
        for (uint32_t addr = 0x10000228; addr < 0x10000260; addr += 2) {
            uint16_t instr;
            emu.readMemory(addr, reinterpret_cast<uint8_t*>(&instr), 2);
            std::cout << "Flash at 0x" << std::hex << addr << " = 0x" << std::hex << instr << std::dec << std::endl;
        }

        // Check flash instructions around timer setup
        std::cout << "=== Flash instructions around timer setup ===" << std::endl;
        for (uint32_t addr = 0x10000cb8; addr < 0x10000d00; addr += 2) {
            uint16_t instr;
            emu.readMemory(addr, reinterpret_cast<uint8_t*>(&instr), 2);
            std::cout << "Flash at 0x" << std::hex << addr << " = 0x" << std::hex << instr << std::dec << std::endl;
        }

        // Check literal pool address for LDR at 0x10000cb8
        std::cout << "=== Literal pool for timer base ===" << std::endl;
        for (uint32_t addr = 0x10000da0; addr < 0x10000dc0; addr += 4) {
            uint32_t val;
            emu.readMemory(addr, reinterpret_cast<uint8_t*>(&val), 4);
            std::cout << "Flash at 0x" << std::hex << addr << " = 0x" << std::hex << val << std::dec << std::endl;
        }

        // Check flash at literal pool addresses BEFORE starting
        uint32_t val;
        emu.readMemory(0x10000dd0, reinterpret_cast<uint8_t*>(&val), 4);
        std::cout << "Flash at 0x10000dd0 (timer base literal): 0x" << std::hex << val << std::dec << std::endl;
        emu.readMemory(0x10000dd4, reinterpret_cast<uint8_t*>(&val), 4);
        std::cout << "Flash at 0x10000dd4: 0x" << std::hex << val << std::dec << std::endl;
        emu.readMemory(0x10000dd8, reinterpret_cast<uint8_t*>(&val), 4);
        std::cout << "Flash at 0x10000dd8: 0x" << std::hex << val << std::dec << std::endl;
        emu.readMemory(0x10000dc8, reinterpret_cast<uint8_t*>(&val), 4);
        std::cout << "Flash at 0x10000dc8 (time_us_64 LDR): 0x" << std::hex << val << std::dec << std::endl;

        // Print ALL instructions from 0x10000db8 to 0x10000e40
        std::cout << "=== ALL Instructions 0x10000db8 to 0x10000e40 ===" << std::endl;
        for (uint32_t addr = 0x10000db8; addr <= 0x10000e40; addr += 2) {
            uint16_t instr;
            emu.readMemory(addr, reinterpret_cast<uint8_t*>(&instr), 2);
            std::cout << "Flash at 0x" << std::hex << addr << " = 0x" << std::hex << instr << std::dec << std::endl;
        }
        // Check .data LMA at 0x10001f98
        for (uint32_t addr = 0x10001f98; addr < 0x10002000; addr += 4) {
            if (emu.readMemory(addr, reinterpret_cast<uint8_t*>(&val), 4) && val != 0) {
                std::cout << "Flash .data LMA at 0x" << std::hex << addr << " = 0x" << val << std::dec << std::endl;
            }
        }
        // Check literal pool for timer base (should be at 0x10000d98)
        emu.readMemory(0x10000d98, reinterpret_cast<uint8_t*>(&val), 4);
        std::cout << "Flash at 0x10000d98 (literal pool): 0x" << std::hex << val << std::dec << std::endl;
        emu.readMemory(0x10000d9c, reinterpret_cast<uint8_t*>(&val), 4);
        std::cout << "Flash at 0x10000d9c (literal pool): 0x" << std::hex << val << std::dec << std::endl;
        // Check instruction at 0x10000cbc
        emu.readMemory(0x10000cbc, reinterpret_cast<uint8_t*>(&val), 2);
        std::cout << "Flash at 0x10000cbc (instruction): 0x" << std::hex << (val & 0xFFFF) << std::dec << std::endl;
        // Check RAM at timer base location after load
        emu.readMemory(0x20000220, reinterpret_cast<uint8_t*>(&val), 4);
        std::cout << "RAM at 0x20000220 before start: 0x" << std::hex << val << std::dec << std::endl;

        emu.start();

        // Step through first 2000000 cycles and log PC at key points
        for (int i = 0; i < 2000000; ++i) {
            auto regs_before = emu.registers();
            uint32_t pc_before = regs_before.r[15] & ~1u;
            emu.step();
            auto regs = emu.registers();
            uint32_t pc = regs.r[15] & ~1u;

            // Log LDR literal execution
            if (pc_before == 0x10000cb8) {
                std::cout << "LDR literal at 0x10000cb8: r3=" << std::hex << regs.r[3]
                          << " fp=" << regs.r[11] << std::dec << std::endl;
            }

            // Log BL instruction
            if (pc_before == 0x10000cc8) {
                std::cout << "BL timer_time_us_64 at 0x10000cc8: r0=" << std::hex << regs_before.r[0]
                          << " r8=" << regs_before.r[8] << " r3=" << regs_before.r[3] << std::dec << std::endl;
            }

            // Log at specific PCs of interest
            if (pc == 0x10001238 || pc == 0x10000db8 || pc == 0x10000dba ||
                pc == 0x10000dbc || pc == 0x10000dbe || pc == 0x10000dc0 ||
                pc == 0x10000dc2 || pc == 0x10000dc4 || pc == 0x10000dc8 ||
                pc == 0x10000dca || pc == 0x10000dcc || pc == 0x10000dce ||
                pc == 0x10000cc6 || pc == 0x10000cc8 ||
                pc == 0x10000cbc || pc == 0x10000cbe || pc == 0x10000cc0 ||
                pc == 0x10000cc2 || pc == 0x10000cc4) {
                std::cout << "Step " << i << ": PC=0x" << std::hex << pc
                          << " r0=" << regs.r[0] << " r1=" << regs.r[1]
                          << " r2=" << regs.r[2] << " r3=" << regs.r[3]
                          << " r4=" << regs.r[4] << " r8=" << regs.r[8] << " r11=" << regs.r[11] << std::dec << std::endl;
            }

            // Also log every 50000 steps
            if (i % 50000 == 0 && i > 0) {
                std::cout << "Step " << i << ": PC=0x" << std::hex << pc
                          << " r0=" << regs.r[0] << " r1=" << regs.r[1]
                          << " r2=" << regs.r[2] << " r3=" << regs.r[3]
                          << " r4=" << regs.r[4] << std::dec << std::endl;
            }

            // Log busy_wait_us loop registers
            if (pc >= 0x10000dc0 && pc <= 0x10000dd6) {
                std::cout << "BUSY_WAIT: Step " << i << " PC=0x" << std::hex << pc
                          << " r0=" << regs.r[0] << " r1=" << regs.r[1]
                          << " r2=" << regs.r[2] << " r3=" << regs.r[3]
                          << " r4=" << regs.r[4] << " r5=" << regs.r[5]
                          << " r6=" << regs.r[6] << " r7=" << regs.r[7] << std::dec << std::endl;
            }
        }

        auto regs = emu.registers();
        uint32_t pc = regs.r[15] & ~1u;
        std::cout << "Final: PC=0x" << std::hex << pc
                  << " r0=" << regs.r[0] << " r1=" << regs.r[1]
                  << " r2=" << regs.r[2] << " r3=" << regs.r[3]
                  << " r4=" << regs.r[4] << std::dec << std::endl;

        // Check RAM around timer base storage
        for (uint32_t addr = 0x20000200; addr < 0x20000250; addr += 4) {
            uint32_t val = 0;
            if (emu.readMemory(addr, reinterpret_cast<uint8_t*>(&val), 4) && val != 0) {
                std::cout << "RAM at 0x" << std::hex << addr << " = 0x" << val << std::dec << std::endl;
            }
        }
    }
};

QTEST_MAIN(TestDebug)
#include "test_debug.moc"
