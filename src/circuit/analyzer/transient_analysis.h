#pragma once

#include <QMap>
#include <QString>
#include <QVector>
#include <QVariant>
#include <functional>

namespace picolab {

class Circuit;

class TransientAnalysis {
public:
    struct Result {
        bool success = false;
        QString error;
        QVector<double> timePoints;
        QMap<QString, QVector<double>> nodeVoltages;  // node name -> voltage vector
        QMap<QString, QVector<double>> branchCurrents;  // element name -> current vector
        double totalSimTime = 0.0;
        int timeSteps = 0;
        int rejectedSteps = 0;
    };

    struct Options {
        double tStart = 0.0;
        double tStop = 1e-3;
        double tStep = 1e-6;
        double tMaxStep = 1e-5;
        double tMinStep = 1e-12;

        // Integration method
        enum class Method {
            BackwardEuler,
            Trapezoidal,
            Gear2
        } method = Method::Trapezoidal;

        // Convergence
        double relTol = 1e-3;
        double absTol = 1e-6;
        double voltTol = 1e-6;
        int maxIterations = 20;
        int maxRejections = 5;

        // Initial conditions
        QMap<QString, double> initialVoltages;  // node -> initial voltage
        bool useDCOP = true;  // Use DC operating point as initial condition

        // Output
        double tPrintStep = 0;  // 0 = every step
        QStringList outputNodes;  // Specific nodes to output (empty = all)
    };

    // Run transient analysis
    static Result run(const Circuit* circuit, const Options& options);
    static Result run(const Circuit* circuit);

    // Run transient with custom time control
    using TimeStepCallback = std::function<double(double currentTime, double suggestedStep)>;
    static Result runWithCallback(const Circuit* circuit,
                                   const Options& options,
                                   TimeStepCallback stepControl);

private:
    // Integration methods
    static bool integrateBackwardEuler(const Circuit* circuit, const Options& opts, Result& result);
    static bool integrateTrapezoidal(const Circuit* circuit, const Options& opts, Result& result);
    static bool integrateGear2(const Circuit* circuit, const Options& opts, Result& result);

    // Nonlinear solve at each time step (Newton-Raphson)
    struct NewtonState {
        QVector<double> x;          // Current solution vector
        QVector<double> xPrev;      // Previous time step solution
        QVector<double> dx;         // Update vector
        QVector<double> residuals;  // Residual vector
        int iteration = 0;
        bool converged = false;
    };

    static bool newtonRaphsonStep(const Circuit* circuit, NewtonState& state, const Options& opts);
    static bool computeResiduals(const Circuit* circuit, const NewtonState& state, const Options& opts, QVector<double>& residuals);
    static bool computeJacobian(const Circuit* circuit, const NewtonState& state, const Options& opts, QVector<QVector<double>>& jacobian);

    // Device models for transient
    struct DeviceState {
        // Capacitor
        double capPrevVoltage = 0.0;
        double capCurrVoltage = 0.0;
        double capCurrent = 0.0;

        // Inductor
        double indPrevCurrent = 0.0;
        double indCurrCurrent = 0.0;
        double indVoltage = 0.0;

        // Nonlinear elements (diodes, transistors)
        QMap<QString, double> parameters;
    };

    static QMap<const void*, DeviceState> m_deviceStates;  // Component pointer -> state
};

} // namespace picolab