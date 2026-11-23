#include "dma.h"
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

Dma::Dma(QObject* parent)
    : QObject(parent) {
    reset();
}

Dma::~Dma() = default;

void Dma::reset() {
    for (auto& ch : m_channels) {
        ch.readAddr = 0;
        ch.writeAddr = 0;
        ch.transferCount = 0;
        ch.ctrlTrig = 0;
        ch.ctrl = 0;
        ch.aliasCtrl = 0;
        ch.busy = false;
    }
    for (int i = 0; i < 4; ++i) {
        m_intr[i] = 0;
        m_inte[i] = 0;
        m_intf[i] = 0;
        m_timer[i] = 0;
    }
    m_sniffCtrl = 0;
    m_sniffData = 0;
}

void Dma::setChannelConfig(int ch, uint32_t readAddr, uint32_t writeAddr, uint32_t count, uint32_t ctrl) {
    if (ch < 0 || ch >= NUM_CHANNELS) return;
    auto& c = m_channels[ch];
    c.readAddr = readAddr;
    c.writeAddr = writeAddr;
    c.transferCount = count;
    c.ctrl = ctrl;
    c.ctrlTrig = (c.ctrlTrig & ~CTRL_TRIG_EN) | (ctrl & CTRL_TRIG_EN);
}

void Dma::startChannel(int ch) {
    if (ch < 0 || ch >= NUM_CHANNELS) return;
    m_channels[ch].ctrlTrig |= CTRL_TRIG_EN;
    m_channels[ch].ctrlTrig |= CTRL_TRIG_BUSY;
    m_channels[ch].busy = true;
}

void Dma::stopChannel(int ch) {
    if (ch < 0 || ch >= NUM_CHANNELS) return;
    m_channels[ch].ctrlTrig &= ~CTRL_TRIG_EN;
    m_channels[ch].ctrlTrig &= ~CTRL_TRIG_BUSY;
    m_channels[ch].busy = false;
}

bool Dma::isChannelBusy(int ch) const {
    if (ch < 0 || ch >= NUM_CHANNELS) return false;
    return m_channels[ch].busy;
}

void Dma::simulateTransfer(int ch, uint8_t* memory) {
    if (ch < 0 || ch >= NUM_CHANNELS) return;
    auto& c = m_channels[ch];
    if (!c.busy || c.transferCount == 0) return;

    uint32_t dataSize = (c.ctrlTrig & CTRL_TRIG_DATA_SIZE_MASK) >> 2;
    bool incrRead = c.ctrlTrig & CTRL_TRIG_INCR_READ;
    bool incrWrite = c.ctrlTrig & CTRL_TRIG_INCR_WRITE;
    uint32_t readAddr = c.readAddr;
    uint32_t writeAddr = c.writeAddr;
    uint32_t count = c.transferCount;

    for (uint32_t i = 0; i < count; ++i) {
        uint32_t value = 0;
        if (dataSize == DATA_SIZE_BYTE) {
            value = memory[readAddr];
        } else if (dataSize == DATA_SIZE_HALF) {
            value = *reinterpret_cast<uint16_t*>(&memory[readAddr]);
        } else {
            value = *reinterpret_cast<uint32_t*>(&memory[readAddr]);
        }

        if (dataSize == DATA_SIZE_BYTE) {
            memory[writeAddr] = static_cast<uint8_t>(value);
        } else if (dataSize == DATA_SIZE_HALF) {
            *reinterpret_cast<uint16_t*>(&memory[writeAddr]) = static_cast<uint16_t>(value);
        } else {
            *reinterpret_cast<uint32_t*>(&memory[writeAddr]) = value;
        }

        if (incrRead) readAddr += (1 << dataSize);
        if (incrWrite) writeAddr += (1 << dataSize);
    }

    c.readAddr = readAddr;
    c.writeAddr = writeAddr;
    c.transferCount = 0;
    c.ctrlTrig &= ~CTRL_TRIG_BUSY;
    c.ctrlTrig &= ~CTRL_TRIG_EN;
    c.busy = false;

    // Trigger completion interrupt
    int intrIdx = ch / 32;
    int bitIdx = ch % 32;
    m_intr[intrIdx] |= (1u << bitIdx);

    if (!(c.ctrlTrig & CTRL_TRIG_IRQ_QUIET)) {
        emit channelComplete(ch);
    }
}

uint32_t Dma::irqStatus() const {
    // Combine all interrupt status registers
    uint32_t status = 0;
    for (int i = 0; i < 4; ++i) {
        status |= (m_intr[i] & m_inte[i]);
    }
    return status;
}

void Dma::clearIrq(uint32_t mask) {
    for (int i = 0; i < 4; ++i) {
        m_intr[i] &= ~mask;
    }
}

void Dma::setIrqEnabled(uint32_t mask, bool enabled) {
    // This is per-channel, would need channel index
    // For now, just set on first register
    if (enabled) {
        m_inte[0] |= mask;
    } else {
        m_inte[0] &= ~mask;
    }
}

bool Dma::writeRegister(uint32_t offset, uint32_t value) {
    // Check channel registers
    if (offset < INTR0) {
        int ch = offset / CH_STRIDE;
        uint32_t regOffset = offset % CH_STRIDE;

        if (ch >= 0 && ch < NUM_CHANNELS) {
            auto& c = m_channels[ch];

            switch (regOffset) {
                case CH0_READ_ADDR:
                    c.readAddr = value;
                    break;
                case CH0_WRITE_ADDR:
                    c.writeAddr = value;
                    break;
                case CH0_TRANS_COUNT:
                    c.transferCount = value & 0xFFFFF;  // 20 bits
                    break;
                case CH0_CTRL_TRIG:
                    c.ctrlTrig = value;
                    c.ctrl = value;  // Store ctrl part
                    // If EN bit set, start transfer
                    if (value & CTRL_TRIG_EN) {
                        c.busy = true;
                        c.ctrlTrig |= CTRL_TRIG_BUSY;
                        // In real hardware, this would start DMA engine
                        // For simulation, we just mark as busy
                    }
                    break;
                case CH0_AL1_CTRL:
                    c.aliasCtrl = value;
                    break;
                case CH0_AL1_READ_ADDR:
                    // Alias registers - same as main for now
                    break;
                case CH0_AL1_WRITE_ADDR:
                    break;
                case CH0_AL1_TRANS_COUNT_TRIG:
                    break;
                case CH0_AL2_CTRL:
                    break;
                case CH0_AL2_READ_ADDR:
                    break;
                case CH0_AL2_WRITE_ADDR:
                    break;
                case CH0_AL2_TRANS_COUNT_TRIG:
                    break;
                case CH0_AL3_CTRL:
                    break;
                case CH0_AL3_READ_ADDR:
                    break;
                case CH0_AL3_WRITE_ADDR:
                    break;
                case CH0_AL3_TRANS_COUNT_TRIG:
                    break;
                default:
                    // qCWarning(emulatorLog) << "DMA write to unknown channel register: 0x" << QString::number(regOffset, 16);
                    return false;
            }
            return true;
        }
        return false;
    }

    // Global registers
    switch (offset) {
        case INTR0: m_intr[0] = value; break;
        case INTE0: m_inte[0] = value; break;
        case INTF0: m_intf[0] = value; m_intr[0] |= value; break;
        case INTS0: m_intr[0] &= ~value; break;
        case INTS1: m_intr[1] &= ~value; break;
        case INTE1: m_inte[1] = value; break;
        case INTF1: m_intf[1] = value; m_intr[1] |= value; break;
        case INTS2: m_intr[2] &= ~value; break;
        case INTE2: m_inte[2] = value; break;
        case INTF2: m_intf[2] = value; m_intr[2] |= value; break;
        case INTS3: m_intr[3] &= ~value; break;
        case INTE3: m_inte[3] = value; break;
        case INTF3: m_intf[3] = value; m_intr[3] |= value; break;
        case TIMER0: m_timer[0] = value; break;
        case TIMER1: m_timer[1] = value; break;
        case TIMER2: m_timer[2] = value; break;
        case TIMER3: m_timer[3] = value; break;
        case SNIFF_CTRL: m_sniffCtrl = value; break;
        case SNIFF_DATA: m_sniffData = value; break;
        case ABORT:
            // Abort channels
            for (int i = 0; i < NUM_CHANNELS; ++i) {
                if (value & (1u << i)) {
                    m_channels[i].ctrlTrig &= ~CTRL_TRIG_EN;
                    m_channels[i].ctrlTrig &= ~CTRL_TRIG_BUSY;
                    m_channels[i].busy = false;
                }
            }
            break;
        default:
            // qCWarning(emulatorLog) << "DMA write to unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

bool Dma::readRegister(uint32_t offset, uint32_t& value) {
    // Check channel registers
    if (offset < INTR0) {
        int ch = offset / CH_STRIDE;
        uint32_t regOffset = offset % CH_STRIDE;

        if (ch >= 0 && ch < NUM_CHANNELS) {
            const auto& c = m_channels[ch];

            switch (regOffset) {
                case CH0_READ_ADDR:
                    value = c.readAddr;
                    break;
                case CH0_WRITE_ADDR:
                    value = c.writeAddr;
                    break;
                case CH0_TRANS_COUNT:
                    value = c.transferCount;
                    break;
                case CH0_CTRL_TRIG:
                    value = c.ctrlTrig;
                    break;
                case CH0_AL1_CTRL:
                    value = c.aliasCtrl;
                    break;
                case CH0_AL1_READ_ADDR:
                    value = c.readAddr;
                    break;
                case CH0_AL1_WRITE_ADDR:
                    value = c.writeAddr;
                    break;
                case CH0_AL1_TRANS_COUNT_TRIG:
                    value = c.transferCount;
                    break;
                case CH0_AL2_CTRL:
                    value = c.aliasCtrl;
                    break;
                case CH0_AL2_READ_ADDR:
                    value = c.readAddr;
                    break;
                case CH0_AL2_WRITE_ADDR:
                    value = c.writeAddr;
                    break;
                case CH0_AL2_TRANS_COUNT_TRIG:
                    value = c.transferCount;
                    break;
                case CH0_AL3_CTRL:
                    value = c.aliasCtrl;
                    break;
                case CH0_AL3_READ_ADDR:
                    value = c.readAddr;
                    break;
                case CH0_AL3_WRITE_ADDR:
                    value = c.writeAddr;
                    break;
                case CH0_AL3_TRANS_COUNT_TRIG:
                    value = c.transferCount;
                    break;
                default:
                    // qCWarning(emulatorLog) << "DMA read from unknown channel register: 0x" << QString::number(regOffset, 16);
                    return false;
            }
            return true;
        }
        return false;
    }

    // Global registers
    switch (offset) {
        case INTR0: value = m_intr[0]; break;
        case INTE0: value = m_inte[0]; break;
        case INTF0: value = m_intf[0]; break;
        case INTS0: value = 0; break;  // Read as 0
        case INTS1: value = 0; break;
        case INTE1: value = m_inte[1]; break;
        case INTF1: value = m_intf[1]; break;
        case INTS2: value = 0; break;
        case INTE2: value = m_inte[2]; break;
        case INTF2: value = m_intf[2]; break;
        case INTS3: value = 0; break;
        case INTE3: value = m_inte[3]; break;
        case INTF3: value = m_intf[3]; break;
        case TIMER0: value = m_timer[0]; break;
        case TIMER1: value = m_timer[1]; break;
        case TIMER2: value = m_timer[2]; break;
        case TIMER3: value = m_timer[3]; break;
        case SNIFF_CTRL: value = m_sniffCtrl; break;
        case SNIFF_DATA: value = m_sniffData; break;
        case FIFO_LEVELS:
            // Return FIFO levels for all channels (simplified)
            value = 0;
            break;
        case ABORT: value = 0; break;  // Read as 0
        default:
            // qCWarning(emulatorLog) << "DMA read from unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

} // namespace picolab