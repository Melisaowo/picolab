#pragma once

#include <QObject>
#include <cstdint>
#include <array>

namespace picolab {

class Dma : public QObject {
    Q_OBJECT

public:
    static constexpr uint32_t DMA_BASE = 0x50000000;
    static constexpr int NUM_CHANNELS = 12;

    enum class Trigger {
        TIMER_0 = 0x0,
        TIMER_1 = 0x1,
        TIMER_2 = 0x2,
        TIMER_3 = 0x3,
        PWM_WRAP_0 = 0x4,
        PWM_WRAP_1 = 0x5,
        PWM_WRAP_2 = 0x6,
        PWM_WRAP_3 = 0x7,
        PWM_WRAP_4 = 0x8,
        PWM_WRAP_5 = 0x9,
        PWM_WRAP_6 = 0xA,
        PWM_WRAP_7 = 0xB,
        SPI0_TX = 0xC,
        SPI0_RX = 0xD,
        SPI1_TX = 0xE,
        SPI1_RX = 0xF,
        UART0_TX = 0x10,
        UART0_RX = 0x11,
        UART1_TX = 0x12,
        UART1_RX = 0x13,
        ADC = 0x14,
        I2C0_TX = 0x15,
        I2C0_RX = 0x16,
        I2C1_TX = 0x17,
        I2C1_RX = 0x18,
        PERMANENT = 0x3F
    };

    struct ChannelConfig {
        uint32_t readAddr = 0;
        uint32_t writeAddr = 0;
        uint32_t transferCount = 0;
        uint32_t ctrlTrig = 0;
        uint32_t ctrl = 0;
        uint32_t aliasCtrl = 0;
        bool busy = false;
    };

    explicit Dma(QObject* parent = nullptr);
    ~Dma() override;

    void reset();

    // Channel control
    void setChannelConfig(int ch, uint32_t readAddr, uint32_t writeAddr, uint32_t count, uint32_t ctrl);
    void startChannel(int ch);
    void stopChannel(int ch);
    bool isChannelBusy(int ch) const;

    // Simulate transfer (for testing)
    void simulateTransfer(int ch, uint8_t* memory);

    // Interrupts
    uint32_t irqStatus() const;
    void clearIrq(uint32_t mask);
    void setIrqEnabled(uint32_t mask, bool enabled);

    // Register interface (memory-mapped)
    bool writeRegister(uint32_t offset, uint32_t value);
    bool readRegister(uint32_t offset, uint32_t& value);

    // RP2040 DMA register offsets
    static constexpr uint32_t CH0_READ_ADDR = 0x000;
    static constexpr uint32_t CH0_WRITE_ADDR = 0x004;
    static constexpr uint32_t CH0_TRANS_COUNT = 0x008;
    static constexpr uint32_t CH0_CTRL_TRIG = 0x00C;
    static constexpr uint32_t CH0_AL1_CTRL = 0x010;
    static constexpr uint32_t CH0_AL1_READ_ADDR = 0x014;
    static constexpr uint32_t CH0_AL1_WRITE_ADDR = 0x018;
    static constexpr uint32_t CH0_AL1_TRANS_COUNT_TRIG = 0x01C;
    static constexpr uint32_t CH0_AL2_CTRL = 0x020;
    static constexpr uint32_t CH0_AL2_READ_ADDR = 0x024;
    static constexpr uint32_t CH0_AL2_WRITE_ADDR = 0x028;
    static constexpr uint32_t CH0_AL2_TRANS_COUNT_TRIG = 0x02C;
    static constexpr uint32_t CH0_AL3_CTRL = 0x030;
    static constexpr uint32_t CH0_AL3_READ_ADDR = 0x034;
    static constexpr uint32_t CH0_AL3_WRITE_ADDR = 0x038;
    static constexpr uint32_t CH0_AL3_TRANS_COUNT_TRIG = 0x03C;

    static constexpr uint32_t CH_STRIDE = 0x40;

    // Global registers
    static constexpr uint32_t INTR0 = 0x400;
    static constexpr uint32_t INTE0 = 0x404;
    static constexpr uint32_t INTF0 = 0x408;
    static constexpr uint32_t INTS0 = 0x40C;
    static constexpr uint32_t INTS1 = 0x410;
    static constexpr uint32_t INTE1 = 0x414;
    static constexpr uint32_t INTF1 = 0x418;
    static constexpr uint32_t INTS2 = 0x41C;
    static constexpr uint32_t INTE2 = 0x420;
    static constexpr uint32_t INTF2 = 0x424;
    static constexpr uint32_t INTS3 = 0x428;
    static constexpr uint32_t INTE3 = 0x42C;
    static constexpr uint32_t INTF3 = 0x430;

    static constexpr uint32_t TIMER0 = 0x434;
    static constexpr uint32_t TIMER1 = 0x438;
    static constexpr uint32_t TIMER2 = 0x43C;
    static constexpr uint32_t TIMER3 = 0x440;

    static constexpr uint32_t SNIFF_CTRL = 0x444;
    static constexpr uint32_t SNIFF_DATA = 0x448;
    static constexpr uint32_t FIFO_LEVELS = 0x44C;
    static constexpr uint32_t ABORT = 0x450;

    // CTRL_TRIG bits
    static constexpr uint32_t CTRL_TRIG_EN = (1 << 0);
    static constexpr uint32_t CTRL_TRIG_HIGH_PRIORITY = (1 << 1);
    static constexpr uint32_t CTRL_TRIG_DATA_SIZE_MASK = 0x3 << 2;
    static constexpr uint32_t CTRL_TRIG_INCR_READ = (1 << 4);
    static constexpr uint32_t CTRL_TRIG_INCR_WRITE = (1 << 5);
    static constexpr uint32_t CTRL_TRIG_RING_SEL = (1 << 6);
    static constexpr uint32_t CTRL_TRIG_RING_SIZE_MASK = 0xF << 7;
    static constexpr uint32_t CTRL_TRIG_WAIT_FOR_WR = (1 << 11);
    static constexpr uint32_t CTRL_TRIG_TREQ_SEL_MASK = 0x3F << 12;
    static constexpr uint32_t CTRL_TRIG_CHAIN_TO_MASK = 0xF << 18;
    static constexpr uint32_t CTRL_TRIG_RING_READ = (1 << 22);
    static constexpr uint32_t CTRL_TRIG_RING_WRITE = (1 << 23);
    static constexpr uint32_t CTRL_TRIG_BUSY = (1 << 24);
    static constexpr uint32_t CTRL_TRIG_IRQ_QUIET = (1 << 25);
    static constexpr uint32_t CTRL_TRIG_AHB_ERROR = (1 << 26);
    static constexpr uint32_t CTRL_TRIG_READ_ERROR = (1 << 27);
    static constexpr uint32_t CTRL_TRIG_WRITE_ERROR = (1 << 28);

    // Data sizes
    static constexpr uint32_t DATA_SIZE_BYTE = 0;
    static constexpr uint32_t DATA_SIZE_HALF = 1;
    static constexpr uint32_t DATA_SIZE_WORD = 2;

signals:
    void channelComplete(int channel);
    void channelError(int channel, uint32_t error);
    void irqTriggered(uint32_t status);

private:
    std::array<ChannelConfig, NUM_CHANNELS> m_channels;
    uint32_t m_intr[4] = {0, 0, 0, 0};
    uint32_t m_inte[4] = {0, 0, 0, 0};
    uint32_t m_intf[4] = {0, 0, 0, 0};
    uint32_t m_timer[4] = {0, 0, 0, 0};
    uint32_t m_sniffCtrl = 0;
    uint32_t m_sniffData = 0;
};

} // namespace picolab