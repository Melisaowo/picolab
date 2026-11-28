#include <QtTest/QtTest>
#include <QFile>
#include <QTemporaryDir>
#include <algorithm>
#include <cmath>

#include "emulator.h"
#include "logger.h"
#include "physics_engine.h"
#include "emulator_bridge.h"

using namespace picolab;

// End-to-end proof of the spec's 12.7 flight-controller feedback loop on real
// Pico SDK built firmware (tests/emulator/fixtures/firmware_quad/, the same
// code as the IDE's Quadcopter Flight Controller template):
//   physics -> MPU6050 registers -> firmware I2C reads
//   firmware PWM writes -> EmulatorBridge -> physics motor commands
// The aircraft starts tilted; the firmware's example stabilizer must drive it
// back toward level. Skips when the fixture is absent (needs the ARM cross
// toolchain; the CI firmware job builds it).
class TestQuadLoop : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        Logger::initialize(QTemporaryDir().path(), LogLevel::Warning);
        QLoggingCategory::setFilterRules("picolab.emulator.debug=false");
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void testFirmwareStabilizesQuad() {
        QString elfPath = qEnvironmentVariable("PICOLAB_TEST_ELF_PATH");
        if (elfPath.isEmpty()) {
            elfPath = QString(TEST_SOURCE_DIR) + "/fixtures/firmware_quad.elf";
        }
        if (!QFile::exists(elfPath)) {
            QSKIP("firmware_quad.elf fixture not built - needs the ARM cross toolchain (see tests/emulator/fixtures/firmware_quad/)");
        }

        Emulator emu;
        QVERIFY2(emu.loadFirmware(elfPath),
                 qPrintable("load failed: " + emu.lastError()));

        physics::PhysicsEngine engine;
        physics::QuadcopterParams params;
        physics::ImuNoiseParams imuParams;
        engine.initialize(params, imuParams);

        simulation::EmulatorBridge bridge(&emu, &engine);

        // Start tilted 14 degrees in roll
        const double initialTiltDeg = 14.0;
        physics::State initial;
        initial.orientation = QQuaternion::fromAxisAndAngle(1, 0, 0, float(initialTiltDeg));
        engine.setInitialState(initial);
        bridge.updateImu();

        emu.start();

        // Each slice: 1M emu cycles = 8 ms of firmware time at 125 MHz.
        // 120 slices = ~1 s of firmware control loop (~250 iterations).
        constexpr double kSliceCycles = 1'000'000.0;
        constexpr double kSliceDt = kSliceCycles / 125e6;

        double minTiltDeg = 1e9;
        double maxMotor = 0.0;
        bool sawCurrent = false;

        for (int slice = 0; slice < 120; ++slice) {
            bridge.updateImu(); // fresh sensor data before the firmware slice
            emu.run(uint32_t(kSliceCycles));

            physics::ControlInputs inputs = bridge.readMotorCommands();
            inputs.dt = kSliceDt;
            engine.step(inputs.dt, inputs); // firmware motor outputs move the quad

            for (int m = 0; m < 4; ++m) {
                maxMotor = std::max(maxMotor, inputs.motorCmds[m]);
            }
            sawCurrent = sawCurrent || engine.getBatteryState().current > 0.2;
            const double tiltDeg =
                std::abs(double(engine.state().orientation.toEulerAngles().x()));
            minTiltDeg = std::min(minTiltDeg, tiltDeg);
        }

        // The firmware must drive the motors through the emulator's PWM...
        QVERIFY2(maxMotor > 0.2,
                 qPrintable(QString("motors never spooled up (max command %1)")
                                .arg(maxMotor)));
        QVERIFY2(sawCurrent, "battery never drew current - motors not running");

        // ...and the example stabilizer must reduce the tilt
        QVERIFY2(minTiltDeg < 0.7 * initialTiltDeg,
                 qPrintable(QString("tilt never reduced below %1 deg (min %2 deg)")
                                .arg(0.7 * initialTiltDeg).arg(minTiltDeg)));

        // The loop must not corrupt the simulation state
        QVERIFY(emu.state() != Emulator::State::Error);
    }
};

QTEST_MAIN(TestQuadLoop)
#include "test_quad_loop.moc"
