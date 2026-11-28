#pragma once

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <memory>
#include <cstdint>

#include "emulator.h"

namespace picolab {

class Cpu;

class RspServer : public QObject {
    Q_OBJECT

public:
    explicit RspServer(Emulator* emulator, QObject* parent = nullptr);
    ~RspServer() override;

    bool start(quint16 port = 3333);
    void stop();
    bool isListening() const;

signals:
    void clientConnected();
    void clientDisconnected();
    void errorOccurred(const QString& error);

private slots:
    void onNewConnection();
    void onReadyRead();
    void onClientDisconnected();

private:
    // RSP packet handling
    void processPacket(QTcpSocket* client, const QByteArray& packet);
    void sendResponse(QTcpSocket* client, const QByteArray& response);
    QByteArray buildResponse(const QByteArray& data);

    // RSP command handlers
    QByteArray handleQuery(QTcpSocket* client, const QByteArray& cmd);
    QByteArray handleSet(QTcpSocket* client, const QByteArray& cmd);
    QByteArray handleReadRegisters(QTcpSocket* client, const QByteArray& cmd);
    QByteArray handleWriteRegister(QTcpSocket* client, const QByteArray& cmd);
    QByteArray handleReadMemory(QTcpSocket* client, const QByteArray& cmd);
    QByteArray handleWriteMemory(QTcpSocket* client, const QByteArray& cmd);
    QByteArray handleContinue(QTcpSocket* client, const QByteArray& cmd);
    QByteArray handleStep(QTcpSocket* client, const QByteArray& cmd);
    QByteArray handleBreakpoint(QTcpSocket* client, const QByteArray& cmd);
    QByteArray handleThreadInfo(QTcpSocket* client, const QByteArray& cmd);
    QByteArray handleSignal(const QByteArray& cmd);

    // Helpers
    bool parseHexByte(const char* str, uint8_t& out);
    bool parseHexWord(const char* str, uint32_t& out);
    bool parseHexDword(const char* str, uint32_t& out);
    QByteArray toHexByte(uint8_t value);
    QByteArray toHexWord(uint16_t value);
    QByteArray toHexDword(uint32_t value);
    QByteArray toHexQword(uint64_t value);
    QByteArray toHexBytes(const uint8_t* data, size_t len);
    QByteArray fromHexBytes(const QByteArray& hex);

    // Register values are exchanged in target (little-endian) byte order
    QByteArray toHexRegister(uint32_t value);
    bool parseHexRegister(const QByteArray& hex, uint32_t& out);

    Emulator* m_emulator;
    Cpu* m_cpu;
    QTcpServer* m_server;
    QTcpSocket* m_client = nullptr;
    QByteArray m_buffer;
    bool m_connected = false;
    bool m_noAckMode = false; // QStartNoAckMode negotiated

    // GDB target state
    enum class TargetState {
        Running,
        Halted,
        Stepping
    } m_targetState = TargetState::Halted;

    // Breakpoints
    struct Breakpoint {
        uint32_t address;
        bool enabled;
        bool isHardware;
    };
    QVector<Breakpoint> m_breakpoints;
};

} // namespace picolab