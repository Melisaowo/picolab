#include "resets.h"
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

namespace {
constexpr uint32_t kResetMask = 0x01FFFFFF;
}

struct ResetsPeripheral::InternalState {
    uint32_t resetReg = kResetMask;
    uint32_t wdsel = 0;             // Watchdog select
};

ResetsPeripheral::ResetsPeripheral(QObject* parent)
    : QObject(parent), m_impl(std::make_unique<InternalState>()) {}

ResetsPeripheral::~ResetsPeripheral() = default;

void ResetsPeripheral::reset() {
    m_impl->resetReg = kResetMask;
    m_impl->wdsel = 0;
}

bool ResetsPeripheral::writeRegister(uint32_t offset, uint32_t value) {
    qCDebug(emulatorLog) << "RESETS WRITE: offset=0x" << QString::number(offset, 16) << " value=0x" << QString::number(value, 16);
    switch (offset) {
        case RESET:
            qCDebug(emulatorLog) << "RESETS: Writing RESET, old=0x" << QString::number(m_impl->resetReg, 16) << " new=0x" << QString::number(value, 16);
            m_impl->resetReg = value & kResetMask;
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
            value = ~m_impl->resetReg & kResetMask;
            break;
        default:
            qCWarning(emulatorLog) << "Resets read from unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

} // namespace picolab
