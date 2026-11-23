#include <QtTest/QtTest>
#include "imu_bridge.h"
#include "physics_engine.h"
#include "imu_mpu6050.h"
#include <QSignalSpy>

using namespace picolab;
using namespace picolab::physics;
using namespace picolab::simulation;

class TestImuBridge : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        qDebug("=== IMU Bridge Tests ===");
    }

    void testImuBridgeCreation() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        ImuBridge bridge(&physicsEngine);

        QVERIFY(bridge.imuComponent() == nullptr);
    }

    void testSetImuComponent() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        ImuBridge bridge(&physicsEngine);
        IMU_MPU6050_Component imu("test_imu");

        QSignalSpy spy(&bridge, &ImuBridge::imuComponentChanged);

        bridge.setImuComponent(&imu);

        QCOMPARE(bridge.imuComponent(), &imu);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(qvariant_cast<IMU_MPU6050_Component*>(spy.first().at(0)), &imu);
    }

    void testImuNoiseParamsFromComponent() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        ImuBridge bridge(&physicsEngine);
        IMU_MPU6050_Component imu("test_imu");

        // Set custom noise parameters
        imu.setNoiseDensityGyro(0.005);   // 0.005 °/s/√Hz
        imu.setNoiseDensityAccel(200.0);  // 200 µg/√Hz
        imu.setBiasInstabilityGyro(20.0); // 20 °/hr
        imu.setBiasInstabilityAccel(1.0); // 1 mg

        bridge.setImuComponent(&imu);
        bridge.updateImuNoiseParams();

        // Step physics engine to advance time
        physics::ControlInputs inputs{};
        physicsEngine.step(0.001, inputs);

        // Get IMU reading - should use component parameters
        auto reading = bridge.getImuReading();

        QVERIFY(reading.timestamp > 0);
        // Accel should include gravity
        QVERIFY(reading.accel.length() > 9.0);
        QVERIFY(reading.accel.length() < 11.0);
    }

    void testImuBridgeWithDefaultParams() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        ImuBridge bridge(&physicsEngine);
        // No component set - should use defaults

        // Step physics engine to advance time
        physics::ControlInputs inputs{};
        physicsEngine.step(0.001, inputs);

        auto reading = bridge.getImuReading();

        QVERIFY(reading.timestamp > 0);
        QVERIFY(reading.accel.length() > 9.0);
        QVERIFY(reading.accel.length() < 11.0);
    }

    void testInjectImuData() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        ImuBridge bridge(&physicsEngine);
        IMU_MPU6050_Component imu("test_imu");
        bridge.setImuComponent(&imu);

        // Create a fake IMU reading
        PhysicsEngine::ImuReading reading;
        reading.accel = {0, 0, 9.80665};
        reading.gyro = {0, 0, 0};
        reading.mag = {0, 0, 0};
        reading.temperature = 25.0;
        reading.timestamp = 1000000;

        // Should not crash
        bridge.injectImuData(reading, 0.01);

        // Check fusion state was updated
        auto fusion = physicsEngine.fusionState();
        QVERIFY(!fusion.orientation.isNull());
    }

    void testImuComponentOrientation() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        IMU_MPU6050_Component imu("test_imu");
        imu.setOrientation("NED");
        QCOMPARE(imu.orientation(), QString("NED"));

        imu.setOrientation("ENU");
        QCOMPARE(imu.orientation(), QString("ENU"));
    }

    void testImuComponentSampleRate() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        IMU_MPU6050_Component imu("test_imu");
        imu.setSampleRateHz(500);
        QCOMPARE(imu.sampleRateHz(), 500);

        // Test validation
        imu.setSampleRateHz(100);
        auto errors = imu.validate();
        QVERIFY(errors.isEmpty());

        imu.setSampleRateHz(2000); // Out of range
        errors = imu.validate();
        QVERIFY(!errors.isEmpty());
    }

    void testImuComponentI2cAddress() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        IMU_MPU6050_Component imu("test_imu");
        imu.setI2cAddress(0x68);
        QCOMPARE(imu.i2cAddress(), 0x68);

        imu.setI2cAddress(0x69);
        QCOMPARE(imu.i2cAddress(), 0x69);

        // Test validation
        imu.setI2cAddress(0x70); // Invalid
        auto errors = imu.validate();
        QVERIFY(!errors.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestImuBridge)
#include "test_imu_bridge.moc"