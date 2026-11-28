#pragma once

#include <QWidget>
#include <QTreeWidget>
#include <QTimer>
#include <QList>
#include <functional>
#include <cstdint>

namespace picolab {

class Emulator;

// Live peripheral register view. Shows CPU registers and the registers of the
// emulated RP2040 peripherals (GPIO, UART, SPI, I2C, ADC, PWM, TIMER) and
// refreshes them periodically while emulation is running.
class PeripheralView : public QWidget {
    Q_OBJECT

public:
    explicit PeripheralView(QWidget* parent = nullptr);
    ~PeripheralView() override;

    void setEmulator(Emulator* emulator);
    Emulator* emulator() const;

    bool liveUpdates() const;

public slots:
    // Re-read all register values immediately
    void refresh();
    // Periodic refresh while the emulator is running (interval in ms)
    void startLiveUpdates();
    void stopLiveUpdates();
    void setUpdateInterval(int ms);

signals:
    void refreshed();

private slots:
    void onLiveUpdateTick();

private:
    struct RegisterRow {
        QTreeWidgetItem* item = nullptr;
        // Returns false when the register is not implemented by the model
        std::function<bool(uint32_t&)> reader;
        // Optional: refreshes the description column (e.g. pin function)
        std::function<QString()> describer;
        uint32_t lastValue = 0;
        bool hasValue = false;
    };

    void rebuild();
    void clearRows();
    QTreeWidgetItem* addSection(const QString& title);
    void addRegister(QTreeWidgetItem* section, const QString& name,
                     std::function<bool(uint32_t&)> reader,
                     const QString& description = QString(),
                     const QString& address = QString());
    void addCpuSection();
    void addGpioSection();
    void addUartSection(const QString& title, class UartPeripheral* uart, uint32_t base);
    void addSpiSection(const QString& title, class Spi* spi, uint32_t base);
    void addI2cSection(const QString& title, class I2CPeripheral* i2c, uint32_t base);
    void addAdcSection();
    void addPwmSection();
    void addTimerSection();

    QTreeWidget* m_tree = nullptr;
    QTimer* m_liveTimer = nullptr;
    Emulator* m_emulator = nullptr;
    QList<RegisterRow> m_rows;
    bool m_liveUpdates = false;
};

} // namespace picolab