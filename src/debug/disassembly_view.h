#pragma once

#include <QWidget>
#include <QTableWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QTextEdit>
#include <QSplitter>
#include <cstdint>
#include <vector>
#include <map>
#include <string>

#include "emulator.h"
#include "elf_loader.h"

namespace picolab {

struct SourceLocation {
    QString file;
    int line = 0;
    QString function;
};

class DisassemblyView : public QWidget {
    Q_OBJECT

public:
    explicit DisassemblyView(QWidget* parent = nullptr);
    ~DisassemblyView() override = default;

    void setEmulator(Emulator* emulator);

public slots:
    void refresh();
    void gotoAddress(uint32_t address);
    void gotoPC();

private:
    Emulator* m_emulator = nullptr;
    QTableWidget* m_table = nullptr;
    QTextEdit* m_sourceView = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLineEdit* m_addressEdit = nullptr;
    QPushButton* m_gotoPcBtn = nullptr;
    QSplitter* m_splitter = nullptr;
    uint32_t m_currentAddress = 0;
    uint32_t m_pcAddress = 0;

    // Symbol mapping
    std::map<uint32_t, SourceLocation> m_addressToSource;
    std::map<uint32_t, QString> m_symbols; // address -> symbol name
    std::vector<ElfSection> m_sections;

    void setupUI();
    void updateDisassembly(uint32_t startAddress);
    void loadSymbols();
    QString decodeInstruction(uint32_t address, uint16_t instr1, bool& is32bit, uint16_t instr2 = 0);
    QString formatAddress(uint32_t address);
    SourceLocation getSourceLocation(uint32_t address);
    uint32_t parseAddress(const QString& text);

signals:
    void addressChanged(uint32_t address);
};

} // namespace picolab