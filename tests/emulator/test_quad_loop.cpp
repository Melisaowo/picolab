#include <QtTest/QtTest>
#include <QFile>
#include <QTemporaryDir>
#include <QtEndian>
#include <algorithm>
#include <cmath>

#include "emulator.h"
#include "logger.h"
#include "physics_engine.h"
#include "emulator_bridge.h"
#include "devices/mpu6050.h"
#include "peripherals/timer.h"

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

    void testDshotAndLockstep() {
        Emulator emu;
        physics::PhysicsEngine engine;
        engine.initialize({}, {});
        simulation::EmulatorBridge bridge(&emu, &engine);

        // Thumb program configures GPIO0 as a SIO output, then emits a
        // DShot600 frame for throttle 2047 (0xFFEE including checksum).
        QList<quint16> code{
            0x4804, 0x2105, 0x6041, // GPIO0_CTRL = GPIO_FUNC_SIO
            0x4804, 0x2101, 0x6241, // SIO GPIO_OE_SET = 1
            0xe006, 0xbf00, 0xbf00, 0xbf00,
            0x4000, 0x4001,         // IO_BANK0_BASE
            0x0000, 0xd000,         // SIO_BASE
        };
        auto appendFrame = [&code](quint16 frame) {
            for (int bit = 15; bit >= 0; --bit) {
                const int width = (frame & (1u << bit)) ? 156 : 78;
                code.append(0x6141); // str r1, [r0, #20] (GPIO_OUT_SET)
                code.append(QList<quint16>(width - 1, 0xbf00));
                code.append(0x6181); // str r1, [r0, #24] (GPIO_OUT_CLR)
                code.append(QList<quint16>(207 - width, 0xbf00));
            }
        };
        appendFrame(0xffe0); // invalid checksum
        code.append(QList<quint16>(250, 0xbf00));
        appendFrame(0xffee);
        code.append(0xe7fe); // b .

        QByteArray program(code.size() * 2, '\0');
        for (qsizetype i = 0; i < code.size(); ++i) {
            qToLittleEndian(code[i], program.data() + i * 2);
        }
        constexpr uint32_t base = 0x20000000;
        QVERIFY(emu.writeMemory(base, reinterpret_cast<const uint8_t*>(program.constData()),
                                size_t(program.size())));
        emu.cpu()->setPc(base | 1);
        emu.start();
        bridge.step(3500);
        QCOMPARE(bridge.readMotorCommands().motorCmds[0], 0.0);
        bridge.step(1500);
        QCOMPARE(bridge.readMotorCommands().motorCmds[0], 0.0);
        bridge.step(2000);
        QCOMPARE(bridge.readMotorCommands().motorCmds[0], 1.0);
        QVERIFY(engine.getMotorRpms()[0] > 0.0);
        QCOMPARE(emu.cpu()->getCycleCount(), 7000u);
        QCOMPARE(emu.timer()->timeUs(), 56u);
        QCOMPARE(engine.state().time, 7000.0 / Emulator::ClockFrequencyHz);
        emu.pause();
        bridge.step(500);
        QCOMPARE(emu.timer()->timeUs(), 56u);
        QCOMPARE(engine.state().time, 7000.0 / Emulator::ClockFrequencyHz);
        emu.reset();
        QCOMPARE(emu.timer()->timeUs(), 0u);
        QCOMPARE(bridge.readMotorCommands().motorCmds[0], 0.0);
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
        QSignalSpy registerReads(emu.mpu6050(), &MPU6050Device::registerRead);

        emu.start();

        // Match the IDE's 2 ms slice at 1x speed.
        constexpr uint32_t kSliceCycles = Emulator::ClockFrequencyHz / 500;

        double minTiltDeg = 1e9;
        double maxMotor = 0.0;
        bool sawCurrent = false;

        for (int slice = 0; slice < 480; ++slice) {
            bridge.step(kSliceCycles);
            const auto inputs = bridge.readMotorCommands();

            for (int m = 0; m < 4; ++m) {
                maxMotor = std::max(maxMotor, inputs.motorCmds[m]);
            }
            sawCurrent = sawCurrent || engine.getBatteryState().current > 1.4;
            const double tiltDeg =
                std::abs(double(engine.state().orientation.toEulerAngles().x()));
            minTiltDeg = std::min(minTiltDeg, tiltDeg);
        }

        QVERIFY(std::any_of(registerReads.cbegin(), registerReads.cend(), [](const auto& args) {
            return args.at(0).toUInt() == uint8_t(MPU6050Device::Reg::ACCEL_YOUT_H)
                && args.at(1).toUInt() != 0;
        }));
        QCOMPARE(emu.timer()->timeUs(), 960000u);
        QVERIFY(std::abs(engine.state().time - 0.96) < 1e-10);

        // The firmware must drive the motors through the emulator's PWM...
        QVERIFY2(maxMotor > 0.2,
                 qPrintable(QString("motors never spooled up (max command %1)")
                                .arg(maxMotor)));
        QVERIFY2(sawCurrent, "battery current never rose above the idle load");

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
