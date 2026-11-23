#pragma once

#include <QObject>
#include <cstdint>
#include <vector>
#include <functional>
#include <string>

namespace picolab {

class I2CBus : public QObject {
    Q_OBJECT

public:
    struct Device {
        uint8_t address = 0;
        std::function<bool(bool, uint8_t, uint8_t*, size_t)> transaction;
    };

    explicit I2CBus(QObject* parent = nullptr);
    ~I2CBus() override;

    void reset();

    void addDevice(const Device& device);
    void removeDevice(uint8_t address);

    // Perform an I2C transaction
    // Returns true if a device responded
    bool transaction(uint8_t address, bool isRead, uint8_t regAddr, uint8_t* data, size_t size);

    // Scan for devices on the bus
    std::vector<uint8_t> scan();

private:
    struct InternalState;
    std::unique_ptr<InternalState> m_impl;
};

} // namespace picolab