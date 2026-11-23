#include "mavlink_interface.h"
#include <QDebug>
#include <QDateTime>
#include <cstring>
#include <algorithm>

namespace picolab {
namespace simulation {

// CRC extra values for common message IDs (from MAVLink spec)
static const std::pair<uint32_t, uint8_t> crcExtraTable[] = {
    {0, 50},      // HEARTBEAT
    {1, 124},     // SYS_STATUS
    {2, 37},      // SYSTEM_TIME
    {30, 39},     // ATTITUDE
    {31, 43},     // ATTITUDE_QUATERNION
    {32, 170},    // LOCAL_POSITION_NED
    {33, 10},     // GLOBAL_POSITION_INT
    {35, 214},    // RC_CHANNELS_RAW
    {65, 147},    // RC_CHANNELS
    {36, 43},     // SERVO_OUTPUT_RAW
    {74, 20},     // VFR_HUD
    {76, 159},    // COMMAND_LONG
    {77, 153},    // COMMAND_ACK
    {20, 214},    // PARAM_REQUEST_READ
    {21, 139},    // PARAM_REQUEST_LIST
    {22, 107},    // PARAM_VALUE
    {23, 178},    // PARAM_SET
    {147, 198},   // BATTERY_STATUS
    {105, 205},   // HIGHRES_IMU
    {26, 208},    // SCALED_IMU
    {27, 203},    // RAW_IMU
    {11, 140},    // SET_MODE
    {253, 0},     // STATUSTEXT
    {0, 0}
};

uint16_t MavlinkMessage::crcExtra(uint32_t msgId) {
    for (const auto& entry : crcExtraTable) {
        if (entry.first == msgId) return entry.second;
    }
    return 0;
}

// CRC16-CCITT (X.25) calculation - MAVLink uses CRC-16/X.25 with polynomial 0x1021
uint16_t MavlinkMessage::crcCalculate(const uint8_t* data, uint16_t length, uint8_t crcExtra) {
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (int j = 0; j < 8; ++j) {
            if (crc & 1) {
                crc = (crc >> 1) ^ 0x8408;  // 0x1021 reflected
            } else {
                crc >>= 1;
            }
        }
    }
    // Add CRC extra byte
    crc ^= crcExtra;
    for (int j = 0; j < 8; ++j) {
        if (crc & 1) {
            crc = (crc >> 1) ^ 0x8408;
        } else {
            crc >>= 1;
        }
    }
    // X.25 final XOR
    return crc ^ 0xFFFF;
}

MavlinkMessage::MavlinkMessage(uint32_t msgId, const QByteArray& payload)
    : m_msgId(msgId), m_payload(payload) {}

QByteArray MavlinkMessage::serialize(const MavlinkIdentity& identity, uint8_t& seq) const {
    QByteArray result;
    result.reserve(12 + m_payload.size() + 2);

    // Header (MAVLink v2)
    uint8_t len = static_cast<uint8_t>(m_payload.size());
    result.append(static_cast<char>(0xFD));  // Magic v2
    result.append(static_cast<char>(len));
    result.append(static_cast<char>(0));     // Incompat flags
    result.append(static_cast<char>(0));     // Compat flags
    result.append(static_cast<char>(seq++));
    result.append(static_cast<char>(identity.systemId));
    result.append(static_cast<char>(identity.componentId));

    // Message ID (24-bit, little endian)
    result.append(static_cast<char>(m_msgId & 0xFF));
    result.append(static_cast<char>((m_msgId >> 8) & 0xFF));
    result.append(static_cast<char>((m_msgId >> 16) & 0xFF));

    // Payload
    result.append(m_payload);

    // CRC (includes CRC extra) - covers from LENGTH (byte 1) through end of payload
    // That's 1 (len) + 1 (incompat) + 1 (compat) + 1 (seq) + 1 (sysid) + 1 (compid) + 3 (msgid) + len (payload) = 9 + len bytes
    uint16_t crc = crcCalculate(
        reinterpret_cast<const uint8_t*>(result.constData() + 1),  // Skip magic byte
        len + 9,
        crcExtra(m_msgId)
    );
    result.append(static_cast<char>(crc & 0xFF));
    result.append(static_cast<char>((crc >> 8) & 0xFF));

    return result;
}

bool MavlinkMessage::parse(const QByteArray& data, MavlinkMessage& msg, bool v2) {
    if (data.size() < 8) return false;

    const uint8_t* ptr = reinterpret_cast<const uint8_t*>(data.constData());
    size_t offset = 0;

    if (v2) {
        // MAVLink v2
        if (ptr[0] != 0xFD) return false;
        uint8_t len = ptr[1];
        if (data.size() < 10 + len + 2) return false;

        uint8_t incompat = ptr[2];
        uint8_t compat = ptr[3];
        uint8_t seq = ptr[4];
        uint8_t sysId = ptr[5];
        uint8_t compId = ptr[6];
        uint32_t msgId = ptr[7] | (ptr[8] << 8) | (ptr[9] << 16);

        QByteArray payload(reinterpret_cast<const char*>(ptr + 10), len);

        // Verify CRC - covers from LENGTH (byte 1) through end of payload = 9 + len bytes
        uint16_t crc = crcCalculate(ptr + 1, len + 9, crcExtra(msgId));
        uint16_t recvCrc = ptr[10 + len] | (ptr[11 + len] << 8);
        if (crc != recvCrc) return false;

        msg = MavlinkMessage(msgId, payload);
        msg.setSeq(seq);
        msg.setSysId(sysId);
        msg.setCompId(compId);
        return true;
    } else {
        // MAVLink v1
        if (ptr[0] != 0xFE) return false;
        uint8_t len = ptr[1];
        if (data.size() < 6 + len + 2) return false;

        uint8_t seq = ptr[2];
        uint8_t sysId = ptr[3];
        uint8_t compId = ptr[4];
        uint8_t msgId = ptr[5];

        QByteArray payload(reinterpret_cast<const char*>(ptr + 6), len);

        // Verify CRC (v1 doesn't include CRC extra)
        uint16_t crc = crcCalculate(ptr + 1, len + 4, 0);
        uint16_t recvCrc = ptr[6 + len] | (ptr[7 + len] << 8);
        if (crc != recvCrc) return false;

        msg = MavlinkMessage(msgId, payload);
        msg.setSeq(seq);
        msg.setSysId(sysId);
        msg.setCompId(compId);
        return true;
    }
}

// ============================================================================
// MavlinkInterface Implementation
// ============================================================================

MavlinkInterface::MavlinkInterface(QObject* parent)
    : QObject(parent) {
    m_heartbeatTimer = new QTimer(this);
    connect(m_heartbeatTimer, &QTimer::timeout, this, [this]() {
        sendHeartbeat();
    });

    // Default parameters for PID tuning
    m_parameters["MC_ROLL_P"] = 6.0f;
    m_parameters["MC_ROLL_I"] = 0.05f;
    m_parameters["MC_ROLL_D"] = 0.0f;
    m_parameters["MC_PITCH_P"] = 6.0f;
    m_parameters["MC_PITCH_I"] = 0.05f;
    m_parameters["MC_PITCH_D"] = 0.0f;
    m_parameters["MC_YAW_P"] = 2.8f;
    m_parameters["MC_YAW_I"] = 0.05f;
    m_parameters["MC_YAW_D"] = 0.0f;
    m_parameters["MC_ROLLRATE_P"] = 0.15f;
    m_parameters["MC_ROLLRATE_I"] = 0.1f;
    m_parameters["MC_ROLLRATE_D"] = 0.002f;
    m_parameters["MC_PITCHRATE_P"] = 0.15f;
    m_parameters["MC_PITCHRATE_I"] = 0.1f;
    m_parameters["MC_PITCHRATE_D"] = 0.002f;
    m_parameters["MC_YAWRATE_P"] = 0.2f;
    m_parameters["MC_YAWRATE_I"] = 0.05f;
    m_parameters["MC_YAWRATE_D"] = 0.0f;
    m_parameters["MPC_THR_HOVER"] = 0.5f;
    m_parameters["MPC_THR_MIN"] = 0.1f;
    m_parameters["MPC_THR_MAX"] = 1.0f;
    m_parameters["BAT_N_CELLS"] = 4.0f;
    m_parameters["BAT_CAPACITY"] = 1500.0f;
    m_parameters["BAT_V_DIV"] = 11.0f;
    m_parameters["BAT_A_PER_V"] = 10.0f;
}

MavlinkInterface::~MavlinkInterface() {
    stopHeartbeat();
}

void MavlinkInterface::setIdentity(const MavlinkIdentity& identity) {
    m_identity = identity;
}

MavlinkIdentity MavlinkInterface::identity() const {
    return m_identity;
}

// Helper: write primitive types to byte array (little endian)
static void writeUint16(QByteArray& ba, uint16_t v) { ba.append(static_cast<char>(v & 0xFF)); ba.append(static_cast<char>((v >> 8) & 0xFF)); }
static void writeInt16(QByteArray& ba, int16_t v) { writeUint16(ba, static_cast<uint16_t>(v)); }
static void writeUint32(QByteArray& ba, uint32_t v) {
    ba.append(static_cast<char>(v & 0xFF));
    ba.append(static_cast<char>((v >> 8) & 0xFF));
    ba.append(static_cast<char>((v >> 16) & 0xFF));
    ba.append(static_cast<char>((v >> 24) & 0xFF));
}
static void writeInt32(QByteArray& ba, int32_t v) { writeUint32(ba, static_cast<uint32_t>(v)); }
static void writeFloat(QByteArray& ba, float v) {
    uint32_t u; std::memcpy(&u, &v, 4); writeUint32(ba, u);
}
static void writeUint64(QByteArray& ba, uint64_t v) {
    writeUint32(ba, static_cast<uint32_t>(v & 0xFFFFFFFF));
    writeUint32(ba, static_cast<uint32_t>(v >> 32));
}

void MavlinkInterface::sendHeartbeat(uint8_t type, uint8_t autopilot, uint8_t baseMode, uint32_t customMode, uint8_t systemStatus) {
    QByteArray payload;
    payload.resize(9);
    uint8_t* p = reinterpret_cast<uint8_t*>(payload.data());
    p[0] = type;
    p[1] = autopilot;
    *reinterpret_cast<uint32_t*>(p + 2) = customMode;
    p[6] = baseMode;
    p[7] = systemStatus;
    p[8] = 3;  // MAVLink version

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::HEARTBEAT), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendAttitude(const QQuaternion& orientation, const QVector3D& angularVelocity, double timeBootMs) {
    QByteArray payload;
    payload.resize(28);
    uint8_t* p = reinterpret_cast<uint8_t*>(payload.data());

    writeUint32(payload, static_cast<uint32_t>(timeBootMs));

    // Roll, pitch, yaw from quaternion
    QVector3D euler = orientation.toEulerAngles();
    writeFloat(payload, euler.x());   // roll
    writeFloat(payload, euler.y());   // pitch
    writeFloat(payload, euler.z());   // yaw

    writeFloat(payload, angularVelocity.x());  // rollspeed
    writeFloat(payload, angularVelocity.y());  // pitchspeed
    writeFloat(payload, angularVelocity.z());  // yawspeed

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::ATTITUDE), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendAttitudeQuaternion(const QQuaternion& orientation, const QVector3D& angularVelocity, double timeBootMs) {
    QByteArray payload;
    payload.resize(36);

    writeUint32(payload, static_cast<uint32_t>(timeBootMs));
    writeFloat(payload, orientation.scalar());  // q1
    writeFloat(payload, orientation.x());       // q2
    writeFloat(payload, orientation.y());       // q3
    writeFloat(payload, orientation.z());       // q4
    writeFloat(payload, angularVelocity.x());   // rollspeed
    writeFloat(payload, angularVelocity.y());   // pitchspeed
    writeFloat(payload, angularVelocity.z());   // yawspeed
    writeFloat(payload, 0.0f);                  // thrust (normalized)
    writeFloat(payload, 0.0f);                  // reward

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::ATTITUDE_QUATERNION), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendLocalPositionNed(const QVector3D& position, const QVector3D& velocity, double timeBootMs) {
    QByteArray payload;
    payload.resize(28);

    writeUint32(payload, static_cast<uint32_t>(timeBootMs));
    writeFloat(payload, position.x());  // x (North)
    writeFloat(payload, position.y());  // y (East)
    writeFloat(payload, position.z());  // z (Down)
    writeFloat(payload, velocity.x());  // vx
    writeFloat(payload, velocity.y());  // vy
    writeFloat(payload, velocity.z());  // vz

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::LOCAL_POSITION_NED), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendGlobalPositionInt(double lat, double lon, double alt, double relativeAlt,
                                             const QVector3D& velocity, const QVector3D& hdg, double timeBootMs) {
    QByteArray payload;
    payload.resize(40);

    writeUint32(payload, static_cast<uint32_t>(timeBootMs));
    writeInt32(payload, static_cast<int32_t>(lat * 1e7));       // lat (degE7)
    writeInt32(payload, static_cast<int32_t>(lon * 1e7));       // lon (degE7)
    writeInt32(payload, static_cast<int32_t>(alt * 1000));      // alt (mm)
    writeInt32(payload, static_cast<int32_t>(relativeAlt * 1000)); // relative alt (mm)
    writeInt16(payload, static_cast<int16_t>(velocity.x() * 100)); // vx (cm/s)
    writeInt16(payload, static_cast<int16_t>(velocity.y() * 100)); // vy (cm/s)
    writeInt16(payload, static_cast<int16_t>(velocity.z() * 100)); // vz (cm/s)
    writeInt16(payload, static_cast<int16_t>(hdg.z() * 100));   // hdg (cdeg)

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::GLOBAL_POSITION_INT), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendRcChannels(const std::array<uint16_t, 18>& channels, uint8_t rssi) {
    QByteArray payload;
    payload.resize(36);
    uint8_t* p = reinterpret_cast<uint8_t*>(payload.data());

    p[0] = 0;  // time_boot_ms (placeholder)
    p[1] = 0;
    p[2] = 0;
    p[3] = 0;
    p[4] = 18; // chancount
    p[5] = rssi;

    for (int i = 0; i < 18; ++i) {
        *reinterpret_cast<uint16_t*>(p + 6 + i * 2) = channels[i];
    }

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::RC_CHANNELS), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendServoOutputRaw(const std::array<uint16_t, 16>& servos, uint32_t timeUs) {
    QByteArray payload;
    payload.resize(36);
    uint8_t* p = reinterpret_cast<uint8_t*>(payload.data());

    *reinterpret_cast<uint32_t*>(p) = timeUs;
    p[4] = 8;  // port (main out)
    p[5] = 16; // count

    for (int i = 0; i < 16; ++i) {
        *reinterpret_cast<uint16_t*>(p + 6 + i * 2) = servos[i];
    }

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::SERVO_OUTPUT_RAW), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendHighresImu(const QVector3D& accel, const QVector3D& gyro, const QVector3D& mag,
                                      double absPressure, double diffPressure, double pressureAlt, double temperature, uint64_t timeUs) {
    QByteArray payload;
    payload.resize(56);

    writeUint64(payload, timeUs);
    writeFloat(payload, accel.x());
    writeFloat(payload, accel.y());
    writeFloat(payload, accel.z());
    writeFloat(payload, gyro.x());
    writeFloat(payload, gyro.y());
    writeFloat(payload, gyro.z());
    writeFloat(payload, mag.x());
    writeFloat(payload, mag.y());
    writeFloat(payload, mag.z());
    writeFloat(payload, absPressure);
    writeFloat(payload, diffPressure);
    writeFloat(payload, pressureAlt);
    writeFloat(payload, temperature);
    // fields_updated = 0 (all)
    payload.append('\0');
    payload.append('\0');

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::HIGHRES_IMU), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendScaledImu(const QVector3D& accel, const QVector3D& gyro, const QVector3D& mag,
                                     uint16_t temperature, uint64_t timeUs) {
    QByteArray payload;
    payload.resize(26);

    writeUint64(payload, timeUs);
    writeInt16(payload, static_cast<int16_t>(accel.x() * 1000));
    writeInt16(payload, static_cast<int16_t>(accel.y() * 1000));
    writeInt16(payload, static_cast<int16_t>(accel.z() * 1000));
    writeInt16(payload, static_cast<int16_t>(gyro.x() * 1000));
    writeInt16(payload, static_cast<int16_t>(gyro.y() * 1000));
    writeInt16(payload, static_cast<int16_t>(gyro.z() * 1000));
    writeInt16(payload, static_cast<int16_t>(mag.x() * 1000));
    writeInt16(payload, static_cast<int16_t>(mag.y() * 1000));
    writeInt16(payload, static_cast<int16_t>(mag.z() * 1000));
    writeInt16(payload, temperature);

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::SCALED_IMU), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendBatteryStatus(double voltage, double current, double remaining, double temperature,
                                         uint32_t consumed, uint32_t capacity, uint8_t cellCount) {
    QByteArray payload;
    payload.resize(38);
    uint8_t* p = reinterpret_cast<uint8_t*>(payload.data());

    *reinterpret_cast<uint32_t*>(p) = 0; // time_boot_ms placeholder
    p[4] = cellCount;
    p[5] = 0; // battery_function
    p[6] = 0; // type
    p[7] = 0; // battery_remaining

    *reinterpret_cast<int32_t*>(p + 8) = static_cast<int32_t>(temperature * 100);
    *reinterpret_cast<uint16_t*>(p + 12) = static_cast<uint16_t>(voltage * 1000); // mV
    *reinterpret_cast<int16_t*>(p + 14) = static_cast<int16_t>(current * 1000);   // mA
    *reinterpret_cast<int16_t*>(p + 16) = 0; // current_average
    *reinterpret_cast<uint32_t*>(p + 18) = consumed; // consumed (mAh)
    *reinterpret_cast<uint32_t*>(p + 22) = capacity; // capacity (mAh)
    *reinterpret_cast<uint16_t*>(p + 26) = static_cast<uint16_t>(remaining * 100); // remaining (%)
    *reinterpret_cast<int32_t*>(p + 28) = 0; // energy_consumed
    *reinterpret_cast<int32_t*>(p + 32) = 0; // energy_remaining

    // cell voltages (10 * mV) - placeholder
    for (int i = 0; i < 10; ++i) {
        *reinterpret_cast<uint16_t*>(p + 36 + i * 2) = static_cast<uint16_t>((voltage / cellCount) * 10000);
    }

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::BATTERY_STATUS), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendVfrHud(double airspeed, double groundspeed, double heading, uint16_t throttle,
                                  double alt, double climb) {
    QByteArray payload;
    payload.resize(20);

    writeFloat(payload, static_cast<float>(airspeed));
    writeFloat(payload, static_cast<float>(groundspeed));
    writeInt16(payload, static_cast<int16_t>(heading * 100));
    writeUint16(payload, throttle);
    writeFloat(payload, static_cast<float>(alt));
    writeFloat(payload, static_cast<float>(climb));

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::VFR_HUD), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendSysStatus(uint32_t onboardControlSensorsPresent, uint32_t onboardControlSensorsEnabled,
                                     uint32_t onboardControlSensorsHealth, uint16_t load, uint16_t voltageBattery,
                                     int16_t currentBattery, int16_t batteryRemaining, int16_t dropRateComm,
                                     uint16_t errorsComm, uint16_t errorsCount1, uint16_t errorsCount2,
                                     uint16_t errorsCount3, uint16_t errorsCount4) {
    QByteArray payload;
    payload.resize(30);

    writeUint32(payload, onboardControlSensorsPresent);
    writeUint32(payload, onboardControlSensorsEnabled);
    writeUint32(payload, onboardControlSensorsHealth);
    writeUint16(payload, load);
    writeUint16(payload, voltageBattery);
    writeInt16(payload, currentBattery);
    writeInt16(payload, batteryRemaining);
    writeInt16(payload, dropRateComm);
    writeUint16(payload, errorsComm);
    writeUint16(payload, errorsCount1);
    writeUint16(payload, errorsCount2);
    writeUint16(payload, errorsCount3);
    writeUint16(payload, errorsCount4);

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::SYS_STATUS), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendCommandAck(uint16_t command, uint8_t result, uint8_t progress, int32_t resultParam,
                                      uint8_t targetSystem, uint8_t targetComponent) {
    QByteArray payload;
    payload.resize(8);

    writeUint16(payload, command);
    payload.append(static_cast<char>(result));
    payload.append(static_cast<char>(progress));
    writeInt32(payload, resultParam);
    payload.append(static_cast<char>(targetSystem));
    payload.append(static_cast<char>(targetComponent));

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::COMMAND_ACK), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendParamValue(const QString& paramId, float paramValue, uint16_t paramCount, uint16_t paramIndex) {
    QByteArray payload;
    payload.resize(28);
    uint8_t* p = reinterpret_cast<uint8_t*>(payload.data());

    // param_id (16 chars max)
    QByteArray idBytes = paramId.toUtf8().left(16);
    std::memcpy(p, idBytes.constData(), idBytes.size());
    std::memset(p + idBytes.size(), 0, 16 - idBytes.size());

    *reinterpret_cast<float*>(p + 16) = paramValue;
    *reinterpret_cast<uint16_t*>(p + 20) = paramCount;
    *reinterpret_cast<uint16_t*>(p + 22) = paramIndex;
    p[24] = 9; // MAV_PARAM_TYPE_REAL32
    p[25] = 0; p[26] = 0; p[27] = 0; // padding

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::PARAM_VALUE), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::sendStatustext(uint8_t severity, const QString& text) {
    QByteArray payload;
    payload.resize(51);

    payload.append(static_cast<char>(severity));
    QByteArray textBytes = text.toUtf8().left(50);
    payload.append(textBytes);
    payload.append(50 - textBytes.size(), '\0');

    MavlinkMessage msg(static_cast<uint32_t>(MavlinkMsgId::STATUSTEXT), payload);
    QByteArray data = msg.serialize(m_identity, m_txSeq);
    emit messageReady(data);
}

void MavlinkInterface::processBytes(const QByteArray& data) {
    qDebug() << "MavlinkInterface: processBytes called, size:" << data.size();
    m_rxBuffer.append(data);

    // Try to parse messages from buffer
    while (m_rxBuffer.size() >= 8) {
        const uint8_t* ptr = reinterpret_cast<const uint8_t*>(m_rxBuffer.constData());
        bool v2 = (ptr[0] == 0xFD);
        uint8_t len = ptr[1];
        size_t msgLen = v2 ? (10 + len + 2) : (8 + len + 2);

        qDebug() << "MavlinkInterface: v2:" << v2 << "len:" << len << "msgLen:" << msgLen << "buffer:" << m_rxBuffer.size();

        if (m_rxBuffer.size() < msgLen) break;

        QByteArray msgData = m_rxBuffer.left(msgLen);
        m_rxBuffer.remove(0, msgLen);

        MavlinkMessage msg;
        if (MavlinkMessage::parse(msgData, msg, v2)) {
            qDebug() << "MavlinkInterface: Parsed message ID:" << msg.msgId();
            processMessage(msg);
            emit messageReceived(msg);
        } else {
            qDebug() << "MavlinkInterface: Parse failed!";
        }
    }
}

void MavlinkInterface::processMessage(const MavlinkMessage& msg) {
    switch (static_cast<MavlinkMsgId>(msg.msgId())) {
        case MavlinkMsgId::COMMAND_LONG:
            handleCommandLong(msg);
            break;
        case MavlinkMsgId::PARAM_SET:
            handleParamSet(msg);
            break;
        case MavlinkMsgId::PARAM_REQUEST_READ:
            handleParamRequestRead(msg);
            break;
        case MavlinkMsgId::PARAM_REQUEST_LIST:
            handleParamRequestList(msg);
            break;
        case MavlinkMsgId::SET_MODE:
            handleSetMode(msg);
            break;
        case MavlinkMsgId::MISSION_ITEM:
            handleMissionItem(msg);
            break;
        case MavlinkMsgId::MISSION_REQUEST:
            handleMissionRequest(msg);
            break;
        default:
            break;
    }
}

void MavlinkInterface::handleCommandLong(const MavlinkMessage& msg) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(msg.payload().constData());
    if (msg.payload().size() < 33) return;

    uint16_t command = *reinterpret_cast<const uint16_t*>(p);
    float params[7];
    std::memcpy(params, p + 2, 28);

    uint8_t targetSystem = p[30];
    uint8_t targetComponent = p[31];
    uint8_t confirmation = p[32];

    // Only handle if addressed to us
    if (targetSystem != m_identity.systemId && targetSystem != 0) return;
    if (targetComponent != m_identity.componentId && targetComponent != 0) return;

    QVector<float> paramVec(params, params + 7);

    // Acknowledge command
    sendCommandAck(command, 0, 0, 0, msg.sysId(), msg.compId()); // MAV_RESULT_ACCEPTED = 0

    if (m_commandCallback) {
        m_commandCallback(command, paramVec);
    }

    emit commandReceived(command, paramVec);
}

void MavlinkInterface::handleParamSet(const MavlinkMessage& msg) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(msg.payload().constData());
    if (msg.payload().size() < 28) return;

    char paramId[17] = {0};
    std::memcpy(paramId, p, 16);
    float value = *reinterpret_cast<const float*>(p + 16);
    uint8_t paramType = p[20];

    QString id(paramId);
    if (paramType == 9) { // REAL32
        m_parameters[id] = value;
        if (m_paramSetCallback) {
            m_paramSetCallback(id, value);
        }
        emit paramChanged(id, value);

        // Echo back
        sendParamValue(id, value, m_parameters.size(), 0);
    }
}

void MavlinkInterface::handleParamRequestRead(const MavlinkMessage& msg) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(msg.payload().constData());
    if (msg.payload().size() < 18) return;

    char paramId[17] = {0};
    std::memcpy(paramId, p, 16);
    int16_t paramIndex = *reinterpret_cast<const int16_t*>(p + 16);

    QString id(paramId);
    auto it = m_parameters.find(id);
    if (it != m_parameters.end()) {
        sendParamValue(id, it.value(), m_parameters.size(), 0);
    }
}

void MavlinkInterface::handleParamRequestList(const MavlinkMessage& msg) {
    sendParamList();
}

void MavlinkInterface::sendParamList() {
    int index = 0;
    for (auto it = m_parameters.begin(); it != m_parameters.end(); ++it, ++index) {
        sendParamValue(it.key(), it.value(), m_parameters.size(), index);
    }
}

void MavlinkInterface::handleSetMode(const MavlinkMessage& msg) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(msg.payload().constData());
    if (msg.payload().size() < 6) return;

    uint8_t targetSystem = p[0];
    uint8_t baseMode = p[1];
    uint32_t customMode = *reinterpret_cast<const uint32_t*>(p + 2);

    if (targetSystem != m_identity.systemId && targetSystem != 0) return;

    if (m_setModeCallback) {
        m_setModeCallback(baseMode, customMode);
    }
    emit modeChanged(baseMode, customMode);

    // Acknowledge
    sendCommandAck(static_cast<uint16_t>(MavlinkMsgId::SET_MODE), 0, 0, 0, msg.sysId(), msg.compId());
}

void MavlinkInterface::handleMissionItem(const MavlinkMessage& msg) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(msg.payload().constData());
    if (msg.payload().size() < 39) return;

    uint16_t seq = *reinterpret_cast<const uint16_t*>(p);
    uint8_t frame = p[2];
    uint16_t command = *reinterpret_cast<const uint16_t*>(p + 3);
    (void)p[5];  // current
    (void)p[6];  // autocontinue
    float params[7];
    std::memcpy(params, p + 7, 28);
    (void)*reinterpret_cast<const float*>(p + 35);  // x
    (void)*reinterpret_cast<const float*>(p + 39);  // y
    (void)*reinterpret_cast<const float*>(p + 43);  // z
    (void)p[47];  // missionType

    QVector<float> paramVec(params, params + 7);

    if (m_missionItemCallback) {
        m_missionItemCallback(seq, frame, command, paramVec);
    }
    emit missionItemReceived(seq, frame, command, paramVec);
}

void MavlinkInterface::handleMissionRequest(const MavlinkMessage& msg) {
    // Could implement mission upload handling
}

void MavlinkInterface::setParameter(const QString& name, float value) {
    m_parameters[name] = value;
    emit paramChanged(name, value);
}

float MavlinkInterface::getParameter(const QString& name) const {
    auto it = m_parameters.find(name);
    return (it != m_parameters.end()) ? it.value() : 0.0f;
}

void MavlinkInterface::requestParameterList() {
    // Send PARAM_REQUEST_LIST (not typically sent by autopilot)
}

void MavlinkInterface::requestParameter(const QString& name) {
    // Not implemented
}

void MavlinkInterface::startHeartbeat(int intervalMs) {
    if (!m_heartbeatTimer->isActive()) {
        m_heartbeatTimer->start(intervalMs);
        emit connectionStatusChanged(true);
    }
}

void MavlinkInterface::stopHeartbeat() {
    if (m_heartbeatTimer->isActive()) {
        m_heartbeatTimer->stop();
        emit connectionStatusChanged(false);
    }
}

void MavlinkInterface::setStreamRate(uint16_t streamId, uint16_t rateHz) {
    m_streamRates[streamId] = rateHz;
    // Could send DATA_STREAM_REQUEST message
}

} // namespace simulation
} // namespace picolab