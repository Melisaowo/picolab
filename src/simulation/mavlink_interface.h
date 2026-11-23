#pragma once

#include <QObject>
#include <QByteArray>
#include <QTimer>
#include <QMap>
#include <QVector3D>
#include <QQuaternion>
#include <cstdint>
#include <array>
#include <functional>

namespace picolab {
namespace simulation {

// MAVLink message IDs (subset relevant for quadcopter)
enum class MavlinkMsgId : uint16_t {
    HEARTBEAT = 0,
    SYS_STATUS = 1,
    SYSTEM_TIME = 2,
    ATTITUDE = 30,
    ATTITUDE_QUATERNION = 31,
    LOCAL_POSITION_NED = 32,
    GLOBAL_POSITION_INT = 33,
    RC_CHANNELS_RAW = 35,
    RC_CHANNELS = 65,
    SERVO_OUTPUT_RAW = 36,
    MISSION_ITEM = 39,
    MISSION_REQUEST = 40,
    MISSION_SET_CURRENT = 41,
    MISSION_CURRENT = 42,
    MISSION_ITEM_REACHED = 46,
    MISSION_ACK = 47,
    GPS_RAW_INT = 24,
    GPS_STATUS = 25,
    VFR_HUD = 74,
    COMMAND_ACK = 77,
    COMMAND_LONG = 76,
    PARAM_REQUEST_READ = 20,
    PARAM_REQUEST_LIST = 21,
    PARAM_VALUE = 22,
    PARAM_SET = 23,
    SCALED_IMU = 26,
    SCALED_IMU2 = 29,
    SCALED_IMU3 = 105,
    RAW_IMU = 27,
    BATTERY_STATUS = 147,
    AUTOPILOT_VERSION = 148,
    LANDING_TARGET = 149,
    SET_MODE = 11,
    SET_POSITION_TARGET_LOCAL_NED = 84,
    SET_POSITION_TARGET_GLOBAL_INT = 86,
    SET_ATTITUDE_TARGET = 82,
    ESC_TELEMETRY_1_TO_4 = 11000,
    ESC_TELEMETRY_5_TO_8 = 11001,
    WIND = 168,
    VIBRATION = 241,
    HIGHRES_IMU = 105,
    OPTICAL_FLOW_RAD = 166,
    DISTANCE_SENSOR = 132,
    TERRAIN_REQUEST = 184,
    TERRAIN_DATA = 185,
    TERRAIN_CHECK = 186,
    TERRAIN_REPORT = 187,
    SCALED_PRESSURE = 29,
    SENSOR_OFFSETS = 317,
    MEMINFO = 152,
    SYSTEM_STATE = 48,
    MEMORY_VECT = 49,
    DEBUG = 254,
    DEBUG_VECT = 255,
    NAMED_VALUE_FLOAT = 253,
    NAMED_VALUE_INT = 252,
    STATUSTEXT = 253
};

// MAVLink system/component IDs
struct MavlinkIdentity {
    uint8_t systemId = 1;
    uint8_t componentId = 1;  // MAV_COMP_ID_AUTOPILOT1
};

// MAVLink message header (v2)
struct MavlinkHeader {
    uint8_t magic = 0xFD;  // MAVLink v2
    uint8_t len = 0;
    uint8_t incompatFlags = 0;
    uint8_t compatFlags = 0;
    uint8_t seq = 0;
    uint8_t sysId = 1;
    uint8_t compId = 1;
    uint32_t msgId = 0;
};

// MAVLink v1 message header
struct MavlinkV1Header {
    uint8_t magic = 0xFE;
    uint8_t len = 0;
    uint8_t seq = 0;
    uint8_t sysId = 1;
    uint8_t compId = 1;
    uint8_t msgId = 0;
};

// Forward declarations for message structures
struct MavlinkHeartbeat;
struct MavlinkSysStatus;
struct MavlinkAttitude;
struct MavlinkAttitudeQuaternion;
struct MavlinkLocalPositionNed;
struct MavlinkGlobalPositionInt;
struct MavlinkRcChannels;
struct MavlinkServoOutputRaw;
struct MavlinkCommandLong;
struct MavlinkCommandAck;
struct MavlinkParamValue;
struct MavlinkParamSet;
struct MavlinkBatteryStatus;
struct MavlinkHighresImu;
struct MavlinkScaledImu;
struct MavlinkVfrHud;
struct MavlinkStatustext;

// Generic MAVLink message container
class MavlinkMessage {
public:
    MavlinkMessage() = default;
    MavlinkMessage(uint32_t msgId, const QByteArray& payload);

    uint32_t msgId() const { return m_msgId; }
    const QByteArray& payload() const { return m_payload; }
    uint8_t seq() const { return m_seq; }
    uint8_t sysId() const { return m_sysId; }
    uint8_t compId() const { return m_compId; }

    void setSeq(uint8_t seq) { m_seq = seq; }
    void setSysId(uint8_t id) { m_sysId = id; }
    void setCompId(uint8_t id) { m_compId = id; }

    // Serialize to wire format (MAVLink v2)
    QByteArray serialize(const MavlinkIdentity& identity, uint8_t& seq) const;

    // Parse from wire format
    static bool parse(const QByteArray& data, MavlinkMessage& msg, bool v2 = true);

    // CRC calculation
    static uint16_t crcCalculate(const uint8_t* data, uint16_t length, uint8_t crcExtra);
    static uint16_t crcExtra(uint32_t msgId);

private:
    uint32_t m_msgId = 0;
    QByteArray m_payload;
    uint8_t m_seq = 0;
    uint8_t m_sysId = 1;
    uint8_t m_compId = 1;
};

// MAVLink interface for FC communication
class MavlinkInterface : public QObject {
    Q_OBJECT
public:
    explicit MavlinkInterface(QObject* parent = nullptr);
    ~MavlinkInterface() override;

    // Connection management
    void setIdentity(const MavlinkIdentity& identity);
    MavlinkIdentity identity() const;

    // Message sending
    void sendHeartbeat(uint8_t type = 2, uint8_t autopilot = 3, uint8_t baseMode = 0, uint32_t customMode = 0, uint8_t systemStatus = 4);
    void sendAttitude(const QQuaternion& orientation, const QVector3D& angularVelocity, double timeBootMs);
    void sendAttitudeQuaternion(const QQuaternion& orientation, const QVector3D& angularVelocity, double timeBootMs);
    void sendLocalPositionNed(const QVector3D& position, const QVector3D& velocity, double timeBootMs);
    void sendGlobalPositionInt(double lat, double lon, double alt, double relativeAlt,
                               const QVector3D& velocity, const QVector3D& hdg, double timeBootMs);
    void sendRcChannels(const std::array<uint16_t, 18>& channels, uint8_t rssi = 255);
    void sendServoOutputRaw(const std::array<uint16_t, 16>& servos, uint32_t timeUs);
    void sendHighresImu(const QVector3D& accel, const QVector3D& gyro, const QVector3D& mag,
                        double absPressure, double diffPressure, double pressureAlt, double temperature, uint64_t timeUs);
    void sendScaledImu(const QVector3D& accel, const QVector3D& gyro, const QVector3D& mag,
                       uint16_t temperature, uint64_t timeUs);
    void sendBatteryStatus(double voltage, double current, double remaining, double temperature,
                           uint32_t consumed, uint32_t capacity, uint8_t cellCount = 4);
    void sendVfrHud(double airspeed, double groundspeed, double heading, uint16_t throttle,
                    double alt, double climb);
    void sendSysStatus(uint32_t onboardControlSensorsPresent, uint32_t onboardControlSensorsEnabled,
                       uint32_t onboardControlSensorsHealth, uint16_t load, uint16_t voltageBattery,
                       int16_t currentBattery, int16_t batteryRemaining, int16_t dropRateComm,
                       uint16_t errorsComm, uint16_t errorsCount1, uint16_t errorsCount2,
                       uint16_t errorsCount3, uint16_t errorsCount4);
    void sendCommandAck(uint16_t command, uint8_t result, uint8_t progress = 0, int32_t resultParam = 0,
                        uint8_t targetSystem = 0, uint8_t targetComponent = 0);
    void sendParamValue(const QString& paramId, float paramValue, uint16_t paramCount, uint16_t paramIndex);
    void sendStatustext(uint8_t severity, const QString& text);

    // Message receiving
    void processBytes(const QByteArray& data);
    void processMessage(const MavlinkMessage& msg);

    // Callbacks for incoming messages
    using CommandCallback = std::function<void(uint16_t command, const QVector<float>& params)>;
    using ParamSetCallback = std::function<void(const QString& paramId, float value)>;
    using SetModeCallback = std::function<void(uint8_t baseMode, uint32_t customMode)>;
    using MissionItemCallback = std::function<void(uint16_t seq, uint8_t frame, uint16_t command,
                                                   const QVector<float>& params)>;

    void setCommandCallback(CommandCallback cb) { m_commandCallback = cb; }
    void setParamSetCallback(ParamSetCallback cb) { m_paramSetCallback = cb; }
    void setSetModeCallback(SetModeCallback cb) { m_setModeCallback = cb; }
    void setMissionItemCallback(MissionItemCallback cb) { m_missionItemCallback = cb; }

    // Parameter management (for PID tuning)
    void setParameter(const QString& name, float value);
    float getParameter(const QString& name) const;
    void requestParameterList();
    void requestParameter(const QString& name);

    // Heartbeat timer
    void startHeartbeat(int intervalMs = 1000);
    void stopHeartbeat();

    // Stream rates (Hz)
    void setStreamRate(uint16_t streamId, uint16_t rateHz);

signals:
    void messageReady(const QByteArray& data);
    void messageReceived(const MavlinkMessage& msg);
    void commandReceived(uint16_t command, const QVector<float>& params);
    void paramChanged(const QString& name, float value);
    void modeChanged(uint8_t baseMode, uint32_t customMode);
    void missionItemReceived(uint16_t seq, uint8_t frame, uint16_t command, const QVector<float>& params);
    void connectionStatusChanged(bool connected);

private:
    MavlinkIdentity m_identity;
    uint8_t m_txSeq = 0;
    uint8_t m_rxSeq = 0;
    QTimer* m_heartbeatTimer = nullptr;

    QMap<QString, float> m_parameters;
    QMap<uint16_t, uint16_t> m_streamRates;

    // Callbacks
    CommandCallback m_commandCallback;
    ParamSetCallback m_paramSetCallback;
    SetModeCallback m_setModeCallback;
    MissionItemCallback m_missionItemCallback;

    // Parsing state
    bool m_parseV2 = true;
    QByteArray m_rxBuffer;

    void handleCommandLong(const MavlinkMessage& msg);
    void handleParamSet(const MavlinkMessage& msg);
    void handleParamRequestRead(const MavlinkMessage& msg);
    void handleParamRequestList(const MavlinkMessage& msg);
    void handleSetMode(const MavlinkMessage& msg);
    void handleMissionItem(const MavlinkMessage& msg);
    void handleMissionRequest(const MavlinkMessage& msg);
    void sendParamList();
};

} // namespace simulation
} // namespace picolab