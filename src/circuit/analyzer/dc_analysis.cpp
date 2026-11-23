#include "dc_analysis.h"
#include "circuit.h"
#include <QElapsedTimer>
#include <cmath>
#include <algorithm>

namespace picolab {

// MNAMatrix implementation
DCAnalysis::MNAMatrix::MatrixData DCAnalysis::MNAMatrix::build(const Circuit* circuit) {
    MatrixData matrix;
    auto netlist = circuit->extractNetlist();

    // Map non-ground nodes to matrix indices
    int idx = 0;
    for (auto it = netlist.nodes.begin(); it != netlist.nodes.end(); ++it) {
        if (it.key() != 0) {  // Skip ground
            matrix.nodeToIndex[it.key()] = idx++;
        }
    }

    // Count voltage sources for MNA extension
    int vSourceIdx = 0;
    for (Component* comp : circuit->components()) {
        if (comp->componentType() == ComponentType::VoltageSource) {
            matrix.vSourceToIndex[comp->id().toInt() & 0xFFFF] = vSourceIdx++;
        }
    }

    matrix.size = idx + vSourceIdx;
    matrix.G = QVector<QVector<double>>(matrix.size, QVector<double>(matrix.size, 0.0));
    matrix.rhs = QVector<double>(matrix.size, 0.0);

    // Stamp all components
    for (Component* comp : circuit->components()) {
        switch (comp->componentType()) {
            case ComponentType::Resistor:
                stampResistor(matrix, comp);
                break;
            case ComponentType::Capacitor:
                stampCapacitor(matrix, comp, 0);  // DC: open circuit
                break;
            case ComponentType::Inductor:
                stampInductor(matrix, comp, 0);  // DC: short circuit
                break;
            case ComponentType::VoltageSource:
                stampVoltageSource(matrix, comp);
                break;
            case ComponentType::CurrentSource:
                stampCurrentSource(matrix, comp);
                break;
            default:
                break;
        }
    }

    return matrix;
}

bool DCAnalysis::MNAMatrix::solve(const MatrixData& matrix, QVector<double>& solution, QString& error) {
    int n = matrix.size;
    if (n == 0) {
        solution.clear();
        return true;
    }

    // Copy matrix for Gaussian elimination
    QVector<QVector<double>> A = matrix.G;
    QVector<double> b = matrix.rhs;
    solution = QVector<double>(n, 0.0);

    // Gaussian elimination with partial pivoting
    for (int i = 0; i < n; ++i) {
        // Find pivot
        int pivot = i;
        double maxVal = std::abs(A[i][i]);
        for (int j = i + 1; j < n; ++j) {
            double val = std::abs(A[j][i]);
            if (val > maxVal) {
                maxVal = val;
                pivot = j;
            }
        }

        if (maxVal < 1e-14) {
            // Singular or near-singular matrix
            error = QString("Singular matrix at row %1").arg(i);
            return false;
        }

        if (pivot != i) {
            std::swap(A[pivot], A[i]);
            std::swap(b[pivot], b[i]);
        }

        // Normalize pivot row
        double piv = A[i][i];
        for (int j = i; j < n; ++j) {
            A[i][j] /= piv;
        }
        b[i] /= piv;

        // Eliminate other rows (Gauss-Jordan for better stability)
        for (int k = 0; k < n; ++k) {
            if (k == i) continue;
            double factor = A[k][i];
            if (std::abs(factor) < 1e-14) continue;
            for (int j = i; j < n; ++j) {
                A[k][j] -= factor * A[i][j];
            }
            b[k] -= factor * b[i];
        }
    }

    solution = b;
    return true;
}

// Component stamping functions
void DCAnalysis::stampResistor(MNAMatrix::MatrixData& m, const Component* comp) {
    double r = comp->parameter("resistance").toDouble();
    if (r <= 0) return;
    double g = 1.0 / r;

    const Pin* p1 = comp->pin("1");
    const Pin* p2 = comp->pin("2");
    if (!p1 || !p2) return;

    int n1 = p1->nodeId;
    int n2 = p2->nodeId;

    if (m.nodeToIndex.contains(n1) && m.nodeToIndex.contains(n2)) {
        int i1 = m.nodeToIndex[n1];
        int i2 = m.nodeToIndex[n2];
        m.G[i1][i1] += g;
        m.G[i2][i2] += g;
        m.G[i1][i2] -= g;
        m.G[i2][i1] -= g;
    } else if (m.nodeToIndex.contains(n1)) {
        int i1 = m.nodeToIndex[n1];
        m.G[i1][i1] += g;
    } else if (m.nodeToIndex.contains(n2)) {
        int i2 = m.nodeToIndex[n2];
        m.G[i2][i2] += g;
    }
}

void DCAnalysis::stampCapacitor(MNAMatrix::MatrixData& m, const Component* comp, double freq) {
    // DC analysis: capacitor is open circuit (no stamp needed)
    // For AC: would add jωC to diagonal
    Q_UNUSED(m);
    Q_UNUSED(comp);
    Q_UNUSED(freq);
}

void DCAnalysis::stampInductor(MNAMatrix::MatrixData& m, const Component* comp, double freq) {
    // DC analysis: inductor is short circuit
    // Add very small resistance (1mΩ) to avoid singularity
    double r = 1e-3;
    double g = 1.0 / r;

    const Pin* p1 = comp->pin("1");
    const Pin* p2 = comp->pin("2");
    if (!p1 || !p2) return;

    int n1 = p1->nodeId;
    int n2 = p2->nodeId;

    if (m.nodeToIndex.contains(n1) && m.nodeToIndex.contains(n2)) {
        int i1 = m.nodeToIndex[n1];
        int i2 = m.nodeToIndex[n2];
        m.G[i1][i1] += g;
        m.G[i2][i2] += g;
        m.G[i1][i2] -= g;
        m.G[i2][i1] -= g;
    }
}

void DCAnalysis::stampVoltageSource(MNAMatrix::MatrixData& m, const Component* comp) {
    // MNA stamp for independent voltage source
    // Adds equation: Vp - Vn = Vsource
    // Adds row/column for current through voltage source

    const Pin* pp = comp->pin("+");
    const Pin* pn = comp->pin("-");
    if (!pp || !pn) return;

    int np = pp->nodeId;
    int nn = pn->nodeId;

    // Voltage source index in extended matrix
    int vsrcIdx = m.nodeToIndex.size() + m.vSourceToIndex.value(comp->id().toInt() & 0xFFFF, -1);
    if (vsrcIdx < 0) return;

    double v = comp->parameter("dc_value").toDouble();

    if (np != 0 && m.nodeToIndex.contains(np)) {
        int ip = m.nodeToIndex[np];
        m.G[ip][vsrcIdx] += 1.0;
        m.G[vsrcIdx][ip] += 1.0;
    }
    if (nn != 0 && m.nodeToIndex.contains(nn)) {
        int in = m.nodeToIndex[nn];
        m.G[in][vsrcIdx] -= 1.0;
        m.G[vsrcIdx][in] -= 1.0;
    }

    m.rhs[vsrcIdx] = v;
}

void DCAnalysis::stampCurrentSource(MNAMatrix::MatrixData& m, const Component* comp) {
    double i = comp->parameter("dc_value").toDouble();

    const Pin* pp = comp->pin("+");
    const Pin* pn = comp->pin("-");
    if (!pp || !pn) return;

    int np = pp->nodeId;
    int nn = pn->nodeId;

    if (np != 0 && m.nodeToIndex.contains(np)) {
        m.rhs[m.nodeToIndex[np]] -= i;  // Current leaving positive terminal
    }
    if (nn != 0 && m.nodeToIndex.contains(nn)) {
        m.rhs[m.nodeToIndex[nn]] += i;  // Current entering negative terminal
    }
}

void DCAnalysis::stampVCCS(MNAMatrix::MatrixData& m, const Component* comp) {
    Q_UNUSED(m);
    Q_UNUSED(comp);
    // Voltage-controlled current source: Iout = gm * (V+ - V-)
    // Not implemented yet
}

void DCAnalysis::stampVCVS(MNAMatrix::MatrixData& m, const Component* comp) {
    Q_UNUSED(m);
    Q_UNUSED(comp);
    // Voltage-controlled voltage source: Vout = A * (V+ - V-)
    // Not implemented yet
}

void DCAnalysis::stampCCCS(MNAMatrix::MatrixData& m, const Component* comp) {
    Q_UNUSED(m);
    Q_UNUSED(comp);
    // Current-controlled current source: Iout = beta * Icontrol
    // Not implemented yet
}

void DCAnalysis::stampCCVS(MNAMatrix::MatrixData& m, const Component* comp) {
    Q_UNUSED(m);
    Q_UNUSED(comp);
    // Current-controlled voltage source: Vout = r * Icontrol
    // Not implemented yet
}

// DCAnalysis public methods
DCAnalysis::Result DCAnalysis::run(const Circuit* circuit, const Options& options) {
    Result result;
    QElapsedTimer timer;
    timer.start();

    QString error;
    QMap<QString, double> nodeVoltages;

    if (!circuit->runDCAnalysis(nodeVoltages, error)) {
        result.success = false;
        result.error = error;
        result.solveTimeMs = static_cast<double>(timer.elapsed());
        return result;
    }

    result.success = true;
    result.nodeVoltages = nodeVoltages;
    result.solveTimeMs = static_cast<double>(timer.elapsed());

    // Calculate branch currents and powers
    for (Component* comp : circuit->components()) {
        if (comp->componentType() == ComponentType::Resistor) {
            const Pin* p1 = comp->pin("1");
            const Pin* p2 = comp->pin("2");
            if (p1 && p2) {
                double v1 = nodeVoltages.value(QString("net%1").arg(p1->nodeId), 0.0);
                double v2 = nodeVoltages.value(QString("net%1").arg(p2->nodeId), 0.0);
                double r = comp->parameter("resistance").toDouble();
                if (r > 0) {
                    double i = (v1 - v2) / r;
                    result.branchCurrents[comp->id()] = i;
                    double p = i * i * r;
                    result.elementPowers[comp->id()] = p;
                    result.totalPower += p;
                }
            }
        } else if (comp->componentType() == ComponentType::VoltageSource) {
            // Current through voltage source would need extended matrix solution
            // Simplified: compute from connected resistors
            const Pin* pp = comp->pin("+");
            const Pin* pn = comp->pin("-");
            if (pp && pn) {
                double v1 = nodeVoltages.value(QString("net%1").arg(pp->nodeId), 0.0);
                double v2 = nodeVoltages.value(QString("net%1").arg(pn->nodeId), 0.0);
                double vSource = comp->parameter("dc_value").toDouble();
                // Approximate - in reality need MNA extended solution
                result.branchCurrents[comp->id()] = 0.0;
            }
        } else if (comp->componentType() == ComponentType::CurrentSource) {
            double i = comp->parameter("dc_value").toDouble();
            result.branchCurrents[comp->id()] = i;
        }
    }

    return result;
}

DCAnalysis::SweepResult DCAnalysis::runSweep(const Circuit* circuit,
                                              const QString& sourceName,
                                              double start, double stop, double step,
                                              const Options& options) {
    SweepResult result;
    result.success = false;

    if (step <= 0 || start >= stop) {
        result.error = "Invalid sweep parameters";
        return result;
    }

    // Find source component
    Component* source = nullptr;
    for (Component* comp : circuit->components()) {
        if (comp->id() == sourceName) {
            source = comp;
            break;
        }
    }

    if (!source || (source->componentType() != ComponentType::VoltageSource &&
                    source->componentType() != ComponentType::CurrentSource)) {
        result.error = QString("Source '%1' not found or not a voltage/current source").arg(sourceName);
        return result;
    }

    double originalValue = source->parameter("dc_value").toDouble();
    QVector<double> sweepValues;
    QMap<QString, QVector<double>> waveforms;

    for (double v = start; v <= stop + 1e-12; v += step) {
        sweepValues.append(v);
        source->setParameter("dc_value", v);

        QString error;
        QMap<QString, double> nodeVoltages;
        if (circuit->runDCAnalysis(nodeVoltages, error)) {
            for (auto it = nodeVoltages.begin(); it != nodeVoltages.end(); ++it) {
                waveforms[it.key()].append(it.value());
            }
        }
    }

    // Restore original value
    source->setParameter("dc_value", originalValue);

    result.success = true;
    result.sweepValues = sweepValues;
    result.waveforms = waveforms;

    return result;
}

} // namespace picolab