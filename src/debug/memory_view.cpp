#include "memory_view.h"
#include "emulator.h"
#include <QHeaderView>
#include <QFont>
#include <QMessageBox>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(debugLog)

namespace picolab {

MemoryView::MemoryView(QWidget* parent)
    : QWidget(parent) {
    setupUI();
}

void MemoryView::setupUI() {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);

    // Toolbar
    auto* toolbar = new QHBoxLayout();
    toolbar->addWidget(new QLabel("Address:"));
    m_addressEdit = new QLineEdit();
    m_addressEdit->setPlaceholderText("0x20000000");
    m_addressEdit->setMaximumWidth(150);
    connect(m_addressEdit, &QLineEdit::returnPressed, this, [this]() {
        uint32_t addr = parseAddress(m_addressEdit->text());
        gotoAddress(addr);
    });
    toolbar->addWidget(m_addressEdit);

    toolbar->addWidget(new QLabel("Format:"));
    m_formatCombo = new QComboBox();
    m_formatCombo->addItems({"Hex (32-bit)", "Hex (16-bit)", "Hex (8-bit)", "Decimal", "Binary"});
    m_formatCombo->setMaximumWidth(150);
    connect(m_formatCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MemoryView::refresh);
    toolbar->addWidget(m_formatCombo);

    auto* gotoBtn = new QPushButton("Go");
    connect(gotoBtn, &QPushButton::clicked, this, [this]() {
        uint32_t addr = parseAddress(m_addressEdit->text());
        gotoAddress(addr);
    });
    toolbar->addWidget(gotoBtn);

    auto* prevBtn = new QPushButton("Prev Page");
    connect(prevBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentAddress >= 256) {
            gotoAddress(m_currentAddress - 256);
        }
    });
    toolbar->addWidget(prevBtn);

    auto* nextBtn = new QPushButton("Next Page");
    connect(nextBtn, &QPushButton::clicked, this, [this]() {
        gotoAddress(m_currentAddress + 256);
    });
    toolbar->addWidget(nextBtn);

    toolbar->addStretch();
    layout->addLayout(toolbar);

    m_statusLabel = new QLabel("No emulator connected");
    m_statusLabel->setStyleSheet("color: gray; font-style: italic;");
    layout->addWidget(m_statusLabel);

    // Memory table: 16 rows x 16 columns (256 bytes per page)
    m_table = new QTableWidget(16, 17, this); // 16 rows, 1 addr column + 16 data columns
    m_table->setHorizontalHeaderLabels({"Addr", "0", "1", "2", "3", "4", "5", "6", "7",
                                         "8", "9", "A", "B", "C", "D", "E", "F"});
    m_table->verticalHeader()->setVisible(false);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(true);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setFocusPolicy(Qt::NoFocus);

    QFont monoFont("Monospace");
    monoFont.setStyleHint(QFont::Monospace);
    m_table->setFont(monoFont);

    layout->addWidget(m_table);
}

void MemoryView::setEmulator(Emulator* emulator) {
    m_emulator = emulator;
    if (m_emulator) {
        m_statusLabel->setText("Connected");
        m_statusLabel->setStyleSheet("color: green;");
        connect(m_emulator, &Emulator::executionStopped, this, &MemoryView::refresh);
        connect(m_emulator, &Emulator::breakpointHit, this, &MemoryView::refresh);
        connect(m_emulator, &Emulator::stepComplete, this, &MemoryView::refresh);
        connect(m_emulator, &Emulator::watchpointHit, this, &MemoryView::refresh);
        refresh();
    } else {
        m_statusLabel->setText("No emulator connected");
        m_statusLabel->setStyleSheet("color: gray; font-style: italic;");
    }
}

void MemoryView::refresh() {
    if (!m_emulator) return;
    updateMemory(m_currentAddress);
}

void MemoryView::gotoAddress(uint32_t address) {
    m_currentAddress = address & ~0xF; // Align to 16-byte boundary
    m_addressEdit->setText(QString("0x%1").arg(m_currentAddress, 8, 16, QChar('0')).toUpper());
    refresh();
    emit addressChanged(m_currentAddress);
}

void MemoryView::updateMemory(uint32_t startAddress) {
    if (!m_emulator) return;

    const int rows = 16;
    const int cols = 16;
    const int bytesPerRow = cols;
    const int totalBytes = rows * bytesPerRow;

    std::vector<uint8_t> buffer(totalBytes);
    bool ok = m_emulator->readMemory(startAddress, buffer.data(), totalBytes);

    if (!ok) {
        m_statusLabel->setText(QString("Failed to read memory at 0x%1")
                               .arg(startAddress, 8, 16, QChar('0')).toUpper());
        m_statusLabel->setStyleSheet("color: red;");
        return;
    }

    m_statusLabel->setText(QString("Showing 0x%1 - 0x%2")
                           .arg(startAddress, 8, 16, QChar('0')).toUpper()
                           .arg(startAddress + totalBytes - 1, 8, 16, QChar('0')).toUpper());
    m_statusLabel->setStyleSheet("color: green;");

    int format = m_formatCombo->currentIndex();

    // Get PC for highlighting
    uint32_t pc = 0;
    if (m_emulator) {
        pc = m_emulator->registers().r[15] & ~1u;
    }

    for (int row = 0; row < rows; ++row) {
        uint32_t rowAddr = startAddress + row * bytesPerRow;

        // Address column
        auto* addrItem = m_table->item(row, 0);
        if (!addrItem) {
            addrItem = new QTableWidgetItem();
            m_table->setItem(row, 0, addrItem);
        }
        addrItem->setText(QString("0x%1").arg(rowAddr, 8, 16, QChar('0')).toUpper());
        addrItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

        // Data columns
        for (int col = 0; col < cols; ++col) {
            int idx = row * cols + col;
            uint32_t value = 0;

            if (format == 0) { // Hex 32-bit
                if (col % 4 == 0 && idx + 3 < totalBytes) {
                    value = *reinterpret_cast<uint32_t*>(&buffer[idx]);
                    col += 3; // Skip next 3 columns
                }
            } else if (format == 1) { // Hex 16-bit
                if (col % 2 == 0 && idx + 1 < totalBytes) {
                    value = *reinterpret_cast<uint16_t*>(&buffer[idx]);
                    col += 1; // Skip next column
                }
            } else { // 8-bit or other
                value = buffer[idx];
            }

            auto* item = m_table->item(row, col + 1);
            if (!item) {
                item = new QTableWidgetItem();
                m_table->setItem(row, col + 1, item);
            }

            item->setText(formatValue(value, format));
            item->setTextAlignment(Qt::AlignCenter | Qt::AlignVCenter);

            // Highlight PC address
            uint32_t cellAddr = startAddress + idx;
            if (cellAddr == pc) {
                item->setBackground(QBrush(QColor(255, 255, 150)));
                addrItem->setBackground(QBrush(QColor(255, 255, 150)));
            } else {
                item->setBackground(QBrush());
                if (col == 0) addrItem->setBackground(QBrush());
            }
        }
    }
}

QString MemoryView::formatValue(uint32_t value, int format) {
    switch (format) {
        case 0: return QString("0x%1").arg(value, 8, 16, QChar('0')).toUpper(); // Hex 32-bit
        case 1: return QString("0x%1").arg(value & 0xFFFF, 4, 16, QChar('0')).toUpper(); // Hex 16-bit
        case 2: return QString("0x%1").arg(value & 0xFF, 2, 16, QChar('0')).toUpper(); // Hex 8-bit
        case 3: return QString::number(value); // Decimal
        case 4: return QString("0b%1").arg(value, 32, 2, QChar('0')); // Binary
        default: return QString("0x%1").arg(value, 8, 16, QChar('0')).toUpper();
    }
}

uint32_t MemoryView::parseAddress(const QString& text) {
    QString cleaned = text.trimmed();
    if (cleaned.startsWith("0x", Qt::CaseInsensitive)) {
        cleaned = cleaned.mid(2);
    }
    bool ok;
    uint32_t addr = cleaned.toUInt(&ok, 16);
    return ok ? addr : 0;
}

} // namespace picolab