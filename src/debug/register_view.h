#pragma once

#include <QWidget>
#include <QTableWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <cstdint>
#include <array>

#include "emulator.h"

namespace picolab {

class RegisterView : public QWidget {
    Q_OBJECT

public:
    explicit RegisterView(QWidget* parent = nullptr);
    ~RegisterView() override = default;

    void setEmulator(Emulator* emulator);

public slots:
    void refresh();

private:
    Emulator* m_emulator = nullptr;
    QTableWidget* m_table = nullptr;
    QLabel* m_statusLabel = nullptr;

    void setupUI();
    void updateRegisters(const Emulator::Registers& regs);
    QString formatRegister(uint32_t value);
};

} // namespace picolab