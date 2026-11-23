#include "clocks.h"
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

struct ClocksPeripheral::InternalState {
    // Clock registers - simplified emulation
    uint32_t clkRefCtrl = 0x00000001;  // clk_ref running from XOSC (default)
    uint32_t clkRefDiv = 0x00010000;   // div = 1
    uint32_t clkRefSelected = 0x00000001;

    uint32_t clkSysCtrl = 0x00000001;  // clk_sys from clk_ref
    uint32_t clkSysDiv = 0x00010000;   // div = 1
    uint32_t clkSysSelected = 0x00000001;

    uint32_t clkPeriCtrl = 0x00000001; // clk_peri from clk_sys
    uint32_t clkPeriDiv = 0x00010000;  // div = 1
    uint32_t clkPeriSelected = 0x00000001;

    uint32_t clkUsbCtrl = 0x00000000;
    uint32_t clkUsbDiv = 0x00010000;
    uint32_t clkUsbSelected = 0x00000000;

    uint32_t clkAdcCtrl = 0x00000000;
    uint32_t clkAdcDiv = 0x00010000;
    uint32_t clkAdcSelected = 0x00000000;

    uint32_t clkRtcCtrl = 0x00000000;
    uint32_t clkRtcDiv = 0x00010000;
    uint32_t clkRtcSelected = 0x00000000;

    uint32_t clkGpoutCtrl[4] = {0, 0, 0, 0};
    uint32_t clkGpoutDiv[4] = {0x00010000, 0x00010000, 0x00010000, 0x00010000};

    uint32_t ints = 0;
    uint32_t inte = 0;
    uint32_t intf = 0;
};

ClocksPeripheral::ClocksPeripheral(QObject* parent)
    : QObject(parent), m_impl(std::make_unique<InternalState>()) {
}

ClocksPeripheral::~ClocksPeripheral() = default;

void ClocksPeripheral::reset() {
    m_impl->clkRefCtrl = 0x00000001;
    m_impl->clkRefDiv = 0x00010000;
    m_impl->clkRefSelected = 0x00000001;
    m_impl->clkSysCtrl = 0x00000001;
    m_impl->clkSysDiv = 0x00010000;
    m_impl->clkSysSelected = 0x00000001;
    m_impl->clkPeriCtrl = 0x00000001;
    m_impl->clkPeriDiv = 0x00010000;
    m_impl->clkPeriSelected = 0x00000001;
    m_impl->clkUsbCtrl = 0x00000000;
    m_impl->clkUsbDiv = 0x00010000;
    m_impl->clkUsbSelected = 0x00000000;
    m_impl->clkAdcCtrl = 0x00000000;
    m_impl->clkAdcDiv = 0x00010000;
    m_impl->clkAdcSelected = 0x00000000;
    m_impl->clkRtcCtrl = 0x00000000;
    m_impl->clkRtcDiv = 0x00010000;
    m_impl->clkRtcSelected = 0x00000000;
    for (int i = 0; i < 4; ++i) {
        m_impl->clkGpoutCtrl[i] = 0;
        m_impl->clkGpoutDiv[i] = 0x00010000;
    }
    m_impl->ints = 0;
    m_impl->inte = 0;
    m_impl->intf = 0;
}

bool ClocksPeripheral::writeRegister(uint32_t offset, uint32_t value) {
    qCDebug(emulatorLog) << "CLOCKS WRITE: offset=0x" << QString::number(offset, 16) << " value=0x" << QString::number(value, 16);
    switch (offset) {
        case CLK_GPOUT0_CTRL:
        case CLK_GPOUT1_CTRL:
        case CLK_GPOUT2_CTRL:
        case CLK_GPOUT3_CTRL: {
            int idx = (offset - CLK_GPOUT0_CTRL) / 8;
            if (idx >= 0 && idx < 4) {
                m_impl->clkGpoutCtrl[idx] = value;
            }
            break;
        }
        case CLK_GPOUT0_DIV:
        case CLK_GPOUT1_DIV:
        case CLK_GPOUT2_DIV:
        case CLK_GPOUT3_DIV: {
            int idx = (offset - CLK_GPOUT0_DIV) / 8;
            if (idx >= 0 && idx < 4) {
                m_impl->clkGpoutDiv[idx] = value;
            }
            break;
        }
        case CLK_REF_CTRL:
            m_impl->clkRefCtrl = value;
            break;
        case CLK_REF_DIV:
            m_impl->clkRefDiv = value;
            break;
        case CLK_SYS_CTRL:
            m_impl->clkSysCtrl = value;
            break;
        case CLK_SYS_DIV:
            m_impl->clkSysDiv = value;
            break;
        case CLK_PERI_CTRL:
            m_impl->clkPeriCtrl = value;
            break;
        case CLK_PERI_DIV:
            m_impl->clkPeriDiv = value;
            break;
        case CLK_USB_CTRL:
            m_impl->clkUsbCtrl = value;
            break;
        case CLK_USB_DIV:
            m_impl->clkUsbDiv = value;
            break;
        case CLK_ADC_CTRL:
            m_impl->clkAdcCtrl = value;
            break;
        case CLK_ADC_DIV:
            m_impl->clkAdcDiv = value;
            break;
        case CLK_RTC_CTRL:
            m_impl->clkRtcCtrl = value;
            break;
        case CLK_RTC_DIV:
            m_impl->clkRtcDiv = value;
            break;
        case INTE:
            m_impl->inte = value;
            break;
        case INTS_CLR:
            m_impl->ints &= ~value;
            m_impl->intf &= ~value;
            break;
        default:
            qCWarning(emulatorLog) << "Clocks write to unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

bool ClocksPeripheral::readRegister(uint32_t offset, uint32_t& value) {
    qCDebug(emulatorLog) << "CLOCKS READ: offset=0x" << QString::number(offset, 16);
    switch (offset) {
        case CLK_GPOUT0_CTRL:
        case CLK_GPOUT1_CTRL:
        case CLK_GPOUT2_CTRL:
        case CLK_GPOUT3_CTRL: {
            int idx = (offset - CLK_GPOUT0_CTRL) / 8;
            if (idx >= 0 && idx < 4) {
                value = m_impl->clkGpoutCtrl[idx] | 0x1;
            } else {
                value = 0x1;
            }
            break;
        }
        case CLK_GPOUT0_DIV:
        case CLK_GPOUT1_DIV:
        case CLK_GPOUT2_DIV:
        case CLK_GPOUT3_DIV: {
            int idx = (offset - CLK_GPOUT0_DIV) / 8;
            if (idx >= 0 && idx < 4) {
                value = m_impl->clkGpoutDiv[idx] | 0x1;
            } else {
                value = 0x1;
            }
            break;
        }
        case CLK_REF_CTRL:
            value = m_impl->clkRefCtrl | 0x1;
            break;
        case CLK_REF_DIV:
            value = m_impl->clkRefDiv | 0x1;
            break;
        case CLK_REF_SELECTED:
            value = m_impl->clkRefSelected | 0x1;
            break;
        case CLK_SYS_CTRL:
            value = m_impl->clkSysCtrl | 0x1;
            break;
        case CLK_SYS_DIV:
            value = m_impl->clkSysDiv | 0x1;
            break;
        case CLK_SYS_SELECTED:
            value = m_impl->clkSysSelected | 0x1;
            break;
        case CLK_PERI_CTRL:
            value = m_impl->clkPeriCtrl | 0x1;
            break;
        case CLK_PERI_DIV:
            value = m_impl->clkPeriDiv | 0x1;
            break;
        case CLK_PERI_SELECTED:
            value = m_impl->clkPeriSelected | 0x1;
            break;
        case CLK_USB_CTRL:
            value = m_impl->clkUsbCtrl | 0x1;
            break;
        case CLK_USB_DIV:
            value = m_impl->clkUsbDiv | 0x1;
            break;
        case CLK_USB_SELECTED:
            value = m_impl->clkUsbSelected | 0x1;
            break;
        case CLK_ADC_CTRL:
            value = m_impl->clkAdcCtrl | 0x1;
            break;
        case CLK_ADC_DIV:
            value = m_impl->clkAdcDiv | 0x1;
            break;
        case CLK_ADC_SELECTED:
            value = m_impl->clkAdcSelected | 0x1;
            break;
        case CLK_RTC_CTRL:
            value = m_impl->clkRtcCtrl | 0x1;
            break;
        case CLK_RTC_DIV:
            value = m_impl->clkRtcDiv | 0x1;
            break;
        case CLK_RTC_SELECTED:
            value = m_impl->clkRtcSelected | 0x1;
            break;
        case INTS:
            value = m_impl->ints;
            break;
        case INTE:
            value = m_impl->inte;
            break;
        case INTF:
            value = m_impl->intf;
            break;
        case INTS_CLR:
            value = 0;
            break;
        default:
            value = 0x1;
            qCWarning(emulatorLog) << "Clocks read from unhandled register: 0x" << QString::number(offset, 16) << " returning default 0x1";
            break;
    }
    return true;
}

} // namespace picolab