#include "clocks.h"
#include <QLoggingCategory>
#include <array>

Q_LOGGING_CATEGORY(clocksLog, "picolab.clocks") // avoid unused warnings

namespace picolab {

namespace {
constexpr size_t kNumRegs = ClocksPeripheral::REG_SIZE / 4;

// The glitchless muxes (CLK_REF, CLK_SYS) select their source with the low
// bits of CTRL and expose the switch in SELECTED. The SDK writes CTRL.SRC and
// then spins on SELECTED, so SELECTED must track CTRL immediately.
constexpr uint32_t kRefCtrl = ClocksPeripheral::CLK_REF_CTRL;
constexpr uint32_t kSysCtrl = ClocksPeripheral::CLK_SYS_CTRL;
} // namespace

struct ClocksPeripheral::InternalState {
    std::array<uint32_t, kNumRegs> regs{}; // plain register file
    uint32_t ints = 0;
};

ClocksPeripheral::ClocksPeripheral(QObject* parent)
    : QObject(parent), m_impl(std::make_unique<InternalState>()) {
    reset();
}

ClocksPeripheral::~ClocksPeripheral() = default;

void ClocksPeripheral::reset() {
    m_impl->regs.fill(0);
    // Power-on defaults: clk_ref from ROSC (src=0), clk_sys from clk_ref (src=0)
    m_impl->regs[CLK_REF_CTRL / 4] = 0x00000000;
    m_impl->regs[CLK_REF_DIV / 4] = 0x00010000;
    m_impl->regs[CLK_REF_SELECTED / 4] = 0x00000001;
    m_impl->regs[CLK_SYS_CTRL / 4] = 0x00000000;
    m_impl->regs[CLK_SYS_DIV / 4] = 0x00010000;
    m_impl->regs[CLK_SYS_SELECTED / 4] = 0x00000001;
    m_impl->regs[CLK_PERI_SELECTED / 4] = 0x00000001;
    m_impl->regs[CLK_USB_SELECTED / 4] = 0x00000001;
    m_impl->regs[CLK_ADC_SELECTED / 4] = 0x00000001;
    m_impl->regs[CLK_RTC_SELECTED / 4] = 0x00000001;
    for (int g = 0; g < 4; ++g) {
        m_impl->regs[(CLK_GPOUT0_SELECTED + g * 12) / 4] = 0x00000001;
        m_impl->regs[(CLK_GPOUT0_DIV + g * 12) / 4] = 0x00010000;
    }
    m_impl->ints = 0;
}

bool ClocksPeripheral::writeRegister(uint32_t offset, uint32_t value) {
    if (offset >= REG_SIZE) return false;

    // SELECTED registers are read-only
    auto isSelectedReg = [](uint32_t off) {
        switch (off) {
            case CLK_GPOUT0_SELECTED: case CLK_GPOUT1_SELECTED:
            case CLK_GPOUT2_SELECTED: case CLK_GPOUT3_SELECTED:
            case CLK_REF_SELECTED: case CLK_SYS_SELECTED:
            case CLK_PERI_SELECTED: case CLK_USB_SELECTED:
            case CLK_ADC_SELECTED: case CLK_RTC_SELECTED:
                return true;
            default:
                return false;
        }
    };
    if (isSelectedReg(offset)) return true;

    m_impl->regs[offset / 4] = value;

    // Glitchless mux switch: SELECTED follows CTRL.SRC instantly
    if (offset == kRefCtrl) {
        m_impl->regs[CLK_REF_SELECTED / 4] = 1u << (value & 0x3u);
    } else if (offset == kSysCtrl) {
        m_impl->regs[CLK_SYS_SELECTED / 4] = 1u << (value & 0x3u);
    } else if (offset == INTF) {
        m_impl->ints |= value;
    }
    return true;
}

bool ClocksPeripheral::readRegister(uint32_t offset, uint32_t& value) {
    if (offset >= REG_SIZE) return false;

    switch (offset) {
        case CLK_SYS_RESUS_STATUS:
            value = 0; // no resus event
            return true;
        case FC0_REF_KHZ ... FC0_RESULT: // frequency counter idle
            value = 0;
            return true;
        case INTR:
            value = m_impl->ints;
            return true;
        case INTE:
        case INTF:
        case INTS:
            value = m_impl->ints;
            return true;
        default:
            break;
    }

    value = m_impl->regs[offset / 4];
    // DIV registers: the fractional part is ignored but the integer part
    // reads back as written; SEL-type fields read as stored.
    return true;
}

} // namespace picolab
