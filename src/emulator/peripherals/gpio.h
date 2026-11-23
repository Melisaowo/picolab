#pragma once

#include <QObject>
#include <cstdint>
#include <array>

namespace picolab {

class Gpio : public QObject {
    Q_OBJECT

public:
    static constexpr int NUM_PINS = 30;

    enum class Function {
        GPIO_IN = 0,
        GPIO_OUT = 1,
        SPI = 2,
        UART = 3,
        I2C = 4,
        PWM = 5,
        SIO = 6,
        PIO0 = 7,
        PIO1 = 8,
        CLOCK = 9,
        USB = 10,
        NULL_FUNC = 15
    };

    enum class Pull {
        NONE = 0,
        UP = 1,
        DOWN = 2
    };

    struct PinState {
        Function function = Function::GPIO_IN;
        bool outputValue = false;
        bool inputValue = false;
        Pull pull = Pull::NONE;
        bool inputEnabled = false;
        bool outputEnabled = false;
        bool irqEnabled = false;
        uint32_t irqFlags = 0;
        // PADS_BANK0
        uint8_t drive = 1;        // 0-3: 2/4/8/12mA
        bool schmitt = false;
        bool slewFast = false;
    };

    explicit Gpio(QObject* parent = nullptr);
    ~Gpio() override;

    void reset();

    // Pin control (high-level API)
    void setFunction(int pin, Function func);
    Function function(int pin) const;

    void setDir(int pin, bool isOutput);
    void setPull(int pin, Pull pull);
    void setInputEnabled(int pin, bool enabled);
    void setOutputEnabled(int pin, bool enabled);

    // Read/write (high-level API)
    void write(int pin, bool value);
    bool read(int pin) const;

    // Bulk operations
    void writeMasked(uint32_t mask, uint32_t values);
    uint32_t readMasked(uint32_t mask) const;

    // Interrupts
    void setIrqEnabled(int pin, bool enabled, uint32_t flags);
    uint32_t irqStatus() const;
    void clearIrq(uint32_t mask);

    // State access
    const PinState& pinState(int pin) const;
    const std::array<PinState, NUM_PINS>& allPins() const;

    // Memory-mapped register interface (for emulator)
    // Returns false if offset not handled
    bool readRegister(uint32_t offset, uint32_t& value);
    bool writeRegister(uint32_t offset, uint32_t value);

    // SIO base address
    static constexpr uint32_t SIO_BASE = 0xD0000000;
    // IO_BANK0 base address
    static constexpr uint32_t IO_BANK0_BASE = 0x40014000;
    // PADS_BANK0 base address
    static constexpr uint32_t PADS_BANK0_BASE = 0x40028000;

signals:
    void pinChanged(int pin, bool value);
    void irqTriggered(int pin, uint32_t flags);

private:
    std::array<PinState, NUM_PINS> m_pins;
    uint32_t m_out = 0;
    uint32_t m_oe = 0;
    uint32_t m_irqEnabled = 0;
    uint32_t m_irqFlags = 0;
    // SIO registers
    uint32_t m_sioCpuid = 0;  // Core 0 by default
    uint32_t m_sioGpioIn = 0;
    uint32_t m_sioGpioOut = 0;
    uint32_t m_sioGpioDir = 0;
    // Hardware divider
    uint32_t m_sioDividend = 0x6;
    uint32_t m_sioDivisor = 1;
    uint32_t m_sioQuotient = 0;
    uint32_t m_sioRemainder = 0;
    // Software division routine
    uint32_t m_sioSwDividend = 0;
    uint32_t m_sioSwDivisor = 1;
    uint32_t m_sioSwQuotient = 0;
    uint32_t m_sioSwRemainder = 0;

    void updateSioGpioIn();
    void updateSioGpioOut();
    void updateSioGpioDir();
};

} // namespace picolab