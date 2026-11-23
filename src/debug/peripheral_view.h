#pragma once

#include <QWidget>
#include <QTreeWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QComboBox>
#include <QTimer>
#include <cstdint>
#include <map>
#include <vector>

#include "emulator.h"

namespace picolab {

struct PeripheralRegister {
    QString name;
    uint32_t offset;
    uint32_t value;
    QString description;
    bool readable = true;
    bool writable = true;
};

struct Peripheral {
    QString name;
    uint32_t baseAddress;
    QString description;
    std::vector<PeripheralRegister> registers;
};

class PeripheralView : public QWidget {
    Q_OBJECT

public:
    explicit PeripheralView(QWidget* parent = nullptr);
    ~PeripheralView() override = default;

    void setEmulator(Emulator* emulator);

public slots:
    void refresh();
    void onPeripheralChanged(int index);
    void onEmulatorStateChanged(Emulator::State state);

private:
    Emulator* m_emulator = nullptr;
    QTreeWidget* m_tree = nullptr;
    QLabel* m_statusLabel = nullptr;
    QComboBox* m_peripheralCombo = nullptr;
    QPushButton* m_refreshBtn = nullptr;
    QPushButton* m_liveUpdateBtn = nullptr;
    QTimer* m_liveUpdateTimer = nullptr;

    std::map<QString, Peripheral> m_peripherals;

    void setupUI();
    void setupPeripherals();
    void updatePeripheral(const QString& name);
    void addRegisterItem(QTreeWidgetItem* parent, const PeripheralRegister& reg);
    QString formatValue(uint32_t value);
    void startLiveUpdate();
    void stopLiveUpdate();

signals:
    void registerChanged(uint32_t address, uint32_t value);
};

} // namespace picolab