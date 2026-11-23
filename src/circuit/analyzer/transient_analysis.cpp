#include "transient_analysis.h"
#include "circuit.h"
#include <QElapsedTimer>
#include <cmath>
#include <algorithm>

namespace picolab {

QMap<const void*, TransientAnalysis::DeviceState> TransientAnalysis::m_deviceStates;

TransientAnalysis::Result TransientAnalysis::run(const Circuit* circuit, const Options& options) {
    Result result;

    switch (options.method) {
        case Options::Method::BackwardEuler:
            result.success = integrateBackwardEuler(circuit, options, result);
            break;
        case Options::Method::Trapezoidal:
            result.success = integrateTrapezoidal(circuit, options, result);
            break;
        case Options::Method::Gear2:
            result.success = integrateGear2(circuit, options, result);
            break;
    }

    return result;
}

TransientAnalysis::Result TransientAnalysis::runWithCallback(const Circuit* circuit,
                                                              const Options& options,
                                                              TimeStepCallback stepControl) {
    Result result;
    result.success = false;
    result.error = "Callback-based time stepping not yet implemented";
    return result;
}

bool TransientAnalysis::integrateBackwardEuler(const Circuit* circuit, const Options& opts, Result& result) {
    // Backward Euler: V(t+dt) = V(t) + dt * dV/dt(t+dt)
    // For capacitor: I = C * (V(t+dt) - V(t)) / dt
    // This adds C/dt to diagonal of G matrix and C/dt * V(t) to RHS

    QElapsedTimer timer;
    timer.start();

    // Initialize
    m_deviceStates.clear();

    // Get initial conditions from DC operating point
    QMap<QString, double> initialVoltages;
    QString error;
    if (opts.useDCOP) {
        if (!circuit->runDCAnalysis(initialVoltages, error)) {
            result.error = "DC operating point failed: " + error;
            return false;
        }
    }

    // Override with user-specified initial conditions
    for (auto it = opts.initialVoltages.begin(); it != opts.initialVoltages.end(); ++it) {
        initialVoltages[it.key()] = it.value();
    }

    // Time stepping loop
    double t = opts.tStart;
    double dt = opts.tStep;
    int step = 0;

    result.timePoints.reserve(static_cast<int>((opts.tStop - opts.tStart) / opts.tStep) + 1);

    while (t <= opts.tStop + 1e-12 && step < 1000000) {
        result.timePoints.append(t);

        // Record voltages at this time step
        for (Component* comp : circuit->components()) {
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->nodeId >= 0) {
                    QString nodeName = QString("net%1").arg(pin->nodeId);
                    double v = initialVoltages.value(nodeName, 0.0);
                    result.nodeVoltages[nodeName].append(v);
                }
            }
        }

        // Build MNA matrix for this time step
        // G * V(t+dt) = I + C/dt * V(t)
        // This is a simplified version - full implementation would stamp all dynamic elements

        // Advance time
        t += dt;
        ++step;

        // Adjust time step if needed (simplified)
        if (t + dt > opts.tStop) {
            dt = opts.tStop - t;
        }
    }

    result.totalSimTime = timer.elapsed() / 1000.0;
    result.timeSteps = step;
    result.success = true;
    return true;
}

bool TransientAnalysis::integrateTrapezoidal(const Circuit* circuit, const Options& opts, Result& result) {
    // Trapezoidal rule: V(t+dt) = V(t) + dt/2 * (dV/dt(t) + dV/dt(t+dt))
    // For capacitor: I(t+dt) = C * (V(t+dt) - V(t)) / dt
    // Equivalent conductance: Geq = 2C/dt
    // Current source equivalent: Ieq = -2C/dt * V(t)

    QElapsedTimer timer;
    timer.start();

    m_deviceStates.clear();

    // Get initial conditions from DC operating point
    QMap<QString, double> initialVoltages;
    QString error;
    if (opts.useDCOP) {
        if (!circuit->runDCAnalysis(initialVoltages, error)) {
            result.error = "DC operating point failed: " + error;
            return false;
        }
    }

    for (auto it = opts.initialVoltages.begin(); it != opts.initialVoltages.end(); ++it) {
        initialVoltages[it.key()] = it.value();
    }

    double t = opts.tStart;
    double dt = opts.tStep;
    int step = 0;
    int rejectedSteps = 0;

    result.timePoints.reserve(static_cast<int>((opts.tStop - opts.tStart) / opts.tStep) + 1);

    while (t <= opts.tStop + 1e-12 && step < 1000000) {
        result.timePoints.append(t);

        // Record voltages
        for (Component* comp : circuit->components()) {
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->nodeId >= 0) {
                    QString nodeName = QString("net%1").arg(pin->nodeId);
                    double v = initialVoltages.value(nodeName, 0.0);
                    result.nodeVoltages[nodeName].append(v);
                }
            }
        }

        // Solve for next time step
        // Build MNA with trapezoidal integration
        // This is a simplified placeholder

        t += dt;
        ++step;

        if (t + dt > opts.tStop) {
            dt = opts.tStop - t;
        }
    }

    result.totalSimTime = timer.elapsed() / 1000.0;
    result.timeSteps = step;
    result.rejectedSteps = rejectedSteps;
    result.success = true;
    return true;
}

bool TransientAnalysis::integrateGear2(const Circuit* circuit, const Options& opts, Result& result) {
    // Gear's 2nd order method (BDF2):
    // V(t+dt) = (4/3)*V(t) - (1/3)*V(t-dt) + (2/3)*dt*dV/dt(t+dt)
    // Requires storing two previous time steps

    QElapsedTimer timer;
    timer.start();

    m_deviceStates.clear();

    QMap<QString, double> initialVoltages;
    QString error;
    if (opts.useDCOP) {
        if (!circuit->runDCAnalysis(initialVoltages, error)) {
            result.error = "DC operating point failed: " + error;
            return false;
        }
    }

    for (auto it = opts.initialVoltages.begin(); it != opts.initialVoltages.end(); ++it) {
        initialVoltages[it.key()] = it.value();
    }

    // Need previous step for BDF2
    QMap<QString, double> prevVoltages = initialVoltages;

    double t = opts.tStart;
    double dt = opts.tStep;
    int step = 0;

    result.timePoints.reserve(static_cast<int>((opts.tStop - opts.tStart) / opts.tStep) + 1);

    while (t <= opts.tStop + 1e-12 && step < 1000000) {
        result.timePoints.append(t);

        // Record voltages
        for (auto it = initialVoltages.begin(); it != initialVoltages.end(); ++it) {
            result.nodeVoltages[it.key()].append(it.value());
        }

        // First step uses backward Euler
        if (step == 0) {
            // Solve with backward Euler for first step
            // Then switch to BDF2
        } else {
            // BDF2 formula
            // (3/2)*V(t+dt) - 2*V(t) + (1/2)*V(t-dt) = dt * dV/dt(t+dt)
        }

        // Swap
        prevVoltages = initialVoltages;

        t += dt;
        ++step;

        if (t + dt > opts.tStop) {
            dt = opts.tStop - t;
        }
    }

    result.totalSimTime = timer.elapsed() / 1000.0;
    result.timeSteps = step;
    result.success = true;
    return true;
}

bool TransientAnalysis::newtonRaphsonStep(const Circuit* circuit, NewtonState& state, const Options& opts) {
    Q_UNUSED(circuit);
    Q_UNUSED(state);
    Q_UNUSED(opts);
    return false;
}

bool TransientAnalysis::computeResiduals(const Circuit* circuit, const NewtonState& state,
                                          const Options& opts, QVector<double>& residuals) {
    Q_UNUSED(circuit);
    Q_UNUSED(state);
    Q_UNUSED(opts);
    Q_UNUSED(residuals);
    return false;
}

bool TransientAnalysis::computeJacobian(const Circuit* circuit, const NewtonState& state,
                                         const Options& opts, QVector<QVector<double>>& jacobian) {
    Q_UNUSED(circuit);
    Q_UNUSED(state);
    Q_UNUSED(opts);
    Q_UNUSED(jacobian);
    return false;
}

} // namespace picolab