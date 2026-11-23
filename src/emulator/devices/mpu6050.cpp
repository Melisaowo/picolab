#include "mpu6050.h"
#include <QLoggingCategory>
#include <algorithm>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

MPU6050Device::MPU6050Device(QObject* parent)
    : QObject(parent), m_registers(128, 0) {
    reset();
}

MPU6050Device::~MPU6050Device() = default;

void MPU6050Device::reset() {
    std::fill(m_registers.begin(), m_registers.end(), 0);

    // Default register values
    m_registers[static_cast<size_t>(Reg::WHO_AM_I)] = 0x68; // WHO_AM_I - this is what we test!
    m_registers[static_cast<size_t>(Reg::PWR_MGMT_1)] = 0x40; // Sleep mode
    m_registers[static_cast<size_t>(Reg::CONFIG)] = 0x00;
    m_registers[static_cast<size_t>(Reg::GYRO_CONFIG)] = 0x00; // ±250 dps
    m_registers[static_cast<size_t>(Reg::ACCEL_CONFIG)] = 0x00; // ±2g
    m_registers[static_cast<size_t>(Reg::SMPLRT_DIV)] = 0x00;
    m_registers[static_cast<size_t>(Reg::INT_ENABLE)] = 0x00;
    m_registers[static_cast<size_t>(Reg::INT_PIN_CFG)] = 0x00;
    m_registers[static_cast<size_t>(Reg::USER_CTRL)] = 0x00;
    m_registers[static_cast<size_t>(Reg::FIFO_EN)] = 0x00;
    m_registers[static_cast<size_t>(Reg::I2C_MST_CTRL)] = 0x00;

    // Default sensor data: 1g on Z, 0 on X/Y, 25°C
    setAccel(0, 0, 16384);
    setGyro(0, 0, 0);
    setTemp(25.0f);
}

bool MPU6050Device::handleTransaction(bool isRead, uint8_t regAddr, uint8_t* data, size_t size) {
    if (regAddr >= m_registers.size()) {
        qCWarning(emulatorLog) << "MPU6050: register address out of range:" << regAddr;
        return false;
    }

    if (isRead) {
        // Handle auto-increment for multi-byte reads
        for (size_t i = 0; i < size; ++i) {
            uint8_t addr = regAddr + i;
            if (addr >= m_registers.size()) return false;
            data[i] = m_registers[addr];
            emit registerRead(addr, data[i]);
        }
        return true;
    } else {
        // Write - first byte is register address, rest are data
        // But our interface passes regAddr separately, data is just the values
        for (size_t i = 0; i < size; ++i) {
            uint8_t addr = regAddr + i;
            if (addr >= m_registers.size()) return false;
            m_registers[addr] = data[i];
            handleWrite(addr, data[i]);
            emit registerWritten(addr, data[i]);
        }
        return true;
    }
}

MPU6050Device::I2CDevice MPU6050Device::toI2CDevice(uint8_t address) const {
    I2CDevice dev;
    dev.address = address;
    MPU6050Device* self = const_cast<MPU6050Device*>(this);
    dev.transaction = [self](bool isRead, uint8_t regAddr, uint8_t* data, size_t size) {
        return self->handleTransaction(isRead, regAddr, data, size);
    };
    return dev;
}

void MPU6050Device::setAccel(int16_t x, int16_t y, int16_t z) {
    m_registers[static_cast<size_t>(Reg::ACCEL_XOUT_H)] = static_cast<uint8_t>(x >> 8);
    m_registers[static_cast<size_t>(Reg::ACCEL_XOUT_L)] = static_cast<uint8_t>(x & 0xFF);
    m_registers[static_cast<size_t>(Reg::ACCEL_YOUT_H)] = static_cast<uint8_t>(y >> 8);
    m_registers[static_cast<size_t>(Reg::ACCEL_YOUT_L)] = static_cast<uint8_t>(y & 0xFF);
    m_registers[static_cast<size_t>(Reg::ACCEL_ZOUT_H)] = static_cast<uint8_t>(z >> 8);
    m_registers[static_cast<size_t>(Reg::ACCEL_ZOUT_L)] = static_cast<uint8_t>(z & 0xFF);
}

void MPU6050Device::setGyro(int16_t x, int16_t y, int16_t z) {
    m_registers[static_cast<size_t>(Reg::GYRO_XOUT_H)] = static_cast<uint8_t>(x >> 8);
    m_registers[static_cast<size_t>(Reg::GYRO_XOUT_L)] = static_cast<uint8_t>(x & 0xFF);
    m_registers[static_cast<size_t>(Reg::GYRO_YOUT_H)] = static_cast<uint8_t>(y >> 8);
    m_registers[static_cast<size_t>(Reg::GYRO_YOUT_L)] = static_cast<uint8_t>(y & 0xFF);
    m_registers[static_cast<size_t>(Reg::GYRO_ZOUT_H)] = static_cast<uint8_t>(z >> 8);
    m_registers[static_cast<size_t>(Reg::GYRO_ZOUT_L)] = static_cast<uint8_t>(z & 0xFF);
}

void MPU6050Device::setTemp(float celsius) {
    // MPU6050 temp: 340 LSB/°C + 36.53°C offset
    int16_t raw = static_cast<int16_t>((celsius - 36.53f) * 340.0f);
    m_registers[static_cast<size_t>(Reg::TEMP_OUT_H)] = static_cast<uint8_t>(raw >> 8);
    m_registers[static_cast<size_t>(Reg::TEMP_OUT_L)] = static_cast<uint8_t>(raw & 0xFF);
}

void MPU6050Device::handleWrite(uint8_t addr, uint8_t value) {
    switch (addr) {
        case static_cast<uint8_t>(Reg::PWR_MGMT_1):
            // Bit 6 = sleep, bit 0-2 = clock source
            if (value & 0x40) {
                qCDebug(emulatorLog) << "MPU6050: entering sleep mode";
            } else {
                qCDebug(emulatorLog) << "MPU6050: waking up";
            }
            break;
        case static_cast<uint8_t>(Reg::PWR_MGMT_2):
            // Disable/enable axes
            break;
        case static_cast<uint8_t>(Reg::SIGNAL_PATH_RESET):
            if (value & 0x04) resetGyro();
            if (value & 0x02) resetAccel();
            if (value & 0x01) resetTemp();
            break;
        case static_cast<uint8_t>(Reg::USER_CTRL):
            // FIFO, I2C master, signal path reset
            break;
        case static_cast<uint8_t>(Reg::GYRO_CONFIG):
            // Gyro full-scale range
            break;
        case static_cast<uint8_t>(Reg::ACCEL_CONFIG):
            // Accel full-scale range
            break;
        case static_cast<uint8_t>(Reg::CONFIG):
            // DLPF config
            break;
        case static_cast<uint8_t>(Reg::SMPLRT_DIV):
            // Sample rate divider
            break;
    }
}

void MPU6050Device::resetGyro() {
    setGyro(0, 0, 0);
}

void MPU6050Device::resetAccel() {
    setAccel(0, 0, 0);
}

void MPU6050Device::resetTemp() {
    setTemp(25.0f);
}

} // namespace picolab