#pragma once

#include <QObject>
#include <cstdint>
#include <array>

namespace picolab {

class Spi : public QObject {
    Q_OBJECT

public:
    static constexpr uint32_t SPI0_BASE = 0x4003C000;
    static constexpr uint32_t SPI1_BASE = 0x40040000;

    enum class Mode {
        Master = 0,
        Slave = 1
    };

    struct Config {
        Mode mode = Mode::Master;
        uint32_t baudrate = 1000000;
        uint8_t bits = 8;
        uint8_t cpol = 0;
        uint8_t cpha = 0;
        uint8_t lsbFirst = 0;
    };

    explicit Spi(QObject* parent = nullptr);
    ~Spi() override;

    void reset();

    // Configuration
    void setConfig(int spiNum, const Config& config);
    Config config(int spiNum) const;

    // Data transfer
    void write(int spiNum, const uint8_t* data, size_t len);
    void read(int spiNum, uint8_t* data, size_t len);
    void transfer(int spiNum, const uint8_t* txData, uint8_t* rxData, size_t len);

    // FIFO status
    bool isTxEmpty(int spiNum) const;
    bool isRxFull(int spiNum) const;
    bool isBusy(int spiNum) const;

    // Interrupts
    uint32_t irqStatus(int spiNum) const;
    void clearIrq(int spiNum, uint32_t mask);
    void setIrqEnabled(int spiNum, uint32_t mask, bool enabled);

    // Register interface (memory-mapped)
    bool writeRegister(uint32_t addr, uint32_t value);
    bool readRegister(uint32_t addr, uint32_t& value);

    // RP2040 SPI register offsets (SSI from Synopsys DesignWare)
    static constexpr uint32_t SPI_CR0 = 0x00;      // Control Register 0
    static constexpr uint32_t SPI_CR1 = 0x04;      // Control Register 1
    static constexpr uint32_t SPI_DR = 0x08;       // Data Register
    static constexpr uint32_t SPI_SR = 0x0C;       // Status Register
    static constexpr uint32_t SPI_CPSR = 0x10;     // Clock Prescale Register
    static constexpr uint32_t SPI_IMSC = 0x14;     // Interrupt Mask Set/Clear
    static constexpr uint32_t SPI_RIS = 0x18;      // Raw Interrupt Status
    static constexpr uint32_t SPI_MIS = 0x1C;      // Masked Interrupt Status
    static constexpr uint32_t SPI_ICR = 0x20;      // Interrupt Clear Register
    static constexpr uint32_t SPI_DMACR = 0x24;    // DMA Control Register

    // Status register bits
    static constexpr uint32_t SR_TFE = (1 << 0);  // TX FIFO Empty
    static constexpr uint32_t SR_TNF = (1 << 1);  // TX FIFO Not Full
    static constexpr uint32_t SR_RNE = (1 << 2);  // RX FIFO Not Empty
    static constexpr uint32_t SR_RFF = (1 << 3);  // RX FIFO Full
    static constexpr uint32_t SR_BSY = (1 << 4);  // Busy

    // CR0 bits
    static constexpr uint32_t CR0_DSS_MASK = 0xF;   // Data Size Select (4-16 bits)
    static constexpr uint32_t CR0_FRF_MASK = 0x30;  // Frame Format (00=SPI, 01=SSP, 10=Microwire)
    static constexpr uint32_t CR0_SPO = (1 << 6);   // Clock Polarity
    static constexpr uint32_t CR0_SPH = (1 << 7);   // Clock Phase
    static constexpr uint32_t CR0_SCR_MASK = 0xFF00; // Serial Clock Rate

    // CR1 bits
    static constexpr uint32_t CR1_LBM = (1 << 0);   // Loopback Mode
    static constexpr uint32_t CR1_SSE = (1 << 1);   // SSP Enable
    static constexpr uint32_t CR1_MS = (1 << 2);    // Master/Slave
    static constexpr uint32_t CR1_SOD = (1 << 3);   // Slave Output Disable

    // RIS register bits (Synopsys DW_SSI)
    static constexpr uint32_t RIS_RORRIS = (1 << 0);  // Receive Overrun
    static constexpr uint32_t RIS_RTRIS = (1 << 1);   // Receive Timeout
    static constexpr uint32_t RIS_RXRIS = (1 << 2);   // RX FIFO >= half full
    static constexpr uint32_t RIS_TXRIS = (1 << 3);   // TX FIFO <= half empty

signals:
    void dataTransferred(int spiNum, const QByteArray& txData, const QByteArray& rxData);
    void irqTriggered(int spiNum, uint32_t status);

private:
    void updateRis(int spiNum);
    void updateSr(int spiNum);

    struct SpiState {
        Config config;
        uint32_t cr0 = 0;
        uint32_t cr1 = 0;
        uint32_t cpsr = 0;
        uint32_t imsc = 0;
        uint32_t ris = 0;
        uint32_t mis = 0;
        uint32_t dmacr = 0;

        std::array<uint8_t, 8> txFifo = {};  // 8 entries
        std::array<uint8_t, 8> rxFifo = {};
        uint32_t txHead = 0, txTail = 0, txCount = 0;
        uint32_t rxHead = 0, rxTail = 0, rxCount = 0;
    };

    std::array<SpiState, 2> m_spi;
};

} // namespace picolab