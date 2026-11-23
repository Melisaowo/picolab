#pragma once

#include "cpu.h"
#include <cstdint>
#include <array>
#include <functional>
#include <chrono>

namespace picolab {

class CortexM0Plus : public Cpu {
public:
    struct CpuState {
        Registers regs;
        bool halted = false;
        std::string haltReason;
        bool thumbState = true;
        // IT (If-Then) block state
        uint8_t itState = 0;
        uint8_t itCond = 0;
        // Interrupt/exception state
        bool inException = false;
        uint32_t exceptionNumber = 0;
        // Last peripheral access for debugging
        struct PeripheralAccess {
            uint32_t addr = 0;
            uint32_t value = 0;
            bool isWrite = false;
            uint32_t cycle = 0;
        } lastPeripheralAccess;
    };

    struct TraceEntry {
        uint32_t pc;
        uint16_t instr;
        uint32_t r[4];
    };

    // NVIC register pointers (set by emulator for interrupt handling)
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

    // SysTick register pointers (set by emulator)
    uint32_t* m_systickCsr = nullptr;
    uint32_t* m_systickRvr = nullptr;
    uint32_t* m_systickCvr = nullptr;

    explicit CortexM0Plus(Memory* memory);
    ~CortexM0Plus() override = default;

    void reset() override;
    void step() override;
    RunResult run(uint32_t maxCycles, std::chrono::milliseconds timeout = std::chrono::milliseconds(5000)) override;
    void stop() override;

    Registers getRegisters() const override;
    void setRegisters(const Registers& regs) override;

    uint32_t pc() const override;
    void setPc(uint32_t pc) override;

    void setRegister(uint32_t reg, uint32_t value) override;

    bool readMemory(uint32_t addr, uint8_t* data, std::size_t size) override;
    bool writeMemory(uint32_t addr, const uint8_t* data, std::size_t size) override;

    uint64_t getCycleCount() const override;
    void resetCycleCount() override;

    void setTimerCallback(TimerCallback callback) override;
    void setPcCallback(PcCallback callback) override;
    void setWriteWatchCallback(WriteWatchCallback callback) override;

    void recordPeripheralRead(uint32_t addr, uint64_t cycle) override;
    void recordPeripheralWrite(uint32_t addr, uint32_t value, uint64_t cycle) override;

    // Helper methods for writing with watchpoint support
    bool write8WithWatch(uint32_t addr, uint8_t value);
    bool write16WithWatch(uint32_t addr, uint16_t value);
    bool write32WithWatch(uint32_t addr, uint32_t value);

    // Debug: dump instruction trace
    void dumpTracePublic() const { dumpTrace(); }

private:
    Memory* m_memory = nullptr;
    CpuState m_state;
    std::array<TraceEntry, 64> m_trace;
    uint32_t m_traceHead = 0;
    uint32_t m_traceCount = 0;
    uint64_t m_cycleCount = 0;
    uint32_t m_currentInstrPc = 0;

    TimerCallback m_timerCallback;
    PcCallback m_pcCallback;
    WriteWatchCallback m_writeWatchCallback;

    // Private implementation methods
    void addTrace(uint32_t pc, uint16_t instr);
    void dumpTrace() const;

    void execute(uint16_t instr);
    void execute32(uint16_t instr1, uint16_t instr2, uint32_t pc);

    void executeShiftImmediate(uint16_t instr);
    void executeAddSub(uint16_t instr);
    void executeMovImmediate(uint16_t instr);
    void executeCmpImmediate(uint16_t instr);
    void executeAddImmediate(uint16_t instr);
    void executeSubImmediate(uint16_t instr);
    void executeAlu(uint16_t instr);
    void executeHiReg(uint16_t instr);
    void executeLdrStrImmediate(uint16_t instr);
    void executeLdrStrRegister(uint16_t instr);
    void executeLdrStrSignExtended(uint16_t instr);
    void executeLdrStrSpRelative(uint16_t instr);
    void executeLdrLiteral(uint16_t instr);
    void executeAddSp(uint16_t instr);
    void executeAdr(uint16_t instr);
    void executeAddSubSp(uint16_t instr);
    void executeConditionalBranch(uint16_t instr);
    void executeUnconditionalBranch(uint16_t instr);
    void executeBl(uint16_t instr);
    void executePushPop(uint16_t instr);
    void executeLdmStm(uint16_t instr);
    void executeBkpt(uint16_t instr);
    void executeSvc(uint16_t instr);

    bool checkCondition(uint32_t cond) const;
    void updateFlags(uint32_t result, bool carry);
    void updateFlagsAdd(uint32_t a, uint32_t b, uint32_t result);
    void updateFlagsSub(uint32_t a, uint32_t b, uint32_t result);

    // Interrupt handling methods
    void checkAndHandleInterrupts();
    void handleExceptionEntry(uint32_t exceptionNum);
    void handleExceptionReturn();
    uint32_t getHighestPriorityPendingInterrupt();
    bool isInterruptEnabled(uint32_t interruptNum) const;
    bool isInterruptPending(uint32_t interruptNum) const;
    uint8_t getInterruptPriority(uint32_t interruptNum) const;
    uint8_t getCurrentPriority() const;
    void setPendingInterrupt(uint32_t interruptNum, bool pending);
    void pushStackFrame(uint32_t excReturn);
    void popStackFrame(uint32_t excReturn);
};

} // namespace picolab