#pragma once

#include <QVector>
#include <QString>
#include <QMap>
#include <QVariant>
#include <QJsonObject>
#include <QJsonArray>

#include "circuit.h"
#include "drc_checker.h"

namespace picolab {

class Component;
class Wire;

// Validation pipeline for circuit design rule checking
class ValidationPipeline {
public:
    enum class CheckType {
        NetlistExtraction,
        PinConflict,
        VoltageCompatibility,
        CurrentCompatibility,
        DRC,
        PeripheralMapping,
        PowerBudget
    };

    enum class Severity {
        Error,
        Warning,
        Info
    };

    struct Finding {
        CheckType check;
        Severity severity;
        QString code;
        QString message;
        QString description;
        Component* component = nullptr;
        Wire* wire = nullptr;
        QPointF location;
        QMap<QString, QVariant> data;  // Additional context

        QString toString() const;
        QJsonObject toJson() const;
    };

    struct Report {
        QString circuitName;
        QDateTime timestamp;
        QVector<Finding> findings;
        int errorCount = 0;
        int warningCount = 0;
        int infoCount = 0;

        bool hasErrors() const { return errorCount > 0; }
        bool isClean() const { return errorCount == 0 && warningCount == 0; }

        // Prototype readiness assessment
        enum class Readiness {
            Ready,           // No errors, minimal warnings
            ReadyWithNotes,  // No errors, some warnings
            NeedsReview,     // Errors present but not critical
            NotReady         // Critical errors
        };
        Readiness readiness = Readiness::Ready;

        QString summary() const;
        QJsonObject toJson() const;
    };

    struct Config {
        bool checkNetlistExtraction = true;
        bool checkPinConflicts = true;
        bool checkVoltageCompatibility = true;
        bool checkCurrentCompatibility = true;
        bool checkDRC = true;
        bool checkPeripheralMapping = true;
        bool checkPowerBudget = true;

        // Voltage compatibility thresholds
        double voltageMismatchTolerance = 0.3;  // V (e.g., 3.3V -> 3.0V is OK)
        bool allow5vTo3v3 = false;  // 5V output into 3.3V input (needs level shifter)

        // Current compatibility
        double currentMarginPercent = 20.0;  // Required margin on power nets

        // Power budget
        double maxTotalPowerW = 10.0;  // Max total power for prototype

        // Peripheral mapping
        bool requireUniquePeripheralAssignment = true;
    };

    // Default config instance
    static Config defaultConfig();

    // Run full validation pipeline
    static Report run(const Circuit* circuit, const Config& config = ValidationPipeline::defaultConfig());

    // Run specific checks
    static Report runChecks(const Circuit* circuit, const QVector<CheckType>& checks, const Config& config = ValidationPipeline::defaultConfig());

    // Individual check functions
    static QVector<Finding> checkNetlistExtraction(const Circuit* circuit);
    static QVector<Finding> checkPinConflicts(const Circuit* circuit);
    static QVector<Finding> checkVoltageCompatibility(const Circuit* circuit, const Config& config);
    static QVector<Finding> checkCurrentCompatibility(const Circuit* circuit, const Config& config);
    static QVector<Finding> checkDRC(const Circuit* circuit);
    static QVector<Finding> checkPeripheralMapping(const Circuit* circuit, const Config& config);
    static QVector<Finding> checkPowerBudget(const Circuit* circuit, const Config& config);

    // Helper: get pin voltage level from net
    static double getNetVoltage(const Circuit::Netlist& netlist, const QString& netName);
    static double getNetMaxCurrent(const Circuit::Netlist& netlist, const QString& netName);
    static QString getNetType(const Circuit::Netlist& netlist, const QString& netName);

    // Export report to JSON
    static QString exportToJson(const Report& report);
    static QString exportToHtml(const Report& report);
    static QString exportToMarkdown(const Report& report);

private:
    static void countFindings(const QVector<Finding>& findings, int& errors, int& warnings, int& infos);
    static Report::Readiness assessReadiness(int errors, int warnings);
};

} // namespace picolab