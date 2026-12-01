#pragma once

#include <QObject>
#include <cstdint>
#include <chrono>

namespace picolab {

class Timer : public QObject {
    Q_OBJECT

public:
    static constexpr uint32_t TIMER_BASE = 0x40054000;
    static constexpr uint32_t TIMER_SIZE = 0x44;  // covers up to TIMER_INTS (0x40)
    static constexpr int NUM_ALARMS = 4;

    // Register offsets (RP2040 datasheet register list: TIMER_TIMEHW..TIMER_INTS)
    static constexpr uint32_t REG_TIMEHW = 0x00;   // W:  write TIMELW first, then TIMEHW
    static constexpr uint32_t REG_TIMELW = 0x04;   // W
    static constexpr uint32_t REG_TIMEHR = 0x08;   // R:  upper 32 bits (latched by TIMELR read)
    static constexpr uint32_t REG_TIMELR = 0x0C;   // R:  lower 32 bits (latches TIMEHR)
    static constexpr uint32_t REG_ALARM0 = 0x10;   // Alarm 0
    static constexpr uint32_t REG_ALARM1 = 0x14;   // Alarm 1
    static constexpr uint32_t REG_ALARM2 = 0x18;   // Alarm 2
    static constexpr uint32_t REG_ALARM3 = 0x1C;   // Alarm 3
    static constexpr uint32_t REG_ARMED  = 0x20;   // Armed alarms (write 1 to disarm)
    static constexpr uint32_t REG_TIMERAWH = 0x24; // R:  raw upper 32 bits (no latch)
    static constexpr uint32_t REG_TIMERAWL = 0x28; // R:  raw lower 32 bits
    static constexpr uint32_t REG_DBGPAUSE = 0x2C;
    static constexpr uint32_t REG_PAUSE = 0x30;
    static constexpr uint32_t REG_NMI_MASK = 0x34;
    static constexpr uint32_t REG_INTE = 0x38;     // Interrupt enable
    static constexpr uint32_t REG_INTF = 0x3C;     // Interrupt force
    static constexpr uint32_t REG_INTS = 0x40;     // Interrupt status

    struct Alarm {
        uint64_t targetTime = 0;
        bool enabled = false;
        bool firing = false;
    };

    explicit Timer(QObject* parent = nullptr);
    ~Timer() override;

    void reset();

    // Time access (microseconds since boot)
    uint64_t timeUs() const;
    uint64_t timeUs64() const;
    uint32_t timeUs32() const;

    // Hardware timer registers
    uint32_t timerawh() const;
    uint32_t timerawl() const;

    // Alarms
    void setAlarm(int alarmNum, uint64_t targetTime);
    void enableAlarm(int alarmNum, bool enabled);
    void disableAlarm(int alarmNum);
    Alarm& alarm(int alarmNum);

    // Interrupts
    uint32_t irqStatus() const;
    void clearIrq(uint32_t mask);

    // Register access
    bool readRegister(uint32_t offset, uint32_t& value) const;
    bool writeRegister(uint32_t offset, uint32_t value);

    // Advance time (for simulation)
    void advanceTime(uint64_t deltaUs);

signals:
    void alarmFired(int alarmNum);
    void timeAdvanced(uint64_t newTimeUs);

private:
    uint64_t m_timeUs = 0;
    std::array<Alarm, NUM_ALARMS> m_alarms;
    uint32_t m_irqEnabled = 0;
    uint32_t m_irqFlags = 0;
    // TIMEHR latch: reading TIMELR latches the upper 32 bits into TIMEHR
    mutable uint32_t m_timehrLatched = 0;
    mutable uint32_t m_timelwLatch = 0; // for TIMEHW writes (TIMELW first)
    mutable uint32_t m_pause = 0;
    mutable uint32_t m_nmiMask = 0;
};

} // namespace picolab