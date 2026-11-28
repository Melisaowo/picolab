#include "pwm.h"
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

Pwm::Pwm(QObject* parent)
    : QObject(parent) {
    reset();
}

Pwm::~Pwm() = default;

void Pwm::reset() {
    for (auto& s : m_slices) {
        s.csr = 0;
        s.div = 0x100;  // Divide by 1 (integer=1, fractional=0)
        s.ctr = 0;
        s.cc = 0;
        s.top = 0xFFFF;
        s.aInv = s.bInv = false;
        s.divMode = DIVMODE_FREE;
        s.phaseAccumulator = 0;
    }
    m_en = 0;
    m_ints = 0;
    m_inte = 0;
    m_intf = 0;
}

void Pwm::setSliceConfig(int slice, uint32_t config) {
    if (slice < 0 || slice >= NUM_SLICES) return;
    auto& s = m_slices[slice];
    s.csr = config;
    s.aInv = (config & CSR_A_INV) != 0;
    s.bInv = (config & CSR_B_INV) != 0;
    s.divMode = (config & CSR_DIVMODE_MASK) >> 2;
}

void Pwm::setSliceTop(int slice, uint16_t top) {
    if (slice < 0 || slice >= NUM_SLICES) return;
    m_slices[slice].top = top;
}

uint16_t Pwm::sliceTop(int slice) const {
    if (slice < 0 || slice >= NUM_SLICES) return 0;
    return static_cast<uint16_t>(m_slices[slice].top);
}

void Pwm::setSliceDiv(int slice, uint16_t div) {
    if (slice < 0 || slice >= NUM_SLICES) return;
    m_slices[slice].div = div;
}

void Pwm::setChannelLevel(int slice, int channel, uint16_t level) {
    if (slice < 0 || slice >= NUM_SLICES) return;
    if (channel < 0 || channel >= CHANNELS_PER_SLICE) return;
    auto& s = m_slices[slice];
    if (channel == 0) {
        s.cc = (s.cc & 0xFFFF0000) | level;
    } else {
        s.cc = (s.cc & 0x0000FFFF) | (static_cast<uint32_t>(level) << 16);
    }
}

void Pwm::setSliceEnabled(int slice, bool enabled) {
    if (slice < 0 || slice >= NUM_SLICES) return;
    if (enabled) {
        m_slices[slice].csr |= CSR_EN;
    } else {
        m_slices[slice].csr &= ~CSR_EN;
    }
}

uint16_t Pwm::sliceCounter(int slice) const {
    if (slice < 0 || slice >= NUM_SLICES) return 0;
    return static_cast<uint16_t>(m_slices[slice].ctr);
}

uint16_t Pwm::channelLevel(int slice, int channel) const {
    if (slice < 0 || slice >= NUM_SLICES) return 0;
    if (channel < 0 || channel >= CHANNELS_PER_SLICE) return 0;
    const auto& s = m_slices[slice];
    if (channel == 0) {
        return static_cast<uint16_t>(s.cc & 0xFFFF);
    } else {
        return static_cast<uint16_t>((s.cc >> 16) & 0xFFFF);
    }
}

bool Pwm::sliceEnabled(int slice) const {
    if (slice < 0 || slice >= NUM_SLICES) return false;
    return (m_slices[slice].csr & CSR_EN) != 0;
}

uint32_t Pwm::irqStatus() const {
    return m_ints & m_inte;
}

void Pwm::clearIrq(uint32_t mask) {
    m_ints &= ~mask;
}

void Pwm::setIrqEnabled(uint32_t mask, bool enabled) {
    if (enabled) {
        m_inte |= mask;
    } else {
        m_inte &= ~mask;
    }
}

bool Pwm::writeRegister(uint32_t offset, uint32_t value) {
    // Check if it's a slice register (slice 0 at 0x00-0x13, slice 1 at 0x14-0x27, etc.)
    // Each slice is 0x14 bytes, so slices are at 0x00, 0x14, 0x28, 0x3C, 0x50, 0x64, 0x78, 0x8C
    // Global registers start at 0xA0
    if (offset < PWM_EN) {
        int slice = offset / PWM_SLICE_STRIDE;
        uint32_t regOffset = offset % PWM_SLICE_STRIDE;

        if (slice >= 0 && slice < NUM_SLICES) {
            auto& s = m_slices[slice];

            switch (regOffset) {
                case PWM_CH0_CSR:
                    s.csr = value & 0xFF;
                    s.aInv = (value & CSR_A_INV) != 0;
                    s.bInv = (value & CSR_B_INV) != 0;
                    s.divMode = (value & CSR_DIVMODE_MASK) >> 2;
                    break;

                case PWM_CH0_DIV:
                    // Divider: 8-bit integer (bits 15:8), 8-bit fractional (bits 7:0)
                    s.div = value & 0xFFFF;
                    if ((s.div & 0xFF00) == 0) {
                        s.div |= 0x100;  // Minimum divide by 1
                    }
                    break;

                case PWM_CH0_CTR:
                    s.ctr = value & 0xFFFF;
                    break;

                case PWM_CH0_CC:
                    s.cc = value;
                    break;

                case PWM_CH0_TOP:
                    s.top = value & 0xFFFF;
                    if (s.top == 0) s.top = 1;  // Avoid divide by zero
                    break;

                default:
                    // qCWarning(emulatorLog) << "PWM write to unknown slice register: 0x" << QString::number(regOffset, 16);
                    return false;
            }
            return true;
        }
        return false;
    }

    // Global registers
    switch (offset) {
        case PWM_EN:
            m_en = value & 0xFF;
            // Update slice enables
            for (int i = 0; i < NUM_SLICES; ++i) {
                if (value & (1 << i)) {
                    m_slices[i].csr |= CSR_EN;
                } else {
                    m_slices[i].csr &= ~CSR_EN;
                }
            }
            break;

        case PWM_INTR:
            // INTR is write-1-to-clear (WC) per hardware
            m_ints &= ~(value & 0xFF);
            break;

        case PWM_INTE:
            m_inte = value & 0xFF;
            break;

        case PWM_INTF:
            m_intf = value & 0xFF;
            m_ints |= m_intf;  // Force interrupts
            break;

        default:
            // qCWarning(emulatorLog) << "PWM write to unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

bool Pwm::readRegister(uint32_t offset, uint32_t& value) {
    // Check if it's a slice register
    if (offset < PWM_EN) {
        int slice = offset / PWM_SLICE_STRIDE;
        uint32_t regOffset = offset % PWM_SLICE_STRIDE;

        if (slice >= 0 && slice < NUM_SLICES) {
            const auto& s = m_slices[slice];

            switch (regOffset) {
                case PWM_CH0_CSR:
                    value = s.csr;
                    break;

                case PWM_CH0_DIV:
                    value = s.div;
                    break;

                case PWM_CH0_CTR:
                    value = s.ctr;
                    break;

                case PWM_CH0_CC:
                    value = s.cc;
                    break;

                case PWM_CH0_TOP:
                    value = s.top;
                    break;

                default:
                    // qCWarning(emulatorLog) << "PWM read from unknown slice register: 0x" << QString::number(regOffset, 16);
                    return false;
            }
            return true;
        }
        return false;
    }

    // Global registers
    switch (offset) {
        case PWM_EN:
            value = m_en;
            break;

        case PWM_INTR:
            value = m_ints;  // INTR is same as INTS in emulator (raw interrupts)
            break;

        case PWM_INTE:
            value = m_inte;
            break;

        case PWM_INTF:
            value = m_intf;
            break;

        case PWM_INTS:
            value = m_ints & m_inte;  // INTS = INTR & INTE (plus forced via INTF)
            break;

        default:
            // qCWarning(emulatorLog) << "PWM read from unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

} // namespace picolab