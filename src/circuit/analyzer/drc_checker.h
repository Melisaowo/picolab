#pragma once

#include <QVector>
#include <QString>
#include <QRectF>
#include <QPointF>
#include <QVariant>

namespace picolab {

class Component;
class Wire;
class Circuit;

class DRCChecker {
public:
    enum class Severity {
        Error,
        Warning,
        Info
    };

    enum class RuleId {
        // Connectivity
        FloatingPin,
        ShortCircuit,
        MissingGround,
        MissingSource,
        UnconnectedWire,

        // Geometry
        OverlappingComponents,
        WireCrossing,
        ComponentOffGrid,
        PinTooClose,

        // Electrical
        ExcessiveVoltage,
        ExcessiveCurrent,
        PowerDissipation,
        FloatingNet,

        // Design rules
        MinTraceWidth,
        MinTraceSpacing,
        MinViaSize,
        MaxCurrentDensity
    };

    struct Violation {
        RuleId rule;
        Severity severity;
        QString message;
        QString description;
        Component* component = nullptr;
        Wire* wire = nullptr;
        QPointF location;
        QVariant data;  // Rule-specific data

        QString toString() const;
    };

    struct Rule {
        RuleId id;
        QString name;
        QString description;
        Severity defaultSeverity = Severity::Warning;
        bool enabled = true;
        QVariant parameters;  // Rule-specific parameters

        // Validation function
        std::function<QVector<Violation>(const Circuit*)> check;
    };

    // Built-in rule set
    static QVector<Rule> defaultRules();

    // Run all enabled rules
    static QVector<Violation> check(const Circuit* circuit, const QVector<Rule>& rules = defaultRules());

    // Run specific rules
    static QVector<Violation> check(const Circuit* circuit, const QVector<RuleId>& ruleIds);

    // Individual rule checks
    static QVector<Violation> checkConnectivity(const Circuit* circuit);
    static QVector<Violation> checkGeometry(const Circuit* circuit);
    static QVector<Violation> checkElectrical(const Circuit* circuit);
    static QVector<Violation> checkDesignRules(const Circuit* circuit);

    // Rule configuration
    struct Config {
        double gridSize = 10.0;  // Grid snap size
        double minPinSpacing = 5.0;
        double minTraceWidth = 0.2;  // mm
        double minTraceSpacing = 0.2;  // mm
        double maxVoltage = 50.0;  // V
        double maxCurrent = 1.0;  // A
        double maxPower = 0.5;  // W per component
        bool allowWireCrossings = false;
    };

    static void setConfig(const Config& config);
    static Config config();

private:
    static Config s_config;
    // Geometry helpers
    static bool segmentsIntersect(const QPointF& a1, const QPointF& a2,
                                   const QPointF& b1, const QPointF& b2);
    static double segmentDistance(const QPointF& a1, const QPointF& a2,
                                   const QPointF& b1, const QPointF& b2);
    static bool pointOnSegment(const QPointF& p, const QPointF& a, const QPointF& b);
};

} // namespace picolab