#pragma once

#include <QObject>
#include <array>
#include <cstdint>

#include "physics_engine.h"

namespace picolab {

class Emulator;

namespace simulation {

// Bridges the RP2040 emulator to the quadcopter physics engine - the spec's
// flight-controller feedback loop:
//   physics state -> MPU6050 model (user firmware reads it over I2C)
//   user firmware PWM or bit-banged DShot600 outputs -> physics motor commands
class EmulatorBridge : public QObject {
    Q_OBJECT

public:
    // Which PWM slice/channel drives each motor (ESC signal)
    struct MotorPwm {
        int slice = 0;
        int channel = 0; // 0 = A, 1 = B
    };

    EmulatorBridge(Emulator* emulator, physics::PhysicsEngine* physics,
                   QObject* parent = nullptr);

    void step(uint32_t maxCycles);

    void setMotorPwmMapping(const std::array<MotorPwm, 4>& mapping);
    std::array<MotorPwm, 4> motorPwmMapping() const { return m_motors; }

    // Full-scale sensor ranges (MPU6050 defaults: +-2g, +-250 dps)
    void setAccelScale(float lsbPerG) { m_accelLsbPerG = lsbPerG; }
    void setGyroScale(float lsbPerDps) { m_gyroLsbPerDps = lsbPerDps; }

    // Push the physics IMU state into the emulator's MPU6050 model
    // (accel m/s^2 -> g -> LSB, gyro rad/s -> deg/s -> LSB)
    void updateImu();

    // Read the firmware's ESC outputs as physics motor commands (0..1)
    physics::ControlInputs readMotorCommands() const;

private:
    static int16_t toLsb(double value, double scale);
    void captureDshotEdge(int pin, bool high);

    struct DshotInput {
        uint64_t rise = 0;
        uint64_t lastFrame = 0;
        uint16_t frame = 0;
        int bits = 0;
        bool high = false;
        double command = 0.0;
    };

    Emulator* m_emulator = nullptr;
    physics::PhysicsEngine* m_physics = nullptr;
    std::array<MotorPwm, 4> m_motors{};
    std::array<DshotInput, 4> m_dshot{};
    float m_accelLsbPerG = 16384.0f;  // +-2g range
    float m_gyroLsbPerDps = 131.0f;   // +-250 dps range
};

} // namespace simulation
} // namespace picolab
