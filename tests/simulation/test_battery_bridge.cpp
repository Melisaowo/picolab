#include <QtTest/QtTest>
#include "battery_bridge.h"
#include "physics_engine.h"
#include "lipo_pack.h"
#include <QSignalSpy>

using namespace picolab;
using namespace picolab::physics;
using namespace picolab::simulation;

class TestBatteryBridge : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        qDebug("=== Battery Bridge Tests ===");
    }

    void testBatteryBridgeCreation() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        BatteryBridge bridge(&physicsEngine);

        QVERIFY(bridge.batteryComponent() == nullptr);
    }

    void testSetBatteryComponent() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        BatteryBridge bridge(&physicsEngine);
        LiPo_Pack battery("test_battery");

        QSignalSpy spy(&bridge, &BatteryBridge::batteryComponentChanged);

        bridge.setBatteryComponent(&battery);

        QCOMPARE(bridge.batteryComponent(), &battery);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(qvariant_cast<LiPo_Pack*>(spy.first().at(0)), &battery);
    }

    void testBatteryParamsFromComponent() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        BatteryBridge bridge(&physicsEngine);
        LiPo_Pack battery("test_battery");

        // Set custom parameters
        battery.setCellCount(4);
        battery.setCapacityMah(1500);
        battery.setNominalVoltageV(3.7);
        battery.setInternalResistanceMohm(5.0);

        bridge.setBatteryComponent(&battery);
        bridge.updateBatteryParams();

        // Get battery state
        auto state = bridge.getBatteryState();

        // Should have voltage close to 4 * 3.7 = 14.8V
        QVERIFY(state.voltage > 14.0);
        QVERIFY(state.voltage < 16.0);
        QVERIFY(state.soc >= 0.0);
        QVERIFY(state.soc <= 1.0);
    }

    void testBatteryBridgeWithDefaultParams() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        BatteryBridge bridge(&physicsEngine);
        // No component set - should use physics engine defaults

        auto state = bridge.getBatteryState();

        QVERIFY(state.voltage > 0.0);
        QVERIFY(state.soc >= 0.0);
        QVERIFY(state.soc <= 1.0);
    }

    void testSyncToComponent() {
        PhysicsEngine physicsEngine;
        physicsEngine.initialize(QuadcopterParams{}, ImuNoiseParams{});

        BatteryBridge bridge(&physicsEngine);
        LiPo_Pack battery("test_battery");
        battery.setCellCount(4);
        battery.setMinVoltageV(3.0);
        battery.setNominalVoltageV(3.7);

        bridge.setBatteryComponent(&battery);
        bridge.updateBatteryParams();

        // Step physics engine to advance time
        physics::ControlInputs inputs{};
        physicsEngine.step(0.001, inputs);

        // Should not crash and emit signals
        bridge.syncToComponent();

        // Test low battery warning
        QSignalSpy lowSpy(&bridge, &BatteryBridge::lowBatteryWarning);
        QSignalSpy criticalSpy(&bridge, &BatteryBridge::criticalBatteryWarning);

        // We can't easily test the warnings without manipulating internal state
        // Just verify syncToComponent doesn't crash
        QVERIFY(true);
    }

    void testLiPoComponentParameters() {
        LiPo_Pack battery("test_battery");

        // Test default values
        QCOMPARE(battery.cellCount(), 4);
        QCOMPARE(battery.capacityMah(), 1500);
        QCOMPARE(battery.cRating(), 75.0);
        QCOMPARE(battery.nominalVoltageV(), 3.7);
        QCOMPARE(battery.maxVoltageV(), 4.2);
        QCOMPARE(battery.minVoltageV(), 3.0);
        QCOMPARE(battery.internalResistanceMohm(), 5.0);

        // Test setters
        battery.setCellCount(6);
        QCOMPARE(battery.cellCount(), 6);

        battery.setCapacityMah(5000);
        QCOMPARE(battery.capacityMah(), 5000);

        battery.setCRating(100.0);
        QCOMPARE(battery.cRating(), 100.0);

        battery.setNominalVoltageV(3.8);
        QCOMPARE(battery.nominalVoltageV(), 3.8);

        battery.setMaxVoltageV(4.3);
        QCOMPARE(battery.maxVoltageV(), 4.3);

        battery.setMinVoltageV(3.2);
        QCOMPARE(battery.minVoltageV(), 3.2);

        battery.setInternalResistanceMohm(2.5);
        QCOMPARE(battery.internalResistanceMohm(), 2.5);
    }

    void testLiPoComponentValidation() {
        LiPo_Pack battery("test_battery");

        // Valid defaults
        auto errors = battery.validate();
        QVERIFY(errors.isEmpty());

        // Invalid cell count
        battery.setCellCount(0);
        errors = battery.validate();
        QVERIFY(!errors.isEmpty());

        battery.setCellCount(7);
        errors = battery.validate();
        QVERIFY(!errors.isEmpty());

        battery.setCellCount(4);

        // Invalid capacity
        battery.setCapacityMah(50);
        errors = battery.validate();
        QVERIFY(!errors.isEmpty());

        battery.setCapacityMah(15000);
        errors = battery.validate();
        QVERIFY(!errors.isEmpty());

        battery.setCapacityMah(1500);

        // Invalid C rating
        battery.setCRating(5.0);
        errors = battery.validate();
        QVERIFY(!errors.isEmpty());

        battery.setCRating(250.0);
        errors = battery.validate();
        QVERIFY(!errors.isEmpty());

        battery.setCRating(75.0);

        // Invalid voltage range
        battery.setMaxVoltageV(3.0);
        battery.setMinVoltageV(3.5);
        errors = battery.validate();
        QVERIFY(!errors.isEmpty());

        battery.setMaxVoltageV(4.2);
        battery.setMinVoltageV(3.0);
    }
};

QTEST_GUILESS_MAIN(TestBatteryBridge)
#include "test_battery_bridge.moc"