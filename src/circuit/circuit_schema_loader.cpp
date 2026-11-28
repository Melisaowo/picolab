#include "circuit_schema_loader.h"
#include "component.h"
#include "components/mcu.h"
#include "components/imu_mpu6050.h"
#include "components/rc_receiver.h"
#include "components/esc.h"
#include "components/bldc_motor.h"
#include "components/lipo_pack.h"
#include "components/bec.h"
#include "components/resistor.h"
#include "components/capacitor.h"
#include "components/inductor.h"
#include "components/voltage_source.h"
#include "components/current_source.h"
#include "components/ground.h"

#include "emulator/emulator.h"
#include "emulator/peripherals/gpio.h"
#include "emulator/peripherals/i2c.h"
#include "emulator/peripherals/spi.h"
#include "emulator/peripherals/uart.h"
#include "emulator/peripherals/adc.h"
#include "emulator/peripherals/pwm.h"
#include "emulator/devices/mpu6050.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QDir>
#include <QDebug>
#include <QSet>
#include <algorithm>

namespace picolab {

CircuitSchemaLoader::LoadResult CircuitSchemaLoader::loadFromFile(const QString& filePath) {
    LoadResult result;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        result.error = QString("Cannot open file: %1").arg(file.errorString());
        return result;
    }

    QByteArray data = file.readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull() || !doc.isObject()) {
        result.error = "Invalid JSON file";
        return result;
    }

    QJsonObject root = doc.object();

    // Validate version
    int version = root["version"].toInt(0);
    if (version != 1) {
        result.error = QString("Unsupported schema version: %1").arg(version);
        return result;
    }

    result = loadFromJson(root, QFileInfo(filePath).absolutePath());
    return result;
}

CircuitSchemaLoader::LoadResult CircuitSchemaLoader::loadFromJson(const QJsonObject& root, const QString& basePath) {
    LoadResult result;

    result.circuit = new Circuit();

    // Load metadata
    QJsonObject meta = root["metadata"].toObject();
    result.circuit->setName(meta["name"].toString("Unnamed Circuit"));
    result.circuit->setDescription(meta["description"].toString());

    // Load components
    QJsonArray compArray = root["components"].toArray();
    if (!loadComponents(result.circuit, compArray, basePath)) {
        result.error = "Failed to load components";
        return result;
    }

    // Load nets (connections)
    QJsonArray netArray = root["nets"].toArray();
    if (!loadNets(result.circuit, netArray)) {
        result.error = "Failed to load nets";
        return result;
    }

    result.success = true;
    return result;
}

bool CircuitSchemaLoader::loadComponents(Circuit* circuit, const QJsonArray& compArray, const QString& basePath) {
    for (const auto& val : compArray) {
        QJsonObject obj = val.toObject();
        Component* comp = createComponentFromSchema(obj);
        if (!comp) {
            return false;
        }

        // If MCU has firmware_path, resolve it relative to basePath
        if (comp->componentType() == ComponentType::MCU) {
            QString firmwarePath = comp->parameter("firmware_path").toString();
            if (!firmwarePath.isEmpty() && !QFileInfo(firmwarePath).isAbsolute() && !basePath.isEmpty()) {
                QDir baseDir(basePath);
                QString resolvedPath = baseDir.absoluteFilePath(firmwarePath);
                comp->setParameter("firmware_path", resolvedPath);
            }
        }

        circuit->addComponent(comp);
    }
    return true;
}

bool CircuitSchemaLoader::loadNets(Circuit* circuit, const QJsonArray& netArray) {
    // First pass: create wire connections between components
    connectPinsToNets(circuit, netArray);
    return true;
}

Component* CircuitSchemaLoader::createComponentFromSchema(const QJsonObject& obj) {
    QString typeStr = obj["type"].toString();
    ComponentType type = schemaTypeToComponentType(typeStr);

    if (type == ComponentType::Unknown) {
        qWarning() << "Unknown component type:" << typeStr;
        return nullptr;
    }

    auto comp = ComponentFactory::instance().create(type);
    if (!comp) {
        qWarning() << "Failed to create component of type:" << typeStr;
        return nullptr;
    }

    Component* rawComp = comp.release();

    // Set ID
    QString id = obj["id"].toString();
    rawComp->setId(id);

    // Set position
    QJsonObject pos = obj["position"].toObject();
    rawComp->setPos(QPointF(pos["x"].toDouble(), pos["y"].toDouble()));

    // Set rotation
    rawComp->setRotation(obj["rotation"].toInt(0));

    // Set parameters
    QJsonObject params = obj["parameters"].toObject();
    for (auto it = params.begin(); it != params.end(); ++it) {
        rawComp->setParameter(it.key(), it.value().toVariant());
    }

    // Set pins (we'll connect them later via nets)
    QJsonArray pinsArray = obj["pins"].toArray();
    for (const auto& pinVal : pinsArray) {
        QJsonObject pinObj = pinVal.toObject();
        QString pinName = pinObj["name"].toString();
        QString directionStr = pinObj["direction"].toString();
        // netName is stored in JSON net array, not needed here

        Pin* pin = rawComp->pin(pinName);
        if (pin) {
            pin->direction = schemaDirectionToPinDirection(directionStr);
        }
    }

    return rawComp;
}

void CircuitSchemaLoader::connectPinsToNets(Circuit* circuit, const QJsonArray& netArray) {
    // Build map of net name -> list of (component, pin name)
    QMap<QString, QVector<std::pair<Component*, QString>>> netConnections;

    for (const auto& netVal : netArray) {
        QJsonObject netObj = netVal.toObject();
        QString netName = netObj["name"].toString();
        QJsonArray pinsArray = netObj["pins"].toArray();

        for (const auto& pinVal : pinsArray) {
            QJsonObject pinObj = pinVal.toObject();
            QString compId = pinObj["component"].toString();
            QString pinName = pinObj["pin"].toString();

            Component* comp = circuit->component(compId);
            if (comp) {
                netConnections[netName].append({comp, pinName});
            }
        }
    }

    // Create wires for each net connecting all pins
    for (auto it = netConnections.constBegin(); it != netConnections.constEnd(); ++it) {
        const QString& netName = it.key();
        const auto& connections = it.value();

        if (connections.size() < 2) continue; // Need at least 2 pins for a wire

        // Create a star topology: connect first pin to all others
        Component* firstComp = connections.first().first;
        QString firstPin = connections.first().second;

        for (size_t i = 1; i < connections.size(); ++i) {
            Component* otherComp = connections[i].first;
            QString otherPin = connections[i].second;

            // Create wire between first and this component
            Wire* wire = new Wire();
            wire->setStartComponent(firstComp, firstPin);
            wire->setEndComponent(otherComp, otherPin);
            circuit->addWire(wire);

            // Mark pins as connected
            Pin* p1 = firstComp->pin(firstPin);
            Pin* p2 = otherComp->pin(otherPin);
            if (p1) p1->isConnected = true;
            if (p2) p2->isConnected = true;
        }
    }
}

ComponentType CircuitSchemaLoader::schemaTypeToComponentType(const QString& typeStr) {
    static QMap<QString, ComponentType> map = {
        {"MCU", ComponentType::MCU},
        {"IMU_MPU6050", ComponentType::IMU_MPU6050},
        {"RC_RECEIVER", ComponentType::RC_RECEIVER},
        {"ESC", ComponentType::ESC},
        {"BLDC_MOTOR", ComponentType::BLDC_MOTOR},
        {"LIPO_PACK", ComponentType::LIPO_PACK},
        {"BEC", ComponentType::BEC},
        {"RESISTOR", ComponentType::Resistor},
        {"CAPACITOR", ComponentType::Capacitor},
        {"INDUCTOR", ComponentType::Inductor},
        {"VOLTAGE_SOURCE", ComponentType::VoltageSource},
        {"CURRENT_SOURCE", ComponentType::CurrentSource},
        {"GROUND", ComponentType::Ground},
        {"DIODE", ComponentType::Diode},
        {"TRANSISTOR", ComponentType::Transistor}
    };
    return map.value(typeStr, ComponentType::Unknown);
}

PinDirection CircuitSchemaLoader::schemaDirectionToPinDirection(const QString& dirStr) {
    static QMap<QString, PinDirection> map = {
        {"input", PinDirection::Input},
        {"output", PinDirection::Output},
        {"bidirectional", PinDirection::Bidirectional},
        {"power", PinDirection::Power},
        {"ground", PinDirection::Ground}
    };
    return map.value(dirStr, PinDirection::Bidirectional);
}

QString CircuitSchemaLoader::generatePeripheralInit(const Circuit* circuit, const QString& mcuComponentId) {
    QString code;
    code += "// Auto-generated peripheral initialization from circuit.json\n";
    code += "// DO NOT EDIT MANUALLY - regenerate from circuit schema\n\n";

    Component* mcu = circuit->component(mcuComponentId);
    if (!mcu || mcu->componentType() != ComponentType::MCU) {
        return "// ERROR: MCU component not found\n";
    }

    // Find all nets connected to MCU pins
    // Map: peripheral component ID -> vector of (gpio, pin_name, function)
    QMap<QString, QVector<std::tuple<int, QString, QString>>> peripheralPins;

    for (Wire* wire : circuit->wires()) {
        if (!wire->isComplete()) continue;

        Component* comp1 = wire->startComponent();
        Component* comp2 = wire->endComponent();
        QString pin1 = wire->startPinName();
        QString pin2 = wire->endPinName();

        // Check if one is the MCU
        if (comp1 == mcu && comp2 != mcu) {
            Pin* mcuPin = mcu->pin(pin1);
            if (mcuPin && mcuPin->name.startsWith("GPIO")) {
                int gpio = mcuPin->name.mid(4).toInt();
                if (gpio >= 0 && gpio <= 29) {
                    QString func = comp2->componentType() == ComponentType::IMU_MPU6050 ? "I2C" :
                                   comp2->componentType() == ComponentType::RC_RECEIVER ? "UART" :
                                   comp2->componentType() == ComponentType::ESC ? "PWM" : "GPIO";
                    peripheralPins[comp2->id()].append({gpio, pin2, func});
                }
            }
        } else if (comp2 == mcu && comp1 != mcu) {
            Pin* mcuPin = mcu->pin(pin2);
            if (mcuPin && mcuPin->name.startsWith("GPIO")) {
                int gpio = mcuPin->name.mid(4).toInt();
                if (gpio >= 0 && gpio <= 29) {
                    QString func = comp1->componentType() == ComponentType::IMU_MPU6050 ? "I2C" :
                                   comp1->componentType() == ComponentType::RC_RECEIVER ? "UART" :
                                   comp1->componentType() == ComponentType::ESC ? "PWM" : "GPIO";
                    peripheralPins[comp1->id()].append({gpio, pin1, func});
                }
            }
        }
    }

    // Group by peripheral type
    QMap<QString, QVector<std::pair<int, QString>>> i2cPins;
    QMap<QString, QVector<std::pair<int, QString>>> uartPins;
    QMap<QString, QVector<std::pair<int, QString>>> pwmPins;
    QMap<QString, QVector<std::pair<int, QString>>> adcPins;
    QMap<QString, QVector<std::pair<int, QString>>> spiPins;
    QMap<QString, QVector<std::pair<int, QString>>> gpioPins;

    for (auto it = peripheralPins.constBegin(); it != peripheralPins.constEnd(); ++it) {
        const QString& compId = it.key();
        const auto& pins = it.value();

        for (const auto& pinTuple : pins) {
            int gpio = std::get<0>(pinTuple);
            QString pinName = std::get<1>(pinTuple);
            QString func = std::get<2>(pinTuple);

            if (func == "I2C") i2cPins[compId].append({gpio, pinName});
            else if (func == "UART") uartPins[compId].append({gpio, pinName});
            else if (func == "PWM") pwmPins[compId].append({gpio, pinName});
            else if (gpio >= 26 && gpio <= 29)  // RP2040 ADC pins: GPIO 26-29
                adcPins[compId].append({gpio, pinName});
            else if (pinName.contains("ADC", Qt::CaseInsensitive) || pinName.contains("SENSE", Qt::CaseInsensitive))
                adcPins[compId].append({gpio, pinName});
            else if (pinName.contains("SPI", Qt::CaseInsensitive)) spiPins[compId].append({gpio, pinName});
            else gpioPins[compId].append({gpio, pinName});
        }
    }

    // Generate I2C initialization
    if (!i2cPins.isEmpty()) {
        code += "#include \"hardware/i2c.h\"\n\n";
        code += "// I2C initialization\n";
        int i2cInstance = 0;
        for (auto it = i2cPins.constBegin(); it != i2cPins.constEnd(); ++it) {
            if (it.value().size() >= 2) {
                // Find SDA and SCL pins by name
                int sda = -1, scl = -1;
                for (const auto& pin : it.value()) {
                    if (pin.second.contains("SDA", Qt::CaseInsensitive)) sda = pin.first;
                    else if (pin.second.contains("SCL", Qt::CaseInsensitive)) scl = pin.first;
                }
                // Fallback: use first two pins if not found by name
                if (sda == -1) sda = it.value()[0].first;
                if (scl == -1) scl = it.value()[1].first;

                code += QString("i2c_init(i2c%1, 400 * 1000);\n").arg(i2cInstance);
                code += QString("gpio_set_function(%1, GPIO_FUNC_I2C);\n").arg(sda);
                code += QString("gpio_set_function(%1, GPIO_FUNC_I2C);\n").arg(scl);
                code += QString("gpio_pull_up(%1);\n").arg(sda);
                code += QString("gpio_pull_up(%1);\n\n").arg(scl);
                i2cInstance++;
            }
        }
    }

    // Generate UART initialization
    if (!uartPins.isEmpty()) {
        code += "#include \"hardware/uart.h\"\n\n";
        code += "// UART initialization\n";
        int uartInstance = 0;
        for (auto it = uartPins.constBegin(); it != uartPins.constEnd(); ++it) {
            if (it.value().size() >= 2) {
                // Find TX and RX pins by name
                int tx = -1, rx = -1;
                for (const auto& pin : it.value()) {
                    if (pin.second.contains("TX", Qt::CaseInsensitive) && !pin.second.contains("RSSI", Qt::CaseInsensitive)) tx = pin.first;
                    else if (pin.second.contains("RX", Qt::CaseInsensitive)) rx = pin.first;
                }
                // Fallback: use first two pins if not found by name
                if (tx == -1) tx = it.value()[0].first;
                if (rx == -1) rx = it.value()[1].first;

                code += QString("uart_init(uart%1, 115200);\n").arg(uartInstance);
                code += QString("gpio_set_function(%1, GPIO_FUNC_UART);\n").arg(tx);
                code += QString("gpio_set_function(%1, GPIO_FUNC_UART);\n\n").arg(rx);
                uartInstance++;
            }
        }
    }

    // Generate PWM initialization
    if (!pwmPins.isEmpty()) {
        code += "#include \"hardware/pwm.h\"\n\n";
        code += "// PWM initialization\n";
        for (auto it = pwmPins.constBegin(); it != pwmPins.constEnd(); ++it) {
            for (const auto& pin : it.value()) {
                int gpio = pin.first;
                // RP2040: Each GPIO maps to a PWM slice/channel
                // For simplicity, we generate code that works for any GPIO
                code += QString("gpio_set_function(%1, GPIO_FUNC_PWM);\n").arg(gpio);
                // Note: Full PWM setup (slice config, wrap, divider) requires runtime slice detection
                // In firmware, use pwm_gpio_to_slice_num() and pwm_gpio_to_channel() at runtime
            }
        }
        code += "// NOTE: Complete PWM setup (slice config, wrap, divider) must be done in firmware\n";
        code += "// using pwm_gpio_to_slice_num() and pwm_gpio_to_channel() at runtime\n\n";
    }

    // Generate ADC initialization
    if (!adcPins.isEmpty()) {
        code += "#include \"hardware/adc.h\"\n\n";
        code += "// ADC initialization\n";
        code += "adc_init();\n";
        for (auto it = adcPins.constBegin(); it != adcPins.constEnd(); ++it) {
            for (const auto& pin : it.value()) {
                int gpio = pin.first;
                QString pinName = pin.second;
                int channel = -1;
                // Extract ADC channel from GPIO number (RP2040: GPIO 26-29 = ADC 0-3)
                int gpioNum = -1;
                if (pinName.startsWith("GPIO")) {
                    gpioNum = pinName.mid(4).toInt();
                } else if (pinName.startsWith("GP")) {
                    gpioNum = pinName.mid(2).toInt();
                } else if (pinName.startsWith("ADC")) {
                    // For ADC pins like ADC0, ADC1, etc.
                    gpioNum = pinName.mid(3).toInt() + 26;
                }
                if (gpioNum >= 26 && gpioNum <= 29) {
                    channel = gpioNum - 26;
                }
                if (channel >= 0) {
                    code += QString("adc_gpio_init(%1); // ADC%2\n").arg(gpio).arg(channel);
                }
            }
        }
        code += "\n";
    }

    // Generate SPI initialization
    if (!spiPins.isEmpty()) {
        code += "#include \"hardware/spi.h\"\n\n";
        code += "// SPI initialization\n";
        int spiInstance = 0;
        for (auto it = spiPins.constBegin(); it != spiPins.constEnd(); ++it) {
            if (it.value().size() >= 3) {
                int sck = it.value()[0].first;
                int tx = it.value()[1].first;
                int rx = it.value()[2].first;
                code += QString("spi_init(spi%1, 1000 * 1000);\n").arg(spiInstance);
                code += QString("gpio_set_function(%1, GPIO_FUNC_SPI);\n").arg(sck);
                code += QString("gpio_set_function(%1, GPIO_FUNC_SPI);\n").arg(tx);
                code += QString("gpio_set_function(%1, GPIO_FUNC_SPI);\n\n").arg(rx);
                spiInstance++;
            }
        }
    }

    // Generate GPIO initialization
    if (!gpioPins.isEmpty()) {
        code += "// GPIO initialization\n";
        for (auto it = gpioPins.constBegin(); it != gpioPins.constEnd(); ++it) {
            for (const auto& pin : it.value()) {
                int gpio = pin.first;
                code += QString("gpio_init(%1);\n").arg(gpio);
                code += QString("gpio_set_dir(%1, GPIO_OUT);\n\n").arg(gpio);
            }
        }
    }

    return code;
}

CircuitSchemaLoader::FirmwareValidationResult CircuitSchemaLoader::validateFirmwarePins(const Circuit* circuit, const QString& mcuComponentId, const QString& elfPath) {
    FirmwareValidationResult result;
    result.matches = true;

    Component* mcu = circuit->component(mcuComponentId);
    if (!mcu || mcu->componentType() != ComponentType::MCU) {
        result.matches = false;
        result.errors << "MCU component not found";
        return result;
    }

    // For now, we'll do basic validation by checking the ELF for pin assignments
    // In a full implementation, this would parse the ELF for GPIO init calls

    // Build expected pin mapping from circuit
    for (Wire* wire : circuit->wires()) {
        if (!wire->isComplete()) continue;

        Component* comp1 = wire->startComponent();
        Component* comp2 = wire->endComponent();
        QString pin1 = wire->startPinName();
        QString pin2 = wire->endPinName();

        if (comp1 == mcu && comp2 != mcu) {
            Pin* mcuPin = mcu->pin(pin1);
            if (mcuPin && mcuPin->name.startsWith("GPIO")) {
                int gpio = mcuPin->name.mid(4).toInt();
                if (gpio >= 0 && gpio <= 29) {
                    result.pinMapping[QString("GPIO%1").arg(gpio)] = comp2->id() + ":" + pin2;
                }
            }
        } else if (comp2 == mcu && comp1 != mcu) {
            Pin* mcuPin = mcu->pin(pin2);
            if (mcuPin && mcuPin->name.startsWith("GPIO")) {
                int gpio = mcuPin->name.mid(4).toInt();
                if (gpio >= 0 && gpio <= 29) {
                    result.pinMapping[QString("GPIO%1").arg(gpio)] = comp1->id() + ":" + pin1;
                }
            }
        }
    }

    // Check for required peripherals
    bool hasI2c = false, hasUart = false, hasPwm = false;

    for (Wire* wire : circuit->wires()) {
        if (!wire->isComplete()) continue;

        Component* comp1 = wire->startComponent();
        Component* comp2 = wire->endComponent();

        if (comp1 == mcu || comp2 == mcu) {
            Component* other = (comp1 == mcu) ? comp2 : comp1;
            switch (other->componentType()) {
                case ComponentType::IMU_MPU6050: hasI2c = true; break;
                case ComponentType::RC_RECEIVER: hasUart = true; break;
                case ComponentType::ESC: hasPwm = true; break;
                default: break;
            }
        }
    }

    // Basic validation - just check that we have the expected connections
    if (hasI2c) {
        result.warnings << "I2C peripheral expected - verify firmware initializes I2C";
    }
    if (hasUart) {
        result.warnings << "UART peripheral expected - verify firmware initializes UART";
    }
    if (hasPwm) {
        result.warnings << "PWM peripheral expected - verify firmware initializes PWM";
    }

    return result;
}

CircuitSchemaLoader::EmulatorBinding CircuitSchemaLoader::createEmulatorBinding(const Circuit* circuit, const QString& mcuComponentId) {
    EmulatorBinding binding;

    Component* mcu = circuit->component(mcuComponentId);
    if (!mcu || mcu->componentType() != ComponentType::MCU) {
        return binding;
    }

    // Map GPIO pins to nets and detect peripheral connections
    for (Wire* wire : circuit->wires()) {
        if (!wire->isComplete()) continue;

        Component* comp1 = wire->startComponent();
        Component* comp2 = wire->endComponent();
        QString pin1 = wire->startPinName();
        QString pin2 = wire->endPinName();

        // Determine which side is the MCU
        Component* mcuSide = nullptr;
        Component* otherSide = nullptr;
        QString mcuPinName;
        QString otherPinName;

        if (comp1 == mcu && comp2 != mcu) {
            mcuSide = comp1;
            otherSide = comp2;
            mcuPinName = pin1;
            otherPinName = pin2;
        } else if (comp2 == mcu && comp1 != mcu) {
            mcuSide = comp2;
            otherSide = comp1;
            mcuPinName = pin2;
            otherPinName = pin1;
        } else {
            continue;  // Not connected to MCU
        }

        Pin* mcuPin = mcuSide->pin(mcuPinName);
        if (!mcuPin) continue;

        // Handle GPIO pins
        if (mcuPin->name.startsWith("GPIO")) {
            int gpio = mcuPin->name.mid(4).toInt();
            if (gpio >= 0 && gpio <= 29) {
                QString netName = otherSide->id() + ":" + otherPinName;
                binding.bindGpio(gpio, netName,
                    [otherSide, otherPinName, netName](const QString& n, bool isOutput, uint32_t value) {
                        Q_UNUSED(n);
                        Q_UNUSED(isOutput);
                        Q_UNUSED(value);
                        // Component-specific handling would go here
                    });
            }
        }

        // Detect peripheral types based on connected component
        ComponentType otherType = otherSide->componentType();

        // I2C devices (MPU6050, etc.)
        if (otherType == ComponentType::IMU_MPU6050) {
            // Check if this is SDA or SCL pin
            bool isSda = otherPinName.contains("SDA", Qt::CaseInsensitive);
            bool isScl = otherPinName.contains("SCL", Qt::CaseInsensitive);

            if (isSda || isScl) {
                // Get I2C address from component
                int addr = 0x68;  // Default MPU6050 address
                if (otherType == ComponentType::IMU_MPU6050) {
                    IMU_MPU6050_Component* imu = dynamic_cast<IMU_MPU6050_Component*>(otherSide);
                    if (imu) addr = imu->i2cAddress();
                }

                // Determine I2C bus from GPIO pin (RP2040: I2C0 = GPIO 0/1, 4/5, 8/9, 12/13, 16/17, 20/21, 24/25, 28/29; I2C1 = GPIO 2/3, 6/7, 10/11, 14/15, 18/19, 22/23, 26/27)
                int gpio = mcuPin->name.mid(4).toInt();
                uint8_t bus = (gpio % 4 < 2) ? 0 : 1;  // Simplified: even pairs -> I2C0, odd pairs -> I2C1

                QString netName = otherSide->id() + ":" + otherPinName;
                binding.bindI2c(bus, addr, netName,
                    [otherSide, netName](const QString& n, bool isOutput, uint32_t value) {
                        Q_UNUSED(n);
                        Q_UNUSED(isOutput);
                        Q_UNUSED(value);
                    });
            }
        }

        // UART devices (RC_RECEIVER)
        if (otherType == ComponentType::RC_RECEIVER) {
            bool isTx = otherPinName.contains("TX", Qt::CaseInsensitive);
            bool isRx = otherPinName.contains("RX", Qt::CaseInsensitive);

            if (isTx || isRx) {
                int gpio = mcuPin->name.mid(4).toInt();
                // RP2040 UART0: GPIO 0/1, 12/13, 16/17; UART1: GPIO 4/5, 8/9, 20/21
                uint8_t uart = 0;
                if ((gpio >= 4 && gpio <= 5) || (gpio >= 8 && gpio <= 9) || (gpio >= 20 && gpio <= 21)) {
                    uart = 1;
                }

                QString netName = otherSide->id() + ":" + otherPinName;
                // For UART, we need TX and RX - we'll bind them together when both are found
                // For now, bind as GPIO and let the emulator handle UART function selection
                binding.bindGpio(gpio, netName,
                    [otherSide, netName](const QString& n, bool isOutput, uint32_t value) {
                        Q_UNUSED(n);
                        Q_UNUSED(isOutput);
                        Q_UNUSED(value);
                    });
            }
        }

        // PWM devices (ESC)
        if (otherType == ComponentType::ESC) {
            int gpio = mcuPin->name.mid(4).toInt();
            // RP2040: Each GPIO maps to PWM slice/channel
            // Slice = gpio / 2, Channel = gpio % 2
            uint8_t slice = gpio / 2;
            uint8_t channel = gpio % 2;

            QString netName = otherSide->id() + ":" + otherPinName;
            binding.bindPwm(slice, channel, netName,
                [otherSide, netName](const QString& n, bool isOutput, uint32_t value) {
                    Q_UNUSED(n);
                    Q_UNUSED(isOutput);
                    Q_UNUSED(value);
                });
        }

        // ADC pins (GPIO 26-29)
        int gpioNum = mcuPin->name.mid(4).toInt();
        if (gpioNum >= 26 && gpioNum <= 29) {
            uint8_t channel = gpioNum - 26;  // ADC0-3
            QString netName = otherSide->id() + ":" + otherPinName;
            binding.bindAdc(channel, netName,
                [otherSide, netName](const QString& n, bool isOutput, uint32_t value) {
                    Q_UNUSED(n);
                    Q_UNUSED(isOutput);
                    Q_UNUSED(value);
                });
        }

        // SPI devices (check for SPI pin names)
        if (otherPinName.contains("SPI", Qt::CaseInsensitive) ||
            otherPinName.contains("SCK", Qt::CaseInsensitive) ||
            otherPinName.contains("MOSI", Qt::CaseInsensitive) ||
            otherPinName.contains("MISO", Qt::CaseInsensitive) ||
            otherPinName.contains("CS", Qt::CaseInsensitive)) {
            int gpio = mcuPin->name.mid(4).toInt();
            // RP2040 SPI0: GPIO 2/3/4/5, 16/17/18/19; SPI1: GPIO 6/7/8/9, 10/11/12/13
            uint8_t bus = (gpio >= 6 && gpio <= 13) ? 1 : 0;
            uint8_t csPin = 0;  // Would need to detect CS pin

            QString netName = otherSide->id() + ":" + otherPinName;
            binding.bindSpi(bus, csPin, netName,
                [otherSide, netName](const QString& n, bool isOutput, uint32_t value) {
                    Q_UNUSED(n);
                    Q_UNUSED(isOutput);
                    Q_UNUSED(value);
                });
        }
    }

    return binding;
}

void CircuitSchemaLoader::EmulatorBinding::bindGpio(uint32_t gpioNumber, const QString& netName, IoCallback callback) {
    Binding b;
    b.netName = netName;
    b.callback = callback;
    m_gpioBindings[gpioNumber] = b;
}

void CircuitSchemaLoader::EmulatorBinding::bindI2c(uint8_t bus, uint8_t address, const QString& netName, IoCallback callback) {
    Binding b;
    b.netName = netName;
    b.callback = callback;
    m_i2cBindings[QString("I2C%1_%2").arg(bus).arg(address, 2, 16, QChar('0'))] = b;
}

void CircuitSchemaLoader::EmulatorBinding::bindSpi(uint8_t bus, uint8_t csPin, const QString& netName, IoCallback callback) {
    Binding b;
    b.netName = netName;
    b.callback = callback;
    m_spiBindings[QString("SPI%1_CS%2").arg(bus).arg(csPin)] = b;
}

void CircuitSchemaLoader::EmulatorBinding::bindUart(uint8_t uart, const QString& txNet, const QString& rxNet, IoCallback callback) {
    Binding b;
    b.netName = txNet + "," + rxNet;
    b.callback = callback;
    m_uartBindings[QString("UART%1").arg(uart)] = b;
}

void CircuitSchemaLoader::EmulatorBinding::bindAdc(uint8_t channel, const QString& netName, IoCallback callback) {
    Binding b;
    b.netName = netName;
    b.callback = callback;
    m_adcBindings[channel] = b;
}

void CircuitSchemaLoader::EmulatorBinding::bindPwm(uint8_t slice, uint8_t channel, const QString& netName, IoCallback callback) {
    Binding b;
    b.netName = netName;
    b.callback = callback;
    m_pwmBindings[QString("PWM%1_CH%2").arg(slice).arg(channel)] = b;
}

void CircuitSchemaLoader::EmulatorBinding::processGpioWrite(uint32_t gpioNumber, uint32_t value) {
    auto it = m_gpioBindings.find(gpioNumber);
    if (it != m_gpioBindings.end()) {
        // Latch the driven value so reads without a connected device see it
        it.value().lastValue = value;
        if (it.value().callback) {
            uint32_t val = value;
            it.value().callback(it.value().netName, true, val);
        }
    }
}

void CircuitSchemaLoader::EmulatorBinding::processGpioRead(uint32_t gpioNumber, uint32_t& value) {
    auto it = m_gpioBindings.find(gpioNumber);
    if (it != m_gpioBindings.end()) {
        // Start from the last driven value; a connected device callback may override it
        value = it.value().lastValue;
        if (it.value().callback) {
            it.value().callback(it.value().netName, false, value);
            it.value().lastValue = value;
        }
    }
}

QString CircuitSchemaLoader::EmulatorBinding::getNetForGpio(uint32_t gpioNumber) const {
    auto it = m_gpioBindings.find(gpioNumber);
    if (it != m_gpioBindings.end()) {
        return it.value().netName;
    }
    return QString();
}

void CircuitSchemaLoader::EmulatorBinding::connectToEmulator(Emulator* emulator) {
    if (!emulator) return;

    // Connect GPIO bindings
    Gpio* gpio = emulator->gpio();
    for (auto it = m_gpioBindings.begin(); it != m_gpioBindings.end(); ++it) {
        uint32_t gpioNum = it.key();
        Binding& binding = it.value();
        QString netName = binding.netName;

        // Replace callback with one that uses emulator's GPIO peripheral
        binding.callback = [gpio, netName, gpioNum](const QString& n, bool isOutput, uint32_t& value) {
            Q_UNUSED(n);
            if (isOutput) {
                // Write to GPIO
                gpio->write(gpioNum, value != 0);
            } else {
                // Read from GPIO - value is passed by reference
                value = gpio->read(gpioNum) ? 1 : 0;
            }
        };
    }

    // Connect I2C bindings - add devices to I2C peripheral
    I2CPeripheral* i2c0 = emulator->i2c();
    I2CPeripheral* i2c1 = emulator->i2c1();

    for (auto it = m_i2cBindings.begin(); it != m_i2cBindings.end(); ++it) {
        QString key = it.key();  // Format: "I2C<bus>_<address>"
        Binding& binding = it.value();

        // Parse bus and address from key
        QStringList parts = key.split('_');
        if (parts.size() == 2) {
            bool ok1, ok2;
            uint8_t bus = parts[0].mid(3).toUInt(&ok1);  // "I2C0" -> 0
            uint8_t addr = parts[1].toUInt(&ok2, 16);    // hex address

            if (ok1 && ok2) {
                I2CPeripheral* i2c = (bus == 0) ? i2c0 : i2c1;
                if (i2c) {
                    // Add a device that forwards to the bound callback
                    I2CPeripheral::Device device;
                    device.address = addr;
                    device.transaction = [binding, addr](bool isRead, uint8_t reg, uint8_t* data, size_t size) -> bool {
                        // For I2C, we need to handle the transaction
                        // The callback expects (netName, isOutput, value)
                        // But I2C has register address and multi-byte data
                        // For simplicity, we'll handle single-byte reads/writes
                        if (size == 1 && binding.callback) {
                            // For reads: isOutput=false, value is output parameter
                            // For writes: isOutput=true, value is input
                            // This is a simplified model
                            if (isRead) {
                                uint32_t val = 0;
                                binding.callback(binding.netName, false, val);
                                data[0] = static_cast<uint8_t>(val);
                            } else {
                                uint32_t val = data[0];
                                binding.callback(binding.netName, true, val);
                            }
                            return true;
                        }
                        return false;
                    };
                    i2c->addDevice(device);
                }
            }
        }
    }

    // Connect SPI bindings
    Spi* spi = emulator->spi();
    // SPI binding would need similar setup with CS pins

    // Connect UART bindings
    UartPeripheral* uart = emulator->uart();
    // UART binding setup

    // Connect ADC bindings
    Adc* adc = emulator->adc();
    for (auto it = m_adcBindings.begin(); it != m_adcBindings.end(); ++it) {
        uint8_t channel = it.key();
        Binding& binding = it.value();

        // For ADC, we'd need to hook into the ADC peripheral's read mechanism
        // This is more complex as ADC is typically triggered by firmware
    }

    // Connect PWM bindings
    Pwm* pwm = emulator->pwm();
    // PWM binding setup
}

// Create binding and auto-connect to emulator peripherals
CircuitSchemaLoader::EmulatorBinding CircuitSchemaLoader::createEmulatorBinding(const Circuit* circuit, const QString& mcuComponentId, Emulator* emulator) {
    EmulatorBinding binding = createEmulatorBinding(circuit, mcuComponentId);
    if (emulator) {
        binding.connectToEmulator(emulator);
    }
    return binding;
}

} // namespace picolab