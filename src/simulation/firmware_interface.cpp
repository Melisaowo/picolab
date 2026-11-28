#include "firmware_interface.h"
#include "mavlink_interface.h"
#include "physics_engine.h"
#include <QDebug>
#include <QDateTime>
#include <cmath>
#include <algorithm>

namespace picolab {
namespace simulation {

FirmwareInterface::FirmwareInterface(physics::PhysicsEngine* physicsEngine,
                                     MavlinkInterface* mavlinkInterface,
                                     QObject* parent)
    : QObject(parent),
      m_physicsEngine(physicsEngine),
      m_mavlinkInterface(mavlinkInterface) {

    // Control loop timer (400Hz = 2.5ms)
    m_controlTimer = new QTimer(this);
    m_controlTimer->setTimerType(Qt::PreciseTimer);
    connect(m_controlTimer, &QTimer::timeout, this, &FirmwareInterface::onControlLoop);

    // Telemetry timer (50Hz = 20ms)
    m_telemetryTimer = new QTimer(this);
    m_telemetryTimer->setTimerType(Qt::PreciseTimer);
    connect(m_telemetryTimer, &QTimer::timeout, this, &FirmwareInterface::onTelemetryLoop);

    // Connect MAVLink signals
    connect(m_mavlinkInterface, &MavlinkInterface::messageReceived,
            this, &FirmwareInterface::onMavlinkMessageReceived, Qt::DirectConnection);
    connect(m_mavlinkInterface, &MavlinkInterface::paramChanged,
            this, &FirmwareInterface::onParameterChanged, Qt::DirectConnection);

    // Initialize PID controllers with default parameters
    initializePidControllers();
}

FirmwareInterface::~FirmwareInterface() {
    stop();
}

void FirmwareInterface::start() {
    if (!m_controlTimer->isActive()) {
        m_controlTimer->start(2);    // ~400Hz (2.5ms)
        m_telemetryTimer->start(20); // 50Hz (20ms)
        qDebug() << "FirmwareInterface: Started (control: 400Hz, telemetry: 50Hz)";
    }
}

void FirmwareInterface::stop() {
    m_controlTimer->stop();
    m_telemetryTimer->stop();
    qDebug() << "FirmwareInterface: Stopped";
}

void FirmwareInterface::initializePidControllers() {
    // Rate controllers (inner loop) - high bandwidth
    m_rollRatePid.setGains(m_params.mcRollRateP, m_params.mcRollRateI, m_params.mcRollRateD);
    m_rollRatePid.setMaxOutput(1.0f);

    m_pitchRatePid.setGains(m_params.mcPitchRateP, m_params.mcPitchRateI, m_params.mcPitchRateD);
    m_pitchRatePid.setMaxOutput(1.0f);

    m_yawRatePid.setGains(m_params.mcYawRateP, m_params.mcYawRateI, m_params.mcYawRateD);
    m_yawRatePid.setMaxOutput(1.0f);

    // Attitude controllers (outer loop) - lower bandwidth
    m_rollPid.setGains(m_params.mcRollP, m_params.mcRollI, m_params.mcRollD);
    m_rollPid.setMaxOutput(1.0f);  // Output is rate setpoint (rad/s)

    m_pitchPid.setGains(m_params.mcPitchP, m_params.mcPitchI, m_params.mcPitchD);
    m_pitchPid.setMaxOutput(1.0f);

    m_yawPid.setGains(m_params.mcYawP, m_params.mcYawI, m_params.mcYawD);
    m_yawPid.setMaxOutput(1.0f);

    // Altitude controllers
    m_altitudePid.setGains(1.0f, 0.1f, 0.5f);
    m_altitudePid.setMaxOutput(2.0f);  // Output is velocity setpoint (m/s)

    m_velocityZPid.setGains(2.0f, 0.5f, 0.1f);
    m_velocityZPid.setMaxOutput(1.0f); // Output is throttle adjustment
}

void FirmwareInterface::updatePidFromParameters() {
    // Read parameters from MAVLink interface
    m_params.mcRollP = m_mavlinkInterface->getParameter("MC_ROLL_P");
    m_params.mcRollI = m_mavlinkInterface->getParameter("MC_ROLL_I");
    m_params.mcRollD = m_mavlinkInterface->getParameter("MC_ROLL_D");

    m_params.mcPitchP = m_mavlinkInterface->getParameter("MC_PITCH_P");
    m_params.mcPitchI = m_mavlinkInterface->getParameter("MC_PITCH_I");
    m_params.mcPitchD = m_mavlinkInterface->getParameter("MC_PITCH_D");

    m_params.mcYawP = m_mavlinkInterface->getParameter("MC_YAW_P");
    m_params.mcYawI = m_mavlinkInterface->getParameter("MC_YAW_I");
    m_params.mcYawD = m_mavlinkInterface->getParameter("MC_YAW_D");

    m_params.mcRollRateP = m_mavlinkInterface->getParameter("MC_ROLLRATE_P");
    m_params.mcRollRateI = m_mavlinkInterface->getParameter("MC_ROLLRATE_I");
    m_params.mcRollRateD = m_mavlinkInterface->getParameter("MC_ROLLRATE_D");

    m_params.mcPitchRateP = m_mavlinkInterface->getParameter("MC_PITCHRATE_P");
    m_params.mcPitchRateI = m_mavlinkInterface->getParameter("MC_PITCHRATE_I");
    m_params.mcPitchRateD = m_mavlinkInterface->getParameter("MC_PITCHRATE_D");

    m_params.mcYawRateP = m_mavlinkInterface->getParameter("MC_YAWRATE_P");
    m_params.mcYawRateI = m_mavlinkInterface->getParameter("MC_YAWRATE_I");
    m_params.mcYawRateD = m_mavlinkInterface->getParameter("MC_YAWRATE_D");

    m_params.mpcThrHover = m_mavlinkInterface->getParameter("MPC_THR_HOVER");
    m_params.mpcThrMin = m_mavlinkInterface->getParameter("MPC_THR_MIN");
    m_params.mpcThrMax = m_mavlinkInterface->getParameter("MPC_THR_MAX");

    // Reinitialize PID controllers
    initializePidControllers();

    qDebug() << "FirmwareInterface: PID parameters updated from MAVLink";
}

void FirmwareInterface::setTargetAttitude(float roll, float pitch, float yawRate) {
    m_targetRoll = roll;
    m_targetPitch = pitch;
    m_targetYawRate = yawRate;
}

void FirmwareInterface::setTargetAltitude(float altitude) {
    m_targetAltitude = altitude;
}

void FirmwareInterface::setThrottle(float throttle) {
    m_throttle = std::clamp(throttle, 0.0f, 1.0f);
}

void FirmwareInterface::setArmed(bool armed) {
    if (m_armed == armed) return;
    m_armed = armed;
    if (!armed) {
        m_motorCommands.fill(0.0f);
    }
    emit armedChanged(m_armed);
}

void FirmwareInterface::setFlightMode(FlightMode mode) {
    if (m_flightMode == mode) return;
    m_flightMode = mode;
    emit flightModeChanged(m_flightMode);
}

void FirmwareInterface::setTimeScale(double scale) {
    m_timeScale = std::clamp(scale, 0.05, 10.0);
}

void FirmwareInterface::onControlLoop() {
    // Get physics state
    auto state = m_physicsEngine->state();
    double dt = m_timeScale / 400.0; // 400Hz time slice (scaled by sim speed)

    // Process RC input
    processRcInput();

    // Run PID control
    runPidControl(dt);

    // Mix motor outputs
    mixMotorOutputs();

    // Send motor commands to physics engine
    physics::ControlInputs inputs;
    for (int i = 0; i < 4; ++i) {
        inputs.motorCmds[i] = m_motorCommands[i];
    }
    inputs.dt = dt;

    m_physicsEngine->step(dt, inputs);

    // Emit motor commands for visualization
    emit motorCommandsChanged(m_motorCommands);
}

void FirmwareInterface::processRcInput() {
    // Check if RC data is recent (within 500ms)
    uint64_t now = QDateTime::currentMSecsSinceEpoch() * 1000;
    if (now - m_rcTimestamp > 500000) {
        m_rcConnected = false;
    }

    if (m_rcConnected && m_armed) {
        // Convert RC to targets based on flight mode
        switch (m_flightMode) {
            case FlightMode::MANUAL:
                // Direct passthrough
                m_targetRoll = m_rcRoll * 0.5f;      // +/- 0.5 rad (~28 deg)
                m_targetPitch = m_rcPitch * 0.5f;
                m_targetYawRate = m_rcYaw * 3.0f;    // +/- 3 rad/s
                m_throttle = m_rcThrottle;
                break;

            case FlightMode::STABILIZE:
                // Angle mode: RC commands angles
                m_targetRoll = m_rcRoll * 0.5f;
                m_targetPitch = m_rcPitch * 0.5f;
                m_targetYawRate = m_rcYaw * 3.0f;
                m_throttle = m_rcThrottle;
                break;

            case FlightMode::ALTITUDE_HOLD:
                // RC commands angles, throttle holds altitude
                m_targetRoll = m_rcRoll * 0.5f;
                m_targetPitch = m_rcPitch * 0.5f;
                m_targetYawRate = m_rcYaw * 3.0f;
                // Throttle handled by altitude PID
                break;

            case FlightMode::POSITION_HOLD:
                // Position hold - not fully implemented
                m_targetRoll = 0;
                m_targetPitch = 0;
                m_targetYawRate = 0;
                break;

            default:
                break;
        }
    }
}

void FirmwareInterface::runPidControl(double dt) {
    auto state = m_physicsEngine->state();
    auto imu = m_physicsEngine->getImuReading();

    // Current attitude (Euler angles)
    QVector3D euler = state.orientation.toEulerAngles();
    float currentRoll = euler.x();
    float currentPitch = euler.y();
    float currentYaw = euler.z();

    // Current angular rates (from IMU gyro)
    float currentRollRate = imu.gyro.x();
    float currentPitchRate = imu.gyro.y();
    float currentYawRate = imu.gyro.z();

    // Outer loop: Attitude PID -> rate setpoints
    float rollRateSp = 0.0f;
    float pitchRateSp = 0.0f;
    float yawRateSp = 0.0f;

    if (m_flightMode == FlightMode::STABILIZE || m_flightMode == FlightMode::ALTITUDE_HOLD) {
        rollRateSp = m_rollPid.update(m_targetRoll - currentRoll, dt);
        pitchRateSp = m_pitchPid.update(m_targetPitch - currentPitch, dt);
        yawRateSp = m_yawPid.update(m_targetYawRate - currentYawRate, dt);
    } else {
        // Rate mode: direct rate commands
        rollRateSp = m_targetRoll;
        pitchRateSp = m_targetPitch;
        yawRateSp = m_targetYawRate;
    }

    // Inner loop: Rate PID -> motor mixing
    float rollOutput = m_rollRatePid.update(rollRateSp - currentRollRate, dt);
    float pitchOutput = m_pitchRatePid.update(pitchRateSp - currentPitchRate, dt);
    float yawOutput = m_yawRatePid.update(yawRateSp - currentYawRate, dt);

    // Altitude control (for altitude hold mode)
    float throttleOutput = m_throttle;
    if (m_flightMode == FlightMode::ALTITUDE_HOLD && m_armed) {
        // Outer altitude loop -> velocity setpoint
        float altitudeError = m_targetAltitude - state.position.z(); // NED: z is down
        float velZSp = m_altitudePid.update(altitudeError, dt);

        // Inner velocity loop -> throttle adjustment
        float currentVelZ = -state.velocity.z(); // NED: down is positive
        float throttleAdj = m_velocityZPid.update(velZSp - currentVelZ, dt);

        throttleOutput = std::clamp(m_params.mpcThrHover + throttleAdj,
                                   m_params.mpcThrMin, m_params.mpcThrMax);
    }

    // Store for mixing
    m_motorCommands[0] = throttleOutput + rollOutput - pitchOutput + yawOutput; // M1: front-right (CCW)
    m_motorCommands[1] = throttleOutput - rollOutput - pitchOutput - yawOutput; // M2: rear-right (CW)
    m_motorCommands[2] = throttleOutput - rollOutput + pitchOutput + yawOutput; // M3: rear-left (CCW)
    m_motorCommands[3] = throttleOutput + rollOutput + pitchOutput - yawOutput; // M4: front-left (CW)

    // Normalize if any motor exceeds limits
    float maxCmd = 0.0f;
    for (float cmd : m_motorCommands) {
        maxCmd = std::max(maxCmd, std::abs(cmd));
    }
    if (maxCmd > 1.0f) {
        for (float& cmd : m_motorCommands) {
            cmd /= maxCmd;
        }
    }

    // Apply min/max limits
    for (float& cmd : m_motorCommands) {
        cmd = std::clamp(cmd, 0.0f, 1.0f);
    }

    // Disarm safety: zero motors if not armed
    if (!m_armed) {
        m_motorCommands.fill(0.0f);
        // Reset PID integrals on disarm
        m_rollRatePid.reset();
        m_pitchRatePid.reset();
        m_yawRatePid.reset();
        m_rollPid.reset();
        m_pitchPid.reset();
        m_yawPid.reset();
        m_altitudePid.reset();
        m_velocityZPid.reset();
    }
}

void FirmwareInterface::mixMotorOutputs() {
    // Already mixed in runPidControl, this is a placeholder for more complex mixing
    // (e.g., hexacopter, octocopter, custom frame geometries)
}

void FirmwareInterface::onTelemetryLoop() {
    sendTelemetry();
}

void FirmwareInterface::sendTelemetry() {
    auto state = m_physicsEngine->state();
    auto imu = m_physicsEngine->getImuReading();
    auto battery = m_physicsEngine->getBatteryState();
    auto motorRpms = m_physicsEngine->getMotorRpms();
    double timeBootMs = state.time * 1000.0;

    // Send attitude (50Hz)
    m_mavlinkInterface->sendAttitude(state.orientation, state.angularVelocity, timeBootMs);
    m_mavlinkInterface->sendAttitudeQuaternion(state.orientation, state.angularVelocity, timeBootMs);

    // Send position (50Hz)
    m_mavlinkInterface->sendLocalPositionNed(state.position, state.velocity, timeBootMs);

    // Send IMU (50Hz)
    m_mavlinkInterface->sendHighresImu(imu.accel, imu.gyro, imu.mag,
                                       101325, 0, 0, imu.temperature, state.time * 1e6);

    // Send battery (10Hz - every 5th loop)
    static int batteryCounter = 0;
    if (++batteryCounter >= 5) {
        batteryCounter = 0;
        m_mavlinkInterface->sendBatteryStatus(battery.voltage, battery.current, battery.soc,
                                             battery.temperature, 0, 0, 4);
    }

    // Send servo/motor outputs (50Hz)
    std::array<uint16_t, 16> servos{};
    for (int i = 0; i < 4; ++i) {
        servos[i] = static_cast<uint16_t>(1000 + m_motorCommands[i] * 1000); // 1000-2000us
    }
    m_mavlinkInterface->sendServoOutputRaw(servos, state.time * 1e6);

    // Send RC channels (if connected)
    if (m_rcConnected) {
        std::array<uint16_t, 18> channels{};
        channels[0] = static_cast<uint16_t>(1500 + m_rcRoll * 500);
        channels[1] = static_cast<uint16_t>(1500 + m_rcPitch * 500);
        channels[2] = static_cast<uint16_t>(1000 + m_rcThrottle * 1000);
        channels[3] = static_cast<uint16_t>(1500 + m_rcYaw * 500);
        for (int i = 4; i < 18; ++i) channels[i] = 1500;
        m_mavlinkInterface->sendRcChannels(channels, 255);
    }

    // Send VFR_HUD (10Hz)
    static int hudCounter = 0;
    if (++hudCounter >= 5) {
        hudCounter = 0;
        float airspeed = std::sqrt(state.velocity.x() * state.velocity.x() + state.velocity.y() * state.velocity.y());
        float groundspeed = airspeed; // No wind simulation
        float heading = state.orientation.toEulerAngles().z() * 180.0f / M_PI;
        m_mavlinkInterface->sendVfrHud(airspeed, groundspeed, heading,
                                      static_cast<uint16_t>(m_throttle * 100),
                                      -state.position.z(), // altitude (positive up)
                                      state.velocity.z());
    }

    // Send SYS_STATUS (1Hz)
    static int sysCounter = 0;
    if (++sysCounter >= 50) {
        sysCounter = 0;
        m_mavlinkInterface->sendSysStatus(1, 1, 1, 100,
                                         static_cast<uint16_t>(battery.voltage * 1000),
                                         static_cast<int16_t>(battery.current * 1000),
                                         static_cast<int16_t>(battery.soc * 100),
                                         0, 0, 0, 0, 0, 0);
    }
}

void FirmwareInterface::onMavlinkMessageReceived(const MavlinkMessage& msg) {
    qDebug() << "FirmwareInterface: Received message ID" << msg.msgId();
    switch (static_cast<MavlinkMsgId>(msg.msgId())) {
        case MavlinkMsgId::COMMAND_LONG:
            handleCommandLong(msg);
            break;
        case MavlinkMsgId::SET_MODE:
            handleSetMode(msg);
            break;
        case MavlinkMsgId::PARAM_SET:
            handleParamSet(msg);
            break;
        case MavlinkMsgId::RC_CHANNELS:
            // Handle RC input
            {
                const uint8_t* p = reinterpret_cast<const uint8_t*>(msg.payload().constData());
                if (msg.payload().size() >= 36) {
                    // Skip time_boot_ms (4 bytes) + chancount (1) + rssi (1)
                    const uint16_t* ch = reinterpret_cast<const uint16_t*>(p + 6);
                    m_rcRoll = (ch[0] - 1500.0f) / 500.0f;
                    m_rcPitch = (ch[1] - 1500.0f) / 500.0f;
                    m_rcThrottle = (ch[2] - 1000.0f) / 1000.0f;
                    m_rcYaw = (ch[3] - 1500.0f) / 500.0f;
                    m_rcTimestamp = QDateTime::currentMSecsSinceEpoch() * 1000;
                    m_rcConnected = true;
                }
            }
            break;
        default:
            break;
    }
}

void FirmwareInterface::handleCommandLong(const MavlinkMessage& msg) {
    qDebug() << "FirmwareInterface: handleCommandLong called";
    const uint8_t* p = reinterpret_cast<const uint8_t*>(msg.payload().constData());
    if (msg.payload().size() < 33) {
        qDebug() << "FirmwareInterface: Payload too small:" << msg.payload().size();
        return;
    }

    uint16_t command = *reinterpret_cast<const uint16_t*>(p);
    float params[7];
    std::memcpy(params, p + 2, 28);

    uint8_t targetSystem = p[30];
    uint8_t targetComponent = p[31];

    qDebug() << "FirmwareInterface: command:" << command << "targetSystem:" << targetSystem << "targetComponent:" << targetComponent;
    qDebug() << "FirmwareInterface: param0:" << params[0] << "armed:" << m_armed;

    // Only handle if addressed to us
    if (targetSystem != m_mavlinkInterface->identity().systemId && targetSystem != 0) {
        qDebug() << "FirmwareInterface: Wrong target system";
        return;
    }
    if (targetComponent != m_mavlinkInterface->identity().componentId && targetComponent != 0) {
        qDebug() << "FirmwareInterface: Wrong target component";
        return;
    }

    // Arm/disarm (MAV_CMD_COMPONENT_ARM_DISARM = 400)
    if (command == 400) {
        float armParam = params[0];
        if (armParam == 1.0f && !m_armed) {
            m_armed = true;
            m_targetAltitude = m_physicsEngine->state().position.z(); // Hold current altitude
            emit armedChanged(true);
            qDebug() << "FirmwareInterface: ARMED";
        } else if (armParam == 0.0f && m_armed) {
            m_armed = false;
            emit armedChanged(false);
            qDebug() << "FirmwareInterface: DISARMED";
        }
        // Acknowledge
        m_mavlinkInterface->sendCommandAck(command, 0, 0, 0, msg.sysId(), msg.compId());
    }
    // Takeoff (MAV_CMD_NAV_TAKEOFF = 22)
    else if (command == 22) {
        if (m_armed) {
            m_targetAltitude = m_physicsEngine->state().position.z() - params[6]; // Altitude (positive up)
            m_flightMode = FlightMode::ALTITUDE_HOLD;
            emit flightModeChanged(m_flightMode);
        }
        m_mavlinkInterface->sendCommandAck(command, 0, 0, 0, msg.sysId(), msg.compId());
    }
    // Land (MAV_CMD_NAV_LAND = 21)
    else if (command == 21) {
        m_flightMode = FlightMode::ALTITUDE_HOLD;
        m_targetAltitude = m_physicsEngine->state().position.z(); // Current altitude
        emit flightModeChanged(m_flightMode);
        m_mavlinkInterface->sendCommandAck(command, 0, 0, 0, msg.sysId(), msg.compId());
    }
    // Return to launch (MAV_CMD_NAV_RETURN_TO_LAUNCH = 20)
    else if (command == 20) {
        m_flightMode = FlightMode::RTL;
        emit flightModeChanged(m_flightMode);
        m_mavlinkInterface->sendCommandAck(command, 0, 0, 0, msg.sysId(), msg.compId());
    }
    // Set mode (MAV_CMD_DO_SET_MODE = 176)
    else if (command == 176) {
        // Params: base_mode, custom_mode
        m_mavlinkInterface->sendCommandAck(command, 0, 0, 0, msg.sysId(), msg.compId());
    }
    else {
        m_mavlinkInterface->sendCommandAck(command, 1, 0, 0, msg.sysId(), msg.compId()); // Unsupported
    }
}

void FirmwareInterface::handleSetMode(const MavlinkMessage& msg) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(msg.payload().constData());
    if (msg.payload().size() < 6) return;

    uint8_t baseMode = p[1];
    uint32_t customMode = *reinterpret_cast<const uint32_t*>(p + 2);

    // Decode custom mode (PX4 style)
    FlightMode newMode = FlightMode::MANUAL;
    uint8_t mainMode = (customMode >> 24) & 0xFF;

    switch (mainMode) {
        case 0: newMode = FlightMode::MANUAL; break;
        case 2: newMode = FlightMode::STABILIZE; break;
        case 4: newMode = FlightMode::ALTITUDE_HOLD; break;
        case 5: newMode = FlightMode::POSITION_HOLD; break;
        case 10: newMode = FlightMode::AUTO; break;
        case 12: newMode = FlightMode::RTL; break;
    }

    if (newMode != m_flightMode) {
        m_flightMode = newMode;
        emit flightModeChanged(m_flightMode);
        qDebug() << "FirmwareInterface: Mode changed to" << static_cast<int>(m_flightMode);
    }

    // Acknowledge
    m_mavlinkInterface->sendCommandAck(static_cast<uint16_t>(MavlinkMsgId::SET_MODE), 0, 0, 0, msg.sysId(), msg.compId());
}

void FirmwareInterface::handleParamSet(const MavlinkMessage& msg) {
    // Parameter update is handled via onParameterChanged signal
    // Just acknowledge
    const uint8_t* p = reinterpret_cast<const uint8_t*>(msg.payload().constData());
    if (msg.payload().size() < 28) return;

    char paramId[17] = {0};
    std::memcpy(paramId, p, 16);
    QString id(paramId);

    qDebug() << "FirmwareInterface: Parameter set" << id;
    m_mavlinkInterface->sendCommandAck(static_cast<uint16_t>(MavlinkMsgId::PARAM_SET), 0, 0, 0, msg.sysId(), msg.compId());
}

void FirmwareInterface::onParameterChanged(const QString& name, float value) {
    qDebug() << "FirmwareInterface: Parameter changed" << name << "=" << value;
    updatePidFromParameters();
}

} // namespace simulation
} // namespace picolab