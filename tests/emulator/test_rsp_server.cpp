#include <QtTest/QtTest>
#include <QtNetwork/QTcpSocket>
#include "emulator.h"
#include "logger.h"

using namespace picolab;

class TestRspServer : public QObject {
    Q_OBJECT

private:
    // Firmware fixture built from tests/emulator/fixtures/firmware_mvp/ (see CI).
    // Returns an empty string when the fixture has not been built on this machine.
    QString fixtureFirmwarePath() const {
        QString path = QFINDTESTDATA("fixtures/firmware_mvp.elf");
        return QFile::exists(path) ? path : QString();
    }

private slots:
    void initTestCase() {
        Logger::initialize(QTemporaryDir().path(), LogLevel::Debug);
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void testRspServerInitialStopReply() {
        // Fixture-free regression: a plain TCP client must receive the
        // initial stop reply ($S05) pushed on connect.
        Emulator emu;
        quint16 testPort = 13355;
        emu.startRspServer(testPort);
        QVERIFY(emu.isRspServerRunning());

        QTcpSocket socket;
        socket.connectToHost(QHostAddress::LocalHost, testPort);
        QVERIFY(socket.waitForConnected(5000));
        QTRY_VERIFY_WITH_TIMEOUT(socket.bytesAvailable() > 0, 3000);
        QByteArray response = socket.readAll();
        QVERIFY2(response.startsWith('$'), qPrintable("initial reply was: " + response));

        socket.disconnectFromHost();
        emu.stopRspServer();
    }

    void testRspServerStarts() {
        Emulator emu;
        // Load MVP firmware which has working I2C/MPU6050
        QString firmwarePath = fixtureFirmwarePath();
        if (firmwarePath.isEmpty()) {
            QSKIP("firmware_mvp.elf fixture not built - see tests/emulator/fixtures/firmware_mvp/");
        }
        QVERIFY(emu.loadFirmware(firmwarePath));

        // Start RSP server on a test port
        quint16 testPort = 13333;
        emu.startRspServer(testPort);
        QVERIFY(emu.isRspServerRunning());
        // Can't access port() directly since RspServer is forward declared
        // Just verify server is running

        emu.stopRspServer();
        QVERIFY(!emu.isRspServerRunning());
    }

    void testRspServerHandlesConnection() {
        Emulator emu;
        QString firmwarePath = fixtureFirmwarePath();
        if (firmwarePath.isEmpty()) {
            QSKIP("firmware_mvp.elf fixture not built - see tests/emulator/fixtures/firmware_mvp/");
        }
        QVERIFY(emu.loadFirmware(firmwarePath));

        quint16 testPort = 13334;
        emu.startRspServer(testPort);

        // Connect a client
        QTcpSocket socket;
        socket.connectToHost(QHostAddress::LocalHost, testPort);
        QVERIFY(socket.waitForConnected(5000));

        // Read initial stop reply (S05 = SIGTRAP)
        QVERIFY(socket.waitForReadyRead(2000));
        QByteArray response = socket.readAll();
        QVERIFY(response.startsWith('$'));
        QVERIFY(response.contains('S')); // Should contain stop reply

        socket.disconnectFromHost();
        QVERIFY(socket.waitForDisconnected(1000));

        emu.stopRspServer();
    }

    void testRspServerRegisterRead() {
        Emulator emu;
        QString firmwarePath = fixtureFirmwarePath();
        if (firmwarePath.isEmpty()) {
            QSKIP("firmware_mvp.elf fixture not built - see tests/emulator/fixtures/firmware_mvp/");
        }
        QVERIFY(emu.loadFirmware(firmwarePath));

        quint16 testPort = 13335;
        emu.startRspServer(testPort);

        QTcpSocket socket;
        socket.connectToHost(QHostAddress::LocalHost, testPort);
        QVERIFY(socket.waitForConnected(5000));
        socket.waitForReadyRead(2000); // Initial stop reply
        socket.readAll(); // Discard

        // Send 'g' command to read all registers
        QByteArray packet = "$g#67"; // 'g' command with checksum
        socket.write(packet);
        QVERIFY(socket.waitForReadyRead(2000));
        QByteArray response = socket.readAll();

        // Should get register values (17 registers * 8 hex chars = 136 chars)
        QVERIFY(response.startsWith('$'));
        QVERIFY(response.contains('#'));

        socket.disconnectFromHost();
        QVERIFY(socket.waitForDisconnected(1000));

        emu.stopRspServer();
    }

    void testRspServerMemoryRead() {
        Emulator emu;
        QString firmwarePath = fixtureFirmwarePath();
        if (firmwarePath.isEmpty()) {
            QSKIP("firmware_mvp.elf fixture not built - see tests/emulator/fixtures/firmware_mvp/");
        }
        QVERIFY(emu.loadFirmware(firmwarePath));

        quint16 testPort = 13336;
        emu.startRspServer(testPort);

        QTcpSocket socket;
        socket.connectToHost(QHostAddress::LocalHost, testPort);
        QVERIFY(socket.waitForConnected(5000));
        socket.waitForReadyRead(2000);
        socket.readAll(); // Discard initial

        // Send 'm' command to read memory at 0x10000000 (flash start), 4 bytes
        // m<addr>,<len> = m10000000,04
        QByteArray packet = "$m10000000,04#XX"; // Placeholder checksum
        // Calculate actual checksum
        QByteArray cmd = "m10000000,04";
        uint8_t checksum = 0;
        for (char c : cmd) checksum += static_cast<uint8_t>(c);
        packet = "$" + cmd + "#" + QByteArray::number(checksum, 16).rightJustified(2, '0').toUpper();

        socket.write(packet);
        QVERIFY(socket.waitForReadyRead(2000));
        QByteArray response = socket.readAll();

        QVERIFY(response.startsWith('$'));
        QVERIFY(response.contains('#'));
        // Response should be 8 hex chars (4 bytes) = 00000000 or vector table values

        socket.disconnectFromHost();
        QVERIFY(socket.waitForDisconnected(1000));

        emu.stopRspServer();
    }

    void testRspServerQuerySupported() {
        Emulator emu;
        QString firmwarePath = fixtureFirmwarePath();
        if (firmwarePath.isEmpty()) {
            QSKIP("firmware_mvp.elf fixture not built - see tests/emulator/fixtures/firmware_mvp/");
        }
        QVERIFY(emu.loadFirmware(firmwarePath));

        quint16 testPort = 13337;
        emu.startRspServer(testPort);

        QTcpSocket socket;
        socket.connectToHost(QHostAddress::LocalHost, testPort);
        QVERIFY(socket.waitForConnected(5000));
        socket.waitForReadyRead(2000);
        socket.readAll(); // Discard initial

        // Send qSupported query
        QByteArray cmd = "qSupported";
        uint8_t checksum = 0;
        for (char c : cmd) checksum += static_cast<uint8_t>(c);
        QByteArray packet = "$" + cmd + "#" + QByteArray::number(checksum, 16).rightJustified(2, '0').toUpper();

        socket.write(packet);
        QVERIFY(socket.waitForReadyRead(2000));
        QByteArray response = socket.readAll();

        QVERIFY(response.startsWith('$'));
        QVERIFY(response.contains('#'));
        // Should contain supported features like PacketSize, qXfer:features:read+

        socket.disconnectFromHost();
        QVERIFY(socket.waitForDisconnected(1000));

        emu.stopRspServer();
    }

    void testRspServerStep() {
        Emulator emu;
        QString firmwarePath = fixtureFirmwarePath();
        if (firmwarePath.isEmpty()) {
            QSKIP("firmware_mvp.elf fixture not built - see tests/emulator/fixtures/firmware_mvp/");
        }
        QVERIFY(emu.loadFirmware(firmwarePath));

        quint16 testPort = 13338;
        emu.startRspServer(testPort);

        QTcpSocket socket;
        socket.connectToHost(QHostAddress::LocalHost, testPort);
        QVERIFY(socket.waitForConnected(5000));
        socket.waitForReadyRead(2000);
        socket.readAll(); // Discard initial

        // Send 's' command to single step
        QByteArray cmd = "s";
        uint8_t checksum = 0;
        for (char c : cmd) checksum += static_cast<uint8_t>(c);
        QByteArray packet = "$" + cmd + "#" + QByteArray::number(checksum, 16).rightJustified(2, '0').toUpper();

        socket.write(packet);
        QVERIFY(socket.waitForReadyRead(5000)); // Step may take a bit
        QByteArray response = socket.readAll();

        QVERIFY(response.startsWith('$'));
        QVERIFY(response.contains('#'));
        // Should get S05 (SIGTRAP) stop reply

        socket.disconnectFromHost();
        QVERIFY(socket.waitForDisconnected(1000));

        emu.stopRspServer();
    }

    void testRspServerBreakpoint() {
        Emulator emu;
        QString firmwarePath = fixtureFirmwarePath();
        if (firmwarePath.isEmpty()) {
            QSKIP("firmware_mvp.elf fixture not built - see tests/emulator/fixtures/firmware_mvp/");
        }
        QVERIFY(emu.loadFirmware(firmwarePath));

        quint16 testPort = 13339;
        emu.startRspServer(testPort);

        QTcpSocket socket;
        socket.connectToHost(QHostAddress::LocalHost, testPort);
        QVERIFY(socket.waitForConnected(5000));
        socket.waitForReadyRead(2000);
        socket.readAll(); // Discard initial

        // Set software breakpoint at address 0x10000200 (example address)
        // Z0,<addr>,<len> - type 0 = software breakpoint
        QByteArray cmd = "Z0,10000200,02";
        uint8_t checksum = 0;
        for (char c : cmd) checksum += static_cast<uint8_t>(c);
        QByteArray packet = "$" + cmd + "#" + QByteArray::number(checksum, 16).rightJustified(2, '0').toUpper();

        socket.write(packet);
        QVERIFY(socket.waitForReadyRead(2000));
        QByteArray response = socket.readAll();

        QVERIFY(response.startsWith('$'));
        // Should get OK

        // Remove breakpoint
        cmd = "z0,10000200,02";
        checksum = 0;
        for (char c : cmd) checksum += static_cast<uint8_t>(c);
        packet = "$" + cmd + "#" + QByteArray::number(checksum, 16).rightJustified(2, '0').toUpper();

        socket.write(packet);
        QVERIFY(socket.waitForReadyRead(2000));
        response = socket.readAll();

        QVERIFY(response.startsWith('$'));
        // Should get OK

        socket.disconnectFromHost();
        QVERIFY(socket.waitForDisconnected(1000));

        emu.stopRspServer();
    }
};

QTEST_MAIN(TestRspServer)
#include "test_rsp_server.moc"