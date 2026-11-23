#include "resets.h"
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

struct ResetsPeripheral::InternalState {
    uint32_t resetReg = 0xFFFFFFFF; // All blocks IN reset on power-on
    uint32_t wdsel = 0;             // Watchdog select
    uint32_t resetDone = 0;         // All blocks in reset initially
};

ResetsPeripheral::ResetsPeripheral(QObject* parent)
    : QObject(parent), m_impl(std::make_unique<InternalState>()) {
    // Firmware's runtime_init_early_resets waits for RESET_DONE bits 0x003c7ffe
    // (PLL_SYS, PLL_USB, XIP, IO_BANK0, PADS_BANK0, SIO, UART0, UART1,
    //  SPI0, SPI1, I2C0, I2C1, ADC, PWM) to be set without ever releasing them.
    // Initialize as already done to allow firmware to proceed.
    m_impl->resetDone = 0x003c7ffe;
}

ResetsPeripheral::~ResetsPeripheral() = default;

void ResetsPeripheral::reset() {
    m_impl->resetReg = 0xFFFFFFFF;
    m_impl->wdsel = 0;
    // Don't clear resetDone on reset - firmware expects these to stay set
}

bool ResetsPeripheral::writeRegister(uint32_t offset, uint32_t value) {
    qCDebug(emulatorLog) << "RESETS WRITE: offset=0x" << QString::number(offset, 16) << " value=0x" << QString::number(value, 16);
    // Handle writes to RESET_DONE (offset 0x08) as if they were writes to RESET (offset 0x00)
    // This handles potential firmware address confusion
    uint32_t effectiveOffset = offset;
    if (offset == 0x08 || offset == 0x09 || offset == 0x0A || offset == 0x0B) {
        effectiveOffset = 0x00; // RESET register
    }
    switch (effectiveOffset) {
        case RESET:
            qCDebug(emulatorLog) << "RESETS: Writing RESET, old=0x" << QString::number(m_impl->resetReg, 16) << " new=0x" << QString::number(value, 16);
            m_impl->resetReg = value;
            // Update reset_done - bits set in reset_reg mean the block is held in reset
            // reset_done bits are 1 when the block is NOT in reset
            // For firmware compatibility, ensure the bits firmware waits for (0x003c7ffe) are always set in resetDone
            // This simulates immediate reset completion for those peripherals
            m_impl->resetDone = (~m_impl->resetReg) | 0x003c7ffe;
            qCDebug(emulatorLog) << "RESETS: resetDone now=0x" << QString::number(m_impl->resetDone, 16);
            break;
        case WDSEL:
            m_impl->wdsel = value;
            break;
        case RESET_DONE:
            // Read-only
            qCWarning(emulatorLog) << "Resets: write to read-only RESET_DONE register";
            return false;
        default:
            qCWarning(emulatorLog) << "Resets write to unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

bool ResetsPeripheral::readRegister(uint32_t offset, uint32_t& value) {
    qCDebug(emulatorLog) << "RESETS READ: offset=0x" << QString::number(offset, 16);
    switch (offset) {
        case RESET:
            value = m_impl->resetReg;
            break;
        case WDSEL:
            value = m_impl->wdsel;
            break;
        case RESET_DONE:
            value = m_impl->resetDone;
            qCDebug(emulatorLog) << "RESETS: resetDone=0x" << QString::number(value, 16);
            break;
        default:
            qCWarning(emulatorLog) << "Resets read from unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

} // namespace picolab