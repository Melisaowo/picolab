#include "disassembly_view.h"
#include "emulator.h"
#include "elf_loader.h"
#include <QHeaderView>
#include <QFont>
#include <QScrollBar>
#include <QMessageBox>
#include <QLoggingCategory>
#include <algorithm>

Q_DECLARE_LOGGING_CATEGORY(debugLog)

namespace picolab {

DisassemblyView::DisassemblyView(QWidget* parent)
    : QWidget(parent) {
    setupUI();
}

void DisassemblyView::setupUI() {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);

    // Toolbar
    auto* toolbar = new QHBoxLayout();
    toolbar->addWidget(new QLabel("Address:"));
    m_addressEdit = new QLineEdit();
    m_addressEdit->setPlaceholderText("0x10000000");
    m_addressEdit->setMaximumWidth(150);
    connect(m_addressEdit, &QLineEdit::returnPressed, this, [this]() {
        uint32_t addr = parseAddress(m_addressEdit->text());
        gotoAddress(addr);
    });
    toolbar->addWidget(m_addressEdit);

    m_gotoPcBtn = new QPushButton("Go to PC");
    connect(m_gotoPcBtn, &QPushButton::clicked, this, &DisassemblyView::gotoPC);
    toolbar->addWidget(m_gotoPcBtn);

    auto* prevBtn = new QPushButton("Prev");
    connect(prevBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentAddress >= 32) {
            gotoAddress(m_currentAddress - 32);
        }
    });
    toolbar->addWidget(prevBtn);

    auto* nextBtn = new QPushButton("Next");
    connect(nextBtn, &QPushButton::clicked, this, [this]() {
        gotoAddress(m_currentAddress + 32);
    });
    toolbar->addWidget(nextBtn);

    toolbar->addStretch();
    layout->addLayout(toolbar);

    m_statusLabel = new QLabel("No emulator connected");
    m_statusLabel->setStyleSheet("color: gray; font-style: italic;");
    layout->addWidget(m_statusLabel);

    // Splitter for disassembly and source
    m_splitter = new QSplitter(Qt::Vertical, this);

    // Disassembly table
    m_table = new QTableWidget(20, 4, this);
    m_table->setHorizontalHeaderLabels({"Address", "Bytes", "Instruction", "Source"});
    m_table->verticalHeader()->setVisible(false);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(true);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setFocusPolicy(Qt::NoFocus);

    QFont monoFont("Monospace");
    monoFont.setStyleHint(QFont::Monospace);
    m_table->setFont(monoFont);

    m_splitter->addWidget(m_table);

    // Source view
    m_sourceView = new QTextEdit();
    m_sourceView->setReadOnly(true);
    m_sourceView->setFont(monoFont);
    m_sourceView->setPlaceholderText("Source code will appear here when available...");
    m_splitter->addWidget(m_sourceView);

    m_splitter->setSizes({400, 200});
    layout->addWidget(m_splitter);
}

void DisassemblyView::setEmulator(Emulator* emulator) {
    m_emulator = emulator;
    if (m_emulator) {
        m_statusLabel->setText("Connected - loading symbols...");
        m_statusLabel->setStyleSheet("color: orange;");
        connect(m_emulator, &Emulator::executionStopped, this, &DisassemblyView::refresh);
        connect(m_emulator, &Emulator::breakpointHit, this, &DisassemblyView::refresh);
        connect(m_emulator, &Emulator::stepComplete, this, &DisassemblyView::refresh);
        connect(m_emulator, &Emulator::watchpointHit, this, &DisassemblyView::refresh);

        loadSymbols();
        refresh();
    } else {
        m_statusLabel->setText("No emulator connected");
        m_statusLabel->setStyleSheet("color: gray; font-style: italic;");
        m_addressToSource.clear();
        m_symbols.clear();
    }
}

void DisassemblyView::loadSymbols() {
    if (!m_emulator) return;

    m_addressToSource.clear();
    m_symbols.clear();
    m_sections.clear();

    // Use ELF info from emulator
    const ElfInfo& info = m_emulator->elfInfo();

    if (!info.valid) {
        qCDebug(debugLog) << "ELF not valid:" << QString::fromStdString(info.error);
        return;
    }

    qCDebug(debugLog) << "ELF loaded:" << "Entry: 0x" << QString::number(info.entryPoint, 16)
                      << "Sections:" << info.sections.size();

    for (const auto& section : info.sections) {
        m_sections.push_back(section);
        if (section.name == ".text") {
            // Could parse line number info from DWARF here
            // For now, just note the text section range
        }
    }

    m_statusLabel->setText(QString("Connected - %1 symbols loaded").arg(m_symbols.size()));
    m_statusLabel->setStyleSheet("color: green;");
}

void DisassemblyView::refresh() {
    if (!m_emulator) return;

    // Update PC address
    m_pcAddress = m_emulator->registers().r[15] & ~1u;

    // If current address is not set or far from PC, go to PC
    if (m_currentAddress == 0 ||
        (m_pcAddress > m_currentAddress + 512 || m_pcAddress < m_currentAddress)) {
        gotoPC();
    } else {
        updateDisassembly(m_currentAddress);
    }
}

void DisassemblyView::gotoAddress(uint32_t address) {
    m_currentAddress = address & ~1u; // Align to 2-byte boundary
    m_addressEdit->setText(QString("0x%1").arg(m_currentAddress, 8, 16, QChar('0')).toUpper());
    updateDisassembly(m_currentAddress);
    emit addressChanged(m_currentAddress);
}

void DisassemblyView::gotoPC() {
    gotoAddress(m_pcAddress);
}

void DisassemblyView::updateDisassembly(uint32_t startAddress) {
    if (!m_emulator) return;

    const int rows = 20;
    std::vector<uint8_t> buffer(rows * 4); // Max 4 bytes per instruction

    bool ok = m_emulator->readMemory(startAddress, buffer.data(), buffer.size());
    if (!ok) {
        m_statusLabel->setText(QString("Failed to read memory at 0x%1")
                               .arg(startAddress, 8, 16, QChar('0')).toUpper());
        m_statusLabel->setStyleSheet("color: red;");
        return;
    }

    m_statusLabel->setText(QString("Disassembly at 0x%1")
                           .arg(startAddress, 8, 16, QChar('0')).toUpper());
    m_statusLabel->setStyleSheet("color: green;");

    uint32_t addr = startAddress;
    QString sourceText;

    for (int row = 0; row < rows; ++row) {
        if (addr >= startAddress + buffer.size()) break;

        uint16_t instr1 = 0;
        uint16_t instr2 = 0;
        bool is32bit = false;

        // Read first halfword
        if (addr + 1 < startAddress + buffer.size()) {
            instr1 = *reinterpret_cast<uint16_t*>(&buffer[addr - startAddress]);
        }

        // Check if 32-bit instruction
        uint16_t top5 = instr1 >> 11;
        if (top5 >= 0x1D) { // 0x1D, 0x1E, 0x1F = 32-bit instructions
            is32bit = true;
            if (addr + 3 < startAddress + buffer.size()) {
                instr2 = *reinterpret_cast<uint16_t*>(&buffer[addr - startAddress + 2]);
            }
        }

        QString instruction = decodeInstruction(addr, instr1, is32bit, instr2);
        SourceLocation srcLoc = getSourceLocation(addr);

        // Address column
        auto* addrItem = m_table->item(row, 0);
        if (!addrItem) {
            addrItem = new QTableWidgetItem();
            m_table->setItem(row, 0, addrItem);
        }
        addrItem->setText(formatAddress(addr));
        addrItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

        // Bytes column
        auto* bytesItem = m_table->item(row, 1);
        if (!bytesItem) {
            bytesItem = new QTableWidgetItem();
            m_table->setItem(row, 1, bytesItem);
        }
        QString bytesStr = QString("%1 %2")
                               .arg(instr1, 4, 16, QChar('0')).toUpper()
                               .arg(instr2, 4, 16, QChar('0')).toUpper();
        if (!is32bit) {
            bytesStr = QString("%1").arg(instr1, 4, 16, QChar('0')).toUpper();
        }
        bytesItem->setText(bytesStr);
        bytesItem->setTextAlignment(Qt::AlignCenter | Qt::AlignVCenter);

        // Instruction column
        auto* instrItem = m_table->item(row, 2);
        if (!instrItem) {
            instrItem = new QTableWidgetItem();
            m_table->setItem(row, 2, instrItem);
        }
        instrItem->setText(instruction);
        instrItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);

        // Source column
        auto* srcItem = m_table->item(row, 3);
        if (!srcItem) {
            srcItem = new QTableWidgetItem();
            m_table->setItem(row, 3, srcItem);
        }
        if (srcLoc.line > 0) {
            srcItem->setText(QString("%1:%2").arg(srcLoc.file).arg(srcLoc.line));
            srcItem->setToolTip(srcLoc.function);
        } else {
            srcItem->setText("");
        }
        srcItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);

        // Highlight PC row
        QBrush pcBrush(QColor(255, 255, 150));
        QBrush normalBrush;
        if (addr == m_pcAddress) {
            addrItem->setBackground(pcBrush);
            bytesItem->setBackground(pcBrush);
            instrItem->setBackground(pcBrush);
            srcItem->setBackground(pcBrush);

            // Ensure PC row is visible
            m_table->scrollToItem(instrItem, QAbstractItemView::PositionAtCenter);
        } else {
            addrItem->setBackground(normalBrush);
            bytesItem->setBackground(normalBrush);
            instrItem->setBackground(normalBrush);
            srcItem->setBackground(normalBrush);
        }

        // Build source view text
        if (srcLoc.line > 0) {
            sourceText += QString("%1:%2  %3\n").arg(srcLoc.file).arg(srcLoc.line).arg(instruction);
        } else {
            sourceText += QString("0x%1  %2\n").arg(addr, 8, 16, QChar('0')).toUpper().arg(instruction);
        }

        addr += is32bit ? 4 : 2;
    }

    m_sourceView->setPlainText(sourceText);
    // Highlight current line in source view
    if (m_pcAddress > startAddress) {
        // Find the line corresponding to PC
        // (simplified - just scroll to show context)
    }
}

QString DisassemblyView::decodeInstruction(uint32_t address, uint16_t instr1, bool& is32bit, uint16_t instr2) {
    Q_UNUSED(address);
    is32bit = false;

    // Quick check for 32-bit instruction
    uint16_t top5 = instr1 >> 11;
    if (top5 >= 0x1D) {
        is32bit = true;
        // Decode common 32-bit instructions
        if ((instr1 & 0xF800) == 0xF000) {
            // BL instruction
            uint32_t s = (instr1 >> 10) & 1;
            uint32_t imm10 = instr1 & 0x3FF;
            uint32_t j1 = (instr2 >> 13) & 1;
            uint32_t j2 = (instr2 >> 11) & 1;
            uint32_t imm11 = instr2 & 0x7FF;

            uint32_t i1 = ~(j1 ^ s) & 1;
            uint32_t i2 = ~(j2 ^ s) & 1;
            int32_t offset = (static_cast<int32_t>(s) << 24) |
                             (static_cast<int32_t>(i1) << 23) |
                             (static_cast<int32_t>(i2) << 22) |
                             (static_cast<int32_t>(imm10) << 12) |
                             (static_cast<int32_t>(imm11) << 1);
            if (offset & (1 << 24)) offset |= 0xFE000000;

            uint32_t target = (address + 4 + offset) | 1;
            return QString("BL      0x%1").arg(target, 8, 16, QChar('0')).toUpper();
        }

        if ((instr1 & 0xFBE0) == 0xF200 || (instr1 & 0xFBE0) == 0xF600) {
            // MOVW/MOVT
            bool isMovt = (instr1 & 0x0400) != 0;
            uint32_t rd = (instr1 >> 8) & 0xF;
            uint32_t i = (instr1 >> 7) & 1;
            uint32_t imm4_low = (instr1 >> 4) & 0x7;
            uint32_t imm4 = (i << 3) | imm4_low;
            uint32_t imm12 = instr2 & 0xFFF;
            uint32_t imm16 = (imm4 << 12) | imm12;

            if (isMovt) {
                return QString("MOVT    R%1, #0x%2").arg(rd).arg(imm16, 4, 16, QChar('0')).toUpper();
            } else {
                return QString("MOVW    R%1, #0x%2").arg(rd).arg(imm16, 4, 16, QChar('0')).toUpper();
            }
        }

        if ((instr1 & 0xFFFF) == 0xF3EF && (instr2 & 0xF000) == 0x8000) {
            // MRS
            uint32_t rd = (instr2 >> 8) & 0xF;
            uint32_t specReg = instr2 & 0xFF;
            const char* regName = "UNKNOWN";
            switch (specReg) {
                case 0x00: regName = "APSR"; break;
                case 0x05: regName = "IPSR"; break;
                case 0x06: regName = "EPSR"; break;
            }
            return QString("MRS     R%1, %2").arg(rd).arg(regName);
        }

        if ((instr1 & 0xFF00) == 0xF300 && (instr2 & 0xFF00) == 0x8800) {
            // MSR
            uint32_t rn = instr2 & 0xF;
            bool isMsp = ((instr1 & 0x00F0) == 0x0000);
            return QString("MSR     %1, R%2").arg(isMsp ? "MSP" : "PSP").arg(rn);
        }

        if ((instr1 & 0xFF00) == 0xED00) {
            return "VFP     (NOP on Cortex-M0+)";
        }

        return QString("DC.W    0x%1%2").arg(instr1, 4, 16, QChar('0')).toUpper().arg(instr2, 4, 16, QChar('0')).toUpper();
    }

    // 16-bit instructions
    is32bit = false;

    // Shift immediate
    if ((instr1 & 0xE000) == 0x0000) {
        uint32_t rd = instr1 & 0x7;
        uint32_t rm = (instr1 >> 3) & 0x7;
        uint32_t shiftType = (instr1 >> 11) & 0x3;
        uint32_t imm5 = (instr1 >> 6) & 0x1F;
        if (imm5 == 0) imm5 = 32;
        const char* ops[] = {"LSL", "LSR", "ASR"};
        return QString("%1      R%2, R%3, #%4").arg(ops[shiftType]).arg(rd).arg(rm).arg(imm5);
    }

    // MOV/CMP/ADD/SUB immediate
    if ((instr1 & 0xF800) == 0x2000) { // MOVS
        uint32_t rd = (instr1 >> 8) & 0x7;
        uint32_t imm8 = instr1 & 0xFF;
        return QString("MOVS    R%1, #0x%2").arg(rd).arg(imm8, 2, 16, QChar('0')).toUpper();
    }
    if ((instr1 & 0xF800) == 0x2800) { // CMPS
        uint32_t rn = (instr1 >> 8) & 0x7;
        uint32_t imm8 = instr1 & 0xFF;
        return QString("CMP     R%1, #0x%2").arg(rn).arg(imm8, 2, 16, QChar('0')).toUpper();
    }
    if ((instr1 & 0xF800) == 0x3000) { // ADDS
        uint32_t rd = (instr1 >> 8) & 0x7;
        uint32_t imm8 = instr1 & 0xFF;
        return QString("ADDS    R%1, #0x%2").arg(rd).arg(imm8, 2, 16, QChar('0')).toUpper();
    }
    if ((instr1 & 0xF800) == 0x3800) { // SUBS
        uint32_t rd = (instr1 >> 8) & 0x7;
        uint32_t imm8 = instr1 & 0xFF;
        return QString("SUBS    R%1, #0x%2").arg(rd).arg(imm8, 2, 16, QChar('0')).toUpper();
    }

    // ADD/SUB register
    if ((instr1 & 0xE000) == 0x2000) {
        uint32_t rd = instr1 & 0x7;
        uint32_t rn = (instr1 >> 3) & 0x7;
        uint32_t rm = (instr1 >> 6) & 0x7;
        bool isSub = (instr1 >> 9) & 1;
        bool imm = (instr1 >> 10) & 1;
        if (imm) {
            uint32_t imm3 = (instr1 >> 6) & 0x7;
            return QString("%1      R%2, R%3, #%4").arg(isSub ? "SUB" : "ADD").arg(rd).arg(rn).arg(imm3);
        } else {
            return QString("%1      R%2, R%3, R%4").arg(isSub ? "SUB" : "ADD").arg(rd).arg(rn).arg(rm);
        }
    }

    // ALU operations
    if ((instr1 & 0xFC00) == 0x4000) {
        uint32_t rd = instr1 & 0x7;
        uint32_t rm = (instr1 >> 3) & 0x7;
        uint32_t op = (instr1 >> 6) & 0xF;
        const char* ops[] = {"AND", "EOR", "LSL", "LSR", "ASR", "ADC", "SBC", "ROR",
                             "TST", "NEG", "CMP", "CMN", "ORR", "MUL", "BIC", "MVN"};
        if (op <= 7 || op >= 12) {
            return QString("%1      R%2, R%3").arg(ops[op]).arg(rd).arg(rm);
        } else {
            return QString("%1      R%2, R%3").arg(ops[op]).arg(rd).arg(rm);
        }
    }

    // Hi register ops / BX
    if ((instr1 & 0xFC00) == 0x4400) {
        uint32_t rd = (instr1 & 0x7) | ((instr1 >> 4) & 0x8);
        uint32_t rm = (instr1 >> 3) & 0xF;
        uint32_t op = (instr1 >> 8) & 0x3;
        const char* ops[] = {"ADD", "CMP", "MOV", "BX"};
        return QString("%1      R%2, R%3").arg(ops[op]).arg(rd).arg(rm);
    }

    // LDR/STR immediate
    if ((instr1 & 0xE000) == 0x6000) {
        uint32_t rd = instr1 & 0x7;
        uint32_t rn = (instr1 >> 3) & 0x7;
        uint32_t imm5 = (instr1 >> 6) & 0x1F;
        uint32_t size = (instr1 >> 10) & 0x3;
        bool isLoad = ((instr1 >> 12) & 1) == 0;
        const char* sizes[] = {"", "B", "H", ""};
        return QString("%1%2     R%3, [R%4, #%5]").arg(isLoad ? "LDR" : "STR").arg(sizes[size]).arg(rd).arg(rn).arg(imm5 * (size == 1 ? 1 : (size == 2 ? 2 : 4)));
    }

    // LDR/STR register offset
    if ((instr1 & 0xF000) == 0x5000) {
        uint32_t rd = instr1 & 0x7;
        uint32_t rn = (instr1 >> 3) & 0x7;
        uint32_t rm = (instr1 >> 6) & 0x7;
        bool isByte = (instr1 >> 10) & 1;
        bool isLoad = (instr1 >> 11) & 1;
        return QString("%1%2     R%3, [R%4, R%5]").arg(isLoad ? "LDR" : "STR").arg(isByte ? "B" : "").arg(rd).arg(rn).arg(rm);
    }

    // LDR/STR sign extended
    if ((instr1 & 0xF000) == 0x8000) {
        uint32_t rd = instr1 & 0x7;
        uint32_t rn = (instr1 >> 3) & 0x7;
        uint32_t rm = (instr1 >> 6) & 0x7;
        bool isByte = (instr1 >> 11) & 1;
        bool isLoad = (instr1 >> 12) & 1;
        return QString("%1%2     R%3, [R%4, R%5]").arg(isLoad ? "LDR" : "STR").arg(isByte ? "B" : "H").arg(rd).arg(rn).arg(rm);
    }

    // LDR/STR SP-relative
    if ((instr1 & 0xF000) == 0x9000) {
        uint32_t rd = (instr1 >> 8) & 0x7;
        uint32_t imm8 = instr1 & 0xFF;
        bool isLoad = (instr1 >> 12) & 1;
        return QString("%1      R%2, [SP, #%3]").arg(isLoad ? "LDR" : "STR").arg(rd).arg(imm8 * 4);
    }

    // LDM/STM
    if ((instr1 & 0xF000) == 0xC000) {
        bool isLoad = (instr1 >> 11) & 1;
        uint32_t rn = (instr1 >> 8) & 0x7;
        uint32_t regList = instr1 & 0xFF;
        return QString("%1      R%2!, {%3}").arg(isLoad ? "LDMIA" : "STMIA").arg(rn).arg(regList, 2, 16, QChar('0')).toUpper();
    }

    // LDR literal (PC-relative)
    if ((instr1 & 0xF800) == 0x4800) {
        uint32_t rd = (instr1 >> 8) & 0x7;
        uint32_t imm8 = instr1 & 0xFF;
        uint32_t addr = ((address + 4) & ~3u) + imm8 * 4;
        return QString("LDR      R%1, [PC, #%2] ; 0x%3").arg(rd).arg(imm8 * 4).arg(addr, 8, 16, QChar('0')).toUpper();
    }

    // ADR (ADD PC-relative)
    if ((instr1 & 0xF800) == 0xA000) {
        uint32_t rd = (instr1 >> 8) & 0x7;
        uint32_t imm8 = instr1 & 0xFF;
        uint32_t addr = ((address + 4) & ~3u) + imm8 * 4;
        return QString("ADR      R%1, 0x%2").arg(rd).arg(addr, 8, 16, QChar('0')).toUpper();
    }

    // ADD SP-relative
    if ((instr1 & 0xF800) == 0xA800) {
        uint32_t rd = (instr1 >> 8) & 0x7;
        uint32_t imm8 = instr1 & 0xFF;
        return QString("ADD      R%1, SP, #%2").arg(rd).arg(imm8 * 4);
    }

    // ADD/SUB SP with immediate
    if ((instr1 & 0xFF80) == 0xB000 || (instr1 & 0xFF80) == 0xB080) {
        uint32_t imm7 = instr1 & 0x7F;
        bool isAdd = (instr1 >> 7) & 1;
        return QString("%1      SP, SP, #%2").arg(isAdd ? "ADD" : "SUB").arg(imm7 * 4);
    }

    // Conditional branch
    if ((instr1 & 0xF000) == 0xD000) {
        uint32_t cond = (instr1 >> 8) & 0xF;
        int32_t imm8 = static_cast<int8_t>(instr1 & 0xFF);
        int32_t offset = imm8 * 2;
        uint32_t target = (address + 4 + offset) | 1;
        const char* conds[] = {"EQ", "NE", "CS", "CC", "MI", "PL", "VS", "VC", "HI", "LS", "GE", "LT", "GT", "LE", "AL", "NV"};
        return QString("B%1     0x%2").arg(conds[cond]).arg(target, 8, 16, QChar('0')).toUpper();
    }

    // Unconditional branch
    if ((instr1 & 0xF800) == 0xE000) {
        int32_t imm11 = static_cast<int16_t>((instr1 & 0x7FF) << 5) >> 5;
        int32_t offset = imm11 * 2;
        uint32_t target = (address + 4 + offset) | 1;
        return QString("B       0x%1").arg(target, 8, 16, QChar('0')).toUpper();
    }

    // PUSH/POP
    if ((instr1 & 0xFE00) == 0xB400 || (instr1 & 0xFE00) == 0xBC00) {
        uint32_t regs = instr1 & 0xFF;
        bool isPop = (instr1 >> 11) & 1;
        bool includeLr = (instr1 >> 8) & 1;
        QString regList;
        for (int i = 0; i < 8; ++i) {
            if (regs & (1 << i)) {
                if (!regList.isEmpty()) regList += ", ";
                regList += QString("R%1").arg(i);
            }
        }
        if (includeLr) {
            if (!regList.isEmpty()) regList += ", ";
            regList += "LR";
        }
        return QString("%1      {%2}").arg(isPop ? "POP" : "PUSH").arg(regList);
    }

    // BKPT
    if ((instr1 & 0xFF00) == 0xBE00) {
        return "BKPT    #0";
    }

    // SVC
    if ((instr1 & 0xFF00) == 0xDF00) {
        return QString("SVC     #%1").arg(instr1 & 0xFF);
    }

    // NOP
    if (instr1 == 0xBF00) {
        return "NOP";
    }

    // WFE/WFI
    if (instr1 == 0xBF20) return "WFE";
    if (instr1 == 0xBF30) return "WFI";

    return QString("UNKNOWN 0x%1").arg(instr1, 4, 16, QChar('0')).toUpper();
}

QString DisassemblyView::formatAddress(uint32_t address) {
    // Check for known symbols
    auto it = m_symbols.find(address);
    if (it != m_symbols.end()) {
        return QString("0x%1 <%2>").arg(address, 8, 16, QChar('0')).toUpper().arg(it->second);
    }
    return QString("0x%1").arg(address, 8, 16, QChar('0')).toUpper();
}

picolab::SourceLocation DisassemblyView::getSourceLocation(uint32_t address) {
    picolab::SourceLocation loc;

    // Check exact match first
    auto it = m_addressToSource.find(address);
    if (it != m_addressToSource.end()) {
        return it->second;
    }

    // Find nearest preceding source location
    // For now, just return empty - full DWARF parsing would be needed
    return loc;
}

uint32_t DisassemblyView::parseAddress(const QString& text) {
    QString cleaned = text.trimmed();
    if (cleaned.startsWith("0x", Qt::CaseInsensitive)) {
        cleaned = cleaned.mid(2);
    }
    bool ok;
    uint32_t addr = cleaned.toUInt(&ok, 16);
    return ok ? addr : 0;
}

} // namespace picolab