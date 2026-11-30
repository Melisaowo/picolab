#include "emulator.h"
#include "cpu.h"
#include "memory.h"
#include "elf_loader.h"
#include "peripherals/i2c.h"
#include "peripherals/i2c_bus.h"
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
#include "cpu/cortex_m0plus.h"
#include "gdb/rsp_server.h"
#include "logger.h"
#include <QFileInfo>
#include <iostream>
#include <QThread>
#include <QLoggingCategory>
#include <unordered_set>
#include <vector>

Q_LOGGING_CATEGORY(emulatorLog, "picolab.emulator")

namespace {
// Debug trace stream: writes only when the picolab.emulator debug log category
// is enabled, otherwise discards output (keeps hot-path MMIO tracing silent).
std::ostream& emuTrace() {
    static std::ostream nullStream(nullptr);
    return emulatorLog().isDebugEnabled() ? std::cout : nullStream;
}
} // namespace

namespace picolab {

class Emulator::Impl {
public:
    State state = State::Stopped;
    QString lastError;
    QString firmwarePath;

    // Core components
    std::unique_ptr<Memory> memory;
    std::unique_ptr<Cpu> cpu;
    std::unique_ptr<ElfLoader> elfLoader;
    std::unique_ptr<I2CPeripheral> i2cPeripheral;   // I2C0 at 0x40044000
    std::unique_ptr<I2CPeripheral> i2c1Peripheral;  // I2C1 at 0x40048000
    std::unique_ptr<I2CBus> i2cBus;
    std::unique_ptr<MPU6050Device> mpu6050;
    std::unique_ptr<ClocksPeripheral> clocksPeripheral;
    std::unique_ptr<ResetsPeripheral> resetsPeripheral;
    std::unique_ptr<Gpio> gpioPeripheral;
    std::unique_ptr<UartPeripheral> uartPeripheral;
    std::unique_ptr<Timer> timerPeripheral;
    std::unique_ptr<Spi> spiPeripheral;
    std::unique_ptr<Adc> adcPeripheral;
    std::unique_ptr<Pwm> pwmPeripheral;
    std::unique_ptr<Dma> dmaPeripheral;
    std::unique_ptr<RspServer> rspServer;

    // SIO hardware divider state
    uint32_t sioDividend = 0x6; // Bits 1 and 2 set = hardware divider available + present (checked by Pico SDK __aeabi_uidiv wrapper)
    uint32_t sioDivisor = 1; // Default to 1 to avoid divide by zero
    uint32_t sioQuotient = 0;
    uint32_t sioRemainder = 0;

    // SIO software division routine state (divmod_u32u32_core)
    // Offsets: 0x60=dividend, 0x64=divisor, 0x70=quotient, 0x74=remainder
    uint32_t sioSwDividend = 0;
    uint32_t sioSwDivisor = 1;
    uint32_t sioSwQuotient = 0;
    uint32_t sioSwRemainder = 0;

    // Timer state (0x40054000)
    uint64_t timerCounter = 0;

    // SysTick state (PPB 0xE000E010-0xE000E01C)
    uint32_t m_systickCsr = 0;      // Control and Status Register
    uint32_t m_systickRvr = 0;      // Reload Value Register
    uint32_t m_systickCvr = 0;      // Current Value Register

    // NVIC state (PPB 0xE000E100-0xE000EC00)
    uint32_t m_nvicIser[8] = {};    // Interrupt Set-Enable Registers
    uint32_t m_nvicIcer[8] = {};    // Interrupt Clear-Enable Registers
    uint32_t m_nvicIspr[8] = {};    // Interrupt Set-Pending Registers
    uint32_t m_nvicIcpr[8] = {};    // Interrupt Clear-Pending Registers
    uint32_t m_nvicIpr[60] = {};    // Interrupt Priority Registers (240 interrupts * 4 bytes / 4 = 60 words)

    // SCB state (PPB 0xE000ED00-0xE000ED8C)
    uint32_t m_scbIcsr = 0;         // Interrupt Control and State Register
    uint32_t m_scbVtor = 0;         // Vector Table Offset Register
    uint32_t m_scbScr = 0;          // System Control Register
    uint32_t m_scbShpr1 = 0;        // System Handler Priority Register 1
    uint32_t m_scbShpr2 = 0;        // System Handler Priority Register 2
    uint32_t m_scbShpr3 = 0;        // System Handler Priority Register 3

    // Track unimplemented peripheral accesses to log only once per address
    std::unordered_set<uint32_t> loggedUnimplementedReads;
    std::unordered_set<uint32_t> loggedUnimplementedWrites;

    Impl() {
        // Initialize memory with RP2040 memory map
        memory = createSimpleMemory();

        // Create peripherals FIRST so their callbacks work when regions are added
        i2cPeripheral = std::make_unique<I2CPeripheral>();    // I2C0
        i2c1Peripheral = std::make_unique<I2CPeripheral>();   // I2C1
        clocksPeripheral = std::make_unique<ClocksPeripheral>();
        resetsPeripheral = std::make_unique<ResetsPeripheral>();
        gpioPeripheral = std::make_unique<Gpio>();
        uartPeripheral = std::make_unique<UartPeripheral>();
        timerPeripheral = std::make_unique<Timer>();
        spiPeripheral = std::make_unique<Spi>();
        adcPeripheral = std::make_unique<Adc>();
        pwmPeripheral = std::make_unique<Pwm>();
        dmaPeripheral = std::make_unique<Dma>();

        // RSP server will be created on demand via startRspServer()

        // Add Flash (2MB at 0x10000000) - writable for firmware loading
        Memory::Region flashRegion;
        flashRegion.start = 0x10000000;
        flashRegion.size = 2 * 1024 * 1024;
        flashRegion.type = Memory::RegionType::Flash;
        flashRegion.data.resize(flashRegion.size);
        flashRegion.readable = true;
        flashRegion.writable = true;
        flashRegion.executable = true;
        memory->addRegion(flashRegion);

        // Add Flash alias at 0x00000000 for vector table and bootrom access (RP2040 boot behavior)
        // RP2040 aliases flash at 0x10000000 to 0x00000000 for the first 16KB.
        // We extend to 128KB to cover the bootrom trampoline at 0x10001e20 (alias 0x00001e20).
        // Simple mirror - no PC-based interception hacks.
        Memory::Region flashAliasRegion;
        flashAliasRegion.start = 0x00000000;
        flashAliasRegion.size = 128 * 1024; // 128KB - covers vector table + bootrom trampoline area
        flashAliasRegion.type = Memory::RegionType::Flash;
        flashAliasRegion.readable = true;
        flashAliasRegion.writable = true;
        flashAliasRegion.executable = true;
        flashAliasRegion.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            // Mirror reads to flash at 0x10000000
            return memory->read(addr + 0x10000000, data, size);
        };
        flashAliasRegion.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            // Mirror writes to flash at 0x10000000
            return memory->write(addr + 0x10000000, data, size);
        };
        memory->addRegion(flashAliasRegion);

        // Add RAM (264KB at 0x20000000)
        Memory::Region ramRegion;
        ramRegion.start = 0x20000000;
        ramRegion.size = 264 * 1024 + 0x1000; // Add 4KB margin for stack overflow safety
        ramRegion.type = Memory::RegionType::RAM;
        ramRegion.data.resize(ramRegion.size);
        ramRegion.readable = true;
        ramRegion.writable = true;
        ramRegion.executable = true;
        memory->addRegion(ramRegion);

        // Add Peripheral region (1MB at 0x40000000) - will use callbacks
        // Split into multiple regions to avoid overlap with IO_BANK0 and PADS_BANK0
        // Peripheral region 1: 0x40000000 - 0x40014000 (80KB)
        Memory::Region peripheralRegion1;
        peripheralRegion1.start = 0x40000000;
        peripheralRegion1.size = 0x14000;
        peripheralRegion1.type = Memory::RegionType::Peripheral;
        peripheralRegion1.readable = true;
        peripheralRegion1.writable = true;
        peripheralRegion1.executable = false;
        peripheralRegion1.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handlePeripheralRead(addr, data, size);
        };
        peripheralRegion1.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handlePeripheralWrite(addr, data, size);
        };
        memory->addRegion(peripheralRegion1);


        // Peripheral region 2: 0x40015000 - 0x4001C000 and 0x4001D000 - 0x40028000.
        // Split around the dedicated IO_BANK0 (0x40014000) and PADS_BANK0
        // mirror (0x4001C000) regions so those register their own handlers
        // (SimpleMemory rejects overlapping regions).
        Memory::Region peripheralRegion2;
        peripheralRegion2.start = 0x40015000;
        peripheralRegion2.size = 0x7000; // 0x40015000 - 0x4001C000
        peripheralRegion2.type = Memory::RegionType::Peripheral;
        peripheralRegion2.readable = true;
        peripheralRegion2.writable = true;
        peripheralRegion2.executable = false;
        peripheralRegion2.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handlePeripheralRead(addr, data, size);
        };
        peripheralRegion2.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handlePeripheralWrite(addr, data, size);
        };
        memory->addRegion(peripheralRegion2);

        Memory::Region peripheralRegion2b;
        peripheralRegion2b.start = 0x4001D000;
        peripheralRegion2b.size = 0xB000; // 0x4001D000 - 0x40028000
        peripheralRegion2b.type = Memory::RegionType::Peripheral;
        peripheralRegion2b.readable = true;
        peripheralRegion2b.writable = true;
        peripheralRegion2b.executable = false;
        peripheralRegion2b.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handlePeripheralRead(addr, data, size);
        };
        peripheralRegion2b.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handlePeripheralWrite(addr, data, size);
        };
        memory->addRegion(peripheralRegion2b);

        // I2C0 (0x1000 bytes at 0x40044000)
        Memory::Region i2c0Region;
        i2c0Region.start = 0x40044000;
        i2c0Region.size = 0x1000;
        i2c0Region.type = Memory::RegionType::Peripheral;
        i2c0Region.readable = true;
        i2c0Region.writable = true;
        i2c0Region.executable = false;
        i2c0Region.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            uint32_t offset = addr - 0x40044000;
            uint32_t value = 0;
            if (i2cPeripheral && i2cPeripheral->readRegister(offset, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
            return false;
        };
        i2c0Region.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            uint32_t offset = addr - 0x40044000;
            uint32_t value = 0;
            if (size >= 4) {
                value = *reinterpret_cast<const uint32_t*>(data);
            } else if (size >= 2) {
                value = *reinterpret_cast<const uint16_t*>(data);
            } else {
                value = *data;
            }
            if (i2cPeripheral && i2cPeripheral->writeRegister(offset, value)) {
                return true;
            }
            return false;
        };
        memory->addRegion(i2c0Region);

        // I2C1 (0x1000 bytes at 0x40048000)
        Memory::Region i2c1Region;
        i2c1Region.start = 0x40048000;
        i2c1Region.size = 0x1000;
        i2c1Region.type = Memory::RegionType::Peripheral;
        i2c1Region.readable = true;
        i2c1Region.writable = true;
        i2c1Region.executable = false;
        i2c1Region.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            uint32_t offset = addr - 0x40048000;
            uint32_t value = 0;
            if (i2c1Peripheral && i2c1Peripheral->readRegister(offset, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
            return false;
        };
        i2c1Region.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            uint32_t offset = addr - 0x40048000;
            uint32_t value = 0;
            if (size >= 4) {
                value = *reinterpret_cast<const uint32_t*>(data);
            } else if (size >= 2) {
                value = *reinterpret_cast<const uint16_t*>(data);
            } else {
                value = *data;
            }
            if (i2c1Peripheral && i2c1Peripheral->writeRegister(offset, value)) {
                return true;
            }
            return false;
        };
        memory->addRegion(i2c1Region);

        // ADC (0x1000 bytes at 0x4004C000)
        Memory::Region adcRegion;
        adcRegion.start = 0x4004C000;
        adcRegion.size = 0x1000;
        adcRegion.type = Memory::RegionType::Peripheral;
        adcRegion.readable = true;
        adcRegion.writable = true;
        adcRegion.executable = false;
        adcRegion.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handleAdcRead(addr, data, size);
        };
        adcRegion.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handleAdcWrite(addr, data, size);
        };
        memory->addRegion(adcRegion);

        // PWM (0x1000 bytes at 0x40050000)
        Memory::Region pwmRegion;
        pwmRegion.start = 0x40050000;
        pwmRegion.size = 0x1000;
        pwmRegion.type = Memory::RegionType::Peripheral;
        pwmRegion.readable = true;
        pwmRegion.writable = true;
        pwmRegion.executable = false;
        pwmRegion.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handlePwmRead(addr, data, size);
        };
        pwmRegion.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handlePwmWrite(addr, data, size);
        };
        memory->addRegion(pwmRegion);

        // UART0 (0x1000 bytes at 0x40034000)
        Memory::Region uart0Region;
        uart0Region.start = UartPeripheral::UART0_BASE;
        uart0Region.size = 0x1000;
        uart0Region.type = Memory::RegionType::Peripheral;
        uart0Region.readable = true;
        uart0Region.writable = true;
        uart0Region.executable = false;
        uart0Region.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            uint32_t offset = addr - UartPeripheral::UART0_BASE;
            uint32_t value = 0;
            bool handled = false;
            if (uartPeripheral) {
                handled = uartPeripheral->readRegister(offset, value);
            }
            if (handled) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
            return false;
        };
        uart0Region.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            uint32_t offset = addr - UartPeripheral::UART0_BASE;
            uint32_t value = 0;
            if (size >= 4) {
                value = *reinterpret_cast<const uint32_t*>(data);
            } else if (size >= 2) {
                value = *reinterpret_cast<const uint16_t*>(data);
            } else {
                value = *data;
            }
            bool handled = false;
            if (uartPeripheral) {
                handled = uartPeripheral->writeRegister(offset, value);
            }
            return handled;
        };
        memory->addRegion(uart0Region);

        // UART1 (0x1000 bytes at 0x40038000)
        Memory::Region uart1Region;
        uart1Region.start = UartPeripheral::UART1_BASE;
        uart1Region.size = 0x1000;
        uart1Region.type = Memory::RegionType::Peripheral;
        uart1Region.readable = true;
        uart1Region.writable = true;
        uart1Region.executable = false;
        uart1Region.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            uint32_t offset = addr - UartPeripheral::UART1_BASE;
            uint32_t value = 0;
            if (uartPeripheral && uartPeripheral->readRegister(offset, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
            return false;
        };
        uart1Region.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            uint32_t offset = addr - UartPeripheral::UART1_BASE;
            uint32_t value = 0;
            if (size >= 4) {
                value = *reinterpret_cast<const uint32_t*>(data);
            } else if (size >= 2) {
                value = *reinterpret_cast<const uint16_t*>(data);
            } else {
                value = *data;
            }
            if (uartPeripheral && uartPeripheral->writeRegister(offset, value)) {
                return true;
            }
            return false;
        };
        memory->addRegion(uart1Region);

        // SPI0 (0x1000 bytes at 0x4003C000)
        Memory::Region spi0Region;
        spi0Region.start = Spi::SPI0_BASE;
        spi0Region.size = 0x1000;
        spi0Region.type = Memory::RegionType::Peripheral;
        spi0Region.readable = true;
        spi0Region.writable = true;
        spi0Region.executable = false;
        spi0Region.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            emuTrace() << "[EMU SPI0] READ  addr=0x" << std::hex << addr << " size=" << size << std::dec << std::endl;
            uint32_t value = 0;
            if (spiPeripheral && spiPeripheral->readRegister(addr, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                emuTrace() << "[EMU SPI0] READ  addr=0x" << std::hex << addr << " value=0x" << value << std::dec << std::endl;
                return true;
            }
            emuTrace() << "[EMU SPI0] READ  FAILED addr=0x" << std::hex << addr << std::dec << std::endl;
            return false;
        };
        spi0Region.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            emuTrace() << "[EMU SPI0] WRITE addr=0x" << std::hex << addr << " size=" << size << std::dec << std::endl;
            uint32_t value = 0;
            if (size >= 4) {
                value = *reinterpret_cast<const uint32_t*>(data);
            } else if (size >= 2) {
                value = *reinterpret_cast<const uint16_t*>(data);
            } else {
                value = *data;
            }
            emuTrace() << "[EMU SPI0] WRITE addr=0x" << std::hex << addr << " value=0x" << value << std::dec << std::endl;
            if (spiPeripheral && spiPeripheral->writeRegister(addr, value)) {
                return true;
            }
            return false;
        };
        memory->addRegion(spi0Region);

        // SPI1 (0x1000 bytes at 0x40040000)
        Memory::Region spi1Region;
        spi1Region.start = Spi::SPI1_BASE;
        spi1Region.size = 0x1000;
        spi1Region.type = Memory::RegionType::Peripheral;
        spi1Region.readable = true;
        spi1Region.writable = true;
        spi1Region.executable = false;
        spi1Region.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            uint32_t value = 0;
            if (spiPeripheral && spiPeripheral->readRegister(addr, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
            return false;
        };
        spi1Region.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            uint32_t value = 0;
            if (size >= 4) {
                value = *reinterpret_cast<const uint32_t*>(data);
            } else if (size >= 2) {
                value = *reinterpret_cast<const uint16_t*>(data);
            } else {
                value = *data;
            }
            if (spiPeripheral && spiPeripheral->writeRegister(addr, value)) {
                return true;
            }
            return false;
        };
        memory->addRegion(spi1Region);

        // Peripheral region 3: Split into non-overlapping ranges to avoid conflicts with specific peripherals
        // UART0: 0x40034000-0x40035000, UART1: 0x40038000-0x40039000, SPI0: 0x4003C000-0x4003D000, SPI1: 0x40040000-0x40041000
        // Range 1: 0x40029000 - 0x40034000 (before UART0)
        Memory::Region peripheralRegion3a;
        peripheralRegion3a.start = 0x40029000;
        peripheralRegion3a.size = 0x40034000 - 0x40029000; // 0xB000
        peripheralRegion3a.type = Memory::RegionType::Peripheral;
        peripheralRegion3a.readable = true;
        peripheralRegion3a.writable = true;
        peripheralRegion3a.executable = false;
        peripheralRegion3a.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handlePeripheralRead(addr, data, size);
        };
        peripheralRegion3a.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handlePeripheralWrite(addr, data, size);
        };
        memory->addRegion(peripheralRegion3a);

        // Range 2: 0x40035000 - 0x40038000 (between UART0 and UART1)
        Memory::Region peripheralRegion3b;
        peripheralRegion3b.start = 0x40035000;
        peripheralRegion3b.size = 0x40038000 - 0x40035000; // 0x3000
        peripheralRegion3b.type = Memory::RegionType::Peripheral;
        peripheralRegion3b.readable = true;
        peripheralRegion3b.writable = true;
        peripheralRegion3b.executable = false;
        peripheralRegion3b.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handlePeripheralRead(addr, data, size);
        };
        peripheralRegion3b.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handlePeripheralWrite(addr, data, size);
        };
        memory->addRegion(peripheralRegion3b);

        // Range 3: 0x40039000 - 0x4003C000 (between UART1 and SPI0)
        Memory::Region peripheralRegion3c;
        peripheralRegion3c.start = 0x40039000;
        peripheralRegion3c.size = 0x4003C000 - 0x40039000; // 0x3000
        peripheralRegion3c.type = Memory::RegionType::Peripheral;
        peripheralRegion3c.readable = true;
        peripheralRegion3c.writable = true;
        peripheralRegion3c.executable = false;
        peripheralRegion3c.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handlePeripheralRead(addr, data, size);
        };
        peripheralRegion3c.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handlePeripheralWrite(addr, data, size);
        };
        memory->addRegion(peripheralRegion3c);

        qCWarning(emulatorLog) << "Added peripheral regions: 0x40000000-0x40014000, 0x40015000-0x40028000, 0x40029000-0x40034000, 0x40035000-0x40038000, 0x40039000-0x4003C000, 0x4003D000-0x40040000, 0x40041000-0x40044000";

        // Add PPB (1MB at 0xE0000000) - SysTick, NVIC, SCB
        Memory::Region ppbRegion;
        ppbRegion.start = 0xE0000000;
        ppbRegion.size = 1024 * 1024;
        ppbRegion.type = Memory::RegionType::Peripheral;
        ppbRegion.readable = true;
        ppbRegion.writable = true;
        ppbRegion.executable = false;
        ppbRegion.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handlePpbRead(addr, data, size);
        };
        ppbRegion.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handlePpbWrite(addr, data, size);
        };
        memory->addRegion(ppbRegion);

        // Add SIO (0x100 bytes at 0xD0000000) - hardware divider, CPU control, etc.
        Memory::Region sioRegion;
        sioRegion.start = 0xD0000000;
        sioRegion.size = 0x100;
        sioRegion.type = Memory::RegionType::Peripheral;
        sioRegion.readable = true;
        sioRegion.writable = true;
        sioRegion.executable = false;
        sioRegion.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handleSioRead(addr, data, size);
        };
        sioRegion.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handleSioWrite(addr, data, size);
        };
        memory->addRegion(sioRegion);

        // Add IO_BANK0 (0x1000 bytes at 0x40014000) - GPIO function select
        Memory::Region ioBank0Region;
        ioBank0Region.start = 0x40014000;
        ioBank0Region.size = 0x1000;
        ioBank0Region.type = Memory::RegionType::Peripheral;
        ioBank0Region.readable = true;
        ioBank0Region.writable = true;
        ioBank0Region.executable = false;
        ioBank0Region.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handleIoBank0Read(addr, data, size);
        };
        ioBank0Region.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handleIoBank0Write(addr, data, size);
        };
        memory->addRegion(ioBank0Region);

        // Add PADS_BANK0 (0x1000 bytes at 0x40028000) - Pad control
        Memory::Region padsBank0Region;
        padsBank0Region.start = 0x40028000;
        padsBank0Region.size = 0x1000;
        padsBank0Region.type = Memory::RegionType::Peripheral;
        padsBank0Region.readable = true;
        padsBank0Region.writable = true;
        padsBank0Region.executable = false;
        padsBank0Region.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handlePadsBank0Read(addr, data, size);
        };
        padsBank0Region.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handlePadsBank0Write(addr, data, size);
        };
        memory->addRegion(padsBank0Region);

        // Add PADS_BANK0 mirror at 0x4001c000 (0x1000 bytes) - firmware bug workaround
        // Some firmware builds incorrectly use 0x4001c000+ for pads_bank0_hw->io[pin]
        Memory::Region padsBank0MirrorRegion;
        padsBank0MirrorRegion.start = 0x4001c000;
        padsBank0MirrorRegion.size = 0x1000;
        padsBank0MirrorRegion.type = Memory::RegionType::Peripheral;
        padsBank0MirrorRegion.readable = true;
        padsBank0MirrorRegion.writable = true;
        padsBank0MirrorRegion.executable = false;
        padsBank0MirrorRegion.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            // Translate address to main PADS_BANK0 region
            uint32_t translatedAddr = addr - 0x4001c000 + 0x40028000;
            emuTrace() << "DEBUG PADS_BANK0 mirror READ: addr=0x" << std::hex << addr << " -> 0x" << translatedAddr << std::dec << std::endl;
            emuTrace().flush();
            return handlePadsBank0Read(translatedAddr, data, size);
        };
        padsBank0MirrorRegion.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            // Translate address to main PADS_BANK0 region
            uint32_t translatedAddr = addr - 0x4001c000 + 0x40028000;
            emuTrace() << "DEBUG PADS_BANK0 mirror WRITE: addr=0x" << std::hex << addr << " -> 0x" << translatedAddr << std::dec << std::endl;
            emuTrace().flush();
            return handlePadsBank0Write(translatedAddr, data, size);
        };
        memory->addRegion(padsBank0MirrorRegion);

        // Add DMA (0x1000 bytes at 0x50000000)
        Memory::Region dmaRegion;
        dmaRegion.start = 0x50000000;
        dmaRegion.size = 0x1000;
        dmaRegion.type = Memory::RegionType::Peripheral;
        dmaRegion.readable = true;
        dmaRegion.writable = true;
        dmaRegion.executable = false;
        dmaRegion.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            return handleDmaRead(addr, data, size);
        };
        dmaRegion.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            return handleDmaWrite(addr, data, size);
        };
        memory->addRegion(dmaRegion);

        // Create CPU
        cpu = createCortexM0Plus(memory.get());

        // Set up NVIC pointers for interrupt handling
        if (cpu) {
            auto* cortexM0Plus = dynamic_cast<CortexM0Plus*>(cpu.get());
            if (cortexM0Plus) {
                cortexM0Plus->m_nvicIser = m_nvicIser;
                cortexM0Plus->m_nvicIcer = m_nvicIcer;
                cortexM0Plus->m_nvicIspr = m_nvicIspr;
                cortexM0Plus->m_nvicIcpr = m_nvicIcpr;
                cortexM0Plus->m_nvicIpr = m_nvicIpr;
                cortexM0Plus->m_scbIcsr = &m_scbIcsr;
                cortexM0Plus->m_scbVtor = &m_scbVtor;
                cortexM0Plus->m_scbShpr1 = &m_scbShpr1;
                cortexM0Plus->m_scbShpr2 = &m_scbShpr2;
                cortexM0Plus->m_scbShpr3 = &m_scbShpr3;
                // SysTick registers
                cortexM0Plus->m_systickCsr = &m_systickCsr;
                cortexM0Plus->m_systickRvr = &m_systickRvr;
                cortexM0Plus->m_systickCvr = &m_systickCvr;
            }
        }

        // Create ELF loader
        elfLoader = std::make_unique<ElfLoader>();

        i2cBus = std::make_unique<I2CBus>();

        // Add Timer peripheral region (0x44 bytes at 0x40054000 - matches Pico SDK timer_hw_t struct size)
        Memory::Region timerRegion;
        timerRegion.start = Timer::TIMER_BASE;
        timerRegion.size = Timer::TIMER_SIZE;
        timerRegion.type = Memory::RegionType::Peripheral;
        timerRegion.readable = true;
        timerRegion.writable = true;
        timerRegion.executable = false;
        timerRegion.readCallback = [this](uint32_t addr, uint8_t* data, size_t size) -> bool {
            emuTrace() << "TIMER REGION READ: addr=0x" << std::hex << addr << std::dec << " size=" << size << std::endl;
            emuTrace().flush();
            qCDebug(emulatorLog) << "TIMER REGION READ: addr=0x" << QString::number(addr, 16) << " size=" << size;
            uint32_t offset = addr - Timer::TIMER_BASE;
            uint32_t value = 0;
            if (timerPeripheral && timerPeripheral->readRegister(offset, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                emuTrace() << "  -> read handled: offset=0x" << std::hex << offset << std::dec << " value=0x" << std::hex << value << std::dec << std::endl;
                emuTrace().flush();
                qCDebug(emulatorLog) << "  -> read handled: offset=0x" << QString::number(offset, 16) << " value=0x" << QString::number(value, 16);
                return true;
            }
            emuTrace() << "  -> read NOT handled: offset=0x" << std::hex << offset << std::dec << std::endl;
            emuTrace().flush();
            qCDebug(emulatorLog) << "  -> read NOT handled: offset=0x" << QString::number(offset, 16);
            return false;
        };
        timerRegion.writeCallback = [this](uint32_t addr, const uint8_t* data, size_t size) -> bool {
            uint32_t pc = cpu ? cpu->pc() : 0;
            emuTrace() << "TIMER REGION WRITE: addr=0x" << std::hex << addr << std::dec << " size=" << size << " PC=0x" << std::hex << pc << std::dec << std::endl;
            emuTrace().flush();
            qCDebug(emulatorLog) << "TIMER REGION WRITE: addr=0x" << QString::number(addr, 16) << " size=" << size << " PC=0x" << QString::number(pc, 16);
            uint32_t offset = addr - Timer::TIMER_BASE;
            uint32_t value = 0;
            if (size >= 4) {
                value = *reinterpret_cast<const uint32_t*>(data);
            } else if (size >= 2) {
                value = *reinterpret_cast<const uint16_t*>(data);
            } else {
                value = *data;
            }
            emuTrace() << "  -> value=0x" << std::hex << value << std::dec << " timerPeripheral=" << (timerPeripheral ? "yes" : "null") << std::endl;
            emuTrace().flush();
            qCDebug(emulatorLog) << "  -> value=0x" << QString::number(value, 16) << " timerPeripheral=" << (timerPeripheral ? "yes" : "null");
            if (timerPeripheral && timerPeripheral->writeRegister(offset, value)) {
                emuTrace() << "  -> write handled: offset=0x" << std::hex << offset << std::dec << std::endl;
                emuTrace().flush();
                qCDebug(emulatorLog) << "  -> write handled: offset=0x" << QString::number(offset, 16);
                return true;
            }
            emuTrace() << "  -> write NOT handled: offset=0x" << std::hex << offset << std::dec << std::endl;
            emuTrace().flush();
            qCDebug(emulatorLog) << "  -> write NOT handled: offset=0x" << QString::number(offset, 16);
            return false;
        };
        bool timerRegionAdded = memory->addRegion(timerRegion);
        emuTrace() << "Timer region addRegion returned: " << (timerRegionAdded ? "true" : "false") << std::endl;
        emuTrace().flush();
        qCDebug(emulatorLog) << "Timer region addRegion returned: " << (timerRegionAdded ? "true" : "false");
        qCDebug(emulatorLog) << "Timer region: start=0x" << QString::number(timerRegion.start, 16) << " size=0x" << QString::number(timerRegion.size, 16);
        // Debug: print all regions
        emuTrace() << "All memory regions after timerRegion added:" << std::endl;
        // Note: SimpleMemory doesn't expose regions directly, but we can check via internal access

        // Set up timer callback to advance timer peripheral each CPU cycle
        if (cpu) {
            cpu->setTimerCallback([this](uint64_t cycles) {
                if (timerPeripheral) {
                    // RP2040 timer runs at 1 MHz (1 microsecond per tick)
                    // CPU runs at ~125 MHz (125 cycles per microsecond)
                    // So timer advances 1 microsecond per 125 CPU cycles
                    static const uint64_t CYCLES_PER_TIMER_TICK = 125;
                    static uint64_t lastTimerTicks = 0;
                    uint64_t timerTicks = cycles / CYCLES_PER_TIMER_TICK;
                    if (timerTicks > lastTimerTicks) {
                        timerPeripheral->advanceTime(timerTicks - lastTimerTicks);
                        lastTimerTicks = timerTicks;
                    }
                }
            });

            // Set up PC callback to handle bootrom trampoline at 0x10001e20
            // The bootrom function table at 0x10000014 is patched to point to our trampoline at 0x10001e21.
            // rom_funcs_lookup will read the table and return the trampoline address in R0.
            // The firmware will then BLX R0 to call the trampoline, triggering our callback at 0x10001e20.
            // We implement the bootrom functions and RETURN TO CALLER (LR) so the CPU runs the real startup code.
            auto* cpuPtr = cpu.get();
            auto* memPtr = memory.get();
            cpu->setPcCallback([cpuPtr, memPtr](uint32_t pc, Cpu::Registers& regs) -> bool {
                // Handle bootrom trampoline at 0x10001e20 (and flash alias 0x00001e20)
                if (pc == 0x10001e20 || pc == 0x00001e20) {
                    // Bootrom trampoline - used for ALL bootrom functions
                    uint32_t funcIndex = regs.r[0];
                    uint32_t lr = regs.r[14] & ~1u;

                    // Known bootrom function indices (from Pico SDK bootrom table):
                    // 0x00: memcpy(dest, src, n) -> R1=dest, R2=src, R3=n
                    // 0x01: memset(s, c, n) -> R1=s, R2=c, R3=n
                    // 0x02: memmove(dest, src, n) -> R1=dest, R2=src, R3=n
                    // 0x03: memcmp(s1, s2, n) -> R1=s1, R2=s2, R3=n
                    // 0x04: strlen(s) -> R1=s
                    // ...
                    // 0x16: clock_get_hz(clock_index) -> R1=clock_index
                    // 0x17: clock_get_hz (alternate)
                    // 0x18: clock_configure
                    // 0x19: clock_set_reported_hz
                    // 0x1A: clock_get_report_hz
                    // 0x2B: ____aeabi_idiv0 (divide by zero) - index 43
                    // 0x2C: ____aeabi_idiv

                    // Handle memcpy (index 0x00 = 0)
                    // void *memcpy(void *dest, const void *src, size_t n)
                    // Args: R1=dest, R2=src, R3=n
                    if (funcIndex == 0x00) {
                        uint32_t dest = regs.r[1];
                        uint32_t src = regs.r[2];
                        uint32_t n = regs.r[3];
                        // Simple byte-by-byte copy
                        for (uint32_t i = 0; i < n; ++i) {
                            uint8_t byte = memPtr->read8(src + i);
                            memPtr->write8(dest + i, byte);
                        }
                        regs.r[0] = dest; // Return dest in R0
                        regs.r[15] = lr | 1; // Return to caller
                        return true;
                    }

                    // Handle memset (index 0x01 = 1)
                    // void *memset(void *s, int c, size_t n)
                    // Args: R1=s, R2=c, R3=n
                    if (funcIndex == 0x01) {
                        uint32_t s = regs.r[1];
                        uint32_t c = regs.r[2] & 0xFF;
                        uint32_t n = regs.r[3];
                        for (uint32_t i = 0; i < n; ++i) {
                            memPtr->write8(s + i, static_cast<uint8_t>(c));
                        }
                        regs.r[0] = s; // Return s in R0
                        regs.r[15] = lr | 1;
                        return true;
                    }

                    // Handle memmove (index 0x02 = 2)
                    // void *memmove(void *dest, const void *src, size_t n)
                    // Args: R1=dest, R2=src, R3=n
                    if (funcIndex == 0x02) {
                        uint32_t dest = regs.r[1];
                        uint32_t src = regs.r[2];
                        uint32_t n = regs.r[3];
                        // Use temporary buffer for overlapping regions
                        std::vector<uint8_t> temp(n);
                        for (uint32_t i = 0; i < n; ++i) {
                            temp[i] = memPtr->read8(src + i);
                        }
                        for (uint32_t i = 0; i < n; ++i) {
                            memPtr->write8(dest + i, temp[i]);
                        }
                        regs.r[0] = dest;
                        regs.r[15] = lr | 1;
                        return true;
                    }

                    // Handle memcmp (index 0x03 = 3)
                    // int memcmp(const void *s1, const void *s2, size_t n)
                    // Args: R1=s1, R2=s2, R3=n
                    if (funcIndex == 0x03) {
                        uint32_t s1 = regs.r[1];
                        uint32_t s2 = regs.r[2];
                        uint32_t n = regs.r[3];
                        int result = 0;
                        for (uint32_t i = 0; i < n; ++i) {
                            uint8_t b1 = memPtr->read8(s1 + i);
                            uint8_t b2 = memPtr->read8(s2 + i);
                            if (b1 != b2) {
                                result = (b1 > b2) ? 1 : -1;
                                break;
                            }
                        }
                        regs.r[0] = static_cast<uint32_t>(result);
                        regs.r[15] = lr | 1;
                        return true;
                    }

                    // Handle strlen (index 0x04 = 4)
                    // size_t strlen(const char *s)
                    // Args: R1=s
                    if (funcIndex == 0x04) {
                        uint32_t s = regs.r[1];
                        uint32_t len = 0;
                        while (true) {
                            uint8_t byte = memPtr->read8(s + len);
                            if (byte == 0) {
                                break;
                            }
                            ++len;
                        }
                        regs.r[0] = len;
                        regs.r[15] = lr | 1;
                        return true;
                    }

                    // Handle clock_get_hz (index 0x16 = 22)
                    // Args: R1=clock_index
                    if (funcIndex == 0x16 || funcIndex == 0x17) {
                        uint32_t clockIndex = regs.r[1];
                        static const uint32_t clockFreqs[6] = {
                            12000000,   // clk_ref = 12 MHz (XOSC)
                            125000000,  // clk_sys = 125 MHz (PLL)
                            125000000,  // clk_peri = 125 MHz
                            48000000,   // clk_usb = 48 MHz
                            48000000,   // clk_adc = 48 MHz
                            46875       // clk_rtc = 46875 Hz
                        };
                        if (clockIndex < 6) {
                            regs.r[0] = clockFreqs[clockIndex];
                        } else {
                            regs.r[0] = 0;
                        }
                        // Return to caller (LR)
                        regs.r[15] = lr | 1; // Set PC to LR with Thumb bit
                        return true;
                    }

                    // Handle divide-by-zero (____aeabi_idiv0, index 0x2B = 43)
                    if (funcIndex == 0x2B) {
                        if (cpuPtr) cpuPtr->stop();
                        return true;
                    }

                    // Handle clock_configure (index 0x18 = 24)
                    // bool clock_configure(uint clock_index, uint32_t src, uint32_t div, uint32_t freq)
                    // Args: R1=clock_index, R2=src, R3=div, R4=freq (but R4 not accessible here, assume on stack)
                    if (funcIndex == 0x18) {
                        // For our emulation, just return success (true/1 in R0)
                        regs.r[0] = 1;
                        regs.r[15] = lr | 1; // Return to caller - let startup code continue
                        return true;
                    }

                    // Handle clock_set_reported_hz (index 0x19 = 25)
                    // void clock_set_reported_hz(uint clock_index, uint32_t freq)
                    // Args: R1=clock_index, R2=freq
                    if (funcIndex == 0x19) {
                        regs.r[0] = 0; // void return
                        regs.r[15] = lr | 1;
                        return true;
                    }

                    // Handle clock_get_reported_hz (index 0x1A = 26)
                    // uint32_t clock_get_reported_hz(uint clock_index)
                    // Args: R1=clock_index
                    if (funcIndex == 0x1A) {
                        uint32_t clockIndex = regs.r[1];
                        static const uint32_t clockFreqs[6] = {
                            12000000,   // clk_ref = 12 MHz (XOSC)
                            125000000,  // clk_sys = 125 MHz (PLL)
                            125000000,  // clk_peri = 125 MHz
                            48000000,   // clk_usb = 48 MHz
                            48000000,   // clk_adc = 48 MHz
                            46875       // clk_rtc = 46875 Hz
                        };
                        if (clockIndex < 6) {
                            regs.r[0] = clockFreqs[clockIndex];
                        } else {
                            regs.r[0] = 0;
                        }
                        regs.r[15] = lr | 1;
                        return true;
                    }

                    // Handle clock_gpio_init (index 0x1B = 27) - might be called for GPCLK
                    if (funcIndex == 0x1B) {
                        regs.r[0] = 0;
                        regs.r[15] = lr | 1;
                        return true;
                    }

                    // For unhandled bootrom functions, return to caller (LR) with success=0
                    // This prevents the trampoline from executing and jumping to invalid bootrom addresses
                    regs.r[0] = 0; // Return 0/null
                    regs.r[15] = lr | 1; // Return to caller
                    return true;
                }
                return false;
            });
        }

        // Create MPU6050 and add to I2C peripheral (which the firmware talks to)
        mpu6050 = std::make_unique<MPU6050Device>();
        auto mpuDevice = mpu6050->toI2CDevice(MPU6050Device::DEFAULT_ADDRESS);
        I2CPeripheral::Device peripheralDevice;
        peripheralDevice.address = mpuDevice.address;
        peripheralDevice.transaction = mpuDevice.transaction;
        i2cPeripheral->addDevice(peripheralDevice);
        i2c1Peripheral->addDevice(peripheralDevice);

        // Also add to I2C bus for completeness
        I2CBus::Device busDevice;
        busDevice.address = mpuDevice.address;
        busDevice.transaction = mpuDevice.transaction;
        i2cBus->addDevice(busDevice);
    }

    bool handlePeripheralRead(uint32_t addr, uint8_t* data, size_t size) {
        // Track last peripheral access for debugging
        if (cpu) {
            cpu->recordPeripheralRead(addr, cpu->getCycleCount());
        }
        // DEBUG: Log timer peripheral reads
        if (addr >= 0x40054000 && addr < 0x40054040) {
            // emuTrace() << "handlePeripheralRead TIMER: addr=0x" << std::hex << addr << std::dec << " PC=0x" << std::hex << cpu->pc() << std::dec << std::endl;
        }
        // DEBUG: Log first few peripheral reads
        static int readCount = 0;
        if (readCount < 10) {
            // emuTrace() << "handlePeripheralRead: addr=0x" << std::hex << addr << std::dec << " PC=0x" << std::hex << cpu->pc() << std::dec << std::endl;
            readCount++;
        }
        // I2C0 base: 0x40044000
        // I2C1 base: 0x40048000
        // Clocks base: 0x40008000
        // Resets base: 0x4000C000
        // GPIO base: 0x40014000 (IO_BANK0) and 0x40028000 (PADS_BANK0) and 0xD0000000 (SIO)

        if (addr >= 0x40044000 && addr < 0x40044000 + 0x100) {
            uint32_t offset = addr - 0x40044000;
            uint32_t value = 0;
            if (i2cPeripheral && i2cPeripheral->readRegister(offset, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
        }
        if (addr >= 0x40048000 && addr < 0x40048000 + 0x100) {
            uint32_t offset = addr - 0x40048000;
            uint32_t value = 0;
            if (i2c1Peripheral && i2c1Peripheral->readRegister(offset, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
        }


        // UART0 base: 0x40034000
        if (addr >= UartPeripheral::UART0_BASE && addr < UartPeripheral::UART0_BASE + 0x100) {
            uint32_t offset = addr - UartPeripheral::UART0_BASE;
            uint32_t value = 0;
            if (uartPeripheral && uartPeripheral->readRegister(offset, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
        }

        // UART1 base: 0x40038000
        if (addr >= UartPeripheral::UART1_BASE && addr < UartPeripheral::UART1_BASE + 0x100) {
            uint32_t offset = addr - UartPeripheral::UART1_BASE;
            uint32_t value = 0;
            if (uartPeripheral && uartPeripheral->readRegister(offset, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
        }

        // Clocks at 0x40008000
        if (addr >= 0x40008000 && addr < 0x40008000 + 0x80) {
            uint32_t offset = addr - 0x40008000;
            uint32_t value = 0;
            if (clocksPeripheral && clocksPeripheral->readRegister(offset, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
        }

        // Resets at 0x4000C000
        if (addr >= 0x4000C000 && addr < 0x4000C000 + 0x10) {
            uint32_t offset = addr - 0x4000C000;
            uint32_t value = 0;
            if (resetsPeripheral && resetsPeripheral->readRegister(offset, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
        }

        // PLL_SYS at 0x4000E000 (0x100 bytes)
        if (addr >= 0x4000E000 && addr < 0x4000E000 + 0x100) {
            uint32_t offset = addr - 0x4000E000;
            uint32_t value = 0;
            // Return sensible defaults for PLL_SYS registers
            // PLL_CTRL (0x00), PLL_PWR (0x04), PLL_FBDIV_INT (0x08), PLL_PRIM (0x0C), PLL_CS (0x10)
            switch (offset) {
                case 0x00: // PLL_CTRL - bit 31 = ENABLE (set by bootrom)
                    value = 0x80000000; // ENABLE=1
                    break;
                case 0x04: // PLL_PWR
                    value = 0x00000000; // VCOPD=0, PD=0 (powered up)
                    break;
                case 0x08: // PLL_FBDIV_INT
                    value = 0x00000028; // Default feedback divider
                    break;
                case 0x0C: // PLL_PRIM
                    value = 0x00000007; // POSTDIV1=7, POSTDIV2=1
                    break;
                case 0x10: // PLL_CS (status)
                    value = 0x00000001; // LOCK=1 (PLL locked)
                    break;
                default:
                    value = 0;
            }
            if (size >= 4) {
                *reinterpret_cast<uint32_t*>(data) = value;
            } else if (size >= 2) {
                *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
            } else {
                *data = value & 0xFF;
            }
            return true;
        }

        // PLL_USB at 0x4000F000 (0x100 bytes)
        if (addr >= 0x4000F000 && addr < 0x4000F000 + 0x100) {
            uint32_t offset = addr - 0x4000F000;
            uint32_t value = 0;
            // Return sensible defaults for PLL_USB registers
            switch (offset) {
                case 0x00: // PLL_CTRL - bit 31 = ENABLE (set by bootrom)
                    value = 0x80000000; // ENABLE=1
                    break;
                case 0x04: // PLL_PWR
                    value = 0x00000000; // VCOPD=0, PD=0 (powered up)
                    break;
                case 0x08: // PLL_FBDIV_INT
                    value = 0x00000028;
                    break;
                case 0x0C: // PLL_PRIM
                    value = 0x00000007;
                    break;
                case 0x10: // PLL_CS (status)
                    value = 0x00000001; // LOCK=1
                    break;
                default:
                    value = 0;
            }
            if (size >= 4) {
                *reinterpret_cast<uint32_t*>(data) = value;
            } else if (size >= 2) {
                *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
            } else {
                *data = value & 0xFF;
            }
            return true;
        }

        // XOSC at 0x40001000 (0x80 bytes)
        if (addr >= 0x40001000 && addr < 0x40001000 + 0x80) {
            uint32_t offset = addr - 0x40001000;
            uint32_t value = 0;
            // XOSC registers: CTRL (0x00), STATUS (0x04), DORMANT (0x08), STARTUP (0x0C), COUNT (0x10)
            switch (offset) {
                case 0x00: // CTRL - frequency range, enable
                    value = 0x000000FA; // FREQ_RANGE=1 (1-15MHz), ENABLE=1
                    break;
                case 0x04: // STATUS - stable, enabled
                    value = 0x00000003; // STABLE=1, ENABLED=1
                    break;
                case 0x08: // DORMANT
                    value = 0x00000000;
                    break;
                case 0x0C: // STARTUP
                    value = 0x000000C0; // Default startup delay
                    break;
                case 0x10: // COUNT
                    value = 0x00000000;
                    break;
                default:
                    value = 0;
            }
            if (size >= 4) {
                *reinterpret_cast<uint32_t*>(data) = value;
            } else if (size >= 2) {
                *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
            } else {
                *data = value & 0xFF;
            }
            return true;
        }

        // GPIO - SIO at 0xD0000000 - only handle hardware divider registers (0x60-0x84)
        // Other SIO registers (GPIO_IN, GPIO_OUT, GPIO_OE, etc.) are handled by gpioPeripheral
        if (addr >= 0xD0000000 && addr < 0xD0000000 + 0x100) {
            uint32_t offset = addr - 0xD0000000;
            // Only handle divider registers here
            if (offset >= 0x60 && offset <= 0x84) {
                uint32_t value = 0;
                // SIO hardware divider registers:
                // 0x78 = UDIVIDEND (read/write), 0x7C = UDIVISOR (read/write)
                // 0x80 = UQUOTIENT (read), 0x84 = UREMAINDER (read)
                // SIO software division routine (divmod_u32u32_core):
                // 0x60 = dividend (read), 0x64 = divisor (read)
                // 0x70 = quotient (read), 0x74 = remainder (read)
                if (offset == 0x60) {
                    value = sioSwDividend;
                } else if (offset == 0x64) {
                    value = sioSwDivisor;
                } else if (offset == 0x70) {
                    value = sioSwQuotient;
                } else if (offset == 0x74) {
                    value = sioSwRemainder;
                } else if (offset == 0x78) {
                    // UDIVIDEND read: return stored dividend with bit 2 always set
                    // to indicate hardware divider is present on RP2040.
                    // Pico SDK checks bit 2 (after >> 2, checks carry) to detect
                    // if hardware divider exists. Bit 1 is the busy flag.
                    value = sioDividend;
                } else if (offset == 0x7C) {
                    value = sioDivisor;
                } else if (offset == 0x80) {
                    value = sioQuotient;
                } else if (offset == 0x84) {
                    value = sioRemainder;
                }
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
            // For non-divider SIO registers, fall through to gpioPeripheral
        }

        // GPIO - IO_BANK0 at 0x40014000, PADS_BANK0 at 0x40028000, SIO at 0xD0000000
        // Use Gpio peripheral class for register-level emulation
        uint32_t value = 0;
        if (gpioPeripheral && gpioPeripheral->readRegister(addr, value)) {
            if (size >= 4) {
                *reinterpret_cast<uint32_t*>(data) = value;
            } else if (size >= 2) {
                *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
            } else {
                *data = value & 0xFF;
            }
            return true;
        }

        // Timer at 0x40054000 - use Timer peripheral class
        if (addr >= Timer::TIMER_BASE && addr < Timer::TIMER_BASE + Timer::TIMER_SIZE) {
            uint32_t offset = addr - Timer::TIMER_BASE;
            uint32_t value = 0;
            if (timerPeripheral && timerPeripheral->readRegister(offset, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
        }

        logUnimplementedRead(addr);
        return false;
    }

    bool handlePeripheralWrite(uint32_t addr, const uint8_t* data, size_t size) {
        // Track last peripheral access for debugging
        uint32_t value = 0;
        if (size >= 4) {
            value = *reinterpret_cast<const uint32_t*>(data);
        } else if (size >= 2) {
            value = *reinterpret_cast<const uint16_t*>(data);
        } else {
            value = *data;
        }
        if (cpu) {
            cpu->recordPeripheralWrite(addr, value, cpu->getCycleCount());
        }
        // DEBUG: Log I2C0 writes
        if (addr >= 0x40044000 && addr < 0x40044100) {
            printf("handlePeripheralWrite: I2C0 addr=0x%08X value=0x%08X size=%zu PC=0x%08X\n", addr, value, size, cpu ? cpu->pc() : 0);
        }
        // I2C0 base: 0x40044000
        if (addr >= 0x40044000 && addr < 0x40044000 + 0x100) {
            uint32_t offset = addr - 0x40044000;
            if (i2cPeripheral && i2cPeripheral->writeRegister(offset, value)) {
                return true;
            }
        }
        if (addr >= 0x40048000 && addr < 0x40048000 + 0x100) {
            uint32_t offset = addr - 0x40048000;
            if (i2c1Peripheral && i2c1Peripheral->writeRegister(offset, value)) {
                return true;
            }
        }

        // UART0 base: 0x40034000
        if (addr >= UartPeripheral::UART0_BASE && addr < UartPeripheral::UART0_BASE + 0x100) {
            uint32_t offset = addr - UartPeripheral::UART0_BASE;
            if (offset == 0x38) { // IMSC register - extra debug
                emuTrace() << "handlePeripheralWrite UART0 IMSC: addr=0x" << std::hex << addr << " value=0x" << value << " size=" << size << std::dec << std::endl;
            }
            if (uartPeripheral && uartPeripheral->writeRegister(offset, value)) {
                if (offset == 0x38) { // IMSC register - extra debug
                    emuTrace() << "  -> write handled" << std::endl;
                }
                return true;
            }
            if (offset == 0x38) { // IMSC register - extra debug
                emuTrace() << "  -> write NOT handled" << std::endl;
            }
        }

        // UART1 base: 0x40038000
        if (addr >= UartPeripheral::UART1_BASE && addr < UartPeripheral::UART1_BASE + 0x100) {
            uint32_t offset = addr - UartPeripheral::UART1_BASE;
            if (uartPeripheral && uartPeripheral->writeRegister(offset, value)) {
                return true;
            }
        }

        // Clocks at 0x40008000
        if (addr >= 0x40008000 && addr < 0x40008000 + 0x80) {
            uint32_t offset = addr - 0x40008000;
            if (clocksPeripheral && clocksPeripheral->writeRegister(offset, value)) {
                return true;
            }
        }

        // Resets at 0x4000C000
        if (addr >= 0x4000C000 && addr < 0x4000C000 + 0x10) {
            uint32_t offset = addr - 0x4000C000;
            if (resetsPeripheral && resetsPeripheral->writeRegister(offset, value)) {
                return true;
            }
        }

        // PLL_SYS at 0x4000E000 (0x100 bytes)
        if (addr >= 0x4000E000 && addr < 0x4000E000 + 0x100) {
            uint32_t offset = addr - 0x4000E000;
            // Firmware bug workaround: writes to PLL_SYS_CTRL (offset 0) should go to RESETS.RESET
            if (offset == 0x00 && resetsPeripheral) {
                resetsPeripheral->writeRegister(ResetsPeripheral::RESET, value);
            }
            return true;
        }

        // PLL_USB at 0x4000F000 (0x100 bytes)
        if (addr >= 0x4000F000 && addr < 0x4000F000 + 0x100) {
            uint32_t offset = addr - 0x4000F000;
            uint32_t value = 0;
            if (size >= 4) {
                value = *reinterpret_cast<const uint32_t*>(data);
            } else if (size >= 2) {
                value = *reinterpret_cast<const uint16_t*>(data);
            } else {
                value = *data;
            }
            // Firmware bug workaround: writes to PLL_USB_CTRL (offset 0) should go to RESETS.RESET
            if (offset == 0x00 && resetsPeripheral) {
                resetsPeripheral->writeRegister(ResetsPeripheral::RESET, value);
            }
            return true;
        }

        // Timer at 0x40054000
        if (addr >= Timer::TIMER_BASE && addr < Timer::TIMER_BASE + Timer::TIMER_SIZE) {
            uint32_t offset = addr - Timer::TIMER_BASE;
            uint32_t value = 0;
            if (size >= 4) {
                value = *reinterpret_cast<const uint32_t*>(data);
            } else if (size >= 2) {
                value = *reinterpret_cast<const uint16_t*>(data);
            } else {
                value = *data;
            }
            if (timerPeripheral && timerPeripheral->writeRegister(offset, value)) {
                return true;
            }
        }

        // GPIO - SIO at 0xD0000000 - only handle hardware divider registers (0x60-0x7C)
        // Other SIO registers (GPIO_OUT, GPIO_OE, etc.) are handled by gpioPeripheral
        if (addr >= 0xD0000000 && addr < 0xD0000000 + 0x100) {
            uint32_t offset = addr - 0xD0000000;
            // Only handle divider registers here (writes to 0x60, 0x64, 0x78, 0x7C)
            if (offset == 0x60 || offset == 0x64 || offset == 0x78 || offset == 0x7C) {
                uint32_t value = 0;
                if (size >= 4) {
                    value = *reinterpret_cast<const uint32_t*>(data);
                } else if (size >= 2) {
                    value = *reinterpret_cast<const uint16_t*>(data);
                } else {
                    value = *data;
                }
                // SIO hardware divider registers:
                // 0x78 = UDIVIDEND (write) - sets busy flag (bit 1)
                // 0x7C = UDIVISOR (write) - triggers division, clears busy flag when done
                // 0x80 = UQUOTIENT (read)
                // 0x84 = UREMAINDER (read)
                // SIO software division routine (divmod_u32u32_core):
                // 0x60 = dividend (write), 0x64 = divisor (write) - triggers division
                // 0x70 = quotient (read), 0x74 = remainder (read)
                if (offset == 0x60) {
                    // Writing dividend for software division
                    sioSwDividend = value;
                    return true;
                }
                if (offset == 0x64) {
                    // Writing divisor for software division - triggers division
                    sioSwDivisor = (value == 0) ? 1 : value; // Avoid divide by zero
                    // Perform division immediately on divisor write
                    sioSwQuotient = sioSwDividend / sioSwDivisor;
                    sioSwRemainder = sioSwDividend % sioSwDivisor;
                    return true;
                }
                if (offset == 0x78) {
                    // Writing UDIVIDEND sets busy flag (bit 1)
                    sioDividend = value | 0x2; // Set bit 1 (busy)
                    return true;
                }
                if (offset == 0x7C) {
                    // Writing UDIVISOR triggers division
                    sioDivisor = (value == 0) ? 1 : value; // Avoid divide by zero
                    // Perform division immediately on divisor write
                    sioQuotient = sioDividend / sioDivisor;
                    sioRemainder = sioDividend % sioDivisor;
                    // Clear busy flag (bit 1) when division complete
                    sioDividend &= ~0x2u;
                    return true;
                }
            }
            // For non-divider SIO registers, fall through to gpioPeripheral
        }

        // GPIO - IO_BANK0 at 0x40014000, PADS_BANK0 at 0x40028000, SIO at 0xD0000000 (non-divider)
        if (gpioPeripheral && gpioPeripheral->writeRegister(addr, value)) {
            return true;
        }

        logUnimplementedWrite(addr);
        return false;
    }

    bool handlePpbRead(uint32_t addr, uint8_t* data, size_t size) {
        // PPB (Private Peripheral Bus) - SysTick, NVIC, SCB
        // SysTick: 0xE000E010 - 0xE000E01C
        // NVIC: 0xE000E100 - 0xE000EC00
        // SCB: 0xE000ED00 - 0xE000ED8C

        uint32_t offset = addr - 0xE0000000;
        uint32_t value = 0;

        // SysTick registers (0xE010-0xE01C)
        if (addr >= 0xE000E010 && addr <= 0xE000E01C) {
            switch (addr) {
                case 0xE000E010: // SYST_CSR - Control and Status
                    value = m_systickCsr;
                    break;
                case 0xE000E014: // SYST_RVR - Reload Value
                    value = m_systickRvr;
                    break;
                case 0xE000E018: // SYST_CVR - Current Value
                    value = m_systickCvr;
                    break;
                case 0xE000E01C: // SYST_CALIB - Calibration Value
                    value = 0x00000000; // No calibration (external clock)
                    break;
            }
        }
        // NVIC ISER (0xE100-0xE11C)
        else if (addr >= 0xE000E100 && addr < 0xE000E120) {
            int idx = (addr - 0xE000E100) / 4;
            if (idx >= 0 && idx < 8) value = m_nvicIser[idx];
        }
        // NVIC ICER (0xE180-0xE19C)
        else if (addr >= 0xE000E180 && addr < 0xE000E1A0) {
            int idx = (addr - 0xE000E180) / 4;
            if (idx >= 0 && idx < 8) value = m_nvicIcer[idx];
        }
        // NVIC ISPR (0xE200-0xE21C)
        else if (addr >= 0xE000E200 && addr < 0xE000E220) {
            int idx = (addr - 0xE000E200) / 4;
            if (idx >= 0 && idx < 8) value = m_nvicIspr[idx];
        }
        // NVIC ICPR (0xE280-0xE29C)
        else if (addr >= 0xE000E280 && addr < 0xE000E2A0) {
            int idx = (addr - 0xE000E280) / 4;
            if (idx >= 0 && idx < 8) value = m_nvicIcpr[idx];
        }
        // NVIC IPR (0xE400-0xE4EC)
        else if (addr >= 0xE000E400 && addr < 0xE000E4F0) {
            int idx = (addr - 0xE000E400) / 4;
            if (idx >= 0 && idx < 60) value = m_nvicIpr[idx];
        }
        // SCB registers
        else if (addr == 0xE000ED00) { // CPUID
            value = 0x410CC200; // Cortex-M0+ r0p1
        }
        else if (addr == 0xE000ED04) { // ICSR - Interrupt Control and State
            value = m_scbIcsr;
        }
        else if (addr == 0xE000ED08) { // VTOR - Vector Table Offset
            value = m_scbVtor;
        }
        else if (addr == 0xE000ED0C) { // AIRCR - Application Interrupt and Reset Control
            value = 0xFA050000; // VECTKEY + default values
        }
        else if (addr == 0xE000ED10) { // SCR - System Control Register
            value = m_scbScr;
        }
        else if (addr == 0xE000ED14) { // CCR - Configuration and Control Register
            value = 0x00000200; // STKALIGN (bit 9) = 1
        }
        else if (addr == 0xE000ED18) { // SHPR1 - System Handler Priority 1
            value = m_scbShpr1;
        }
        else if (addr == 0xE000ED1C) { // SHPR2 - System Handler Priority 2
            value = m_scbShpr2;
        }
        else if (addr == 0xE000ED20) { // SHPR3 - System Handler Priority 3
            value = m_scbShpr3;
        }
        else {
            // Return 0 for unimplemented registers
            value = 0;
        }

        if (size >= 4) {
            *reinterpret_cast<uint32_t*>(data) = value;
        } else if (size >= 2) {
            *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
        } else {
            *data = value & 0xFF;
        }
        return true;
    }

    bool handlePpbWrite(uint32_t addr, const uint8_t* data, size_t size) {
        uint32_t value = 0;
        if (size >= 4) {
            value = *reinterpret_cast<const uint32_t*>(data);
        } else if (size >= 2) {
            value = *reinterpret_cast<const uint16_t*>(data);
        } else {
            value = *data;
        }

        // SysTick registers
        if (addr >= 0xE000E010 && addr <= 0xE000E01C) {
            switch (addr) {
                case 0xE000E010: // SYST_CSR - Control and Status
                    m_systickCsr = value & 0x7; // Bits 0=ENABLE, 1=TICKINT, 2=CLKSOURCE
                    if (value & 1) {
                        // Timer enabled - initialize CVR from RVR
                        m_systickCvr = m_systickRvr;
                    }
                    break;
                case 0xE000E014: // SYST_RVR - Reload Value
                    m_systickRvr = value & 0x00FFFFFF; // 24-bit
                    break;
                case 0xE000E018: // SYST_CVR - Current Value
                    // Writing any value clears CVR to 0
                    m_systickCvr = 0;
                    // Also clear COUNTFLAG in CSR
                    m_systickCsr &= ~(1 << 16);
                    break;
            }
        }
        // NVIC ISER
        else if (addr >= 0xE000E100 && addr < 0xE000E120) {
            int idx = (addr - 0xE000E100) / 4;
            if (idx >= 0 && idx < 8) m_nvicIser[idx] = value;
        }
        // NVIC ICER
        else if (addr >= 0xE000E180 && addr < 0xE000E1A0) {
            int idx = (addr - 0xE000E180) / 4;
            if (idx >= 0 && idx < 8) m_nvicIcer[idx] = value;
        }
        // NVIC ISPR
        else if (addr >= 0xE000E200 && addr < 0xE000E220) {
            int idx = (addr - 0xE000E200) / 4;
            if (idx >= 0 && idx < 8) m_nvicIspr[idx] = value;
        }
        // NVIC ICPR
        else if (addr >= 0xE000E280 && addr < 0xE000E2A0) {
            int idx = (addr - 0xE000E280) / 4;
            if (idx >= 0 && idx < 8) m_nvicIcpr[idx] = value;
        }
        // NVIC IPR
        else if (addr >= 0xE000E400 && addr < 0xE000E4F0) {
            int idx = (addr - 0xE000E400) / 4;
            if (idx >= 0 && idx < 60) m_nvicIpr[idx] = value;
        }
        // SCB registers
        else if (addr == 0xE000ED04) { // ICSR
            m_scbIcsr = value;
        }
        else if (addr == 0xE000ED08) { // VTOR
            m_scbVtor = value;
        }
        else if (addr == 0xE000ED0C) { // AIRCR
            // Only accept writes with VECTKEY (0xFA050000)
            if ((value & 0xFFFF0000) == 0xFA050000) {
                if (value & (1 << 2)) { // SYSRESETREQ
                    qCDebug(emulatorLog) << "AIRCR: SYSRESETREQ requested";
                }
            }
        }
        else if (addr == 0xE000ED10) { // SCR
            m_scbScr = value;
        }
        else if (addr == 0xE000ED18) { // SHPR1
            m_scbShpr1 = value;
        }
        else if (addr == 0xE000ED1C) { // SHPR2
            m_scbShpr2 = value;
        }
        else if (addr == 0xE000ED20) { // SHPR3
            m_scbShpr3 = value;
        }

        return true;
    }

    // SIO (Single-cycle I/O) at 0xD0000000 - GPIO, hardware divider, CPU control
    bool handleSioRead(uint32_t addr, uint8_t* data, size_t size) {
        uint32_t offset = addr - 0xD0000000;
        uint32_t value = 0;

        // SIO register map:
        // 0x000: GPIO_IN
        // 0x004: GPIO_OUT
        // 0x008: GPIO_OE
        // 0x00C: GPIO_HI
        // 0x010: GPIO_CLR
        // 0x014: GPIO_XOR
        // 0x018: GPIO_IN_SYNC
        // 0x01C: GPIO_IN_SAMPLE
        // 0x020-0x03C: GPIO_HI0-GPIO_HI14 (bit-set for OUT)
        // 0x040-0x05C: GPIO_CLR0-GPIO_CLR14 (bit-clear for OUT)
        // 0x060: SW_DIVIDEND (dividend for software div)
        // 0x064: SW_DIVISOR (divisor for software div)
        // 0x070: SW_QUOTIENT (quotient result)
        // 0x074: SW_REMAINDER (remainder result)
        // 0x078: UDIVIDEND (hardware divider dividend)
        // 0x07C: UDIVISOR (hardware divider divisor)
        // 0x080: UQUOTIENT (hardware divider quotient)
        // 0x084: UREMAINDER (hardware divider remainder)
        // 0x088: INTR0 (interrupt status)
        // 0x08C: INTR1
        // 0x090: INTE0 (interrupt enable)
        // 0x094: INTE1
        // 0x098: INTF0 (interrupt force)
        // 0x09C: INTF1
        // 0x0A0: CPU_ID

        if (gpioPeripheral) {
            // Delegate all SIO GPIO register reads to the GPIO peripheral
            uint32_t gpioValue = 0;
            if (gpioPeripheral->readRegister(addr, gpioValue)) {
                value = gpioValue;
            }
        }

        // SIO hardware divider registers:
        if (offset == 0x60) {
            value = sioSwDividend;
        } else if (offset == 0x64) {
            value = sioSwDivisor;
        } else if (offset == 0x70) {
            value = sioSwQuotient;
        } else if (offset == 0x74) {
            value = sioSwRemainder;
        } else if (offset == 0x78) {
            // UDIVIDEND read: return stored dividend with bit 2 always set
            // to indicate hardware divider is present on RP2040.
            value = sioDividend;
        } else if (offset == 0x7C) {
            value = sioDivisor;
        } else if (offset == 0x80) {
            value = sioQuotient;
        } else if (offset == 0x84) {
            value = sioRemainder;
        } else if (offset == 0xA0) {
            // CPU_ID: 0 for core 0, 1 for core 1
            value = 0;
        }

        if (size >= 4) {
            *reinterpret_cast<uint32_t*>(data) = value;
        } else if (size >= 2) {
            *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
        } else {
            *data = value & 0xFF;
        }
        return true;
    }

    bool handleSioWrite(uint32_t addr, const uint8_t* data, size_t size) {
        uint32_t offset = addr - 0xD0000000;
        uint32_t value = 0;
        if (size >= 4) {
            value = *reinterpret_cast<const uint32_t*>(data);
        } else if (size >= 2) {
            value = *reinterpret_cast<const uint16_t*>(data);
        } else {
            value = *data;
        }

        // SIO register map for writes:
        // 0x004: GPIO_OUT (write sets output)
        // 0x00C: GPIO_HI (bit-set alias for GPIO_OUT)
        // 0x010: GPIO_CLR (bit-clear alias for GPIO_OUT)
        // 0x014: GPIO_XOR (bit-xor alias for GPIO_OUT)
        // 0x020-0x03C: GPIO_HI0-GPIO_HI14 (per-bit set)
        // 0x040-0x05C: GPIO_CLR0-GPIO_CLR14 (per-bit clear)
        // 0x060: SW_DIVIDEND
        // 0x064: SW_DIVISOR (triggers division)
        // 0x078: UDIVIDEND (sets busy flag)
        // 0x07C: UDIVISOR (triggers division)
        // 0x090: INTE0 (interrupt enable)
        // 0x094: INTE1
        // 0x098: INTF0 (interrupt force)
        // 0x09C: INTF1

        if (gpioPeripheral) {
            // Delegate all SIO GPIO register writes to the GPIO peripheral
            // The GPIO peripheral handles: GPIO_OUT, GPIO_HI, GPIO_CLR, GPIO_XOR,
            // GPIO_OE_SET, GPIO_OE_CLR, GPIO_HI_SET, GPIO_HI_CLR, GPIO_HI0-14, GPIO_CLR0-14
            gpioPeripheral->writeRegister(addr, value);
        }

        // SIO hardware divider registers:
        if (offset == 0x60) {
            // Writing dividend for software division
            sioSwDividend = value;
            return true;
        }
        if (offset == 0x64) {
            // Writing divisor for software division - triggers division
            sioSwDivisor = (value == 0) ? 1 : value; // Avoid divide by zero
            sioSwQuotient = sioSwDividend / sioSwDivisor;
            sioSwRemainder = sioSwDividend % sioSwDivisor;
            return true;
        }
        if (offset == 0x78) {
            // Writing UDIVIDEND sets busy flag (bit 1)
            sioDividend = value | 0x2; // Set bit 1 (busy)
            return true;
        }
        if (offset == 0x7C) {
            // Writing UDIVISOR triggers division
            sioDivisor = (value == 0) ? 1 : value; // Avoid divide by zero
            sioQuotient = sioDividend / sioDivisor;
            sioRemainder = sioDividend % sioDivisor;
            // Clear busy flag (bit 1) when division complete
            sioDividend &= ~0x2u;
            return true;
        }

        // Interrupt registers - accept but ignore for now
        if (offset == 0x090 || offset == 0x094 || offset == 0x098 || offset == 0x09C) {
            return true;
        }

        return true;
    }

    // IO_BANK0 at 0x40014000 - GPIO function select
    // Delegate to gpioPeripheral which has correct register mapping
    bool handleIoBank0Read(uint32_t addr, uint8_t* data, size_t size) {
        emuTrace() << "DEBUG handleIoBank0Read: addr=0x" << std::hex << addr << std::dec << std::endl;
        emuTrace().flush();
        if (gpioPeripheral) {
            uint32_t value = 0;
            if (gpioPeripheral->readRegister(addr, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                emuTrace() << "DEBUG handleIoBank0Read: value=0x" << std::hex << value << std::dec << std::endl;
                emuTrace().flush();
                return true;
            }
        }
        emuTrace() << "DEBUG handleIoBank0Read: FAILED" << std::endl;
        emuTrace().flush();
        return false;
    }

    bool handleIoBank0Write(uint32_t addr, const uint8_t* data, size_t size) {
        emuTrace() << "DEBUG handleIoBank0Write: addr=0x" << std::hex << addr << std::dec << std::endl;
        emuTrace().flush();
        if (gpioPeripheral) {
            uint32_t value = 0;
            if (size >= 4) {
                value = *reinterpret_cast<const uint32_t*>(data);
            } else if (size >= 2) {
                value = *reinterpret_cast<const uint16_t*>(data);
            } else {
                value = *data;
            }
            emuTrace() << "DEBUG handleIoBank0Write: value=0x" << std::hex << value << std::dec << std::endl;
            emuTrace().flush();
            return gpioPeripheral->writeRegister(addr, value);
        }
        emuTrace() << "DEBUG handleIoBank0Write: FAILED" << std::endl;
        emuTrace().flush();
        return false;
    }

    // PADS_BANK0 at 0x40028000 - Pad control
    // Delegate to gpioPeripheral which has correct register mapping
    bool handlePadsBank0Read(uint32_t addr, uint8_t* data, size_t size) {
        if (gpioPeripheral) {
            uint32_t value = 0;
            if (gpioPeripheral->readRegister(addr, value)) {
                if (size >= 4) {
                    *reinterpret_cast<uint32_t*>(data) = value;
                } else if (size >= 2) {
                    *reinterpret_cast<uint16_t*>(data) = value & 0xFFFF;
                } else {
                    *data = value & 0xFF;
                }
                return true;
            }
        }
        return false;
    }

    bool handlePadsBank0Write(uint32_t addr, const uint8_t* data, size_t size) {
        if (gpioPeripheral) {
            uint32_t value = 0;
            if (size >= 4) {
                value = *reinterpret_cast<const uint32_t*>(data);
            } else if (size >= 2) {
                value = *reinterpret_cast<const uint16_t*>(data);
            } else {
                value = *data;
            }
            return gpioPeripheral->writeRegister(addr, value);
        }
        return false;
    }

    // SPI handlers
    bool handleSpiRead(uint32_t addr, uint8_t* data, size_t size) {
        if (!spiPeripheral) return false;
        uint32_t value = 0;
        bool result = false;
        if (addr >= 0x4003C000 && addr < 0x4003D000) {
            result = spiPeripheral->readRegister(addr - 0x4003C000, value);
        } else if (addr >= 0x40040000 && addr < 0x40041000) {
            result = spiPeripheral->readRegister(addr - 0x40040000, value);
        }
        if (result && size >= 4) {
            *reinterpret_cast<uint32_t*>(data) = value;
        }
        return result;
    }

    bool handleSpiWrite(uint32_t addr, const uint8_t* data, size_t size) {
        if (!spiPeripheral) return false;
        uint32_t value = 0;
        if (size >= 4) {
            value = *reinterpret_cast<const uint32_t*>(data);
        } else if (size >= 2) {
            value = *reinterpret_cast<const uint16_t*>(data);
        } else {
            value = *data;
        }
        if (addr >= 0x4003C000 && addr < 0x4003D000) {
            return spiPeripheral->writeRegister(addr - 0x4003C000, value);
        } else if (addr >= 0x40040000 && addr < 0x40041000) {
            return spiPeripheral->writeRegister(addr - 0x40040000, value);
        }
        return false;
    }

    // ADC handlers
    bool handleAdcRead(uint32_t addr, uint8_t* data, size_t size) {
        if (!adcPeripheral) return false;
        uint32_t value = 0;
        bool result = adcPeripheral->readRegister(addr - 0x4004C000, value);
        if (result && size >= 4) {
            *reinterpret_cast<uint32_t*>(data) = value;
        }
        return result;
    }

    bool handleAdcWrite(uint32_t addr, const uint8_t* data, size_t size) {
        if (!adcPeripheral) return false;
        uint32_t value = 0;
        if (size >= 4) {
            value = *reinterpret_cast<const uint32_t*>(data);
        } else if (size >= 2) {
            value = *reinterpret_cast<const uint16_t*>(data);
        } else {
            value = *data;
        }
        return adcPeripheral->writeRegister(addr - 0x4004C000, value);
    }

    // PWM handlers
    bool handlePwmRead(uint32_t addr, uint8_t* data, size_t size) {
        if (!pwmPeripheral) return false;
        uint32_t value = 0;
        bool result = pwmPeripheral->readRegister(addr - 0x40050000, value);
        if (result && size >= 4) {
            *reinterpret_cast<uint32_t*>(data) = value;
        }
        return result;
    }

    bool handlePwmWrite(uint32_t addr, const uint8_t* data, size_t size) {
        if (!pwmPeripheral) return false;
        uint32_t value = 0;
        if (size >= 4) {
            value = *reinterpret_cast<const uint32_t*>(data);
        } else if (size >= 2) {
            value = *reinterpret_cast<const uint16_t*>(data);
        } else {
            value = *data;
        }
        return pwmPeripheral->writeRegister(addr - 0x40050000, value);
    }

    // DMA handlers
    bool handleDmaRead(uint32_t addr, uint8_t* data, size_t size) {
        if (!dmaPeripheral) return false;
        uint32_t value = 0;
        bool result = dmaPeripheral->readRegister(addr - 0x50000000, value);
        if (result && size >= 4) {
            *reinterpret_cast<uint32_t*>(data) = value;
        }
        return result;
    }

    bool handleDmaWrite(uint32_t addr, const uint8_t* data, size_t size) {
        if (!dmaPeripheral) return false;
        uint32_t value = 0;
        if (size >= 4) {
            value = *reinterpret_cast<const uint32_t*>(data);
        } else if (size >= 2) {
            value = *reinterpret_cast<const uint16_t*>(data);
        } else {
            value = *data;
        }
        return dmaPeripheral->writeRegister(addr - 0x50000000, value);
    }

    void logUnimplementedRead(uint32_t addr) {
        if (loggedUnimplementedReads.insert(addr).second) {
            qCDebug(emulatorLog) << "Unimplemented peripheral READ: addr=0x" << QString::number(addr, 16)
                                   << " (first access, logging once)";
        }
    }

    void logUnimplementedWrite(uint32_t addr) {
        if (loggedUnimplementedWrites.insert(addr).second) {
            qCDebug(emulatorLog) << "Unimplemented peripheral WRITE: addr=0x" << QString::number(addr, 16)
                                   << " (first access, logging once)";
        }
    }
};

Emulator::Emulator(QObject* parent)
    : QObject(parent), m_impl(std::make_unique<Impl>()) {
}

Emulator::~Emulator() = default;

bool Emulator::loadFirmware(const QString& elfPath) {
    if (!QFileInfo::exists(elfPath)) {
        m_impl->lastError = QString("Firmware file not found: %1").arg(elfPath);
        LOG_ERROR_F("Load firmware failed: %s", qPrintable(m_impl->lastError));
        return false;
    }

    m_impl->firmwarePath = elfPath;
    m_impl->lastError.clear();

    // Load ELF into memory
    if (!m_impl->elfLoader->loadIntoMemory(elfPath.toStdString(), m_impl->memory.get())) {
        m_impl->lastError = QString("Failed to load ELF: %1").arg(m_impl->elfLoader->lastInfo().error.c_str());
        LOG_ERROR_F("ELF load failed: %s", qPrintable(m_impl->lastError));
        return false;
    }

    // Debug: dump flash at 0x10000000 and 0x10000100
    // {
    //     emuTrace() << "DEBUG: Flash at 0x10000000 after ELF load:" << std::endl;
    //     // Use direct region access to avoid callbacks
    //     for (uint32_t addr = 0x10000000; addr < 0x10000120; addr += 4) {
    //         uint32_t val = m_impl->memory->read32(addr);
    //         emuTrace() << "  0x" << std::hex << addr << ": 0x" << val << std::dec << std::endl;
    //     }
    // }

    // Get entry point from ELF loader
    ElfInfo elfInfo = m_impl->elfLoader->lastInfo();
    uint32_t entryPoint = elfInfo.entryPoint;
    if (elfInfo.isThumb) {
        entryPoint |= 1; // Ensure Thumb bit
    }

    // Reset CPU (loads vector table for SP from address 0/4 via flash alias)
    m_impl->cpu->reset();

    // For Pico SDK firmware, the ELF entry point is the boot2 entry point which jumps to bootrom.
    // We need to jump to the application reset handler instead.
    // Try the application vector table at 0x10000100 (VTOR) first, fall back to 0x10000000
    uint32_t appVectorTable = 0x10000100;
    uint32_t appSp = m_impl->memory->read32(appVectorTable);
    uint32_t appResetHandler = m_impl->memory->read32(appVectorTable + 4);

    emuTrace() << "DEBUG: appVectorTable=0x" << std::hex << appVectorTable
              << " appSp=0x" << appSp
              << " appResetHandler=0x" << appResetHandler << std::dec << std::endl;

    // If VTOR table is empty, try the original vector table at 0x10000000
    if (appSp == 0 && appResetHandler == 0) {
        appVectorTable = 0x10000000;
        appSp = m_impl->memory->read32(appVectorTable);
        appResetHandler = m_impl->memory->read32(appVectorTable + 4);
        emuTrace() << "DEBUG: Fallback to 0x10000000: appSp=0x" << std::hex << appSp
                  << " appResetHandler=0x" << appResetHandler << std::dec << std::endl;
    }

    // Debug: scan flash for non-zero vector table candidates
    if (appSp == 0 && appResetHandler == 0) {
        emuTrace() << "DEBUG: Scanning flash for vector table..." << std::endl;
        for (uint32_t addr = 0x10000000; addr < 0x10100000; addr += 4) {
            uint32_t sp = 0, rh = 0;
            m_impl->memory->read(addr, reinterpret_cast<uint8_t*>(&sp), 4);
            m_impl->memory->read(addr + 4, reinterpret_cast<uint8_t*>(&rh), 4);
            if (sp != 0 && rh != 0 && (sp & 0x3) == 0 && (rh & 0x3) == 0) {
                // Looks like a vector table: SP aligned to 4, RH aligned to 4
                // SP should be in RAM (0x20000000-0x20042000), RH in flash (0x10000000-0x10200000)
                if (sp >= 0x20000000 && sp < 0x20042000 && rh >= 0x10000000 && rh < 0x10200000) {
                    emuTrace() << "DEBUG: Found vector table at 0x" << std::hex << addr
                              << " SP=0x" << sp << " RH=0x" << rh << std::dec << std::endl;
                    appVectorTable = addr;
                    appSp = sp;
                    appResetHandler = rh;
                    break;
                }
            }
        }
    }

    // Also check ELF entry point as last resort
    if (appSp == 0 && appResetHandler == 0) {
        ElfInfo elfInfo2 = m_impl->elfLoader->lastInfo();
        emuTrace() << "DEBUG: ELF entryPoint=0x" << std::hex << elfInfo2.entryPoint
                  << " isThumb=" << elfInfo2.isThumb << std::dec << std::endl;
        // Use entry point as reset handler, with a reasonable SP
        appResetHandler = elfInfo2.entryPoint;
        if (elfInfo2.isThumb) {
            appResetHandler |= 1;
        }
        appSp = 0x20041000; // Top of RAM
        emuTrace() << "DEBUG: Using ELF entry point: resetPc=0x" << std::hex << appResetHandler
                  << " sp=0x" << appSp << std::dec << std::endl;
    }

    // Debug: dump loaded sections from ELF info
    {
        ElfInfo elfInfo3 = m_impl->elfLoader->lastInfo();
        emuTrace() << "DEBUG: ELF sections loaded:" << std::endl;
        for (const auto& section : elfInfo3.sections) {
            if (!section.data.empty()) {
                emuTrace() << "  " << section.name << ": VMA=0x" << std::hex << section.address
                          << " size=0x" << section.data.size() << " LMA=0x" << section.lma
                          << " flags=" << section.flags << std::dec << std::endl;
            }
        }
    }

    qCDebug(emulatorLog) << "App vector table at 0x" << QString::number(appVectorTable, 16)
        << " SP=0x" << QString::number(appSp, 16)
        << " ResetHandler=0x" << QString::number(appResetHandler, 16);

    // Override SP with application initial SP
    m_impl->cpu->setRegister(13, appSp);

    // Override PC with application reset handler (ensure Thumb bit)
    uint32_t resetPc = appResetHandler;
    if ((resetPc & 1) == 0) {
        resetPc |= 1;
    }
    emuTrace() << "DEBUG: Setting PC to 0x" << std::hex << resetPc << std::dec << std::endl;
    m_impl->cpu->setPc(resetPc);
    emuTrace() << "DEBUG: PC after setPc = 0x" << std::hex << m_impl->cpu->pc() << std::dec << std::endl;

    LOG_INFO_F("Firmware loaded: %s", qPrintable(elfPath));
    LOG_INFO_F("Vector table at 0x%08X SP=0x%08X reset=0x%08X",
               appVectorTable, appSp, appResetHandler);
    LOG_INFO_F("Initial SP: 0x%08X", m_impl->cpu->getRegisters().r[13]);

    return true;
}

void Emulator::start() {
    if (m_impl->state == State::Running) return;
    m_impl->state = State::Running;
    m_impl->lastError.clear();
    // Reset cycle counter so timer peripheral starts at 0 when firmware begins execution
    m_impl->cpu->resetCycleCount();
    LOG_INFO_F("Emulator started, PC=0x%08X", m_impl->cpu->pc());
    emit stateChanged(m_impl->state);
}

void Emulator::pause() {
    if (m_impl->state != State::Running) return;
    m_impl->state = State::Paused;
    LOG_INFO("Emulator paused");
    emit stateChanged(m_impl->state);
}

void Emulator::resume() {
    if (m_impl->state != State::Paused) return;
    m_impl->state = State::Running;
    LOG_INFO("Emulator resumed");
    emit stateChanged(m_impl->state);
}

void Emulator::stop() {
    m_impl->state = State::Stopped;
    LOG_INFO("Emulator stopped");
    emit stateChanged(m_impl->state);
}

void Emulator::reset() {
    m_impl->state = State::Stopped;
    m_impl->lastError.clear();
    if (m_impl->cpu) {
        m_impl->cpu->reset();
    }
    if (m_impl->mpu6050) {
        m_impl->mpu6050->reset();
    }
    if (m_impl->i2cPeripheral) {
        m_impl->i2cPeripheral->reset();
    }
    if (m_impl->clocksPeripheral) {
        m_impl->clocksPeripheral->reset();
    }
    if (m_impl->resetsPeripheral) {
        m_impl->resetsPeripheral->reset();
    }
    if (m_impl->gpioPeripheral) {
        m_impl->gpioPeripheral->reset();
    }
    if (m_impl->uartPeripheral) {
        m_impl->uartPeripheral->reset();
    }
    LOG_INFO("Emulator reset");
    emit stateChanged(m_impl->state);
}

void Emulator::step() {
    if (m_impl->state != State::Running) {
        m_impl->lastError = "Cannot step: emulator not running";
        return;
    }
    m_impl->cpu->step();
    m_impl->lastError.clear();
}

Cpu::RunResult Emulator::run(uint32_t maxCycles, std::chrono::milliseconds timeout) {
    if (m_impl->state != State::Running) {
        m_impl->lastError = "Cannot run: emulator not running";
        return Cpu::RunResult{false, 0, 0, m_impl->lastError.toStdString()};
    }
    Cpu::RunResult result = m_impl->cpu->run(maxCycles, timeout);
    m_impl->lastError.clear();
    if (!result.success) {
        m_impl->lastError = QString::fromStdString(result.error);
        // Don't set Error state for cycle limit exceeded - allow re-running
        if (result.error.find("Cycle limit exceeded") == std::string::npos) {
            m_impl->state = State::Error;
            emit stateChanged(m_impl->state);
            emit errorOccurred(m_impl->lastError);
        }
    }
    return result;
}

Emulator::State Emulator::state() const {
    return m_impl->state;
}

QString Emulator::lastError() const {
    return m_impl->lastError;
}

Emulator::Registers Emulator::registers() const {
    if (m_impl->cpu) {
        return m_impl->cpu->getRegisters();
    }
    return Registers();
}

const ElfInfo& Emulator::elfInfo() const {
    return m_impl->elfLoader->lastInfo();
}

void Emulator::setWriteWatchpoint(uint32_t address, std::function<bool(uint32_t, uint32_t, uint32_t)> callback) {
    if (m_impl->cpu) {
        m_impl->cpu->setWriteWatchCallback([address, callback](uint32_t addr, uint32_t value, uint32_t size) -> bool {
            emuTrace() << "WATCHPOINT CHECK: addr=0x" << std::hex << addr << " target=0x" << address << " value=0x" << value << " size=" << size << std::dec << std::endl;
            emuTrace().flush();
            bool match = (addr == address);
            emuTrace() << "  COMPARISON: match=" << (match ? "true" : "false") << std::endl;
            emuTrace().flush();
            if (match) {
                emuTrace() << "  CALLING CALLBACK" << std::endl;
                emuTrace().flush();
                return callback(addr, value, size);
            }
            return false;
        });
    }
}

void Emulator::setPcCallback(std::function<bool(uint32_t, const Emulator::Registers&)> callback) {
    if (m_impl->cpu) {
        auto* cpuPtr = m_impl->cpu.get();
        cpuPtr->setPcCallback([callback, cpuPtr](uint32_t pc, Cpu::Registers& regs) -> bool {
            Emulator::Registers emuRegs;
            for (int i = 0; i < 16; ++i) emuRegs.r[i] = regs.r[i];
            bool handled = callback(pc, emuRegs);
            if (handled) {
                cpuPtr->stop();
            }
            return handled;
        });
    }
}

bool Emulator::readMemory(uint32_t address, uint8_t* data, size_t size) const {
    if (m_impl->memory) {
        return m_impl->memory->read(address, data, size);
    }
    return false;
}

bool Emulator::writeMemory(uint32_t address, const uint8_t* data, size_t size) {
    if (m_impl->memory) {
        return m_impl->memory->write(address, data, size);
    }
    return false;
}

picolab::Gpio* Emulator::gpio() const {
    return m_impl->gpioPeripheral.get();
}

picolab::Timer* Emulator::timer() const {
    return m_impl->timerPeripheral.get();
}

picolab::UartPeripheral* Emulator::uart() const {
    return m_impl->uartPeripheral.get();
}

picolab::Spi* Emulator::spi() const {
    return m_impl->spiPeripheral.get();
}

picolab::I2CPeripheral* Emulator::i2c() const {
    return m_impl->i2cPeripheral.get();
}

picolab::I2CPeripheral* Emulator::i2c1() const {
    return m_impl->i2c1Peripheral.get();
}

picolab::Adc* Emulator::adc() const {
    return m_impl->adcPeripheral.get();
}

void Emulator::dumpCpuTrace() const {
    if (m_impl->cpu) {
        m_impl->cpu->dumpTrace();
    }
}

picolab::Pwm* Emulator::pwm() const {
    return m_impl->pwmPeripheral.get();
}

MPU6050Device* Emulator::mpu6050() const {
    return m_impl->mpu6050.get();
}

I2CBus* Emulator::i2cBus() const {
    return m_impl->i2cBus.get();
}

ClocksPeripheral* Emulator::clocks() const {
    return m_impl->clocksPeripheral.get();
}

ResetsPeripheral* Emulator::resets() const {
    return m_impl->resetsPeripheral.get();
}

picolab::Dma* Emulator::dma() const {
    return m_impl->dmaPeripheral.get();
}

picolab::Cpu* Emulator::cpu() const {
    return m_impl->cpu.get();
}

picolab::Memory* Emulator::memory() const {
    return m_impl->memory.get();
}

uint32_t Emulator::symbolAddress(const QString& name) const {
    return m_impl->elfLoader->lastInfo().getSymbolAddress(name.toStdString());
}

picolab::RspServer* Emulator::rspServer() const {
    return m_impl->rspServer.get();
}

void Emulator::startRspServer(quint16 port) {
    if (!m_impl->rspServer) {
        m_impl->rspServer = std::make_unique<RspServer>(this);
    }
    if (m_impl->rspServer->start(port)) {
        LOG_INFO_F("RSP server started on port %d", port);
    } else {
        LOG_ERROR("Failed to start RSP server");
    }
}

void Emulator::stopRspServer() {
    if (m_impl->rspServer) {
        m_impl->rspServer->stop();
        LOG_INFO("RSP server stopped");
    }
}

bool Emulator::isRspServerRunning() const {
    return m_impl->rspServer && m_impl->rspServer->isListening();
}

} // namespace picolab