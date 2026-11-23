#pragma once

#include <QObject>
#include <cstdint>

namespace picolab {

class ResetsPeripheral : public QObject {
    Q_OBJECT

public:
    explicit ResetsPeripheral(QObject* parent = nullptr);
    ~ResetsPeripheral() override;

    void reset();

    // Register interface
    bool writeRegister(uint32_t offset, uint32_t value);
    bool readRegister(uint32_t offset, uint32_t& value);

    // RP2040 Resets register offsets (from hardware/regs/resets.h)
    static constexpr uint32_t RESET = 0x00;
    static constexpr uint32_t WDSEL = 0x04;
    static constexpr uint32_t RESET_DONE = 0x08;

    // Base address: 0x4000C000

private:
    struct InternalState;
    std::unique_ptr<InternalState> m_impl;
};

} // namespace picolab