#pragma once

#include "physics_engine.h"
#include "mavlink_interface.h"
#include <QObject>
#include <QTimer>
#include <QMutex>

namespace picolab {
namespace simulation {

// Forward declaration
class FirmwareInterface;

/**
 * Simple PID controller for attitude control
 */
class PidController {
public:
    PidController(float kp = 0, float ki = 0, float kd = 0, float maxOutput = 1.0f)
        : m_kp(kp), m_ki(ki), m_kd(kd), m_maxOutput(maxOutput), m_integral(0), m_prevError(0) {}

    void setGains(float kp, float ki, float kd) {
        m_kp = kp;
        m_ki = ki;
        m_kd = kd;
    }

    void setMaxOutput(float max) { m_maxOutput = max; }
    void reset() { m_integral = 0; m_prevError = 0; }

    float update(float error, float dt) {
        m_integral += error * dt;
        m_integral = std::clamp(m_integral, -m_maxOutput / (m_ki + 1e-6f), m_maxOutput / (m_ki + 1e-6f));
        float derivative = (error - m_prevError) / dt;
        m_prevError = error;

        float output = m_kp * error + m_ki * m_integral + m_kd * derivative;
        return std::clamp(output, -m_maxOutput, m_maxOutput);
    }

private:
    float m_kp, m_ki, m_kd;
    float m_maxOutput;
    float m_integral;
    float m_prevError;
};

/**
 * Firmware Interface - bridges PhysicsEngine with MAVLink
 *
 * This simulates a flight controller firmware that:
 * 1. Receives MAVLink commands (RC, mode changes, parameters)
 * 2. Runs PID control loop at 400Hz
 * 3. Sends telemetry via MAVLink at 50Hz
 * 4. Outputs motor commands to PhysicsEngine
 */
class FirmwareInterface : public QObject {
    Q_OBJECT
public:
    enum class FlightMode {
        MANUAL = 0,
        STABILIZE = 1,
        ALTITUDE_HOLD = 2,
        POSITION_HOLD = 3,
        AUTO = 4,
        RTL = 5
    };

    explicit FirmwareInterface(physics::PhysicsEngine* physicsEngine, MavlinkInterface* mavlinkInterface, QObject* parent = nullptr);
    ~FirmwareInterface() override;

    void start();
    void stop();

    // Configure PID gains from MAVLink parameters
    void updatePidFromParameters();

    // Set target values (from RC or mission)
    void setTargetAttitude(float roll, float pitch, float yawRate);
    void setTargetAltitude(float altitude);
    void setThrottle(float throttle);

    // Direct control conveniences for the example simulation. A real ground
    // station reaches these states through MAVLink commands; these exist so
    // the example can be driven from PicoLab's Emulate menu.
    void setArmed(bool armed);
    void setFlightMode(FlightMode mode);
    void setTimeScale(double scale); // 1.0 = real time

    // Current state accessors
    FlightMode flightMode() const { return m_flightMode; }
    bool armed() const { return m_armed; }

signals:
    void motorCommandsChanged(const std::array<float, 4>& commands);
    void flightModeChanged(FlightMode mode);
    void armedChanged(bool armed);
    void telemetrySent(const QByteArray& mavlinkData);

private slots:
    void onControlLoop();      // 400Hz - PID control
    void onTelemetryLoop();    // 50Hz - MAVLink telemetry
    void onMavlinkMessageReceived(const MavlinkMessage& msg);
    void onParameterChanged(const QString& name, float value);

private:
    void initializePidControllers();
    void processRcInput();
    void runPidControl(double dt);
    void mixMotorOutputs();
    void sendTelemetry();
    void handleCommandLong(const MavlinkMessage& msg);
    void handleSetMode(const MavlinkMessage& msg);
    void handleParamSet(const MavlinkMessage& msg);

    physics::PhysicsEngine* m_physicsEngine = nullptr;
    MavlinkInterface* m_mavlinkInterface = nullptr;

    // Timers
    QTimer* m_controlTimer = nullptr;    // 400Hz
    QTimer* m_telemetryTimer = nullptr;  // 50Hz

    // Flight state
    FlightMode m_flightMode = FlightMode::MANUAL;
    bool m_armed = false;
    bool m_rcConnected = false;
    double m_timeScale = 1.0;

    // RC input (normalized -1..1)
    float m_rcRoll = 0.0f;
    float m_rcPitch = 0.0f;
    float m_rcThrottle = 0.0f;
    float m_rcYaw = 0.0f;
    uint64_t m_rcTimestamp = 0;

    // Target values
    float m_targetRoll = 0.0f;
    float m_targetPitch = 0.0f;
    float m_targetYawRate = 0.0f;
    float m_targetAltitude = 0.0f;
    float m_throttle = 0.0f;

    // PID controllers
    PidController m_rollRatePid;
    PidController m_pitchRatePid;
    PidController m_yawRatePid;
    PidController m_rollPid;
    PidController m_pitchPid;
    PidController m_yawPid;
    PidController m_altitudePid;
    PidController m_velocityZPid;

    // Motor outputs
    std::array<float, 4> m_motorCommands{0, 0, 0, 0};

    // Parameter cache
    struct PidParams {
        float mcRollP = 6.0f;
        float mcRollI = 0.05f;
        float mcRollD = 0.0f;
        float mcPitchP = 6.0f;
        float mcPitchI = 0.05f;
        float mcPitchD = 0.0f;
        float mcYawP = 2.8f;
        float mcYawI = 0.05f;
        float mcYawD = 0.0f;
        float mcRollRateP = 0.15f;
        float mcRollRateI = 0.1f;
        float mcRollRateD = 0.002f;
        float mcPitchRateP = 0.15f;
        float mcPitchRateI = 0.1f;
        float mcPitchRateD = 0.002f;
        float mcYawRateP = 0.2f;
        float mcYawRateI = 0.05f;
        float mcYawRateD = 0.0f;
        float mpcThrHover = 0.5f;
        float mpcThrMin = 0.1f;
        float mpcThrMax = 1.0f;
    } m_params;

    QMutex m_mutex;
};

} // namespace simulation
} // namespace picolab