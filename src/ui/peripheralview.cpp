#include "peripheralview.h"
#include "emulator.h"
#include "config.h"

#include <QHeaderView>
#include <QVBoxLayout>
#include <QFont>
#include <QBrush>
#include <QColor>

#include "peripherals/gpio.h"
#include "peripherals/uart.h"
#include "peripherals/spi.h"
#include "peripherals/i2c.h"
#include "peripherals/adc.h"
#include "peripherals/pwm.h"
#include "peripherals/timer.h"

namespace picolab {

namespace {

QString hexValue(uint32_t value) {
    return QString("0x%1").arg(value, 8, 16, QChar('0'));
}

QString gpioFunctionName(Gpio::Function func) {
    switch (func) {
        case Gpio::Function::GPIO_IN:    return "IN";
        case Gpio::Function::GPIO_OUT:   return "OUT";
        case Gpio::Function::JTAG:       return "JTAG";
        case Gpio::Function::SPI:        return "SPI";
        case Gpio::Function::UART:       return "UART";
        case Gpio::Function::I2C:        return "I2C";
        case Gpio::Function::PWM:        return "PWM";
        case Gpio::Function::SIO:        return "SIO";
        case Gpio::Function::PIO0:       return "PIO0";
        case Gpio::Function::PIO1:       return "PIO1";
        case Gpio::Function::CLOCK:      return "CLOCK";
        case Gpio::Function::USB:        return "USB";
        case Gpio::Function::NULL_FUNC:  return "NULL";
    }
    return "?";
}

} // namespace

PeripheralView::PeripheralView(QWidget* parent)
    : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(4);
    m_tree->setHeaderLabels({"Register", "Address", "Value", "Description"});
    m_tree->header()->setStretchLastSection(true);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tree->setRootIsDecorated(true);
    m_tree->setAlternatingRowColors(true);

    QFont font = Config::instance().editorSettings().fontFamily.isEmpty()
        ? QFont("Monospace", Config::instance().editorSettings().fontSize - 1)
        : QFont(Config::instance().editorSettings().fontFamily,
                Config::instance().editorSettings().fontSize - 1);
    font.setStyleHint(QFont::Monospace);
    m_tree->setFont(font);

    layout->addWidget(m_tree);

    m_liveTimer = new QTimer(this);
    m_liveTimer->setInterval(200);
    connect(m_liveTimer, &QTimer::timeout, this, &PeripheralView::onLiveUpdateTick);
}

PeripheralView::~PeripheralView() = default;

void PeripheralView::setEmulator(Emulator* emulator) {
    if (m_emulator == emulator) return;
    m_emulator = emulator;
    rebuild();
}

Emulator* PeripheralView::emulator() const {
    return m_emulator;
}

bool PeripheralView::liveUpdates() const {
    return m_liveUpdates;
}

void PeripheralView::setUpdateInterval(int ms) {
    m_liveTimer->setInterval(qMax(50, ms));
}

void PeripheralView::startLiveUpdates() {
    m_liveUpdates = true;
    if (!m_liveTimer->isActive()) {
        m_liveTimer->start();
    }
    refresh();
}

void PeripheralView::stopLiveUpdates() {
    m_liveUpdates = false;
    m_liveTimer->stop();
}

void PeripheralView::onLiveUpdateTick() {
    if (!m_emulator) return;
    refresh();
}

void PeripheralView::refresh() {
    for (RegisterRow& row : m_rows) {
        if (!row.item || !row.reader) continue;
        if (row.describer) {
            row.item->setText(3, row.describer());
        }
        uint32_t value = 0;
        if (row.reader(value)) {
            row.item->setText(2, hexValue(value));
            if (row.hasValue && row.lastValue != value) {
                row.item->setForeground(2, QBrush(QColor("#C87A3E"))); // copper: changed
            } else {
                row.item->setForeground(2, QBrush());
            }
            row.lastValue = value;
            row.hasValue = true;
        } else {
            row.item->setText(2, "-");
            row.hasValue = false;
        }
    }
    emit refreshed();
}

void PeripheralView::clearRows() {
    m_rows.clear();
    m_tree->clear();
}

QTreeWidgetItem* PeripheralView::addSection(const QString& title) {
    auto* item = new QTreeWidgetItem(m_tree);
    item->setText(0, title);
    QFont bold = item->font(0);
    bold.setBold(true);
    item->setFont(0, bold);
    return item;
}

void PeripheralView::addRegister(QTreeWidgetItem* section, const QString& name,
                                 std::function<bool(uint32_t&)> reader,
                                 const QString& description, const QString& address) {
    auto* item = new QTreeWidgetItem(section);
    item->setText(0, name);
    item->setText(1, address);
    item->setText(2, "-");
    item->setText(3, description);

    RegisterRow row;
    row.item = item;
    row.reader = std::move(reader);
    m_rows.append(row);
}

// ----------------------------------------------------------------------------
// Sections
// ----------------------------------------------------------------------------

void PeripheralView::addCpuSection() {
    QTreeWidgetItem* section = addSection("CPU Registers");

    struct CpuReg {
        const char* name;
        int index;
        const char* description;
    };

    static const CpuReg regs[] = {
        {"R0", 0, "General purpose"}, {"R1", 1, "General purpose"},
        {"R2", 2, "General purpose"}, {"R3", 3, "General purpose"},
        {"R4", 4, "General purpose"}, {"R5", 5, "General purpose"},
        {"R6", 6, "General purpose"}, {"R7", 7, "General purpose"},
        {"R8", 8, "General purpose"}, {"R9", 9, "General purpose"},
        {"R10", 10, "General purpose"}, {"R11", 11, "General purpose"},
        {"R12", 12, "General purpose"},
        {"SP", 13, "Stack pointer (R13)"},
        {"LR", 14, "Link register (R14)"},
        {"PC", 15, "Program counter (R15)"},
    };

    for (const CpuReg& reg : regs) {
        int index = reg.index;
        addRegister(section, reg.name,
                    [this, index](uint32_t& value) {
                        if (!m_emulator) return false;
                        value = m_emulator->registers().r[index];
                        return true;
                    },
                    reg.description);
    }

    addRegister(section, "xPSR",
                [this](uint32_t& value) {
                    if (!m_emulator) return false;
                    value = m_emulator->registers().xpsr;
                    return true;
                },
                "Program status register");
}

void PeripheralView::addGpioSection() {
    QTreeWidgetItem* section = addSection("GPIO (SIO)");

    // SIO register offsets (0xD0000000 base) - see Gpio::readRegister
    struct SioReg {
        const char* name;
        uint32_t offset;
        const char* description;
    };

    static const SioReg regs[] = {
        {"CPUID", 0x00, "Processor core ID"},
        {"GPIO_IN", 0x04, "Pin values (input)"},
        {"GPIO_OUT", 0x08, "Pin values (output)"},
        {"GPIO_OE", 0x18, "Output enable"},
    };

    for (const SioReg& reg : regs) {
        uint32_t offset = reg.offset;
        addRegister(section, reg.name,
                    [this, offset](uint32_t& value) {
                        if (!m_emulator || !m_emulator->gpio()) return false;
                        return m_emulator->gpio()->readRegister(offset, value);
                    },
                    reg.description,
                    hexValue(Gpio::SIO_BASE + offset));
    }

    // Individual pin states
    QTreeWidgetItem* pins = new QTreeWidgetItem(section);
    pins->setText(0, "Pins");
    pins->setText(3, "Function and level per GPIO pin");

    for (int pin = 0; pin < Gpio::NUM_PINS; ++pin) {
        int p = pin;
        RegisterRow row;
        row.item = new QTreeWidgetItem(pins);
        row.item->setText(0, QString("GPIO%1").arg(pin));
        row.item->setText(1, hexValue(Gpio::SIO_BASE + 0x04));
        row.reader = [this, p](uint32_t& value) {
            if (!m_emulator || !m_emulator->gpio()) return false;
            value = m_emulator->gpio()->read(p) ? 1u : 0u;
            return true;
        };
        row.describer = [this, p]() -> QString {
            if (!m_emulator || !m_emulator->gpio()) return QString();
            const Gpio::PinState& st = m_emulator->gpio()->pinState(p);
            QString dir = st.outputEnabled ? QString("output")
                        : st.inputEnabled ? QString("input")
                        : QString("high-Z");
            QString pull = st.pull == Gpio::Pull::UP ? QString("pull-up")
                         : st.pull == Gpio::Pull::DOWN ? QString("pull-down")
                         : QString("no pull");
            return QString("func %1, %2, %3").arg(gpioFunctionName(st.function), dir, pull);
        };
        m_rows.append(row);
    }
}

void PeripheralView::addUartSection(const QString& title, UartPeripheral* uart, uint32_t base) {
    QTreeWidgetItem* section = addSection(title);
    if (!uart) return;

    struct UartReg {
        const char* name;
        uint32_t offset;
        const char* description;
    };

    // Note: UARTDR is intentionally omitted - reading it pops the RX FIFO.
    static const UartReg regs[] = {
        {"RSR", UartPeripheral::UARTRSR, "Receive status / error clear"},
        {"FR", UartPeripheral::UARTFR, "Flags (TXFE, RXFE, BUSY)"},
        {"IBRD", UartPeripheral::UARTIBRD, "Integer baud divisor"},
        {"FBRD", UartPeripheral::UARTFBRD, "Fractional baud divisor"},
        {"LCR_H", UartPeripheral::UARTLCR_H, "Line control"},
        {"CR", UartPeripheral::UARTCR, "Control"},
        {"IMSC", UartPeripheral::UARTIMSC, "Interrupt mask"},
        {"RIS", UartPeripheral::UARTRIS, "Raw interrupt status"},
        {"MIS", UartPeripheral::UARTMIS, "Masked interrupt status"},
    };

    for (const UartReg& reg : regs) {
        uint32_t offset = reg.offset;
        addRegister(section, reg.name,
                    [uart, offset](uint32_t& value) {
                        return uart->readRegister(offset, value);
                    },
                    reg.description,
                    hexValue(base + offset));
    }
}

void PeripheralView::addSpiSection(const QString& title, Spi* spi, uint32_t base) {
    QTreeWidgetItem* section = addSection(title);
    if (!spi) return;

    struct SpiReg {
        const char* name;
        uint32_t offset;
        const char* description;
    };

    // Note: DR is intentionally omitted - reading it pops the RX FIFO.
    static const SpiReg regs[] = {
        {"CR0", Spi::SPI_CR0, "Control 0"},
        {"CR1", Spi::SPI_CR1, "Control 1"},
        {"SR", Spi::SPI_SR, "Status (FIFO levels)"},
        {"CPSR", Spi::SPI_CPSR, "Clock prescale"},
        {"IMSC", Spi::SPI_IMSC, "Interrupt mask"},
        {"RIS", Spi::SPI_RIS, "Raw interrupt status"},
        {"MIS", Spi::SPI_MIS, "Masked interrupt status"},
    };

    for (const SpiReg& reg : regs) {
        uint32_t offset = reg.offset;
        addRegister(section, reg.name,
                    [spi, offset](uint32_t& value) {
                        return spi->readRegister(offset, value);
                    },
                    reg.description,
                    hexValue(base + offset));
    }
}

void PeripheralView::addI2cSection(const QString& title, I2CPeripheral* i2c, uint32_t base) {
    QTreeWidgetItem* section = addSection(title);
    if (!i2c) return;

    struct I2cReg {
        const char* name;
        uint32_t offset;
        const char* description;
    };

    // Note: IC_DATA_CMD and the IC_CLR_* registers are intentionally omitted -
    // reading them has side effects (FIFO pop / interrupt clear).
    static const I2cReg regs[] = {
        {"CON", I2CPeripheral::IC_CON, "Control"},
        {"TAR", I2CPeripheral::IC_TAR, "Target address"},
        {"SAR", I2CPeripheral::IC_SAR, "Slave address"},
        {"RAW_INTR_STAT", I2CPeripheral::IC_RAW_INTR_STAT, "Raw interrupt status"},
        {"RX_TL", I2CPeripheral::IC_RX_TL, "RX FIFO threshold"},
        {"TX_TL", I2CPeripheral::IC_TX_TL, "TX FIFO threshold"},
        {"ENABLE", I2CPeripheral::IC_ENABLE, "Enable"},
        {"STATUS", I2CPeripheral::IC_STATUS, "Status (FIFO / activity)"},
        {"TXFLR", I2CPeripheral::IC_TXFLR, "TX FIFO level"},
        {"RXFLR", I2CPeripheral::IC_RXFLR, "RX FIFO level"},
        {"TX_ABRT_SOURCE", I2CPeripheral::IC_TX_ABRT_SOURCE, "TX abort source"},
    };

    for (const I2cReg& reg : regs) {
        uint32_t offset = reg.offset;
        addRegister(section, reg.name,
                    [i2c, offset](uint32_t& value) {
                        return i2c->readRegister(offset, value);
                    },
                    reg.description,
                    hexValue(base + offset));
    }
}

void PeripheralView::addAdcSection() {
    QTreeWidgetItem* section = addSection("ADC");
    if (!m_emulator || !m_emulator->adc()) return;
    Adc* adc = m_emulator->adc();

    struct AdcReg {
        const char* name;
        uint32_t offset;
        const char* description;
    };

    // Note: FIFO is intentionally omitted - reading it pops the FIFO.
    static const AdcReg regs[] = {
        {"CS", Adc::ADC_CS, "Control and status"},
        {"RESULT", Adc::ADC_RESULT, "Last conversion result"},
        {"FCS", Adc::ADC_FCS, "FIFO control and status"},
        {"DIV", Adc::ADC_DIV, "Clock divider"},
        {"INTR", Adc::ADC_INTR, "Raw interrupts"},
        {"INTS", Adc::ADC_INTS, "Interrupt status"},
    };

    for (const AdcReg& reg : regs) {
        uint32_t offset = reg.offset;
        addRegister(section, reg.name,
                    [adc, offset](uint32_t& value) {
                        return adc->readRegister(offset, value);
                    },
                    reg.description,
                    hexValue(Adc::ADC_BASE + offset));
    }
}

void PeripheralView::addPwmSection() {
    QTreeWidgetItem* section = addSection("PWM");
    if (!m_emulator || !m_emulator->pwm()) return;
    Pwm* pwm = m_emulator->pwm();

    struct PwmReg {
        const char* name;
        uint32_t offset;
        const char* description;
    };

    static const PwmReg regs[] = {
        {"CH0_CSR", Pwm::PWM_CH0_CSR, "Slice 0 control and status"},
        {"CH0_DIV", Pwm::PWM_CH0_DIV, "Slice 0 clock divider"},
        {"CH0_CTR", Pwm::PWM_CH0_CTR, "Slice 0 counter"},
        {"CH0_CC", Pwm::PWM_CH0_CC, "Slice 0 compare A/B"},
        {"CH0_TOP", Pwm::PWM_CH0_TOP, "Slice 0 wrap level"},
        {"EN", Pwm::PWM_EN, "Slice enable"},
    };

    for (const PwmReg& reg : regs) {
        uint32_t offset = reg.offset;
        addRegister(section, reg.name,
                    [pwm, offset](uint32_t& value) {
                        return pwm->readRegister(offset, value);
                    },
                    reg.description,
                    hexValue(Pwm::PWM_BASE + offset));
    }
}

void PeripheralView::addTimerSection() {
    QTreeWidgetItem* section = addSection("TIMER");
    if (!m_emulator || !m_emulator->timer()) return;
    Timer* timer = m_emulator->timer();

    struct TimerReg {
        const char* name;
        uint32_t offset;
        const char* description;
    };

    static const TimerReg regs[] = {
        {"TIMELR", Timer::REG_TIMELR, "Time lower (latched)"},
        {"TIMEHR", Timer::REG_TIMEHR, "Time upper (latched)"},
        {"ALARM0", Timer::REG_ALARM0, "Alarm 0"},
        {"ALARM1", Timer::REG_ALARM1, "Alarm 1"},
        {"ALARM2", Timer::REG_ALARM2, "Alarm 2"},
        {"ALARM3", Timer::REG_ALARM3, "Alarm 3"},
        {"ARMED", Timer::REG_ARMED, "Armed alarms"},
        {"TIMERAWL", Timer::REG_TIMERAWL, "Time lower (raw)"},
        {"TIMERAWH", Timer::REG_TIMERAWH, "Time upper (raw)"},
    };

    for (const TimerReg& reg : regs) {
        uint32_t offset = reg.offset;
        addRegister(section, reg.name,
                    [timer, offset](uint32_t& value) {
                        return timer->readRegister(offset, value);
                    },
                    reg.description,
                    hexValue(Timer::TIMER_BASE + offset));
    }
}

void PeripheralView::rebuild() {
    clearRows();
    if (!m_emulator) return;

    addCpuSection();
    addGpioSection();
    addUartSection("UART0", m_emulator->uart(), UartPeripheral::UART0_BASE);
    addSpiSection("SPI0", m_emulator->spi(), Spi::SPI0_BASE);
    addI2cSection("I2C0", m_emulator->i2c(), 0x40044000);
    addI2cSection("I2C1", m_emulator->i2c1(), 0x40048000);
    addAdcSection();
    addPwmSection();
    addTimerSection();

    m_tree->expandAll();
    refresh();
}

} // namespace picolab
