#include "register_view.h"
#include "emulator.h"
#include <QHeaderView>
#include <QFont>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(debugLog, "picolab.debug")

namespace picolab {

RegisterView::RegisterView(QWidget* parent)
    : QWidget(parent) {
    setupUI();
}

void RegisterView::setupUI() {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);

    m_statusLabel = new QLabel("No emulator connected");
    m_statusLabel->setStyleSheet("color: gray; font-style: italic;");
    layout->addWidget(m_statusLabel);

    m_table = new QTableWidget(17, 2, this);
    m_table->setHorizontalHeaderLabels({"Register", "Value"});
    m_table->verticalHeader()->setVisible(false);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setFocusPolicy(Qt::NoFocus);

    // Set monospace font for values
    QFont monoFont("Monospace");
    monoFont.setStyleHint(QFont::Monospace);
    m_table->setFont(monoFont);

    // Set register names
    const char* regNames[] = {
        "R0", "R1", "R2", "R3", "R4", "R5", "R6", "R7",
        "R8", "R9", "R10", "R11", "R12", "SP (R13)", "LR (R14)", "PC (R15)",
        "XPSR"
    };

    for (int i = 0; i < 17; ++i) {
        auto* nameItem = new QTableWidgetItem(regNames[i]);
        nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
        nameItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_table->setItem(i, 0, nameItem);

        auto* valueItem = new QTableWidgetItem("0x00000000");
        valueItem->setFlags(valueItem->flags() & ~Qt::ItemIsEditable);
        valueItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        valueItem->setFont(monoFont);
        m_table->setItem(i, 1, valueItem);
    }

    layout->addWidget(m_table);
}

void RegisterView::setEmulator(Emulator* emulator) {
    m_emulator = emulator;
    if (m_emulator) {
        m_statusLabel->setText("Connected");
        m_statusLabel->setStyleSheet("color: green;");
        connect(m_emulator, &Emulator::executionStopped, this, &RegisterView::refresh);
        connect(m_emulator, &Emulator::breakpointHit, this, &RegisterView::refresh);
        connect(m_emulator, &Emulator::stepComplete, this, &RegisterView::refresh);
        connect(m_emulator, &Emulator::watchpointHit, this, &RegisterView::refresh);
        refresh();
    } else {
        m_statusLabel->setText("No emulator connected");
        m_statusLabel->setStyleSheet("color: gray; font-style: italic;");
    }
}

void RegisterView::refresh() {
    if (!m_emulator) return;

    auto regs = m_emulator->registers();
    updateRegisters(regs);
}

void RegisterView::updateRegisters(const Emulator::Registers& regs) {
    const char* regNames[] = {
        "R0", "R1", "R2", "R3", "R4", "R5", "R6", "R7",
        "R8", "R9", "R10", "R11", "R12", "SP (R13)", "LR (R14)", "PC (R15)",
        "XPSR"
    };

    for (int i = 0; i < 16; ++i) {
        auto* item = m_table->item(i, 1);
        if (item) {
            item->setText(formatRegister(regs.r[i]));
        }
    }

    auto* xpsrItem = m_table->item(16, 1);
    if (xpsrItem) {
        xpsrItem->setText(formatRegister(regs.xpsr));
        // Decode XPSR flags
        QString flags;
        if (regs.xpsr & (1u << 31)) flags += "N ";
        if (regs.xpsr & (1u << 30)) flags += "Z ";
        if (regs.xpsr & (1u << 29)) flags += "C ";
        if (regs.xpsr & (1u << 28)) flags += "V ";
        if (regs.xpsr & (1u << 24)) flags += "T "; // Thumb state
        if (!flags.isEmpty()) {
            xpsrItem->setToolTip("Flags: " + flags.trimmed());
        }
    }

    // Highlight PC row
    for (int i = 0; i < 17; ++i) {
        auto* nameItem = m_table->item(i, 0);
        auto* valueItem = m_table->item(i, 1);
        if (i == 15) { // PC
            nameItem->setBackground(QBrush(QColor(255, 255, 200)));
            valueItem->setBackground(QBrush(QColor(255, 255, 200)));
        } else {
            nameItem->setBackground(QBrush());
            valueItem->setBackground(QBrush());
        }
    }
}

QString RegisterView::formatRegister(uint32_t value) {
    return QString("0x%1").arg(value, 8, 16, QChar('0')).toUpper();
}

} // namespace picolab