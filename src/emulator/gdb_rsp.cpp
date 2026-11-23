#include "gdb_rsp.h"
#include "emulator.h"
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QCoreApplication>

namespace picolab {

GdbRspServer::GdbRspServer(Emulator* emulator, QObject* parent)
    : QObject(parent), m_emulator(emulator) {
}

GdbRspServer::~GdbRspServer() {
    stop();
}

bool GdbRspServer::start(quint16 port) {
    if (m_server && m_server->isListening()) {
        return true;
    }

    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &GdbRspServer::onNewConnection);

    if (!m_server->listen(QHostAddress::Any, port)) {
        emit errorOccurred(m_server->errorString());
        m_server->deleteLater();
        m_server = nullptr;
        return false;
    }

    m_state = State::Disconnected;
    emit stateChanged(true);
    return true;
}

void GdbRspServer::stop() {
    if (m_client) {
        m_client->disconnectFromHost();
        m_client->waitForDisconnected(1000);
        m_client->deleteLater();
        m_client = nullptr;
    }

    if (m_server) {
        m_server->close();
        m_server->deleteLater();
        m_server = nullptr;
    }

    m_state = State::Disconnected;
    emit stateChanged(false);
}

void GdbRspServer::onNewConnection() {
    if (m_client) {
        // Reject new connection if one already exists
        QTcpSocket* rejected = m_server->nextPendingConnection();
        rejected->write("E01#");
        rejected->disconnectFromHost();
        rejected->deleteLater();
        return;
    }

    m_client = m_server->nextPendingConnection();
    connect(m_client, &QTcpSocket::disconnected, this, &GdbRspServer::onClientDisconnected);
    connect(m_client, &QTcpSocket::readyRead, this, &GdbRspServer::onReadyRead);
    connect(m_client, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::errorOccurred),
            this, &GdbRspServer::onSocketError);

    m_buffer.clear();
    m_state = State::Connected;
    emit clientConnected();
}

void GdbRspServer::onClientDisconnected() {
    if (m_client) {
        m_client->deleteLater();
        m_client = nullptr;
    }
    m_state = State::Disconnected;
    emit clientDisconnected();
}

void GdbRspServer::onReadyRead() {
    if (!m_client) return;

    m_buffer += m_client->readAll();

    // Process complete packets
    while (true) {
        int start = m_buffer.indexOf('$');
        if (start < 0) {
            m_buffer.clear();
            break;
        }

        int end = m_buffer.indexOf('#', start + 1);
        if (end < 0) {
            // Incomplete packet
            if (start > 0) m_buffer.remove(0, start);
            break;
        }

        if (end + 3 > m_buffer.size()) {
            // Need more data for checksum
            break;
        }

        QByteArray packet = m_buffer.mid(start, end + 3 - start);
        m_buffer.remove(0, end + 3);

        if (!verifyChecksum(packet)) {
            sendResponse(QByteArray()); // NAK
            continue;
        }

        // Send ACK
        m_client->write("+");
        m_client->flush();

        // Process packet
        QByteArray payload = packet.mid(1, packet.size() - 4);
        QByteArray response = handlePacket(payload);
        sendResponse(response);
    }
}

void GdbRspServer::onSocketError(QAbstractSocket::SocketError error) {
    Q_UNUSED(error);
    if (m_client) {
        emit errorOccurred(m_client->errorString());
    }
}

QByteArray GdbRspServer::handlePacket(const QByteArray& packet) {
    if (packet.isEmpty()) {
        return QByteArray();
    }

    char cmd = packet[0];
    QByteArray args = packet.mid(1);

    switch (cmd) {
        case '?': // Halt reason
            return handleHaltReason();

        case 'g': // Read all registers
            return handleReadAllRegisters();

        case 'G': // Write all registers
            return handleWriteAllRegisters(args);

        case 'p': // Read single register
            return handleReadRegister(args.toUInt(nullptr, 16));

        case 'P': // Write single register
            {
                int eqIdx = args.indexOf('=');
                if (eqIdx >= 0) {
                    uint32_t reg = args.left(eqIdx).toUInt(nullptr, 16);
                    QByteArray data = args.mid(eqIdx + 1);
                    return handleWriteRegister(reg, data);
                }
            }
            return QByteArray("E01");

        case 'm': // Read memory
            {
                int commaIdx = args.indexOf(',');
                if (commaIdx >= 0) {
                    uint32_t addr = args.left(commaIdx).toUInt(nullptr, 16);
                    uint32_t len = args.mid(commaIdx + 1).toUInt(nullptr, 16);
                    return handleReadMemory(addr, len);
                }
            }
            return QByteArray("E01");

        case 'M': // Write memory
            {
                int commaIdx = args.indexOf(':');
                if (commaIdx >= 0) {
                    uint32_t addr = args.left(commaIdx).toUInt(nullptr, 16);
                    QByteArray data = fromHex(args.mid(commaIdx + 1));
                    return handleWriteMemory(addr, data);
                }
            }
            return QByteArray("E01");

        case 'c': // Continue
            return handleContinue(args);

        case 's': // Single step
            return handleSingleStep(args);

        case 'Z': // Insert breakpoint/watchpoint
            {
                char type = args[0];
                int comma1 = args.indexOf(',');
                int comma2 = args.indexOf(',', comma1 + 1);
                if (comma1 >= 0 && comma2 >= 0) {
                    uint32_t addr = args.mid(comma1 + 1, comma2 - comma1 - 1).toUInt(nullptr, 16);
                    uint32_t kind = args.mid(comma2 + 1).toUInt(nullptr, 16);
                    return handleBreakpointInsert(type, addr, kind);
                }
            }
            return QByteArray("E01");

        case 'z': // Remove breakpoint/watchpoint
            {
                char type = args[0];
                int comma1 = args.indexOf(',');
                int comma2 = args.indexOf(',', comma1 + 1);
                if (comma1 >= 0 && comma2 >= 0) {
                    uint32_t addr = args.mid(comma1 + 1, comma2 - comma1 - 1).toUInt(nullptr, 16);
                    uint32_t kind = args.mid(comma2 + 1).toUInt(nullptr, 16);
                    return handleBreakpointRemove(type, addr, kind);
                }
            }
            return QByteArray("E01");

        case 'H': // Thread operations
            return handleThread(args);

        case 'q': // Query packets
            if (args.startsWith("Supported")) {
                return handleQSupported(args.mid(9));
            } else if (args.startsWith("Attached")) {
                return handleQAttached();
            } else if (args.startsWith("C")) {
                return QByteArray("QC1"); // Current thread ID
            } else if (args.startsWith("Offsets")) {
                return QByteArray("Text=0;Data=0;Bss=0");
            } else if (args.startsWith("Rcmd")) {
                return QByteArray("OK");
            }
            return handleUnknownPacket(packet);

        case 'v': // Extended packets
            if (args.startsWith("Cont?")) {
                return handleVContQuery();
            }
            return handleUnknownPacket(packet);

        case 'D': // Detach
            m_extendedMode = false;
            return QByteArray("OK");

        default:
            return handleUnknownPacket(packet);
    }
}

QByteArray GdbRspServer::buildResponse(const QByteArray& payload) {
    QByteArray response = "$" + payload;
    uint8_t checksum = calculateChecksum(response);
    response += "#";
    response += QString("%1").arg(checksum, 2, 16, QChar('0')).toLatin1().toUpper();
    return response;
}

void GdbRspServer::sendResponse(const QByteArray& response) {
    if (!m_client) return;

    if (response.isEmpty()) {
        m_client->write("-"); // NAK
    } else {
        m_client->write(response);
    }
    m_client->flush();
}

void GdbRspServer::sendAsyncOutput(const QByteArray& output) {
    if (!m_client || m_state != State::Connected) return;

    QByteArray packet = "O" + toHex(output);
    m_client->write(buildResponse(packet));
    m_client->flush();
}

QByteArray GdbRspServer::handleQSupported(const QByteArray& args) {
    m_qSupportedSent = true;
    QByteArray response = "PacketSize=4000";
    if (args.contains("qXfer:memory-map:read+")) {
        response += ";qXfer:memory-map:read+";
    }
    if (args.contains("QStartNoAckMode+")) {
        response += ";QStartNoAckMode+";
    }
    if (args.contains("vCont+")) {
        response += ";vCont+";
    }
    return response;
}

QByteArray GdbRspServer::handleHaltReason() {
    // Return signal SIGTRAP (0x05) as halt reason
    return QByteArray("S05");
}

QByteArray GdbRspServer::handleReadAllRegisters() {
    // Cortex-M0+ has 16 general registers + XPSR
    QByteArray response;
    for (int i = 0; i <= 16; ++i) {
        uint32_t value = getRegisterValue(i);
        response += toHex(QByteArray(reinterpret_cast<const char*>(&value), 4));
    }
    return response;
}

QByteArray GdbRspServer::handleWriteAllRegisters(const QByteArray& data) {
    if (data.size() < 17 * 8) return QByteArray("E01");

    QByteArray hexData = fromHex(data);
    for (int i = 0; i <= 16; ++i) {
        if (i * 4 + 4 <= hexData.size()) {
            uint32_t value = *reinterpret_cast<const uint32_t*>(hexData.constData() + i * 4);
            setRegisterValue(i, value);
        }
    }
    return QByteArray("OK");
}

QByteArray GdbRspServer::handleReadRegister(uint32_t regNum) {
    if (regNum > 16) return QByteArray("E01");
    uint32_t value = getRegisterValue(regNum);
    return toHex(QByteArray(reinterpret_cast<const char*>(&value), 4));
}

QByteArray GdbRspServer::handleWriteRegister(uint32_t regNum, const QByteArray& data) {
    if (regNum > 16) return QByteArray("E01");
    QByteArray hexData = fromHex(data);
    if (hexData.size() != 4) return QByteArray("E01");
    uint32_t value = *reinterpret_cast<const uint32_t*>(hexData.constData());
    if (setRegisterValue(regNum, value)) {
        return QByteArray("OK");
    }
    return QByteArray("E01");
}

QByteArray GdbRspServer::handleReadMemory(uint32_t addr, uint32_t length) {
    QByteArray data(length, 0);
    if (readMemory(addr, reinterpret_cast<uint8_t*>(data.data()), length)) {
        return toHex(data);
    }
    return QByteArray("E01");
}

QByteArray GdbRspServer::handleWriteMemory(uint32_t addr, const QByteArray& data) {
    if (writeMemory(addr, reinterpret_cast<const uint8_t*>(data.constData()), data.size())) {
        return QByteArray("OK");
    }
    return QByteArray("E01");
}

QByteArray GdbRspServer::handleContinue(const QByteArray& args) {
    if (m_emulator) {
        m_emulator->run();
        m_state = State::Running;
    }
    return QByteArray(); // Async response when stopped
}

QByteArray GdbRspServer::handleSingleStep(const QByteArray& args) {
    if (m_emulator) {
        m_emulator->step();
        m_state = State::Running;
    }
    return QByteArray(); // Async response when stopped
}

QByteArray GdbRspServer::handleBreakpointInsert(char type, uint32_t addr, uint32_t kind) {
    bool success = false;
    if (type == '0') { // Software breakpoint
        success = addSoftwareBreakpoint(addr);
    } else if (type == '1') { // Hardware breakpoint
        success = addHardwareBreakpoint(addr);
    } else if (type == '2' || type == '3' || type == '4') { // Watchpoints
        bool watchRead = (type == '2' || type == '4');
        bool watchWrite = (type == '3' || type == '4');
        success = addWatchpoint(addr, watchRead, watchWrite);
    }
    return success ? QByteArray("OK") : QByteArray("E01");
}

QByteArray GdbRspServer::handleBreakpointRemove(char type, uint32_t addr, uint32_t kind) {
    bool success = false;
    if (type == '0') { // Software breakpoint
        success = removeSoftwareBreakpoint(addr);
    } else if (type == '1') { // Hardware breakpoint
        success = removeHardwareBreakpoint(addr);
    } else if (type == '2' || type == '3' || type == '4') { // Watchpoints
        success = removeWatchpoint(addr);
    }
    return success ? QByteArray("OK") : QByteArray("E01");
}

QByteArray GdbRspServer::handleThread(const QByteArray& args) {
    if (args.startsWith("c")) {
        // Current thread
        return QByteArray("QC1");
    } else if (args.startsWith("g")) {
        // Get thread
        return QByteArray("OK");
    }
    return QByteArray("OK");
}

QByteArray GdbRspServer::handleQAttached() {
    return QByteArray("1"); // Attached to existing process
}

QByteArray GdbRspServer::handleVContQuery() {
    return QByteArray("vCont;c;C;s;S"); // Support continue, step
}

QByteArray GdbRspServer::handleUnknownPacket(const QByteArray& packet) {
    Q_UNUSED(packet);
    return QByteArray(); // Empty = not supported
}

uint32_t GdbRspServer::gdbRegToCpuReg(uint32_t gdbReg) const {
    if (gdbReg <= 15) return gdbReg; // R0-R15
    if (gdbReg == 16) return 16; // XPSR
    if (gdbReg == 17) return 17; // MSP
    if (gdbReg == 18) return 18; // PSP
    if (gdbReg == 19) return 19; // PRIMASK
    return 0xFFFFFFFF;
}

uint32_t GdbRspServer::cpuRegToGdbReg(uint32_t cpuReg) const {
    if (cpuReg <= 15) return cpuReg;
    if (cpuReg == 16) return 16; // XPSR
    if (cpuReg == 17) return 17; // MSP
    if (cpuReg == 18) return 18; // PSP
    if (cpuReg == 19) return 19; // PRIMASK
    return 0xFFFFFFFF;
}

uint32_t GdbRspServer::getRegisterValue(uint32_t gdbReg) const {
    if (!m_emulator) return 0;

    uint32_t cpuReg = gdbRegToCpuReg(gdbReg);
    if (cpuReg <= 15) {
        return m_emulator->cpu()->registers().r[cpuReg];
    } else if (cpuReg == 16) { // XPSR
        return m_emulator->cpu()->registers().xpsr;
    } else if (cpuReg == 17) { // MSP
        return m_emulator->cpu()->registers().msp;
    } else if (cpuReg == 18) { // PSP
        return m_emulator->cpu()->registers().psp;
    } else if (cpuReg == 19) { // PRIMASK
        return m_emulator->cpu()->registers().primask;
    }
    return 0;
}

bool GdbRspServer::setRegisterValue(uint32_t gdbReg, uint32_t value) {
    if (!m_emulator) return false;

    uint32_t cpuReg = gdbRegToCpuReg(gdbReg);
    if (cpuReg <= 15) {
        m_emulator->cpu()->registers().r[cpuReg] = value;
        return true;
    } else if (cpuReg == 16) { // XPSR
        m_emulator->cpu()->registers().xpsr = value;
        return true;
    } else if (cpuReg == 17) { // MSP
        m_emulator->cpu()->registers().msp = value;
        return true;
    } else if (cpuReg == 18) { // PSP
        m_emulator->cpu()->registers().psp = value;
        return true;
    } else if (cpuReg == 19) { // PRIMASK
        m_emulator->cpu()->registers().primask = value;
        return true;
    }
    return false;
}

bool GdbRspServer::readMemory(uint32_t addr, uint8_t* data, size_t size) const {
    if (!m_emulator) return false;
    return m_emulator->memory()->read(addr, data, size);
}

bool GdbRspServer::writeMemory(uint32_t addr, const uint8_t* data, size_t size) {
    if (!m_emulator) return false;
    return m_emulator->memory()->write(addr, data, size);
}

bool GdbRspServer::addSoftwareBreakpoint(uint32_t address) {
    // Check if already exists
    for (auto& bp : m_breakpoints) {
        if (bp.address == address && !bp.isHardware) return true;
    }

    // Read original instruction
    uint16_t originalInstr = 0;
    if (!readMemory(address, reinterpret_cast<uint8_t*>(&originalInstr), 2)) {
        return false;
    }

    // Write BKPT instruction (0xBE00)
    uint16_t bkptInstr = 0xBE00;
    if (!writeMemory(address, reinterpret_cast<const uint8_t*>(&bkptInstr), 2)) {
        return false;
    }

    Breakpoint bp;
    bp.address = address;
    bp.originalInstruction = originalInstr;
    bp.isHardware = false;
    m_breakpoints.push_back(bp);
    return true;
}

bool GdbRspServer::removeSoftwareBreakpoint(uint32_t address) {
    for (auto it = m_breakpoints.begin(); it != m_breakpoints.end(); ++it) {
        if (it->address == address && !it->isHardware) {
            // Restore original instruction
            writeMemory(address, reinterpret_cast<const uint8_t*>(&it->originalInstruction), 2);
            m_breakpoints.erase(it);
            return true;
        }
    }
    return false;
}

bool GdbRspServer::addHardwareBreakpoint(uint32_t address) {
    // Cortex-M0+ has FPB with 8 comparators
    // For now, just track it
    for (auto& bp : m_breakpoints) {
        if (bp.address == address && bp.isHardware) return true;
    }

    Breakpoint bp;
    bp.address = address;
    bp.originalInstruction = 0;
    bp.isHardware = true;
    m_breakpoints.push_back(bp);
    return true;
}

bool GdbRspServer::removeHardwareBreakpoint(uint32_t address) {
    for (auto it = m_breakpoints.begin(); it != m_breakpoints.end(); ++it) {
        if (it->address == address && it->isHardware) {
            m_breakpoints.erase(it);
            return true;
        }
    }
    return false;
}

bool GdbRspServer::addWatchpoint(uint32_t address, bool watchRead, bool watchWrite) {
    for (auto& wp : m_watchpoints) {
        if (wp.address == address) {
            wp.watchRead = watchRead;
            wp.watchWrite = watchWrite;
            return true;
        }
    }

    Watchpoint wp;
    wp.address = address;
    wp.watchRead = watchRead;
    wp.watchWrite = watchWrite;
    m_watchpoints.push_back(wp);
    return true;
}

bool GdbRspServer::removeWatchpoint(uint32_t address) {
    for (auto it = m_watchpoints.begin(); it != m_watchpoints.end(); ++it) {
        if (it->address == address) {
            m_watchpoints.erase(it);
            return true;
        }
    }
    return false;
}

uint8_t GdbRspServer::calculateChecksum(const QByteArray& data) {
    uint8_t sum = 0;
    for (char c : data) {
        sum += static_cast<uint8_t>(c);
    }
    return sum;
}

bool GdbRspServer::verifyChecksum(const QByteArray& packet) {
    if (packet.size() < 4) return false;
    if (packet[0] != '$') return false;

    int hashPos = packet.indexOf('#');
    if (hashPos < 0 || hashPos + 3 > packet.size()) return false;

    QByteArray payload = packet.mid(1, hashPos - 1);
    uint8_t expected = calculateChecksum(payload);

    bool ok;
    uint8_t actual = packet.mid(hashPos + 1, 2).toUInt(&ok, 16);
    if (!ok) return false;

    return expected == actual;
}

QByteArray GdbRspServer::escapeData(const QByteArray& data) {
    QByteArray result;
    for (char c : data) {
        if (c == '$' || c == '#' || c == '}' || c == '*') {
            result += '}';
            result += char(c ^ 0x20);
        } else {
            result += c;
        }
    }
    return result;
}

QByteArray GdbRspServer::unescapeData(const QByteArray& data) {
    QByteArray result;
    for (int i = 0; i < data.size(); ++i) {
        if (data[i] == '}' && i + 1 < data.size()) {
            result += char(data[i + 1] ^ 0x20);
            ++i;
        } else {
            result += data[i];
        }
    }
    return result;
}

QByteArray GdbRspServer::fromHex(const QByteArray& hex) {
    QByteArray result;
    for (int i = 0; i + 1 < hex.size(); i += 2) {
        bool ok;
        char c = hex.mid(i, 2).toUInt(&ok, 16);
        if (ok) result += c;
    }
    return result;
}

QByteArray GdbRspServer::toHex(const QByteArray& data) {
    QByteArray result;
    result.reserve(data.size() * 2);
    for (char c : data) {
        result += QString("%1").arg(static_cast<uint8_t>(c), 2, 16, QChar('0')).toLatin1().toUpper();
    }
    return result;
}

} // namespace picolab