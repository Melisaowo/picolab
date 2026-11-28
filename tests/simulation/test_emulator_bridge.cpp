#include <QtTest/QtTest>
#include <cmath>

#include "emulator.h"
#include "devices/mpu6050.h"
#include "peripherals/pwm.h"
#include "physics_engine.h"
#include "emulator_bridge.h"

using namespace picolab;

namespace {

// Read raw bytes from the MPU6050 register map through its I2C handler
QByteArray readRegs(MPU6050Device* mpu, uint8_t reg, size_t n) {
    QByteArray buf(int(n), 0);
    bool ok = mpu->handleTransaction(true, reg,
                                     reinterpret_cast<uint8_t*>(buf.data()), n);
    return ok ? buf : QByteArray();
}

int16_t be16(const QByteArray& buf, int offset) {
    return int16_t((uint8_t(buf.at(offset)) << 8) | uint8_t(buf.at(offset + 1)));
}

} // namespace

// Verifies the spec's 12.7 feedback-loop plumbing: physics state reaches the
// emulator's MPU6050 (as user firmware reads it over I2C) and firmware PWM
// outputs become physics motor commands.
class TestEmulatorBridge : public QObject {
    Q_OBJECT

private slots:
    void testImuFeed() {
        Emulator emu;
        physics::PhysicsEngine engine;
        physics::QuadcopterParams params;
        physics::ImuNoiseParams imuParams;
        imuParams.gyroNoiseDensity = 0.0;
        imuParams.accelNoiseDensity = 0.0;
        engine.initialize(params, imuParams);
        engine.reset();

        // Roll 30 degrees, yaw rate 1 rad/s
        physics::State state;
        state.orientation = QQuaternion::fromAxisAndAngle(1, 0, 0, 30.0f);
        state.angularVelocity = QVector3D(0, 0, 1.0f);
        engine.setInitialState(state);

        simulation::EmulatorBridge bridge(&emu, &engine);
        bridge.updateImu();

        MPU6050Device* mpu = emu.mpu6050();
        QVERIFY(mpu);

        const QByteArray regs = readRegs(mpu, 0x3B, 14);
        QCOMPARE(regs.size(), 14);

        // Acceleration: gravity (1 g) tilted by 30 deg roll -> |ay| = 0.5 g,
        // |az| = 0.866 g at 16384 LSB/g (sign follows the NED convention)
        const int16_t ay = be16(regs, 2);
        const int16_t az = be16(regs, 4);
        QVERIFY2(std::abs(std::abs(ay) - 8192) < 400,
                 qPrintable(QString("ay=%1 expected ~8192").arg(ay)));
        QVERIFY2(std::abs(std::abs(az) - 14189) < 400,
                 qPrintable(QString("az=%1 expected ~14189").arg(az)));

        // Gyro: 1 rad/s = 57.3 dps at 131 LSB/dps
        const int16_t gz = be16(regs, 12);
        QVERIFY2(std::abs(gz - 7505) < 300,
                 qPrintable(QString("gz=%1 expected ~7505").arg(gz)));
    }

    void testMotorRead() {
        Emulator emu;
        physics::PhysicsEngine engine;
        engine.initialize({}, {});

        simulation::EmulatorBridge bridge(&emu, &engine);

        Pwm* pwm = emu.pwm();
        QVERIFY(pwm);

        pwm->setSliceTop(0, 1000);
        pwm->setChannelLevel(0, 0, 750);
        pwm->setChannelLevel(0, 1, 250);
        pwm->setSliceEnabled(0, true);
        pwm->setSliceTop(1, 1000);
        pwm->setChannelLevel(1, 0, 0);
        pwm->setChannelLevel(1, 1, 500);
        pwm->setSliceEnabled(1, true);

        physics::ControlInputs inputs = bridge.readMotorCommands();
        QVERIFY(std::abs(inputs.motorCmds[0] - 0.75) < 1e-6);
        QVERIFY(std::abs(inputs.motorCmds[1] - 0.25) < 1e-6);
        QVERIFY(std::abs(inputs.motorCmds[2] - 0.0) < 1e-6);
        QVERIFY(std::abs(inputs.motorCmds[3] - 0.5) < 1e-6);

        // Disabled slices read as zero throttle
        pwm->setSliceEnabled(1, false);
        inputs = bridge.readMotorCommands();
        QCOMPARE(inputs.motorCmds[2], 0.0);
        QCOMPARE(inputs.motorCmds[3], 0.0);
    }

    void testCustomMapping() {
        Emulator emu;
        physics::PhysicsEngine engine;
        engine.initialize({}, {});

        simulation::EmulatorBridge bridge(&emu, &engine);
        std::array<simulation::EmulatorBridge::MotorPwm, 4> mapping{};
        mapping[0] = {3, 0};
        mapping[1] = {3, 1};
        mapping[2] = {4, 0};
        mapping[3] = {4, 1};
        bridge.setMotorPwmMapping(mapping);

        Pwm* pwm = emu.pwm();
        pwm->setSliceTop(3, 2000);
        pwm->setChannelLevel(3, 0, 1000);
        pwm->setSliceEnabled(3, true);

        physics::ControlInputs inputs = bridge.readMotorCommands();
        QVERIFY(std::abs(inputs.motorCmds[0] - 0.5) < 1e-6);
        QCOMPARE(inputs.motorCmds[1], 0.0);
    }
};

QTEST_MAIN(TestEmulatorBridge)
#include "test_emulator_bridge.moc"
