#pragma once

#include <QMap>
#include <QString>
#include <QVector>
#include <QVariant>
#include <memory>

namespace picolab {

class Component;
class Circuit;

class DCAnalysis {
public:
    struct Result {
        bool success = false;
        QString error;
        QMap<QString, double> nodeVoltages;  // node name -> voltage
        QMap<QString, double> branchCurrents;  // element name -> current
        QMap<QString, double> elementPowers;  // element name -> power
        double totalPower = 0.0;
        int iterations = 0;
        double solveTimeMs = 0.0;
    };

    struct Options {
        double tolerance = 1e-6;
        int maxIterations = 100;
        bool useSparseMatrix = true;
        bool verbose = false;
    };

    // Run DC operating point analysis
    static Result run(const Circuit* circuit, const Options& options);
    static Result run(const Circuit* circuit);

    // Run DC sweep analysis
    struct SweepResult {
        bool success = false;
        QString error;
        QVector<double> sweepValues;
        QMap<QString, QVector<double>> waveforms;  // node/element -> voltage/current vector
    };

    static SweepResult runSweep(const Circuit* circuit,
                                const QString& sourceName,
                                double start, double stop, double step,
                                const Options& options);
    static SweepResult runSweep(const Circuit* circuit,
                                const QString& sourceName,
                                double start, double stop, double step);

private:
    // Modified Nodal Analysis (MNA) matrix builder
    class MNAMatrix {
    public:
        struct MatrixData {
            int size = 0;
            QVector<QVector<double>> G;  // Conductance matrix
            QVector<QVector<double>> C;  // Capacitance matrix (for transient)
            QVector<double> rhs;         // Right-hand side vector
            QMap<int, int> nodeToIndex;  // Node ID -> matrix index
            QMap<int, int> vSourceToIndex;  // Voltage source -> matrix index
        };

        static MatrixData build(const Circuit* circuit);
        static bool solve(const MatrixData& matrix, QVector<double>& solution, QString& error);
    };

    // Component stamping functions
    static void stampResistor(MNAMatrix::MatrixData& m, const Component* comp);
    static void stampCapacitor(MNAMatrix::MatrixData& m, const Component* comp, double freq = 0);
    static void stampInductor(MNAMatrix::MatrixData& m, const Component* comp, double freq = 0);
    static void stampVoltageSource(MNAMatrix::MatrixData& m, const Component* comp);
    static void stampCurrentSource(MNAMatrix::MatrixData& m, const Component* comp);
    static void stampVCCS(MNAMatrix::MatrixData& m, const Component* comp);  // Voltage-controlled current source
    static void stampVCVS(MNAMatrix::MatrixData& m, const Component* comp);  // Voltage-controlled voltage source
    static void stampCCCS(MNAMatrix::MatrixData& m, const Component* comp);  // Current-controlled current source
    static void stampCCVS(MNAMatrix::MatrixData& m, const Component* comp);  // Current-controlled voltage source
};

} // namespace picolab