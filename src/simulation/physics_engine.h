#pragma once

#include <QObject>
#include <QVector3D>
#include <QQuaternion>
#include <QMatrix3x3>
#include <chrono>
#include <random>
#include <array>

namespace picolab {
namespace physics {

// 6-DOF state vector
struct State {
    // Position in world frame (NED: North-East-Down)
    QVector3D position{0, 0, 0};       // meters

    // Velocity in body frame
    QVector3D velocity{0, 0, 0};       // m/s

    // Orientation as quaternion (body to world)
    QQuaternion orientation{1, 0, 0, 0};

    // Angular velocity in body frame
    QVector3D angularVelocity{0, 0, 0}; // rad/s

    // Time
    double time = 0.0;                  // seconds

    // Reset to initial state
    void reset() {
        position = {0, 0, 0};
        velocity = {0, 0, 0};
        orientation = {1, 0, 0, 0};
        angularVelocity = {0, 0, 0};
        time = 0.0;
    }
};

// Control inputs
struct ControlInputs {
    // Motor commands (0.0 to 1.0) for 4 motors
    double motorCmds[4] = {0, 0, 0, 0};

    // Time step
    double dt = 0.001;  // 1 kHz default
};

// Physical parameters
struct QuadcopterParams {
    // Mass properties
    double mass = 0.5;              // kg
    QMatrix3x3 inertia;             // kg·m² (body frame)

    // Motor/propeller
    double motorKv = 1950;          // RPM/V
    double propDiameter = 0.127;    // m (5 inch)
    double propPitch = 0.114;       // m (4.5 inch)
    double thrustCoeff = 3.8e-9;    // N/(RPM²) - calibrated so 0.55 throttle hovers a 0.5 kg quad
    double torqueCoeff = 3.8e-10;   // N·m/(RPM²)
    double motorTimeConst = 0.02;   // s (motor response time)

    // Aerodynamics
    double dragCoeff = 0.1;         // Drag coefficient
    double liftCoeff = 0.0;         // Lift coefficient (usually 0 for quad)

    // Battery
    double batteryCapacity = 1.5;   // Ah
    double batteryVoltage = 16.8;   // V (4S LiPo)
    double batteryInternalR = 0.005; // Ω

    // Gravity
    double gravity = 9.80665;       // m/s²

    // Frame geometry
    double armLength = 0.12;        // m (motor to CG distance)

    QuadcopterParams() {
        // Default inertia for 5" quad (~0.5kg)
        inertia.setToIdentity();
        inertia(0, 0) = 0.0012f;  // Ixx
        inertia(1, 1) = 0.0012f;  // Iyy
        inertia(2, 2) = 0.0024f;  // Izz
    }
};

// IMU noise model
struct ImuNoiseParams {
    // Gyro noise
    double gyroNoiseDensity = 0.003;      // rad/s/√Hz (3 mdps/√Hz)
    double gyroBiasInstability = 0.00017; // rad/s (10 deg/hr)
    double gyroRandomWalk = 0.000003;     // rad/s^(3/2)

    // Accel noise
    double accelNoiseDensity = 0.001;     // m/s²/√Hz (100 µg/√Hz)
    double accelBiasInstability = 0.005;  // m/s² (0.5 mg)
    double accelRandomWalk = 0.00001;     // m/s^(5/2)

    // Temperature effects
    double tempCoeffGyro = 0.0001;        // rad/s/°C
    double tempCoeffAccel = 0.0001;       // m/s²/°C
};

// Sensor fusion state
struct FusionState {
    QQuaternion orientation{1, 0, 0, 0};
    QVector3D gyroBias{0, 0, 0};
    QVector3D accelBias{0, 0, 0};

    // Mahony filter gains
    double kp = 2.0;  // Proportional gain
    double ki = 0.0;  // Integral gain

    void reset() {
        orientation = {1, 0, 0, 0};
        gyroBias = {0, 0, 0};
        accelBias = {0, 0, 0};
    }
};

// Physics engine for quadcopter simulation
class PhysicsEngine : public QObject {
    Q_OBJECT
public:
    explicit PhysicsEngine(QObject* parent = nullptr);

    // Initialize with parameters
    void initialize(const QuadcopterParams& params, const ImuNoiseParams& imuParams);

    // Reset simulation
    void reset();

    // Step simulation by dt seconds
    void step(double dt, const ControlInputs& inputs);

    // Get current state
    const State& state() const { return m_state; }

    // Get IMU readings (with noise)
    struct ImuReading {
        QVector3D accel;       // m/s² (body frame, with gravity)
        QVector3D gyro;        // rad/s (body frame)
        QVector3D mag;         // µT (body frame)
        double temperature;    // °C
        uint64_t timestamp;    // µs
    };

    ImuReading getImuReading() const;

    // Get battery state
    struct BatteryState {
        double voltage;        // V
        double current;        // A
        double capacityUsed;   // Ah
        double soc;            // 0.0-1.0
        double temperature;    // °C
    };

    BatteryState getBatteryState() const;

    // Get motor RPMs
    std::array<double, 4> getMotorRpms() const;

    // Get sensor fusion output
    const FusionState& fusionState() const { return m_fusionState; }

    // Update sensor fusion with IMU data
    void updateFusion(const ImuReading& imu, double dt);

    // Set initial position/orientation
    void setInitialState(const State& state);

    // --- Disturbances (spec 12.10) ---
    // Constant world-frame wind in m/s (NED); drag acts on air-relative velocity
    void setWind(const QVector3D& windWorld);
    QVector3D wind() const { return m_windWorld; }
    // Failed motors produce no thrust
    void setMotorFailure(int motor, bool failed);
    void clearMotorFailures();
    // Fix the pack voltage (full/low battery presets); pass <= 0 to return to
    // the normal battery model
    void setBatteryVoltage(double volts);

    // Get current parameters
    const QuadcopterParams& getParams() const { return m_params; }
    const ImuNoiseParams& getImuNoiseParams() const { return m_imuParams; }

signals:
    void stateUpdated(const State& state);
    void imuUpdated(const ImuReading& imu);
    void batteryUpdated(const BatteryState& battery);

private:
    // 6-DOF rigid body dynamics
    void updateDynamics(double dt, const ControlInputs& inputs);

    // Motor/propeller model
    void updateMotors(double dt, const ControlInputs& inputs);

    // Thrust force/moment computation
    QVector3D computeThrustForce() const;
    QVector3D computeThrustMoment() const;

    // Aerodynamic forces
    QVector3D computeAeroForces() const;

    // Aerodynamic moments
    QVector3D computeAeroMoments() const;

    // Gravity force
    QVector3D computeGravityForce() const;

    // Battery model
    void updateBattery(double dt, const std::array<double, 4>& motorCurrents);

    // IMU noise generation
    QVector3D generateGyroNoise(double dt) const;
    QVector3D generateAccelNoise(double dt) const;

    // Mahony sensor fusion
    void mahonyUpdate(const QVector3D& accel, const QVector3D& gyro, double dt);

    // Parameters
    QuadcopterParams m_params;
    ImuNoiseParams m_imuParams;

    // State
    State m_state;
    std::array<double, 4> m_motorRpms{0, 0, 0, 0};
    std::array<double, 4> m_motorCmds{0, 0, 0, 0};
    QVector3D m_windWorld{0, 0, 0};
    std::array<bool, 4> m_motorFailed{false, false, false, false};
    double m_fixedBatteryVoltage = -1.0;

    // Battery
    double m_batteryCapacityUsed = 0.0;
    double m_batteryVoltage = 16.8;
    double m_batteryCurrent = 0.0;
    double m_batteryTemp = 25.0;

    // IMU noise state (mutable for const getImuReading)
    mutable QVector3D m_gyroBias{0, 0, 0};
    mutable QVector3D m_accelBias{0, 0, 0};
    mutable QVector3D m_gyroRandomWalk{0, 0, 0};
    mutable QVector3D m_accelRandomWalk{0, 0, 0};

    // Sensor fusion
    FusionState m_fusionState;

    // Random number generator
    mutable std::mt19937 m_rng;
    mutable std::normal_distribution<double> m_normalDist;
};

} // namespace physics
} // namespace picolab