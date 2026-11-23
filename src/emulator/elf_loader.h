#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <memory>
#include <QObject>

namespace picolab {

class Memory;

struct ElfSection {
    std::string name;
    uint32_t address = 0;   // VMA (virtual memory address)
    uint32_t size = 0;
    uint32_t offset = 0;
    uint32_t flags = 0; // SHF_ALLOC=1, SHF_WRITE=2, SHF_EXECINSTR=4
    uint32_t lma = 0;       // LMA (load memory address, physical address in flash)
    std::vector<uint8_t> data;
};

struct ElfSymbol {
    std::string name;
    uint32_t value = 0;  // Symbol address/value
    uint32_t size = 0;
    uint8_t info = 0;    // Binding/type
    uint8_t other = 0;
    uint16_t shndx = 0;
};

struct ElfInfo {
    uint32_t entryPoint = 0;
    uint32_t vectorTableAddr = 0;
    std::vector<ElfSection> sections;
    std::vector<ElfSymbol> symbols;
    bool isThumb = true;
    bool valid = false;
    std::string error;

    // Look up a symbol by name
    uint32_t getSymbolAddress(const std::string& name) const {
        for (const auto& sym : symbols) {
            if (sym.name == name) return sym.value;
        }
        return 0;
    }
};

class ElfLoader : public QObject {
    Q_OBJECT

public:
    explicit ElfLoader(QObject* parent = nullptr);
    ~ElfLoader() override;

    // Load ELF file and return info (does not write to memory yet)
    ElfInfo load(const std::string& filePath);

    // Load ELF sections into memory
    bool loadIntoMemory(const std::string& filePath, Memory* memory);

    // Get last loaded ELF info
    const ElfInfo& lastInfo() const;

signals:
    void loadProgress(int percent);
    void loadComplete(bool success, const QString& message);

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace picolab