#include "gpio.h"
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

Gpio::Gpio(QObject* parent)
    : QObject(parent) {
    reset();
}

Gpio::~Gpio() = default;

void Gpio::reset() {
    for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
        m_pins[i] = PinState{};
    }
    m_out = 0;
    m_oe = 0;
    m_irqEnabled = 0;
    m_irqFlags = 0;
    m_sioCpuid = 0;
    m_sioGpioIn = 0;
    m_sioGpioOut = 0;
    m_sioGpioDir = 0;
    m_sioDividend = 0x6;
    m_sioDivisor = 1;
    m_sioQuotient = 0;
    m_sioRemainder = 0;
    m_sioSwDividend = 0;
    m_sioSwDivisor = 1;
    m_sioSwQuotient = 0;
    m_sioSwRemainder = 0;
    updateSioGpioIn();
    updateSioGpioOut();
    updateSioGpioDir();
}

void Gpio::updateSioGpioIn() {
    m_sioGpioIn = 0;
    for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
        if (m_pins[i].inputValue) {
            m_sioGpioIn |= (1u << i);
        }
    }
}

void Gpio::updateSioGpioOut() {
    m_sioGpioOut = m_out;
}

void Gpio::updateSioGpioDir() {
    m_sioGpioDir = m_oe;
}

void Gpio::setFunction(int pin, Function func) {
    if (pin < 0 || pin >= NUM_PINS) return;
    m_pins[pin].function = func;
    qCDebug(emulatorLog) << "GPIO: Pin" << pin << "function=" << static_cast<int>(func);
}

Gpio::Function Gpio::function(int pin) const {
    if (pin < 0 || pin >= NUM_PINS) return Function::GPIO_IN;
    return m_pins[pin].function;
}

void Gpio::setDir(int pin, bool isOutput) {
    if (pin < 0 || pin >= NUM_PINS) return;
    if (isOutput) {
        m_oe |= (1u << pin);
        m_pins[pin].outputEnabled = true;
        m_pins[pin].inputEnabled = false;
    } else {
        m_oe &= ~(1u << pin);
        m_pins[pin].outputEnabled = false;
        m_pins[pin].inputEnabled = true;
    }
    updateSioGpioDir();
}

void Gpio::setPull(int pin, Pull pull) {
    if (pin < 0 || pin >= NUM_PINS) return;
    m_pins[pin].pull = pull;
}

void Gpio::setInputEnabled(int pin, bool enabled) {
    if (pin < 0 || pin >= NUM_PINS) return;
    m_pins[pin].inputEnabled = enabled;
    updateSioGpioIn();
}

void Gpio::setOutputEnabled(int pin, bool enabled) {
    if (pin < 0 || pin >= NUM_PINS) return;
    m_pins[pin].outputEnabled = enabled;
    if (enabled) m_oe |= (1u << pin);
    else m_oe &= ~(1u << pin);
    updateSioGpioDir();
}

void Gpio::write(int pin, bool value) {
    if (pin < 0 || pin >= NUM_PINS) return;
    if (value) m_out |= (1u << pin);
    else m_out &= ~(1u << pin);
    m_pins[pin].outputValue = value;
    // Loop-back: the level driving the pad is what its input path observes
    m_pins[pin].inputValue = value;
    updateSioGpioOut();
    updateSioGpioIn();
    emit pinChanged(pin, value);
}

bool Gpio::read(int pin) const {
    if (pin < 0 || pin >= NUM_PINS) return false;
    return m_pins[pin].inputValue;
}

void Gpio::writeMasked(uint32_t mask, uint32_t values) {
    m_out = (m_out & ~mask) | (values & mask);
    for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
        if (mask & (1u << i)) {
            m_pins[i].outputValue = values & (1u << i);
            m_pins[i].inputValue = values & (1u << i);
            emit pinChanged(i, values & (1u << i));
        }
    }
    updateSioGpioOut();
    updateSioGpioIn();
}

uint32_t Gpio::readMasked(uint32_t mask) const {
    uint32_t result = 0;
    for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
        if (mask & (1u << i)) {
            result |= (m_pins[i].inputValue ? (1u << i) : 0);
        }
    }
    return result;
}

void Gpio::setIrqEnabled(int pin, bool enabled, uint32_t flags) {
    if (pin < 0 || pin >= NUM_PINS) return;
    if (enabled) {
        m_irqEnabled |= (1u << pin);
        m_pins[pin].irqEnabled = true;
        m_pins[pin].irqFlags = flags;
    } else {
        m_irqEnabled &= ~(1u << pin);
        m_pins[pin].irqEnabled = false;
    }
}

uint32_t Gpio::irqStatus() const {
    return m_irqFlags;
}

void Gpio::clearIrq(uint32_t mask) {
    m_irqFlags &= ~mask;
}

const Gpio::PinState& Gpio::pinState(int pin) const {
    static PinState invalid;
    if (pin < 0 || pin >= NUM_PINS) return invalid;
    return m_pins[pin];
}

const std::array<Gpio::PinState, Gpio::NUM_PINS>& Gpio::allPins() const {
    return m_pins;
}

// SIO Register Offsets
static constexpr uint32_t SIO_CPUID       = 0x00;
static constexpr uint32_t SIO_GPIOIN      = 0x04;
static constexpr uint32_t SIO_GPIOOUT     = 0x08;
static constexpr uint32_t SIO_GPIOOUTSET  = 0x0C;
static constexpr uint32_t SIO_GPIOOUTCLR  = 0x10;
static constexpr uint32_t SIO_GPIOOUTXOR  = 0x14;
static constexpr uint32_t SIO_GPIODIR     = 0x18;
static constexpr uint32_t SIO_GPIODIRSET  = 0x1C;
static constexpr uint32_t SIO_GPIODIRCLR  = 0x20;
static constexpr uint32_t SIO_GPIODIRXOR  = 0x24;
// Hardware divider
static constexpr uint32_t SIO_SW_DIVIDEND = 0x60;
static constexpr uint32_t SIO_SW_DIVISOR  = 0x64;
static constexpr uint32_t SIO_SW_QUOTIENT = 0x70;
static constexpr uint32_t SIO_SW_REMAINDER = 0x74;
static constexpr uint32_t SIO_UDIVIDEND   = 0x78;
static constexpr uint32_t SIO_UDIVISOR    = 0x7C;
static constexpr uint32_t SIO_UQUOTIENT   = 0x80;
static constexpr uint32_t SIO_UREMAINDER  = 0x84;

// IO_BANK0 base address and register offsets
static constexpr uint32_t IO_BANK0_BASE   = 0x40014000;
static constexpr uint32_t IO_BANK0_SIZE   = 0x1000;

// IO_BANK0 pin control register offsets
// Each pin has ctrl at 0x04 + n*8, status at 0x08 + n*8
inline bool isIoBank0Ctrl(uint32_t offset) {
    if (offset < 0x04) return false;
    uint32_t o = offset - 0x04;
    return (o % 8) == 0 && (o / 8) < Gpio::NUM_PINS;
}
inline bool isIoBank0Status(uint32_t offset) {
    if (offset < 0x08) return false;
    uint32_t o = offset - 0x08;
    return (o % 8) == 0 && (o / 8) < Gpio::NUM_PINS;
}
inline int ioBank0PinFromOffset(uint32_t offset) {
    if (offset >= 0x04 && (offset - 0x04) % 8 == 0) return static_cast<int>((offset - 0x04) / 8);
    if (offset >= 0x08 && (offset - 0x08) % 8 == 0) return static_cast<int>((offset - 0x08) / 8);
    return -1;
}

bool Gpio::readRegister(uint32_t offset, uint32_t& value) {
    // IO_BANK0 registers at 0x40014000
    if (offset >= IO_BANK0_BASE && offset < IO_BANK0_BASE + IO_BANK0_SIZE) {
        uint32_t regOffset = offset - IO_BANK0_BASE;
        if (isIoBank0Ctrl(regOffset)) {
            int pin = ioBank0PinFromOffset(regOffset);
            // Return function select (FUNCSEL) - default to GPIO (0x1F = null/software)
            // For I2C pins, firmware will write the I2C function (0x03)
            value = static_cast<uint32_t>(m_pins[static_cast<size_t>(pin)].function) & 0x1F;
            return true;
        }
        if (isIoBank0Status(regOffset)) {
            // Status register - return 0 (no interrupts pending)
            value = 0;
            return true;
        }
    }
    // SIO registers at 0xD0000000
    switch (offset) {
        case SIO_CPUID:
            value = m_sioCpuid;
            return true;
        case SIO_GPIOIN:
            value = m_sioGpioIn;
            return true;
        case SIO_GPIOOUT:
            value = m_sioGpioOut;
            return true;
        case SIO_GPIODIR:
            value = m_sioGpioDir;
            return true;
        // Hardware divider registers
        case SIO_SW_DIVIDEND:
            value = m_sioSwDividend;
            return true;
        case SIO_SW_DIVISOR:
            value = m_sioSwDivisor;
            return true;
        case SIO_SW_QUOTIENT:
            value = m_sioSwQuotient;
            return true;
        case SIO_SW_REMAINDER:
            value = m_sioSwRemainder;
            return true;
        case SIO_UDIVIDEND:
            value = m_sioDividend;
            return true;
        case SIO_UDIVISOR:
            value = m_sioDivisor;
            return true;
        case SIO_UQUOTIENT:
            value = m_sioQuotient;
            return true;
        case SIO_UREMAINDER:
            value = m_sioRemainder;
            return true;
        default:
            // Not a register we handle
            return false;
    }
}

bool Gpio::writeRegister(uint32_t offset, uint32_t value) {
    // IO_BANK0 registers at 0x40014000
    if (offset >= IO_BANK0_BASE && offset < IO_BANK0_BASE + IO_BANK0_SIZE) {
        uint32_t regOffset = offset - IO_BANK0_BASE;
        if (isIoBank0Ctrl(regOffset)) {
            int pin = ioBank0PinFromOffset(regOffset);
            // Set function select (FUNCSEL bits 4:0)
            uint32_t funcsel = value & 0x1F;
            m_pins[static_cast<size_t>(pin)].function = static_cast<Function>(funcsel);
            qCDebug(emulatorLog) << "GPIO: Pin" << pin << "function set to" << funcsel;
            return true;
        }
        // Status register is read-only, ignore writes
        return true;
    }
    // SIO registers at 0xD0000000
    switch (offset) {
        case SIO_GPIOOUT:
            m_out = value & ((1u << NUM_PINS) - 1);
            m_sioGpioOut = m_out;
            // Update pin states
            for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
                m_pins[i].outputValue = (m_out >> i) & 1;
            }
            return true;
        case SIO_GPIOOUTSET:
            m_out |= (value & ((1u << NUM_PINS) - 1));
            m_sioGpioOut = m_out;
            for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
                m_pins[i].outputValue = (m_out >> i) & 1;
            }
            return true;
        case SIO_GPIOOUTCLR:
            m_out &= ~(value & ((1u << NUM_PINS) - 1));
            m_sioGpioOut = m_out;
            for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
                m_pins[i].outputValue = (m_out >> i) & 1;
            }
            return true;
        case SIO_GPIOOUTXOR:
            m_out ^= (value & ((1u << NUM_PINS) - 1));
            m_sioGpioOut = m_out;
            for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
                m_pins[i].outputValue = (m_out >> i) & 1;
            }
            return true;
        case SIO_GPIODIR:
            m_oe = value & ((1u << NUM_PINS) - 1);
            m_sioGpioDir = m_oe;
            for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
                m_pins[i].outputEnabled = (m_oe >> i) & 1;
                m_pins[i].inputEnabled = !((m_oe >> i) & 1);
            }
            return true;
        case SIO_GPIODIRSET:
            m_oe |= (value & ((1u << NUM_PINS) - 1));
            m_sioGpioDir = m_oe;
            for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
                m_pins[i].outputEnabled = (m_oe >> i) & 1;
                m_pins[i].inputEnabled = !((m_oe >> i) & 1);
            }
            return true;
        case SIO_GPIODIRCLR:
            m_oe &= ~(value & ((1u << NUM_PINS) - 1));
            m_sioGpioDir = m_oe;
            for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
                m_pins[i].outputEnabled = (m_oe >> i) & 1;
                m_pins[i].inputEnabled = !((m_oe >> i) & 1);
            }
            return true;
        case SIO_GPIODIRXOR:
            m_oe ^= (value & ((1u << NUM_PINS) - 1));
            m_sioGpioDir = m_oe;
            for (size_t i = 0; i < static_cast<size_t>(NUM_PINS); ++i) {
                m_pins[i].outputEnabled = (m_oe >> i) & 1;
                m_pins[i].inputEnabled = !((m_oe >> i) & 1);
            }
            return true;
        // Hardware divider
        case SIO_SW_DIVIDEND:
            m_sioSwDividend = value;
            return true;
        case SIO_SW_DIVISOR:
            m_sioSwDivisor = (value == 0) ? 1 : value;
            m_sioSwQuotient = m_sioSwDividend / m_sioSwDivisor;
            m_sioSwRemainder = m_sioSwDividend % m_sioSwDivisor;
            qCDebug(emulatorLog) << "SIO: SW division dividend=0x" << QString::number(m_sioSwDividend, 16)
                << " divisor=0x" << QString::number(m_sioSwDivisor, 16)
                << " quotient=0x" << QString::number(m_sioSwQuotient, 16)
                << " remainder=0x" << QString::number(m_sioSwRemainder, 16);
            return true;
        case SIO_UDIVIDEND:
            m_sioDividend = value | 0x2; // Set busy flag (bit 1)
            return true;
        case SIO_UDIVISOR:
            m_sioDivisor = (value == 0) ? 1 : value;
            m_sioQuotient = m_sioDividend / m_sioDivisor;
            m_sioRemainder = m_sioDividend % m_sioDivisor;
            m_sioDividend &= ~0x2u; // Clear busy flag
            qCDebug(emulatorLog) << "SIO: UDIV division dividend=0x" << QString::number(m_sioDividend | 0x2, 16)
                << " divisor=0x" << QString::number(m_sioDivisor, 16)
                << " quotient=0x" << QString::number(m_sioQuotient, 16)
                << " remainder=0x" << QString::number(m_sioRemainder, 16);
            return true;
        default:
            // Not a register we handle
            return false;
    }
}

} // namespace picolab