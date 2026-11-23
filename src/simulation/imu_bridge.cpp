#include "imu_bridge.h"
#include "physics_engine.h"
#include <QDebug>
#include <cmath>

namespace picolab {
namespace simulation {

ImuBridge::ImuBridge(physics::PhysicsEngine* physicsEngine, QObject* parent)
    : QObject(parent),
      m_physicsEngine(physicsEngine) {
}

ImuBridge::~ImuBridge() = default;

void ImuBridge::setImuComponent(picolab::IMU_MPU6050_Component* imuComponent) {
    if (m_imuComponent == imuComponent) return;

    m_imuComponent = imuComponent;
    m_paramsValid = false;
    emit imuComponentChanged(m_imuComponent);
}

void ImuBridge::updateImuNoiseParams() {
    if (!m_imuComponent) return;
    updateNoiseParamsFromComponent();
}

physics::PhysicsEngine::ImuReading ImuBridge::getImuReading() const {
    if (!m_physicsEngine) {
        return physics::PhysicsEngine::ImuReading{};
    }

    auto reading = m_physicsEngine->getImuReading();

    // Apply component-specific noise scaling if available
    if (m_paramsValid && m_imuComponent) {
        double gyroScale = m_noiseParams.gyroNoiseDensity / 0.003;  // Relative to default
        double accelScale = m_noiseParams.accelNoiseDensity / 0.001; // Relative to default

        // Scale noise (this is approximate - physics engine already adds noise)
        // The main purpose is to use component parameters for bias instability
        reading.gyro += m_imuComponent->noiseDensityGyro() / 0.003 * QVector3D(0.0001, 0.0001, 0.0001);
        reading.accel += m_imuComponent->noiseDensityAccel() / 100.0 * QVector3D(0.001, 0.001, 0.001);
    }

    return reading;
}

void ImuBridge::injectImuData(const physics::PhysicsEngine::ImuReading& reading, double dt) {
    if (!m_physicsEngine) return;
    m_physicsEngine->updateFusion(reading, dt);
}

void ImuBridge::updateNoiseParamsFromComponent() {
    m_noiseParams = createNoiseParamsFromComponent();
    m_paramsValid = true;

    if (m_physicsEngine) {
        // Update physics engine IMU noise parameters
        // Note: PhysicsEngine::initialize() is called once, so we'd need a setter
        // For now, we use the parameters in getImuReading()
    }

    qDebug() << "ImuBridge: Updated IMU noise params from component"
             << "gyro_noise:" << m_noiseParams.gyroNoiseDensity
             << "accel_noise:" << m_noiseParams.accelNoiseDensity;
}

physics::ImuNoiseParams ImuBridge::createNoiseParamsFromComponent() const {
    physics::ImuNoiseParams params;

    if (!m_imuComponent) {
        // Default values
        params.gyroNoiseDensity = 0.003;      // rad/s/√Hz
        params.gyroBiasInstability = 0.00017; // rad/s
        params.gyroRandomWalk = 0.000003;
        params.accelNoiseDensity = 0.001;     // m/s²/√Hz
        params.accelBiasInstability = 0.005;  // m/s²
        params.accelRandomWalk = 0.00001;
        params.tempCoeffGyro = 0.0001;
        params.tempCoeffAccel = 0.0001;
        return params;
    }

    // Convert component parameters to physics engine noise params
    // Component uses: noise_density_gyro in °/s/√Hz, noise_density_accel in µg/√Hz
    params.gyroNoiseDensity = m_imuComponent->noiseDensityGyro() * M_PI / 180.0;  // °/s/√Hz -> rad/s/√Hz
    params.accelNoiseDensity = m_imuComponent->noiseDensityAccel() * 1e-6 * 9.80665; // µg/√Hz -> m/s²/√Hz

    params.gyroBiasInstability = m_imuComponent->biasInstabilityGyro() * M_PI / 180.0 / 3600.0; // °/hr -> rad/s
    params.accelBiasInstability = m_imuComponent->biasInstabilityAccel() * 1e-3 * 9.80665; // mg -> m/s²

    // Random walk estimates (approximate)
    params.gyroRandomWalk = params.gyroNoiseDensity * 0.001;
    params.accelRandomWalk = params.accelNoiseDensity * 0.001;

    params.tempCoeffGyro = 0.0001;
    params.tempCoeffAccel = 0.0001;

    return params;
}

} // namespace simulation
} // namespace picolab