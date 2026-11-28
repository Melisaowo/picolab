#include <QtTest/QtTest>
#include <QFile>
#include <QTemporaryDir>

#include "emulator.h"
#include "logger.h"
#include "peripherals/gpio.h"

using namespace picolab;

// End-to-end check of the GENERIC firmware boot path (reset handler -> SDK
// runtime_init -> main) on real Pico SDK built firmware. The firmware_blink
// fixture (tests/emulator/fixtures/firmware_blink/) toggles the default LED
// pin in a deterministic counter loop; the test watches the pin value change
// over emulated time. Skips when the fixture has not been built - it needs
// the ARM cross toolchain; the CI firmware job builds it.
class TestFirmwareE2E : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        Logger::initialize(QTemporaryDir().path(), LogLevel::Warning);
        QLoggingCategory::setFilterRules("picolab.emulator.debug=false");
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void testBlinkBootsAndTogglesGpio() {
        QString elfPath = qEnvironmentVariable("PICOLAB_TEST_ELF_PATH");
        if (elfPath.isEmpty()) {
            elfPath = QString(TEST_SOURCE_DIR) + "/fixtures/firmware_blink.elf";
        }
        if (!QFile::exists(elfPath)) {
            QSKIP("firmware_blink.elf fixture not built - needs the ARM cross toolchain (see tests/emulator/fixtures/firmware_blink/)");
        }

        Emulator emu;
        QVERIFY2(emu.loadFirmware(elfPath),
                 qPrintable("load failed: " + emu.lastError()));

        // Generic boot: PC must land in the firmware's own flash code (the
        // fixture-specific jump-to-main glue is disabled for this ELF)
        const uint32_t pc = emu.registers().r[15] & ~1u;
        QVERIFY2(pc >= 0x10000000u && pc < 0x10200000u,
                 qPrintable(QString("PC not in flash: 0x%1")
                                .arg(pc, 8, 16, QChar('0'))));

        emu.start();
        QCOMPARE(emu.state(), Emulator::State::Running);

        // Run in slices like the Emulate menu does and watch the LED pin
        constexpr uint32_t ledMask = 1u << 25; // PICO_DEFAULT_LED_PIN
        const uint32_t firstValue = emu.gpio()->readMasked(ledMask) & ledMask;
        bool toggled = false;
        for (int slice = 0; slice < 25 && !toggled; ++slice) {
            emu.run(200000, std::chrono::milliseconds(5000));
            if ((emu.gpio()->readMasked(ledMask) & ledMask) != firstValue) {
                toggled = true;
            }
        }
        QVERIFY2(toggled, "LED pin (GPIO25) never toggled - generic firmware "
                          "boot or GPIO emulation is broken");
        QVERIFY(emu.state() != Emulator::State::Error);
    }
};

QTEST_MAIN(TestFirmwareE2E)
#include "test_firmware_e2e.moc"
