#include "emulator_bridge.h"

#include <cmath>
#include <algorithm>

#include "emulator.h"
#include "devices/mpu6050.h"
#include "peripherals/gpio.h"
#include "peripherals/pwm.h"

namespace picolab {
namespace simulation {

namespace {
constexpr double kGravity = 9.80665; // m/s^2 per g
constexpr double kRadToDeg = 180.0 / 3.14159265358979323846;
// ponytail: bit-banged DShot600 on SIO GPIO 0–3. PIO-driven output requires a PIO model.
constexpr uint64_t kDshotBitCycles = Emulator::ClockFrequencyHz / 600'000;
constexpr uint64_t kDshotTimeoutCycles = Emulator::ClockFrequencyHz / 10;
}

EmulatorBridge::EmulatorBridge(Emulator* emulator, physics::PhysicsEngine* physics,
                               QObject* parent)
    : QObject(parent), m_emulator(emulator), m_physics(physics) {
    // Default ESC mapping: GPIO 0-3 -> PWM slices 0/0/1/1, channels A/B/A/B
    m_motors = {{{0, 0}, {0, 1}, {1, 0}, {1, 1}}};
    if (m_emulator) {
        connect(m_emulator->gpio(), &Gpio::pinChanged, this, &EmulatorBridge::captureDshotEdge);
        connect(m_emulator, &Emulator::stateChanged, this, [this](Emulator::State state) {
            if (state == Emulator::State::Stopped) m_dshot = {};
        });
    }
}

void EmulatorBridge::captureDshotEdge(int pin, bool high) {
    if (pin < 0 || size_t(pin) >= m_dshot.size()) return;
    const auto& gpio = m_emulator->gpio()->pinState(pin);
    if (gpio.function != Gpio::Function::SIO || !gpio.outputEnabled) return;

    auto& input = m_dshot[size_t(pin)];
    if (high == input.high) return;
    input.high = high;
    const auto now = m_emulator->cpu()->getCycleCount();
    const auto elapsed = now - input.rise;
    if (high) {
        if (elapsed < kDshotBitCycles * 9 / 10 || elapsed > kDshotBitCycles * 11 / 10) {
            input.bits = 0;
        }
        input.rise = now;
        return;
    }

    const bool zero = elapsed >= kDshotBitCycles * 3 / 10 && elapsed <= kDshotBitCycles * 45 / 100;
    const bool one = elapsed >= kDshotBitCycles * 65 / 100 && elapsed <= kDshotBitCycles * 85 / 100;
    if (!zero && !one) {
        input.bits = 0;
        return;
    }
    if (input.bits == 0) input.frame = 0;
    input.frame = uint16_t((input.frame << 1) | uint16_t(one));
    if (++input.bits != 16) return;

    input.bits = 0;
    const auto payload = input.frame >> 4;
    if (((payload ^ (payload >> 4) ^ (payload >> 8)) & 0xf) != (input.frame & 0xf)) return;
    const auto throttle = payload >> 1;
    input.command = throttle < 48 ? 0.0 : (throttle - 48) / 1999.0;
    input.lastFrame = now;
}

void EmulatorBridge::step(uint32_t maxCycles) {
    if (!m_emulator || !m_physics || m_emulator->state() != Emulator::State::Running) return;

    updateImu();
    const auto result = m_emulator->run(maxCycles);
    if (result.cyclesExecuted > 0) {
        auto inputs = readMotorCommands();
        inputs.dt = double(result.cyclesExecuted) / Emulator::ClockFrequencyHz;
        m_physics->step(inputs.dt, inputs);
    }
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
        const auto& gpio = m_emulator->gpio()->pinState(i);
        const auto& input = m_dshot[size_t(i)];
        if (input.lastFrame && gpio.function == Gpio::Function::SIO && gpio.outputEnabled) {
            const auto now = m_emulator->cpu()->getCycleCount();
            if (now - input.lastFrame < kDshotTimeoutCycles) {
                inputs.motorCmds[i] = input.command;
            }
            continue;
        }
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
