#include "physics_engine.h"
#include <QLoggingCategory>
#include <cmath>
#include <random>
#include <algorithm>

Q_LOGGING_CATEGORY(simulationLog, "picolab.simulation")

namespace picolab {
namespace physics {

PhysicsEngine::PhysicsEngine(QObject* parent)
    : QObject(parent)
    , m_rng(std::random_device{}())
    , m_normalDist(0.0, 1.0) {
    qCDebug(simulationLog) << "PhysicsEngine created";
}

void PhysicsEngine::initialize(const QuadcopterParams& params, const ImuNoiseParams& imuParams) {
    m_params = params;
    m_imuParams = imuParams;
    reset();

    qCDebug(simulationLog) << "PhysicsEngine initialized:"
                          << "mass=" << m_params.mass
                          << "inertia=" << m_params.inertia(0,0) << m_params.inertia(1,1) << m_params.inertia(2,2)
                          << "armLength=" << m_params.armLength;
}

void PhysicsEngine::reset() {
    m_state.reset();
    m_motorRpms = {0, 0, 0, 0};
    m_motorCmds = {0, 0, 0, 0};
    m_batteryCapacityUsed = 0.0;
    m_batteryVoltage = m_params.batteryVoltage;
    m_batteryCurrent = 0.0;
    m_batteryTemp = 25.0;
    m_gyroBias = {0, 0, 0};
    m_accelBias = {0, 0, 0};
    m_gyroRandomWalk = {0, 0, 0};
    m_accelRandomWalk = {0, 0, 0};
    m_fusionState.reset();

    qCDebug(simulationLog) << "PhysicsEngine reset";
}

void PhysicsEngine::step(double dt, const ControlInputs& inputs) {
    // Store motor commands
    for (int i = 0; i < 4; ++i) {
        m_motorCmds[i] = std::clamp(inputs.motorCmds[i], 0.0, 1.0);
    }

    // Update motor RPMs
    updateMotors(dt, inputs);

    // Update rigid body dynamics
    updateDynamics(dt, inputs);

    // Update battery
    std::array<double, 4> motorCurrents;
    for (int i = 0; i < 4; ++i) {
        // Realistic motor current model: no-load draw + ~1.8 A per newton of
        // thrust (typical 5-inch brushless setup)
        double thrust = m_params.thrustCoeff * m_motorRpms[i] * m_motorRpms[i];
        motorCurrents[i] = 0.3 + thrust * 1.8;
    }
    updateBattery(dt, motorCurrents);

    // Update time
    m_state.time += dt;

    emit stateUpdated(m_state);
}

void PhysicsEngine::updateMotors(double dt, const ControlInputs& inputs) {
    // First-order motor response model
    // Target RPM based on command and battery voltage
    double maxRpm = m_params.motorKv * m_batteryVoltage;  // No-load RPM

    for (int i = 0; i < 4; ++i) {
        if (m_motorFailed[size_t(i)]) {
            m_motorRpms[i] = 0.0;
            continue;
        }
        double targetRpm = m_motorCmds[i] * maxRpm;

        // Exponential approach to target
        double alpha = 1.0 - std::exp(-dt / m_params.motorTimeConst);
        m_motorRpms[i] += alpha * (targetRpm - m_motorRpms[i]);
    }
}

void PhysicsEngine::updateDynamics(double dt, const ControlInputs& inputs) {
    // Compute forces and moments in body frame
    QVector3D thrustForce = computeThrustForce();
    QVector3D aeroForce = computeAeroForces();
    QVector3D gravityForce = computeGravityForce();
    QVector3D totalForce = thrustForce + aeroForce + gravityForce;

    QVector3D thrustMoment = computeThrustMoment();
    QVector3D aeroMoment = computeAeroMoments();
    QVector3D totalMoment = thrustMoment + aeroMoment;

    // Linear acceleration in body frame: a = F/m
    QVector3D accelBody = totalForce / m_params.mass;

    // Angular acceleration in body frame: alpha = I^-1 * (M - omega x (I * omega))
    QVector3D omega = m_state.angularVelocity;

    // I * omega (matrix-vector multiplication)
    QVector3D Iomega(
        m_params.inertia(0, 0) * omega.x() + m_params.inertia(0, 1) * omega.y() + m_params.inertia(0, 2) * omega.z(),
        m_params.inertia(1, 0) * omega.x() + m_params.inertia(1, 1) * omega.y() + m_params.inertia(1, 2) * omega.z(),
        m_params.inertia(2, 0) * omega.x() + m_params.inertia(2, 1) * omega.y() + m_params.inertia(2, 2) * omega.z()
    );

    QVector3D omegaCrossIomega = QVector3D::crossProduct(omega, Iomega);

    // Invert 3x3 inertia matrix manually (QMatrix3x3 has no determinant/inverse)
    // Inertia matrix is diagonal for symmetric bodies, so inverse is just 1/element
    QMatrix3x3 Iinv;
    Iinv.fill(0.0f);
    for (int i = 0; i < 3; ++i) {
        float val = m_params.inertia(i, i);
        Iinv(i, i) = (std::abs(val) > 1e-10f) ? 1.0f / val : 1.0f;
    }

    // Iinv * (totalMoment - omegaCrossIomega) - matrix-vector multiplication
    QVector3D momentDiff = totalMoment - omegaCrossIomega;
    QVector3D alphaBody(
        Iinv(0, 0) * momentDiff.x() + Iinv(0, 1) * momentDiff.y() + Iinv(0, 2) * momentDiff.z(),
        Iinv(1, 0) * momentDiff.x() + Iinv(1, 1) * momentDiff.y() + Iinv(1, 2) * momentDiff.z(),
        Iinv(2, 0) * momentDiff.x() + Iinv(2, 1) * momentDiff.y() + Iinv(2, 2) * momentDiff.z()
    );

    // Integrate linear velocity (body frame)
    m_state.velocity += QVector3D(
        float(accelBody.x() * dt),
        float(accelBody.y() * dt),
        float(accelBody.z() * dt)
    );

    // Integrate angular velocity (body frame)
    m_state.angularVelocity += QVector3D(
        float(alphaBody.x() * dt),
        float(alphaBody.y() * dt),
        float(alphaBody.z() * dt)
    );

    // Integrate position (world frame)
    // Convert body velocity to world frame
    QVector3D velWorld = m_state.orientation.rotatedVector(m_state.velocity);
    m_state.position += QVector3D(
        float(velWorld.x() * dt),
        float(velWorld.y() * dt),
        float(velWorld.z() * dt)
    );

    // Integrate orientation using quaternion derivative
    // q_dot = 0.5 * q * [0, omega] (body frame angular velocity)
    QQuaternion omegaQuat(0, m_state.angularVelocity.x(), m_state.angularVelocity.y(), m_state.angularVelocity.z());
    QQuaternion qDot = 0.5 * m_state.orientation * omegaQuat;

    // Simple integration with normalization
    QQuaternion newOrientation(
        float(m_state.orientation.scalar() + qDot.scalar() * dt),
        float(m_state.orientation.x() + qDot.x() * dt),
        float(m_state.orientation.y() + qDot.y() * dt),
        float(m_state.orientation.z() + qDot.z() * dt)
    );

    // Renormalize to prevent drift
    float norm = newOrientation.length();
    if (norm > 0.0f && std::isfinite(norm)) {
        m_state.orientation = newOrientation / norm;
    } else {
        // Fallback: keep previous orientation
        m_state.orientation = m_state.orientation.normalized();
        if (!std::isfinite(m_state.orientation.scalar())) {
            m_state.orientation = QQuaternion(1, 0, 0, 0);
        }
    }

    // Numerical safety: a bad parameter set or an outsized step must never
    // corrupt the state with NaN/inf, and runaway velocities are clamped so
    // the integrator stays stable.
    auto sanitize = [](QVector3D& v, float maxLen) {
        if (!std::isfinite(v.x()) || !std::isfinite(v.y()) || !std::isfinite(v.z())) {
            v = QVector3D(0, 0, 0);
            return;
        }
        const float len = v.length();
        if (len > maxLen) {
            v *= maxLen / len;
        }
    };
    sanitize(m_state.velocity, 200.0f);        // m/s
    sanitize(m_state.angularVelocity, 100.0f); // rad/s
}

QVector3D PhysicsEngine::computeThrustForce() const {
    // Total thrust in body Z (down) direction
    double totalThrust = 0;
    for (int i = 0; i < 4; ++i) {
        totalThrust += m_params.thrustCoeff * m_motorRpms[i] * m_motorRpms[i];
    }
    // NED frame: Z down is positive, thrust is up (negative Z)
    return QVector3D(0, 0, -totalThrust);
}

QVector3D PhysicsEngine::computeThrustMoment() const {
    // Moments from differential thrust
    // Motor layout:  1 (FL)  2 (FR)
    //                3 (RL)  4 (RR)
    // CCW motors: 1, 4; CW motors: 2, 3

    double arm = m_params.armLength / std::sqrt(2.0);  // 45 degree arm
    double thrust[4];
    for (int i = 0; i < 4; ++i) {
        thrust[i] = m_params.thrustCoeff * m_motorRpms[i] * m_motorRpms[i];
    }

    // Roll moment (X axis)
    double rollMoment = arm * (thrust[0] + thrust[2] - thrust[1] - thrust[3]);

    // Pitch moment (Y axis)
    double pitchMoment = arm * (thrust[0] + thrust[1] - thrust[2] - thrust[3]);

    // Yaw moment (Z axis) - from motor torque reaction
    // CCW motors (1,4) produce positive torque, CW (2,3) negative
    double torque[4];
    for (int i = 0; i < 4; ++i) {
        torque[i] = m_params.torqueCoeff * m_motorRpms[i] * m_motorRpms[i];
    }
    double yawMoment = torque[0] - torque[1] - torque[2] + torque[3];

    return QVector3D(rollMoment, pitchMoment, yawMoment);
}

QVector3D PhysicsEngine::computeAeroForces() const {
    // Simple drag model: F_drag = -0.5 * rho * Cd * A * v^2 * sign(v)
    // Using linear approximation for small velocities. Drag acts on the
    // AIR-RELATIVE velocity: the wind is world-frame (NED), velocity is body.
    QVector3D vel = m_state.velocity -
            m_state.orientation.conjugated().rotatedVector(m_windWorld);
    double speed = vel.length();

    if (!(speed > 0.1) || !std::isfinite(speed)) return QVector3D(0, 0, 0);

    // Drag opposite to velocity
    QVector3D dragDir = -vel / speed;
    double dragForce = 0.5 * 1.225 * m_params.dragCoeff * 0.01 * speed * speed;  // ~0.01 m² area

    return dragDir * dragForce;
}

QVector3D PhysicsEngine::computeAeroMoments() const {
    // Simplified: damping moments proportional to angular velocity
    return -m_state.angularVelocity * 0.001;
}

QVector3D PhysicsEngine::computeGravityForce() const {
    // Gravity in world frame (NED: Z down)
    QVector3D gravityWorld(0, 0, m_params.mass * m_params.gravity);

    // Convert to body frame
    QQuaternion qInv = m_state.orientation.conjugated();
    return qInv.rotatedVector(gravityWorld);
}

void PhysicsEngine::updateBattery(double dt, const std::array<double, 4>& motorCurrents) {
    double totalCurrent = 0;
    for (int i = 0; i < 4; ++i) {
        totalCurrent += motorCurrents[i];
    }

    // Add base current for electronics (~100mA)
    totalCurrent += 0.1;

    m_batteryCurrent = totalCurrent;
    m_batteryCapacityUsed += totalCurrent * dt / 3600.0;  // Ah

    // Simple voltage model with internal resistance
    double soc = 1.0 - m_batteryCapacityUsed / m_params.batteryCapacity;
    soc = std::clamp(soc, 0.0, 1.0);

    // LiPo discharge curve approximation (3.0 - 4.2 V per cell)
    double ocv = 3.0 + 1.2 * soc;  // Per cell
    if (m_fixedBatteryVoltage > 0.0) {
        // Fixed pack voltage (battery disturbance preset) - only the load
        // sag from the internal resistance applies
        m_batteryVoltage = std::max(
                m_fixedBatteryVoltage - totalCurrent * m_params.batteryInternalR, 5.0);
    } else {
        m_batteryVoltage = 4.0 * ocv - totalCurrent * m_params.batteryInternalR;
        m_batteryVoltage = std::max(m_batteryVoltage, 12.0);  // 4S minimum
    }

    // Temperature rise (simplified)
    m_batteryTemp += (totalCurrent * totalCurrent * m_params.batteryInternalR - (m_batteryTemp - 25.0) * 0.01) * dt;
}

PhysicsEngine::ImuReading PhysicsEngine::getImuReading() const {
    ImuReading reading;

    // True acceleration in body frame (including gravity)
    QVector3D trueAccel = m_state.orientation.conjugated().rotatedVector(QVector3D(0, 0, m_params.gravity));
    trueAccel += m_state.velocity;  // Add linear acceleration

    // True angular velocity
    QVector3D trueGyro = m_state.angularVelocity;

    // Add bias and noise
    QVector3D gyroNoise = generateGyroNoise(0.001);
    QVector3D accelNoise = generateAccelNoise(0.001);

    reading.gyro = trueGyro + m_gyroBias + gyroNoise;
    reading.accel = trueAccel + m_accelBias + accelNoise;

    // Magnetometer (simplified: Earth field in body frame)
    QVector3D magWorld(0.2, 0, 0.4);  // µT, approximate Earth field
    reading.mag = m_state.orientation.conjugated().rotatedVector(magWorld);
    reading.mag += QVector3D(
        m_normalDist(m_rng) * 0.1,
        m_normalDist(m_rng) * 0.1,
        m_normalDist(m_rng) * 0.1
    );

    reading.temperature = m_batteryTemp;
    reading.timestamp = static_cast<uint64_t>(m_state.time * 1'000'000);

    return reading;
}

void PhysicsEngine::setWind(const QVector3D& windWorld) {
    m_windWorld = windWorld;
}

void PhysicsEngine::setMotorFailure(int motor, bool failed) {
    if (motor < 0 || motor >= 4) return;
    m_motorFailed[size_t(motor)] = failed;
    if (failed) {
        m_motorRpms[motor] = 0.0;
    }
}

void PhysicsEngine::clearMotorFailures() {
    m_motorFailed = {false, false, false, false};
}

void PhysicsEngine::setBatteryVoltage(double volts) {
    m_fixedBatteryVoltage = volts > 0.0 ? std::clamp(volts, 5.0, 26.0) : -1.0;
    if (m_fixedBatteryVoltage > 0.0) {
        m_batteryVoltage = m_fixedBatteryVoltage;
    }
}

PhysicsEngine::BatteryState PhysicsEngine::getBatteryState() const {
    BatteryState state;
    state.voltage = m_batteryVoltage;
    state.current = m_batteryCurrent;
    state.capacityUsed = m_batteryCapacityUsed;
    state.soc = 1.0 - m_batteryCapacityUsed / m_params.batteryCapacity;
    state.soc = std::clamp(state.soc, 0.0, 1.0);
    state.temperature = m_batteryTemp;
    return state;
}

std::array<double, 4> PhysicsEngine::getMotorRpms() const {
    return m_motorRpms;
}

void PhysicsEngine::updateFusion(const ImuReading& imu, double dt) {
    mahonyUpdate(imu.accel, imu.gyro, dt);
}

QVector3D PhysicsEngine::generateGyroNoise(double dt) const {
    // White noise
    QVector3D whiteNoise(
        m_normalDist(m_rng) * m_imuParams.gyroNoiseDensity / std::sqrt(dt),
        m_normalDist(m_rng) * m_imuParams.gyroNoiseDensity / std::sqrt(dt),
        m_normalDist(m_rng) * m_imuParams.gyroNoiseDensity / std::sqrt(dt)
    );

    // Bias random walk
    m_gyroRandomWalk += QVector3D(
        m_normalDist(m_rng) * m_imuParams.gyroRandomWalk * std::sqrt(dt),
        m_normalDist(m_rng) * m_imuParams.gyroRandomWalk * std::sqrt(dt),
        m_normalDist(m_rng) * m_imuParams.gyroRandomWalk * std::sqrt(dt)
    );

    // Bias instability (slowly varying)
    m_gyroBias += QVector3D(
        m_normalDist(m_rng) * m_imuParams.gyroBiasInstability * dt,
        m_normalDist(m_rng) * m_imuParams.gyroBiasInstability * dt,
        m_normalDist(m_rng) * m_imuParams.gyroBiasInstability * dt
    );

    return whiteNoise + m_gyroRandomWalk;
}

QVector3D PhysicsEngine::generateAccelNoise(double dt) const {
    // White noise
    QVector3D whiteNoise(
        m_normalDist(m_rng) * m_imuParams.accelNoiseDensity / std::sqrt(dt),
        m_normalDist(m_rng) * m_imuParams.accelNoiseDensity / std::sqrt(dt),
        m_normalDist(m_rng) * m_imuParams.accelNoiseDensity / std::sqrt(dt)
    );

    // Bias random walk
    m_accelRandomWalk += QVector3D(
        m_normalDist(m_rng) * m_imuParams.accelRandomWalk * std::sqrt(dt),
        m_normalDist(m_rng) * m_imuParams.accelRandomWalk * std::sqrt(dt),
        m_normalDist(m_rng) * m_imuParams.accelRandomWalk * std::sqrt(dt)
    );

    // Bias instability
    m_accelBias += QVector3D(
        m_normalDist(m_rng) * m_imuParams.accelBiasInstability * dt,
        m_normalDist(m_rng) * m_imuParams.accelBiasInstability * dt,
        m_normalDist(m_rng) * m_imuParams.accelBiasInstability * dt
    );

    return whiteNoise + m_accelRandomWalk;
}

void PhysicsEngine::mahonyUpdate(const QVector3D& accel, const QVector3D& gyro, double dt) {
    // Mahony complementary filter
    // Reference: "Complementary Filter Design for Attitude Estimation" by Mahony et al.

    // Normalize accelerometer
    QVector3D a = accel.normalized();
    if (a.isNull()) return;

    // Estimated gravity direction in body frame
    QVector3D v = m_fusionState.orientation.rotatedVector(QVector3D(0, 0, 1));

    // Error between measured and estimated gravity
    QVector3D e = QVector3D::crossProduct(a, v);

    // Integral error
    m_fusionState.gyroBias += e * (m_fusionState.ki * dt);

    // Corrected gyro
    QVector3D gyroCorrected = gyro - m_fusionState.gyroBias + e * m_fusionState.kp;

    // Quaternion derivative
    QQuaternion omegaQuat(0, gyroCorrected.x(), gyroCorrected.y(), gyroCorrected.z());
    QQuaternion qDot = 0.5 * m_fusionState.orientation * omegaQuat;

    // Integrate with normalization
    QQuaternion newOrientation(
        float(m_fusionState.orientation.scalar() + qDot.scalar() * dt),
        float(m_fusionState.orientation.x() + qDot.x() * dt),
        float(m_fusionState.orientation.y() + qDot.y() * dt),
        float(m_fusionState.orientation.z() + qDot.z() * dt)
    );

    // Renormalize to prevent drift
    float norm = newOrientation.length();
    if (norm > 0.0f && std::isfinite(norm)) {
        m_fusionState.orientation = newOrientation / norm;
    } else {
        // Fallback: keep previous orientation
        m_fusionState.orientation = m_fusionState.orientation.normalized();
    }
}

void PhysicsEngine::setInitialState(const State& state) {
    m_state = state;
}

} // namespace physics
} // namespace picolab