#pragma once

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QMap>
#include <QVector>
#include <memory>

#include "circuit.h"
#include "component.h"

namespace picolab {

// Loads circuit from schema-based JSON format (circuit.json)
// This is the "circuit as source of truth" format used for drone FC simulation
class CircuitSchemaLoader {
public:
    struct LoadResult {
        bool success = false;
        QString error;
        Circuit* circuit = nullptr;

        ~LoadResult() {
            if (circuit && !success) {
                delete circuit;
            }
        }
    };

    // Load circuit from JSON file
    static LoadResult loadFromFile(const QString& filePath);

    // Load circuit from JSON object
    static LoadResult loadFromJson(const QJsonObject& root, const QString& basePath = "");

    // Generate peripheral initialization code for firmware
    static QString generatePeripheralInit(const Circuit* circuit, const QString& mcuComponentId);

    // Validate firmware pin assignments match circuit
    struct FirmwareValidationResult {
        bool matches = false;
        QStringList errors;
        QStringList warnings;
        QMap<QString, QString> pinMapping;  // GPIO -> net name
    };
    static FirmwareValidationResult validateFirmwarePins(const Circuit* circuit, const QString& mcuComponentId, const QString& elfPath);

    // Bind emulator I/O to circuit netlist
    class EmulatorBinding {
    public:
        EmulatorBinding() = default;

        // Map of net name to I/O callback functions
        // Note: value is passed by reference so it can be modified for reads
        using IoCallback = std::function<void(const QString& netName, bool isOutput, uint32_t& value)>;

        void bindGpio(uint32_t gpioNumber, const QString& netName, IoCallback callback);
        void bindI2c(uint8_t bus, uint8_t address, const QString& netName, IoCallback callback);
        void bindSpi(uint8_t bus, uint8_t csPin, const QString& netName, IoCallback callback);
        void bindUart(uint8_t uart, const QString& txNet, const QString& rxNet, IoCallback callback);
        void bindAdc(uint8_t channel, const QString& netName, IoCallback callback);
        void bindPwm(uint8_t slice, uint8_t channel, const QString& netName, IoCallback callback);

        // Process I/O events from emulator
        void processGpioWrite(uint32_t gpioNumber, uint32_t value);
        void processGpioRead(uint32_t gpioNumber, uint32_t& value);

        // Get net name for a GPIO
        QString getNetForGpio(uint32_t gpioNumber) const;

        // Connect to emulator peripherals (auto-wire all bindings)
        void connectToEmulator(class Emulator* emulator);

    private:
        struct Binding {
            QString netName;
            IoCallback callback;
            uint32_t lastValue = 0; // Last value driven/observed on this net
        };
        QMap<uint32_t, Binding> m_gpioBindings;
        QMap<QString, Binding> m_i2cBindings;
        QMap<QString, Binding> m_spiBindings;
        QMap<QString, Binding> m_uartBindings;
        QMap<uint8_t, Binding> m_adcBindings;
        QMap<QString, Binding> m_pwmBindings;
    };

    // Create binding without emulator (callbacks empty, user fills them)
    static EmulatorBinding createEmulatorBinding(const Circuit* circuit, const QString& mcuComponentId);

    // Create binding and auto-connect to emulator peripherals
    static EmulatorBinding createEmulatorBinding(const Circuit* circuit, const QString& mcuComponentId, class Emulator* emulator);

private:
    static bool loadComponents(Circuit* circuit, const QJsonArray& compArray, const QString& basePath);
    static bool loadNets(Circuit* circuit, const QJsonArray& netArray);
    static Component* createComponentFromSchema(const QJsonObject& obj);
    static void connectPinsToNets(Circuit* circuit, const QJsonArray& netArray);
    static QString extractMcuFirmwarePath(const QJsonObject& root);

    // Helper to convert schema component type string to ComponentType enum
    static ComponentType schemaTypeToComponentType(const QString& typeStr);

    // Helper to convert schema pin direction to PinDirection enum
    static PinDirection schemaDirectionToPinDirection(const QString& dirStr);
};

} // namespace picolab