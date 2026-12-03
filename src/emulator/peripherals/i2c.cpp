#include "i2c.h"
#include <QLoggingCategory>
#include <queue>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

struct I2CPeripheral::InternalState {
    bool enabled = false;
    uint32_t con = 0x65; // Reset value: MASTER_MODE=1, SLAVE_DISABLE=1, RESTART_EN=1, SPEED=FAST
    uint32_t tar = 0x55; // Default target address
    uint32_t sar = 0x55; // Default slave address
    std::vector<Device> devices;
    std::queue<uint32_t> txFifo;
    std::queue<uint32_t> rxFifo;
    uint32_t intrStat = 0;
    uint32_t intrMask = 0x8FF; // Reset value
    uint32_t rawIntrStat = 0;
    uint32_t rxTl = 0;
    uint32_t txTl = 0;
    uint32_t clrIntr = 0;
    uint32_t enable = 0;
    uint32_t status = 0x06; // TFE=1, TFNF=1 (TX FIFO empty, not full)
    uint32_t txFlr = 0;
    uint32_t rxFlr = 0;
    uint32_t sdaHold = 0x0001;
    uint32_t txAbrtSource = 0;
    uint32_t dmaCr = 0;
    uint32_t dmaTdlr = 0;
    uint32_t dmaRdlr = 0;
    uint32_t sdaSetup = 0x64;
    uint32_t ackGeneralCall = 1;
    uint32_t enableStatus = 0;
    uint32_t fsSpklen = 7;
    uint32_t clrRestartDet = 0;
    uint32_t ssSclHcnt = 0x28;
    uint32_t ssSclLcnt = 0x2F;
    uint32_t fsSclHcnt = 0x06;
    uint32_t fsSclLcnt = 0x0D;
    uint32_t slvDataNackOnly = 0;

    // For handling I2C combined transactions (write register, then read)
    uint8_t pendingRegAddr = 0;
    bool hasPendingRegAddr = false;
    uint8_t targetAddress = 0x55;
};

I2CPeripheral::I2CPeripheral(QObject* parent)
    : QObject(parent), m_impl(std::make_unique<InternalState>()) {
}

I2CPeripheral::~I2CPeripheral() = default;

void I2CPeripheral::reset() {
    m_impl->enabled = false;
    m_impl->con = 0x65;
    m_impl->tar = 0x55;
    m_impl->sar = 0x55;
    // Reset the controller while keeping the devices connected to its bus.
    while (!m_impl->txFifo.empty()) m_impl->txFifo.pop();
    while (!m_impl->rxFifo.empty()) m_impl->rxFifo.pop();
    m_impl->intrStat = 0;
    m_impl->intrMask = 0x8FF;
    m_impl->rawIntrStat = 0;
    m_impl->rxTl = 0;
    m_impl->txTl = 0;
    m_impl->clrIntr = 0;
    m_impl->enable = 0;
    m_impl->status = 0x06;
    m_impl->txFlr = 0;
    m_impl->rxFlr = 0;
    m_impl->sdaHold = 0x0001;
    m_impl->txAbrtSource = 0;
    m_impl->dmaCr = 0;
    m_impl->dmaTdlr = 0;
    m_impl->dmaRdlr = 0;
    m_impl->sdaSetup = 0x64;
    m_impl->ackGeneralCall = 1;
    m_impl->enableStatus = 0;
    m_impl->fsSpklen = 7;
    m_impl->clrRestartDet = 0;
    m_impl->ssSclHcnt = 0x28;
    m_impl->ssSclLcnt = 0x2F;
    m_impl->fsSclHcnt = 0x06;
    m_impl->fsSclLcnt = 0x0D;
    m_impl->slvDataNackOnly = 0;
    resetTransactionState();
}

void I2CPeripheral::resetTransactionState() {
    m_impl->pendingRegAddr = 0;
    m_impl->hasPendingRegAddr = false;
    m_impl->txAbrtSource = 0;
}

void I2CPeripheral::addDevice(const Device& device) {
    m_impl->devices.push_back(device);
}

void I2CPeripheral::removeDevice(uint8_t address) {
    auto it = std::find_if(m_impl->devices.begin(), m_impl->devices.end(),
                           [address](const Device& d) { return d.address == address; });
    if (it != m_impl->devices.end()) {
        m_impl->devices.erase(it);
    }
}

bool I2CPeripheral::writeRegister(uint32_t offset, uint32_t value) {
    switch (offset) {
        case IC_CON:
            // Control register - can only be written when disabled
            if (!m_impl->enabled) {
                m_impl->con = value & 0x7FF;
            }
            break;
        case IC_TAR:
            // Target address - can be written when enabled in master mode
            m_impl->tar = value & 0xFFF;
            m_impl->targetAddress = static_cast<uint8_t>(value & 0x3FF);
            break;
        case IC_SAR:
            // Slave address - can only be written when disabled
            if (!m_impl->enabled) {
                m_impl->sar = value & 0x3FF;
            }
            break;
        case IC_DATA_CMD: {
            // Data register - bit 8 = read(1)/write(0), bit 9 = STOP, bit 10 = RESTART
            bool isRead = value & 0x100;
            bool stop = value & 0x200;
            bool restart = value & 0x400;
            uint8_t data = static_cast<uint8_t>(value & 0xFF);

            qCDebug(emulatorLog) << "I2C DATA_CMD: isRead=" << isRead << " stop=" << stop << " restart=" << restart << " data=0x" << QString::number(data, 16) << " target=0x" << QString::number(m_impl->targetAddress, 16) << " pendingReg=" << (m_impl->hasPendingRegAddr ? QString::number(m_impl->pendingRegAddr, 16) : "none");

            if (isRead) {
                // READ command (CMD=1)
                // For register reads, the register address was previously written
                // with a WRITE command (CMD=0) with STOP=0.
                // The Synopsys controller uses the pending register address for the read.
                uint8_t regAddr = m_impl->hasPendingRegAddr ? m_impl->pendingRegAddr : data;

                qCDebug(emulatorLog) << "I2C READ: regAddr=0x" << QString::number(regAddr, 16) << " hasPending=" << m_impl->hasPendingRegAddr;

                // Find device and read data
                auto it = std::find_if(m_impl->devices.begin(), m_impl->devices.end(),
                                       [this](const Device& d) { return d.address == m_impl->targetAddress; });
                if (it != m_impl->devices.end() && it->transaction) {
                    uint8_t result = 0;
                    bool success = it->transaction(true, regAddr, &result, 1);
                    qCDebug(emulatorLog) << "I2C READ: device transaction success=" << success << " result=0x" << QString::number(result, 16);
                    if (success) {
                        m_impl->rxFifo.push(static_cast<uint32_t>(result | 0x800)); // Set FIRST_DATA_BYTE bit
                        m_impl->rxFlr = static_cast<uint32_t>(m_impl->rxFifo.size());
                        m_impl->status &= ~0x04u; // Clear TFE
                        m_impl->status |= 0x08;  // Set RFNE
                        m_impl->intrStat |= 0x04; // RX_FULL
                        // Real I2C devices auto-increment their register pointer on
                        // sequential reads (a multi-byte read streams consecutive
                        // registers). Advance until the transaction's STOP.
                        if (m_impl->hasPendingRegAddr) {
                            m_impl->pendingRegAddr++;
                        }
                        // Only consume pendingRegAddr on STOP, not on RESTART
                        // RESTART means we're continuing the transaction (e.g., for multi-byte reads)
                    } else {
                        m_impl->txAbrtSource = 0x01; // ABRT_7B_ADDR_NOACK
                        m_impl->intrStat |= 0x40; // TX_ABRT
                    }
                } else {
                    qCWarning(emulatorLog) << "I2C READ: device not found at target 0x" << QString::number(m_impl->targetAddress, 16);
                    m_impl->txAbrtSource = 0x01; // ABRT_7B_ADDR_NOACK
                    m_impl->intrStat |= 0x40; // TX_ABRT
                    resetTransactionState();
                }

                if (stop) {
                    m_impl->intrStat |= 0x200; // STOP_DET
                    // Transaction complete - clear pending register address
                    m_impl->hasPendingRegAddr = false;
                }
                if (restart) {
                    // RESTART (repeated START) - keep pendingRegAddr for subsequent reads
                    m_impl->intrStat |= 0x1000; // RESTART_DET
                }
            } else {
                // WRITE command (CMD=0)
                qCDebug(emulatorLog) << "I2C WRITE: data=0x" << QString::number(data, 16) << " hasPendingReg=" << m_impl->hasPendingRegAddr << " stop=" << stop << " restart=" << restart;
                if (!m_impl->hasPendingRegAddr) {
                    // First byte of a transaction is the register address
                    m_impl->pendingRegAddr = data;
                    m_impl->hasPendingRegAddr = true;
                    qCDebug(emulatorLog) << "I2C WRITE: set pendingRegAddr=0x" << QString::number(data, 16);
                }
                m_impl->txFifo.push(data);

                // Handle Pico SDK i2c_write_blocking with nostop=true (RESTART)
                // In this case, we just store the register address and wait for the READ command
                // The actual device transaction happens on READ (CMD=1) with the stored register address
                if (stop && !restart) {
                    // Pure write transaction (STOP without RESTART) - execute write to device
                    qCDebug(emulatorLog) << "I2C WRITE: executing pure write transaction with STOP";
                    auto it = std::find_if(m_impl->devices.begin(), m_impl->devices.end(),
                                           [this](const Device& d) { return d.address == m_impl->targetAddress; });
                    if (it != m_impl->devices.end() && it->transaction) {
                        // Collect all data from TX FIFO (excluding the register address which was already stored)
                        QByteArray writeData;
                        bool firstByte = true;
                        while (!m_impl->txFifo.empty()) {
                            uint8_t byte = static_cast<uint8_t>(m_impl->txFifo.front() & 0xFF);
                            m_impl->txFifo.pop();
                            if (firstByte) {
                                // First byte is register address - already stored in pendingRegAddr
                                firstByte = false;
                            } else {
                                writeData.append(static_cast<char>(byte));
                            }
                        }
                        qCDebug(emulatorLog) << "I2C WRITE: executing write transaction, writeData size=" << writeData.size() << " reg=0x" << QString::number(m_impl->pendingRegAddr, 16);
                        bool result = it->transaction(false, m_impl->pendingRegAddr,
                                                      reinterpret_cast<uint8_t*>(writeData.data()), writeData.size());
                        if (result) {
                            m_impl->txFlr = 0;
                            m_impl->status |= 0x04; // TFE
                            m_impl->status |= 0x02; // TFNF
                            m_impl->intrStat |= 0x10; // TX_EMPTY
                        } else {
                            m_impl->txAbrtSource = 0x08; // ABRT_TXDATA_NOACK
                            m_impl->intrStat |= 0x40; // TX_ABRT
                            resetTransactionState();
                        }
                    } else {
                        m_impl->txAbrtSource = 0x01; // ABRT_7B_ADDR_NOACK
                        m_impl->intrStat |= 0x40; // TX_ABRT
                        resetTransactionState();
                    }
                    m_impl->hasPendingRegAddr = false;
                    m_impl->intrStat |= 0x200; // STOP_DET
                } else if (restart) {
                    // Write with RESTART (repeated START) - this is the register address setup for a subsequent read
                    // Don't execute device transaction yet - just store the register address
                    qCDebug(emulatorLog) << "I2C WRITE: storing register address for combined transaction (RESTART)";
                    m_impl->intrStat |= 0x1000; // RESTART_DET
                    // Keep pendingRegAddr for the subsequent READ
                }
                // If neither stop nor restart, just queue the data (multi-byte write)

                m_impl->txFlr = static_cast<uint32_t>(m_impl->txFifo.size());
                if (m_impl->txFlr > 0) {
                    m_impl->status &= ~0x04u; // Clear TFE
                    m_impl->status |= 0x02;  // TFNF
                }
            }
            // The command is "transmitted" instantly in the emulator: with
            // IC_CON.TX_EMPTY_CTRL set (as the Pico SDK configures it), the SDK
            // waits for TX_EMPTY after every DATA_CMD write to know the byte
            // went out. Set it unconditionally after each command.
            m_impl->intrStat |= 0x10; // TX_EMPTY
            break;
        }
        case IC_SS_SCL_HCNT:
            if (!m_impl->enabled) m_impl->ssSclHcnt = value & 0xFFFF;
            break;
        case IC_SS_SCL_LCNT:
            if (!m_impl->enabled) m_impl->ssSclLcnt = value & 0xFFFF;
            break;
        case IC_FS_SCL_HCNT:
            if (!m_impl->enabled) m_impl->fsSclHcnt = value & 0xFFFF;
            break;
        case IC_FS_SCL_LCNT:
            if (!m_impl->enabled) m_impl->fsSclLcnt = value & 0xFFFF;
            break;
        case IC_INTR_MASK:
            m_impl->intrMask = value & 0x1FFF;
            break;
        case IC_RX_TL:
            m_impl->rxTl = value & 0xFF;
            break;
        case IC_TX_TL:
            m_impl->txTl = value & 0xFF;
            break;
        case IC_CLR_INTR:
            m_impl->intrStat = 0;
            m_impl->txAbrtSource = 0;
            resetTransactionState();
            break;
        case IC_CLR_RX_UNDER:
            m_impl->intrStat &= ~0x01u;
            break;
        case IC_CLR_RX_OVER:
            m_impl->intrStat &= ~0x02u;
            break;
        case IC_CLR_TX_OVER:
            m_impl->intrStat &= ~0x08u;
            break;
        case IC_CLR_RD_REQ:
            m_impl->intrStat &= ~0x20u;
            break;
        case IC_CLR_TX_ABRT:
            m_impl->intrStat &= ~0x40u;
            m_impl->txAbrtSource = 0;
            break;
        case IC_CLR_RX_DONE:
            m_impl->intrStat &= ~0x80u;
            break;
        case IC_CLR_ACTIVITY:
            m_impl->intrStat &= ~0x100u;
            break;
        case IC_CLR_STOP_DET:
            m_impl->intrStat &= ~0x200u;
            break;
        case IC_CLR_START_DET:
            m_impl->intrStat &= ~0x400u;
            break;
        case IC_CLR_GEN_CALL:
            m_impl->intrStat &= ~0x800u;
            break;
        case IC_CLR_RESTART_DET:
            m_impl->intrStat &= ~0x1000u;
            break;
        case IC_ENABLE:
            m_impl->enabled = value & 1;
            m_impl->enable = m_impl->enabled ? 1 : 0;
            m_impl->enableStatus = m_impl->enabled ? 1 : 0;
            if (m_impl->enabled) {
                m_impl->status |= 0x01; // ACTIVITY
                m_impl->status |= 0x10; // MST_ACTIVITY
                m_impl->intrStat |= 0x100; // ACTIVITY
            } else {
                m_impl->status &= ~0x01u;
                m_impl->status &= ~0x10u;
                // Flush FIFOs on disable
                while (!m_impl->txFifo.empty()) m_impl->txFifo.pop();
                while (!m_impl->rxFifo.empty()) m_impl->rxFifo.pop();
                m_impl->txFlr = 0;
                m_impl->rxFlr = 0;
                m_impl->status |= 0x04; // TFE
                m_impl->status |= 0x02; // TFNF
                m_impl->status |= 0x04; // RFE
                m_impl->status &= ~0x08u; // RFNE
            }
            break;
        case IC_SDA_HOLD:
            m_impl->sdaHold = value & 0x00FFFFFF;
            break;
        case IC_DMA_CR:
            m_impl->dmaCr = value & 0x03;
            break;
        case IC_DMA_TDLR:
            m_impl->dmaTdlr = value & 0x0F;
            break;
        case IC_DMA_RDLR:
            m_impl->dmaRdlr = value & 0x0F;
            break;
        case IC_SDA_SETUP:
            m_impl->sdaSetup = value & 0xFF;
            break;
        case IC_ACK_GENERAL_CALL:
            m_impl->ackGeneralCall = value & 1;
            break;
        case IC_SLV_DATA_NACK_ONLY:
            m_impl->slvDataNackOnly = value & 1;
            break;
        case IC_FS_SPKLEN:
            m_impl->fsSpklen = value & 0xFF;
            break;
        default:
            qCWarning(emulatorLog) << "I2C write to unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

bool I2CPeripheral::readRegister(uint32_t offset, uint32_t& value) {
    switch (offset) {
        case IC_CON:
            value = m_impl->con;
            break;
        case IC_TAR:
            value = m_impl->tar;
            break;
        case IC_SAR:
            value = m_impl->sar;
            break;
        case IC_DATA_CMD: {
            // Read data from RX FIFO
            if (!m_impl->rxFifo.empty()) {
                value = m_impl->rxFifo.front();
                m_impl->rxFifo.pop();
                m_impl->rxFlr = static_cast<uint32_t>(m_impl->rxFifo.size());
                if (m_impl->rxFlr == 0) {
                    m_impl->status |= 0x04; // RFE
                    m_impl->status &= ~0x08u; // Clear RFNE
                }
                m_impl->intrStat &= ~0x04u; // Clear RX_FULL
            } else {
                value = 0;
            }
            break;
        }
        case IC_SS_SCL_HCNT:
            value = m_impl->ssSclHcnt;
            break;
        case IC_SS_SCL_LCNT:
            value = m_impl->ssSclLcnt;
            break;
        case IC_FS_SCL_HCNT:
            value = m_impl->fsSclHcnt;
            break;
        case IC_FS_SCL_LCNT:
            value = m_impl->fsSclLcnt;
            break;
        case IC_INTR_STAT:
            value = m_impl->intrStat & m_impl->intrMask;
            break;
        case IC_INTR_MASK:
            value = m_impl->intrMask;
            break;
        case IC_RAW_INTR_STAT:
            value = m_impl->intrStat;
            break;
        case IC_RX_TL:
            value = m_impl->rxTl;
            break;
        case IC_TX_TL:
            value = m_impl->txTl;
            break;
        case IC_CLR_INTR:
        case IC_CLR_RX_UNDER:
        case IC_CLR_RX_OVER:
        case IC_CLR_TX_OVER:
        case IC_CLR_RD_REQ:
        case IC_CLR_TX_ABRT:
        case IC_CLR_RX_DONE:
        case IC_CLR_ACTIVITY:
        case IC_CLR_STOP_DET:
        case IC_CLR_START_DET:
        case IC_CLR_GEN_CALL:
        case IC_CLR_RESTART_DET:
            value = 0; // Clear registers read as 0
            break;
        case IC_ENABLE:
            value = m_impl->enable;
            break;
        case IC_STATUS: {
            // IC_STATUS: ACTIVITY(0), TFNF(1), TFE(2), RFNE(3), RFF(4), MST_ACTIVITY(5)
            uint32_t status = 0;
            if (m_impl->enabled) status |= 0x01; // ACTIVITY
            if (m_impl->txFlr == 0) {
                status |= 0x04; // TFE
                status |= 0x02; // TFNF
            }
            if (m_impl->rxFlr > 0) {
                status |= 0x08; // RFNE
                if (m_impl->rxFlr >= 16) status |= 0x10; // RFF
            }
            if (m_impl->enabled) status |= 0x20; // MST_ACTIVITY
            value = status;
            break;
        }
        case IC_TXFLR:
            value = m_impl->txFlr;
            break;
        case IC_RXFLR:
            value = m_impl->rxFlr;
            break;
        case IC_SDA_HOLD:
            value = m_impl->sdaHold;
            break;
        case IC_TX_ABRT_SOURCE:
            value = m_impl->txAbrtSource;
            break;
        case IC_DMA_CR:
            value = m_impl->dmaCr;
            break;
        case IC_DMA_TDLR:
            value = m_impl->dmaTdlr;
            break;
        case IC_DMA_RDLR:
            value = m_impl->dmaRdlr;
            break;
        case IC_SDA_SETUP:
            value = m_impl->sdaSetup;
            break;
        case IC_ACK_GENERAL_CALL:
            value = m_impl->ackGeneralCall;
            break;
        case IC_ENABLE_STATUS:
            value = m_impl->enableStatus;
            break;
        case IC_FS_SPKLEN:
            value = m_impl->fsSpklen;
            break;
        case IC_COMP_PARAM_1:
            value = 0x00100010; // TX_BUFFER_DEPTH=16, RX_BUFFER_DEPTH=16, HAS_DMA=1, APB_DATA_WIDTH=32
            break;
        case IC_COMP_VERSION:
            value = 0x3230312A;
            break;
        case IC_COMP_TYPE:
            value = 0x44570140;
            break;
        case IC_SLV_DATA_NACK_ONLY:
            value = m_impl->slvDataNackOnly;
            break;
        default:
            qCWarning(emulatorLog) << "I2C read from unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

} // namespace picolab
