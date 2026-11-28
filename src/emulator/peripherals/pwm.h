#pragma once

#include <QObject>
#include <cstdint>
#include <array>

namespace picolab {

class Pwm : public QObject {
    Q_OBJECT

public:
    static constexpr uint32_t PWM_BASE = 0x40050000;
    static constexpr int NUM_SLICES = 8;
    static constexpr int CHANNELS_PER_SLICE = 2;  // A and B

    explicit Pwm(QObject* parent = nullptr);
    ~Pwm() override;

    void reset();

    // Slice configuration
    void setSliceConfig(int slice, uint32_t config);
    void setSliceTop(int slice, uint16_t top);
    uint16_t sliceTop(int slice) const;
    void setSliceDiv(int slice, uint16_t div);
    void setChannelLevel(int slice, int channel, uint16_t level);
    void setSliceEnabled(int slice, bool enabled);

    // Status
    uint16_t sliceCounter(int slice) const;
    uint16_t channelLevel(int slice, int channel) const;
    bool sliceEnabled(int slice) const;

    // Interrupts
    uint32_t irqStatus() const;
    void clearIrq(uint32_t mask);
    void setIrqEnabled(uint32_t mask, bool enabled);

    // Register interface (memory-mapped)
    bool writeRegister(uint32_t offset, uint32_t value);
    bool readRegister(uint32_t offset, uint32_t& value);

    // RP2040 PWM register offsets
    static constexpr uint32_t PWM_CH0_CSR = 0x00;
    static constexpr uint32_t PWM_CH0_DIV = 0x04;
    static constexpr uint32_t PWM_CH0_CTR = 0x08;
    static constexpr uint32_t PWM_CH0_CC = 0x0C;
    static constexpr uint32_t PWM_CH0_TOP = 0x10;

    // Each slice is 0x14 bytes apart
    static constexpr uint32_t PWM_SLICE_STRIDE = 0x14;

    // Global registers (per hardware)
    static constexpr uint32_t PWM_EN = 0xA0;
    static constexpr uint32_t PWM_INTR = 0xA4;
    static constexpr uint32_t PWM_INTE = 0xA8;
    static constexpr uint32_t PWM_INTF = 0xAC;
    static constexpr uint32_t PWM_INTS = 0xB0;

    // CSR bits
    static constexpr uint32_t CSR_EN = (1 << 0);           // Enable
    static constexpr uint32_t CSR_PH_CORRECT = (1 << 1);   // Phase correct
    static constexpr uint32_t CSR_DIVMODE_MASK = 0x3 << 2; // Divider mode
    static constexpr uint32_t CSR_A_INV = (1 << 4);        // A output invert
    static constexpr uint32_t CSR_B_INV = (1 << 5);        // B output invert
    static constexpr uint32_t CSR_A_LEVEL = (1 << 6);      // A output level
    static constexpr uint32_t CSR_B_LEVEL = (1 << 7);      // B output level

    // Divider mode values
    static constexpr uint32_t DIVMODE_FREE = 0;       // Free running
    static constexpr uint32_t DIVMODE_LEVEL = 1;      // Rising edge of level
    static constexpr uint32_t DIVMODE_RISE = 2;       // Rising edge of B
    static constexpr uint32_t DIVMODE_FALL = 3;       // Falling edge of B

    // Interrupt bits (one per slice)
    static constexpr uint32_t IRQ_WRAP0 = (1 << 0);
    static constexpr uint32_t IRQ_WRAP1 = (1 << 1);
    static constexpr uint32_t IRQ_WRAP2 = (1 << 2);
    static constexpr uint32_t IRQ_WRAP3 = (1 << 3);
    static constexpr uint32_t IRQ_WRAP4 = (1 << 4);
    static constexpr uint32_t IRQ_WRAP5 = (1 << 5);
    static constexpr uint32_t IRQ_WRAP6 = (1 << 6);
    static constexpr uint32_t IRQ_WRAP7 = (1 << 7);

signals:
    void sliceWrapped(int slice);
    void levelChanged(int slice, int channel, uint16_t level);
    void irqTriggered(uint32_t status);

private:
    struct SliceState {
        uint32_t csr = 0;
        uint32_t div = 0x100;  // Integer part in upper 8 bits, fractional in lower 8
        uint32_t ctr = 0;
        uint32_t cc = 0;       // Channel compare (A in low 16, B in high 16)
        uint32_t top = 0xFFFF; // Wrap value

        bool aInv = false, bInv = false;
        uint32_t divMode = DIVMODE_FREE;

        uint32_t phaseAccumulator = 0;  // For fractional divider simulation
    };

    std::array<SliceState, NUM_SLICES> m_slices;
    uint32_t m_en = 0;
    uint32_t m_ints = 0;
    uint32_t m_inte = 0;
    uint32_t m_intf = 0;
};

} // namespace picolab