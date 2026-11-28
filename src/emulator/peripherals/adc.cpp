#include "adc.h"
#include <QLoggingCategory>
#include <cmath>
#include <iostream>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

#define ADC_DEBUG 0

namespace picolab {

Adc::Adc(QObject* parent)
    : QObject(parent), m_impl(std::make_unique<InternalState>()) {
    reset();
}

Adc::~Adc() = default;

void Adc::reset() {
    m_impl->cs = 0;
    m_impl->result = 0;
    m_impl->fcs = 0;
    m_impl->div = 0;
    m_impl->intr = 0;
    m_impl->ints = 0;
    m_impl->inte = 0;
    m_impl->intf = 0;
    m_impl->temperature = 25.0f;
    m_impl->sampleCounter = 0;

    for (auto& ch : m_impl->channels) {
        ch.enabled = false;
        ch.sampleRate = 0;
        ch.value = 0;
    }

    m_impl->fifo.fill(0);
    m_impl->fifoHead = m_impl->fifoTail = m_impl->fifoCount = 0;
}

void Adc::enableChannel(int channel, bool enabled) {
    if (channel < 0 || channel >= NUM_CHANNELS) return;
    m_impl->channels[channel].enabled = enabled;
}

void Adc::setChannelValue(int channel, uint16_t value) {
    if (channel < 0 || channel >= NUM_CHANNELS) return;
    m_impl->channels[channel].value = value & 0xFFF;  // 12-bit
}

uint16_t Adc::channelValue(int channel) const {
    if (channel < 0 || channel >= NUM_CHANNELS) return 0;
    return m_impl->channels[channel].value;
}

void Adc::setTemperature(float celsius) {
    m_impl->temperature = celsius;
    // Update temperature sensor channel value
    // RP2040 temperature sensor: 0.706V at 27°C, slope -1.721mV/°C
    // ADC is 12-bit, 3.3V reference
    float voltage = 0.706f - (celsius - 27.0f) * 0.001721f;
    uint16_t adcValue = static_cast<uint16_t>((voltage / 3.3f) * 4095.0f);
    m_impl->channels[static_cast<int>(Channel::TEMP_SENSOR)].value = adcValue;
}

float Adc::temperature() const {
    return m_impl->temperature;
}

uint32_t Adc::fifoLevel() const {
    return m_impl->fifoCount;
}

uint16_t Adc::readFifo() {
    if (m_impl->fifoCount == 0) return 0;
    uint16_t value = m_impl->fifo[m_impl->fifoTail];
    m_impl->fifoTail = (m_impl->fifoTail + 1) % 8;
    m_impl->fifoCount--;

    // Update FIFO status in FCS (not CS - FIFO level is in FCS per hardware)
    m_impl->fcs = (m_impl->fcs & ~FCS_LEVEL_MASK) | ((m_impl->fifoCount & 0xF) << 16);
    if (m_impl->fifoCount == 0) {
        m_impl->fcs |= FCS_EMPTY;
        m_impl->fcs &= ~FCS_FULL;
    } else {
        m_impl->fcs &= ~FCS_EMPTY;
        if (m_impl->fifoCount >= 4) m_impl->fcs |= FCS_FULL;
    }

    // Clear INTR FIFO bit if FIFO goes below threshold
    uint32_t threshold = (m_impl->fcs & FCS_THRESH_MASK) >> 24;
    if (m_impl->fifoCount < threshold || threshold == 0) {
        m_impl->intr &= ~IRQ_FIFO;
    }
    // Update INTS = (INTR | INTF) & INTE (forcing applies before masking, per RP2040 hardware)
    m_impl->ints = (m_impl->intr | m_impl->intf) & m_impl->inte;

    return value;
}

bool Adc::fifoEmpty() const {
    return m_impl->fifoCount == 0;
}

bool Adc::fifoFull() const {
    return m_impl->fifoCount >= 4;  // 4-entry FIFO
}

uint32_t Adc::irqStatus() const {
    return m_impl->ints & m_impl->inte;
}

void Adc::clearIrq(uint32_t mask) {
    m_impl->ints &= ~mask;
}

void Adc::setIrqEnabled(uint32_t mask, bool enabled) {
    if (enabled) {
        m_impl->inte |= mask;
    } else {
        m_impl->inte &= ~mask;
    }
}

bool Adc::writeRegister(uint32_t offset, uint32_t value) {
    auto& s = *m_impl;

    qCDebug(emulatorLog) << "ADC writeRegister: offset=0x" << QString::number(offset, 16) << "value=0x" << QString::number(value, 16) << "old_cs=0x" << QString::number(s.cs, 16);

    switch (offset) {
        case ADC_CS: {
            // CS register: preserve read-only bits (READY, ERR, ERR_STICKY)
            // Mask allows writing to: EN(0), TS_EN(1), START_ONCE(2), START_MANY(3), AINSEL(12-14), RROBIN(16-20)
            // START_ONCE is self-clearing, so don't preserve it from the written value
            uint32_t writeMask = value & 0x001F700F;
            writeMask &= ~CS_START_ONCE;  // START_ONCE is self-clearing

            // Check if EN bit is being cleared (ADC disabled)
            bool wasEnabled = s.cs & CS_EN;
            bool nowEnabled = writeMask & CS_EN;

            s.cs = (s.cs & (CS_READY | CS_ERR | CS_ERR_STICKY)) | writeMask;

            // If ADC is being disabled, clear READY (ADC not ready when disabled)
            if (wasEnabled && !nowEnabled) {
                s.cs &= ~CS_READY;
            }

            // Handle start conversion
            if (value & CS_START_ONCE) {
                // Clear READY when starting a new conversion (per RP2040 datasheet)
                s.cs &= ~CS_READY;

                // Single conversion - find selected channel (AINSEL is bits 12-14)
                int ainSel = (value & CS_AINSEL_MASK) >> 12;
                if (ainSel < NUM_CHANNELS) {
                    // Auto-enable channel on selection (real hardware behavior)
                    s.channels[ainSel].enabled = true;
                    s.result = s.channels[ainSel].value;
                    s.cs |= CS_READY;

                    // Push to FIFO if enabled
                    if (s.fcs & FCS_EN) {
#if ADC_DEBUG
                        std::cout << "ADC DEBUG: Pushing to FIFO: result=0x" << std::hex << s.result
                                  << " fifoCount=" << s.fifoCount << " fcs=0x" << s.fcs << std::dec << std::endl;
                        std::cout.flush();
#endif
                        if (s.fifoCount < 4) {
                            s.fifo[s.fifoHead] = s.result;
                            s.fifoHead = (s.fifoHead + 1) % 8;
                            s.fifoCount++;
                        } else {
                            // FIFO overflow
                            s.fcs |= FCS_OVER;
                            s.ints |= IRQ_FIFO_OVER;
                        }
                        // Update FIFO status in FCS
                        s.fcs = (s.fcs & ~FCS_LEVEL_MASK) | ((s.fifoCount & 0xF) << 16);
                        if (s.fifoCount > 0) s.fcs &= ~FCS_EMPTY;
                        if (s.fifoCount >= 4) s.fcs |= FCS_FULL;
#if ADC_DEBUG
                        std::cout << "ADC DEBUG: After FIFO push: fifoCount=" << s.fifoCount
                                  << " fcs=0x" << std::hex << s.fcs << std::dec << std::endl;
                        std::cout.flush();
#endif

                        // Check threshold - set INTR bit for FIFO threshold
                        uint32_t threshold = (s.fcs & FCS_THRESH_MASK) >> 24;
                        if (s.fifoCount >= threshold && threshold > 0) {
                            s.intr |= IRQ_FIFO;
                        }
                        // Update INTS = (INTR | INTF) & INTE (forcing applies before masking, per RP2040 hardware)
                        s.ints = (s.intr | s.intf) & s.inte;
                    } else {
#if ADC_DEBUG
                        std::cout << "ADC DEBUG: FIFO NOT enabled (fcs=0x" << std::hex << s.fcs << std::dec << ")" << std::endl;
                        std::cout.flush();
#endif
                    }
                }
            }

#if ADC_DEBUG
            std::cout << "ADC DEBUG: CS write value=0x" << std::hex << value << " new_cs=0x" << s.cs << std::dec << std::endl;
            std::cout.flush();
#endif

            // Continuous mode - we'll simulate one conversion per "cycle"
            // Real hardware does this automatically
            break;
        }  // close ADC_CS case block

        case ADC_FCS:
            // FCS register: preserve read-only bits (EMPTY, FULL, UNDER, OVER)
            // Mask allows writing to: EN(0), DREQ_EN(1), ERR(2), SHIFT(3), THRESH(24-27)
#if ADC_DEBUG
            std::cout << "ADC DEBUG: FCS write value=0x" << std::hex << value << " old_fcs=0x" << s.fcs << std::dec << std::endl;
            std::cout.flush();
#endif
            s.fcs = (s.fcs & (FCS_EMPTY | FCS_FULL | FCS_UNDER | FCS_OVER)) | (value & 0x0F00000F);
#if ADC_DEBUG
            std::cout << "ADC DEBUG: FCS after write=0x" << std::hex << s.fcs << std::dec << std::endl;
            std::cout.flush();
#endif
            break;

        case ADC_DIV:
            // Clock divider: 8-bit integer + 8-bit fractional
            s.div = value & 0xFFFF;
#if ADC_DEBUG
            std::cout << "ADC DEBUG: DIV write value=0x" << std::hex << value << std::dec << std::endl;
            std::cout.flush();
#endif
            break;

        case ADC_INTE:
            s.inte = value & 0x1;  // Only bit 0 (FIFO interrupt)
            // Update INTS = (INTR | INTF) & INTE (forcing applies before masking, per RP2040 hardware)
            // INTF is NOT cleared when INTE is disabled - it persists until explicitly cleared
            s.ints = (s.intr | s.intf) & s.inte;
#if ADC_DEBUG
            std::cout << "ADC DEBUG: INTE write value=0x" << std::hex << value << " new_inte=0x" << s.inte << std::dec << std::endl;
            std::cout.flush();
#endif
            break;

        case ADC_INTF:
            s.intf = value & 0x1;  // Only bit 0 (FIFO interrupt)
            // Update INTS = (INTR | INTF) & INTE (forcing applies before masking, per RP2040 hardware)
            s.ints = (s.intr | s.intf) & s.inte;
#if ADC_DEBUG
            std::cout << "ADC DEBUG: INTF write value=0x" << std::hex << value << " new_intf=0x" << s.intf << std::dec << std::endl;
            std::cout.flush();
#endif
            break;

        default:
            // qCWarning(emulatorLog) << "ADC write to unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

bool Adc::readRegister(uint32_t offset, uint32_t& value) {
    auto& s = *m_impl;  // Need non-const to modify state

    qCDebug(emulatorLog) << "ADC readRegister: offset=0x" << QString::number(offset, 16) << "cs=0x" << QString::number(s.cs, 16);

    switch (offset) {
        case ADC_CS:
            value = s.cs;
#if ADC_DEBUG
            std::cout << "ADC DEBUG: CS read value=0x" << std::hex << value << std::dec << std::endl;
            std::cout.flush();
#endif
            break;

        case ADC_RESULT:
            value = s.result;
#if ADC_DEBUG
            std::cout << "ADC DEBUG: RESULT read value=0x" << std::hex << value << std::dec << std::endl;
            std::cout.flush();
#endif
            // READY is NOT cleared by reading RESULT (per RP2040 datasheet)
            // READY is cleared when a new conversion is started (START_ONCE written)
            break;

        case ADC_FCS:
            value = s.fcs;
#if ADC_DEBUG
            std::cout << "ADC DEBUG: FCS read value=0x" << std::hex << value << std::dec << std::endl;
            std::cout.flush();
#endif
            break;

        case ADC_FIFO:
            // Read from FIFO
#if ADC_DEBUG
            std::cout << "ADC DEBUG: FIFO read: fifoCount=" << s.fifoCount << " fifoTail=" << s.fifoTail << std::endl;
            std::cout.flush();
#endif
            if (s.fifoCount > 0) {
                value = s.fifo[s.fifoTail];
                s.fifoTail = (s.fifoTail + 1) % 8;
                s.fifoCount--;

                // Update FIFO status in FCS (not CS - FIFO level is in FCS per hardware)
                s.fcs = (s.fcs & ~FCS_LEVEL_MASK) | ((s.fifoCount & 0xF) << 16);
                if (s.fifoCount == 0) {
                    s.fcs |= FCS_EMPTY;
                    s.fcs &= ~FCS_FULL;
                } else {
                    s.fcs &= ~FCS_EMPTY;
                    if (s.fifoCount >= 4) s.fcs |= FCS_FULL;
                }

                // Clear INTR FIFO bit if FIFO goes below threshold
                uint32_t threshold = (s.fcs & FCS_THRESH_MASK) >> 24;
                if (s.fifoCount < threshold || threshold == 0) {
                    s.intr &= ~IRQ_FIFO;
                }
                // Update INTS = (INTR | INTF) & INTE (forcing applies before masking, per RP2040 hardware)
                s.ints = (s.intr | s.intf) & s.inte;
#if ADC_DEBUG
                std::cout << "ADC DEBUG: After FIFO read: value=0x" << std::hex << value
                          << " fifoCount=" << s.fifoCount << " fcs=0x" << s.fcs << std::dec << std::endl;
                std::cout.flush();
#endif
            } else {
                value = 0;
#if ADC_DEBUG
                std::cout << "ADC DEBUG: FIFO read when empty" << std::endl;
                std::cout.flush();
#endif
            }
            break;

        case ADC_DIV:
            value = s.div;
#if ADC_DEBUG
            std::cout << "ADC DEBUG: DIV read value=0x" << std::hex << value << std::dec << std::endl;
            std::cout.flush();
#endif
            break;

        case ADC_INTR:
            value = s.intr;
#if ADC_DEBUG
            std::cout << "ADC DEBUG: INTR read value=0x" << std::hex << value << std::dec << std::endl;
            std::cout.flush();
#endif
            break;

        case ADC_INTS:
            value = s.ints;
#if ADC_DEBUG
            std::cout << "ADC DEBUG: INTS read value=0x" << std::hex << value << std::dec << std::endl;
            std::cout.flush();
#endif
            break;

        case ADC_INTE:
            value = s.inte;
#if ADC_DEBUG
            std::cout << "ADC DEBUG: INTE read value=0x" << std::hex << value << std::dec << std::endl;
            std::cout.flush();
#endif
            break;

        case ADC_INTF:
            value = s.intf;
#if ADC_DEBUG
            std::cout << "ADC DEBUG: INTF read value=0x" << std::hex << value << std::dec << std::endl;
            std::cout.flush();
#endif
            break;

        default:
            // qCWarning(emulatorLog) << "ADC read from unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

} // namespace picolab