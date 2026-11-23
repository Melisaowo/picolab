#include "drc_checker.h"
#include "circuit.h"
#include <QSet>
#include <cmath>
#include <algorithm>

namespace picolab {

DRCChecker::Config DRCChecker::s_config = DRCChecker::Config();

DRCChecker::Config DRCChecker::config() {
    return s_config;
}

void DRCChecker::setConfig(const Config& config) {
    s_config = config;
}

QString DRCChecker::Violation::toString() const {
    QString sevStr;
    switch (severity) {
        case Severity::Error: sevStr = "ERROR"; break;
        case Severity::Warning: sevStr = "WARNING"; break;
        case Severity::Info: sevStr = "INFO"; break;
    }

    QString ruleStr;
    switch (rule) {
        case RuleId::FloatingPin: ruleStr = "FloatingPin"; break;
        case RuleId::ShortCircuit: ruleStr = "ShortCircuit"; break;
        case RuleId::MissingGround: ruleStr = "MissingGround"; break;
        case RuleId::MissingSource: ruleStr = "MissingSource"; break;
        case RuleId::UnconnectedWire: ruleStr = "UnconnectedWire"; break;
        case RuleId::OverlappingComponents: ruleStr = "OverlappingComponents"; break;
        case RuleId::WireCrossing: ruleStr = "WireCrossing"; break;
        case RuleId::ComponentOffGrid: ruleStr = "ComponentOffGrid"; break;
        case RuleId::PinTooClose: ruleStr = "PinTooClose"; break;
        case RuleId::ExcessiveVoltage: ruleStr = "ExcessiveVoltage"; break;
        case RuleId::ExcessiveCurrent: ruleStr = "ExcessiveCurrent"; break;
        case RuleId::PowerDissipation: ruleStr = "PowerDissipation"; break;
        case RuleId::FloatingNet: ruleStr = "FloatingNet"; break;
        case RuleId::MinTraceWidth: ruleStr = "MinTraceWidth"; break;
        case RuleId::MinTraceSpacing: ruleStr = "MinTraceSpacing"; break;
        case RuleId::MinViaSize: ruleStr = "MinViaSize"; break;
        case RuleId::MaxCurrentDensity: ruleStr = "MaxCurrentDensity"; break;
    }

    QString locStr;
    if (!location.isNull()) {
        locStr = QString(" at (%1, %2)").arg(location.x()).arg(location.y());
    }

    return QString("[%1] %2: %3%4").arg(sevStr).arg(ruleStr).arg(message).arg(locStr);
}

QVector<DRCChecker::Rule> DRCChecker::defaultRules() {
    QVector<Rule> rules;

    // FloatingPin
    {
        Rule rule;
        rule.id = RuleId::FloatingPin;
        rule.name = "Floating Pin";
        rule.description = "Component pin is not connected to any net";
        rule.defaultSeverity = Severity::Warning;
        rule.enabled = true;
        rule.parameters = QVariant();
        rule.check = [](const Circuit* circuit) -> QVector<Violation> {
            QVector<Violation> violations;
            for (Component* comp : circuit->components()) {
                if (comp->componentType() == ComponentType::MCU) continue;  // MCU has many pins
                for (int i = 0; i < comp->pinCount(); ++i) {
                    const Pin* pin = comp->pin(i);
                    if (!pin) continue;

                    bool connected = false;
                    for (Wire* wire : circuit->wires()) {
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            connected = true;
                            break;
                        }
                    }
                    if (!connected) {
                        Violation v;
                        v.rule = RuleId::FloatingPin;
                        v.severity = Severity::Warning;
                        v.message = QString("Pin %1 on %2 is not connected").arg(pin->name).arg(comp->id());
                        v.component = comp;
                        v.location = comp->pinGlobalPos(*pin);
                        violations.append(v);
                    }
                }
            }
            return violations;
        };
        rules.append(rule);
    }

    // ShortCircuit
    {
        Rule rule;
        rule.id = RuleId::ShortCircuit;
        rule.name = "Short Circuit";
        rule.description = "Wire connects two pins of the same component";
        rule.defaultSeverity = Severity::Error;
        rule.enabled = true;
        rule.parameters = QVariant();
        rule.check = [](const Circuit* circuit) -> QVector<Violation> {
            QVector<Violation> violations;
            for (Wire* wire : circuit->wires()) {
                if (wire->startComponent() == wire->endComponent() &&
                    wire->startPinName() == wire->endPinName()) {
                    Violation v;
                    v.rule = RuleId::ShortCircuit;
                    v.severity = Severity::Error;
                    v.message = QString("Wire creates short on %1:%2")
                               .arg(wire->startComponent()->id())
                               .arg(wire->startPinName());
                    v.wire = wire;
                    v.location = wire->points().first();
                    violations.append(v);
                }
            }
            return violations;
        };
        rules.append(rule);
    }

    // MissingGround
    {
        Rule rule;
        rule.id = RuleId::MissingGround;
        rule.name = "Missing Ground";
        rule.description = "Circuit has no ground reference";
        rule.defaultSeverity = Severity::Error;
        rule.enabled = true;
        rule.parameters = QVariant();
        rule.check = [](const Circuit* circuit) -> QVector<Violation> {
            QVector<Violation> violations;
            bool hasGround = false;
            for (Component* comp : circuit->components()) {
                if (comp->componentType() == ComponentType::Ground) {
                    hasGround = true;
                    break;
                }
            }
            if (!hasGround) {
                Violation v;
                v.rule = RuleId::MissingGround;
                v.severity = Severity::Error;
                v.message = "Circuit must have a ground reference (GND component)";
                violations.append(v);
            }
            return violations;
        };
        rules.append(rule);
    }

    // MissingSource
    {
        Rule rule;
        rule.id = RuleId::MissingSource;
        rule.name = "Missing Source";
        rule.description = "Circuit has no voltage or current source";
        rule.defaultSeverity = Severity::Warning;
        rule.enabled = true;
        rule.parameters = QVariant();
        rule.check = [](const Circuit* circuit) -> QVector<Violation> {
            QVector<Violation> violations;
            bool hasSource = false;
            for (Component* comp : circuit->components()) {
                if (comp->componentType() == ComponentType::VoltageSource ||
                    comp->componentType() == ComponentType::CurrentSource) {
                    hasSource = true;
                    break;
                }
            }
            if (!hasSource) {
                Violation v;
                v.rule = RuleId::MissingSource;
                v.severity = Severity::Warning;
                v.message = "Circuit has no voltage or current source - DC analysis will not work";
                violations.append(v);
            }
            return violations;
        };
        rules.append(rule);
    }

    // OverlappingComponents
    {
        Rule rule;
        rule.id = RuleId::OverlappingComponents;
        rule.name = "Overlapping Components";
        rule.description = "Two components have overlapping bounding boxes";
        rule.defaultSeverity = Severity::Warning;
        rule.enabled = true;
        rule.parameters = QVariant();
        rule.check = [](const Circuit* circuit) -> QVector<Violation> {
            QVector<Violation> violations;
            const auto& comps = circuit->components();
            qsizetype compCount = comps.size();
            for (qsizetype i = 0; i < compCount; ++i) {
                for (qsizetype j = i + 1; j < compCount; ++j) {
                    Component* a = comps[i];
                    Component* b = comps[j];

                    QRectF ra = a->sceneBoundingRect();
                    QRectF rb = b->sceneBoundingRect();

                    if (ra.intersects(rb)) {
                        Violation v;
                        v.rule = RuleId::OverlappingComponents;
                        v.severity = Severity::Warning;
                        v.message = QString("Components %1 and %2 overlap").arg(a->id()).arg(b->id());
                        v.component = a;
                        v.location = ra.center();
                        violations.append(v);
                    }
                }
            }
            return violations;
        };
        rules.append(rule);
    }

    // WireCrossing
    {
        Rule rule;
        rule.id = RuleId::WireCrossing;
        rule.name = "Wire Crossing";
        rule.description = "Two wires cross without a junction";
        rule.defaultSeverity = Severity::Error;
        rule.enabled = true;
        rule.parameters = QVariant();
        rule.check = [](const Circuit* circuit) -> QVector<Violation> {
            QVector<Violation> violations;
            if (s_config.allowWireCrossings) return violations;

            const auto& wires = circuit->wires();
            qsizetype wireCount = wires.size();
            for (qsizetype i = 0; i < wireCount; ++i) {
                for (qsizetype j = i + 1; j < wireCount; ++j) {
                    Wire* a = wires[i];
                    Wire* b = wires[j];

                    for (int ai = 1; ai < a->points().size(); ++ai) {
                        for (int bi = 1; bi < b->points().size(); ++bi) {
                            QPointF a1 = a->points()[ai-1], a2 = a->points()[ai];
                            QPointF b1 = b->points()[bi-1], b2 = b->points()[bi];

                            // Skip shared endpoints
                            if (a1 == b1 || a1 == b2 || a2 == b1 || a2 == b2) continue;

                            if (segmentsIntersect(a1, a2, b1, b2)) {
                                Violation v;
                                v.rule = RuleId::WireCrossing;
                                v.severity = Severity::Error;
                                v.message = "Wires cross without junction";
                                v.wire = a;
                                v.location = a1;  // Approximate
                                violations.append(v);
                            }
                        }
                    }
                }
            }
            return violations;
        };
        rules.append(rule);
    }

    return rules;
}

QVector<DRCChecker::Violation> DRCChecker::check(const Circuit* circuit, const QVector<Rule>& rules) {
    QVector<Violation> allViolations;

    for (const auto& rule : rules) {
        if (!rule.enabled || !rule.check) continue;
        QVector<Violation> violations = rule.check(circuit);
        for (auto& v : violations) {
            if (v.severity == Severity::Warning && rule.defaultSeverity == Severity::Error) {
                v.severity = Severity::Error;
            }
            allViolations.append(v);
        }
    }

    return allViolations;
}

QVector<DRCChecker::Violation> DRCChecker::check(const Circuit* circuit, const QVector<RuleId>& ruleIds) {
    QVector<Rule> allRules = defaultRules();
    QVector<Rule> selectedRules;

    for (RuleId id : ruleIds) {
        for (const auto& rule : allRules) {
            if (rule.id == id) {
                selectedRules.append(rule);
                break;
            }
        }
    }

    return check(circuit, selectedRules);
}

QVector<DRCChecker::Violation> DRCChecker::checkConnectivity(const Circuit* circuit) {
    return check(circuit, {RuleId::FloatingPin, RuleId::ShortCircuit, RuleId::MissingGround, RuleId::MissingSource, RuleId::UnconnectedWire});
}

QVector<DRCChecker::Violation> DRCChecker::checkGeometry(const Circuit* circuit) {
    return check(circuit, {RuleId::OverlappingComponents, RuleId::WireCrossing, RuleId::ComponentOffGrid, RuleId::PinTooClose});
}

QVector<DRCChecker::Violation> DRCChecker::checkElectrical(const Circuit* circuit) {
    return check(circuit, {RuleId::ExcessiveVoltage, RuleId::ExcessiveCurrent, RuleId::PowerDissipation, RuleId::FloatingNet});
}

QVector<DRCChecker::Violation> DRCChecker::checkDesignRules(const Circuit* circuit) {
    return check(circuit, {RuleId::MinTraceWidth, RuleId::MinTraceSpacing, RuleId::MinViaSize, RuleId::MaxCurrentDensity});
}

// Geometry helpers
bool DRCChecker::segmentsIntersect(const QPointF& a1, const QPointF& a2,
                                    const QPointF& b1, const QPointF& b2) {
    auto ccw = [](const QPointF& a, const QPointF& b, const QPointF& c) -> bool {
        return (c.y() - a.y()) * (b.x() - a.x()) > (b.y() - a.y()) * (c.x() - a.x());
    };

    bool intersect = ccw(a1, b1, b2) != ccw(a2, b1, b2) &&
                     ccw(a1, a2, b1) != ccw(a1, a2, b2);

    // Check for collinear overlap
    if (!intersect) {
        auto onSegment = [](const QPointF& p, const QPointF& a, const QPointF& b) -> bool {
            return std::min(a.x(), b.x()) <= p.x() + 1e-9 && p.x() <= std::max(a.x(), b.x()) + 1e-9 &&
                   std::min(a.y(), b.y()) <= p.y() + 1e-9 && p.y() <= std::max(a.y(), b.y()) + 1e-9;
        };

        auto orientation = [](const QPointF& a, const QPointF& b, const QPointF& c) -> double {
            return (b.y() - a.y()) * (c.x() - b.x()) - (b.x() - a.x()) * (c.y() - b.y());
        };

        double o1 = orientation(a1, a2, b1);
        double o2 = orientation(a1, a2, b2);
        double o3 = orientation(b1, b2, a1);
        double o4 = orientation(b1, b2, a2);

        if (std::abs(o1) < 1e-9 && onSegment(b1, a1, a2)) return true;
        if (std::abs(o2) < 1e-9 && onSegment(b2, a1, a2)) return true;
        if (std::abs(o3) < 1e-9 && onSegment(a1, b1, b2)) return true;
        if (std::abs(o4) < 1e-9 && onSegment(a2, b1, b2)) return true;
    }

    return intersect;
}

double DRCChecker::segmentDistance(const QPointF& a1, const QPointF& a2,
                                    const QPointF& b1, const QPointF& b2) {
    // Simplified: return minimum distance between endpoints
    auto dist = [](const QPointF& p, const QPointF& q) {
        return std::hypot(p.x() - q.x(), p.y() - q.y());
    };

    double d1 = dist(a1, b1);
    double d2 = dist(a1, b2);
    double d3 = dist(a2, b1);
    double d4 = dist(a2, b2);

    return std::min(std::min(d1, d2), std::min(d3, d4));
}

bool DRCChecker::pointOnSegment(const QPointF& p, const QPointF& a, const QPointF& b) {
    return std::min(a.x(), b.x()) <= p.x() + 1e-9 && p.x() <= std::max(a.x(), b.x()) + 1e-9 &&
           std::min(a.y(), b.y()) <= p.y() + 1e-9 && p.y() <= std::max(a.y(), b.y()) + 1e-9;
}

} // namespace picolab