#include "uart.h"
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

struct UartPeripheral::InternalState {
    uint32_t dr = 0;        // Data register
    uint32_t rsr = 0;       // Receive status / Error clear
    uint32_t fr = FR_TXFE | FR_RXFE;  // Flag register - TX empty, RX empty
    uint32_t ibrd = 0;      // Integer baud rate divisor
    uint32_t fbrd = 0;      // Fractional baud rate divisor
    uint32_t lcr_h = 0;     // Line control
    uint32_t cr = 0;        // Control register
    uint32_t ifls = 0x12;   // Interrupt FIFO level select
    uint32_t imsc = 0;      // Interrupt mask set/clear
    uint32_t ris = 0;       // Raw interrupt status
    uint32_t mis = 0;       // Masked interrupt status
    uint32_t icr = 0;       // Interrupt clear
    uint32_t dmacr = 0;     // DMA control
    uint32_t itcr = 0;      // Test control
    uint32_t itip = 0;      // Test input
    uint32_t itop = 0;      // Test output
    uint32_t tdr = 0;       // Test data
};

UartPeripheral::UartPeripheral(QObject* parent)
    : QObject(parent), m_impl(std::make_unique<InternalState>()) {
}

UartPeripheral::~UartPeripheral() = default;

void UartPeripheral::reset() {
    m_impl->dr = 0;
    m_impl->rsr = 0;
    m_impl->fr = FR_TXFE | FR_RXFE;
    m_impl->ibrd = 0;
    m_impl->fbrd = 0;
    m_impl->lcr_h = 0;
    m_impl->cr = 0;
    m_impl->ifls = 0x12;
    m_impl->imsc = 0;
    m_impl->ris = 0;
    m_impl->mis = 0;
    m_impl->icr = 0;
    m_impl->dmacr = 0;
    m_impl->itcr = 0;
    m_impl->itip = 0;
    m_impl->itop = 0;
    m_impl->tdr = 0;
}

bool UartPeripheral::writeRegister(uint32_t offset, uint32_t value) {
    switch (offset) {
        case UARTDR:
            m_impl->dr = value & 0xFF;
            break;
        case UARTRSR:
            // Error clear register - writing clears errors
            m_impl->rsr = 0;
            break;
        case UARTIBRD:
            m_impl->ibrd = value & 0xFFFF;
            break;
        case UARTFBRD:
            m_impl->fbrd = value & 0x3F;
            break;
        case UARTLCR_H:
            m_impl->lcr_h = value & 0xFF;
            break;
        case UARTCR:
            m_impl->cr = value & 0x1FFF;
            // Update flag register based on control
            if (value & CR_UARTEN) {
                m_impl->fr |= FR_TXFE;  // TX FIFO empty when enabled
            } else {
                m_impl->fr &= ~FR_TXFE;
            }
            break;
        case UARTIFLS:
            m_impl->ifls = value & 0x3F;
            break;
        case UARTIMSC:
            m_impl->imsc = value & 0x7FF;
            break;
        case UARTICR:
            // Clear interrupts
            m_impl->ris &= ~value;
            m_impl->mis &= ~value;
            break;
        case UARTDMACR:
            m_impl->dmacr = value & 0x3;
            break;
        case UARTITCR:
            m_impl->itcr = value & 0x3;
            break;
        case UARTITIP:
            m_impl->itip = value & 0xFF;
            break;
        case UARTITOP:
            m_impl->itop = value & 0xFF;
            break;
        case UARTTDR:
            m_impl->tdr = value & 0xFF;
            break;
        default:
            qCWarning(emulatorLog) << "UART write to unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

bool UartPeripheral::readRegister(uint32_t offset, uint32_t& value) {
    switch (offset) {
        case UARTDR:
            value = m_impl->dr;
            break;
        case UARTRSR:
            value = m_impl->rsr;
            break;
        case UARTFR:
            // Always return TXFE=1 (ready to transmit) and RXFE=1 (no data)
            value = m_impl->fr | FR_TXFE | FR_RXFE;
            break;
        case UARTIBRD:
            value = m_impl->ibrd;
            break;
        case UARTFBRD:
            value = m_impl->fbrd;
            break;
        case UARTLCR_H:
            value = m_impl->lcr_h;
            break;
        case UARTCR:
            value = m_impl->cr;
            break;
        case UARTIFLS:
            value = m_impl->ifls;
            break;
        case UARTIMSC:
            value = m_impl->imsc;
            break;
        case UARTRIS:
            value = m_impl->ris;
            break;
        case UARTMIS:
            value = m_impl->mis;
            break;
        case UARTICR:
            value = 0;  // Read as 0
            break;
        case UARTDMACR:
            value = m_impl->dmacr;
            break;
        case UARTITCR:
            value = m_impl->itcr;
            break;
        case UARTITIP:
            value = m_impl->itip;
            break;
        case UARTITOP:
            value = m_impl->itop;
            break;
        case UARTTDR:
            value = m_impl->tdr;
            break;
        default:
            qCWarning(emulatorLog) << "UART read from unknown register: 0x" << QString::number(offset, 16);
            return false;
    }
    return true;
}

} // namespace picolab