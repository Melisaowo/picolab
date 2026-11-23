#pragma once

#include <QObject>
#include <cstdint>
#include <vector>
#include <functional>

namespace picolab {

class I2CBus;

class MPU6050Device : public QObject {
    Q_OBJECT

public:
    static constexpr uint8_t DEFAULT_ADDRESS = 0x68;

    // Register map
    enum class Reg : uint8_t {
        SELF_TEST_X = 0x0D,
        SELF_TEST_Y = 0x0E,
        SELF_TEST_Z = 0x0F,
        SELF_TEST_A = 0x10,
        SMPLRT_DIV = 0x19,
        CONFIG = 0x1A,
        GYRO_CONFIG = 0x1B,
        ACCEL_CONFIG = 0x1C,
        FIFO_EN = 0x23,
        I2C_MST_CTRL = 0x24,
        I2C_SLV0_ADDR = 0x25,
        I2C_SLV0_REG = 0x26,
        I2C_SLV0_CTRL = 0x27,
        I2C_SLV1_ADDR = 0x28,
        I2C_SLV1_REG = 0x29,
        I2C_SLV1_CTRL = 0x2A,
        I2C_SLV2_ADDR = 0x2B,
        I2C_SLV2_REG = 0x2C,
        I2C_SLV2_CTRL = 0x2D,
        I2C_SLV3_ADDR = 0x2E,
        I2C_SLV3_REG = 0x2F,
        I2C_SLV3_CTRL = 0x30,
        I2C_SLV4_ADDR = 0x31,
        I2C_SLV4_REG = 0x32,
        I2C_SLV4_DO = 0x33,
        I2C_SLV4_CTRL = 0x34,
        I2C_SLV4_DI = 0x35,
        I2C_MST_STATUS = 0x36,
        INT_PIN_CFG = 0x37,
        INT_ENABLE = 0x38,
        INT_STATUS = 0x3A,
        ACCEL_XOUT_H = 0x3B,
        ACCEL_XOUT_L = 0x3C,
        ACCEL_YOUT_H = 0x3D,
        ACCEL_YOUT_L = 0x3E,
        ACCEL_ZOUT_H = 0x3F,
        ACCEL_ZOUT_L = 0x40,
        TEMP_OUT_H = 0x41,
        TEMP_OUT_L = 0x42,
        GYRO_XOUT_H = 0x43,
        GYRO_XOUT_L = 0x44,
        GYRO_YOUT_H = 0x45,
        GYRO_YOUT_L = 0x46,
        GYRO_ZOUT_H = 0x47,
        GYRO_ZOUT_L = 0x48,
        EXT_SENS_DATA_00 = 0x49,
        I2C_SLV0_DO = 0x63,
        I2C_SLV1_DO = 0x64,
        I2C_SLV2_DO = 0x65,
        I2C_SLV3_DO = 0x66,
        I2C_MST_DELAY_CTRL = 0x67,
        SIGNAL_PATH_RESET = 0x68,
        USER_CTRL = 0x6A,
        PWR_MGMT_1 = 0x6B,
        PWR_MGMT_2 = 0x6C,
        FIFO_COUNTH = 0x72,
        FIFO_COUNTL = 0x73,
        FIFO_R_W = 0x74,
        WHO_AM_I = 0x75 // Returns 0x68
    };

    explicit MPU6050Device(QObject* parent = nullptr);
    ~MPU6050Device() override;

    void reset();

    // I2C transaction handler (called by I2CBus)
    bool handleTransaction(bool isRead, uint8_t regAddr, uint8_t* data, size_t size);

    // Convert to I2CBus::Device
    struct I2CDevice {
        uint8_t address = DEFAULT_ADDRESS;
        std::function<bool(bool, uint8_t, uint8_t*, size_t)> transaction;
    };
    I2CDevice toI2CDevice(uint8_t address = DEFAULT_ADDRESS) const;

    // Sensor data control
    void setAccel(int16_t x, int16_t y, int16_t z);
    void setGyro(int16_t x, int16_t y, int16_t z);
    void setTemp(float celsius);

    uint8_t whoAmI() const { return m_registers[static_cast<uint8_t>(Reg::WHO_AM_I)]; }

signals:
    void registerWritten(uint8_t reg, uint8_t value);
    void registerRead(uint8_t reg, uint8_t value);

private:
    std::vector<uint8_t> m_registers;

    void handleWrite(uint8_t addr, uint8_t value);
    void resetGyro();
    void resetAccel();
    void resetTemp();
};

} // namespace picolab