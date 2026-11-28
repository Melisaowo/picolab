#include "emulator_bridge.h"

#include <cmath>
#include <algorithm>

#include "emulator.h"
#include "devices/mpu6050.h"
#include "peripherals/pwm.h"

namespace picolab {
namespace simulation {

namespace {
constexpr double kGravity = 9.80665; // m/s^2 per g
constexpr double kRadToDeg = 180.0 / 3.14159265358979323846;
}

EmulatorBridge::EmulatorBridge(Emulator* emulator, physics::PhysicsEngine* physics,
                               QObject* parent)
    : QObject(parent), m_emulator(emulator), m_physics(physics) {
    // Default ESC mapping: GPIO 0-3 -> PWM slices 0/0/1/1, channels A/B/A/B
    m_motors = {{{0, 0}, {0, 1}, {1, 0}, {1, 1}}};
}

void EmulatorBridge::setMotorPwmMapping(const std::array<MotorPwm, 4>& mapping) {
    m_motors = mapping;
}

int16_t EmulatorBridge::toLsb(double value, double scale) {
    const double lsb = std::round(value * scale);
    return static_cast<int16_t>(std::clamp(lsb, -32768.0, 32767.0));
}

void EmulatorBridge::updateImu() {
    if (!m_emulator || !m_physics) return;
    MPU6050Device* mpu = m_emulator->mpu6050();
    if (!mpu) return;

    const physics::PhysicsEngine::ImuReading reading = m_physics->getImuReading();

    // Acceleration: m/s^2 -> g -> raw LSB (gravity included, as a real IMU
    // measures)
    const int16_t ax = toLsb(reading.accel.x() / kGravity, m_accelLsbPerG);
    const int16_t ay = toLsb(reading.accel.y() / kGravity, m_accelLsbPerG);
    const int16_t az = toLsb(reading.accel.z() / kGravity, m_accelLsbPerG);
    mpu->setAccel(ax, ay, az);

    // Angular rate: rad/s -> deg/s -> raw LSB
    const int16_t gx = toLsb(reading.gyro.x() * kRadToDeg, m_gyroLsbPerDps);
    const int16_t gy = toLsb(reading.gyro.y() * kRadToDeg, m_gyroLsbPerDps);
    const int16_t gz = toLsb(reading.gyro.z() * kRadToDeg, m_gyroLsbPerDps);
    mpu->setGyro(gx, gy, gz);

    mpu->setTemp(reading.temperature);
}

physics::ControlInputs EmulatorBridge::readMotorCommands() const {
    physics::ControlInputs inputs;
    if (!m_emulator) return inputs;

    Pwm* pwm = m_emulator->pwm();
    if (!pwm) return inputs;

    for (int i = 0; i < 4; ++i) {
        const MotorPwm& motor = m_motors[size_t(i)];
        const uint16_t top = pwm->sliceTop(motor.slice);
        const uint16_t level = pwm->channelLevel(motor.slice, motor.channel);
        double duty = 0.0;
        if (pwm->sliceEnabled(motor.slice) && top > 0) {
            duty = double(level) / double(top);
        }
        inputs.motorCmds[i] = std::clamp(duty, 0.0, 1.0);
    }
    return inputs;
}

} // namespace simulation
} // namespace picolab
