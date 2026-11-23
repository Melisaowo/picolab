#include <QtTest/QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>

#include "circuit_schema_loader.h"
#include "emulator.h"
#include "logger.h"

using namespace picolab;

class TestCircuitBindingSimple : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        Logger::initialize(QTemporaryDir().path(), LogLevel::Debug);
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void testEmulatorBinding_ManualBinding() {
        // Test EmulatorBinding directly without loading a full circuit
        Emulator emulator;
        CircuitSchemaLoader::EmulatorBinding binding;

        // Storage for manual GPIO register simulation
        QMap<uint32_t, uint32_t> gpioStorage;

        // Manually add some bindings with callbacks that store/read values
        binding.bindGpio(4, "mpu6050:SDA",
            [&gpioStorage](const QString& net, bool isOutput, uint32_t& value) {
                Q_UNUSED(net);
                if (isOutput) {
                    gpioStorage[4] = value;
                } else {
                    value = gpioStorage.value(4, 0);
                }
            });
        binding.bindGpio(5, "mpu6050:SCL",
            [&gpioStorage](const QString& net, bool isOutput, uint32_t& value) {
                Q_UNUSED(net);
                if (isOutput) {
                    gpioStorage[5] = value;
                } else {
                    value = gpioStorage.value(5, 0);
                }
            });
        binding.bindGpio(20, "esc1:SIGNAL",
            [&gpioStorage](const QString& net, bool isOutput, uint32_t& value) {
                Q_UNUSED(net);
                if (isOutput) {
                    gpioStorage[20] = value;
                } else {
                    value = gpioStorage.value(20, 0);
                }
            });
        binding.bindGpio(26, "adc:battery",
            [&gpioStorage](const QString& net, bool isOutput, uint32_t& value) {
                Q_UNUSED(net);
                if (isOutput) {
                    gpioStorage[26] = value;
                } else {
                    value = gpioStorage.value(26, 0);
                }
            });

        // Test GPIO bindings - net names
        QCOMPARE(binding.getNetForGpio(4), QString("mpu6050:SDA"));
        QCOMPARE(binding.getNetForGpio(5), QString("mpu6050:SCL"));
        QCOMPARE(binding.getNetForGpio(20), QString("esc1:SIGNAL"));
        QCOMPARE(binding.getNetForGpio(26), QString("adc:battery"));
        QVERIFY(binding.getNetForGpio(10).isEmpty());

        // Test GPIO write/read through binding callbacks
        binding.processGpioWrite(4, 1);
        uint32_t value = 0;
        binding.processGpioRead(4, value);
        QCOMPARE(value, 1u);

        binding.processGpioWrite(20, 1);
        value = 0;
        binding.processGpioRead(20, value);
        QCOMPARE(value, 1u);

        // Test connectToEmulator
        binding.connectToEmulator(&emulator);

        // Test emulator peripheral access after connection
        Gpio* gpio = emulator.gpio();
        QVERIFY(gpio != nullptr);

        // Note: GPIO read/write requires emulator to be started for full functionality
        // This is tested in test_emulator_gpio test suite

        // Test I2C peripheral
        I2CPeripheral* i2c = emulator.i2c();
        QVERIFY(i2c != nullptr);

        // Test PWM peripheral
        Pwm* pwm = emulator.pwm();
        QVERIFY(pwm != nullptr);

        // Test ADC peripheral
        Adc* adc = emulator.adc();
        QVERIFY(adc != nullptr);

        // Test UART peripheral
        UartPeripheral* uart = emulator.uart();
        QVERIFY(uart != nullptr);

        // Test SPI peripheral
        Spi* spi = emulator.spi();
        QVERIFY(spi != nullptr);
    }

    void testEmulatorBinding_Basic() {
        // Quick sanity test - just create binding and emulator
        Emulator emulator;
        CircuitSchemaLoader::EmulatorBinding binding;

        binding.bindGpio(4, "test:net", [](const QString&, bool, uint32_t){});
        QVERIFY(binding.getNetForGpio(4) == "test:net");
        QVERIFY(binding.getNetForGpio(5).isEmpty());
    }

    void testEmulatorBinding_I2CBinding() {
        Emulator emulator;
        CircuitSchemaLoader::EmulatorBinding binding;

        // Add I2C binding for MPU6050
        binding.bindI2c(0, 0x68, "mpu6050:i2c",
            [](const QString& net, bool isOutput, uint32_t value) {
                Q_UNUSED(net);
                Q_UNUSED(isOutput);
                Q_UNUSED(value);
            });

        binding.connectToEmulator(&emulator);

        // Verify I2C peripheral exists
        I2CPeripheral* i2c = emulator.i2c();
        QVERIFY(i2c != nullptr);
    }

    void testEmulatorBinding_PWMBinding() {
        Emulator emulator;
        CircuitSchemaLoader::EmulatorBinding binding;

        // Add PWM binding for ESC (GPIO20 = PWM slice 10, channel 0)
        binding.bindPwm(10, 0, "esc1:signal",
            [](const QString& net, bool isOutput, uint32_t value) {
                Q_UNUSED(net);
                Q_UNUSED(isOutput);
                Q_UNUSED(value);
            });

        binding.connectToEmulator(&emulator);

        // Verify PWM peripheral exists
        Pwm* pwm = emulator.pwm();
        QVERIFY(pwm != nullptr);
    }

    void testEmulatorBinding_ADCBinding() {
        Emulator emulator;
        CircuitSchemaLoader::EmulatorBinding binding;

        // Add ADC binding for battery monitoring (GPIO26 = ADC0)
        binding.bindAdc(0, "adc:battery",
            [](const QString& net, bool isOutput, uint32_t value) {
                Q_UNUSED(net);
                Q_UNUSED(isOutput);
                Q_UNUSED(value);
            });

        binding.connectToEmulator(&emulator);

        // Verify ADC peripheral exists
        Adc* adc = emulator.adc();
        QVERIFY(adc != nullptr);
    }

    void testEmulatorBinding_UARTBinding() {
        Emulator emulator;
        CircuitSchemaLoader::EmulatorBinding binding;

        // Add UART binding for RC receiver
        binding.bindUart(0, "rc:tx", "rc:rx",
            [](const QString& net, bool isOutput, uint32_t value) {
                Q_UNUSED(net);
                Q_UNUSED(isOutput);
                Q_UNUSED(value);
            });

        binding.connectToEmulator(&emulator);

        // Verify UART peripheral exists
        UartPeripheral* uart = emulator.uart();
        QVERIFY(uart != nullptr);
    }

    void testEmulatorBinding_SPIBinding() {
        Emulator emulator;
        CircuitSchemaLoader::EmulatorBinding binding;

        // Add SPI binding
        binding.bindSpi(0, 17, "spi0:cs",
            [](const QString& net, bool isOutput, uint32_t value) {
                Q_UNUSED(net);
                Q_UNUSED(isOutput);
                Q_UNUSED(value);
            });

        binding.connectToEmulator(&emulator);

        // Verify SPI peripheral exists
        Spi* spi = emulator.spi();
        QVERIFY(spi != nullptr);
    }

    void testLoadTestCircuit() {
        // Test loading the test_circuit.json file
        // NOTE: This test requires GUI/QGraphicsItem components and will hang without proper Qt setup
        // Skipping for now - the manual binding tests above verify EmulatorBinding functionality
        QSKIP("Circuit loading requires QGraphicsItem/QApplication - tested separately");
    }

    void testCreateEmulatorBindingFromCircuit() {
        // NOTE: This test requires GUI/QGraphicsItem components
        QSKIP("Circuit loading requires QGraphicsItem/QApplication - tested separately");
    }

    void testGeneratePeripheralInit() {
        // NOTE: This test requires GUI/QGraphicsItem components
        QSKIP("Circuit loading requires QGraphicsItem/QApplication - tested separately");
    }

    void testValidateFirmwarePins() {
        // NOTE: This test requires GUI/QGraphicsItem components
        QSKIP("Circuit loading requires QGraphicsItem/QApplication - tested separately");
    }
};

QTEST_GUILESS_MAIN(TestCircuitBindingSimple)
#include "test_circuit_binding_simple.moc"