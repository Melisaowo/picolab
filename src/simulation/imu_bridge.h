#pragma once

#include <QObject>
#include <QVector3D>
#include <QQuaternion>
#include "physics_engine.h"
#include "imu_mpu6050.h"

namespace picolab {
namespace simulation {

// IMU Bridge connects circuit IMU component to physics engine
class ImuBridge : public QObject {
    Q_OBJECT
public:
    explicit ImuBridge(physics::PhysicsEngine* physicsEngine, QObject* parent = nullptr);
    ~ImuBridge() override;

    // Connect a circuit IMU component
    void setImuComponent(picolab::IMU_MPU6050_Component* imuComponent);
    picolab::IMU_MPU6050_Component* imuComponent() const { return m_imuComponent; }

    // Update physics engine IMU noise parameters from component
    void updateImuNoiseParams();

    // Get simulated IMU reading with component-specific noise model
    physics::PhysicsEngine::ImuReading getImuReading() const;

    // Inject IMU data into physics engine (for sensor fusion)
    void injectImuData(const physics::PhysicsEngine::ImuReading& reading, double dt);

signals:
    void imuDataReady(const physics::PhysicsEngine::ImuReading& reading);
    void imuComponentChanged(picolab::IMU_MPU6050_Component* component);

private:
    physics::PhysicsEngine* m_physicsEngine = nullptr;
    picolab::IMU_MPU6050_Component* m_imuComponent = nullptr;

    // Cached noise parameters from component
    physics::ImuNoiseParams m_noiseParams;
    bool m_paramsValid = false;

    void updateNoiseParamsFromComponent();
    physics::ImuNoiseParams createNoiseParamsFromComponent() const;
};

} // namespace simulation
} // namespace picolab