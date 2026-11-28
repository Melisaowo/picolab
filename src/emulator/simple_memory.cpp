#include "memory.h"
#include <QLoggingCategory>
#include <algorithm>
#include <cstring>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

class SimpleMemory : public Memory {
public:
    SimpleMemory() = default;
    ~SimpleMemory() override = default;

    bool addRegion(const Region& region) override {
        // Check for overlap
        for (const auto& existing : m_regions) {
            uint32_t existingEnd = existing.start + existing.size;
            uint32_t newEnd = region.start + region.size;
            if (region.start < existingEnd && newEnd > existing.start) {
                qCWarning(emulatorLog) << "Memory region overlap detected";
                return false;
            }
        }
        m_regions.push_back(region);
        // Sort by start address
        std::sort(m_regions.begin(), m_regions.end(),
                  [](const Region& a, const Region& b) { return a.start < b.start; });
        return true;
    }

    bool removeRegion(uint32_t start) override {
        auto it = std::find_if(m_regions.begin(), m_regions.end(),
                               [start](const Region& r) { return r.start == start; });
        if (it != m_regions.end()) {
            m_regions.erase(it);
            return true;
        }
        return false;
    }

    bool read(uint32_t address, uint8_t* data, size_t size) override {
        Region* region = findRegion(address, size);
        if (!region || !region->readable) {
            qCDebug(emulatorLog) << "Memory READ MISS: addr=0x" << QString::number(address, 16) << " size=" << size;
            return false;
        }
        if (address >= 0xD0000000 && address < 0xD0000100) {
            qCDebug(emulatorLog) << "Memory READ HIT SIO: addr=0x" << QString::number(address, 16) << " size=" << size;
        } else {
            qCDebug(emulatorLog) << "Memory READ HIT: addr=0x" << QString::number(address, 16) << " size=" << size << " region=0x" << QString::number(region->start, 16) << " type=" << (int)region->type;
        }

        if (region->readCallback) {
            // Callback returns true if it handled the read (provided data), false if not handled
            if (region->readCallback(address, data, size)) {
                return true;
            }
            // Callback didn't handle it, fall through to direct memory access
        }

        // Direct memory access
        if (address + size > region->start + region->data.size()) return false;
        uint32_t offset = address - region->start;
        std::memcpy(data, region->data.data() + offset, size);
        return true;
    }

    bool write(uint32_t address, const uint8_t* data, size_t size) override {
        Region* region = findRegion(address, size);
        if (!region || !region->writable) return false;

        if (region->writeCallback) {
            // Callback returns true if it handled the write (allowed or blocked), false if not handled
            if (region->writeCallback(address, data, size)) {
                return true;
            }
            // Callback didn't handle it, fall through to direct memory access
        }

        if (address + size > region->start + region->data.size()) return false;
        uint32_t offset = address - region->start;
        std::memcpy(region->data.data() + offset, data, size);
        return true;
    }

    uint8_t read8(uint32_t address) override {
        uint8_t val = 0;
        read(address, &val, 1);
        return val;
    }

    uint16_t read16(uint32_t address) override {
        // Check alignment for 16-bit access
        if (address & 0x1) {
            qCWarning(emulatorLog) << "Unaligned 16-bit READ at 0x" << QString::number(address, 16) << " - real Cortex-M0+ would fault if UNALIGN_TRP=1";
        }
        uint16_t val = 0;
        read(address, reinterpret_cast<uint8_t*>(&val), 2);
        return val;
    }

    uint32_t read32(uint32_t address) override {
        // Check alignment for 32-bit access
        if (address & 0x3) {
            qCWarning(emulatorLog) << "Unaligned 32-bit READ at 0x" << QString::number(address, 16) << " - real Cortex-M0+ would fault if UNALIGN_TRP=1";
        }
        uint32_t val = 0;
        read(address, reinterpret_cast<uint8_t*>(&val), 4);
        return val;
    }

    void write8(uint32_t address, uint8_t value) override {
        write(address, &value, 1);
    }

    void write16(uint32_t address, uint16_t value) override {
        // Check alignment for 16-bit access
        if (address & 0x1) {
            qCWarning(emulatorLog) << "Unaligned 16-bit WRITE at 0x" << QString::number(address, 16) << " - real Cortex-M0+ would fault if UNALIGN_TRP=1";
        }
        write(address, reinterpret_cast<const uint8_t*>(&value), 2);
    }

    void write32(uint32_t address, uint32_t value) override {
        // Check alignment for 32-bit access
        if (address & 0x3) {
            qCWarning(emulatorLog) << "Unaligned 32-bit WRITE at 0x" << QString::number(address, 16) << " - real Cortex-M0+ would fault if UNALIGN_TRP=1";
        }
        write(address, reinterpret_cast<const uint8_t*>(&value), 4);
    }

    // Add a simple RAM region
    bool addRamRegion(uint32_t start, uint32_t size) {
        Region region;
        region.start = start;
        region.size = size;
        region.type = RegionType::RAM;
        region.data.resize(size);
        region.readable = true;
        region.writable = true;
        region.executable = true; // RAM can be executable
        return addRegion(region);
    }

    // Add a flash region (read-only, executable)
    bool addFlashRegion(uint32_t start, uint32_t size) {
        Region region;
        region.start = start;
        region.size = size;
        region.type = RegionType::Flash;
        region.data.resize(size);
        region.readable = true;
        region.writable = false;
        region.executable = true;
        return addRegion(region);
    }

    // Add a peripheral region with callbacks
    bool addPeripheralRegion(uint32_t start, uint32_t size,
                             std::function<bool(uint32_t, uint8_t*, size_t)> readCb,
                             std::function<bool(uint32_t, const uint8_t*, size_t)> writeCb) {
        Region region;
        region.start = start;
        region.size = size;
        region.type = RegionType::Peripheral;
        region.readable = true;
        region.writable = true;
        region.executable = false;
        region.readCallback = std::move(readCb);
        region.writeCallback = std::move(writeCb);
        return addRegion(region);
    }

    // Load binary data into a region
    bool loadIntoRegion(uint32_t regionStart, const uint8_t* data, size_t size, uint32_t offset = 0) {
        Region* region = findRegion(regionStart + offset, size);
        if (!region || !region->writable) return false;
        if (regionStart + offset + size > region->start + region->data.size()) return false;
        std::memcpy(region->data.data() + offset, data, size);
        return true;
    }

private:
    std::vector<Region> m_regions;

    Region* findRegion(uint32_t address, size_t size) {
        // Binary search since regions are sorted by start address
        // Find first region with start > address, then check previous region
        auto it = std::upper_bound(m_regions.begin(), m_regions.end(), address,
            [](uint32_t value, const Region& region) { return value < region.start; });

        // Check the region before the upper_bound (could contain address)
        if (it != m_regions.begin()) {
            --it;
            uint32_t regionEnd = it->start + it->size;
            if (address >= it->start && address + size <= regionEnd) {
                return &(*it);
            }
        }
        return nullptr;
    }
};

// Factory function
std::unique_ptr<Memory> createSimpleMemory() {
    return std::make_unique<SimpleMemory>();
}

} // namespace picolab