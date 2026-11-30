#include "elf_loader.h"
#include "memory.h"
#include <QFile>
#include <QLoggingCategory>
#include <algorithm>
#include <cstring>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

#pragma pack(push, 1)
struct Elf32_Ehdr {
    uint8_t e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint32_t e_entry;
    uint32_t e_phoff;
    uint32_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
};

struct Elf32_Shdr {
    uint32_t sh_name;
    uint32_t sh_type;
    uint32_t sh_flags;
    uint32_t sh_addr;
    uint32_t sh_offset;
    uint32_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint32_t sh_addralign;
    uint32_t sh_entsize;
};

struct Elf32_Phdr {
    uint32_t p_type;
    uint32_t p_offset;
    uint32_t p_vaddr;
    uint32_t p_paddr;
    uint32_t p_filesz;
    uint32_t p_memsz;
    uint32_t p_flags;
    uint32_t p_align;
};

struct Elf32_Sym {
    uint32_t st_name;
    uint32_t st_value;
    uint32_t st_size;
    uint8_t st_info;
    uint8_t st_other;
    uint16_t st_shndx;
};
#pragma pack(pop)

constexpr uint32_t ELF_MAGIC = 0x464C457F; // \x7F ELF
constexpr uint16_t ET_EXEC = 2;
constexpr uint16_t EM_ARM = 40;
constexpr uint32_t PT_LOAD = 1;
constexpr uint32_t SHT_PROGBITS = 1;
constexpr uint32_t SHT_SYMTAB = 2;
constexpr uint32_t SHT_STRTAB = 3;
constexpr uint32_t SHF_ALLOC = 1;
constexpr uint32_t SHF_WRITE = 2;
constexpr uint32_t SHF_EXECINSTR = 4;

class ElfLoader::Impl {
public:
    ElfInfo m_lastInfo;

    bool readElfHeader(QFile& file, Elf32_Ehdr& ehdr) {
        if (file.size() < static_cast<qint64>(sizeof(Elf32_Ehdr))) {
            m_lastInfo.error = "File too small for ELF header";
            return false;
        }
        file.seek(0);
        if (file.read(reinterpret_cast<char*>(&ehdr), sizeof(Elf32_Ehdr)) != sizeof(Elf32_Ehdr)) {
            m_lastInfo.error = "Failed to read ELF header";
            return false;
        }

        // Check magic
        uint32_t magic = *reinterpret_cast<uint32_t*>(ehdr.e_ident);
        if (magic != ELF_MAGIC) {
            m_lastInfo.error = "Not a valid ELF file";
            return false;
        }

        // Check 32-bit, little-endian, ARM
        if (ehdr.e_ident[4] != 1) { // ELFCLASS32
            m_lastInfo.error = "Not a 32-bit ELF";
            return false;
        }
        if (ehdr.e_ident[5] != 1) { // ELFDATA2LSB
            m_lastInfo.error = "Not little-endian";
            return false;
        }
        if (ehdr.e_machine != EM_ARM) {
            m_lastInfo.error = "Not ARM architecture";
            return false;
        }
        if (ehdr.e_type != ET_EXEC) {
            m_lastInfo.error = "Not an executable";
            return false;
        }

        return true;
    }

    bool readSectionHeaders(QFile& file, const Elf32_Ehdr& ehdr,
                            std::vector<Elf32_Shdr>& sections,
                            std::string& shstrtab) {
        if (ehdr.e_shoff == 0 || ehdr.e_shnum == 0) {
            return true; // No section headers
        }

        file.seek(ehdr.e_shoff);
        sections.resize(ehdr.e_shnum);

        for (uint16_t i = 0; i < ehdr.e_shnum; ++i) {
            if (file.read(reinterpret_cast<char*>(&sections[i]), sizeof(Elf32_Shdr)) != sizeof(Elf32_Shdr)) {
                m_lastInfo.error = "Failed to read section header";
                return false;
            }
        }

        // Read section name string table
        if (ehdr.e_shstrndx < ehdr.e_shnum) {
            const auto& shstrtabShdr = sections[ehdr.e_shstrndx];
            file.seek(shstrtabShdr.sh_offset);
            shstrtab.resize(shstrtabShdr.sh_size);
            if (file.read(&shstrtab[0], shstrtabShdr.sh_size) != static_cast<qint64>(shstrtabShdr.sh_size)) {
                m_lastInfo.error = "Failed to read section name string table";
                return false;
            }
        }

        return true;
    }

    bool readProgramHeaders(QFile& file, const Elf32_Ehdr& ehdr,
                            std::vector<Elf32_Phdr>& segments) {
        if (ehdr.e_phoff == 0 || ehdr.e_phnum == 0) {
            return true; // No program headers
        }

        file.seek(ehdr.e_phoff);
        segments.resize(ehdr.e_phnum);

        for (uint16_t i = 0; i < ehdr.e_phnum; ++i) {
            if (file.read(reinterpret_cast<char*>(&segments[i]), sizeof(Elf32_Phdr)) != sizeof(Elf32_Phdr)) {
                m_lastInfo.error = "Failed to read program header";
                return false;
            }
        }

        return true;
    }

    ElfInfo parseElf(const std::string& filePath) {
        ElfInfo info;
        QFile file(QString::fromStdString(filePath));
        if (!file.open(QIODevice::ReadOnly)) {
            info.error = "Cannot open file: " + filePath;
            return info;
        }

        Elf32_Ehdr ehdr;
        if (!readElfHeader(file, ehdr)) {
            return info;
        }

        std::vector<Elf32_Shdr> sections;
        std::string shstrtab;
        if (!readSectionHeaders(file, ehdr, sections, shstrtab)) {
            return info;
        }

        std::vector<Elf32_Phdr> segments;
        if (!readProgramHeaders(file, ehdr, segments)) {
            return info;
        }

        info.entryPoint = ehdr.e_entry;
        info.isThumb = (ehdr.e_entry & 1) != 0;
        info.vectorTableAddr = 0; // Will be set from first loadable section

        // Process loadable segments (PT_LOAD)
        for (const auto& phdr : segments) {
            if (phdr.p_type != PT_LOAD) continue;
            if (phdr.p_filesz == 0) continue;

            // This segment should be loaded at p_vaddr
            if (info.vectorTableAddr == 0 && (phdr.p_flags & 0x4)) { // Executable
                info.vectorTableAddr = phdr.p_vaddr;
            }

            // Read segment data
            file.seek(phdr.p_offset);
            std::vector<uint8_t> data(phdr.p_filesz);
            if (file.read(reinterpret_cast<char*>(data.data()), phdr.p_filesz) != static_cast<qint64>(phdr.p_filesz)) {
                info.error = "Failed to read segment data";
                return info;
            }

            ElfSection section;
            section.name = ".text"; // Default
            section.address = phdr.p_vaddr;
            section.size = phdr.p_memsz;
            section.offset = phdr.p_offset;
            section.flags = 0;
            if (phdr.p_flags & 0x1) section.flags |= SHF_ALLOC;
            if (phdr.p_flags & 0x2) section.flags |= SHF_WRITE;
            if (phdr.p_flags & 0x4) section.flags |= SHF_EXECINSTR;
            section.data = data; // Copy for potential LMA load
            section.lma = phdr.p_paddr; // Store LMA for later use

            info.sections.push_back(std::move(section));
        }

        // Also process section headers for more detail
        for (const auto& shdr : sections) {
            if (!(shdr.sh_flags & SHF_ALLOC)) continue;
            if (shdr.sh_type != SHT_PROGBITS) continue;
            if (shdr.sh_size == 0) continue;

            std::string name;
            if (shdr.sh_name < shstrtab.size()) {
                name = std::string(shstrtab.c_str() + shdr.sh_name); // stop at NUL
            }

            // Check if this section is already covered by a segment
            bool covered = false;
            for (const auto& seg : info.sections) {
                if (seg.address == shdr.sh_addr && seg.size == shdr.sh_size) {
                    covered = true;
                    break;
                }
            }

            if (!covered) {
                file.seek(shdr.sh_offset);
                std::vector<uint8_t> data(shdr.sh_size);
                if (file.read(reinterpret_cast<char*>(data.data()), shdr.sh_size) != static_cast<qint64>(shdr.sh_size)) {
                    continue;
                }

                ElfSection section;
                section.name = name;
                section.address = shdr.sh_addr;
                section.size = shdr.sh_size;
                section.offset = shdr.sh_offset;
                section.flags = shdr.sh_flags & 0x7;
                section.data = std::move(data);

                info.sections.push_back(std::move(section));
            }
        }

        // Parse symbol table (SHT_SYMTAB) and string table (SHT_STRTAB)
        for (const auto& shdr : sections) {
            if (shdr.sh_type == SHT_SYMTAB) {
                // Found symbol table - need to find associated string table
                uint32_t strtabIdx = shdr.sh_link;
                if (strtabIdx < sections.size()) {
                    const auto& strtabShdr = sections[strtabIdx];
                    if (strtabShdr.sh_type == SHT_STRTAB) {
                        // Read string table
                        file.seek(strtabShdr.sh_offset);
                        std::string strtab;
                        strtab.resize(strtabShdr.sh_size);
                        if (file.read(&strtab[0], strtabShdr.sh_size) == static_cast<qint64>(strtabShdr.sh_size)) {
                            // Read symbol table entries
                            file.seek(shdr.sh_offset);
                            uint32_t numSymbols = shdr.sh_size / sizeof(Elf32_Sym);
                            for (uint32_t i = 0; i < numSymbols; ++i) {
                                Elf32_Sym sym;
                                if (file.read(reinterpret_cast<char*>(&sym), sizeof(Elf32_Sym)) != sizeof(Elf32_Sym)) {
                                    break;
                                }
                                // Skip null symbol (index 0)
                                if (i == 0) continue;

                                std::string symName;
                                if (sym.st_name < strtab.size()) {
                                    symName = std::string(strtab.c_str() + sym.st_name); // stop at NUL
                                }

                                ElfSymbol symbol;
                                symbol.name = symName;
                                symbol.value = sym.st_value;
                                symbol.size = sym.st_size;
                                symbol.info = sym.st_info;
                                symbol.other = sym.st_other;
                                symbol.shndx = sym.st_shndx;

                                info.symbols.push_back(std::move(symbol));
                            }
                            qCDebug(emulatorLog) << "ELF: Parsed" << info.symbols.size() << "symbols from symbol table";
                        }
                    }
                }
            }
        }

        info.valid = true;
        m_lastInfo = info;
        return info;
    }

    bool loadIntoMemory(const std::string& filePath, Memory* memory) {
        ElfInfo info = parseElf(filePath);
        if (!info.valid) {
            return false;
        }

        qCDebug(emulatorLog) << "ELF entry point: 0x" << QString::number(info.entryPoint, 16);
        qCDebug(emulatorLog) << "ELF vector table addr: 0x" << QString::number(info.vectorTableAddr, 16);

        for (const auto& section : info.sections) {
            if (section.data.empty()) continue;

            qCDebug(emulatorLog) << "ELF section:" << QString::fromStdString(section.name)
                                   << "addr=0x" << QString::number(section.address, 16)
                                   << "size=" << section.data.size()
                                   << "flags=" << section.flags
                                   << "lma=0x" << QString::number(section.lma, 16);

            // Determine region type
            bool readable = (section.flags & SHF_ALLOC) != 0;
            bool writable = (section.flags & SHF_WRITE) != 0;
            bool executable = (section.flags & SHF_EXECINSTR) != 0;

            // Check if region already exists
            // For now, just write directly - the memory model will handle regions
            if (!memory->write(section.address, section.data.data(), section.data.size())) {
                qCWarning(emulatorLog) << "Failed to write section" << QString::fromStdString(section.name)
                                       << "at" << QString::number(section.address, 16);
                return false;
            }

            // Also load at LMA (load address in flash) if different from VMA and in flash range
            // This is needed for .data section initial values that startup code copies from flash to RAM
            if (section.lma != 0 && section.lma != section.address) {
                // Check if LMA is in flash range (0x10000000 - 0x10200000)
                if (section.lma >= 0x10000000 && section.lma < 0x10200000) {
                    qCDebug(emulatorLog) << "ELF section (LMA):" << QString::fromStdString(section.name)
                                           << "at 0x" << QString::number(section.lma, 16)
                                           << "data[0]=0x" << QString::number(section.data.size() >= 4 ? *reinterpret_cast<const uint32_t*>(section.data.data()) : 0, 16);
                    if (!memory->write(section.lma, section.data.data(), section.data.size())) {
                        qCWarning(emulatorLog) << "Failed to write section LMA" << QString::fromStdString(section.name)
                                               << "at" << QString::number(section.lma, 16);
                        return false;
                    }
                }
            }
        }

        return true;
    }
};

ElfLoader::ElfLoader(QObject* parent) : QObject(parent), m_impl(std::make_unique<Impl>()) {}

ElfLoader::~ElfLoader() = default;

ElfInfo ElfLoader::load(const std::string& filePath) {
    return m_impl->parseElf(filePath);
}

bool ElfLoader::loadIntoMemory(const std::string& filePath, Memory* memory) {
    bool result = m_impl->loadIntoMemory(filePath, memory);
    if (result) {
        emit loadComplete(true, "ELF loaded successfully");
    } else {
        emit loadComplete(false, QString::fromStdString(m_impl->m_lastInfo.error));
    }
    return result;
}

const ElfInfo& ElfLoader::lastInfo() const {
    return m_impl->m_lastInfo;
}

} // namespace picolab