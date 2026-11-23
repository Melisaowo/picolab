#pragma once

#include <cstdint>
#include <vector>
#include <functional>
#include <memory>

namespace picolab {

class Memory {
public:
    enum class RegionType {
        RAM,
        Flash,
        Peripheral,
        Reserved
    };

    struct Region {
        uint32_t start = 0;
        uint32_t size = 0;
        RegionType type = RegionType::Reserved;
        std::vector<uint8_t> data;
        bool readable = true;
        bool writable = true;
        bool executable = false;

        std::function<bool(uint32_t, uint8_t*, size_t)> readCallback;
        std::function<bool(uint32_t, const uint8_t*, size_t)> writeCallback;
    };

    Memory() = default;
    virtual ~Memory() = default;

    virtual bool addRegion(const Region& region) = 0;
    virtual bool removeRegion(uint32_t start) = 0;

    virtual bool read(uint32_t address, uint8_t* data, size_t size) = 0;
    virtual bool write(uint32_t address, const uint8_t* data, size_t size) = 0;

    virtual uint8_t read8(uint32_t address) = 0;
    virtual uint16_t read16(uint32_t address) = 0;
    virtual uint32_t read32(uint32_t address) = 0;

    virtual void write8(uint32_t address, uint8_t value) = 0;
    virtual void write16(uint32_t address, uint16_t value) = 0;
    virtual void write32(uint32_t address, uint32_t value) = 0;

    // RP2040 memory map constants
    static constexpr uint32_t FLASH_BASE = 0x10000000;
    static constexpr uint32_t FLASH_SIZE = 2 * 1024 * 1024; // 2MB
    static constexpr uint32_t RAM_BASE = 0x20000000;
    static constexpr uint32_t RAM_SIZE = 264 * 1024; // 264KB
    static constexpr uint32_t PERIPHERAL_BASE = 0x40000000;
    static constexpr uint32_t PERIPHERAL_SIZE = 1024 * 1024; // 1MB
    static constexpr uint32_t PPB_BASE = 0xE0000000; // Private Peripheral Bus
    static constexpr uint32_t PPB_SIZE = 1024 * 1024;
};

// Factory function for SimpleMemory
std::unique_ptr<Memory> createSimpleMemory();

} // namespace picolab