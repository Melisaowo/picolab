#include <QtTest/QtTest>
#include <QTemporaryDir>
#include <QFile>

#include "emulator.h"
#include "logger.h"

using namespace picolab;

// Loads and runs a synthetic Cortex-M0+ ELF built at test time. This covers
// the full firmware path (ELF parse, vector table boot, Thumb execution) that
// the Emulate menu uses - without needing the Pico SDK firmware fixture, so it
// runs on every machine.
class TestMinimalElf : public QObject {
    Q_OBJECT

private:
    static void appendU16(QByteArray& b, quint16 v) {
        b.append(char(v & 0xFF));
        b.append(char((v >> 8) & 0xFF));
    }

    static void appendU32(QByteArray& b, quint32 v) {
        b.append(char(v & 0xFF));
        b.append(char((v >> 8) & 0xFF));
        b.append(char((v >> 16) & 0xFF));
        b.append(char((v >> 24) & 0xFF));
    }

    // Minimal ELF32/ARM executable:
    //   0x10000000: word  initial SP  = 0x20004000
    //   0x10000004: word  reset vector = 0x10000301 (Thumb)
    //   0x10000300: code  movs r0, #0x42; adds r0, #1; b .
    static bool writeMinimalElf(const QString& path) {
        const quint32 loadAddr = 0x10000000;
        const quint32 codeAddr = 0x10000300;
        const int fileSize = 0x400;
        const int dataOffset = 0x80; // segment payload offset in file

        QByteArray file;

        // ELF header (52 bytes)
        file.append("\x7f""ELF", 4);
        file.append(char(1)); // EI_CLASS: 32-bit
        file.append(char(1)); // EI_DATA: little-endian
        file.append(char(1)); // EI_VERSION
        file.append(QByteArray(9, '\0')); // padding / ABI
        appendU16(file, 2);       // e_type: ET_EXEC
        appendU16(file, 40);      // e_machine: EM_ARM
        appendU32(file, 1);       // e_version
        appendU32(file, codeAddr | 1); // e_entry (Thumb)
        appendU32(file, 52);      // e_phoff
        appendU32(file, 0);       // e_shoff (no section headers)
        appendU32(file, 0x05000000); // e_flags: EABI v5
        appendU16(file, 52);      // e_ehsize
        appendU16(file, 32);      // e_phentsize
        appendU16(file, 1);       // e_phnum
        appendU16(file, 0);       // e_shentsize
        appendU16(file, 0);       // e_shnum
        appendU16(file, 0);       // e_shstrndx
        if (file.size() != 52) return false;

        // Program header (32 bytes)
        appendU32(file, 1);            // p_type: PT_LOAD
        appendU32(file, dataOffset);   // p_offset
        appendU32(file, loadAddr);     // p_vaddr
        appendU32(file, loadAddr);     // p_paddr
        appendU32(file, quint32(fileSize)); // p_filesz
        appendU32(file, quint32(fileSize)); // p_memsz
        appendU32(file, 5);            // p_flags: read + execute
        appendU32(file, 4);            // p_align
        if (file.size() != 84) return false;

        // Padding up to the segment payload
        file.append(QByteArray(dataOffset - file.size(), '\0'));

        // Segment payload: zeros with the vector table and the Thumb code
        QByteArray seg(fileSize, '\0');
        auto poke32 = [&seg](int off, quint32 v) {
            seg[off + 0] = char(v & 0xFF);
            seg[off + 1] = char((v >> 8) & 0xFF);
            seg[off + 2] = char((v >> 16) & 0xFF);
            seg[off + 3] = char((v >> 24) & 0xFF);
        };
        poke32(0x000, 0x20004000);        // initial SP
        poke32(0x004, codeAddr | 1);     // reset handler (Thumb)
        const int codeOff = int(codeAddr - loadAddr);
        seg[codeOff + 0] = char(0x42); seg[codeOff + 1] = char(0x20); // movs r0, #0x42
        seg[codeOff + 2] = char(0x01); seg[codeOff + 3] = char(0x30); // adds r0, #1
        seg[codeOff + 4] = char(0xFE); seg[codeOff + 5] = char(0xE7); // b .
        file.append(seg);
        if (file.size() != dataOffset + fileSize) return false;

        QFile out(path);
        if (!out.open(QIODevice::WriteOnly)) return false;
        out.write(file);
        out.close();
        return true;
    }

    // A realistic Pico SDK firmware layout: boot2 stub at 0x10000000 (256 B),
    // the vector table at 0x10000100 (after BOOT2_SIZE) and crt0-style startup
    // code that copies .data, zeroes .bss and writes a marker - mirroring how
    // real SDK firmware (blink, quadcopter templates) is laid out.
    static bool writeSdkStyleElf(const QString& path) {
        const quint32 loadAddr = 0x10000000;
        const int fileSize = 0x400;
        const int dataOffset = 0x80;

        QByteArray file;
        // ELF header (52 bytes)
        file.append("\x7f""ELF", 4);
        file.append(char(1));
        file.append(char(1));
        file.append(char(1));
        file.append(QByteArray(9, '\0'));
        appendU16(file, 2);
        appendU16(file, 40);
        appendU32(file, 1);
        appendU32(file, 0x10000201); // e_entry: reset handler (Thumb)
        appendU32(file, 52);
        appendU32(file, 0);
        appendU32(file, 0x05000000);
        appendU16(file, 52);
        appendU16(file, 32);
        appendU16(file, 1);
        appendU16(file, 0);
        appendU16(file, 0);
        appendU16(file, 0);
        if (file.size() != 52) return false;

        // Program header (32 bytes)
        appendU32(file, 1);
        appendU32(file, dataOffset);
        appendU32(file, loadAddr);
        appendU32(file, loadAddr);
        appendU32(file, quint32(fileSize));
        appendU32(file, quint32(fileSize));
        appendU32(file, 5);
        appendU32(file, 4);
        if (file.size() != 84) return false;

        file.append(QByteArray(dataOffset - file.size(), '\0'));

        QByteArray seg(fileSize, '\0');
        auto poke32 = [&seg](int off, quint32 v) {
            seg[off + 0] = char(v & 0xFF);
            seg[off + 1] = char((v >> 8) & 0xFF);
            seg[off + 2] = char((v >> 16) & 0xFF);
            seg[off + 3] = char((v >> 24) & 0xFF);
        };
        auto poke16 = [&seg](int off, quint16 v) {
            seg[off + 0] = char(v & 0xFF);
            seg[off + 1] = char((v >> 8) & 0xFF);
        };

        // 0x000-0x0FF: boot2 stub - left zeroed here, and crucially it must
        // not be mistaken for a vector table (a real boot2 is machine code).
        // Vector table at 0x10000100:
        poke32(0x100, 0x20042000); // initial SP
        poke32(0x104, 0x10000201); // reset handler (Thumb)

        // crt0-style startup at 0x10000200: copy one .data word
        // (0x10000380 -> 0x20000100), zero one .bss word (0x20000200),
        // round-trip a byte and a halfword through STRB/LDRB and STRH/LDRH,
        // write marker 0x12345678 to 0x20000300, then loop.
        const quint16 code[] = {
            0x480D, // 0x200: ldr r0, [pc, #0x34] -> 0x10000380
            0x490E, // 0x202: ldr r1, [pc, #0x38] -> 0x20000100
            0x4A0E, // 0x204: ldr r2, [pc, #0x38] -> 0x20000104
            0x6803, // 0x206: ldr r3, [r0]
            0x600B, // 0x208: str r3, [r1]
            0x3004, // 0x20a: adds r0, #4
            0x3104, // 0x20c: adds r1, #4
            0x4291, // 0x20e: cmp r1, r2
            0xD1F9, // 0x210: bne 0x206
            0x490C, // 0x212: ldr r1, [pc, #0x30] -> 0x20000200
            0x4A0C, // 0x214: ldr r2, [pc, #0x30] -> 0x20000204
            0x2300, // 0x216: movs r3, #0
            0x600B, // 0x218: str r3, [r1]
            0x3104, // 0x21a: adds r1, #4
            0x4291, // 0x21c: cmp r1, r2
            0xD1FB, // 0x21e: bne 0x218
            0x4B0A, // 0x220: ldr r3, [pc, #0x28] -> 0x12345678
            0x490B, // 0x222: ldr r1, [pc, #0x2c] -> 0x20000400
            0x700B, // 0x224: strb r3, [r1, #0]
            0x780C, // 0x226: ldrb r4, [r1, #0]
            0x604C, // 0x228: str r4, [r1, #4]
            0x810B, // 0x22a: strh r3, [r1, #8]
            0x890D, // 0x22c: ldrh r5, [r1, #8]
            0x60CD, // 0x22e: str r5, [r1, #12]
            0x4A08, // 0x230: ldr r2, [pc, #0x20] -> 0x20000300
            0x6013, // 0x232: str r3, [r2, #0]
            0xE7FE, // 0x234: b .
        };
        for (int i = 0; i < int(sizeof(code) / sizeof(code[0])); ++i) {
            poke16(0x200 + i * 2, code[i]);
        }

        // Literal pool
        poke32(0x238, 0x10000380); // .data source
        poke32(0x23c, 0x20000100); // .data destination
        poke32(0x240, 0x20000104); // .data end
        poke32(0x244, 0x20000200); // .bss start
        poke32(0x248, 0x20000204); // .bss end
        poke32(0x24c, 0x12345678); // marker value
        poke32(0x250, 0x20000400); // byte/half scratch area
        poke32(0x254, 0x20000300); // marker destination
        poke32(0x380, 0xCAFEBABE); // .data source content

        file.append(seg);
        if (file.size() != dataOffset + fileSize) return false;

        QFile out(path);
        if (!out.open(QIODevice::WriteOnly)) return false;
        out.write(file);
        out.close();
        return true;
    }

private slots:
    void initTestCase() {
        Logger::initialize(QTemporaryDir().path(), LogLevel::Debug);
        QLoggingCategory::setFilterRules("picolab.emulator.debug=false");
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void testLoadMinimalElf() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString elfPath = dir.path() + "/minimal.elf";
        QVERIFY(writeMinimalElf(elfPath));

        Emulator emu;
        QVERIFY2(emu.loadFirmware(elfPath), qPrintable("load failed: " + emu.lastError()));
        QVERIFY(emu.lastError().isEmpty());

        Emulator::Registers regs = emu.registers();
        QCOMPARE(regs.r[13], 0x20004000u);          // SP from the vector table
        QCOMPARE(regs.r[15] & ~1u, 0x10000300u);    // PC at the reset handler
    }

    void testBootSdkStyleLayout() {
        // Regression: real Pico SDK firmware keeps boot2 at 0x10000000 and the
        // vector table at 0x10000100. The generic boot must find and use it,
        // then run the firmware's own startup code (data copy, bss zero).
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString elfPath = dir.path() + "/sdk_style.elf";
        QVERIFY(writeSdkStyleElf(elfPath));

        Emulator emu;
        QVERIFY2(emu.loadFirmware(elfPath), qPrintable("load failed: " + emu.lastError()));

        Emulator::Registers regs = emu.registers();
        QCOMPARE(regs.r[13], 0x20042000u);       // SP from the VTOR table
        QCOMPARE(regs.r[15] & ~1u, 0x10000200u); // PC at the reset handler

        // Pre-seed the .bss area so the zeroing is observable
        const quint32 junk = 0xDEADBEEF;
        QVERIFY(emu.writeMemory(0x20000200, reinterpret_cast<const uint8_t*>(&junk), 4));

        emu.start();
        emu.run(100000);

        quint32 dataWord = 0;
        QVERIFY(emu.readMemory(0x20000100, reinterpret_cast<uint8_t*>(&dataWord), 4));
        QCOMPARE(dataWord, 0xCAFEBABEu); // .data copied by the startup code

        quint32 bssWord = 0xFFFFFFFF;
        QVERIFY(emu.readMemory(0x20000200, reinterpret_cast<uint8_t*>(&bssWord), 4));
        QCOMPARE(bssWord, 0u); // .bss zeroed

        quint32 marker = 0;
        QVERIFY(emu.readMemory(0x20000300, reinterpret_cast<uint8_t*>(&marker), 4));
        QCOMPARE(marker, 0x12345678u); // full startup path ran

        quint32 byteRoundtrip = 0;
        QVERIFY(emu.readMemory(0x20000404, reinterpret_cast<uint8_t*>(&byteRoundtrip), 4));
        QCOMPARE(byteRoundtrip, 0x78u); // STRB/LDRB round-trip

        quint32 halfRoundtrip = 0;
        QVERIFY(emu.readMemory(0x2000040C, reinterpret_cast<uint8_t*>(&halfRoundtrip), 4));
        QCOMPARE(halfRoundtrip, 0x5678u); // STRH/LDRH round-trip
    }

    void testRunMinimalElf() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString elfPath = dir.path() + "/minimal.elf";
        QVERIFY(writeMinimalElf(elfPath));

        Emulator emu;
        QVERIFY(emu.loadFirmware(elfPath));

        // The Emulate menu drives execution in slices; do the same here
        emu.start();
        QCOMPARE(emu.state(), Emulator::State::Running);
        emu.run(1000, std::chrono::milliseconds(2000));

        Emulator::Registers regs = emu.registers();
        QCOMPARE(regs.r[0], 0x43u);                 // 0x42 + 1 was executed
        QCOMPARE(regs.r[15] & ~1u, 0x10000304u);    // stuck in the b . loop
        QCOMPARE(emu.state(), Emulator::State::Running);

        // A second slice must keep working (no error state from cycle limits)
        emu.run(1000, std::chrono::milliseconds(2000));
        regs = emu.registers();
        QCOMPARE(regs.r[0], 0x43u);
        QCOMPARE(emu.state(), Emulator::State::Running);

        emu.stop();
        QCOMPARE(emu.state(), Emulator::State::Stopped);
    }
};

QTEST_MAIN(TestMinimalElf)
#include "test_minimal_elf.moc"