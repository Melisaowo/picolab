#include "peripheral_view.h"
#include "emulator.h"
#include <QHeaderView>
#include <QFont>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(debugLog)

namespace picolab {

PeripheralView::PeripheralView(QWidget* parent)
    : QWidget(parent) {
    setupUI();
    setupPeripherals();

    // Live update timer
    m_liveUpdateTimer = new QTimer(this);
    m_liveUpdateTimer->setInterval(500); // Update every 500ms
    connect(m_liveUpdateTimer, &QTimer::timeout, this, &PeripheralView::refresh);
}

void PeripheralView::setupUI() {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);

    // Toolbar
    auto* toolbar = new QHBoxLayout();
    toolbar->addWidget(new QLabel("Peripheral:"));
    m_peripheralCombo = new QComboBox();
    m_peripheralCombo->setMinimumWidth(200);
    connect(m_peripheralCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &PeripheralView::onPeripheralChanged);
    toolbar->addWidget(m_peripheralCombo);

    m_refreshBtn = new QPushButton("Refresh");
    connect(m_refreshBtn, &QPushButton::clicked, this, &PeripheralView::refresh);
    toolbar->addWidget(m_refreshBtn);

    m_liveUpdateBtn = new QPushButton("Live Update");
    m_liveUpdateBtn->setCheckable(true);
    m_liveUpdateBtn->setToolTip("Enable live updates while emulator is running");
    connect(m_liveUpdateBtn, &QPushButton::toggled, this, [this](bool checked) {
        if (checked) {
            startLiveUpdate();
        } else {
            stopLiveUpdate();
        }
    });
    toolbar->addWidget(m_liveUpdateBtn);

    toolbar->addStretch();
    layout->addLayout(toolbar);

    m_statusLabel = new QLabel("No emulator connected");
    m_statusLabel->setStyleSheet("color: gray; font-style: italic;");
    layout->addWidget(m_statusLabel);

    // Register tree
    m_tree = new QTreeWidget(this);
    m_tree->setHeaderLabels({"Register", "Offset", "Value", "Description"});
    m_tree->setAlternatingRowColors(true);
    m_tree->setRootIsDecorated(true);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_tree->setFont(QFont("Monospace"));

    layout->addWidget(m_tree);
}

void PeripheralView::setupPeripherals() {
    // Define RP2040 peripherals with their registers

    // SIO (Single-cycle I/O) at 0xD0000000
    {
        Peripheral p;
        p.name = "SIO";
        p.baseAddress = 0xD0000000;
        p.description = "Single-cycle I/O - GPIO control, CPU control, hardware divider";
        p.registers = {
            {"CPUID", 0x00, 0, "CPU ID register"},
            {"GPIO_IN", 0x04, 0, "GPIO input value"},
            {"GPIO_OUT", 0x10, 0, "GPIO output value"},
            {"GPIO_OUT_SET", 0x14, 0, "GPIO output set"},
            {"GPIO_OUT_CLR", 0x18, 0, "GPIO output clear"},
            {"GPIO_OUT_XOR", 0x1C, 0, "GPIO output XOR"},
            {"GPIO_OE", 0x20, 0, "GPIO output enable"},
            {"GPIO_OE_SET", 0x24, 0, "GPIO output enable set"},
            {"GPIO_OE_CLR", 0x28, 0, "GPIO output enable clear"},
            {"GPIO_OE_XOR", 0x2C, 0, "GPIO output enable XOR"},
            {"GPIO_HI_IN", 0x30, 0, "GPIO high input (QSPI)"},
            {"GPIO_HI_OUT", 0x34, 0, "GPIO high output"},
            {"GPIO_HI_OE", 0x38, 0, "GPIO high output enable"},
            {"FIFO_ST", 0x40, 0, "FIFO status"},
            {"FIFO_WR", 0x44, 0, "FIFO write"},
            {"FIFO_RD", 0x48, 0, "FIFO read"},
            {"SPINLOCK_ST", 0x50, 0, "Spinlock status"},
            {"DIV_UDIVIDEND", 0x60, 0, "Unsigned divide dividend"},
            {"DIV_UDIVISOR", 0x64, 0, "Unsigned divide divisor"},
            {"DIV_UDIVIDEND_HI", 0x68, 0, "Unsigned divide dividend high"},
            {"DIV_UDIVISOR_HI", 0x6C, 0, "Unsigned divide divisor high"},
            {"DIV_SDIVIDEND", 0x70, 0, "Signed divide dividend"},
            {"DIV_SDIVISOR", 0x74, 0, "Signed divide divisor"},
            {"DIV_QUOTIENT", 0x78, 0, "Divide quotient"},
            {"DIV_REMAINDER", 0x7C, 0, "Divide remainder"},
            {"INTR", 0x80, 0, "Interrupt status"},
            {"INTE", 0x84, 0, "Interrupt enable"},
            {"INTF", 0x88, 0, "Interrupt force"},
            {"INTS", 0x8C, 0, "Interrupt status after masking"},
        };
        m_peripherals[p.name] = p;
    }

    // IO_BANK0 at 0x40014000
    {
        Peripheral p;
        p.name = "IO_BANK0";
        p.baseAddress = 0x40014000;
        p.description = "I/O Bank 0 - Pin function selection";
        for (int i = 0; i < 30; ++i) {
            p.registers.push_back({
                QString("GPIO%1_CTRL").arg(i),
                0x00 + i * 8,
                0x1F, // Reset value: NULL function
                QString("GPIO %1 function select").arg(i)
            });
            p.registers.push_back({
                QString("GPIO%1_STATUS").arg(i),
                0x04 + i * 8,
                0,
                QString("GPIO %1 status").arg(i)
            });
        }
        p.registers.push_back({"INTR0", 0x120, 0, "Interrupt status 0"});
        p.registers.push_back({"INTR1", 0x124, 0, "Interrupt status 1"});
        p.registers.push_back({"INTE0", 0x128, 0, "Interrupt enable 0"});
        p.registers.push_back({"INTE1", 0x12C, 0, "Interrupt enable 1"});
        p.registers.push_back({"INTF0", 0x130, 0, "Interrupt force 0"});
        p.registers.push_back({"INTF1", 0x134, 0, "Interrupt force 1"});
        p.registers.push_back({"INTS0", 0x138, 0, "Interrupt status after masking 0"});
        p.registers.push_back({"INTS1", 0x13C, 0, "Interrupt status after masking 1"});
        m_peripherals[p.name] = p;
    }

    // PADS_BANK0 at 0x40028000
    {
        Peripheral p;
        p.name = "PADS_BANK0";
        p.baseAddress = 0x40028000;
        p.description = "Pad Bank 0 - Pad control (drive strength, pull-up/down, etc.)";
        for (int i = 0; i < 30; ++i) {
            p.registers.push_back({
                QString("GPIO%1").arg(i),
                0x04 + i * 4,
                0x60, // Reset: IE=1, DRIVE=1
                QString("GPIO %1 pad control").arg(i)
            });
        }
        p.registers.push_back({"VOLTAGE_SELECT", 0x7C, 0, "Voltage select"});
        m_peripherals[p.name] = p;
    }

    // I2C0 at 0x40044000
    {
        Peripheral p;
        p.name = "I2C0";
        p.baseAddress = 0x40044000;
        p.description = "I2C Controller 0";
        p.registers = {
            {"IC_CON", 0x00, 0, "Control register"},
            {"IC_TAR", 0x04, 0, "Target address register"},
            {"IC_SAR", 0x08, 0, "Slave address register"},
            {"IC_HS_MADDR", 0x0C, 0, "High speed master address"},
            {"IC_DATA_CMD", 0x10, 0, "Data buffer and command"},
            {"IC_SS_SCL_HCNT", 0x14, 0, "Standard speed SCL high count"},
            {"IC_SS_SCL_LCNT", 0x18, 0, "Standard speed SCL low count"},
            {"IC_FS_SCL_HCNT", 0x1C, 0, "Fast speed SCL high count"},
            {"IC_FS_SCL_LCNT", 0x20, 0, "Fast speed SCL low count"},
            {"IC_HS_SCL_HCNT", 0x24, 0, "High speed SCL high count"},
            {"IC_HS_SCL_LCNT", 0x28, 0, "High speed SCL low count"},
            {"IC_INTR_STAT", 0x2C, 0, "Interrupt status"},
            {"IC_INTR_MASK", 0x30, 0, "Interrupt mask"},
            {"IC_RAW_INTR_STAT", 0x34, 0, "Raw interrupt status"},
            {"IC_RX_TL", 0x38, 0, "Receive FIFO threshold"},
            {"IC_TX_TL", 0x3C, 0, "Transmit FIFO threshold"},
            {"IC_CLR_INTR", 0x40, 0, "Clear combined and individual interrupt"},
            {"IC_CLR_RX_UNDER", 0x44, 0, "Clear RX_UNDER interrupt"},
            {"IC_CLR_RX_OVER", 0x48, 0, "Clear RX_OVER interrupt"},
            {"IC_CLR_TX_OVER", 0x4C, 0, "Clear TX_OVER interrupt"},
            {"IC_CLR_RD_REQ", 0x50, 0, "Clear RD_REQ interrupt"},
            {"IC_CLR_TX_ABRT", 0x54, 0, "Clear TX_ABRT interrupt"},
            {"IC_CLR_RX_DONE", 0x58, 0, "Clear RX_DONE interrupt"},
            {"IC_CLR_ACTIVITY", 0x5C, 0, "Clear ACTIVITY interrupt"},
            {"IC_CLR_STOP_DET", 0x60, 0, "Clear STOP_DET interrupt"},
            {"IC_CLR_START_DET", 0x64, 0, "Clear START_DET interrupt"},
            {"IC_CLR_GEN_CALL", 0x68, 0, "Clear GEN_CALL interrupt"},
            {"IC_ENABLE", 0x6C, 0, "Enable controller"},
            {"IC_STATUS", 0x70, 0, "Status register"},
            {"IC_TXFLR", 0x74, 0, "Transmit FIFO level"},
            {"IC_RXFLR", 0x78, 0, "Receive FIFO level"},
            {"IC_SDA_HOLD", 0x7C, 0, "SDA hold time"},
            {"IC_TX_ABRT_SOURCE", 0x80, 0, "TX_ABRT source"},
            {"IC_SLV_DATA_NACK_ONLY", 0x84, 0, "Slave data NACK only"},
            {"IC_DMA_CR", 0x88, 0, "DMA control register"},
            {"IC_DMA_TDLR", 0x8C, 0, "DMA transmit data level"},
            {"IC_DMA_RDLR", 0x90, 0, "DMA receive data level"},
            {"IC_SDA_SETUP", 0x94, 0, "SDA setup time"},
            {"IC_ACK_GENERAL_CALL", 0x98, 0, "ACK general call"},
            {"IC_ENABLE_STATUS", 0x9C, 0, "Enable status"},
        };
        m_peripherals[p.name] = p;
    }

    // I2C1 at 0x40048000
    {
        Peripheral p;
        p.name = "I2C1";
        p.baseAddress = 0x40048000;
        p.description = "I2C Controller 1";
        // Same registers as I2C0
        p.registers = m_peripherals["I2C0"].registers;
        m_peripherals[p.name] = p;
    }

    // UART0 at 0x40034000
    {
        Peripheral p;
        p.name = "UART0";
        p.baseAddress = 0x40034000;
        p.description = "UART 0";
        p.registers = {
            {"UARTDR", 0x00, 0, "Data register"},
            {"UARTRSR", 0x04, 0, "Receive status register / Error clear"},
            {"UARTFR", 0x18, 0, "Flag register"},
            {"UARTILPR", 0x20, 0, "IrDA low-power counter"},
            {"UARTIBRD", 0x24, 0, "Integer baud rate divisor"},
            {"UARTFBRD", 0x28, 0, "Fractional baud rate divisor"},
            {"UARTLCR_H", 0x2C, 0, "Line control register"},
            {"UARTCR", 0x30, 0, "Control register"},
            {"UARTIFLS", 0x34, 0, "Interrupt FIFO level select"},
            {"UARTIMSC", 0x38, 0, "Interrupt mask set/clear"},
            {"UARTRIS", 0x3C, 0, "Raw interrupt status"},
            {"UARTMIS", 0x40, 0, "Masked interrupt status"},
            {"UARTICR", 0x44, 0, "Interrupt clear"},
            {"UARTDMACR", 0x48, 0, "DMA control"},
        };
        m_peripherals[p.name] = p;
    }

    // UART1 at 0x40038000
    {
        Peripheral p;
        p.name = "UART1";
        p.baseAddress = 0x40038000;
        p.description = "UART 1";
        p.registers = m_peripherals["UART0"].registers;
        m_peripherals[p.name] = p;
    }

    // TIMER at 0x40054000
    {
        Peripheral p;
        p.name = "TIMER";
        p.baseAddress = 0x40054000;
        p.description = "System Timer";
        p.registers = {
            {"TIMER_CS", 0x00, 0, "Control/status"},
            {"TIMER_TAL", 0x04, 0, "Timer alarm low"},
            {"TIMER_TAH", 0x08, 0, "Timer alarm high"},
            {"TIMER_T0L", 0x0C, 0, "Timer 0 low"},
            {"TIMER_T0H", 0x10, 0, "Timer 0 high"},
            {"TIMER_T1L", 0x14, 0, "Timer 1 low"},
            {"TIMER_T1H", 0x18, 0, "Timer 1 high"},
            {"TIMER_T2L", 0x1C, 0, "Timer 2 low"},
            {"TIMER_T2H", 0x20, 0, "Timer 2 high"},
            {"TIMER_T3L", 0x24, 0, "Timer 3 low"},
            {"TIMER_T3H", 0x28, 0, "Timer 3 high"},
            {"TIMER_AWL", 0x24, 0, "Timer alarm low (alias)"},
            {"TIMER_AWH", 0x28, 0, "Timer alarm high (alias)"},
        };
        m_peripherals[p.name] = p;
    }

    // Clocks at 0x40008000
    {
        Peripheral p;
        p.name = "CLOCKS";
        p.baseAddress = 0x40008000;
        p.description = "Clock control";
        p.registers = {
            {"CLK_GPOUT0_CTRL", 0x00, 0, "GPOut0 clock control"},
            {"CLK_GPOUT0_DIV", 0x04, 0, "GPOut0 clock divider"},
            {"CLK_GPOUT1_CTRL", 0x08, 0, "GPOut1 clock control"},
            {"CLK_GPOUT1_DIV", 0x0C, 0, "GPOut1 clock divider"},
            {"CLK_GPOUT2_CTRL", 0x10, 0, "GPOut2 clock control"},
            {"CLK_GPOUT2_DIV", 0x14, 0, "GPOut2 clock divider"},
            {"CLK_GPOUT3_CTRL", 0x18, 0, "GPOut3 clock control"},
            {"CLK_GPOUT3_DIV", 0x1C, 0, "GPOut3 clock divider"},
            {"CLK_REF_CTRL", 0x20, 0, "Reference clock control"},
            {"CLK_REF_DIV", 0x24, 0, "Reference clock divider"},
            {"CLK_REF_SELECTED", 0x28, 0, "Reference clock selected"},
            {"CLK_SYS_CTRL", 0x2C, 0, "System clock control"},
            {"CLK_SYS_DIV", 0x30, 0, "System clock divider"},
            {"CLK_SYS_SELECTED", 0x34, 0, "System clock selected"},
            {"CLK_PERI_CTRL", 0x38, 0, "Peripheral clock control"},
            {"CLK_PERI_DIV", 0x3C, 0, "Peripheral clock divider"},
            {"CLK_PERI_SELECTED", 0x40, 0, "Peripheral clock selected"},
            {"CLK_USB_CTRL", 0x44, 0, "USB clock control"},
            {"CLK_USB_DIV", 0x48, 0, "USB clock divider"},
            {"CLK_USB_SELECTED", 0x4C, 0, "USB clock selected"},
            {"CLK_ADC_CTRL", 0x50, 0, "ADC clock control"},
            {"CLK_ADC_DIV", 0x54, 0, "ADC clock divider"},
            {"CLK_ADC_SELECTED", 0x58, 0, "ADC clock selected"},
            {"CLK_RTC_CTRL", 0x5C, 0, "RTC clock control"},
            {"CLK_RTC_DIV", 0x60, 0, "RTC clock divider"},
            {"CLK_RTC_SELECTED", 0x64, 0, "RTC clock selected"},
            {"FC0_SRC", 0x68, 0, "Frequency counter 0 source"},
            {"FC0_REF_KHZ", 0x6C, 0, "Frequency counter 0 ref KHz"},
            {"FC0_INTERVAL", 0x70, 0, "Frequency counter 0 interval"},
            {"FC0_MIN_KHZ", 0x74, 0, "Frequency counter 0 min KHz"},
            {"FC0_MAX_KHZ", 0x78, 0, "Frequency counter 0 max KHz"},
            {"FC0_STATUS", 0x7C, 0, "Frequency counter 0 status"},
        };
        m_peripherals[p.name] = p;
    }

    // Resets at 0x4000C000
    {
        Peripheral p;
        p.name = "RESETS";
        p.baseAddress = 0x4000C000;
        p.description = "Reset controller";
        p.registers = {
            {"RESET", 0x00, 0, "Reset control"},
            {"WDSEL", 0x04, 0, "Watchdog select"},
            {"RESET_DONE", 0x08, 0, "Reset done status"},
        };
        m_peripherals[p.name] = p;
    }

    // PLL_SYS at 0x4000E000
    {
        Peripheral p;
        p.name = "PLL_SYS";
        p.baseAddress = 0x4000E000;
        p.description = "System PLL";
        p.registers = {
            {"PLL_CTRL", 0x00, 0x80000000, "PLL control (ENABLE=1)"},
            {"PLL_PWR", 0x04, 0, "PLL power control"},
            {"PLL_FBDIV_INT", 0x08, 0x28, "Feedback divider"},
            {"PLL_PRIM", 0x0C, 0x07, "Primary post dividers"},
            {"PLL_CS", 0x10, 0x01, "PLL status (LOCK=1)"},
        };
        m_peripherals[p.name] = p;
    }

    // PLL_USB at 0x4000F000
    {
        Peripheral p;
        p.name = "PLL_USB";
        p.baseAddress = 0x4000F000;
        p.description = "USB PLL";
        p.registers = m_peripherals["PLL_SYS"].registers;
        m_peripherals[p.name] = p;
    }

    // Populate combo box
    for (const auto& [name, periph] : m_peripherals) {
        m_peripheralCombo->addItem(name);
    }
}

void PeripheralView::setEmulator(Emulator* emulator) {
    // Disconnect from previous emulator
    if (m_emulator) {
        disconnect(m_emulator, nullptr, this, nullptr);
        stopLiveUpdate();
    }

    m_emulator = emulator;
    if (m_emulator) {
        m_statusLabel->setText("Connected");
        m_statusLabel->setStyleSheet("color: green;");
        connect(m_emulator, &Emulator::executionStopped, this, &PeripheralView::refresh);
        connect(m_emulator, &Emulator::breakpointHit, this, &PeripheralView::refresh);
        connect(m_emulator, &Emulator::stepComplete, this, &PeripheralView::refresh);
        connect(m_emulator, &Emulator::watchpointHit, this, &PeripheralView::refresh);
        connect(m_emulator, &Emulator::stateChanged, this, &PeripheralView::onEmulatorStateChanged);
        refresh();
    } else {
        m_statusLabel->setText("No emulator connected");
        m_statusLabel->setStyleSheet("color: gray; font-style: italic;");
    }
}

void PeripheralView::onEmulatorStateChanged(Emulator::State state) {
    // Auto-stop live update when emulator stops
    if (state != Emulator::State::Running) {
        stopLiveUpdate();
        if (m_liveUpdateBtn->isChecked()) {
            m_liveUpdateBtn->setChecked(false);
        }
    }
}

void PeripheralView::refresh() {
    if (!m_emulator) return;

    QString currentPeripheral = m_peripheralCombo->currentText();
    if (currentPeripheral.isEmpty()) return;

    updatePeripheral(currentPeripheral);
}

void PeripheralView::onPeripheralChanged(int index) {
    Q_UNUSED(index);
    refresh();
}

void PeripheralView::updatePeripheral(const QString& name) {
    auto it = m_peripherals.find(name);
    if (it == m_peripherals.end()) return;

    Peripheral& periph = it->second;
    m_tree->clear();

    auto* root = new QTreeWidgetItem(m_tree);
    root->setText(0, name);
    root->setText(1, QString("0x%1").arg(periph.baseAddress, 8, 16, QChar('0')).toUpper());
    root->setText(3, periph.description);
    root->setExpanded(true);
    m_tree->addTopLevelItem(root);

    for (const auto& reg : periph.registers) {
        uint32_t addr = periph.baseAddress + reg.offset;
        uint32_t value = 0;
        m_emulator->readMemory(addr, reinterpret_cast<uint8_t*>(&value), 4);

        // Update stored value
        const_cast<PeripheralRegister&>(reg).value = value;

        addRegisterItem(root, reg);
    }

    m_statusLabel->setText(QString("%1 - %2 registers").arg(name).arg(periph.registers.size()));
    m_statusLabel->setStyleSheet("color: green;");
}

void PeripheralView::addRegisterItem(QTreeWidgetItem* parent, const PeripheralRegister& reg) {
    auto* item = new QTreeWidgetItem(parent);
    item->setText(0, reg.name);
    item->setText(1, QString("0x%1").arg(reg.offset, 4, 16, QChar('0')).toUpper());
    item->setText(2, formatValue(reg.value));
    item->setText(3, reg.description);
    item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
    item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
}

QString PeripheralView::formatValue(uint32_t value) {
    return QString("0x%1 (%2)").arg(value, 8, 16, QChar('0')).toUpper().arg(value);
}

void PeripheralView::startLiveUpdate() {
    if (!m_emulator) return;
    if (m_emulator->state() == Emulator::State::Running) {
        m_liveUpdateTimer->start();
        m_statusLabel->setText(m_statusLabel->text() + " (Live)");
    }
}

void PeripheralView::stopLiveUpdate() {
    m_liveUpdateTimer->stop();
    // Remove "(Live)" from status if present
    QString status = m_statusLabel->text();
    if (status.endsWith(" (Live)")) {
        status.chop(7);
        m_statusLabel->setText(status);
    }
}

} // namespace picolab