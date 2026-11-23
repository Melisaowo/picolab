#pragma once

#include <QObject>
#include "physics_engine.h"
#include "lipo_pack.h"

namespace picolab {
namespace simulation {

// Battery Bridge connects circuit LiPo_Pack component to physics engine battery model
class BatteryBridge : public QObject {
    Q_OBJECT
public:
    explicit BatteryBridge(physics::PhysicsEngine* physicsEngine, QObject* parent = nullptr);
    ~BatteryBridge() override;

    // Connect a circuit LiPo_Pack component
    void setBatteryComponent(picolab::LiPo_Pack* batteryComponent);
    picolab::LiPo_Pack* batteryComponent() const { return m_batteryComponent; }

    // Update physics engine battery parameters from component
    void updateBatteryParams();

    // Get battery state from physics engine
    physics::PhysicsEngine::BatteryState getBatteryState() const;

    // Synchronize battery state from physics engine to component (for circuit simulation)
    void syncToComponent();

signals:
    void batteryComponentChanged(picolab::LiPo_Pack* component);
    void batteryStateUpdated(const physics::PhysicsEngine::BatteryState& state);
    void lowBatteryWarning(double voltage);
    void criticalBatteryWarning(double voltage);

private:
    physics::PhysicsEngine* m_physicsEngine = nullptr;
    picolab::LiPo_Pack* m_batteryComponent = nullptr;
    bool m_paramsValid = false;

    void updateParamsFromComponent();
};

} // namespace simulation
} // namespace picolab