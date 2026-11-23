#include "i2c_bus.h"
#include <QLoggingCategory>
#include <algorithm>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

struct I2CBus::InternalState {
    std::vector<Device> devices;
};

I2CBus::I2CBus(QObject* parent)
    : QObject(parent), m_impl(std::make_unique<InternalState>()) {
}

I2CBus::~I2CBus() = default;

void I2CBus::reset() {
    m_impl->devices.clear();
}

void I2CBus::addDevice(const Device& device) {
    // Remove any existing device at this address
    removeDevice(device.address);
    m_impl->devices.push_back(device);
    qCDebug(emulatorLog) << "I2CBus: added device at address 0x" << QString::number(device.address, 16);
}

void I2CBus::removeDevice(uint8_t address) {
    auto it = std::find_if(m_impl->devices.begin(), m_impl->devices.end(),
                           [address](const Device& d) { return d.address == address; });
    if (it != m_impl->devices.end()) {
        m_impl->devices.erase(it);
        qCDebug(emulatorLog) << "I2CBus: removed device at address 0x" << QString::number(address, 16);
    }
}

bool I2CBus::transaction(uint8_t address, bool isRead, uint8_t regAddr, uint8_t* data, size_t size) {
    auto it = std::find_if(m_impl->devices.begin(), m_impl->devices.end(),
                           [address](const Device& d) { return d.address == address; });

    if (it != m_impl->devices.end() && it->transaction) {
        return it->transaction(isRead, regAddr, data, size);
    }

    qCWarning(emulatorLog) << "I2CBus: no device at address 0x" << QString::number(address, 16);
    return false;
}

std::vector<uint8_t> I2CBus::scan() {
    std::vector<uint8_t> found;
    for (const auto& device : m_impl->devices) {
        found.push_back(device.address);
    }
    return found;
}

} // namespace picolab