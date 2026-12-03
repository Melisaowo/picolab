#pragma once

#include <QObject>
#include <cstdint>
#include <vector>
#include <functional>

namespace picolab {

class I2CPeripheral : public QObject {
    Q_OBJECT

public:
    struct Device {
        uint8_t address = 0;
        std::function<bool(bool, uint8_t, uint8_t*, size_t)> transaction;
    };

    explicit I2CPeripheral(QObject* parent = nullptr);
    ~I2CPeripheral() override;

    void reset();

    // Register interface (memory-mapped)
    bool writeRegister(uint32_t offset, uint32_t value);
    bool readRegister(uint32_t offset, uint32_t& value);

    // I2C bus management
    void addDevice(const Device& device);
    void removeDevice(uint8_t address);

    // RP2040 I2C register offsets
    static constexpr uint32_t IC_CON = 0x00;
    static constexpr uint32_t IC_TAR = 0x04;
    static constexpr uint32_t IC_SAR = 0x08;
    static constexpr uint32_t IC_DATA_CMD = 0x10;
    static constexpr uint32_t IC_SS_SCL_HCNT = 0x14;
    static constexpr uint32_t IC_SS_SCL_LCNT = 0x18;
    static constexpr uint32_t IC_FS_SCL_HCNT = 0x1C;
    static constexpr uint32_t IC_FS_SCL_LCNT = 0x20;
    static constexpr uint32_t IC_INTR_STAT = 0x2C;
    static constexpr uint32_t IC_INTR_MASK = 0x30;
    static constexpr uint32_t IC_RAW_INTR_STAT = 0x34;
    static constexpr uint32_t IC_RX_TL = 0x38;
    static constexpr uint32_t IC_TX_TL = 0x3C;
    static constexpr uint32_t IC_CLR_INTR = 0x40;
    static constexpr uint32_t IC_CLR_RX_UNDER = 0x44;
    static constexpr uint32_t IC_CLR_RX_OVER = 0x48;
    static constexpr uint32_t IC_CLR_TX_OVER = 0x4C;
    static constexpr uint32_t IC_CLR_RD_REQ = 0x50;
    static constexpr uint32_t IC_CLR_TX_ABRT = 0x54;
    static constexpr uint32_t IC_CLR_RX_DONE = 0x58;
    static constexpr uint32_t IC_CLR_ACTIVITY = 0x5C;
    static constexpr uint32_t IC_CLR_STOP_DET = 0x60;
    static constexpr uint32_t IC_CLR_START_DET = 0x64;
    static constexpr uint32_t IC_CLR_GEN_CALL = 0x68;
    static constexpr uint32_t IC_ENABLE = 0x6C;
    static constexpr uint32_t IC_STATUS = 0x70;
    static constexpr uint32_t IC_TXFLR = 0x74;
    static constexpr uint32_t IC_RXFLR = 0x78;
    static constexpr uint32_t IC_SDA_HOLD = 0x7C;
    static constexpr uint32_t IC_TX_ABRT_SOURCE = 0x80;
    static constexpr uint32_t IC_SLV_DATA_NACK_ONLY = 0x84;
    static constexpr uint32_t IC_DMA_CR = 0x88;
    static constexpr uint32_t IC_DMA_TDLR = 0x8C;
    static constexpr uint32_t IC_DMA_RDLR = 0x90;
    static constexpr uint32_t IC_SDA_SETUP = 0x94;
    static constexpr uint32_t IC_ACK_GENERAL_CALL = 0x98;
    static constexpr uint32_t IC_ENABLE_STATUS = 0x9C;
    static constexpr uint32_t IC_FS_SPKLEN = 0xA0;
    static constexpr uint32_t IC_CLR_RESTART_DET = 0xA8;
    static constexpr uint32_t IC_COMP_PARAM_1 = 0xF4;
    static constexpr uint32_t IC_COMP_VERSION = 0xF8;
    static constexpr uint32_t IC_COMP_TYPE = 0xFC;

    // I2C_BASE_0 = 0x40044000
    // I2C_BASE_1 = 0x40048000

signals:
    void transactionCompleted(uint8_t address, bool isRead, uint8_t reg, const QByteArray& data);
    void errorOccurred(const QString& error);

private:
    void resetTransactionState();
    struct InternalState;
    std::unique_ptr<InternalState> m_impl;
};

} // namespace picolab
