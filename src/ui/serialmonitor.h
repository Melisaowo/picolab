#pragma once

#include <QWidget>
#include <QTextEdit>
#include <QLineEdit>
#include <QComboBox>
#include <QPushButton>
#include <QCheckBox>
#include <QTimer>
#include <QMenu>
#include <QAction>

#if defined(HAVE_QT_SERIALPORT)
#include <QSerialPort>
#include <QSerialPortInfo>
#endif

namespace picolab {

class SerialMonitor : public QWidget {
    Q_OBJECT

public:
    enum class LineEnding {
        None,
        LF,
        CR,
        CRLF
    };

    explicit SerialMonitor(QWidget* parent = nullptr);
    ~SerialMonitor() override;

    // Serial port control
    void connectToPort(const QString& portName, qint32 baudRate = 115200);
    void disconnect();
    bool isConnected() const;
    QString currentPort() const;
    qint32 currentBaudRate() const;

    // Auto-detection
    static QStringList availablePorts();
    static QString autoDetectPicoPort();

    // Settings
    void setShowTimestamps(bool show);
    bool showTimestamps() const;
    void setLineEnding(LineEnding ending);
    LineEnding lineEnding() const;
    void setLocalEcho(bool enabled);
    bool localEcho() const;

    // Buffer management
    void clearBuffer();
    void saveLog(const QString& filePath);
    void copySelection();

signals:
    void connected(const QString& portName, qint32 baudRate);
    void disconnected();
    void errorOccurred(const QString& error);
    void dataReceived(const QByteArray& data);
    void dataSent(const QByteArray& data);

private slots:
    void onConnectClicked();
    void onDisconnectClicked();
    void onPortChanged(int index);
    void onBaudRateChanged(const QString& text);
    void onSendClicked();
    void onSendLineEditReturnPressed();
    void onReadyRead();
#if defined(HAVE_QT_SERIALPORT)
    void onSerialError(QSerialPort::SerialPortError error);
#else
    void onSerialError(int);
#endif
    void onAutoDetectTimer();
    void onClearBuffer();
    void onSaveLog();
    void onCopySelection();
    void onShowTimestampsToggled(bool checked);
    void onLineEndingChanged(int index);
    void onLocalEchoToggled(bool checked);
    void onContextMenu(const QPoint& pos);

private:
    void setupUi();
    void setupSerialPort();
    void setupConnections();
    void refreshPortList();
    void appendToOutput(const QString& text, bool isTx = false);
    QString formatTimestamp() const;
    QByteArray applyLineEnding(const QByteArray& data) const;

    // UI Components
    QWidget* m_toolbar = nullptr;
    QComboBox* m_portCombo = nullptr;
    QComboBox* m_baudRateCombo = nullptr;
    QPushButton* m_connectBtn = nullptr;
    QPushButton* m_disconnectBtn = nullptr;
    QPushButton* m_clearBtn = nullptr;
    QPushButton* m_saveBtn = nullptr;
    QPushButton* m_copyBtn = nullptr;
    QCheckBox* m_showTimestampsCb = nullptr;
    QCheckBox* m_localEchoCb = nullptr;
    QComboBox* m_lineEndingCombo = nullptr;

    QTextEdit* m_outputText = nullptr;
    QLineEdit* m_inputLine = nullptr;
    QPushButton* m_sendBtn = nullptr;

#if defined(HAVE_QT_SERIALPORT)
    // Serial port
    QSerialPort* m_serialPort = nullptr;
#else
    void* m_serialPort = nullptr; // Stub
#endif
    QString m_currentPort;
    qint32 m_currentBaudRate = 115200;

    // Settings
    bool m_showTimestamps = true;
    LineEnding m_lineEnding = LineEnding::LF;
    bool m_localEcho = true;

    // Auto-detection
    QTimer* m_autoDetectTimer = nullptr;
    QString m_lastDetectedPort;

    // Context menu
    QMenu* m_contextMenu = nullptr;
    QAction* m_clearAction = nullptr;
    QAction* m_copyAction = nullptr;
    QAction* m_saveAction = nullptr;
    QAction* m_selectAllAction = nullptr;
};

} // namespace picolab