#include "cpu.h"
#include "memory.h"
#include <QLoggingCategory>
#include <array>
#include <cstdint>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

class CortexM0Plus : public Cpu {
public:
    struct CpuState {
        Registers regs;
        bool halted = false;
        bool thumbState = true; // Cortex-M0+ is always Thumb
    };

    // NVIC/SCB register pointers (set by Emulator for interrupt handling)
    uint32_t* m_nvicIser = nullptr;
    uint32_t* m_nvicIcer = nullptr;
    uint32_t* m_nvicIspr = nullptr;
    uint32_t* m_nvicIcpr = nullptr;
    uint32_t* m_nvicIpr = nullptr;
    uint32_t* m_scbIcsr = nullptr;
    uint32_t* m_scbVtor = nullptr;
    uint32_t* m_scbShpr1 = nullptr;
    uint32_t* m_scbShpr2 = nullptr;
    uint32_t* m_scbShpr3 = nullptr;
    uint32_t* m_systickCsr = nullptr;
    uint32_t* m_systickRvr = nullptr;
    uint32_t* m_systickCvr = nullptr;

    explicit CortexM0Plus(Memory* memory)
        : m_memory(memory)
        , m_cycleCount(0)
        , m_timerCallback(nullptr)
        , m_pcCallback(nullptr)
        , m_writeWatchCallback(nullptr) {}

    ~CortexM0Plus() override = default;

    // Cpu interface: Run with max cycles and timeout, returning RunResult
    RunResult run(uint32_t maxCycles, std::chrono::milliseconds timeout = std::chrono::milliseconds(5000)) override {
        RunResult result;
        result.success = true;
        result.cyclesExecuted = 0;
        result.finalPc = 0;
        result.error.clear();

        auto startTime = std::chrono::steady_clock::now();

        for (uint32_t i = 0; i < maxCycles && !m_state.halted; ++i) {
            step();
            m_cycleCount++;
            result.cyclesExecuted = i + 1;
            result.finalPc = m_state.regs.r[15];

            // Call timer callback each cycle
            if (m_timerCallback) {
                m_timerCallback(1);
            }

            // Check timeout
            auto elapsed = std::chrono::steady_clock::now() - startTime;
            if (elapsed >= timeout) {
                result.success = false;
                result.error = "Timeout";
                break;
            }

            // Check PC callback
            uint32_t pc = m_state.regs.r[15] & ~1u;
            if (m_pcCallback && m_pcCallback(pc, m_state.regs)) {
                // PC callback handled the address (e.g., bootrom trampoline)
                continue;
            }
        }

        if (m_state.halted) {
            result.success = true;
        }

        return result;
    }

    void reset() override {
        m_cycleCount = 0;
        m_state.halted = false;
        m_state.thumbState = true;
        // SP from vector table (address 0)
        uint32_t sp = m_memory->read32(0x00000000);
        uint32_t pc = m_memory->read32(0x00000004);
        qCDebug(emulatorLog) << "CPU reset: SP=0x" << QString::number(sp, 16) << " PC=0x" << QString::number(pc, 16) << " (from vector table at 0x00000000/0x00000004)";
        m_state.regs.r[13] = sp;
        // PC from reset vector (address 4)
        m_state.regs.r[15] = pc | 1; // Thumb bit
        m_state.regs.xpsr = 0x01000000; // Thumb state bit
    }

    void step() override {
        if (m_state.halted) return;
        uint32_t pc = m_state.regs.r[15] & ~1u; // Mask Thumb bit for instruction fetch
        // Debug: trace when PC enters boot ROM area
        if (pc < 0x10000100) {
            qCWarning(emulatorLog) << "PC entered boot ROM: PC=0x" << QString::number(pc, 16) << " SP=0x" << QString::number(m_state.regs.r[13], 16) << " LR=0x" << QString::number(m_state.regs.r[14], 16);
        }
        // Debug: trace around the problem BL
        if (pc == 0x1000119e || pc == 0x10000de0 || pc == 0x30) {
            qCDebug(emulatorLog) << "STEP_ENTRY: PC=0x" << QString::number(pc, 16) << " SP=0x" << QString::number(m_state.regs.r[13], 16) << " LR=0x" << QString::number(m_state.regs.r[14], 16);
        }
        uint16_t instr = 0;
        if (!m_memory->read(pc, reinterpret_cast<uint8_t*>(&instr), 2)) {
            qCWarning(emulatorLog) << "CPU: Invalid instruction fetch at PC=0x" << QString::number(pc, 16);
            m_state.halted = true;
            return;
        }

        // Check for 32-bit Thumb instruction (first halfword top 5 bits >= 0x1D)
        // 32-bit Thumb instructions start with 11101 (0x1D), 11110 (0x1E), or 11111 (0x1F)
        uint16_t top5 = instr >> 11;
        if (top5 >= 0x1D) { // 0x1D, 0x1E, 0x1F = 11101, 11110, 11111
            // This is a 32-bit instruction - fetch second halfword
            uint16_t instr2 = 0;
            if (!m_memory->read(pc + 2, reinterpret_cast<uint8_t*>(&instr2), 2)) {
                qCWarning(emulatorLog) << "CPU: Invalid 32-bit instruction fetch at PC=0x" << QString::number(pc + 2, 16);
                m_state.halted = true;
                return;
            }
            qCDebug(emulatorLog) << "32-bit instruction: PC=0x" << QString::number(pc, 16)
                                 << " instr1=0x" << QString::number(instr, 16)
                                 << " instr2=0x" << QString::number(instr2, 16);
            // Debug BL instructions
            if ((instr & 0xF800) == 0xF000) {
                qCDebug(emulatorLog) << "BL detected at PC=0x" << QString::number(pc, 16) << " LR will be set to 0x" << QString::number((pc + 4) | 1, 16);
            }
            m_state.regs.r[15] = (pc + 4) | 1; // Increment PC by 4 for 32-bit instruction
            execute32(instr, instr2, pc);
        } else {
            // 16-bit instruction
            m_state.regs.r[15] = (pc + 2) | 1; // Increment PC and keep Thumb bit set
            // Debug: trace SP before PUSH at 0x10000de0
            if (pc == 0x10000de0) {
                qCDebug(emulatorLog) << "BEFORE PUSH at 0x10000de0: SP=0x" << QString::number(m_state.regs.r[13], 16) << " instr=0x" << QString::number(instr, 16);
            }
            // Debug: trace i2c_read_blocking patch at 0x10001744
            if (pc == 0x10001744 || pc == 0x10001746 || pc == 0x10001748 || pc == 0x1000174a) {
                qCDebug(emulatorLog) << "I2C_READ_PATCH: PC=0x" << QString::number(pc, 16) << " instr=0x" << QString::number(instr, 16) << " SP=0x" << QString::number(m_state.regs.r[13], 16) << " LR=0x" << QString::number(m_state.regs.r[14], 16);
            }
            // Debug: trace i2c_write_blocking and i2c_read_blocking calls
            if (pc == 0x100002c8 || pc == 0x100002ec) {
                qCDebug(emulatorLog) << "MAIN I2C CALL: PC=0x" << QString::number(pc, 16) << " instr=0x" << QString::number(instr, 16) << " SP=0x" << QString::number(m_state.regs.r[13], 16) << " LR=0x" << QString::number(m_state.regs.r[14], 16) << " R0=0x" << QString::number(m_state.regs.r[0], 16) << " R1=0x" << QString::number(m_state.regs.r[1], 16) << " R2=0x" << QString::number(m_state.regs.r[2], 16);
            }
            // Debug: trace main area
            if (pc >= 0x10000280 && pc <= 0x10000300) {
                qCDebug(emulatorLog) << "MAIN_FLOW: PC=0x" << QString::number(pc, 16) << " instr=0x" << QString::number(instr, 16) << " SP=0x" << QString::number(m_state.regs.r[13], 16) << " LR=0x" << QString::number(m_state.regs.r[14], 16) << " R0=0x" << QString::number(m_state.regs.r[0], 16) << " R1=0x" << QString::number(m_state.regs.r[1], 16) << " R2=0x" << QString::number(m_state.regs.r[2], 16);
            }
            execute(instr);
        }
        // Debug: trace full flow around data_cpy
        if (pc >= 0x10000202 && pc <= 0x10000210) {
            qCDebug(emulatorLog) << "FLOW: PC=0x" << QString::number(pc, 16) << " instr=0x" << QString::number(instr, 16)
                << " LR=0x" << QString::number(m_state.regs.r[14], 16)
                << " nextPC=0x" << QString::number(m_state.regs.r[15] & ~1u, 16);
        }
        if (pc == 0x10000236) { // BX LR at data_cpy_done
            qCDebug(emulatorLog) << "BX LR at data_cpy_done: LR=0x" << QString::number(m_state.regs.r[14], 16)
                << " nextPC=0x" << QString::number(m_state.regs.r[15] & ~1u, 16);
        }
        // Debug: trace clock_configure_internal calls/returns
        if (pc >= 0x10000b40 && pc <= 0x10000bf0) {
            qCDebug(emulatorLog) << "CLK_CFG: PC=0x" << QString::number(pc, 16) << " instr=0x" << QString::number(instr, 16)
                << " SP=0x" << QString::number(m_state.regs.r[13], 16)
                << " LR=0x" << QString::number(m_state.regs.r[14], 16)
                << " nextPC=0x" << QString::number(m_state.regs.r[15] & ~1u, 16);
        }
        // Debug: trace around main/bss_fill area
        if (pc >= 0x10001190 && pc <= 0x10001200) {
            qCDebug(emulatorLog) << "MAIN_AREA: PC=0x" << QString::number(pc, 16) << " instr=0x" << QString::number(instr, 16)
                << " SP=0x" << QString::number(m_state.regs.r[13], 16)
                << " LR=0x" << QString::number(m_state.regs.r[14], 16)
                << " nextPC=0x" << QString::number(m_state.regs.r[15] & ~1u, 16);
        }
        // Debug: trace SP after BL to runtime_run_initializers
        if (pc == 0x1000119e) {
            qCDebug(emulatorLog) << "AFTER BL at 0x1000119e: SP=0x" << QString::number(m_state.regs.r[13], 16) << " PC=0x" << QString::number(m_state.regs.r[15] & ~1u, 16);
        }
        // Debug: trace function at 0x10000de1
        if (pc >= 0x10000de0 && pc <= 0x10000e30) {
            qCDebug(emulatorLog) << "FUNC_DE1: PC=0x" << QString::number(pc, 16) << " instr=0x" << QString::number(instr, 16)
                << " SP=0x" << QString::number(m_state.regs.r[13], 16)
                << " LR=0x" << QString::number(m_state.regs.r[14], 16)
                << " nextPC=0x" << QString::number(m_state.regs.r[15] & ~1u, 16);
        }
    }

    void stop() override {
        m_state.halted = true;
    }

    Registers getRegisters() const override {
        return m_state.regs;
    }

    void setRegisters(const Registers& regs) override {
        m_state.regs = regs;
    }

    uint32_t pc() const override {
        return m_state.regs.r[15];
    }

    void setPc(uint32_t pc) override {
        m_state.regs.r[15] = pc | 1; // Ensure Thumb bit
    }

    void setRegister(uint32_t reg, uint32_t value) override {
        if (reg < 16) {
            m_state.regs.r[reg] = value;
        }
    }

    bool readMemory(uint32_t addr, uint8_t* data, size_t size) override {
        return m_memory->read(addr, data, size);
    }

    bool writeMemory(uint32_t addr, const uint8_t* data, size_t size) override {
        return m_memory->write(addr, data, size);
    }

    uint64_t getCycleCount() const override {
        return m_cycleCount;
    }

    void resetCycleCount() override {
        m_cycleCount = 0;
    }

    void setTimerCallback(TimerCallback callback) override {
        m_timerCallback = callback;
    }

    void setPcCallback(PcCallback callback) override {
        m_pcCallback = callback;
    }

    void setWriteWatchCallback(WriteWatchCallback callback) override {
        m_writeWatchCallback = callback;
    }

    void recordPeripheralRead(uint32_t addr, uint64_t cycle) override {
        Q_UNUSED(addr);
        Q_UNUSED(cycle);
        // For debugging/profiling - could log to a trace buffer
    }

    void recordPeripheralWrite(uint32_t addr, uint32_t value, uint64_t cycle) override {
        Q_UNUSED(addr);
        Q_UNUSED(value);
        Q_UNUSED(cycle);
        // For debugging/profiling - could log to a trace buffer
    }

private:
    Memory* m_memory;
    CpuState m_state;
    uint64_t m_cycleCount = 0;
    bool m_primask = false; // PRIMASK (cpsid/cpsie + MRS/MSR)
    TimerCallback m_timerCallback;
    PcCallback m_pcCallback;
    WriteWatchCallback m_writeWatchCallback;

    void execute(uint16_t instr) {
        // Thumb-1 instruction decode (16-bit)
        Q_UNUSED(instr);
        uint16_t top5 = instr >> 11;
        uint16_t top6 = instr >> 10;
        uint16_t top8 = instr >> 8;
        uint16_t top4 = instr >> 12;
        Q_UNUSED(top5);
        Q_UNUSED(top6);
        Q_UNUSED(top8);
        Q_UNUSED(top4);

        // Shift (immediate) - 000 00/01/10 = LSL/LSR/ASR (0x0000-0x17FF)
        if ((instr & 0xE000) == 0x0000 && (instr & 0x1800) != 0x1800) {
            executeShiftImmediate(instr);
        }
        // ADD/SUB register or 3-bit immediate - 00011 (0x1800-0x1FFF)
        else if ((instr & 0xF800) == 0x1800) {
            executeAddSub(instr);
        }
        // MOV/CMP/ADD/SUB immediate - 00100 / 00101 / 00110 / 00111 (check specific first)
        else if ((instr & 0xF800) == 0x2000) { // MOVS rd, #imm
            executeMovImmediate(instr);
        }
        else if ((instr & 0xF800) == 0x2800) { // CMPS rn, #imm
            executeCmpImmediate(instr);
        }
        else if ((instr & 0xF800) == 0x3000) { // ADDS rd, #imm
            executeAddImmediate(instr);
        }
        else if ((instr & 0xF800) == 0x3800) { // SUBS rd, #imm
            executeSubImmediate(instr);
        }
        // ALU operations - 010000
        else if ((instr & 0xFC00) == 0x4000) {
            executeAlu(instr);
        }
        // Hi register operations/bx - 010001
        else if ((instr & 0xFC00) == 0x4400) {
            executeHiReg(instr);
        }
        // LDR/STR with immediate offset - 011xx (word 0110x, byte 0111x)
        else if ((instr & 0xE000) == 0x6000) {
            executeLdrStrImmediate(instr);
        }
        // LDR/STR register offset - 0101xx
        else if ((instr & 0xF000) == 0x5000) {
            executeLdrStrRegister(instr);
        }
        // LDRH/STRH with immediate offset - 1000x
        else if ((instr & 0xF000) == 0x8000) {
            executeLdrStrSignExtended(instr);
        }
        // LDR/STR SP-relative - 1001x
        else if ((instr & 0xF000) == 0x9000) {
            executeLdrStrSpRelative(instr);
        }
        // LDM/STM - 1100x
        else if ((instr & 0xF000) == 0xC000) {
            executeLdmStm(instr);
        }
        // LDR literal (PC-relative) - 1001x
        else if ((instr & 0xF800) == 0x4800) {
            executeLdrLiteral(instr);
        }
        // ADR (ADD PC-relative) - 10100
        else if ((instr & 0xF800) == 0xA000) {
            executeAdr(instr);
        }
        // ADD SP-relative - 10101
        else if ((instr & 0xF800) == 0xA800) {
            executeAddSp(instr);
        }
        // ADD/SUB SP with immediate - 1011 000x xxxxxxxx (bit 7: 0=ADD 0xB000-0xB07F, 1=SUB 0xB080-0xB0FF)
        // Mask 0xFF80 checks bits 15:7
        else if ((instr & 0xFF80) == 0xB000 || (instr & 0xFF80) == 0xB080) {
            executeAddSubSp(instr);
        }
        // BKPT - 1011 1110 xxxx
        else if ((instr & 0xFF00) == 0xBE00) {
            executeBkpt(instr);
        }
        // CPS (cpsid/cpsie) - 1011 0110 011x 0010: update PRIMASK
        else if ((instr & 0xFFE8) == 0xB660) {
            m_primask = (instr >> 4) & 1;
        }
        // Sign/zero extend (SXTB/SXTH/UXTB/UXTH) - 1011 0010 xx: no flags
        else if ((instr & 0xFF00) == 0xB200) {
            uint32_t rd = instr & 0x7;
            uint32_t rm = (instr >> 3) & 0x7;
            uint32_t op = (instr >> 6) & 0x3;
            uint32_t val = m_state.regs.r[rm];
            switch (op) {
                case 0: // SXTH
                    m_state.regs.r[rd] = uint32_t(int32_t(int16_t(val & 0xFFFF)));
                    break;
                case 1: // SXTB
                    m_state.regs.r[rd] = uint32_t(int32_t(int8_t(val & 0xFF)));
                    break;
                case 2: // UXTH
                    m_state.regs.r[rd] = val & 0xFFFF;
                    break;
                case 3: // UXTB
                    m_state.regs.r[rd] = val & 0xFF;
                    break;
            }
        }
        // Byte reversal (REV/REV16/REVSH) - 1011 1010 xx: no flags
        else if ((instr & 0xFF00) == 0xBA00) {
            uint32_t rd = instr & 0x7;
            uint32_t rm = (instr >> 3) & 0x7;
            uint32_t op = (instr >> 6) & 0x3;
            uint32_t val = m_state.regs.r[rm];
            if (op == 0) { // REV
                m_state.regs.r[rd] = (val >> 24) | ((val >> 8) & 0x0000FF00)
                                   | ((val << 8) & 0x00FF0000) | (val << 24);
            } else if (op == 1) { // REV16
                m_state.regs.r[rd] = ((val >> 8) & 0x00FF00FF) | ((val << 8) & 0xFF00FF00);
            } else if (op == 3) { // REVSH
                uint32_t swapped = ((val >> 8) & 0x00FF) | ((val << 8) & 0xFF00);
                m_state.regs.r[rd] = uint32_t(int32_t(int16_t(swapped)));
            }
            // op 2 is reserved - treat as NOP
        }
        // Hint space (NOP/YIELD/WFE/WFI/SEV) - 1011 1111 xxxx: no-ops on M0+
        else if ((instr & 0xFF00) == 0xBF00) {
            return;
        }
        // SVC - 1101 1111 xxxx
        else if ((instr & 0xFF00) == 0xDF00) {
            executeSvc(instr);
        }
        // UDF (permanently undefined) - 1101 1110 xxxx
        else if ((instr & 0xFF00) == 0xDE00) {
            qCWarning(emulatorLog) << "UDF executed at PC:" << QString::number(m_state.regs.r[15] - 2, 16);
            m_state.halted = true;
        }
        // Conditional branch - 1101
        else if ((instr & 0xF000) == 0xD000) {
            qCDebug(emulatorLog) << "B.cond: PC=0x" << QString::number(m_state.regs.r[15] - 2, 16) << " instr=0x" << QString::number(instr, 16);
            executeConditionalBranch(instr);
        }
        // Unconditional branch - 11100
        else if ((instr & 0xF800) == 0xE000) {
            executeUnconditionalBranch(instr);
        }
        // PUSH/POP - 1011 L 10 R reg_list (bits 15:9 = 1011010 for PUSH, 1011110 for POP)
        // Mask 0xFE00 checks bits 15:9
        else if ((instr & 0xFE00) == 0xB400 || (instr & 0xFE00) == 0xBC00) {
            executePushPop(instr);
        }
        else {
            // Unimplemented instruction
            qCWarning(emulatorLog) << "Unimplemented instruction:" << QString::number(instr, 16).toUpper().rightJustified(4, '0')
                                   << "at PC:" << QString::number(m_state.regs.r[15] - 2, 16).toUpper().rightJustified(8, '0');
            m_state.halted = true;
        }
    }

    // 32-bit Thumb instruction execution
    void execute32(uint16_t instr1, uint16_t instr2, uint32_t pc) {
        Q_UNUSED(pc);
        // Check for MSR (Move to Special Register) - F380 8800 pattern
        // MSR MSP, Rn: 11110 01110 1000 0000 1000 1000 (F380 8800-880F)
        // MSR PSP, Rn: similar
        if ((instr1 & 0xFFF0) == 0xF380 && (instr2 & 0xFF00) == 0x8800) {
            // MSR <spec_reg>, Rn: Rn is in instr1[3:0], SYSm in instr2[7:0]
            uint32_t rn = instr1 & 0xF;
            uint32_t sysm = instr2 & 0xFF;
            uint32_t val = m_state.regs.r[rn];
            if (sysm == 0x08) {
                // MSP
                m_state.regs.r[13] = val;
            } else if (sysm == 0x10) {
                m_primask = val & 1; // PRIMASK
            }
            return;
        }

        // Check for MRS (Move from Special Register) - F3EF 8xxx pattern
        // MRS Rd, <spec_reg>: 11110 01110 1111 1110 1000 xxxx xxxx (0xF3EF 0x8xxx)
        // Common spec registers: APSR=0x00, IPSR=0x05, EPSR=0x06, etc.
        if ((instr1 & 0xFFFF) == 0xF3EF && (instr2 & 0xF000) == 0x8000) {
            // MRS instruction
            uint32_t rd = (instr2 >> 8) & 0xF;
            uint32_t specReg = instr2 & 0xFF;
            uint32_t val = 0;
            switch (specReg) {
                case 0x00: // APSR
                    val = m_state.regs.xpsr & 0xF0000000; // N,Z,C,V flags
                    break;
                case 0x05: // IPSR - Interrupt Program Status Register
                    val = 0; // Thread mode, no exception active
                    break;
                case 0x06: // EPSR
                    val = m_state.regs.xpsr & 0x07000000; // Thumb state, etc.
                    break;
                case 0x08: // MSP
                    val = m_state.regs.r[13];
                    break;
                case 0x10: // PRIMASK
                    val = m_primask ? 1 : 0;
                    break;
                default:
                    val = 0;
            }
            m_state.regs.r[rd] = val;
            qCDebug(emulatorLog) << "MRS: Rd=" << rd << " SpecReg=0x" << QString::number(specReg, 16)
                                 << " val=0x" << QString::number(val, 16) << " PC=0x" << QString::number(pc, 16);
            return;
        }

        // Check for VMRS/VMSR (VFP/NEON) - EDxx pattern
        // Cortex-M0+ doesn't have VFP, but some firmware may include these
        if ((instr1 & 0xFF00) == 0xED00) {
            // VFP instruction - treat as NOP on Cortex-M0+
            qCDebug(emulatorLog) << "VFP instruction treated as NOP: PC=0x" << QString::number(pc, 16)
                                 << " instr1=0x" << QString::number(instr1, 16)
                                 << " instr2=0x" << QString::number(instr2, 16);
            return;
        }

        // Check for BL (long branch) - 11110 / 11111
        if ((instr1 & 0xF800) == 0xF000 && (instr2 & 0xD000) == 0xD000) {
            // First halfword: 11110 S imm10 (at PC-2)
            // Second halfword: 11111 J1 J2 imm11 (at PC)
            // PC at this point has Thumb bit set and points to after first halfword (i.e., at second halfword)
            uint32_t s = (instr1 >> 10) & 1;
            uint32_t imm10 = instr1 & 0x3FF;
            uint32_t j1 = (instr2 >> 13) & 1;
            uint32_t j2 = (instr2 >> 11) & 1;
            uint32_t imm11 = instr2 & 0x7FF;

            // Calculate offset (25-bit signed value: S:I1:I2:imm10:imm11:0)
            uint32_t i1 = ~(j1 ^ s) & 1;
            uint32_t i2 = ~(j2 ^ s) & 1;
            int32_t offset = (static_cast<int32_t>(s) << 24) |
                             (static_cast<int32_t>(i1) << 23) |
                             (static_cast<int32_t>(i2) << 22) |
                             (static_cast<int32_t>(imm10) << 12) |
                             (static_cast<int32_t>(imm11) << 1);
            // Sign-extend from bit 24 (the 25-bit offset's sign bit)
            if (offset & (1 << 24)) {
                offset |= 0xFE000000; // Set bits 31:25 to 1
            }

            // LR = return address (instruction after BL) with Thumb bit
            m_state.regs.r[14] = (pc + 4) | 1;
            // PC = PC + offset (where PC for branch calculation is address of first halfword + 4)
            uint32_t branchPc = pc + 4;
            uint32_t newPc = (branchPc + offset) | 1;
            // Debug: trace all BL instructions with SP
            if (pc == 0x1000119e || pc == 0x30) {
                qCDebug(emulatorLog) << "BL: pc=0x" << QString::number(pc, 16)
                    << " LR=0x" << QString::number((pc + 4) | 1, 16)
                    << " target=0x" << QString::number(newPc, 16)
                    << " SP before=0x" << QString::number(m_state.regs.r[13], 16);
            }
            m_state.regs.r[15] = newPc;
            if (pc == 0x1000119e || pc == 0x30) {
                qCDebug(emulatorLog) << "BL after: SP=0x" << QString::number(m_state.regs.r[13], 16);
            }
            return;
        }

        // DSB/DMB/ISB barriers (F3BF 8Fxx) - no-ops in the emulator
        if ((instr1 & 0xFFFF) == 0xF3BF && (instr2 & 0xFF00) == 0x8F00) {
            return;
        }

        // Other 32-bit instructions - treat as unimplemented
        qCWarning(emulatorLog) << "Unimplemented 32-bit instruction:"
                               << QString::number(instr1, 16).toUpper().rightJustified(4, '0') << " "
                               << QString::number(instr2, 16).toUpper().rightJustified(4, '0')
                               << "at PC:" << QString::number(pc, 16).toUpper().rightJustified(8, '0');
        m_state.halted = true;
    }

    // Shift immediate
    void executeShiftImmediate(uint16_t instr) {
        // LSL/LSR/ASR immediate: format 000xx
        // Bits: [15:11]=op, [10:6]=imm5, [5:3]=Rm, [2:0]=Rd
        uint32_t rd = instr & 0x7;
        uint32_t rm = (instr >> 3) & 0x7;
        uint32_t shiftType = (instr >> 11) & 0x3; // 0=LSL, 1=LSR, 2=ASR
        uint32_t imm5 = (instr >> 6) & 0x1F; // shift amount

        uint32_t val = m_state.regs.r[rm];

        // LSL with imm5=0 is the MOV Rd, Rm encoding: copy the register,
        // set N/Z and leave C/V alone. (Only LSR/ASR map imm5=0 to 32.)
        if (shiftType == 0 && imm5 == 0) {
            m_state.regs.r[rd] = val;
            setNZ(val);
            return;
        }
        if (imm5 == 0) imm5 = 32;

        uint32_t result = 0;
        bool carry = false;

        switch (shiftType) {
            case 0: // LSL
                // ARM: LSL #32 produces 0, carry = bit 0 of original value
                if (imm5 == 32) {
                    result = 0;
                    carry = val & 1;
                } else {
                    result = val << imm5;
                    carry = (val >> (32 - imm5)) & 1;
                }
                break;
            case 1: // LSR
                // ARM: LSR #32 produces 0, carry = bit 31 of original value
                if (imm5 == 32) {
                    result = 0;
                    carry = (val >> 31) & 1;
                } else {
                    result = val >> imm5;
                    carry = (val >> (imm5 - 1)) & 1;
                }
                break;
            case 2: // ASR
                // ARM: ASR #32 produces sign-extended (all 0 or all 1), carry = bit 31
                if (imm5 == 32) {
                    result = static_cast<int32_t>(val) >> 31; // All 0s or all 1s
                    carry = (val >> 31) & 1;
                } else {
                    result = static_cast<int32_t>(val) >> imm5;
                    carry = (val >> (imm5 - 1)) & 1;
                }
                break;
        }

        m_state.regs.r[rd] = result;
        setNZC(result, carry); // shifts set N/Z/C, V unaffected
    }

    // ADD/SUB register or 3-bit immediate (format 00011)
    void executeAddSub(uint16_t instr) {
        uint32_t rd = instr & 0x7;
        uint32_t rn = (instr >> 3) & 0x7;
        bool isSub = (instr >> 9) & 1;
        bool imm = (instr >> 10) & 1;

        uint32_t val1 = m_state.regs.r[rn];
        uint32_t val2 = imm ? ((instr >> 6) & 0x7) : m_state.regs.r[(instr >> 6) & 0x7];
        uint32_t result = isSub ? val1 - val2 : val1 + val2;
        m_state.regs.r[rd] = result;
        if (isSub) {
            subFlags(val1, val2, result, val1 >= val2); // C = NOT borrow
        } else {
            addFlags(val1, val2, result, result < val1);
        }
    }

    void executeMovImmediate(uint16_t instr) {
        uint32_t rd = (instr >> 8) & 0x7;
        uint32_t imm8 = instr & 0xFF;
        m_state.regs.r[rd] = imm8;
        setNZ(imm8); // MOVS sets N/Z only, C/V unaffected
    }

    void executeCmpImmediate(uint16_t instr) {
        uint32_t rn = (instr >> 8) & 0x7;
        uint32_t imm8 = instr & 0xFF;
        uint32_t val = m_state.regs.r[rn];
        subFlags(val, imm8, val - imm8, val >= imm8); // C = NOT borrow
    }

    void executeAddImmediate(uint16_t instr) {
        uint32_t rd = (instr >> 8) & 0x7;
        uint32_t imm8 = instr & 0xFF;
        uint32_t val = m_state.regs.r[rd];
        uint32_t result = val + imm8;
        m_state.regs.r[rd] = result;
        addFlags(val, imm8, result, result < val);
    }

    void executeSubImmediate(uint16_t instr) {
        uint32_t rd = (instr >> 8) & 0x7;
        uint32_t imm8 = instr & 0xFF;
        uint32_t val = m_state.regs.r[rd];
        uint32_t result = val - imm8;
        m_state.regs.r[rd] = result;
        subFlags(val, imm8, result, val >= imm8); // C = NOT borrow
    }

    // ALU operations
    void executeAlu(uint16_t instr) {
        uint32_t rd = instr & 0x7;
        uint32_t rm = (instr >> 3) & 0x7;
        uint32_t op = (instr >> 6) & 0xF;

        uint32_t val1 = m_state.regs.r[rd];
        uint32_t val2 = m_state.regs.r[rm];

        switch (op) {
            case 0x0: // ANDS - N/Z only
                val1 &= val2;
                m_state.regs.r[rd] = val1;
                setNZ(val1);
                return;
            case 0x1: // EORS - N/Z only
                val1 ^= val2;
                m_state.regs.r[rd] = val1;
                setNZ(val1);
                return;
            case 0x2: { // LSL (register) - N/Z/C, V unaffected
                uint32_t amount = val2 & 0xFF;
                if (amount == 0) return; // shift by 0: result and flags unchanged
                uint32_t result = 0;
                bool carry = false;
                if (amount <= 32) {
                    result = (amount == 32) ? 0u : (val1 << amount);
                    carry = ((val1 >> ((32 - amount) & 31)) & 1) != 0;
                }
                m_state.regs.r[rd] = result;
                setNZC(result, carry);
                return;
            }
            case 0x3: { // LSR (register)
                uint32_t amount = val2 & 0xFF;
                if (amount == 0) return;
                uint32_t result = 0;
                bool carry = false;
                if (amount <= 32) {
                    result = (amount == 32) ? 0u : (val1 >> amount);
                    carry = ((val1 >> ((amount - 1) & 31)) & 1) != 0;
                }
                m_state.regs.r[rd] = result;
                setNZC(result, carry);
                return;
            }
            case 0x4: { // ASR (register)
                uint32_t amount = val2 & 0xFF;
                if (amount == 0) return;
                uint32_t result;
                bool carry;
                if (amount <= 32) {
                    result = uint32_t(int32_t(val1) >> ((amount == 32) ? 31 : amount));
                    carry = ((val1 >> ((amount - 1) & 31)) & 1) != 0;
                } else {
                    result = (val1 & 0x80000000u) ? 0xFFFFFFFFu : 0u;
                    carry = (val1 & 0x80000000u) != 0;
                }
                m_state.regs.r[rd] = result;
                setNZC(result, carry);
                return;
            }
            case 0x5: // ADCS
            {
                bool c = m_state.regs.xpsr & (1u << 29);
                uint64_t sum = static_cast<uint64_t>(val1) + val2 + (c ? 1 : 0);
                uint32_t result = static_cast<uint32_t>(sum);
                m_state.regs.r[rd] = result;
                addFlags(val1, val2, result, (sum >> 32) != 0);
                return;
            }
            case 0x6: // SBCS - C = NOT borrow
            {
                bool c = m_state.regs.xpsr & (1u << 29);
                uint64_t borrow = c ? 0 : 1;
                uint32_t result = val1 - val2 - static_cast<uint32_t>(borrow);
                m_state.regs.r[rd] = result;
                subFlags(val1, val2, result,
                         static_cast<uint64_t>(val1) >= static_cast<uint64_t>(val2) + borrow);
                return;
            }
            case 0x7: { // ROR (register)
                uint32_t amount = val2 & 0xFF;
                if (amount == 0) return;
                uint32_t n = amount % 32;
                uint32_t result;
                bool carry;
                if (n == 0) {
                    result = val1;
                    carry = (val1 & 0x80000000u) != 0;
                } else {
                    result = (val1 >> n) | (val1 << (32 - n));
                    carry = ((val1 >> (n - 1)) & 1) != 0;
                }
                m_state.regs.r[rd] = result;
                setNZC(result, carry);
                return;
            }
            case 0x8: // TST - N/Z only, C/V preserved
                setNZ(val1 & val2);
                return;
            case 0x9: { // NEGS - full flags, C = NOT borrow
                uint32_t result = 0u - val2;
                m_state.regs.r[rd] = result;
                subFlags(0, val2, result, val2 == 0);
                return;
            }
            case 0xA: // CMP - full flags, C = NOT borrow
                subFlags(val1, val2, val1 - val2, val1 >= val2);
                return;
            case 0xB: { // CMN - full flags
                uint32_t result = val1 + val2;
                addFlags(val1, val2, result, result < val1);
                return;
            }
            case 0xC: // ORRS - N/Z only
                val1 |= val2;
                m_state.regs.r[rd] = val1;
                setNZ(val1);
                return;
            case 0xD: // MULS - N/Z only, C/V unaffected
                val1 *= val2;
                m_state.regs.r[rd] = val1;
                setNZ(val1);
                return;
            case 0xE: // BICS - N/Z only
                val1 &= ~val2;
                m_state.regs.r[rd] = val1;
                setNZ(val1);
                return;
            case 0xF: // MVNS - N/Z only
                val1 = ~val2;
                m_state.regs.r[rd] = val1;
                setNZ(val1);
                return;
        }
    }

    // Hi register operations / BX / BLX
    void executeHiReg(uint16_t instr) {
        uint32_t rd = (instr & 0x7) | ((instr >> 4) & 0x8);
        uint32_t rm = (instr >> 3) & 0xF;
        uint32_t op = (instr >> 8) & 0x3;
        uint32_t h = (instr >> 7) & 0x1; // H bit: 0=BX, 1=BLX (register)

        switch (op) {
            case 0: // ADD (no flags)
                m_state.regs.r[rd] += m_state.regs.r[rm];
                break;
            case 1: { // CMP - full flags, C = NOT borrow
                uint32_t a = m_state.regs.r[rd];
                uint32_t b = m_state.regs.r[rm];
                subFlags(a, b, a - b, a >= b);
                break;
            }
            case 2: // MOV
                // MOV with PC as destination acts as branch (like BX)
                if (rd == 15) {
                    m_state.regs.r[15] = m_state.regs.r[rm] & ~1;
                    if (m_state.regs.r[rm] & 1) {
                        m_state.thumbState = true;
                    }
                } else {
                    m_state.regs.r[rd] = m_state.regs.r[rm];
                }
                break;
            case 3: { // BX (H=0) / BLX (H=1)
                uint32_t target = m_state.regs.r[rm];
                if (h) {
                    // BLX: LR = return address (next instruction) | 1
                    m_state.regs.r[14] = m_state.regs.r[15] | 1;
                }
                qCDebug(emulatorLog) << (h ? "BLX" : "BX") << ": Rm=" << rm << " value=" << QString::number(target, 16) << " from PC=" << QString::number(m_state.regs.r[15] - 2, 16);
                m_state.regs.r[15] = target & ~1u;
                m_state.thumbState = true;
                return;
            }
        }
    }

    // LDR/STR with immediate offset (Thumb 0110x word, 0111x byte)
    void executeLdrStrImmediate(uint16_t instr) {
        uint32_t rd = instr & 0x7;
        uint32_t rn = (instr >> 3) & 0x7;
        uint32_t imm5 = (instr >> 6) & 0x1F;
        // Thumb encoding: bit 12 selects the access size (0=word, 1=byte),
        // bit 11 the direction (0=STR, 1=LDR); imm5 is scaled by the size.
        const bool isByte = ((instr >> 12) & 1) != 0;
        const uint32_t size = isByte ? 1u : 4u;
        const bool isLoad = ((instr >> 11) & 1) != 0;

        uint32_t addr = m_state.regs.r[rn] + (imm5 * size);

        if (addr >= 0xD0000000 && addr < 0xD0000100) {
            qCDebug(emulatorLog) << "CPU LDR/STR: PC=0x" << QString::number(m_state.regs.r[15] - 2, 16)
                << " addr=0x" << QString::number(addr, 16)
                << " Rn=R" << rn << " val=0x" << QString::number(m_state.regs.r[rn], 16)
                << " imm5=" << imm5 << " size=" << size << " isLoad=" << isLoad;
        }

        if (isLoad) {
            if (isByte) {
                m_state.regs.r[rd] = m_memory->read8(addr);
            } else {
                m_state.regs.r[rd] = m_memory->read32(addr);
            }
        } else {
            if (isByte) {
                m_memory->write8(addr, m_state.regs.r[rd] & 0xFF);
            } else {
                m_memory->write32(addr, m_state.regs.r[rd]);
            }
        }
    }

    // LDR/STR register offset (Thumb 0101 xx Rm Rn Rd)
    void executeLdrStrRegister(uint16_t instr) {
        uint32_t rd = instr & 0x7;
        uint32_t rn = (instr >> 3) & 0x7;
        uint32_t rm = (instr >> 6) & 0x7;
        // bits[11:9] select the operation:
        // 000=STR 001=STRH 010=STRB 011=LDRSB 100=LDR 101=LDRH 110=LDRB 111=LDRSH
        const uint32_t op = (instr >> 9) & 0x7;

        uint32_t addr = m_state.regs.r[rn] + m_state.regs.r[rm];

        switch (op) {
        case 0: // STR
            m_memory->write32(addr, m_state.regs.r[rd]);
            break;
        case 1: // STRH
            m_memory->write16(addr, m_state.regs.r[rd] & 0xFFFF);
            break;
        case 2: // STRB
            m_memory->write8(addr, m_state.regs.r[rd] & 0xFF);
            break;
        case 3: // LDRSB
            m_state.regs.r[rd] = uint32_t(int32_t(int8_t(m_memory->read8(addr))));
            break;
        case 4: // LDR
            m_state.regs.r[rd] = m_memory->read32(addr);
            break;
        case 5: // LDRH
            m_state.regs.r[rd] = m_memory->read16(addr);
            break;
        case 6: // LDRB
            m_state.regs.r[rd] = m_memory->read8(addr);
            break;
        case 7: // LDRSH
            m_state.regs.r[rd] = uint32_t(int32_t(int16_t(m_memory->read16(addr))));
            break;
        }
    }

    // LDRH/STRH with immediate offset (Thumb 1000 0/1 imm5 Rn Rd)
    void executeLdrStrSignExtended(uint16_t instr) {
        uint32_t rd = instr & 0x7;
        uint32_t rn = (instr >> 3) & 0x7;
        uint32_t imm5 = (instr >> 6) & 0x1F;
        const bool isLoad = ((instr >> 11) & 1) != 0; // bit 11: 0=STRH, 1=LDRH

        uint32_t addr = m_state.regs.r[rn] + (imm5 * 2);

        if (isLoad) {
            m_state.regs.r[rd] = m_memory->read16(addr);
        } else {
            m_memory->write16(addr, m_state.regs.r[rd] & 0xFFFF);
        }
    }

    // LDR/STR SP-relative (Thumb 1001 0/1 Rd imm8)
    void executeLdrStrSpRelative(uint16_t instr) {
        uint32_t rd = (instr >> 8) & 0x7;
        uint32_t imm8 = instr & 0xFF;
        const bool isLoad = ((instr >> 11) & 1) != 0; // bit 11: 0=STR, 1=LDR

        uint32_t addr = m_state.regs.r[13] + (imm8 * 4);

        if (isLoad) {
            m_state.regs.r[rd] = m_memory->read32(addr);
        } else {
            m_memory->write32(addr, m_state.regs.r[rd]);
        }
    }

    // LDR literal (PC-relative)
    void executeLdrLiteral(uint16_t instr) {
        uint32_t rd = (instr >> 8) & 0x7;
        uint32_t imm8 = instr & 0xFF;
        uint32_t pc = m_state.regs.r[15];
        pc = (pc + 2) & ~3; // Align to 4 bytes
        uint32_t addr = pc + (imm8 * 4);
        uint32_t val = m_memory->read32(addr);
        m_state.regs.r[rd] = val;
    }

    // ADD SP-relative
    void executeAddSp(uint16_t instr) {
        uint32_t rd = (instr >> 8) & 0x7;
        uint32_t imm8 = instr & 0xFF;
        m_state.regs.r[rd] = m_state.regs.r[13] + (imm8 * 4);
    }

    // ADD/SUB SP with immediate - 10110 1/0 imm7
    // ADD SP, SP, #imm7: 10110 1 imm7 (0xB080-0xB0FF)
    // SUB SP, SP, #imm7: 10110 0 imm7 (0xB000-0xB07F)
    void executeAddSubSp(uint16_t instr) {
        uint32_t imm7 = instr & 0x7F;
        uint32_t imm32 = imm7 * 4;
        // Bit 7: 0=ADD (1011 0000 0), 1=SUB (1011 0000 1)
        bool isAdd = ((instr >> 7) & 1) == 0;
        if (isAdd) {
            m_state.regs.r[13] += imm32;
            qCDebug(emulatorLog) << "ADD SP, SP, #" << imm32 << " -> SP=0x" << QString::number(m_state.regs.r[13], 16);
        } else {
            m_state.regs.r[13] -= imm32;
            qCDebug(emulatorLog) << "SUB SP, SP, #" << imm32 << " -> SP=0x" << QString::number(m_state.regs.r[13], 16);
        }
    }

    // ADR (ADD PC-relative) - Thumb encoding T1
    void executeAdr(uint16_t instr) {
        uint32_t rd = (instr >> 8) & 0x7;
        uint32_t imm8 = instr & 0xFF;
        uint32_t pc = ((m_state.regs.r[15] & ~1u) + 2) & ~3u;
        m_state.regs.r[rd] = pc + (imm8 * 4);
    }

    // Conditional branch
    void executeConditionalBranch(uint16_t instr) {
        uint32_t cond = (instr >> 8) & 0xF;
        int32_t imm8 = static_cast<int8_t>(instr & 0xFF);
        int32_t offset = imm8 * 2;

        bool take = false;
        uint32_t xpsr = m_state.regs.xpsr;
        bool N = xpsr & (1 << 31);
        bool Z = xpsr & (1 << 30);
        bool C = xpsr & (1 << 29);
        bool V = xpsr & (1 << 28);

        switch (cond) {
            case 0x0: take = Z; break;         // EQ
            case 0x1: take = !Z; break;        // NE
            case 0x2: take = C; break;         // CS/HS
            case 0x3: take = !C; break;        // CC/LO
            case 0x4: take = N; break;         // MI
            case 0x5: take = !N; break;        // PL
            case 0x6: take = V; break;         // VS
            case 0x7: take = !V; break;        // VC
            case 0x8: take = C && !Z; break;   // HI
            case 0x9: take = !C || Z; break;   // LS
            case 0xA: take = N == V; break;    // GE
            case 0xB: take = N != V; break;    // LT
            case 0xC: take = !Z && (N == V); break; // GT
            case 0xD: take = Z || (N != V); break;  // LE
            case 0xE: take = true; break;      // AL (always)
            case 0xF: break;                   // Reserved (NV)
        }

        if (take) {
            // ARM PC for branch calculation = instruction address + 4
            // Current m_state.regs.r[15] = instruction address + 2 (with Thumb bit)
            uint32_t branchPc = (m_state.regs.r[15] & ~1u) + 2;
            uint32_t newPc = (branchPc + offset) | 1;
            m_state.regs.r[15] = newPc;
        }
    }

    // Unconditional branch
    void executeUnconditionalBranch(uint16_t instr) {
        int32_t imm11 = static_cast<int16_t>((instr & 0x7FF) << 5) >> 5; // Sign-extend 11 bits
        int32_t offset = imm11 * 2;
        // ARM PC for branch calculation = instruction address + 4
        uint32_t branchPc = (m_state.regs.r[15] & ~1u) + 2;
        uint32_t newPc = (branchPc + offset) | 1;
        m_state.regs.r[15] = newPc;
    }

    // BL (long branch with link)
    void executeBl(uint16_t instr) {
        // First halfword: 11110 S imm10 (at PC-2)
        // Second halfword: 11111 J1 J2 imm11 (at PC)
        // PC at this point has Thumb bit set and points to after first halfword (i.e., at second halfword)
        uint32_t pc = m_state.regs.r[15];
        uint32_t alignedPc = pc & ~1u; // Address of second halfword
        uint16_t instr2 = m_memory->read16(alignedPc);
        m_state.regs.r[15] = (alignedPc + 2) | 1; // Next instruction after BL (2 halfwords = 4 bytes from first halfword)

        uint32_t s = (instr >> 10) & 1;
        uint32_t imm10 = instr & 0x3FF;
        uint32_t j1 = (instr2 >> 13) & 1;
        uint32_t j2 = (instr2 >> 11) & 1;
        uint32_t imm11 = instr2 & 0x7FF;

        // Calculate offset (25-bit signed value: S:I1:I2:imm10:imm11:0)
        uint32_t i1 = ~(j1 ^ s) & 1;
        uint32_t i2 = ~(j2 ^ s) & 1;
        int32_t offset = (static_cast<int32_t>(s) << 24) |
                         (static_cast<int32_t>(i1) << 23) |
                         (static_cast<int32_t>(i2) << 22) |
                         (static_cast<int32_t>(imm10) << 12) |
                         (static_cast<int32_t>(imm11) << 1);
        // Sign-extend from bit 24 (the 25-bit offset's sign bit)
        if (offset & (1 << 24)) {
            offset |= 0xFE000000; // Set bits 31:25 to 1
        }

        // LR = return address (instruction after BL) with Thumb bit
        m_state.regs.r[14] = m_state.regs.r[15];
        // PC = PC + offset (where PC for branch calculation is address of first halfword + 4)
        uint32_t firstHalfwordAddr = (alignedPc - 2) & ~1u;
        uint32_t branchPc = firstHalfwordAddr + 4;
        uint32_t newPc = (branchPc + offset) | 1;
        m_state.regs.r[15] = newPc;

        // Debug: trace BL to runtime_run_initializers
        if (firstHalfwordAddr == 0x1000119e || newPc == 0x10000de1) {
            qCDebug(emulatorLog) << "BL: firstHalfword=0x" << QString::number(firstHalfwordAddr, 16)
                << " offset=0x" << QString::number(offset, 16)
                << " branchPc=0x" << QString::number(branchPc, 16)
                << " newPc=0x" << QString::number(newPc, 16)
                << " LR=0x" << QString::number(m_state.regs.r[14], 16)
                << " SP before BL=0x" << QString::number(m_state.regs.r[13], 16)
                << " SP after BL=0x" << QString::number(m_state.regs.r[13], 16);
        }
    }

    // PUSH/POP
    void executePushPop(uint16_t instr) {
        uint32_t regs = instr & 0xFF;
        bool isPop = (instr >> 11) & 1;
        bool includeLr = (instr >> 8) & 1;

        // Instruction address is PC - 2 (since PC was incremented by 2 in step() before calling execute())
        uint32_t instrAddr = (m_state.regs.r[15] - 2) & ~1u;
        bool traceThis = (instrAddr == 0x10000de0) || (instrAddr == 0x10000dfe);

        // Always trace PUSH/POP in runtime_run_initializers
        if (instrAddr >= 0x10000de0 && instrAddr <= 0x10000dfe) {
            qCDebug(emulatorLog) << (isPop ? "POP" : "PUSH") << ": instrAddr=0x" << QString::number(instrAddr, 16) << " instr=0x" << QString::number(instr, 16)
                << " SP before=0x" << QString::number(m_state.regs.r[13], 16)
                << " regs=0x" << QString::number(regs, 16)
                << " popcount=" << __builtin_popcount(regs)
                << " includeLr=" << includeLr
                << " count=" << (__builtin_popcount(regs) + (includeLr ? 1 : 0))
                << " LR=0x" << QString::number(m_state.regs.r[14], 16);
        }

        if (isPop) {
            // POP - load from stack
            uint32_t addr = m_state.regs.r[13];
            if (!traceThis && (instrAddr >= 0x10000de0 && instrAddr <= 0x10000e30)) {
                qCDebug(emulatorLog) << "POP at 0x" << QString::number(instrAddr, 16) << " SP before=0x" << QString::number(addr, 16) << " regs=0x" << QString::number(regs, 16) << " includeLr=" << includeLr;
            }
            for (int i = 0; i < 8; ++i) {
                if (regs & (1 << i)) {
                    uint32_t val = m_memory->read32(addr);
                    m_state.regs.r[i] = val;
                    // Debug: trace POP values in runtime_run_initializers range
                    if ((instrAddr >= 0x10000de0 && instrAddr <= 0x10000e30)) {
                        qCDebug(emulatorLog) << "  POP r" << i << " = 0x" << QString::number(val, 16) << " from 0x" << QString::number(addr, 16);
                    }
                    addr += 4;
                }
            }
            if (includeLr) {
                uint32_t pcVal = m_memory->read32(addr);
                m_state.regs.r[15] = pcVal | 1; // PC with Thumb bit
                if ((instrAddr >= 0x10000de0 && instrAddr <= 0x10000e30)) {
                    qCDebug(emulatorLog) << "  POP PC = 0x" << QString::number(pcVal | 1, 16) << " from 0x" << QString::number(addr, 16);
                }
            }
            m_state.regs.r[13] = addr + (includeLr ? 4 : 0);
            if (traceThis) {
                qCDebug(emulatorLog) << "  POP: SP after=0x" << QString::number(m_state.regs.r[13], 16);
            } else if (instrAddr >= 0x10000de0 && instrAddr <= 0x10000e30) {
                qCDebug(emulatorLog) << "  POP: SP after=0x" << QString::number(m_state.regs.r[13], 16);
            }
        } else {
            // PUSH - store to stack
            uint32_t popcnt = __builtin_popcount(regs);
            uint32_t count = popcnt + (includeLr ? 1 : 0);

            // Debug: trace push/pop ONLY at the exact PUSH/POP instructions in runtime_run_initializers
            qCDebug(emulatorLog) << "PUSH DBG: instrAddr=0x" << QString::number(instrAddr, 16) << " instr=0x" << QString::number(instr, 16)
                << " SP before=0x" << QString::number(m_state.regs.r[13], 16)
                << " regs=0x" << QString::number(regs, 16)
                << " popcount=" << popcnt
                << " includeLr=" << includeLr
                << " count=" << count
                << " isPop=" << isPop
                << " LR=0x" << QString::number(m_state.regs.r[14], 16);

            uint32_t addr = m_state.regs.r[13] - 4 * count;
            m_state.regs.r[13] = addr;

            // Ascending register order: lowest register at the lowest address
            for (int i = 0; i < 8; ++i) {
                if (regs & (1 << i)) {
                    m_memory->write32(addr, m_state.regs.r[i]);
                    addr += 4;
                }
            }
            if (includeLr) {
                m_memory->write32(addr, m_state.regs.r[14]);
            }
        }
    }

    // LDM/STM (Load/Store Multiple)
    void executeLdmStm(uint16_t instr) {
        bool isLoad = (instr >> 11) & 1;  // Bit 11: L (1=LDM, 0=STM)
        uint32_t rn = (instr >> 8) & 0x7; // Bits 10-8: base register
        uint32_t regList = instr & 0xFF;  // Bits 7-0: register list

        uint32_t addr = m_state.regs.r[rn];

        if (isLoad) {
            // LDMIA - Load Multiple Increment After
            for (int i = 0; i < 8; ++i) {
                if (regList & (1 << i)) {
                    uint32_t val = m_memory->read32(addr);
                    m_state.regs.r[i] = val;
                    addr += 4;
                }
            }
            // Writeback: update base register
            m_state.regs.r[rn] = addr;
        } else {
            // STMIA - Store Multiple Increment After
            for (int i = 0; i < 8; ++i) {
                if (regList & (1 << i)) {
                    m_memory->write32(addr, m_state.regs.r[i]);
                    addr += 4;
                }
            }
            // Writeback: update base register
            m_state.regs.r[rn] = addr;
        }
    }

    // BKPT
    void executeBkpt(uint16_t instr) {
        Q_UNUSED(instr);
        m_state.halted = true;
        qCWarning(emulatorLog) << "BKPT executed at PC:" << QString::number(m_state.regs.r[15] - 2, 16);
    }

    // SVC
    void executeSvc(uint16_t instr) {
        Q_UNUSED(instr);
        // For now, just halt
        m_state.halted = true;
        qCWarning(emulatorLog) << "SVC executed at PC:" << QString::number(m_state.regs.r[15] - 2, 16);
    }

    // APSR flag helpers. Layout: N=31, Z=30, C=29, V=28.
    // MOVS/MULS/logical ops set N/Z only; shifts set N/Z/C and leave V;
    // arithmetic sets all four.
    void setNZ(uint32_t result) {
        m_state.regs.xpsr &= ~0xC0000000u;
        if (static_cast<int32_t>(result) < 0) m_state.regs.xpsr |= (1u << 31); // N
        if (result == 0) m_state.regs.xpsr |= (1u << 30); // Z
    }

    void setNZC(uint32_t result, bool carry) {
        setNZ(result);
        if (carry) m_state.regs.xpsr |= (1u << 29);
        else m_state.regs.xpsr &= ~(1u << 29);
    }

    // ADD/CMN/ADC flags: C = carry out, V = signed overflow
    void addFlags(uint32_t a, uint32_t b, uint32_t result, bool carryOut) {
        setNZC(result, carryOut);
        if (((a ^ result) & (b ^ result) & 0x80000000u) != 0) m_state.regs.xpsr |= (1u << 28);
        else m_state.regs.xpsr &= ~(1u << 28);
    }

    // SUB/CMP/SBC/NEG flags: carryOut = NOT borrow (1 = no borrow), V = signed overflow
    void subFlags(uint32_t a, uint32_t b, uint32_t result, bool carryOut) {
        setNZC(result, carryOut);
        if (((a ^ b) & (a ^ result) & 0x80000000u) != 0) m_state.regs.xpsr |= (1u << 28);
        else m_state.regs.xpsr &= ~(1u << 28);
    }

    void dumpTrace() const override {
        qCDebug(emulatorLog) << "=== CPU Trace ===";
        qCDebug(emulatorLog) << "PC: 0x" << QString::number(m_state.regs.r[15] & ~1u, 16);
        qCDebug(emulatorLog) << "SP: 0x" << QString::number(m_state.regs.r[13], 16);
        qCDebug(emulatorLog) << "LR: 0x" << QString::number(m_state.regs.r[14], 16);
        qCDebug(emulatorLog) << "XPSR: 0x" << QString::number(m_state.regs.xpsr, 16);
        qCDebug(emulatorLog) << "Cycles: " << m_cycleCount;
        qCDebug(emulatorLog) << "Halted: " << m_state.halted;
        for (int i = 0; i < 13; ++i) {
            qCDebug(emulatorLog) << "R" << i << ": 0x" << QString::number(m_state.regs.r[i], 16);
        }
    }
};

// Factory function
std::unique_ptr<Cpu> createCortexM0Plus(Memory* memory) {
    return std::make_unique<CortexM0Plus>(memory);
}

} // namespace picolab
