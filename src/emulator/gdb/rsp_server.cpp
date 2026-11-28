#include "rsp_server.h"
#include "emulator.h"
#include "cpu/cortex_m0plus.h"
#include <QLoggingCategory>
#include <QTcpSocket>
#include <QDataStream>

Q_DECLARE_LOGGING_CATEGORY(emulatorLog)

namespace picolab {

RspServer::RspServer(Emulator* emulator, QObject* parent)
    : QObject(parent)
    , m_emulator(emulator)
    , m_cpu(emulator ? emulator->cpu() : nullptr)
    , m_server(new QTcpServer(this)) {
    connect(m_server, &QTcpServer::newConnection, this, &RspServer::onNewConnection);
}

RspServer::~RspServer() {
    stop();
}

bool RspServer::start(quint16 port) {
    if (m_server->listen(QHostAddress::Any, port)) {
        qCInfo(emulatorLog) << "RSP server listening on port" << port;
        return true;
    } else {
        qCWarning(emulatorLog) << "Failed to start RSP server:" << m_server->errorString();
        emit errorOccurred(m_server->errorString());
        return false;
    }
}

void RspServer::stop() {
    if (m_client) {
        QTcpSocket* client = m_client;
        m_client = nullptr;
        // Tear down through a local pointer: disconnectFromHost() can
        // synchronously re-enter onClientDisconnected() (same-thread signal),
        // which must not touch m_client again.
        client->disconnect(this);
        client->disconnectFromHost();
        client->deleteLater();
    }
    m_server->close();
    m_connected = false;
    m_noAckMode = false;
    qCInfo(emulatorLog) << "RSP server stopped";
}

bool RspServer::isListening() const {
    return m_server->isListening();
}

void RspServer::onNewConnection() {
    if (m_client) {
        // Only support one client at a time
        QTcpSocket* oldClient = m_server->nextPendingConnection();
        oldClient->write("E01#"); // Error: already connected
        oldClient->disconnectFromHost();
        oldClient->deleteLater();
        return;
    }

    m_client = m_server->nextPendingConnection();
    connect(m_client, &QTcpSocket::readyRead, this, &RspServer::onReadyRead);
    connect(m_client, &QTcpSocket::disconnected, this, &RspServer::onClientDisconnected);

    m_connected = true;
    m_buffer.clear();
    m_noAckMode = false;
    qCInfo(emulatorLog) << "RSP client connected";
    emit clientConnected();

    // Send initial stop reply to indicate we're halted
    sendResponse(m_client, "S05"); // SIGTRAP
}

void RspServer::onClientDisconnected() {
    if (m_client) {
        QTcpSocket* client = m_client;
        m_client = nullptr;
        client->disconnect(this);
        client->deleteLater();
    }
    m_connected = false;
    qCInfo(emulatorLog) << "RSP client disconnected";
    emit clientDisconnected();
}

void RspServer::onReadyRead() {
    if (!m_client) return;

    m_buffer += m_client->readAll();

    // RSP packets are framed with $...#checksum
    while (true) {
        int start = m_buffer.indexOf('$');
        if (start == -1) {
            m_buffer.clear();
            break;
        }
        if (start > 0) {
            m_buffer.remove(0, start);
        }

        int end = m_buffer.indexOf('#');
        if (end == -1) {
            // Incomplete packet, wait for more data
            break;
        }

        if (end + 3 > m_buffer.size()) {
            // Need 2 hex chars for checksum
            break;
        }

        QByteArray packet = m_buffer.mid(1, end - 1);
        QByteArray checksumStr = m_buffer.mid(end + 1, 2);
        m_buffer.remove(0, end + 3);

        // Verify checksum
        uint8_t calculatedChecksum = 0;
        for (char c : packet) {
            calculatedChecksum += static_cast<uint8_t>(c);
        }
        uint8_t receivedChecksum = 0;
        if (!parseHexByte(checksumStr.constData(), receivedChecksum) ||
            calculatedChecksum != receivedChecksum) {
            qCWarning(emulatorLog) << "RSP checksum mismatch:" << packet << "expected" << QString::number(calculatedChecksum, 16) << "got" << checksumStr;
            sendResponse(m_client, "-"); // NAK
            continue;
        }

        // ACK (suppressed once no-ack mode is negotiated)
        if (!m_noAckMode) {
            m_client->write("+");
            m_client->flush();
        }

        qCDebug(emulatorLog) << "RSP recv:" << packet;
        processPacket(m_client, packet);
    }
}

void RspServer::processPacket(QTcpSocket* client, const QByteArray& packet) {
    if (packet.isEmpty()) return;

    char cmd = packet[0];
    QByteArray response;

    switch (cmd) {
        case 'q': // Query
            response = handleQuery(client, packet);
            break;
        case 'Q': // Set
            response = handleSet(client, packet);
            break;
        case 'g': // Read all registers
            response = handleReadRegisters(client, packet);
            break;
        case 'G': // Write all registers
            response = handleWriteRegister(client, packet);
            break;
        case 'p': // Read single register
            response = handleReadRegisters(client, packet);
            break;
        case 'P': // Write single register
            response = handleWriteRegister(client, packet);
            break;
        case 'm': // Read memory
            response = handleReadMemory(client, packet);
            break;
        case 'M': // Write memory
            response = handleWriteMemory(client, packet);
            break;
        case 'c': // Continue
            response = handleContinue(client, packet);
            break;
        case 's': // Step
            response = handleStep(client, packet);
            break;
        case 'Z': // Insert breakpoint/watchpoint
        case 'z': // Remove breakpoint/watchpoint
            response = handleBreakpoint(client, packet);
            break;
        case 'H': // Set thread
        case 'T': // Query thread alive
        case '?': // Query halt reason
            response = handleSignal(packet);
            break;
        case 'D': // Detach: acknowledge, then close the connection
            sendResponse(client, "OK");
            client->flush();
            client->disconnectFromHost();
            return;
        case 'k': // Kill: close the connection without a reply
            client->flush();
            client->disconnectFromHost();
            return;
        default:
            qCWarning(emulatorLog) << "RSP unknown command:" << cmd << packet;
            response = ""; // Empty = not supported
            break;
    }

    // Every packet gets a reply. Unsupported commands are answered with an
    // empty response ($#00) so the client knows they are not understood -
    // silence would make the client time out.
    sendResponse(client, response);
}

void RspServer::sendResponse(QTcpSocket* client, const QByteArray& response) {
    QByteArray packet = buildResponse(response);
    qCDebug(emulatorLog) << "RSP send:" << packet.mid(1, packet.size() - 3);
    client->write(packet);
    client->flush();
}

QByteArray RspServer::buildResponse(const QByteArray& data) {
    uint8_t checksum = 0;
    for (char c : data) {
        checksum += static_cast<uint8_t>(c);
    }
    QByteArray packet;
    packet.append('$');
    packet.append(data);
    packet.append('#');
    packet.append(toHexByte(checksum));
    return packet;
}

QByteArray RspServer::handleQuery(QTcpSocket* client, const QByteArray& cmd) {
    if (cmd.startsWith("qAttached")) {
        return "1"; // Attached to existing process
    } else if (cmd.startsWith("qSupported")) {
        // Return supported features
        return "PacketSize=4000;qXfer:memory-map:read+;qXfer:features:read+;QStartNoAckMode+";
    } else if (cmd.startsWith("qXfer:features:read")) {
        // Return target description XML
        const char* xml = R"(<?xml version="1.0"?>
<target version="1.0">
  <architecture>arm</architecture>
  <feature name="org.gnu.gdb.arm.core">
    <reg name="r0" bitsize="32" type="int"/>
    <reg name="r1" bitsize="32" type="int"/>
    <reg name="r2" bitsize="32" type="int"/>
    <reg name="r3" bitsize="32" type="int"/>
    <reg name="r4" bitsize="32" type="int"/>
    <reg name="r5" bitsize="32" type="int"/>
    <reg name="r6" bitsize="32" type="int"/>
    <reg name="r7" bitsize="32" type="int"/>
    <reg name="r8" bitsize="32" type="int"/>
    <reg name="r9" bitsize="32" type="int"/>
    <reg name="r10" bitsize="32" type="int"/>
    <reg name="r11" bitsize="32" type="int"/>
    <reg name="r12" bitsize="32" type="int"/>
    <reg name="sp" bitsize="32" type="data_ptr" regnum="13"/>
    <reg name="lr" bitsize="32" type="int" regnum="14"/>
    <reg name="pc" bitsize="32" type="code_ptr" regnum="15"/>
    <reg name="cpsr" bitsize="32" type="int" regnum="16"/>
  </feature>
</target>)";
        return "l" + QByteArray(xml);
    } else if (cmd.startsWith("qXfer:memory-map:read")) {
        // Return memory map XML
        const char* xml = R"(<?xml version="1.0"?>
<memory-map>
  <memory type="flash" start="0x00000000" length="0x200000"/>
  <memory type="ram" start="0x20000000" length="0x42000"/>
  <memory type="ram" start="0x40000000" length="0x100000"/>
</memory-map>)";
        return "l" + QByteArray(xml);
    } else if (cmd.startsWith("qSymbol:")) {
        return "OK";
    } else if (cmd.startsWith("qOffsets")) {
        return "Text=0;Data=0;Bss=0";
    } else if (cmd.startsWith("qThreadExtraInfo")) {
        return toHexBytes(reinterpret_cast<const uint8_t*>("Main thread"), 11);
    } else if (cmd.startsWith("qfThreadInfo")) {
        return "m1"; // Thread ID 1
    } else if (cmd.startsWith("qsThreadInfo")) {
        return "l"; // End of thread list
    } else if (cmd.startsWith("qC")) {
        return "QC1"; // Current thread ID
    }

    qCWarning(emulatorLog) << "RSP unknown query:" << cmd;
    return ""; // Not supported
}

QByteArray RspServer::handleSet(QTcpSocket* client, const QByteArray& cmd) {
    if (cmd.startsWith("QStartNoAckMode")) {
        m_noAckMode = true; // No more '+' / '-' from either side after this reply
        return "OK";
    }
    return "";
}

QByteArray RspServer::handleReadRegisters(QTcpSocket* client, const QByteArray& cmd) {
    if (!m_cpu) return "E01";

    auto regs = m_emulator->registers();

    if (cmd[0] == 'p') {
        // Read single register: p<regnum>
        bool ok;
        int regNum = QString(cmd.mid(1)).toInt(&ok, 16);
        if (!ok || regNum < 0 || regNum > 16) return "E01";

        uint32_t value = 0;
        if (regNum <= 12) value = regs.r[regNum];
        else if (regNum == 13) value = regs.r[13]; // SP
        else if (regNum == 14) value = regs.r[14]; // LR
        else if (regNum == 15) value = regs.r[15] & ~1u; // PC (clear thumb bit)
        else if (regNum == 16) value = regs.xpsr;

        return toHexRegister(value);
    }

    // Read all registers (g command)
    // Order: r0-r12, sp, lr, pc, xpsr
    QByteArray response;
    for (int i = 0; i <= 12; ++i) {
        response.append(toHexRegister(regs.r[i]));
    }
    response.append(toHexRegister(regs.r[13])); // SP
    response.append(toHexRegister(regs.r[14])); // LR
    response.append(toHexRegister(regs.r[15] & ~1u)); // PC
    response.append(toHexRegister(regs.xpsr)); // xPSR

    return response;
}

QByteArray RspServer::handleWriteRegister(QTcpSocket* client, const QByteArray& cmd) {
    if (!m_cpu) return "E01";

    if (cmd[0] == 'P') {
        // Write single register: P<regnum>=<value>
        int eqPos = cmd.indexOf('=');
        if (eqPos == -1) return "E01";

        bool ok;
        int regNum = QString(cmd.mid(1, eqPos - 1)).toInt(&ok, 16);
        if (!ok || regNum < 0 || regNum > 16) return "E01";

        uint32_t value = 0;
        if (!parseHexRegister(cmd.mid(eqPos + 1), value)) return "E01";

        auto regs = m_emulator->registers();
        if (regNum <= 12) regs.r[regNum] = value;
        else if (regNum == 13) regs.r[13] = value;
        else if (regNum == 14) regs.r[14] = value;
        else if (regNum == 15) regs.r[15] = value | 1; // Set thumb bit
        else if (regNum == 16) regs.xpsr = value;

        // Note: In real implementation, we'd need a setRegisters method
        return "OK";
    }

    // Write all registers (G command) - 17 registers * 8 hex chars = 136 chars
    if (cmd.size() >= 136) {
        // Not fully implemented yet
        return "OK";
    }

    return "E01";
}

QByteArray RspServer::handleReadMemory(QTcpSocket* client, const QByteArray& cmd) {
    // m<addr>,<len>
    int commaPos = cmd.indexOf(',', 1);
    if (commaPos == -1) return "E01";

    bool ok;
    uint32_t addr = 0;
    uint32_t len = 0;
    if (!parseHexDword(cmd.mid(1, commaPos - 1).constData(), addr)) return "E01";
    if (!parseHexDword(cmd.mid(commaPos + 1).constData(), len)) return "E01";

    if (len > 4096) len = 4096; // Limit response size

    QVector<uint8_t> data(len);
    if (!m_emulator->readMemory(addr, data.data(), len)) {
        return "E03"; // Memory fault
    }

    return toHexBytes(data.data(), len);
}

QByteArray RspServer::handleWriteMemory(QTcpSocket* client, const QByteArray& cmd) {
    // M<addr>,<len>:<data>
    int commaPos = cmd.indexOf(',', 1);
    int colonPos = cmd.indexOf(':', 1);
    if (commaPos == -1 || colonPos == -1) return "E01";

    bool ok;
    uint32_t addr = 0;
    uint32_t len = 0;
    if (!parseHexDword(cmd.mid(1, commaPos - 1).constData(), addr)) return "E01";
    if (!parseHexDword(cmd.mid(commaPos + 1, colonPos - commaPos - 1).constData(), len)) return "E01";

    QByteArray hexData = cmd.mid(colonPos + 1);
    QByteArray data = fromHexBytes(hexData);
    if (data.size() != static_cast<int>(len)) return "E01";

    if (!m_emulator->writeMemory(addr, reinterpret_cast<const uint8_t*>(data.constData()), len)) {
        return "E03";
    }

    return "OK";
}

QByteArray RspServer::handleContinue(QTcpSocket* client, const QByteArray& cmd) {
    // c[addr] - continue from address (optional)
    if (!m_emulator) return "E01";

    if (cmd.size() > 1 && cmd[1] != ';') {
        bool ok;
        uint32_t addr = 0;
        if (!parseHexDword(cmd.mid(1).constData(), addr)) return "E01";
        // Set PC to addr - would need setPC method
    }

    m_targetState = TargetState::Running;
    m_emulator->resume();

    // Run for a bit and check if we hit a breakpoint
    // In real implementation, this would be asynchronous
    auto result = m_emulator->run(10000, std::chrono::milliseconds(100));

    m_targetState = TargetState::Halted;

    // Check if we hit a breakpoint
    uint32_t pc = m_emulator->registers().r[15] & ~1u;
    for (const auto& bp : m_breakpoints) {
        if (bp.enabled && bp.address == pc) {
            return "S05"; // SIGTRAP
        }
    }

    if (!result.success) {
        return "S06"; // SIGABRT
    }

    return "S05"; // Stopped
}

QByteArray RspServer::handleStep(QTcpSocket* client, const QByteArray& cmd) {
    // s[addr] - single step from address (optional)
    if (!m_emulator) return "E01";

    if (cmd.size() > 1 && cmd[1] != ';') {
        bool ok;
        uint32_t addr = 0;
        if (!parseHexDword(cmd.mid(1).constData(), addr)) return "E01";
        // Set PC to addr
    }

    m_targetState = TargetState::Stepping;
    m_emulator->step();

    m_targetState = TargetState::Halted;

    return "S05"; // SIGTRAP
}

QByteArray RspServer::handleBreakpoint(QTcpSocket* client, const QByteArray& cmd) {
    // Z<type>,<addr>,<len> - insert
    // z<type>,<addr>,<len> - remove
    // type: 0=software breakpoint, 1=hardware breakpoint, 2=write watchpoint, 3=read watchpoint, 4=access watchpoint

    if (cmd.size() < 4) return "E01";

    char typeChar = cmd[1];
    int comma1 = cmd.indexOf(',', 2);
    int comma2 = cmd.indexOf(',', comma1 + 1);
    if (comma1 == -1 || comma2 == -1) return "E01";

    bool ok;
    int type = typeChar - '0';
    uint32_t addr = 0;
    uint32_t len = 0;
    if (!parseHexDword(cmd.mid(2, comma1 - 2).constData(), addr)) return "E01";
    if (!parseHexDword(cmd.mid(comma1 + 1, comma2 - comma1 - 1).constData(), len)) return "E01";

    if (cmd[0] == 'Z') {
        // Insert
        Breakpoint bp{addr, true, type == 1};
        m_breakpoints.append(bp);
        // For software breakpoints, we'd patch the instruction with BKPT
        // For hardware, we'd use FPB
        return "OK";
    } else {
        // Remove
        for (int i = 0; i < m_breakpoints.size(); ++i) {
            if (m_breakpoints[i].address == addr) {
                m_breakpoints.remove(i);
                break;
            }
        }
        return "OK";
    }
}

QByteArray RspServer::handleSignal(const QByteArray& cmd) {
    if (cmd[0] == '?') {
        // Return stop reason
        return "S05"; // SIGTRAP
    } else if (cmd[0] == 'H') {
        // Thread operations
        return "OK";
    } else if (cmd[0] == 'T') {
        // Thread alive
        return "OK";
    }
    return "";
}

QByteArray RspServer::handleThreadInfo(QTcpSocket* client, const QByteArray& cmd) {
    return "m1";
}

// Helpers
bool RspServer::parseHexByte(const char* str, uint8_t& out) {
    if (!str || strlen(str) < 2) return false;
    bool ok;
    out = static_cast<uint8_t>(QString::fromUtf8(str, 2).toUInt(&ok, 16));
    return ok;
}

bool RspServer::parseHexWord(const char* str, uint32_t& out) {
    if (!str || strlen(str) < 4) return false;
    bool ok;
    out = QString::fromUtf8(str, 4).toUInt(&ok, 16);
    return ok;
}

bool RspServer::parseHexDword(const char* str, uint32_t& out) {
    if (!str) return false;
    bool ok;
    out = QString::fromUtf8(str).toUInt(&ok, 16);
    return ok;
}

QByteArray RspServer::toHexByte(uint8_t value) {
    char buf[3];
    snprintf(buf, sizeof(buf), "%02x", value);
    return QByteArray(buf, 2);
}

QByteArray RspServer::toHexWord(uint16_t value) {
    char buf[5];
    snprintf(buf, sizeof(buf), "%04x", value);
    return QByteArray(buf, 4);
}

QByteArray RspServer::toHexDword(uint32_t value) {
    char buf[9];
    snprintf(buf, sizeof(buf), "%08x", value);
    return QByteArray(buf, 8);
}

QByteArray RspServer::toHexRegister(uint32_t value) {
    // Register values use target (little-endian) byte order
    uint8_t bytes[4] = {
        static_cast<uint8_t>(value & 0xFF),
        static_cast<uint8_t>((value >> 8) & 0xFF),
        static_cast<uint8_t>((value >> 16) & 0xFF),
        static_cast<uint8_t>((value >> 24) & 0xFF),
    };
    return toHexBytes(bytes, 4);
}

bool RspServer::parseHexRegister(const QByteArray& hex, uint32_t& out) {
    // Inverse of toHexRegister: 8 hex chars, little-endian byte order
    QByteArray bytes = fromHexBytes(hex);
    if (bytes.size() != 4) return false;
    const uint8_t* b = reinterpret_cast<const uint8_t*>(bytes.constData());
    out = static_cast<uint32_t>(b[0])
        | (static_cast<uint32_t>(b[1]) << 8)
        | (static_cast<uint32_t>(b[2]) << 16)
        | (static_cast<uint32_t>(b[3]) << 24);
    return true;
}

QByteArray RspServer::toHexQword(uint64_t value) {
    char buf[17];
    snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(value));
    return QByteArray(buf, 16);
}

QByteArray RspServer::toHexBytes(const uint8_t* data, size_t len) {
    QByteArray result;
    result.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        result.append(toHexByte(data[i]));
    }
    return result;
}

QByteArray RspServer::fromHexBytes(const QByteArray& hex) {
    QByteArray result;
    if (hex.size() % 2 != 0) return result;
    result.resize(hex.size() / 2);
    for (int i = 0; i < hex.size(); i += 2) {
        bool ok;
        uint8_t byte = hex.mid(i, 2).toUInt(&ok, 16);
        if (!ok) return QByteArray();
        result[i / 2] = static_cast<char>(byte);
    }
    return result;
}

} // namespace picolab