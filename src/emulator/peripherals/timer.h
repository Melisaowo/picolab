#pragma once

#include <QObject>
#include <cstdint>
#include <chrono>

namespace picolab {

class Timer : public QObject {
    Q_OBJECT

public:
    static constexpr uint32_t TIMER_BASE = 0x40054000;
    static constexpr uint32_t TIMER_SIZE = 0x44;  // 68 bytes - matches RP2040 timer_hw_t struct size
    static constexpr int NUM_ALARMS = 4;

    // Register offsets
    static constexpr uint32_t REG_TIMELR = 0x00;  // Lower 32 bits of time
    static constexpr uint32_t REG_TIMEHR = 0x04;  // Upper 32 bits of time
    static constexpr uint32_t REG_ALARM0 = 0x0C;  // Alarm 0
    static constexpr uint32_t REG_ALARM1 = 0x10;  // Alarm 1
    static constexpr uint32_t REG_ALARM2 = 0x14;  // Alarm 2
    static constexpr uint32_t REG_ALARM3 = 0x18;  // Alarm 3
    static constexpr uint32_t REG_ARMED  = 0x1C;  // Armed alarms
    static constexpr uint32_t REG_TIMERAWH = 0x20; // Time upper (hw)
    static constexpr uint32_t REG_TIMERAWL = 0x24; // Time lower (hw)
    static constexpr uint32_t REG_DBGPAUSE = 0x28; // Debug pause
    static constexpr uint32_t REG_INTE = 0x30;     // Interrupt enable
    static constexpr uint32_t REG_INTF = 0x34;     // Interrupt force
    static constexpr uint32_t REG_INTS = 0x38;     // Interrupt status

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
};

} // namespace picolab