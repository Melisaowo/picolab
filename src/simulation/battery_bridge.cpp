#include "battery_bridge.h"
#include "physics_engine.h"
#include <QDebug>
#include <algorithm>

namespace picolab {
namespace simulation {

BatteryBridge::BatteryBridge(physics::PhysicsEngine* physicsEngine, QObject* parent)
    : QObject(parent),
      m_physicsEngine(physicsEngine) {
}

BatteryBridge::~BatteryBridge() = default;

void BatteryBridge::setBatteryComponent(picolab::LiPo_Pack* batteryComponent) {
    if (m_batteryComponent == batteryComponent) return;

    m_batteryComponent = batteryComponent;
    m_paramsValid = false;
    emit batteryComponentChanged(m_batteryComponent);
}

void BatteryBridge::updateBatteryParams() {
    if (!m_batteryComponent) return;
    updateParamsFromComponent();
}

physics::PhysicsEngine::BatteryState BatteryBridge::getBatteryState() const {
    if (!m_physicsEngine) {
        return physics::PhysicsEngine::BatteryState{};
    }
    return m_physicsEngine->getBatteryState();
}

void BatteryBridge::syncToComponent() {
    if (!m_batteryComponent || !m_physicsEngine) return;

    auto state = m_physicsEngine->getBatteryState();

    // Emit state updated signal for monitoring
    emit batteryStateUpdated(state);

    // Check for low/critical battery warnings
    if (state.soc < 0.2 && state.voltage < m_batteryComponent->minVoltageV() * m_batteryComponent->cellCount()) {
        emit criticalBatteryWarning(state.voltage);
    } else if (state.soc < 0.3 && state.voltage < (m_batteryComponent->nominalVoltageV() * m_batteryComponent->cellCount())) {
        emit lowBatteryWarning(state.voltage);
    }
}

void BatteryBridge::updateParamsFromComponent() {
    if (!m_batteryComponent || !m_physicsEngine) return;

    // Get physics engine parameters to update
    auto params = m_physicsEngine->getParams();

    // Update from LiPo_Pack component
    int cellCount = m_batteryComponent->cellCount();
    params.batteryCapacity = m_batteryComponent->capacityMah() / 1000.0; // mAh -> Ah
    params.batteryVoltage = cellCount * m_batteryComponent->nominalVoltageV();
    params.batteryInternalR = cellCount * m_batteryComponent->internalResistanceMohm() / 1000.0; // mΩ -> Ω

    // Re-initialize physics engine with new battery params
    // Note: This will reset the simulation state
    // In a real implementation, we'd have a setter for battery params
    m_physicsEngine->initialize(params, m_physicsEngine->getImuNoiseParams());

    m_paramsValid = true;

    qDebug() << "BatteryBridge: Updated battery params from component"
             << "cells:" << cellCount
             << "capacity:" << params.batteryCapacity << "Ah"
             << "voltage:" << params.batteryVoltage << "V"
             << "internalR:" << params.batteryInternalR << "Ω";
}

} // namespace simulation
} // namespace picolab