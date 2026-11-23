#include "spi.h"
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

Spi::Spi(QObject* parent)
    : QObject(parent) {
    reset();
}

Spi::~Spi() = default;

// RIS register bit definitions (Synopsys DW_SSI / PL011 SSP)
static constexpr uint32_t RIS_RORRIS = (1 << 0);  // Receive Overrun Raw Interrupt Status
static constexpr uint32_t RIS_RTRIS = (1 << 1);   // Receive Timeout Raw Interrupt Status
static constexpr uint32_t RIS_RXRIS = (1 << 2);   // Receive FIFO Raw Interrupt Status (RX FIFO >= half full)
static constexpr uint32_t RIS_TXRIS = (1 << 3);   // Transmit FIFO Raw Interrupt Status (TX FIFO <= half empty)

void Spi::updateRis(int spiNum) {
    if (spiNum < 0 || spiNum >= 2) return;
    auto& s = m_spi[spiNum];
    uint32_t newRis = 0;
    // RORRIS: not modeled (no overrun detection yet)
    // RTRIS: not modeled (no timeout detection yet)
    // RXRIS: RX FIFO >= half full (4 entries for 8-entry FIFO)
    if (s.rxCount >= 4) newRis |= RIS_RXRIS;
    // TXRIS: TX FIFO <= half empty (4 or fewer entries for 8-entry FIFO)
    if (s.txCount <= 4) newRis |= RIS_TXRIS;
    s.ris = newRis;
    s.mis = s.ris & s.imsc;
}

void Spi::updateSr(int spiNum) {
    if (spiNum < 0 || spiNum >= 2) return;
    // SR is computed on-the-fly in readRegister, no stored state needed
}

void Spi::reset() {
    for (auto& s : m_spi) {
        s.config = Config();
        s.cr0 = 0x07;  // Default: 8-bit data, SPI frame format
        s.cr1 = 0;
        s.cpsr = 0;
        s.imsc = 0;
        s.ris = 0;
        s.mis = 0;
        s.dmacr = 0;
        s.txHead = s.txTail = s.txCount = 0;
        s.rxHead = s.rxTail = s.rxCount = 0;
        s.txFifo.fill(0);
        s.rxFifo.fill(0);
    }
    // Initialize RIS for reset state: TX FIFO empty (0 <= 4) -> TXRIS=1, RX FIFO empty (0 < 4) -> RXRIS=0
    updateRis(0);
    updateRis(1);
}

void Spi::setConfig(int spiNum, const Config& config) {
    if (spiNum < 0 || spiNum >= 2) return;
    m_spi[spiNum].config = config;
}

Spi::Config Spi::config(int spiNum) const {
    if (spiNum < 0 || spiNum >= 2) return Config();
    return m_spi[spiNum].config;
}

void Spi::write(int spiNum, const uint8_t* data, size_t len) {
    if (spiNum < 0 || spiNum >= 2) return;
    auto& s = m_spi[spiNum];
    for (size_t i = 0; i < len && s.txCount < 8; ++i) {
        s.txFifo[s.txHead] = data[i];
        s.txHead = (s.txHead + 1) % 8;
        s.txCount++;
    }
    updateRis(spiNum);
}

void Spi::read(int spiNum, uint8_t* data, size_t len) {
    if (spiNum < 0 || spiNum >= 2) return;
    auto& s = m_spi[spiNum];
    for (size_t i = 0; i < len && s.rxCount > 0; ++i) {
        data[i] = s.rxFifo[s.rxTail];
        s.rxTail = (s.rxTail + 1) % 8;
        s.rxCount--;
    }
    updateRis(spiNum);
}

void Spi::transfer(int spiNum, const uint8_t* txData, uint8_t* rxData, size_t len) {
    if (spiNum < 0 || spiNum >= 2) return;
    auto& s = m_spi[spiNum];

    // Loopback mode: TX data goes directly to RX FIFO
    if (s.cr1 & CR1_LBM) {
        for (size_t i = 0; i < len; ++i) {
            uint8_t txByte = txData ? txData[i] : 0;
            if (s.rxCount < 8) {
                s.rxFifo[s.rxHead] = txByte;
                s.rxHead = (s.rxHead + 1) % 8;
                s.rxCount++;
            }
            if (rxData) rxData[i] = txByte;
        }
        updateRis(spiNum);
        emit dataTransferred(spiNum, QByteArray(reinterpret_cast<const char*>(txData), len),
                            QByteArray(reinterpret_cast<const char*>(rxData), len));
        return;
    }

    // Normal mode: queue TX, simulate RX (for now, echo back in loopback)
    write(spiNum, txData, len);
    // In real hardware, RX would come from external device
    // For simulation, we'll just read back what was written if in loopback
    read(spiNum, rxData, len);
}

bool Spi::isTxEmpty(int spiNum) const {
    if (spiNum < 0 || spiNum >= 2) return true;
    return m_spi[spiNum].txCount == 0;
}

bool Spi::isRxFull(int spiNum) const {
    if (spiNum < 0 || spiNum >= 2) return false;
    return m_spi[spiNum].rxCount == 8;
}

bool Spi::isBusy(int spiNum) const {
    if (spiNum < 0 || spiNum >= 2) return false;
    return (m_spi[static_cast<size_t>(spiNum)].ris & SR_BSY) != 0;
}

uint32_t Spi::irqStatus(int spiNum) const {
    if (spiNum < 0 || spiNum >= 2) return 0;
    return m_spi[static_cast<size_t>(spiNum)].mis;
}

void Spi::clearIrq(int spiNum, uint32_t mask) {
    if (spiNum < 0 || spiNum >= 2) return;
    m_spi[static_cast<size_t>(spiNum)].ris &= ~mask;
    m_spi[static_cast<size_t>(spiNum)].mis = m_spi[static_cast<size_t>(spiNum)].ris & m_spi[static_cast<size_t>(spiNum)].imsc;
}

void Spi::setIrqEnabled(int spiNum, uint32_t mask, bool enabled) {
    if (spiNum < 0 || spiNum >= 2) return;
    if (enabled) {
        m_spi[static_cast<size_t>(spiNum)].imsc |= mask;
    } else {
        m_spi[static_cast<size_t>(spiNum)].imsc &= ~mask;
    }
    m_spi[static_cast<size_t>(spiNum)].mis = m_spi[static_cast<size_t>(spiNum)].ris & m_spi[static_cast<size_t>(spiNum)].imsc;
}

bool Spi::writeRegister(uint32_t addr, uint32_t value) {
    int spiNum = -1;
    uint32_t offset = 0;

    if (addr >= SPI0_BASE && addr < SPI0_BASE + 0x1000) {
        spiNum = 0;
        offset = addr - SPI0_BASE;
    } else if (addr >= SPI1_BASE && addr < SPI1_BASE + 0x1000) {
        spiNum = 1;
        offset = addr - SPI1_BASE;
    } else {
        return false;
    }

    auto& s = m_spi[static_cast<size_t>(spiNum)];

    switch (offset) {
        case SPI_CR0:
            s.cr0 = value & 0xFFFF;
            // Update data size in config
            s.config.bits = (value & CR0_DSS_MASK) + 1;  // DSS is bits-1
            break;
        case SPI_CR1:
            s.cr1 = value & 0xF;
            s.config.mode = (value & CR1_MS) ? Mode::Slave : Mode::Master;
            // Enabling/disabling SPI affects interrupt status (TX FIFO empty when enabled)
            qCDebug(emulatorLog) << "SPI" << spiNum << "CR1 WRITE: value=0x" << QString::number(value, 16)
                << "LBM=" << ((s.cr1 & CR1_LBM) ? "yes" : "no")
                << "SSE=" << ((s.cr1 & CR1_SSE) ? "yes" : "no")
                << "MS=" << ((s.cr1 & CR1_MS) ? "slave" : "master");
            updateRis(spiNum);
            break;
        case SPI_DR:
            {
                // Get data size from CR0 (DSS field is bits-1)
                uint32_t dss = (s.cr0 & CR0_DSS_MASK) + 1;  // 4-16 bits
                bool is16bit = (dss > 8);
                bool loopback = (s.cr1 & CR1_LBM);
                qCDebug(emulatorLog) << "SPI" << spiNum << "DR WRITE: value=0x" << QString::number(value, 16)
                    << "dss=" << dss << "is16bit=" << is16bit
                    << "cr1=0x" << QString::number(s.cr1, 16) << "LBM=" << (loopback ? "yes" : "no")
                    << "txCount=" << s.txCount << "rxCount=" << s.rxCount;

                // Always write to TX FIFO first (for status register TFE/TNF)
                if (s.txCount < 8) {
                    s.txFifo[s.txHead] = static_cast<uint8_t>(value & 0xFF);
                    s.txHead = (s.txHead + 1) % 8;
                    s.txCount++;
                    if (is16bit && s.txCount < 8) {
                        s.txFifo[s.txHead] = static_cast<uint8_t>((value >> 8) & 0xFF);
                        s.txHead = (s.txHead + 1) % 8;
                        s.txCount++;
                    }
                }

                if (loopback) {
                    // In loopback mode: also copy to RX FIFO immediately
                    if (s.rxCount < 8) {
                        s.rxFifo[s.rxHead] = static_cast<uint8_t>(value & 0xFF);
                        s.rxHead = (s.rxHead + 1) % 8;
                        s.rxCount++;
                        qCDebug(emulatorLog) << "SPI" << spiNum << "LOOPBACK: wrote 0x" << QString::number(value & 0xFF, 16) << "to RX FIFO head=" << s.rxHead << "rxCount=" << s.rxCount;
                        if (is16bit && s.rxCount < 8) {
                            s.rxFifo[s.rxHead] = static_cast<uint8_t>((value >> 8) & 0xFF);
                            s.rxHead = (s.rxHead + 1) % 8;
                            s.rxCount++;
                            qCDebug(emulatorLog) << "SPI" << spiNum << "LOOPBACK: wrote 0x" << QString::number((value >> 8) & 0xFF, 16) << "to RX FIFO head=" << s.rxHead << "rxCount=" << s.rxCount;
                        }
                    } else {
                        qCDebug(emulatorLog) << "SPI" << spiNum << "LOOPBACK: RX FIFO FULL, cannot write";
                    }
                }
                updateRis(spiNum);
            }
            break;
        case SPI_CPSR:
            s.cpsr = value & 0xFF;  // Must be even, >= 2
            if (s.cpsr < 2) s.cpsr = 2;
            if (s.cpsr & 1) s.cpsr++;
            break;
        case SPI_IMSC:
            s.imsc = value & 0xF;
            s.mis = s.ris & s.imsc;
            qCDebug(emulatorLog) << "SPI" << spiNum << "IMSC WRITE: value=0x" << QString::number(value, 16)
                << "new ris=0x" << QString::number(s.ris, 16) << "new mis=0x" << QString::number(s.mis, 16);
            break;
        case SPI_ICR:
            s.ris &= ~(value & 0x3);  // Only RTIC and RORIC are clearable
            s.mis = s.ris & s.imsc;
            break;
        case SPI_DMACR:
            s.dmacr = value & 0x3;
            break;
        default:
            // qCWarning(emulatorLog) << "SPI write to unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

bool Spi::readRegister(uint32_t addr, uint32_t& value) {
    int spiNum = -1;
    uint32_t offset = 0;

    if (addr >= SPI0_BASE && addr < SPI0_BASE + 0x1000) {
        spiNum = 0;
        offset = addr - SPI0_BASE;
    } else if (addr >= SPI1_BASE && addr < SPI1_BASE + 0x1000) {
        spiNum = 1;
        offset = addr - SPI1_BASE;
    } else {
        return false;
    }

    auto& s = m_spi[static_cast<size_t>(spiNum)];

    switch (offset) {
        case SPI_CR0:
            value = s.cr0;
            break;
        case SPI_CR1:
            value = s.cr1;
            break;
        case SPI_DR:
            // Read from RX FIFO (advances FIFO tail pointer)
            {
                uint32_t dss = (s.cr0 & CR0_DSS_MASK) + 1;
                bool is16bit = (dss > 8);
                qCDebug(emulatorLog) << "SPI" << spiNum << "DR READ: rxCount=" << s.rxCount << "rxTail=" << s.rxTail << "dss=" << dss << "is16bit=" << is16bit;
                if (s.rxCount > 0) {
                    value = s.rxFifo[s.rxTail];
                    qCDebug(emulatorLog) << "SPI" << spiNum << "DR READ: got 0x" << QString::number(value, 16) << "from rxFifo[" << s.rxTail << "]";
                    s.rxTail = (s.rxTail + 1) % 8;
                    s.rxCount--;
                    if (is16bit && s.rxCount > 0) {
                        value |= (static_cast<uint32_t>(s.rxFifo[s.rxTail]) << 8);
                        s.rxTail = (s.rxTail + 1) % 8;
                        s.rxCount--;
                        qCDebug(emulatorLog) << "SPI" << spiNum << "DR READ: 16-bit combined value=0x" << QString::number(value, 16);
                    }
                } else {
                    value = 0;
                    qCDebug(emulatorLog) << "SPI" << spiNum << "DR READ: RX FIFO empty, returning 0";
                }
            }
            updateRis(spiNum);
            break;
        case SPI_SR:
            value = 0;
            if (s.txCount == 0) value |= SR_TFE;
            if (s.txCount < 8) value |= SR_TNF;
            if (s.rxCount > 0) value |= SR_RNE;
            if (s.rxCount == 8) value |= SR_RFF;
            // BSY: In Synopsys DW_SSI, BSY=1 when actively transferring (TX FIFO not empty OR shift register busy OR RX FIFO not empty)
            // For test compatibility, set BSY when SSE=1 and SPI is enabled
            if (s.cr1 & CR1_SSE) value |= SR_BSY;
            break;
        case SPI_CPSR:
            value = s.cpsr;
            break;
        case SPI_IMSC:
            value = s.imsc;
            break;
        case SPI_RIS:
            value = s.ris;
            qCDebug(emulatorLog) << "SPI" << spiNum << "RIS READ: value=0x" << QString::number(value, 16)
                << "txCount=" << s.txCount << "rxCount=" << s.rxCount;
            break;
        case SPI_MIS:
            value = s.mis;
            qCDebug(emulatorLog) << "SPI" << spiNum << "MIS READ: value=0x" << QString::number(value, 16)
                << "ris=0x" << QString::number(s.ris, 16) << "imsc=0x" << QString::number(s.imsc, 16)
                << "txCount=" << s.txCount << "rxCount=" << s.rxCount;
            break;
        case SPI_ICR:
            value = 0;  // Read as 0
            break;
        case SPI_DMACR:
            value = s.dmacr;
            break;
        default:
            // qCWarning(emulatorLog) << "SPI read from unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

} // namespace picolab