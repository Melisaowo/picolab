#include "serialmonitor.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QFileDialog>
#include <QTextStream>
#include <QDateTime>
#include <QScrollBar>
#include <QClipboard>
#include <QApplication>
#include <QMessageBox>
#include <QDir>
#include <QCheckBox>

#if defined(HAVE_QT_SERIALPORT)
#include <QSerialPort>
#include <QSerialPortInfo>
#endif

namespace picolab {

SerialMonitor::SerialMonitor(QWidget* parent)
    : QWidget(parent) {
    setupUi();
    setupSerialPort();
    setupConnections();
    refreshPortList();

    // Start auto-detection timer
    m_autoDetectTimer = new QTimer(this);
    m_autoDetectTimer->setInterval(2000); // Check every 2 seconds
    connect(m_autoDetectTimer, &QTimer::timeout, this, &SerialMonitor::onAutoDetectTimer);
    m_autoDetectTimer->start();
}

SerialMonitor::~SerialMonitor() {
    disconnect();
    if (m_autoDetectTimer) {
        m_autoDetectTimer->stop();
    }
}

void SerialMonitor::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(4);

    // Toolbar
    m_toolbar = new QWidget();
    auto* toolbarLayout = new QHBoxLayout(m_toolbar);
    toolbarLayout->setContentsMargins(4, 4, 4, 4);
    toolbarLayout->setSpacing(4);

    // Port selector
    toolbarLayout->addWidget(new QLabel("Port:"));
    m_portCombo = new QComboBox();
    m_portCombo->setMinimumWidth(180);
    m_portCombo->setEditable(true);
    toolbarLayout->addWidget(m_portCombo);

    // Baud rate selector
    toolbarLayout->addWidget(new QLabel("Baud:"));
    m_baudRateCombo = new QComboBox();
    m_baudRateCombo->setEditable(true);
    m_baudRateCombo->addItems({"9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600"});
    m_baudRateCombo->setCurrentText("115200");
    m_baudRateCombo->setMinimumWidth(100);
    toolbarLayout->addWidget(m_baudRateCombo);

    // Connect/Disconnect buttons
    m_connectBtn = new QPushButton("Connect");
    m_connectBtn->setToolTip("Connect to selected port");
    toolbarLayout->addWidget(m_connectBtn);

    m_disconnectBtn = new QPushButton("Disconnect");
    m_disconnectBtn->setToolTip("Disconnect from current port");
    m_disconnectBtn->setEnabled(false);
    toolbarLayout->addWidget(m_disconnectBtn);

    toolbarLayout->addStretch();

    // Line ending
    toolbarLayout->addWidget(new QLabel("Line Ending:"));
    m_lineEndingCombo = new QComboBox();
    m_lineEndingCombo->addItems({"LF (\\n)", "CR (\\r)", "CRLF (\\r\\n)", "None"});
    m_lineEndingCombo->setCurrentIndex(0); // LF
    m_lineEndingCombo->setMinimumWidth(120);
    toolbarLayout->addWidget(m_lineEndingCombo);

    // Local echo
    m_localEchoCb = new QCheckBox("Local Echo");
    m_localEchoCb->setChecked(true);
    m_localEchoCb->setToolTip("Echo sent characters locally");
    toolbarLayout->addWidget(m_localEchoCb);

    // Show timestamps
    m_showTimestampsCb = new QCheckBox("Timestamps");
    m_showTimestampsCb->setChecked(true);
    m_showTimestampsCb->setToolTip("Show timestamps for received/sent data");
    toolbarLayout->addWidget(m_showTimestampsCb);

    // Buffer controls
    m_clearBtn = new QPushButton("Clear");
    m_clearBtn->setToolTip("Clear output buffer (Ctrl+L)");
    toolbarLayout->addWidget(m_clearBtn);

    m_copyBtn = new QPushButton("Copy");
    m_copyBtn->setToolTip("Copy selection to clipboard (Ctrl+C)");
    toolbarLayout->addWidget(m_copyBtn);

    m_saveBtn = new QPushButton("Save Log");
    m_saveBtn->setToolTip("Save output to file");
    toolbarLayout->addWidget(m_saveBtn);

    mainLayout->addWidget(m_toolbar);

    // Output area
    m_outputText = new QTextEdit();
    m_outputText->setReadOnly(true);
    m_outputText->setFontFamily("Monospace");
    m_outputText->setFontPointSize(10);
    m_outputText->setLineWrapMode(QTextEdit::NoWrap);
    m_outputText->setContextMenuPolicy(Qt::CustomContextMenu);
    mainLayout->addWidget(m_outputText, 1);

    // Input area
    auto* inputLayout = new QHBoxLayout();
    inputLayout->setSpacing(4);
    m_inputLine = new QLineEdit();
    m_inputLine->setPlaceholderText("Type command and press Enter to send...");
    m_inputLine->setEnabled(false);
    inputLayout->addWidget(m_inputLine, 1);

    m_sendBtn = new QPushButton("Send");
    m_sendBtn->setEnabled(false);
    m_sendBtn->setDefault(true);
    inputLayout->addWidget(m_sendBtn);

    mainLayout->addLayout(inputLayout);

    // Context menu for output
    m_contextMenu = new QMenu(this);
    m_clearAction = m_contextMenu->addAction("Clear", this, &SerialMonitor::onClearBuffer);
    m_copyAction = m_contextMenu->addAction("Copy", this, &SerialMonitor::onCopySelection);
    m_copyAction->setShortcut(QKeySequence::Copy);
    m_saveAction = m_contextMenu->addAction("Save Log...", this, &SerialMonitor::onSaveLog);
    m_contextMenu->addSeparator();
    m_selectAllAction = m_contextMenu->addAction("Select All", m_outputText, &QTextEdit::selectAll);
    m_selectAllAction->setShortcut(QKeySequence::SelectAll);
}

void SerialMonitor::setupSerialPort() {
#if defined(HAVE_QT_SERIALPORT)
    m_serialPort = new QSerialPort(this);
    m_serialPort->setBaudRate(QSerialPort::Baud115200);
    m_serialPort->setDataBits(QSerialPort::Data8);
    m_serialPort->setParity(QSerialPort::NoParity);
    m_serialPort->setStopBits(QSerialPort::OneStop);
    m_serialPort->setFlowControl(QSerialPort::NoFlowControl);
#else
    // Stub - serial port not available
    m_serialPort = nullptr;
#endif
}

void SerialMonitor::setupConnections() {
    // Port/baud selection
    connect(m_portCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SerialMonitor::onPortChanged);
    connect(m_baudRateCombo, QOverload<const QString&>::of(&QComboBox::currentTextChanged),
            this, &SerialMonitor::onBaudRateChanged);

    // Connect/Disconnect
    connect(m_connectBtn, &QPushButton::clicked, this, &SerialMonitor::onConnectClicked);
    connect(m_disconnectBtn, &QPushButton::clicked, this, &SerialMonitor::onDisconnectClicked);

    // Send
    connect(m_sendBtn, &QPushButton::clicked, this, &SerialMonitor::onSendClicked);
    connect(m_inputLine, &QLineEdit::returnPressed, this, &SerialMonitor::onSendLineEditReturnPressed);

#if defined(HAVE_QT_SERIALPORT)
    // Serial port
    connect(m_serialPort, &QSerialPort::readyRead, this, &SerialMonitor::onReadyRead);
    connect(m_serialPort, QOverload<QSerialPort::SerialPortError>::of(&QSerialPort::errorOccurred),
            this, &SerialMonitor::onSerialError);
#endif

    // Buffer controls
    connect(m_clearBtn, &QPushButton::clicked, this, &SerialMonitor::onClearBuffer);
    connect(m_copyBtn, &QPushButton::clicked, this, &SerialMonitor::onCopySelection);
    connect(m_saveBtn, &QPushButton::clicked, this, &SerialMonitor::onSaveLog);

    // Settings
    connect(m_showTimestampsCb, &QCheckBox::toggled, this, &SerialMonitor::onShowTimestampsToggled);
    connect(m_lineEndingCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SerialMonitor::onLineEndingChanged);
    connect(m_localEchoCb, &QCheckBox::toggled, this, &SerialMonitor::onLocalEchoToggled);

    // Context menu
    connect(m_outputText, &QWidget::customContextMenuRequested,
            this, &SerialMonitor::onContextMenu);
}

void SerialMonitor::refreshPortList() {
    QString currentPort = m_portCombo->currentText();
    m_portCombo->clear();

    QStringList ports = availablePorts();
    m_portCombo->addItems(ports);

    // Try to restore previous selection
    int idx = m_portCombo->findText(currentPort);
    if (idx >= 0) {
        m_portCombo->setCurrentIndex(idx);
    } else if (!ports.isEmpty()) {
        // Auto-select Pico port if available
        QString picoPort = autoDetectPicoPort();
        if (!picoPort.isEmpty()) {
            m_portCombo->setCurrentText(picoPort);
        }
    }
}

void SerialMonitor::onConnectClicked() {
#if defined(HAVE_QT_SERIALPORT)
    QString portName = m_portCombo->currentText().trimmed();
    if (portName.isEmpty()) {
        QMessageBox::warning(this, "No Port Selected", "Please select a serial port.");
        return;
    }

    bool ok = false;
    qint32 baudRate = m_baudRateCombo->currentText().toInt(&ok);
    if (!ok || baudRate <= 0) {
        baudRate = 115200;
    }

    connectToPort(portName, baudRate);
#else
    QMessageBox::warning(this, "Serial Port Unavailable", "Qt SerialPort module is not available. Cannot connect to serial ports.");
#endif
}

void SerialMonitor::onDisconnectClicked() {
    disconnect();
}

void SerialMonitor::connectToPort(const QString& portName, qint32 baudRate) {
#if defined(HAVE_QT_SERIALPORT)
    if (m_serialPort->isOpen()) {
        disconnect();
    }

    m_serialPort->setPortName(portName);
    m_serialPort->setBaudRate(baudRate);

    if (!m_serialPort->open(QIODevice::ReadWrite)) {
        QString error = m_serialPort->errorString();
        QMessageBox::critical(this, "Connection Failed",
            QString("Failed to open port %1:\n%2").arg(portName).arg(error));
        emit errorOccurred(error);
        return;
    }

    m_currentPort = portName;
    m_currentBaudRate = baudRate;

    m_connectBtn->setEnabled(false);
    m_disconnectBtn->setEnabled(true);
    m_portCombo->setEnabled(false);
    m_baudRateCombo->setEnabled(false);
    m_inputLine->setEnabled(true);
    m_sendBtn->setEnabled(true);
    m_inputLine->setFocus();

    appendToOutput(QString("[Connected to %1 at %2 baud]").arg(portName).arg(baudRate), false);
    emit connected(portName, baudRate);

    // Stop auto-detection while connected
    m_autoDetectTimer->stop();
#else
    Q_UNUSED(portName);
    Q_UNUSED(baudRate);
    QMessageBox::warning(this, "Serial Port Unavailable", "Qt SerialPort module is not available. Cannot connect to serial ports.");
#endif
}

void SerialMonitor::disconnect() {
#if defined(HAVE_QT_SERIALPORT)
    if (!m_serialPort->isOpen()) return;

    QString portName = m_currentPort;
    m_serialPort->close();
    m_currentPort.clear();
    m_currentBaudRate = 0;

    m_connectBtn->setEnabled(true);
    m_disconnectBtn->setEnabled(false);
    m_portCombo->setEnabled(true);
    m_baudRateCombo->setEnabled(true);
    m_inputLine->setEnabled(false);
    m_sendBtn->setEnabled(false);

    appendToOutput(QString("[Disconnected from %1]").arg(portName), false);
    emit disconnected();

    // Restart auto-detection
    m_autoDetectTimer->start();
#else
    // Stub
    m_connectBtn->setEnabled(true);
    m_disconnectBtn->setEnabled(false);
    m_portCombo->setEnabled(true);
    m_baudRateCombo->setEnabled(true);
    m_inputLine->setEnabled(false);
    m_sendBtn->setEnabled(false);
    m_autoDetectTimer->start();
#endif
}

void SerialMonitor::onPortChanged(int index) {
    Q_UNUSED(index);
    // Port changed in combo box - user will click Connect
}

void SerialMonitor::onBaudRateChanged(const QString& text) {
    Q_UNUSED(text);
    // Baud rate changed - will apply on next connect
}

void SerialMonitor::onSendClicked() {
#if defined(HAVE_QT_SERIALPORT)
    QString text = m_inputLine->text();
    if (text.isEmpty()) return;

    QByteArray data = text.toUtf8();
    data = applyLineEnding(data);

    qint64 written = m_serialPort->write(data);
    if (written > 0) {
        m_serialPort->flush();
        if (m_localEcho) {
            appendToOutput(QString::fromUtf8(data), true);
        }
        emit dataSent(data);
    }

    m_inputLine->clear();
#else
    QMessageBox::warning(this, "Serial Port Unavailable", "Qt SerialPort module is not available. Cannot send data.");
#endif
}

void SerialMonitor::onSendLineEditReturnPressed() {
    onSendClicked();
}

void SerialMonitor::onReadyRead() {
#if defined(HAVE_QT_SERIALPORT)
    QByteArray data = m_serialPort->readAll();
    if (!data.isEmpty()) {
        QString text = QString::fromUtf8(data);
        appendToOutput(text, false);
        emit dataReceived(data);
    }
#else
    // Stub
#endif
}

#if defined(HAVE_QT_SERIALPORT)
void SerialMonitor::onSerialError(QSerialPort::SerialPortError error) {
    if (error == QSerialPort::ResourceError) {
        // Device was unplugged
        QString errorStr = m_serialPort->errorString();
        appendToOutput(QString("[Serial error: %1]").arg(errorStr), false);
        emit errorOccurred(errorStr);
        disconnect();
    }
}
#else
void SerialMonitor::onSerialError(int) {
    // Stub - not available
}
#endif

void SerialMonitor::onAutoDetectTimer() {
#if defined(HAVE_QT_SERIALPORT)
    QStringList ports = availablePorts();
    QString picoPort = autoDetectPicoPort();

    // If we're not connected and a Pico port is detected, auto-connect
    if (!m_serialPort->isOpen() && !picoPort.isEmpty()) {
        // Check if this is a new port (not the one we just disconnected from)
        if (picoPort != m_lastDetectedPort) {
            m_lastDetectedPort = picoPort;
            // Update port list
            refreshPortList();
            // Auto-connect
            connectToPort(picoPort, 115200);
        }
    } else if (!picoPort.isEmpty()) {
        m_lastDetectedPort = picoPort;
    }

    // Refresh port list periodically
    QStringList currentPorts;
    for (int i = 0; i < m_portCombo->count(); ++i) {
        currentPorts << m_portCombo->itemText(i);
    }
    if (currentPorts != ports) {
        refreshPortList();
    }
#else
    Q_UNUSED(m_autoDetectTimer);
#endif
}

void SerialMonitor::appendToOutput(const QString& text, bool isTx) {
    m_outputText->moveCursor(QTextCursor::End);

    QString formattedText = text;
    if (m_showTimestamps) {
        formattedText = QString("[%1] %2").arg(formatTimestamp(), text);
    }

    // Color code TX/RX
    if (isTx) {
        m_outputText->setTextColor(QColor(0, 128, 0)); // Green for TX
    } else {
        m_outputText->setTextColor(QColor(0, 0, 180)); // Blue for RX
    }

    m_outputText->insertPlainText(formattedText);
    m_outputText->setTextColor(Qt::black); // Reset

    // Auto-scroll to bottom
    QScrollBar* scrollBar = m_outputText->verticalScrollBar();
    scrollBar->setValue(scrollBar->maximum());
}

QString SerialMonitor::formatTimestamp() const {
    return QDateTime::currentDateTime().toString("hh:mm:ss.zzz");
}

QByteArray SerialMonitor::applyLineEnding(const QByteArray& data) const {
    QByteArray result = data;
    switch (m_lineEnding) {
        case LineEnding::LF:
            if (!result.endsWith('\n')) result.append('\n');
            break;
        case LineEnding::CR:
            if (!result.endsWith('\r')) result.append('\r');
            break;
        case LineEnding::CRLF:
            if (!result.endsWith("\r\n")) result.append("\r\n");
            break;
        case LineEnding::None:
        default:
            break;
    }
    return result;
}

void SerialMonitor::onClearBuffer() {
    m_outputText->clear();
}

void SerialMonitor::onSaveLog() {
    QString fileName = QFileDialog::getSaveFileName(this, "Save Serial Log",
        QCoreApplication::applicationDirPath() + "/serial_log_" + QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss") + ".txt",
        "Text Files (*.txt);;All Files (*)");
    if (!fileName.isEmpty()) {
        saveLog(fileName);
    }
}

void SerialMonitor::saveLog(const QString& filePath) {
    QFile file(filePath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream stream(&file);
        stream << m_outputText->toPlainText();
        file.close();
        appendToOutput(QString("[Log saved to %1]").arg(filePath), false);
    } else {
        QMessageBox::warning(this, "Save Failed", "Failed to save log file: " + file.errorString());
    }
}

void SerialMonitor::onCopySelection() {
    QString selected = m_outputText->textCursor().selectedText();
    if (!selected.isEmpty()) {
        QApplication::clipboard()->setText(selected);
    }
}

void SerialMonitor::copySelection() {
    onCopySelection();
}

void SerialMonitor::onShowTimestampsToggled(bool checked) {
    m_showTimestamps = checked;
}

void SerialMonitor::onLineEndingChanged(int index) {
    m_lineEnding = static_cast<LineEnding>(index);
}

void SerialMonitor::onLocalEchoToggled(bool checked) {
    m_localEcho = checked;
}

void SerialMonitor::onContextMenu(const QPoint& pos) {
    m_contextMenu->exec(m_outputText->mapToGlobal(pos));
}

QStringList SerialMonitor::availablePorts() {
    QStringList ports;
#if defined(HAVE_QT_SERIALPORT)
    for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
        ports << info.portName();
    }
#else
    // Stub - check common Linux serial ports
    QDir devDir("/dev");
    QStringList entries = devDir.entryList({"ttyACM*", "ttyUSB*"}, QDir::System);
    for (const QString& entry : entries) {
        ports << "/dev/" + entry;
    }
#endif
    return ports;
}

QString SerialMonitor::autoDetectPicoPort() {
#if defined(HAVE_QT_SERIALPORT)
    for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
        // Check for Pico USB CDC device
        // RP2040/RP2350 in CDC mode typically show up as:
        // - VID: 0x2E8A (Raspberry Pi)
        // - PID: 0x000A (Pico SDK CDC) or similar
        if (info.hasVendorIdentifier() && info.vendorIdentifier() == 0x2E8A) {
            return info.portName();
        }
        // Also check by description/manufacturer
        QString desc = info.description().toLower();
        QString manuf = info.manufacturer().toLower();
        if (desc.contains("pico") || desc.contains("rp2040") || desc.contains("rp2350") ||
            manuf.contains("raspberry pi") || manuf.contains("pico")) {
            return info.portName();
        }
        // On Linux, often shows as /dev/ttyACM*
        QString portName = info.portName();
        if (portName.startsWith("ttyACM") || portName.startsWith("ttyUSB")) {
            // Additional check: try to see if it's a Pico by opening and checking
            return portName;
        }
    }
    return QString();
#else
    // Stub - check common Pico ports on Linux
    QDir devDir("/dev");
    QStringList entries = devDir.entryList({"ttyACM*"}, QDir::System);
    if (!entries.isEmpty()) {
        return "/dev/" + entries.first();
    }
    return QString();
#endif
}

bool SerialMonitor::isConnected() const {
#if defined(HAVE_QT_SERIALPORT)
    return m_serialPort && m_serialPort->isOpen();
#else
    return false;
#endif
}

QString SerialMonitor::currentPort() const {
    return m_currentPort;
}

qint32 SerialMonitor::currentBaudRate() const {
    return m_currentBaudRate;
}

void SerialMonitor::setShowTimestamps(bool show) {
    m_showTimestamps = show;
    m_showTimestampsCb->setChecked(show);
}

bool SerialMonitor::showTimestamps() const {
    return m_showTimestamps;
}

void SerialMonitor::setLineEnding(LineEnding ending) {
    m_lineEnding = ending;
    m_lineEndingCombo->setCurrentIndex(static_cast<int>(ending));
}

SerialMonitor::LineEnding SerialMonitor::lineEnding() const {
    return m_lineEnding;
}

void SerialMonitor::setLocalEcho(bool enabled) {
    m_localEcho = enabled;
    m_localEchoCb->setChecked(enabled);
}

bool SerialMonitor::localEcho() const {
    return m_localEcho;
}

void SerialMonitor::clearBuffer() {
    onClearBuffer();
}

} // namespace picolab