#pragma once

#include <QObject>
#include <cstdint>

namespace picolab {

class ClocksPeripheral : public QObject {
    Q_OBJECT

public:
    explicit ClocksPeripheral(QObject* parent = nullptr);
    ~ClocksPeripheral() override;

    void reset();

    // Register interface
    bool writeRegister(uint32_t offset, uint32_t value);
    bool readRegister(uint32_t offset, uint32_t& value);

    // RP2040 Clocks register offsets (from hardware/regs/clocks.h)
    static constexpr uint32_t CLK_GPOUT0_CTRL = 0x00;
    static constexpr uint32_t CLK_GPOUT0_DIV = 0x04;
    static constexpr uint32_t CLK_GPOUT1_CTRL = 0x08;
    static constexpr uint32_t CLK_GPOUT1_DIV = 0x0C;
    static constexpr uint32_t CLK_GPOUT2_CTRL = 0x10;
    static constexpr uint32_t CLK_GPOUT2_DIV = 0x14;
    static constexpr uint32_t CLK_GPOUT3_CTRL = 0x18;
    static constexpr uint32_t CLK_GPOUT3_DIV = 0x1C;
    static constexpr uint32_t CLK_REF_CTRL = 0x20;
    static constexpr uint32_t CLK_REF_DIV = 0x24;
    static constexpr uint32_t CLK_REF_SELECTED = 0x28;
    static constexpr uint32_t CLK_SYS_CTRL = 0x2C;
    static constexpr uint32_t CLK_SYS_DIV = 0x30;
    static constexpr uint32_t CLK_SYS_SELECTED = 0x34;
    static constexpr uint32_t CLK_PERI_CTRL = 0x38;
    static constexpr uint32_t CLK_PERI_DIV = 0x3C;
    static constexpr uint32_t CLK_PERI_SELECTED = 0x40;
    static constexpr uint32_t CLK_USB_CTRL = 0x44;
    static constexpr uint32_t CLK_USB_DIV = 0x48;
    static constexpr uint32_t CLK_USB_SELECTED = 0x4C;
    static constexpr uint32_t CLK_ADC_CTRL = 0x50;
    static constexpr uint32_t CLK_ADC_DIV = 0x54;
    static constexpr uint32_t CLK_ADC_SELECTED = 0x58;
    static constexpr uint32_t CLK_RTC_CTRL = 0x5C;
    static constexpr uint32_t CLK_RTC_DIV = 0x60;
    static constexpr uint32_t CLK_RTC_SELECTED = 0x64;
    static constexpr uint32_t INTS = 0x68;
    static constexpr uint32_t INTE = 0x6C;
    static constexpr uint32_t INTF = 0x70;
    static constexpr uint32_t INTS_CLR = 0x74;

    // Base address: 0x40008000

private:
    struct InternalState;
    std::unique_ptr<InternalState> m_impl;
};

} // namespace picolab