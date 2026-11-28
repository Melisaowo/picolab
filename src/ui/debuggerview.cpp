#include "debuggerview.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTime>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "emulator.h"
#include "memory.h"

namespace picolab {

DebuggerView::DebuggerView(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);

    m_serverStatus = new QLabel(tr("GDB server: stopped"), this);
    layout->addWidget(m_serverStatus);

    auto* tabs = new QTabWidget(this);

    QFont monoFont = font();
    monoFont.setStyleHint(QFont::Monospace);
    monoFont.setFamily("monospace");

    // Registers
    m_registers = new QTreeWidget(tabs);
    m_registers->setColumnCount(2);
    m_registers->setHeaderLabels({tr("Register"), tr("Value")});
    m_registers->setRootIsDecorated(false);
    m_registerNames.reserve(17);
    for (int i = 0; i < 13; ++i) {
        m_registerNames << QString("r%1").arg(i);
    }
    m_registerNames << "sp" << "lr" << "pc" << "xpsr";
    for (const QString& name : m_registerNames) {
        m_registerRows.append(new QTreeWidgetItem(m_registers, {name, "-"}));
    }
    tabs->addTab(m_registers, tr("Registers"));

    // Memory
    auto* memoryPage = new QWidget(tabs);
    auto* memoryLayout = new QVBoxLayout(memoryPage);
    memoryLayout->setContentsMargins(4, 4, 4, 4);
    auto* addressRow = new QHBoxLayout;
    addressRow->addWidget(new QLabel(tr("Address:"), memoryPage));
    m_memoryAddress = new QLineEdit("0x10000000", memoryPage);
    m_memoryAddress->setToolTip(tr("Hex start address of the memory dump"));
    addressRow->addWidget(m_memoryAddress, 1);
    auto* refreshButton = new QPushButton(tr("Refresh"), memoryPage);
    addressRow->addWidget(refreshButton);
    memoryLayout->addLayout(addressRow);
    m_memoryDump = new QPlainTextEdit(memoryPage);
    m_memoryDump->setReadOnly(true);
    m_memoryDump->setFont(monoFont);
    memoryLayout->addWidget(m_memoryDump);
    connect(refreshButton, &QPushButton::clicked, this, &DebuggerView::refreshMemory);
    connect(m_memoryAddress, &QLineEdit::returnPressed, this, &DebuggerView::refreshMemory);
    tabs->addTab(memoryPage, tr("Memory"));

    // Session log
    m_sessionLog = new QPlainTextEdit(tabs);
    m_sessionLog->setReadOnly(true);
    m_sessionLog->setFont(monoFont);
    tabs->addTab(m_sessionLog, tr("Session"));

    layout->addWidget(tabs, 1);

    m_liveTimer = new QTimer(this);
    m_liveTimer->setInterval(100);
    connect(m_liveTimer, &QTimer::timeout, this, &DebuggerView::onLiveTick);
}

void DebuggerView::setEmulator(Emulator* emulator) {
    m_emulator = emulator;
    refresh();
}

Emulator* DebuggerView::emulator() const {
    return m_emulator;
}

void DebuggerView::setServerStatus(const QString& text) {
    m_serverStatus->setText(text);
}

void DebuggerView::log(const QString& message) {
    m_sessionLog->appendPlainText(
        QString("[%1] %2").arg(QTime::currentTime().toString("HH:mm:ss"), message));
}

void DebuggerView::refresh() {
    if (!m_emulator) return;

    const Emulator::Registers regs = m_emulator->registers();
    for (int i = 0; i < m_registerRows.size(); ++i) {
        const uint32_t value = (i < 16) ? regs.r[i] : regs.xpsr;
        m_registerRows[i]->setText(
            1, QString("0x%1").arg(value, 8, 16, QChar('0')));
    }
    refreshMemory();
}

void DebuggerView::startLiveUpdates() {
    m_liveTimer->start();
}

void DebuggerView::stopLiveUpdates() {
    m_liveTimer->stop();
}

void DebuggerView::onLiveTick() {
    refresh();
}

void DebuggerView::refreshMemory() {
    if (!m_emulator || !m_emulator->memory()) return;

    QString text = m_memoryAddress->text().trimmed();
    if (text.startsWith("0x", Qt::CaseInsensitive)) {
        text.remove(0, 2);
    }
    bool ok = false;
    uint32_t address = text.toUInt(&ok, 16);
    if (!ok) {
        m_memoryDump->setPlainText(tr("Invalid hex address"));
        return;
    }
    address &= ~uint32_t(0xF); // align to 16-byte rows

    constexpr int kBytes = 256;
    QByteArray data(kBytes, 0);
    if (!m_emulator->memory()->read(
            address, reinterpret_cast<uint8_t*>(data.data()), kBytes)) {
        m_memoryDump->setPlainText(
            tr("Memory read failed at 0x%1").arg(address, 8, 16, QChar('0')));
        return;
    }

    QString out;
    out.reserve(kBytes * 8);
    for (int row = 0; row < kBytes; row += 16) {
        out += QString("%1: ").arg(address + uint32_t(row), 8, 16, QChar('0'));
        QString ascii;
        for (int col = 0; col < 16; ++col) {
            const uint8_t byte = static_cast<uint8_t>(data.at(row + col));
            out += QString("%1 ").arg(uint(byte), 2, 16, QChar('0'));
            ascii += (byte >= 32 && byte < 127) ? QChar(byte) : QChar('.');
        }
        out += " |" + ascii + "|\n";
    }
    m_memoryDump->setPlainText(out);
}

} // namespace picolab
