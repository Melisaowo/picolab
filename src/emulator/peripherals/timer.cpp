#include "timer.h"
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

Timer::Timer(QObject* parent)
    : QObject(parent) {
}

Timer::~Timer() = default;

void Timer::reset() {
    m_timeUs = 0;
    for (auto& alarm : m_alarms) {
        alarm = Alarm{};
    }
    m_irqEnabled = 0;
    m_irqFlags = 0;
}

uint64_t Timer::timeUs() const {
    return m_timeUs;
}

uint64_t Timer::timeUs64() const {
    return m_timeUs;
}

uint32_t Timer::timeUs32() const {
    return static_cast<uint32_t>(m_timeUs);
}

uint32_t Timer::timerawh() const {
    return static_cast<uint32_t>(m_timeUs >> 32);
}

uint32_t Timer::timerawl() const {
    return static_cast<uint32_t>(m_timeUs & 0xFFFFFFFF);
}

void Timer::setAlarm(int alarmNum, uint64_t targetTime) {
    if (alarmNum < 0 || alarmNum >= NUM_ALARMS) return;
    m_alarms[alarmNum].targetTime = targetTime;
    m_alarms[alarmNum].enabled = true;
    m_alarms[alarmNum].firing = false;
}

void Timer::enableAlarm(int alarmNum, bool enabled) {
    if (alarmNum < 0 || alarmNum >= NUM_ALARMS) return;
    m_alarms[alarmNum].enabled = enabled;
    if (enabled) {
        m_irqEnabled |= (1u << alarmNum);
    } else {
        m_irqEnabled &= ~(1u << alarmNum);
        m_alarms[alarmNum].firing = false;
    }
}

void Timer::disableAlarm(int alarmNum) {
    enableAlarm(alarmNum, false);
}

Timer::Alarm& Timer::alarm(int alarmNum) {
    static Alarm invalid;
    if (alarmNum < 0 || alarmNum >= NUM_ALARMS) return invalid;
    return m_alarms[alarmNum];
}

uint32_t Timer::irqStatus() const {
    return m_irqFlags;
}

void Timer::clearIrq(uint32_t mask) {
    m_irqFlags &= ~mask;
    for (int i = 0; i < NUM_ALARMS; ++i) {
        if (mask & (1u << i)) {
            m_alarms[i].firing = false;
        }
    }
}

bool Timer::readRegister(uint32_t offset, uint32_t& value) const {
    switch (offset) {
        case REG_TIMEHW:
        case REG_TIMELW:
            value = 0; // write-only
            return true;
        case REG_TIMELR:
            // Reading TIMELR latches TIMEHR ("always read timelr before timehr")
            m_timehrLatched = static_cast<uint32_t>((m_timeUs >> 32) & 0xFFFFFFFF);
            value = static_cast<uint32_t>(m_timeUs & 0xFFFFFFFF);
            return true;
        case REG_TIMEHR:
            value = m_timehrLatched;
            return true;
        case REG_ALARM0:
        case REG_ALARM1:
        case REG_ALARM2:
        case REG_ALARM3: {
            int alarmNum = (offset - REG_ALARM0) / 4;
            value = static_cast<uint32_t>(m_alarms[alarmNum].targetTime & 0xFFFFFFFF);
            return true;
        }
        case REG_ARMED: {
            uint32_t armed = 0;
            for (int i = 0; i < NUM_ALARMS; ++i) {
                if (m_alarms[i].enabled) {
                    armed |= (1u << i);
                }
            }
            value = armed;
            return true;
        }
        case REG_TIMERAWH:
            value = timerawh();
            return true;
        case REG_TIMERAWL:
            value = timerawl();
            return true;
        case REG_DBGPAUSE:
        case REG_PAUSE:
        case REG_NMI_MASK:
            value = 0;
            return true;
        case REG_INTE:
            value = m_irqEnabled;
            return true;
        case REG_INTF:
            value = 0;
            return true;
        case REG_INTS:
            value = m_irqFlags & m_irqEnabled;
            return true;
        default:
            return false;
    }
}

bool Timer::writeRegister(uint32_t offset, uint32_t value) {
    switch (offset) {
        case REG_TIMEHW:
            // "to change time write to timelw before timehw"
            m_timeUs = (static_cast<uint64_t>(value) << 32) | m_timelwLatch;
            return true;
        case REG_TIMELW:
            m_timelwLatch = value;
            return true;
        case REG_TIMEHR:
        case REG_TIMELR:
            // Timer is read-only from hardware perspective
            return false;
        case REG_ALARM0:
        case REG_ALARM1:
        case REG_ALARM2:
        case REG_ALARM3: {
            int alarmNum = (offset - REG_ALARM0) / 4;
            m_alarms[alarmNum].targetTime = (m_alarms[alarmNum].targetTime & 0xFFFFFFFF00000000ULL) | value;
            m_alarms[alarmNum].enabled = true;
            m_alarms[alarmNum].firing = false;
            return true;
        }
        case REG_ARMED:
            // Write 1 to disarm an alarm (and clears its interrupt)
            for (int i = 0; i < NUM_ALARMS; ++i) {
                if (value & (1u << i)) {
                    m_alarms[i].enabled = false;
                    m_alarms[i].firing = false;
                    m_irqFlags &= ~(1u << i);
                }
            }
            return true;
        case REG_TIMERAWH:
        case REG_TIMERAWL:
            // Read-only
            return false;
        case REG_DBGPAUSE:
        case REG_PAUSE:
        case REG_NMI_MASK:
            // Plain storage
            return true;
        case REG_INTE:
            m_irqEnabled = value & 0xF;  // Only 4 alarms
            return true;
        case REG_INTF:
            // Force interrupts
            m_irqFlags |= (value & 0xF);
            return true;
        case REG_INTS:
            // INTS is read-only (clear via ARMED)
            return false;
        default:
            return false;
    }
}

void Timer::advanceTime(uint64_t deltaUs) {
    m_timeUs += deltaUs;

    // Check alarms
    for (int i = 0; i < NUM_ALARMS; ++i) {
        if (m_alarms[i].enabled && !m_alarms[i].firing && m_timeUs >= m_alarms[i].targetTime) {
            m_alarms[i].firing = true;
            m_irqFlags |= (1u << i);
            if (m_irqEnabled & (1u << i)) {
                emit alarmFired(i);
            }
        }
    }

    emit timeAdvanced(m_timeUs);
}

} // namespace picolab