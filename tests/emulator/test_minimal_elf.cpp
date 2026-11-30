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

    // Real-firmware instruction mix: MOV (LSL #0) copies, ADD/SUB reg/imm3,
    // 64-bit add/sub carry chains (ADCS/SBCS), signed/unsigned compares with
    // the correct carry/overflow flags and BLX (register) function-pointer
    // calls - exactly the patterns GCC emits for Pico SDK firmware (memcpy,
    // soft-float, struct copies). Encodings verified against
    // arm-none-eabi-gcc -mcpu=cortex-m0plus. Results are written to
    // 0x20000200.. for the test to check.
    static bool writeCpuSemanticsElf(const QString& path) {
        const quint32 loadAddr = 0x10000000;
        const quint32 codeAddr = 0x10000300;
        const int fileSize = 0x400;
        const int dataOffset = 0x80;

        QByteArray file;
        // ELF header (52 bytes)
        file.append("\x7f""ELF", 4);
        file.append(char(1)); file.append(char(1)); file.append(char(1));
        file.append(QByteArray(9, '\0'));
        appendU16(file, 2);       // ET_EXEC
        appendU16(file, 40);      // EM_ARM
        appendU32(file, 1);
        appendU32(file, codeAddr | 1); // e_entry (Thumb)
        appendU32(file, 52);
        appendU32(file, 0);
        appendU32(file, 0x05000000);
        appendU16(file, 52);
        appendU16(file, 32);
        appendU16(file, 1);
        appendU16(file, 0); appendU16(file, 0); appendU16(file, 0);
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
        poke32(0x000, 0x20004000);    // initial SP
        poke32(0x004, codeAddr | 1); // reset handler (Thumb)

        const int codeOff = int(codeAddr - loadAddr);
        const quint16 code[] = {
            0x2042, // movs r0, #0x42
            0x0001, // movs r1, r0        (LSL #0 = MOV: copy, must not zero)
            0x000a, // movs r2, r1
            0x188b, // adds r3, r1, r2    (ADD reg form)
            0x1a5c, // subs r4, r3, r1    (SUB reg form)
            0x1de5, // adds r5, r4, #7    (ADD imm3 form)
            0x1eee, // subs r6, r5, #3    (SUB imm3 form)
            0x4815, // ldr r0, [pc, #84]  -> 0x20000200 (result base)
            0x6001, // str r1, [r0, #0]
            0x6042, // str r2, [r0, #4]
            0x6083, // str r3, [r0, #8]
            0x60c4, // str r4, [r0, #12]
            0x6105, // str r5, [r0, #16]
            0x6146, // str r6, [r0, #20]
            0x21ff, // movs r1, #0xff
            0x0609, // lsls r1, r1, #24   -> 0xFF000000
            0x1849, // adds r1, r1, r1    -> 0xFE000000, carry out
            0x2200, // movs r2, #0
            0x4152, // adcs r2, r2        -> r2 = 0 + 0 + carry = 1
            0x6181, // str r1, [r0, #24]
            0x61c2, // str r2, [r0, #28]
            0x2300, // movs r3, #0
            0x2401, // movs r4, #1
            0x2501, // movs r5, #1
            0x2600, // movs r6, #0
            0x1b5b, // subs r3, r3, r5    -> 0xFFFFFFFF, borrow (C=0)
            0x41b4, // sbcs r4, r6        -> 1 - 0 - 1 = 0, C = NOT borrow
            0x6203, // str r3, [r0, #32]
            0x6244, // str r4, [r0, #36]
            0x2580, // movs r5, #0x80
            0x062d, // lsls r5, r5, #24   -> 0x80000000 (-2^31)
            0x2601, // movs r6, #1
            0x42b5, // cmp r5, r6         -> -2^31 < 1 signed (N != V)
            0xdb01, // blt +2             must be taken
            0x2722, // movs r7, #0x22     (wrong-marker)
            0xe000, // b +0               skip
            0x2711, // movs r7, #0x11     (taken-marker)
            0x6287, // str r7, [r0, #40]
            0x42ae, // cmp r6, r5         -> 1 < 0x80000000 unsigned (borrow)
            0xd201, // bcs +2             must NOT be taken (C = NOT borrow)
            0x2733, // movs r7, #0x33     (borrow-correct marker)
            0xe000, // b +0
            0x2744, // movs r7, #0x44     (wrong-marker)
            0x62c7, // str r7, [r0, #44]
            0x4b03, // ldr r3, [pc, #12]  -> thumb_fn | 1
            0x4798, // blx r3             (BLX register: link + call)
            0x6307, // str r7, [r0, #48]
            0xe7fe, // b .
            // thumb_fn (0x10000360):
            0x2755, // movs r7, #0x55
            0x4770, // bx lr
        };
        for (int i = 0; i < int(sizeof(code) / sizeof(code[0])); ++i) {
            seg[codeOff + i * 2 + 0] = char(code[i] & 0xFF);
            seg[codeOff + i * 2 + 1] = char((code[i] >> 8) & 0xFF);
        }
        poke32(0x364, 0x20000200);            // literal: result base
        poke32(0x368, codeAddr + 0x60 + 1);   // literal: thumb_fn | 1

        file.append(seg);
        if (file.size() != dataOffset + fileSize) return false;

        QFile out(path);
        if (!out.open(QIODevice::WriteOnly)) return false;
        out.write(file);
        out.close();
        return true;
    }

    // Thumb-1 extend/reverse instructions (UXTH/UXTB/SXTH/SXTB, REV/REV16/
    // REVSH), the ADD/SUB SP immediate round trip, and the emulated boot ROM
    // lookup flow exactly as the Pico SDK uses it (rom_func_lookup: halfword
    // pointers at ROM 0x14/0x18, rom_table_lookup(table, code), then a call
    // through the returned stub). Missing UXTH halted every real firmware at
    // its first short-cast, and the inverted ADD/SUB SP bit made stacks grow
    // upward into data. The boot ROM flow is what the SDK startup uses for
    // memset/memcpy (motors never spooled up in CI). Encodings verified
    // against arm-none-eabi-as -mcpu=cortex-m0plus. Test A writes results to
    // 0x20000300.., Test B (boot ROM) to 0x20000380..
    static bool writeThumbMiscElf(const QString& path) {
        const quint32 loadAddr = 0x10000000;
        const quint32 codeAddr = 0x10000300;
        const int fileSize = 0x400;
        const int dataOffset = 0x80;

        QByteArray file;
        // ELF header (52 bytes)
        file.append("\x7f""ELF", 4);
        file.append(char(1)); file.append(char(1)); file.append(char(1));
        file.append(QByteArray(9, '\0'));
        appendU16(file, 2);       // ET_EXEC
        appendU16(file, 40);      // EM_ARM
        appendU32(file, 1);
        appendU32(file, codeAddr | 1); // e_entry (Thumb)
        appendU32(file, 52);
        appendU32(file, 0);
        appendU32(file, 0x05000000);
        appendU16(file, 52);
        appendU16(file, 32);
        appendU16(file, 1);
        appendU16(file, 0); appendU16(file, 0); appendU16(file, 0);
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
        poke32(0x000, 0x20004000);    // initial SP
        poke32(0x004, codeAddr | 1); // reset handler (Thumb)

        const int codeOff = int(codeAddr - loadAddr);
        const quint16 code[] = {
            // ---- Test A: extend/reverse + ADD/SUB SP ----
            0x481d, // ldr r0, [pc, #116] -> 0x80FF7CC4
            0xb281, // uxth r1, r0
            0xb2c2, // uxtb r2, r0
            0xb203, // sxth r3, r0
            0xb244, // sxtb r4, r0
            0xba05, // rev r5, r0
            0xba46, // rev16 r6, r0
            0xbac7, // revsh r7, r0
            0x46e8, // mov r8, sp
            0xb099, // sub sp, #100
            0x46e9, // mov r9, sp
            0xb019, // add sp, #100
            0x46ea, // mov sl, sp
            0x4818, // ldr r0, [pc, #96]  -> 0x20000300 (results)
            0x6001, // str r1, [r0, #0]
            0x6042, // str r2, [r0, #4]
            0x6083, // str r3, [r0, #8]
            0x60c4, // str r4, [r0, #12]
            0x6105, // str r5, [r0, #16]
            0x6146, // str r6, [r0, #20]
            0x6187, // str r7, [r0, #24]
            0x4641, // mov r1, r8
            0x61c1, // str r1, [r0, #28]
            0x4649, // mov r1, r9
            0x6201, // str r1, [r0, #32]
            0x4651, // mov r1, sl
            0x6241, // str r1, [r0, #36]
            // ---- Test B: boot ROM lookup (SDK rom_func_lookup pattern) ----
            0x2614, // movs r6, #20
            0x8834, // ldrh r4, [r6, #0]  -> function table halfword at ROM 0x14
            0x2618, // movs r6, #24
            0x8833, // ldrh r3, [r6, #0]  -> lookup stub halfword at ROM 0x18
            0x0020, // movs r0, r4
            0x490f, // ldr r1, [pc, #60]  -> 0x534D ('M','S' memset)
            0x4798, // blx r3             -> rom_table_lookup(table, code)
            0x0005, // movs r5, r0        -> returned stub
            0x480f, // ldr r0, [pc, #60]  -> 0x20000200 (buf)
            0x21ab, // movs r1, #0xab
            0x2210, // movs r2, #16
            0x47a8, // blx r5             -> memset(buf, 0xAB, 16)
            0x4e0d, // ldr r6, [pc, #52]  -> 0x20000200
            0x7837, // ldrb r7, [r6, #0]
            0x7bf0, // ldrb r0, [r6, #15]
            0x0200, // lsls r0, r0, #8
            0x4307, // orrs r7, r0        -> 0xABAB
            0x4e0b, // ldr r6, [pc, #44]  -> 0x20000380 (results)
            0x6037, // str r7, [r6, #0]
            0x0020, // movs r0, r4
            0x490b, // ldr r1, [pc, #44]  -> 0x3350 ('P','3' popcount32)
            0x4798, // blx r3
            0x0005, // movs r5, r0
            0x480a, // ldr r0, [pc, #40]  -> 0xF0F0F0F0
            0x47a8, // blx r5             -> popcount32 = 16
            0x6070, // str r0, [r6, #4]
            0x0020, // movs r0, r4
            0x4909, // ldr r1, [pc, #36]  -> 0x5A5A ('Z','Z' unknown)
            0x4798, // blx r3             -> must return NULL
            0x60b0, // str r0, [r6, #8]
            0x4f09, // ldr r7, [pc, #36]  -> 0xC0DE600D
            0x60f7, // str r7, [r6, #12]
            0xe7fe, // b .
        };
        for (int i = 0; i < int(sizeof(code) / sizeof(code[0])); ++i) {
            seg[codeOff + i * 2 + 0] = char(code[i] & 0xFF);
            seg[codeOff + i * 2 + 1] = char((code[i] >> 8) & 0xFF);
        }
        // Literal pool (at code offsets 0x78-0x9B)
        poke32(codeOff + 0x78, 0x80FF7CC4);
        poke32(codeOff + 0x7c, 0x20000300);
        poke32(codeOff + 0x80, 0x0000534D);
        poke32(codeOff + 0x84, 0x20000200);
        poke32(codeOff + 0x88, 0x20000380);
        poke32(codeOff + 0x8c, 0x00003350);
        poke32(codeOff + 0x90, 0xF0F0F0F0);
        poke32(codeOff + 0x94, 0x00005A5A);
        poke32(codeOff + 0x98, 0xC0DE600D);

        file.append(seg);
        if (file.size() != dataOffset + fileSize) return false;

        QFile out(path);
        if (!out.open(QIODevice::WriteOnly)) return false;
        out.write(file);
        out.close();
        return true;
    }
    // Minimal ELF with a real section header table + .symtab/.strtab, to lock
    // symbol lookup (used by the fixture tests for g_who_am_i_result). Symbol
    // names must terminate at the NUL byte - a substr() to the end of the
    // string table made every lookup fail.
    static bool writeSymtabElf(const QString& path) {
        const quint32 loadAddr = 0x10000000;
        const quint32 codeAddr = 0x10000300;
        const int dataOffset = 0x80;   // segment payload offset in file
        const int fileSize = 0x400;
        const int symtabOff = dataOffset + fileSize; // 0x480
        const int strtabOff = symtabOff + 3 * 16;    // 0x4B0
        const int shstrOff = 0x4C4;
        const int shdrOff = 0x4E8;     // 5 * 40 byte section headers
        const int totalSize = shdrOff + 5 * 40;

        QByteArray file;
        // ELF header (52 bytes)
        file.append("\x7f""ELF", 4);
        file.append(char(1)); file.append(char(1)); file.append(char(1));
        file.append(QByteArray(9, '\0'));
        appendU16(file, 2);       // ET_EXEC
        appendU16(file, 40);      // EM_ARM
        appendU32(file, 1);
        appendU32(file, codeAddr | 1); // e_entry (Thumb)
        appendU32(file, 52);      // e_phoff
        appendU32(file, quint32(shdrOff)); // e_shoff
        appendU32(file, 0x05000000);
        appendU16(file, 52);
        appendU16(file, 32);
        appendU16(file, 1);
        appendU16(file, 40);      // e_shentsize
        appendU16(file, 5);       // e_shnum
        appendU16(file, 4);       // e_shstrndx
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

        // Segment payload: vector table + two Thumb instructions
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
        seg[codeOff + 2] = char(0xFE); seg[codeOff + 3] = char(0xE7); // b .
        file.append(seg);
        if (file.size() != symtabOff) return false;

        // .symtab: null + g_marker (data) + g_code (function)
        auto appendSym = [](QByteArray& b, quint32 name, quint32 value,
                                quint32 size, quint8 info, quint16 shndx) {
            appendU32(b, name);
            appendU32(b, value);
            appendU32(b, size);
            b.append(char(info));
            b.append(char(0)); // st_other
            appendU16(b, shndx);
        };
        appendSym(file, 0, 0, 0, 0, 0);
        appendSym(file, 1, 0x20000200, 4, (1 << 4) | 1, 1);   // "g_marker"
        appendSym(file, 10, codeAddr | 1, 2, (1 << 4) | 2, 1); // "g_code"
        if (file.size() != strtabOff) return false;

        // .strtab: \0 g_marker\0 g_code\0
        file.append(QByteArray("\0g_marker\0g_code\0", 18));
        file.append(QByteArray(shstrOff - file.size(), '\0'));

        // .shstrtab: \0 .text\0 .symtab\0 .strtab\0 .shstrtab\0
        file.append(QByteArray("\0.text\0.symtab\0.strtab\0.shstrtab\0", 34));
        file.append(QByteArray(shdrOff - file.size(), '\0'));

        // Section headers (5 x 40 bytes)
        auto appendShdr = [](QByteArray& b, quint32 name, quint32 type,
                                 quint32 flags, quint32 addr, quint32 offset,
                                 quint32 size, quint32 link, quint32 info,
                                 quint32 align, quint32 entsize) {
            appendU32(b, name); appendU32(b, type); appendU32(b, flags);
            appendU32(b, addr); appendU32(b, offset); appendU32(b, size);
            appendU32(b, link); appendU32(b, info);
            appendU32(b, align); appendU32(b, entsize);
        };
        appendShdr(file, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);                    // [0] null
        appendShdr(file, 1, 1, 0x6, codeAddr, quint32(dataOffset + codeOff), 4, 0, 0, 4, 0); // [1] .text
        appendShdr(file, 7, 2, 0, 0, quint32(symtabOff), 48, 3, 1, 4, 16); // [2] .symtab
        appendShdr(file, 15, 3, 0, 0, quint32(strtabOff), 18, 0, 0, 1, 0); // [3] .strtab
        appendShdr(file, 23, 3, 0, 0, quint32(shstrOff), 34, 0, 0, 1, 0);  // [4] .shstrtab
        if (file.size() != totalSize) return false;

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

    void testCpuInstructionSemantics() {
        // Regression for the real-firmware failures: ADD/SUB reg/imm3 was
        // misdecoded as shifts and MOV (LSL #0) zeroed its destination, so
        // every real Pico SDK firmware computed garbage (motors never spooled
        // up, WHO_AM_I reads failed). Also locks in ARM carry/overflow flag
        // semantics for the ADCS/SBCS chains used by soft-float and 64-bit
        // arithmetic, plus BLX (register).
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString elfPath = dir.path() + "/cpu_semantics.elf";
        QVERIFY(writeCpuSemanticsElf(elfPath));

        Emulator emu;
        QVERIFY2(emu.loadFirmware(elfPath), qPrintable("load failed: " + emu.lastError()));
        emu.start();
        emu.run(10000, std::chrono::milliseconds(5000));

        auto readWord = [&emu](quint32 addr) -> quint32 {
            quint32 v = 0;
            emu.readMemory(addr, reinterpret_cast<uint8_t*>(&v), 4);
            return v;
        };

        QCOMPARE(readWord(0x20000200 + 0x00), 0x42u);        // movs r1, r0 copied
        QCOMPARE(readWord(0x20000200 + 0x04), 0x42u);        // movs r2, r1 copied
        QCOMPARE(readWord(0x20000200 + 0x08), 0x84u);        // adds r3, r1, r2
        QCOMPARE(readWord(0x20000200 + 0x0C), 0x42u);        // subs r4, r3, r1
        QCOMPARE(readWord(0x20000200 + 0x10), 0x49u);        // adds r5, r4, #7
        QCOMPARE(readWord(0x20000200 + 0x14), 0x46u);        // subs r6, r5, #3
        QCOMPARE(readWord(0x20000200 + 0x18), 0xFE000000u);  // add carry chain lo
        QCOMPARE(readWord(0x20000200 + 0x1C), 0x00000001u);  // adcs picked up carry
        QCOMPARE(readWord(0x20000200 + 0x20), 0xFFFFFFFFu);  // sub borrow chain lo
        QCOMPARE(readWord(0x20000200 + 0x24), 0x00000000u);  // sbcs NOT-borrow
        QCOMPARE(readWord(0x20000200 + 0x28), 0x00000011u);  // blt taken (N != V)
        QCOMPARE(readWord(0x20000200 + 0x2C), 0x00000033u);  // unsigned borrow (C)
        QCOMPARE(readWord(0x20000200 + 0x30), 0x00000055u);  // blx r3 round trip
    }

    void testThumbExtendRevAndSpAdjust() {
        // Regression: the whole Thumb-1 extend family (UXTH/UXTB/SXTH/SXTB)
        // and byte reversal (REV/REV16/REVSH) were missing from the decode -
        // real firmware halts on its first unsigned short cast. Also locks the
        // ADD/SUB SP immediate bit (bit 7: 0=ADD, 1=SUB) which was inverted,
        // making stacks grow upward into data on large frames.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString elfPath = dir.path() + "/thumb_misc.elf";
        QVERIFY(writeThumbMiscElf(elfPath));

        Emulator emu;
        QVERIFY2(emu.loadFirmware(elfPath), qPrintable("load failed: " + emu.lastError()));
        emu.start();
        emu.run(10000, std::chrono::milliseconds(5000));

        auto readWord = [&emu](quint32 addr) -> quint32 {
            quint32 v = 0;
            emu.readMemory(addr, reinterpret_cast<uint8_t*>(&v), 4);
            return v;
        };

        QCOMPARE(readWord(0x20000300 + 0x00), 0x00007CC4u);  // uxth
        QCOMPARE(readWord(0x20000300 + 0x04), 0x000000C4u);  // uxtb
        QCOMPARE(readWord(0x20000300 + 0x08), 0x00007CC4u);  // sxth
        QCOMPARE(readWord(0x20000300 + 0x0C), 0xFFFFFFC4u);  // sxtb
        QCOMPARE(readWord(0x20000300 + 0x10), 0xC47CFF80u);  // rev
        QCOMPARE(readWord(0x20000300 + 0x14), 0xFF80C47Cu);  // rev16
        QCOMPARE(readWord(0x20000300 + 0x18), 0xFFFFC47Cu);  // revsh

        const quint32 spBefore = readWord(0x20000300 + 0x1C);
        const quint32 spAfterSub = readWord(0x20000300 + 0x20);
        const quint32 spAfterAdd = readWord(0x20000300 + 0x24);
        QCOMPARE(spBefore - spAfterSub, 100u);  // sub sp, #100 shrinks the stack
        QCOMPARE(spAfterAdd, spBefore);         // add sp, #100 restores it
    }

    void testBootRomFunctionLookup() {
        // Regression for the CI fixture failures: SDK startup resolves
        // memset/memcpy through rom_func_lookup() - halfword pointers at ROM
        // 0x14/0x18, rom_table_lookup(table, code), then a call through the
        // returned stub. The emulator never patched the ROM root pointers, so
        // the SDK called into raw second-stage-bootloader bytes and the
        // firmware died before main() (motors never spooled up, WHO_AM_I
        // reads failed). This runs the exact SDK lookup pattern and checks
        // the memset stub ('M','S'), popcount32 ('P','3') and that unknown
        // codes return NULL.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString elfPath = dir.path() + "/thumb_misc.elf";
        QVERIFY(writeThumbMiscElf(elfPath));

        Emulator emu;
        QVERIFY2(emu.loadFirmware(elfPath), qPrintable("load failed: " + emu.lastError()));
        emu.start();
        emu.run(10000, std::chrono::milliseconds(5000));

        auto readWord = [&emu](quint32 addr) -> quint32 {
            quint32 v = 0;
            emu.readMemory(addr, reinterpret_cast<uint8_t*>(&v), 4);
            return v;
        };

        QCOMPARE(readWord(0x20000380 + 0x00), 0x0000ABABu);  // ROM memset filled the buffer
        QCOMPARE(readWord(0x20000380 + 0x04), 16u);          // ROM popcount32(0xF0F0F0F0)
        QCOMPARE(readWord(0x20000380 + 0x08), 0u);           // unknown code -> NULL
        QCOMPARE(readWord(0x20000380 + 0x0C), 0xC0DE600Du);  // flow completed
    }

    void testSymbolLookup() {
        // Regression: symbol names must stop at the NUL byte. The name lookup
        // used substr() to the end of the string table, so every symbol
        // carried trailing garbage and symbolAddress() always returned 0 -
        // which made the fixture tests fail with "g_who_am_i_result symbol
        // missing".
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString elfPath = dir.path() + "/symtab.elf";
        QVERIFY(writeSymtabElf(elfPath));

        Emulator emu;
        QVERIFY2(emu.loadFirmware(elfPath), qPrintable("load failed: " + emu.lastError()));

        QCOMPARE(emu.symbolAddress("g_marker"), 0x20000200u);
        QCOMPARE(emu.symbolAddress("g_code"), 0x10000301u);
        QCOMPARE(emu.symbolAddress("no_such_symbol"), 0u);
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