#pragma once

#include <QWidget>
#include <QTableWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <cstdint>
#include <vector>

#include "emulator.h"

namespace picolab {

class MemoryView : public QWidget {
    Q_OBJECT

public:
    explicit MemoryView(QWidget* parent = nullptr);
    ~MemoryView() override = default;

    void setEmulator(Emulator* emulator);

public slots:
    void refresh();
    void gotoAddress(uint32_t address);

private:
    Emulator* m_emulator = nullptr;
    QTableWidget* m_table = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLineEdit* m_addressEdit = nullptr;
    QComboBox* m_formatCombo = nullptr;
    uint32_t m_currentAddress = 0;

    void setupUI();
    void updateMemory(uint32_t startAddress);
    QString formatValue(uint32_t value, int format);
    uint32_t parseAddress(const QString& text);

signals:
    void addressChanged(uint32_t address);
};

} // namespace picolab