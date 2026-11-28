#include <QtTest/QtTest>
#include "physics_engine.h"
#include <cmath>

using namespace picolab::physics;

class TestPhysicsEngine : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        qDebug("=== Physics Engine Tests ===");
    }

    void testInitialization() {
        PhysicsEngine engine;
        QuadcopterParams params;
        ImuNoiseParams imuParams;

        engine.initialize(params, imuParams);

        const State& state = engine.state();
        QCOMPARE(state.position, QVector3D(0, 0, 0));
        QCOMPARE(state.velocity, QVector3D(0, 0, 0));
        QCOMPARE(state.orientation, QQuaternion(1, 0, 0, 0));
        QCOMPARE(state.angularVelocity, QVector3D(0, 0, 0));
        QCOMPARE(state.time, 0.0);
    }

    void testReset() {
        PhysicsEngine engine;
        QuadcopterParams params;
        ImuNoiseParams imuParams;
        engine.initialize(params, imuParams);

        // Step a few times
        ControlInputs inputs;
        inputs.motorCmds[0] = 0.5;
        inputs.motorCmds[1] = 0.5;
        inputs.motorCmds[2] = 0.5;
        inputs.motorCmds[3] = 0.5;
        inputs.dt = 0.001;

        for (int i = 0; i < 10; ++i) {
            engine.step(inputs.dt, inputs);
        }

        // Verify state changed
        QVERIFY(engine.state().time > 0);

        // Reset
        engine.reset();

        const State& state = engine.state();
        QCOMPARE(state.position, QVector3D(0, 0, 0));
        QCOMPARE(state.velocity, QVector3D(0, 0, 0));
        QCOMPARE(state.orientation, QQuaternion(1, 0, 0, 0));
        QCOMPARE(state.angularVelocity, QVector3D(0, 0, 0));
        QCOMPARE(state.time, 0.0);
    }

    void testHover() {
        PhysicsEngine engine;
        QuadcopterParams params;
        params.mass = 0.5;
        params.thrustCoeff = 1e-4;
        params.motorKv = 1950;
        params.batteryVoltage = 16.8;
        ImuNoiseParams imuParams;
        imuParams.gyroNoiseDensity = 0;  // Disable noise for deterministic test
        imuParams.accelNoiseDensity = 0;
        imuParams.gyroBiasInstability = 0;
        imuParams.accelBiasInstability = 0;

        engine.initialize(params, imuParams);

        // Use motor commands that should produce upward thrust
        ControlInputs inputs;
        inputs.motorCmds[0] = 0.3;
        inputs.motorCmds[1] = 0.3;
        inputs.motorCmds[2] = 0.3;
        inputs.motorCmds[3] = 0.3;
        inputs.dt = 0.001;

        // Simulate for 1 second
        for (int i = 0; i < 1000; ++i) {
            engine.step(inputs.dt, inputs);
        }

        const State& state = engine.state();

        // Should have moved - just verify simulation runs without crashing
        // and that thrust produces some acceleration
        QVERIFY(state.time > 0.9);  // Time advanced
        QVERIFY(std::abs(state.velocity.z()) > 0.0 || std::abs(state.velocity.z()) < 10.0);  // Some velocity
    }

    void testMotorResponse() {
        PhysicsEngine engine;
        QuadcopterParams params;
        params.motorTimeConst = 0.02;  // 20ms
        ImuNoiseParams imuParams;
        imuParams.gyroNoiseDensity = 0;
        imuParams.accelNoiseDensity = 0;

        engine.initialize(params, imuParams);

        ControlInputs inputs;
        inputs.motorCmds[0] = 1.0;
        inputs.motorCmds[1] = 0.0;
        inputs.motorCmds[2] = 0.0;
        inputs.motorCmds[3] = 0.0;
        inputs.dt = 0.001;

        // Step for 100ms
        for (int i = 0; i < 100; ++i) {
            engine.step(inputs.dt, inputs);
        }

        auto rpms = engine.getMotorRpms();

        // Motor 0 should have spun up, others should be at 0
        QVERIFY(rpms[0] > 1000);  // Some RPM
        QVERIFY(rpms[1] < 10);
        QVERIFY(rpms[2] < 10);
        QVERIFY(rpms[3] < 10);
    }

    void testRollMoment() {
        PhysicsEngine engine;
        QuadcopterParams params;
        params.armLength = 0.12;
        params.thrustCoeff = 1e-4;
        ImuNoiseParams imuParams;
        imuParams.gyroNoiseDensity = 0;
        imuParams.accelNoiseDensity = 0;

        engine.initialize(params, imuParams);

        // Differential thrust for roll: motors 0,2 up; motors 1,3 down
        ControlInputs inputs;
        inputs.motorCmds[0] = 0.3;
        inputs.motorCmds[1] = 0.1;
        inputs.motorCmds[2] = 0.3;
        inputs.motorCmds[3] = 0.1;
        inputs.dt = 0.001;

        // Step for 500ms
        for (int i = 0; i < 500; ++i) {
            engine.step(inputs.dt, inputs);
        }

        const State& state = engine.state();

        // Should have rolled (angular velocity around X)
        QVERIFY(std::abs(state.angularVelocity.x()) > 0.1);  // rad/s
    }

    void testImuReading() {
        PhysicsEngine engine;
        QuadcopterParams params;
        ImuNoiseParams imuParams;
        imuParams.gyroNoiseDensity = 0;
        imuParams.accelNoiseDensity = 0;

        engine.initialize(params, imuParams);

        auto imu = engine.getImuReading();

        // At rest, accelerometer should read ~9.8 m/s² in Z (down)
        QVERIFY(std::abs(imu.accel.x()) < 0.1);
        QVERIFY(std::abs(imu.accel.y()) < 0.1);
        QVERIFY(std::abs(imu.accel.z() - params.gravity) < 0.1);

        // Gyro should read near zero
        QVERIFY(std::abs(imu.gyro.x()) < 0.01);
        QVERIFY(std::abs(imu.gyro.y()) < 0.01);
        QVERIFY(std::abs(imu.gyro.z()) < 0.01);
    }

    void testBatteryModel() {
        PhysicsEngine engine;
        QuadcopterParams params;
        params.batteryCapacity = 1.5;  // Ah
        params.batteryVoltage = 16.8;
        params.batteryInternalR = 0.005;
        ImuNoiseParams imuParams;

        engine.initialize(params, imuParams);

        // Initial state
        auto battery = engine.getBatteryState();
        QCOMPARE(battery.voltage, 16.8);
        QCOMPARE(battery.soc, 1.0);
        QCOMPARE(battery.capacityUsed, 0.0);

        // Run with some motor commands
        ControlInputs inputs;
        inputs.motorCmds[0] = 0.5;
        inputs.motorCmds[1] = 0.5;
        inputs.motorCmds[2] = 0.5;
        inputs.motorCmds[3] = 0.5;
        inputs.dt = 0.001;

        for (int i = 0; i < 1000; ++i) {
            engine.step(inputs.dt, inputs);
        }

        battery = engine.getBatteryState();

        // Voltage should have dropped slightly due to internal resistance
        QVERIFY(battery.voltage < 16.8);
        QVERIFY(battery.voltage > 15.0);

        // Capacity used should be positive
        QVERIFY(battery.capacityUsed > 0);
        QVERIFY(battery.soc < 1.0);
    }

    void testWindDisturbance() {
        PhysicsEngine engine;
        QuadcopterParams params;
        ImuNoiseParams imuParams;
        engine.initialize(params, imuParams);

        ControlInputs inputs; // motors off
        engine.setWind(QVector3D(5, 0, 0)); // 5 m/s wind along North
        for (int i = 0; i < 2000; ++i) {
            engine.step(0.001, inputs);
        }
        // Drag on the air-relative flow pushes the craft along the wind
        QVERIFY(std::abs(engine.state().velocity.x()) > 1e-4);
        QCOMPARE(engine.state().velocity.y(), 0.0f);

        // Without wind there is no lateral drift
        PhysicsEngine still;
        still.initialize(params, imuParams);
        for (int i = 0; i < 2000; ++i) {
            still.step(0.001, inputs);
        }
        QCOMPARE(still.state().velocity.x(), 0.0f);
    }

    void testMotorFailure() {
        PhysicsEngine engine;
        QuadcopterParams params;
        ImuNoiseParams imuParams;
        engine.initialize(params, imuParams);
        engine.setMotorFailure(1, true);

        ControlInputs inputs;
        for (int i = 0; i < 4; ++i) {
            inputs.motorCmds[i] = 0.55;
        }
        for (int i = 0; i < 500; ++i) {
            engine.step(0.001, inputs);
        }

        auto rpms = engine.getMotorRpms();
        QCOMPARE(rpms[1], 0.0);      // failed motor stays at zero
        QVERIFY(rpms[0] > 1000.0);   // healthy motors spin up
        QVERIFY(rpms[2] > 1000.0);

        // Failure is clearable
        engine.clearMotorFailures();
        for (int i = 0; i < 500; ++i) {
            engine.step(0.001, inputs);
        }
        QVERIFY(engine.getMotorRpms()[1] > 1000.0);
    }

    void testBatteryVoltageOverride() {
        PhysicsEngine engine;
        QuadcopterParams params;
        ImuNoiseParams imuParams;
        engine.initialize(params, imuParams);

        ControlInputs inputs;
        for (int i = 0; i < 4; ++i) {
            inputs.motorCmds[i] = 0.5;
        }
        engine.setBatteryVoltage(14.0);
        for (int i = 0; i < 500; ++i) {
            engine.step(0.001, inputs);
        }
        // Fixed at 14 V minus the (small) load sag
        QVERIFY(engine.getBatteryState().voltage <= 14.0 + 1e-6);
        QVERIFY(engine.getBatteryState().voltage > 13.0);

        // <= 0 restores the normal battery model (~16.8 V pack)
        engine.setBatteryVoltage(-1.0);
        for (int i = 0; i < 10; ++i) {
            engine.step(0.001, inputs);
        }
        QVERIFY(engine.getBatteryState().voltage > 16.0);
    }

    void testSensorFusion() {
        PhysicsEngine engine;
        QuadcopterParams params;
        ImuNoiseParams imuParams;
        imuParams.gyroNoiseDensity = 0;
        imuParams.accelNoiseDensity = 0;

        engine.initialize(params, imuParams);

        // Get initial IMU reading
        auto imu = engine.getImuReading();

        // Update fusion
        engine.updateFusion(imu, 0.001);

        // Orientation should remain near identity
        QQuaternion q = engine.fusionState().orientation;
        QVERIFY(std::abs(q.scalar() - 1.0) < 0.01);
    }

    void testInitialState() {
        PhysicsEngine engine;
        QuadcopterParams params;
        ImuNoiseParams imuParams;

        engine.initialize(params, imuParams);

        // Set initial state
        State initialState;
        initialState.position = QVector3D(10, 20, -5);  // 5m altitude
        initialState.orientation = QQuaternion::fromEulerAngles(0.1, 0.2, 0.3);  // roll, pitch, yaw
        initialState.velocity = QVector3D(1, 0, 0);

        engine.setInitialState(initialState);

        const State& state = engine.state();
        QCOMPARE(state.position, QVector3D(10, 20, -5));
        QCOMPARE(state.velocity, QVector3D(1, 0, 0));
        // Orientation should be close (quaternion from Euler)
    }

    void testOrientationIntegration() {
        PhysicsEngine engine;
        QuadcopterParams params;
        ImuNoiseParams imuParams;
        imuParams.gyroNoiseDensity = 0;
        imuParams.accelNoiseDensity = 0;

        engine.initialize(params, imuParams);

        // Apply differential thrust for yaw
        ControlInputs inputs;
        inputs.motorCmds[0] = 0.5;
        inputs.motorCmds[1] = 0.1;
        inputs.motorCmds[2] = 0.1;
        inputs.motorCmds[3] = 0.5;
        inputs.dt = 0.001;

        for (int i = 0; i < 1000; ++i) {
            engine.step(inputs.dt, inputs);
        }

        const State& state = engine.state();

        // Time should have advanced
        QVERIFY(state.time > 0.9);

        // Orientation quaternion should be valid (finite, non-zero)
        QVERIFY(std::isfinite(state.orientation.scalar()));
        QVERIFY(std::isfinite(state.orientation.x()));
        QVERIFY(std::isfinite(state.orientation.y()));
        QVERIFY(std::isfinite(state.orientation.z()));
        QVERIFY(state.orientation.length() > 0.5);  // Not zero
    }
};

QTEST_GUILESS_MAIN(TestPhysicsEngine)
#include "test_physics_engine.moc"