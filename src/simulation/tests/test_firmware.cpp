#include <QtTest/QtTest>
#include "firmware_interface.h"
#include "physics_engine.h"
#include "mavlink_interface.h"
#include <QQuaternion>
#include <QVector3D>

using namespace picolab::simulation;
using namespace picolab::physics;

class TestFirmware : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        qDebug("=== Firmware Interface Tests ===");
    }

    void testFirmwareCreation() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        MavlinkInterface mavlink;
        FirmwareInterface firmware(&physicsEngine, &mavlink);

        QVERIFY(firmware.flightMode() == FirmwareInterface::FlightMode::MANUAL);
        QVERIFY(!firmware.armed());
    }

    void testFirmwareStartStop() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        MavlinkInterface mavlink;
        FirmwareInterface firmware(&physicsEngine, &mavlink);

        firmware.start();
        QVERIFY(firmware.flightMode() == FirmwareInterface::FlightMode::MANUAL);

        firmware.stop();
    }

    void testArmDisarm() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        MavlinkInterface mavlink;
        FirmwareInterface firmware(&physicsEngine, &mavlink);
        firmware.start();

        // Simulate ARM command via MAVLink
        MavlinkIdentity id{1, 1};
        uint8_t seq = 0;

        QByteArray payload(33, 0);
        *reinterpret_cast<uint16_t*>(payload.data()) = 400; // MAV_CMD_COMPONENT_ARM_DISARM
        *reinterpret_cast<float*>(payload.data() + 2) = 1.0f;  // param1 = 1.0 (arm)

        MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::COMMAND_LONG), payload);
        QByteArray data = msg.serialize(id, seq);

        qDebug() << "Test: Sending ARM command, data size:" << data.size();
        qDebug() << "Test: Magic byte:" << QString::number(static_cast<uint8_t>(data[0]), 16);
        qDebug() << "Test: Length:" << static_cast<uint8_t>(data[1]);
        qDebug() << "Test: MsgID bytes:" << QString::number(static_cast<uint8_t>(data[7]), 16)
                 << QString::number(static_cast<uint8_t>(data[8]), 16) << QString::number(static_cast<uint8_t>(data[9]), 16);

        // Process through MAVLink interface
        mavlink.processBytes(data);

        qDebug() << "Test: After processBytes, armed:" << firmware.armed();

        // Check if armed
        QVERIFY(firmware.armed());

        // Disarm
        *reinterpret_cast<float*>(payload.data() + 2) = 0.0f;  // param1 = 0.0 (disarm)
        MavlinkMessage msg2(static_cast<uint32_t>(MavlinkMsgId::COMMAND_LONG), payload);
        QByteArray data2 = msg2.serialize(id, seq);
        mavlink.processBytes(data2);

        QVERIFY(!firmware.armed());

        firmware.stop();
    }

    void testModeChange() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        MavlinkInterface mavlink;
        FirmwareInterface firmware(&physicsEngine, &mavlink);
        firmware.start();

        // Send SET_MODE message (MAVLink v2)
        MavlinkIdentity id{1, 1};
        uint8_t seq = 0;

        QByteArray payload(6, 0);
        payload[0] = 1;  // target_system
        payload[1] = 1;  // base_mode (enabled)
        *reinterpret_cast<uint32_t*>(payload.data() + 2) = (2 << 24); // STABILIZE mode (PX4 main mode = 2)

        MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::SET_MODE), payload);
        QByteArray data = msg.serialize(id, seq);

        mavlink.processBytes(data);

        QCOMPARE(firmware.flightMode(), FirmwareInterface::FlightMode::STABILIZE);

        firmware.stop();
    }

    void testParameterUpdate() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        MavlinkInterface mavlink;
        FirmwareInterface firmware(&physicsEngine, &mavlink);
        firmware.start();

        // Set parameter via MAVLink
        mavlink.setParameter("MC_ROLL_P", 8.0f);
        QCOMPARE(mavlink.getParameter("MC_ROLL_P"), 8.0f);

        firmware.stop();
    }

    void testPidController() {
        PidController pid(1.0f, 0.1f, 0.05f, 1.0f);

        // Test step response
        float output = pid.update(1.0f, 0.01f); // error=1, dt=0.01
        QVERIFY(output > 0.0f);
        QVERIFY(output <= 1.0f);

        // Test with zero error
        output = pid.update(0.0f, 0.01f);
        QVERIFY(output < 1.0f); // Should decay due to derivative term

        // Test reset
        pid.reset();
        output = pid.update(1.0f, 0.01f);
        QVERIFY(output > 0.0f);
    }

    void testPidAntiWindup() {
        PidController pid(1.0f, 10.0f, 0.0f, 1.0f); // High I gain

        // Saturate the output
        for (int i = 0; i < 100; ++i) {
            pid.update(1.0f, 0.01f);
        }

        // Output should be clamped to max
        float output = pid.update(1.0f, 0.01f);
        QCOMPARE(output, 1.0f);

        // When error goes negative, should respond quickly (no windup)
        output = pid.update(-1.0f, 0.01f);
        QVERIFY(output < 1.0f);
    }

    void testPhysicsEngineIntegration() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        MavlinkInterface mavlink;
        FirmwareInterface firmware(&physicsEngine, &mavlink);
        firmware.start();

        // Arm the firmware
        MavlinkIdentity id{1, 1};
        uint8_t seq = 0;

        QByteArray payload(33, 0);
        *reinterpret_cast<uint16_t*>(payload.data()) = 400;
        *reinterpret_cast<float*>(payload.data() + 2) = 1.0f;
        MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::COMMAND_LONG), payload);
        QByteArray data = msg.serialize(id, seq);
        mavlink.processBytes(data);

        QVERIFY(firmware.armed());

        // Run a few control loops manually
        for (int i = 0; i < 10; ++i) {
            // Process MAVLink messages
            QCoreApplication::processEvents();
        }

        // Check physics state updated
        auto state = physicsEngine.state();
        QVERIFY(state.time >= 0);

        firmware.stop();
    }

    void testRcInputProcessing() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        MavlinkInterface mavlink;
        FirmwareInterface firmware(&physicsEngine, &mavlink);
        firmware.start();

        // Arm first
        MavlinkIdentity id{1, 1};
        uint8_t seq = 0;

        QByteArray payload(33, 0);
        *reinterpret_cast<uint16_t*>(payload.data()) = 400;
        *reinterpret_cast<float*>(payload.data() + 2) = 1.0f;
        MavlinkMessage armMsg(static_cast<uint32_t>(MavlinkMsgId::COMMAND_LONG), payload);
        QByteArray armData = armMsg.serialize(id, seq);
        mavlink.processBytes(armData);

        QVERIFY(firmware.armed());

        // Send RC channels
        std::array<uint16_t, 18> channels{};
        channels[0] = 1500; // Roll center
        channels[1] = 1500; // Pitch center
        channels[2] = 1500; // Throttle center
        channels[3] = 1500; // Yaw center
        for (int i = 4; i < 18; ++i) channels[i] = 1500;

        mavlink.sendRcChannels(channels, 255);

        // Process MAVLink
        QCoreApplication::processEvents();

        firmware.stop();
    }
};

QTEST_GUILESS_MAIN(TestFirmware)
#include "test_firmware.moc"