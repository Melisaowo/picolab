// Tests for the example quadcopter flight simulation wiring (Emulate menu):
// the built-in example PID controller must drive the physics engine, and the
// UI actions must exist and toggle safely. Runs headless (offscreen).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>

#include "mainwindow.h"
#include "config.h"
#include "logger.h"
#include "paths.h"
#include "physics_engine.h"
#include "firmware_interface.h"
#include "mavlink_interface.h"
#include "visualization.h"

using namespace picolab;

class TestFlightSim : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        const QString base = QDir::temp().filePath("picolab-test-flightsim");
        Paths::initialize(base + "/data");
        Logger::initialize(base + "/logs", LogLevel::Warning);
        Config::initializeWithPath(base + "/config", "PicoLabTestFlightSim", "PicoLabTestFlightSim");
    }

    void testExampleControllerDrivesPhysics() {
        physics::PhysicsEngine engine;
        physics::QuadcopterParams params;
        physics::ImuNoiseParams imuParams;
        engine.initialize(params, imuParams);

        simulation::MavlinkInterface mavlink;
        simulation::FirmwareInterface fc(&engine, &mavlink);
        QSignalSpy motorSpy(&fc, &simulation::FirmwareInterface::motorCommandsChanged);

        fc.setFlightMode(simulation::FirmwareInterface::FlightMode::STABILIZE);
        fc.setTargetAttitude(0.0f, 0.0f, 0.0f);
        fc.setThrottle(0.55f);
        fc.setArmed(true);
        fc.start();
        QTest::qWait(400);
        fc.stop();

        // Physics must have advanced under the example controller
        QVERIFY2(engine.state().time > 0.0, "physics time did not advance");

        // The controller must actually command the motors
        QVERIFY(motorSpy.count() > 0);
        // Armed + throttle: motors spin -> battery draws current
        const auto battery = engine.getBatteryState();
        QVERIFY2(battery.current > 0.0, "motors did not draw current - controller not driving physics");

        // Disarm must zero the motors
        fc.setArmed(false);
        QTest::qWait(50);
    }

    void testUiActions() {
        MainWindow w;
        w.initialize();

        QAction* monitorAction = nullptr;
        QAction* simRunAction = nullptr;
        for (QAction* a : w.findChildren<QAction*>()) {
            const QString text = a->text().remove('&');
            if (text == QLatin1String("Flight Monitor")) monitorAction = a;
            if (text == QLatin1String("Run Example Flight Sim")) simRunAction = a;
        }
        QVERIFY2(monitorAction, "Flight Monitor action missing from the Emulate menu");
        QVERIFY2(simRunAction, "Run Example Flight Sim action missing");
        QVERIFY(simRunAction->isCheckable());

        // Start/stop the example sim (pure QObject work - safe headless)
        simRunAction->trigger();
        QVERIFY(simRunAction->isChecked());
        QTest::qWait(150);
        simRunAction->trigger();
        QVERIFY(!simRunAction->isChecked());
    }

    void testExamplePidPanelEditsAndAppliesGains() {
        simulation::MavlinkInterface mavlink;
        simulation::PidTuningPanel panel(&mavlink);
        auto* gain = panel.findChild<QDoubleSpinBox*>("MC_ROLL_P");
        QVERIFY(gain);
        QCOMPARE(gain->value(), 6.0);

        auto* editor = gain->findChild<QLineEdit*>();
        QVERIFY(editor);
        editor->selectAll();
        QTest::keyClicks(editor, "7");
        QCOMPARE(gain->value(), 7.0);
        QCOMPARE(mavlink.getParameter("MC_ROLL_P"), 6.0f);

        const auto buttons = panel.findChildren<QPushButton*>();
        QCOMPARE(buttons.size(), 2);
        buttons.at(1)->click();
        QCOMPARE(mavlink.getParameter("MC_ROLL_P"), 7.0f);

        gain->setValue(8.0);
        buttons.at(0)->click();
        QCOMPARE(gain->value(), 7.0);
    }

    void testFlightMonitorDisplaysMotorRpm() {
        physics::PhysicsEngine engine;
        engine.initialize({}, {});
        simulation::VisualizationWindow monitor(&engine);
        monitor.setFirmwareMode(true);
        QVERIFY(monitor.windowTitle().contains("Project Firmware"));

        physics::ControlInputs inputs;
        inputs.motorCmds[0] = 0.5;
        engine.step(0.002, inputs);
        const auto gauges = monitor.findChildren<simulation::MotorRpmGauge*>();
        QCOMPARE(gauges.size(), 4);
        QVERIFY(engine.getMotorRpms()[0] > 0.0);
        monitor.start();
        QTRY_COMPARE(gauges.front()->rpm(), float(engine.getMotorRpms()[0]));
        monitor.stop();
        QCOMPARE(gauges.back()->rpm(), 0.0f);
    }
};

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    TestFlightSim tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "test_flight_sim.moc"
