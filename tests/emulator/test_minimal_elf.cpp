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