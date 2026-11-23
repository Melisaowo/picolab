#pragma once

#include <QObject>
#include <cstdint>

namespace picolab {

class UartPeripheral : public QObject {
    Q_OBJECT

public:
    explicit UartPeripheral(QObject* parent = nullptr);
    ~UartPeripheral() override;

    void reset();

    // Register interface (memory-mapped)
    bool writeRegister(uint32_t offset, uint32_t value);
    bool readRegister(uint32_t offset, uint32_t& value);

    // PL011 UART register offsets
    static constexpr uint32_t UARTDR = 0x00;      // Data Register
    static constexpr uint32_t UARTRSR = 0x04;     // Receive Status Register / Error Clear Register
    static constexpr uint32_t UARTFR = 0x18;      // Flag Register
    static constexpr uint32_t UARTIBRD = 0x24;    // Integer Baud Rate Divisor
    static constexpr uint32_t UARTFBRD = 0x28;    // Fractional Baud Rate Divisor
    static constexpr uint32_t UARTLCR_H = 0x2C;   // Line Control Register
    static constexpr uint32_t UARTCR = 0x30;      // Control Register
    static constexpr uint32_t UARTIFLS = 0x34;    // Interrupt FIFO Level Select
    static constexpr uint32_t UARTIMSC = 0x38;    // Interrupt Mask Set/Clear
    static constexpr uint32_t UARTRIS = 0x3C;     // Raw Interrupt Status
    static constexpr uint32_t UARTMIS = 0x40;     // Masked Interrupt Status
    static constexpr uint32_t UARTICR = 0x44;     // Interrupt Clear Register
    static constexpr uint32_t UARTDMACR = 0x48;   // DMA Control Register
    static constexpr uint32_t UARTITCR = 0x80;    // Test Control Register
    static constexpr uint32_t UARTITIP = 0x84;    // Test Input Register
    static constexpr uint32_t UARTITOP = 0x88;    // Test Output Register
    static constexpr uint32_t UARTTDR = 0x8C;     // Test Data Register

    // UART base addresses
    static constexpr uint32_t UART0_BASE = 0x40034000;
    static constexpr uint32_t UART1_BASE = 0x40038000;

    // Flag register bits
    static constexpr uint32_t FR_TXFE = (1 << 7);  // TX FIFO Empty
    static constexpr uint32_t FR_RXFF = (1 << 6);  // RX FIFO Full
    static constexpr uint32_t FR_TXFF = (1 << 5);  // TX FIFO Full
    static constexpr uint32_t FR_RXFE = (1 << 4);  // RX FIFO Empty
    static constexpr uint32_t FR_BUSY = (1 << 3);  // UART Busy
    static constexpr uint32_t FR_CTS  = (1 << 0);  // Clear To Send

    // Control register bits
    static constexpr uint32_t CR_UARTEN = (1 << 0);   // UART Enable
    static constexpr uint32_t CR_TXE = (1 << 8);      // TX Enable
    static constexpr uint32_t CR_RXE = (1 << 9);      // RX Enable

private:
    struct InternalState;
    std::unique_ptr<InternalState> m_impl;
};

} // namespace picolab