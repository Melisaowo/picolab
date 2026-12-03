#ifndef PICOLAB_EMULATOR_H
#define PICOLAB_EMULATOR_H

#include <QObject>
#include <QString>
#include <memory>
#include <vector>
#include <functional>
#include <cstdint>

#include "cpu.h"
#include "memory.h"
#include "peripherals/i2c.h"
#include "peripherals/clocks.h"
#include "peripherals/resets.h"
#include "peripherals/gpio.h"
#include "peripherals/uart.h"
#include "peripherals/timer.h"
#include "peripherals/spi.h"
#include "peripherals/adc.h"
#include "peripherals/pwm.h"
#include "peripherals/dma.h"
#include "devices/mpu6050.h"
#include "elf_loader.h"

namespace picolab {

class ElfLoader;
class RspServer;

class Emulator : public QObject {
    Q_OBJECT

public:
    static constexpr uint32_t ClockFrequencyHz = 125'000'000;

    enum class State {
        Stopped,
        Running,
        Paused,
        Error
    };

    // Re-export CPU registers type
    using Registers = Cpu::Registers;

    explicit Emulator(QObject* parent = nullptr);
    ~Emulator() override;

    // Load firmware from ELF file
    bool loadFirmware(const QString& elfPath);

    // Execution control
    void start();
    void pause();
    void resume();
    void stop();
    void reset();
    void step(); // Single step
    Cpu::RunResult run(uint32_t maxCycles, std::chrono::milliseconds timeout = std::chrono::milliseconds(5000)); // Run with timeout protection

    // State
    State state() const;
    QString lastError() const;

    // CPU registers
    Registers registers() const;

    // Memory access
    bool readMemory(uint32_t address, uint8_t* data, size_t size) const;
    bool writeMemory(uint32_t address, const uint8_t* data, size_t size);

    // Peripheral access
    Gpio* gpio() const;
    Timer* timer() const;
    UartPeripheral* uart() const;
    Spi* spi() const;
    I2CPeripheral* i2c() const;
    I2CPeripheral* i2c1() const;
    Adc* adc() const;
    Pwm* pwm() const;
    ClocksPeripheral* clocks() const;
    ResetsPeripheral* resets() const;
    MPU6050Device* mpu6050() const;

    // I2C Bus access for testing
    I2CBus* i2cBus() const;

    // DMA access
    Dma* dma() const;

    // CPU access (for GDB integration)
    Cpu* cpu() const;

    // Memory access (for debug views)
    Memory* memory() const;

    // Run until a condition or max cycles
    bool runUntilHalt(uint32_t maxCycles = 1000000);

    // Set write watchpoint - callback returns true to halt CPU with success
    void setWriteWatchpoint(uint32_t address, std::function<bool(uint32_t, uint32_t, uint32_t)> callback);

    // Set PC callback - called on each instruction fetch, callback returns true to halt
    void setPcCallback(std::function<bool(uint32_t, const Emulator::Registers&)> callback);

    // Dump CPU instruction trace
    void dumpCpuTrace() const;

    // Get ELF info from last load (includes symbols)
    const ElfInfo& elfInfo() const;

    // RSP Server for GDB integration
    RspServer* rspServer() const;
    void startRspServer(quint16 port = 3333);
    void stopRspServer();
    bool isRspServerRunning() const;

    // Address of a symbol in the loaded firmware (0 if not found).
    // Lets tests and tooling locate globals build-independently.
    uint32_t symbolAddress(const QString& name) const;

signals:
    void stateChanged(State state);
    void errorOccurred(const QString& error);
    void executionStopped(uint32_t pc, const QString& reason);
    void breakpointHit(uint32_t address);

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace picolab

#endif // PICOLAB_EMULATOR_H
