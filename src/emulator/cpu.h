#pragma once

#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>
#include <chrono>
#include <functional>

namespace picolab {

class Memory;

class Timer; // Forward declaration

class Cpu {
public:
    struct Registers {
        uint32_t r[16] = {0};
        uint32_t xpsr = 0x01000000; // Thumb state bit set
    };

    struct RunResult {
        bool success = true;
        uint32_t cyclesExecuted = 0;
        uint32_t finalPc = 0;
        std::string error;
        // Last peripheral access before halt/timeout
        uint32_t lastPeripheralAddr = 0;
        uint32_t lastPeripheralValue = 0;
        bool lastPeripheralIsWrite = false;
        uint32_t lastPeripheralCycle = 0;
    };

    // Callback for advancing timer peripheral - called each cycle
    using TimerCallback = std::function<void(uint64_t cycles)>;

    // Callback for handling special PC addresses (e.g., bootrom trampolines)
    using PcCallback = std::function<bool(uint32_t pc, Registers& regs)>;

    // Callback for memory write watchpoints (return true to halt CPU)
    using WriteWatchCallback = std::function<bool(uint32_t addr, uint32_t value, uint32_t size)>;

    Cpu() = default;
    virtual ~Cpu() = default;

    virtual void reset() = 0;
    virtual void step() = 0;
    // Run for up to maxCycles, with wall-clock timeout protection
    virtual RunResult run(uint32_t maxCycles, std::chrono::milliseconds timeout = std::chrono::milliseconds(5000)) = 0;
    virtual void stop() = 0;

    virtual Registers getRegisters() const = 0;
    virtual void setRegisters(const Registers& regs) = 0;

    virtual uint32_t pc() const = 0;
    virtual void setPc(uint32_t pc) = 0;

    virtual void setRegister(uint32_t reg, uint32_t value) = 0;

    virtual bool readMemory(uint32_t addr, uint8_t* data, std::size_t size) = 0;
    virtual bool writeMemory(uint32_t addr, const uint8_t* data, std::size_t size) = 0;

    // Get current cycle count (for timer peripheral emulation)
    virtual uint64_t getCycleCount() const = 0;
    virtual void resetCycleCount() = 0;

    // Set callback to advance timer peripheral each cycle
    virtual void setTimerCallback(TimerCallback callback) = 0;

    // Set callback for special PC addresses (return true if handled, false to continue normal execution)
    virtual void setPcCallback(PcCallback callback) = 0;

    // Set watchpoint callback for memory writes (return true to halt CPU with success)
    virtual void setWriteWatchCallback(WriteWatchCallback callback) = 0;

    // Record peripheral access for debugging
    virtual void recordPeripheralRead(uint32_t addr, uint64_t cycle) = 0;
    virtual void recordPeripheralWrite(uint32_t addr, uint32_t value, uint64_t cycle) = 0;

    // Dump instruction trace for debugging
    virtual void dumpTrace() const = 0;
};

// Factory function for Cortex-M0+ CPU
std::unique_ptr<Cpu> createCortexM0Plus(Memory* memory);

} // namespace picolab