#pragma once

#include <QObject>
#include <cstdint>
#include <array>

namespace picolab {

class Adc : public QObject {
    Q_OBJECT

public:
    static constexpr uint32_t ADC_BASE = 0x4004C000;
    static constexpr int NUM_CHANNELS = 5;  // 4 external + 1 temperature sensor

    enum class Channel {
        GPIO26 = 0,
        GPIO27 = 1,
        GPIO28 = 2,
        GPIO29 = 3,
        TEMP_SENSOR = 4
    };

    struct ChannelConfig {
        bool enabled = false;
        uint32_t sampleRate = 0;  // 0 = free-running
        uint16_t value = 0;       // Last sampled value (12-bit)
    };

    explicit Adc(QObject* parent = nullptr);
    ~Adc() override;

    void reset();

    // Channel control
    void enableChannel(int channel, bool enabled);
    void setChannelValue(int channel, uint16_t value);
    uint16_t channelValue(int channel) const;

    // Temperature sensor
    void setTemperature(float celsius);
    float temperature() const;

    // FIFO
    uint32_t fifoLevel() const;
    uint16_t readFifo();
    bool fifoEmpty() const;
    bool fifoFull() const;

    // Interrupts
    uint32_t irqStatus() const;
    void clearIrq(uint32_t mask);
    void setIrqEnabled(uint32_t mask, bool enabled);

    // Register interface (memory-mapped)
    bool writeRegister(uint32_t offset, uint32_t value);
    bool readRegister(uint32_t offset, uint32_t& value);

    // RP2040 ADC register offsets
    static constexpr uint32_t ADC_CS = 0x00;       // Control and Status
    static constexpr uint32_t ADC_RESULT = 0x04;   // Result Register
    static constexpr uint32_t ADC_FCS = 0x08;      // FIFO Control and Status
    static constexpr uint32_t ADC_FIFO = 0x0C;     // FIFO Data
    static constexpr uint32_t ADC_DIV = 0x10;      // Clock Divider
    static constexpr uint32_t ADC_INTR = 0x14;     // Raw Interrupts
    static constexpr uint32_t ADC_INTE = 0x18;     // Interrupt Enable
    static constexpr uint32_t ADC_INTF = 0x1C;     // Interrupt Force
    static constexpr uint32_t ADC_INTS = 0x20;     // Interrupt Status (masked & forced)

    // CS register bits (matching RP2040 hardware / Pico SDK hardware structs)
    static constexpr uint32_t CS_EN = (1 << 0);           // Enable
    static constexpr uint32_t CS_TS_EN = (1 << 1);        // Temperature sensor enable
    static constexpr uint32_t CS_START_ONCE = (1 << 2);   // Start single conversion
    static constexpr uint32_t CS_START_MANY = (1 << 3);   // Start continuous conversion
    static constexpr uint32_t CS_READY = (1 << 8);        // Result ready
    static constexpr uint32_t CS_ERR = (1 << 9);          // Error flag
    static constexpr uint32_t CS_ERR_STICKY = (1 << 10);  // Sticky error
    static constexpr uint32_t CS_AINSEL_MASK = 0x7 << 12; // Input select (bits 12-14)
    static constexpr uint32_t CS_RROBIN_MASK = 0x1F << 16; // Round-robin sampling (bits 16-20)

    // FCS register bits (matching RP2040 hardware / Pico SDK hardware structs)
    static constexpr uint32_t FCS_EN = (1 << 0);           // FIFO enable
    static constexpr uint32_t FCS_DREQ_EN = (1 << 1);      // DREQ enable
    static constexpr uint32_t FCS_ERR = (1 << 2);          // Conversion error in FIFO
    static constexpr uint32_t FCS_SHIFT = (1 << 3);        // FIFO results right-shifted
    static constexpr uint32_t FCS_EMPTY = (1 << 8);        // FIFO empty
    static constexpr uint32_t FCS_FULL = (1 << 9);         // FIFO full
    static constexpr uint32_t FCS_UNDER = (1 << 10);       // FIFO underflow
    static constexpr uint32_t FCS_OVER = (1 << 11);        // FIFO overflow
    static constexpr uint32_t FCS_LEVEL_MASK = 0xF << 16;  // Current level (bits 16-19)
    static constexpr uint32_t FCS_THRESH_MASK = 0xF << 24; // Threshold (bits 24-27)

    // INTS/INTE/INTF bits
    static constexpr uint32_t IRQ_FIFO = (1 << 0);         // FIFO threshold reached
    static constexpr uint32_t IRQ_FIFO_OVER = (1 << 1);    // FIFO overflow
    static constexpr uint32_t IRQ_FIFO_UNDER = (1 << 2);   // FIFO underflow

signals:
    void conversionComplete(int channel, uint16_t value);
    void fifoThresholdReached();
    void irqTriggered(uint32_t status);

private:
    struct InternalState {
        uint32_t cs = 0;
        uint32_t result = 0;
        uint32_t fcs = 0;
        uint32_t div = 0;
        uint32_t intr = 0;   // Raw interrupt status
        uint32_t ints = 0;   // Masked interrupt status (after INTE & INTF)
        uint32_t inte = 0;
        uint32_t intf = 0;

        std::array<ChannelConfig, NUM_CHANNELS> channels = {};
        float temperature = 25.0f;  // Default 25°C

        std::array<uint16_t, 8> fifo = {};  // 4-entry FIFO (actually 4 but we use 8 for safety)
        uint32_t fifoHead = 0, fifoTail = 0, fifoCount = 0;
        uint32_t sampleCounter = 0;
    };

    std::unique_ptr<InternalState> m_impl;
};

} // namespace picolab