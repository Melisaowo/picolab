#include "validation_pipeline.h"
#include "component.h"
#include "netlist.h"
#include <QDateTime>
#include <QJsonDocument>
#include <QSet>
#include <algorithm>

namespace picolab {

// Finding implementation
QString ValidationPipeline::Finding::toString() const {
    QString sevStr;
    switch (severity) {
        case Severity::Error: sevStr = "ERROR"; break;
        case Severity::Warning: sevStr = "WARNING"; break;
        case Severity::Info: sevStr = "INFO"; break;
    }

    QString checkStr;
    switch (check) {
        case CheckType::NetlistExtraction: checkStr = "NetlistExtraction"; break;
        case CheckType::PinConflict: checkStr = "PinConflict"; break;
        case CheckType::VoltageCompatibility: checkStr = "VoltageCompatibility"; break;
        case CheckType::CurrentCompatibility: checkStr = "CurrentCompatibility"; break;
        case CheckType::DRC: checkStr = "DRC"; break;
        case CheckType::PeripheralMapping: checkStr = "PeripheralMapping"; break;
        case CheckType::PowerBudget: checkStr = "PowerBudget"; break;
    }

    QString locStr;
    if (!location.isNull()) {
        locStr = QString(" at (%1, %2)").arg(location.x()).arg(location.y());
    }

    QString compStr;
    if (component) {
        compStr = QString(" [%1]").arg(component->id());
    }

    return QString("[%1] %2: %3%4%5").arg(sevStr).arg(checkStr).arg(message).arg(locStr).arg(compStr);
}

QJsonObject ValidationPipeline::Finding::toJson() const {
    QJsonObject obj;
    obj["check"] = static_cast<int>(check);
    obj["severity"] = static_cast<int>(severity);
    obj["code"] = code;
    obj["message"] = message;
    obj["description"] = description;

    if (component) {
        obj["component"] = component->id();
    }
    if (wire) {
        obj["wire"] = "wire";
    }
    if (!location.isNull()) {
        QJsonObject loc;
        loc["x"] = location.x();
        loc["y"] = location.y();
        obj["location"] = loc;
    }
    if (!data.isEmpty()) {
        QJsonObject dataObj;
        for (auto it = data.constBegin(); it != data.constEnd(); ++it) {
            dataObj[it.key()] = QJsonValue::fromVariant(it.value());
        }
        obj["data"] = dataObj;
    }
    return obj;
}

// Report implementation
QString ValidationPipeline::Report::summary() const {
    QString readinessStr;
    switch (readiness) {
        case Readiness::Ready: readinessStr = "READY FOR PROTOTYPE"; break;
        case Readiness::ReadyWithNotes: readinessStr = "READY WITH NOTES"; break;
        case Readiness::NeedsReview: readinessStr = "NEEDS REVIEW"; break;
        case Readiness::NotReady: readinessStr = "NOT READY"; break;
    }

    return QString("%1: %2 errors, %3 warnings, %4 info")
        .arg(readinessStr)
        .arg(errorCount)
        .arg(warningCount)
        .arg(infoCount);
}

QJsonObject ValidationPipeline::Report::toJson() const {
    QJsonObject obj;
    obj["circuitName"] = circuitName;
    obj["timestamp"] = timestamp.toString(Qt::ISODate);
    obj["errorCount"] = errorCount;
    obj["warningCount"] = warningCount;
    obj["infoCount"] = infoCount;
    obj["readiness"] = static_cast<int>(readiness);

    QJsonArray findingsArray;
    for (const auto& f : findings) {
        findingsArray.append(f.toJson());
    }
    obj["findings"] = findingsArray;

    return obj;
}

// ValidationPipeline implementation
ValidationPipeline::Report ValidationPipeline::run(const Circuit* circuit, const Config& config) {
    QVector<CheckType> allChecks = {
        CheckType::NetlistExtraction,
        CheckType::PinConflict,
        CheckType::VoltageCompatibility,
        CheckType::CurrentCompatibility,
        CheckType::DRC,
        CheckType::PeripheralMapping,
        CheckType::PowerBudget
    };
    return runChecks(circuit, allChecks, config);
}

ValidationPipeline::Report ValidationPipeline::runChecks(const Circuit* circuit, const QVector<CheckType>& checks, const Config& config) {
    Report report;
    report.circuitName = circuit->name();
    report.timestamp = QDateTime::currentDateTime();

    for (CheckType check : checks) {
        QVector<Finding> findings;
        switch (check) {
            case CheckType::NetlistExtraction:
                if (config.checkNetlistExtraction) findings = checkNetlistExtraction(circuit);
                break;
            case CheckType::PinConflict:
                if (config.checkPinConflicts) findings = checkPinConflicts(circuit);
                break;
            case CheckType::VoltageCompatibility:
                if (config.checkVoltageCompatibility) findings = checkVoltageCompatibility(circuit, config);
                break;
            case CheckType::CurrentCompatibility:
                if (config.checkCurrentCompatibility) findings = checkCurrentCompatibility(circuit, config);
                break;
            case CheckType::DRC:
                if (config.checkDRC) findings = checkDRC(circuit);
                break;
            case CheckType::PeripheralMapping:
                if (config.checkPeripheralMapping) findings = checkPeripheralMapping(circuit, config);
                break;
            case CheckType::PowerBudget:
                if (config.checkPowerBudget) findings = checkPowerBudget(circuit, config);
                break;
        }
        report.findings.append(findings);
    }

    // Count findings
    countFindings(report.findings, report.errorCount, report.warningCount, report.infoCount);
    report.readiness = assessReadiness(report.errorCount, report.warningCount);

    return report;
}

QVector<ValidationPipeline::Finding> ValidationPipeline::checkNetlistExtraction(const Circuit* circuit) {
    QVector<Finding> findings;

    // Extract netlist
    Netlist netlist = NetlistBuilder::buildFromCircuit(circuit->components(), circuit->wires());

    // Check: at least one ground node
    bool hasGround = false;
    for (auto it = netlist.nodes().constBegin(); it != netlist.nodes().constEnd(); ++it) {
        if (it.value().isGround) {
            hasGround = true;
            break;
        }
    }
    if (!hasGround) {
        Finding f;
        f.check = CheckType::NetlistExtraction;
        f.severity = Severity::Error;
        f.code = "NO_GROUND";
        f.message = "No ground reference found in netlist";
        f.description = "Every circuit must have a ground (GND) component for reference.";
        findings.append(f);
    }

    // Check: floating nets (nets with only one connection)
    for (auto it = netlist.nodes().constBegin(); it != netlist.nodes().constEnd(); ++it) {
        const auto& node = it.value();
        if (!node.isGround && node.connections.size() == 1) {
            Finding f;
            f.check = CheckType::NetlistExtraction;
            f.severity = Severity::Warning;
            f.code = "FLOATING_NET";
            f.message = QString("Net '%1' has only one connection (floating)").arg(node.name);
            f.description = "Floating nets may indicate unconnected pins. Verify intentional.";
            if (!node.connections.isEmpty()) {
                f.component = node.connections.first().first;
                f.location = f.component->pinGlobalPos(node.connections.first().second);
            }
            f.data["netName"] = node.name;
            f.data["connectionCount"] = node.connections.size();
            findings.append(f);
        }
    }

    // Check: nets with no SPICE model (non-passive components)
    for (Component* comp : circuit->components()) {
        if (comp->spiceModel().isEmpty()) {
            // Check if this is a component that should have a model
            ComponentType type = comp->componentType();
            if (type != ComponentType::MCU &&
                type != ComponentType::Ground &&
                type != ComponentType::IMU_MPU6050 &&
                type != ComponentType::RC_RECEIVER &&
                type != ComponentType::ESC &&
                type != ComponentType::BLDC_MOTOR &&
                type != ComponentType::LIPO_PACK &&
                type != ComponentType::BEC) {
                Finding f;
                f.check = CheckType::NetlistExtraction;
                f.severity = Severity::Info;
                f.code = "NO_SPICE_MODEL";
                f.message = QString("Component '%1' (%2) has no SPICE model").arg(comp->id()).arg(componentTypeToString(type));
                f.description = "Component will not participate in SPICE simulation.";
                f.component = comp;
                f.location = comp->pos();
                findings.append(f);
            }
        }
    }

    // Check: duplicate net names
    QMap<QString, int> netNameCount;
    for (auto it = netlist.nodes().constBegin(); it != netlist.nodes().constEnd(); ++it) {
        netNameCount[it.value().name]++;
    }
    for (auto it = netNameCount.constBegin(); it != netNameCount.constEnd(); ++it) {
        if (it.value() > 1 && it.key() != "0") {
            Finding f;
            f.check = CheckType::NetlistExtraction;
            f.severity = Severity::Error;
            f.code = "DUPLICATE_NET_NAME";
            f.message = QString("Duplicate net name: '%1'").arg(it.key());
            f.description = "Multiple nets share the same name. This will cause simulation errors.";
            findings.append(f);
        }
    }

    return findings;
}

QVector<ValidationPipeline::Finding> ValidationPipeline::checkPinConflicts(const Circuit* circuit) {
    QVector<Finding> findings;

    // Build net -> driving pins map
    QMap<QString, QVector<std::pair<Component*, Pin*>>> netDrivers;
    QMap<QString, QVector<std::pair<Component*, Pin*>>> netReceivers;

    for (Component* comp : circuit->components()) {
        for (int i = 0; i < comp->pinCount(); ++i) {
            Pin* pin = comp->pin(i);
            if (!pin) continue;

            // Find which net this pin connects to via wires
            QString netName;
            for (Wire* wire : circuit->wires()) {
                if (!wire->isComplete()) continue;
                if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                    (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                    // Get the other component to determine net name
                    Component* otherComp = (wire->startComponent() == comp) ? wire->endComponent() : wire->startComponent();
                    QString otherPin = (wire->startComponent() == comp) ? wire->endPinName() : wire->startPinName();
                    if (otherComp) {
                        netName = QString("%1:%2").arg(otherComp->id()).arg(otherPin);
                    }
                    break;
                }
            }

            if (netName.isEmpty()) continue;

            if (pin->direction == PinDirection::Output || pin->direction == PinDirection::Power) {
                netDrivers[netName].append({comp, pin});
            }
            if (pin->direction == PinDirection::Input || pin->direction == PinDirection::Bidirectional || pin->direction == PinDirection::Power) {
                netReceivers[netName].append({comp, pin});
            }
        }
    }

    // Check: multiple drivers on same net (short circuit risk)
    for (auto it = netDrivers.constBegin(); it != netDrivers.constEnd(); ++it) {
        const QString& netName = it.key();
        const auto& drivers = it.value();

        if (drivers.size() > 1) {
            // Check if they're both power outputs (not just signal outputs)
            bool multiplePowerDrivers = false;
            for (const auto& d : drivers) {
                if (d.second->direction == PinDirection::Power) {
                    multiplePowerDrivers = true;
                    break;
                }
            }

            Finding f;
            f.check = CheckType::PinConflict;
            f.severity = multiplePowerDrivers ? Severity::Error : Severity::Warning;
            f.code = multiplePowerDrivers ? "MULTIPLE_POWER_DRIVERS" : "MULTIPLE_SIGNAL_DRIVERS";
            f.message = QString("Net '%1' has %2 drivers").arg(netName).arg(drivers.size());
            f.description = multiplePowerDrivers
                ? "Multiple power outputs driving the same net - risk of short circuit!"
                : "Multiple signal outputs driving the same net - may cause contention.";
            f.component = drivers.first().first;
            // Find pin index
            int pinIdx = -1;
            for (int i = 0; i < f.component->pinCount(); ++i) {
                if (f.component->pin(i) == drivers.first().second) {
                    pinIdx = i;
                    break;
                }
            }
            if (pinIdx >= 0) {
                f.location = f.component->pinGlobalPos(pinIdx);
            } else {
                f.location = f.component->pos();
            }
            f.data["netName"] = netName;
            f.data["driverCount"] = drivers.size();
            findings.append(f);
        }
    }

    // Check: outputs driving outputs (bidirectional conflicts)
    for (Component* comp : circuit->components()) {
        if (comp->componentType() == ComponentType::MCU) continue;  // MCU pins can be bidirectional

        for (int i = 0; i < comp->pinCount(); ++i) {
            Pin* pin = comp->pin(i);
            if (!pin || pin->direction != PinDirection::Output) continue;

            // Check if connected to another output
            for (Wire* wire : circuit->wires()) {
                if (!wire->isComplete()) continue;
                Component* otherComp = nullptr;
                QString otherPinName;
                if (wire->startComponent() == comp && wire->startPinName() == pin->name) {
                    otherComp = wire->endComponent();
                    otherPinName = wire->endPinName();
                } else if (wire->endComponent() == comp && wire->endPinName() == pin->name) {
                    otherComp = wire->startComponent();
                    otherPinName = wire->startPinName();
                }

                if (otherComp) {
                    Pin* otherPin = otherComp->pin(otherPinName);
                    if (otherPin && otherPin->direction == PinDirection::Output) {
                        Finding f;
                        f.check = CheckType::PinConflict;
                        f.severity = Severity::Error;
                        f.code = "OUTPUT_OUTPUT_CONFLICT";
                        f.message = QString("Output pin %1:%2 drives output pin %3:%4")
                            .arg(comp->id()).arg(pin->name)
                            .arg(otherComp->id()).arg(otherPin->name);
                        f.description = "Two output pins directly connected - will cause contention and potential damage.";
                        f.component = comp;
                        f.location = comp->pinGlobalPos(*pin);
                        f.data["otherComponent"] = otherComp->id();
                        f.data["otherPin"] = otherPin->name;
                        findings.append(f);
                    }
                }
            }
        }
    }

    return findings;
}

QVector<ValidationPipeline::Finding> ValidationPipeline::checkVoltageCompatibility(const Circuit* circuit, const Config& config) {
    QVector<Finding> findings;

    // Extract netlist for voltage info
    Netlist netlist = NetlistBuilder::buildFromCircuit(circuit->components(), circuit->wires());

    // Build net voltage map from power nets in circuit.json schema
    QMap<QString, double> netVoltages;
    for (Component* comp : circuit->components()) {
        if (comp->componentType() == ComponentType::VoltageSource) {
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->direction == PinDirection::Power) {
                    // Find connected net
                    for (Wire* wire : circuit->wires()) {
                        if (!wire->isComplete()) continue;
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            // Get the other component's pin
                            Component* otherComp = (wire->startComponent() == comp) ? wire->endComponent() : wire->startComponent();
                            QString otherPin = (wire->startComponent() == comp) ? wire->endPinName() : wire->startPinName();
                            if (otherComp) {
                                QString netKey = QString("%1:%2").arg(otherComp->id()).arg(otherPin);
                                netVoltages[netKey] = comp->parameter("dc_value").toDouble();
                            }
                        }
                    }
                }
            }
        }
        if (comp->componentType() == ComponentType::BEC) {
            double vout = comp->parameter("output_voltage_v").toDouble();
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->name == "VOUT") {
                    for (Wire* wire : circuit->wires()) {
                        if (!wire->isComplete()) continue;
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            Component* otherComp = (wire->startComponent() == comp) ? wire->endComponent() : wire->startComponent();
                            QString otherPin = (wire->startComponent() == comp) ? wire->endPinName() : wire->startPinName();
                            if (otherComp) {
                                QString netKey = QString("%1:%2").arg(otherComp->id()).arg(otherPin);
                                netVoltages[netKey] = vout;
                            }
                        }
                    }
                }
            }
        }
        if (comp->componentType() == ComponentType::LIPO_PACK) {
            double vbat = comp->parameter("cell_count").toInt() * comp->parameter("nominal_voltage_v").toDouble();
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->name == "POS") {
                    for (Wire* wire : circuit->wires()) {
                        if (!wire->isComplete()) continue;
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            Component* otherComp = (wire->startComponent() == comp) ? wire->endComponent() : wire->startComponent();
                            QString otherPin = (wire->startComponent() == comp) ? wire->endPinName() : wire->startPinName();
                            if (otherComp) {
                                QString netKey = QString("%1:%2").arg(otherComp->id()).arg(otherPin);
                                netVoltages[netKey] = vbat;
                            }
                        }
                    }
                }
            }
        }
    }

    // Known voltage levels for standard nets
    QMap<QString, double> standardVoltages = {
        {"3V3", 3.3}, {"3V3_", 3.3}, {"3V3_A", 3.3},
        {"5V", 5.0}, {"5V_", 5.0}, {"5V_A", 5.0},
        {"VBAT", 16.8}, {"VBAT_", 16.8}, {"VIN", 16.8},
        {"GND", 0.0}, {"GND_", 0.0}
    };

    // Check each component's power pins against net voltage
    for (Component* comp : circuit->components()) {
        for (int i = 0; i < comp->pinCount(); ++i) {
            Pin* pin = comp->pin(i);
            if (!pin || pin->direction != PinDirection::Power) continue;

            // Find connected net voltage
            double netVoltage = 0.0;
            bool foundVoltage = false;

            // Check netlist for this pin's node
            if (pin->nodeId >= 0) {
                auto it = netlist.nodes().find(pin->nodeId);
                if (it != netlist.nodes().end()) {
                    const auto& node = it.value();
                    // Try to get voltage from standard names
                    for (const auto& conn : node.connections) {
                        QString key = QString("%1:%2").arg(conn.first->id()).arg(conn.second);
                        if (netVoltages.contains(key)) {
                            netVoltage = netVoltages[key];
                            foundVoltage = true;
                            break;
                        }
                    }
                    if (!foundVoltage && standardVoltages.contains(node.name)) {
                        netVoltage = standardVoltages[node.name];
                        foundVoltage = true;
                    }
                }
            }

            if (!foundVoltage) continue;

            // Check component's expected voltage range
            double minVoltage = 0.0, maxVoltage = 0.0;
            bool hasVoltageSpec = false;

            ComponentType type = comp->componentType();

            if (type == ComponentType::MCU) {
                minVoltage = 1.8; maxVoltage = 3.6; hasVoltageSpec = true;  // RP2040
            } else if (type == ComponentType::IMU_MPU6050) {
                minVoltage = 2.375; maxVoltage = 3.46; hasVoltageSpec = true;  // 2.5V-3.3V
            } else if (type == ComponentType::RC_RECEIVER) {
                minVoltage = 3.0; maxVoltage = 5.5; hasVoltageSpec = true;  // Typical
            } else if (type == ComponentType::ESC) {
                // ESC powered from VBAT - handled separately
                minVoltage = 6.0; maxVoltage = 25.2; hasVoltageSpec = true;
            } else if (type == ComponentType::BLDC_MOTOR) {
                // Motor powered from ESC - no direct voltage check needed
                continue;
            } else if (type == ComponentType::BEC) {
                // BEC input checked via VIN pin
                if (pin->name == "VIN") {
                    minVoltage = comp->parameter("input_voltage_min").toDouble();
                    maxVoltage = comp->parameter("input_voltage_max").toDouble();
                    hasVoltageSpec = true;
                } else if (pin->name == "VOUT") {
                    // Output voltage is regulated - check downstream
                    continue;
                }
            } else if (type == ComponentType::Capacitor) {
                maxVoltage = comp->parameter("voltage_rating_v").toDouble();
                minVoltage = 0.0;
                hasVoltageSpec = true;
            }

            if (hasVoltageSpec) {
                if (netVoltage < minVoltage - config.voltageMismatchTolerance) {
                    Finding f;
                    f.check = CheckType::VoltageCompatibility;
                    f.severity = Severity::Error;
                    f.code = "VOLTAGE_TOO_LOW";
                    f.message = QString("%1:%2 receives %.2fV but requires minimum %.2fV")
                        .arg(comp->id()).arg(pin->name).arg(netVoltage).arg(minVoltage);
                    f.description = "Supply voltage is below component minimum. Component may not function correctly.";
                    f.component = comp;
                    f.location = comp->pinGlobalPos(*pin);
                    f.data["netVoltage"] = netVoltage;
                    f.data["minVoltage"] = minVoltage;
                    f.data["maxVoltage"] = maxVoltage;
                    findings.append(f);
                } else if (netVoltage > maxVoltage + config.voltageMismatchTolerance) {
                    // Special case: 5V -> 3.3V with level shifter allowance
                    if (config.allow5vTo3v3 && netVoltage <= 5.5 && maxVoltage >= 3.3 && maxVoltage <= 3.6) {
                        Finding f;
                        f.check = CheckType::VoltageCompatibility;
                        f.severity = Severity::Warning;
                        f.code = "VOLTAGE_5V_TO_3V3";
                        f.message = QString("%1:%2 receives %.2fV but max is %.2fV (5V->3.3V needs level shifter)")
                            .arg(comp->id()).arg(pin->name).arg(netVoltage).arg(maxVoltage);
                        f.description = "5V signal into 3.3V input. Add level shifter or use 5V-tolerant pins.";
                        f.component = comp;
                        f.location = comp->pinGlobalPos(*pin);
                        f.data["netVoltage"] = netVoltage;
                        f.data["maxVoltage"] = maxVoltage;
                        findings.append(f);
                    } else {
                        Finding f;
                        f.check = CheckType::VoltageCompatibility;
                        f.severity = Severity::Error;
                        f.code = "VOLTAGE_TOO_HIGH";
                        f.message = QString("%1:%2 receives %.2fV but maximum is %.2fV")
                            .arg(comp->id()).arg(pin->name).arg(netVoltage).arg(maxVoltage);
                        f.description = "Supply voltage exceeds component maximum. Risk of damage!";
                        f.component = comp;
                        f.location = comp->pinGlobalPos(*pin);
                        f.data["netVoltage"] = netVoltage;
                        f.data["minVoltage"] = minVoltage;
                        f.data["maxVoltage"] = maxVoltage;
                        findings.append(f);
                    }
                } else if (std::abs(netVoltage - ((minVoltage + maxVoltage) / 2.0)) > config.voltageMismatchTolerance) {
                    Finding f;
                    f.check = CheckType::VoltageCompatibility;
                    f.severity = Severity::Warning;
                    f.code = "VOLTAGE_MISMATCH";
                    f.message = QString("%1:%2 receives %.2fV (expected %.2fV-%.2fV)")
                        .arg(comp->id()).arg(pin->name).arg(netVoltage).arg(minVoltage).arg(maxVoltage);
                    f.description = "Voltage is within range but not optimal. Verify component selection.";
                    f.component = comp;
                    f.location = comp->pinGlobalPos(*pin);
                    f.data["netVoltage"] = netVoltage;
                    f.data["minVoltage"] = minVoltage;
                    f.data["maxVoltage"] = maxVoltage;
                    findings.append(f);
                }
            }
        }
    }

    return findings;
}

QVector<ValidationPipeline::Finding> ValidationPipeline::checkCurrentCompatibility(const Circuit* circuit, const Config& config) {
    QVector<Finding> findings;

    // Check power nets for current capacity
    QMap<QString, double> netCurrentDraw;  // net -> total current draw (A)
    QMap<QString, double> netCurrentSupply;  // net -> supply capacity (A)

    // Sum up current draws from components
    for (Component* comp : circuit->components()) {
        ComponentType type = comp->componentType();

        if (type == ComponentType::MCU) {
            // RP2040 typical current ~100mA active
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->name == "VDD") {
                    // Find net
                    for (Wire* wire : circuit->wires()) {
                        if (!wire->isComplete()) continue;
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            Component* otherComp = (wire->startComponent() == comp) ? wire->endComponent() : wire->startComponent();
                            QString otherPin = (wire->startComponent() == comp) ? wire->endPinName() : wire->startPinName();
                            if (otherComp) {
                                QString netKey = QString("%1:%2").arg(otherComp->id()).arg(otherPin);
                                netCurrentDraw[netKey] += 0.15;  // 150mA estimate with peripherals
                            }
                        }
                    }
                }
            }
        } else if (type == ComponentType::IMU_MPU6050) {
            double current = 0.005;  // 5mA typical
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->name == "VCC") {
                    for (Wire* wire : circuit->wires()) {
                        if (!wire->isComplete()) continue;
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            Component* otherComp = (wire->startComponent() == comp) ? wire->endComponent() : wire->startComponent();
                            QString otherPin = (wire->startComponent() == comp) ? wire->endPinName() : wire->startPinName();
                            if (otherComp) {
                                QString netKey = QString("%1:%2").arg(otherComp->id()).arg(otherPin);
                                netCurrentDraw[netKey] += current;
                            }
                        }
                    }
                }
            }
        } else if (type == ComponentType::RC_RECEIVER) {
            double current = 0.05;  // 50mA typical
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->name == "VCC") {
                    for (Wire* wire : circuit->wires()) {
                        if (!wire->isComplete()) continue;
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            Component* otherComp = (wire->startComponent() == comp) ? wire->endComponent() : wire->startComponent();
                            QString otherPin = (wire->startComponent() == comp) ? wire->endPinName() : wire->startPinName();
                            if (otherComp) {
                                QString netKey = QString("%1:%2").arg(otherComp->id()).arg(otherPin);
                                netCurrentDraw[netKey] += current;
                            }
                        }
                    }
                }
            }
        } else if (type == ComponentType::ESC) {
            // ESC current comes from VBAT - handled by motor current
            double maxCurrent = comp->parameter("max_current_a").toDouble();
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->name == "VBAT") {
                    for (Wire* wire : circuit->wires()) {
                        if (!wire->isComplete()) continue;
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            Component* otherComp = (wire->startComponent() == comp) ? wire->endComponent() : wire->startComponent();
                            QString otherPin = (wire->startComponent() == comp) ? wire->endPinName() : wire->startPinName();
                            if (otherComp) {
                                QString netKey = QString("%1:%2").arg(otherComp->id()).arg(otherPin);
                                // ESC draws motor current from VBAT
                                netCurrentDraw[netKey] += maxCurrent * 0.8;  // 80% typical
                            }
                        }
                    }
                }
            }
        } else if (type == ComponentType::BEC) {
            double maxCurrent = comp->parameter("max_current_a").toDouble();
            double efficiency = comp->parameter("efficiency").toDouble();
            double vout = comp->parameter("output_voltage_v").toDouble();

            // Input current on VIN
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->name == "VIN") {
                    for (Wire* wire : circuit->wires()) {
                        if (!wire->isComplete()) continue;
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            Component* otherComp = (wire->startComponent() == comp) ? wire->endComponent() : wire->startComponent();
                            QString otherPin = (wire->startComponent() == comp) ? wire->endPinName() : wire->startPinName();
                            if (otherComp) {
                                QString netKey = QString("%1:%2").arg(otherComp->id()).arg(otherPin);
                                double pinPower = maxCurrent * vout / efficiency;
                                double vin = 16.8;  // Assume 4S LiPo
                                netCurrentDraw[netKey] += pinPower / vin;
                            }
                        }
                    }
                }
            }

            // Output current on VOUT (supply)
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->name == "VOUT") {
                    for (Wire* wire : circuit->wires()) {
                        if (!wire->isComplete()) continue;
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            Component* otherComp = (wire->startComponent() == comp) ? wire->endComponent() : wire->startComponent();
                            QString otherPin = (wire->startComponent() == comp) ? wire->endPinName() : wire->startPinName();
                            if (otherComp) {
                                QString netKey = QString("%1:%2").arg(otherComp->id()).arg(otherPin);
                                netCurrentSupply[netKey] = maxCurrent;
                            }
                        }
                    }
                }
            }
        } else if (type == ComponentType::LIPO_PACK) {
            double cRating = comp->parameter("c_rating").toDouble();
            double capacityAh = comp->parameter("capacity_mah").toDouble() / 1000.0;
            double maxCurrent = cRating * capacityAh;

            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = comp->pin(i);
                if (pin && pin->name == "POS") {
                    for (Wire* wire : circuit->wires()) {
                        if (!wire->isComplete()) continue;
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            Component* otherComp = (wire->startComponent() == comp) ? wire->endComponent() : wire->startComponent();
                            QString otherPin = (wire->startComponent() == comp) ? wire->endPinName() : wire->startPinName();
                            if (otherComp) {
                                QString netKey = QString("%1:%2").arg(otherComp->id()).arg(otherPin);
                                netCurrentSupply[netKey] = maxCurrent;
                            }
                        }
                    }
                }
            }
        }
    }

    // Check each net for current compatibility
    QSet<QString> allNets;
    for (auto it = netCurrentDraw.constBegin(); it != netCurrentDraw.constEnd(); ++it) allNets.insert(it.key());
    for (auto it = netCurrentSupply.constBegin(); it != netCurrentSupply.constEnd(); ++it) allNets.insert(it.key());

    for (const QString& net : allNets) {
        double draw = netCurrentDraw.value(net, 0.0);
        double supply = netCurrentSupply.value(net, 0.0);

        if (supply > 0 && draw > 0) {
            double margin = (supply - draw) / supply * 100.0;
            double requiredMargin = config.currentMarginPercent;

            if (draw > supply) {
                Finding f;
                f.check = CheckType::CurrentCompatibility;
                f.severity = Severity::Error;
                f.code = "CURRENT_EXCEEDS_SUPPLY";
                f.message = QString("Net '%1' draws %.2fA but supply only provides %.2fA")
                    .arg(net).arg(draw).arg(supply);
                f.description = "Power supply cannot meet current demand. Risk of brownout or damage.";
                f.data["netName"] = net;
                f.data["drawCurrent"] = draw;
                f.data["supplyCurrent"] = supply;
                f.data["marginPercent"] = margin;
                findings.append(f);
            } else if (margin < requiredMargin) {
                Finding f;
                f.check = CheckType::CurrentCompatibility;
                f.severity = Severity::Warning;
                f.code = "CURRENT_LOW_MARGIN";
                f.message = QString("Net '%1' has %.1f%% current margin (draw %.2fA, supply %.2fA, required %.1f%%)")
                    .arg(net).arg(margin).arg(draw).arg(supply).arg(requiredMargin);
                f.description = "Low current margin. Consider higher capacity supply or reduce load.";
                f.data["netName"] = net;
                f.data["drawCurrent"] = draw;
                f.data["supplyCurrent"] = supply;
                f.data["marginPercent"] = margin;
                findings.append(f);
            }
        } else if (draw > 0 && supply == 0) {
            Finding f;
            f.check = CheckType::CurrentCompatibility;
            f.severity = Severity::Warning;
            f.code = "CURRENT_NO_SUPPLY_INFO";
            f.message = QString("Net '%1' draws %.2fA but no supply capacity defined")
                .arg(net).arg(draw);
            f.description = "Current draw detected but no explicit supply component found. Verify power source.";
            f.data["netName"] = net;
            f.data["drawCurrent"] = draw;
            findings.append(f);
        }
    }

    return findings;
}

QVector<ValidationPipeline::Finding> ValidationPipeline::checkDRC(const Circuit* circuit) {
    QVector<Finding> findings;

    // Use existing DRCChecker
    auto drcViolations = DRCChecker::check(circuit);

    for (const auto& violation : drcViolations) {
        Finding f;
        f.check = CheckType::DRC;
        f.severity = (violation.severity == DRCChecker::Severity::Error) ? Severity::Error :
                     (violation.severity == DRCChecker::Severity::Warning) ? Severity::Warning : Severity::Info;
        f.code = "DRC_" + QString::number(static_cast<int>(violation.rule));
        f.message = violation.message;
        f.description = violation.description;
        f.component = violation.component;
        f.wire = violation.wire;
        f.location = violation.location;
        findings.append(f);
    }

    return findings;
}

QVector<ValidationPipeline::Finding> ValidationPipeline::checkPeripheralMapping(const Circuit* circuit, const Config& config) {
    QVector<Finding> findings;

    // Check MCU peripheral pin assignments
    for (Component* comp : circuit->components()) {
        if (comp->componentType() != ComponentType::MCU) continue;

        // Track peripheral usage
        QMap<QString, QVector<std::pair<int, QString>>> peripheralPins;  // peripheral -> (gpio, pinName)

        for (int i = 0; i < comp->pinCount(); ++i) {
            Pin* pin = comp->pin(i);
            if (!pin) continue;

            Q_UNUSED(pin);
            // Get GPIO number from pin data - check if it's an MCU pin with gpio_number
            QVariant gpioVar = comp->parameter(QString("gpio_%1").arg(pin->name));
            if (!gpioVar.isValid()) {
                // Try to find gpio_number in the pin's direction/name
                // For MCU, pins have gpio_number in the circuit.json
            }

            // Check PWM slices
            QString pwmSlice = comp->parameter(QString("pwm_slice_%1").arg(pin->name)).toString();
            if (!pwmSlice.isEmpty()) {
                QString key = "PWM_SLICE_" + pwmSlice;
                peripheralPins[key].append({-1, pin->name});
            }

            // Check I2C
            if (pin->name.contains("I2C") || pin->name.contains("SDA") || pin->name.contains("SCL")) {
                QString bus = pin->name.contains("1") ? "I2C1" : "I2C0";
                QString key = bus + "_" + (pin->name.contains("SDA") ? "SDA" : "SCL");
                peripheralPins[key].append({-1, pin->name});
            }

            // Check SPI
            if (pin->name.contains("SPI")) {
                QString bus = pin->name.contains("1") ? "SPI1" : "SPI0";
                QString signal = "OTHER";
                if (pin->name.contains("SCK")) signal = "SCK";
                else if (pin->name.contains("TX")) signal = "TX";
                else if (pin->name.contains("RX")) signal = "RX";
                else if (pin->name.contains("CSN")) signal = "CSN";
                QString key = bus + "_" + signal;
                peripheralPins[key].append({-1, pin->name});
            }

            // Check UART
            if (pin->name.contains("UART")) {
                QString bus = pin->name.contains("1") ? "UART1" : "UART0";
                QString signal = pin->name.contains("TX") ? "TX" : "RX";
                QString key = bus + "_" + signal;
                peripheralPins[key].append({-1, pin->name});
            }

            // Check ADC
            if (pin->name.contains("ADC") || pin->name.contains("ADC")) {
                QString key = "ADC_" + pin->name;
                peripheralPins[key].append({-1, pin->name});
            }
        }

        // Check for conflicts
        if (config.requireUniquePeripheralAssignment) {
            for (auto it = peripheralPins.constBegin(); it != peripheralPins.constEnd(); ++it) {
                const QString& peripheral = it.key();
                const auto& pins = it.value();

                if (pins.size() > 1) {
                    Finding f;
                    f.check = CheckType::PeripheralMapping;
                    f.severity = Severity::Error;
                    f.code = "PERIPHERAL_PIN_CONFLICT";
                    f.message = QString("MCU peripheral '%1' assigned to multiple pins: %2")
                        .arg(peripheral)
                        .arg(pins.size());
                    f.description = "Each peripheral signal must be assigned to exactly one GPIO pin.";
                    f.component = comp;
                    f.location = comp->pos();
                    f.data["peripheral"] = peripheral;
                    f.data["pinCount"] = pins.size();
                    findings.append(f);
                }
            }
        }

        // Check for unconnected critical peripherals
        // I2C0 needs both SDA and SCL
        bool hasI2C0SDA = false, hasI2C0SCL = false;
        bool hasI2C1SDA = false, hasI2C1SCL = false;

        for (int i = 0; i < comp->pinCount(); ++i) {
            Pin* pin = comp->pin(i);
            if (!pin) continue;
            if (pin->name == "GPIO0" || pin->name == "I2C0_SDA") hasI2C0SDA = true;
            if (pin->name == "GPIO1" || pin->name == "I2C0_SCL") hasI2C0SCL = true;
            if (pin->name == "GPIO10" || pin->name == "I2C1_SDA") hasI2C1SDA = true;
            if (pin->name == "GPIO11" || pin->name == "I2C1_SCL") hasI2C1SCL = true;
        }

        if (hasI2C0SDA != hasI2C0SCL) {
            Finding f;
            f.check = CheckType::PeripheralMapping;
            f.severity = Severity::Warning;
            f.code = "I2C0_INCOMPLETE";
            f.message = "I2C0 has only SDA or SCL connected (not both)";
            f.description = "I2C requires both SDA and SCL lines. Verify both are connected.";
            f.component = comp;
            f.location = comp->pos();
            findings.append(f);
        }
        if (hasI2C1SDA != hasI2C1SCL) {
            Finding f;
            f.check = CheckType::PeripheralMapping;
            f.severity = Severity::Warning;
            f.code = "I2C1_INCOMPLETE";
            f.message = "I2C1 has only SDA or SCL connected (not both)";
            f.description = "I2C requires both SDA and SCL lines. Verify both are connected.";
            f.component = comp;
            f.location = comp->pos();
            findings.append(f);
        }
    }

    return findings;
}

QVector<ValidationPipeline::Finding> ValidationPipeline::checkPowerBudget(const Circuit* circuit, const Config& config) {
    QVector<Finding> findings;

    double totalPower = 0.0;
    QMap<QString, double> componentPower;

    for (Component* comp : circuit->components()) {
        double power = 0.0;
        ComponentType type = comp->componentType();

        if (type == ComponentType::MCU) {
            power = 0.15 * 3.3;  // ~150mA @ 3.3V
        } else if (type == ComponentType::IMU_MPU6050) {
            power = 0.005 * 3.3;  // ~5mA @ 3.3V
        } else if (type == ComponentType::RC_RECEIVER) {
            power = 0.05 * 5.0;  // ~50mA @ 5V
        } else if (type == ComponentType::ESC) {
            // ESC power is mostly delivered to motor - account for ESC losses
            double maxCurrent = comp->parameter("max_current_a").toDouble();
            double vbat = 16.8;  // 4S
            power = maxCurrent * vbat * 0.05;  // ~5% loss in ESC
        } else if (type == ComponentType::BLDC_MOTOR) {
            double maxPower = comp->parameter("max_power_w").toDouble();
            power = maxPower;  // Mechanical power output
        } else if (type == ComponentType::BEC) {
            double maxCurrent = comp->parameter("max_current_a").toDouble();
            double vout = comp->parameter("output_voltage_v").toDouble();
            double efficiency = comp->parameter("efficiency").toDouble();
            power = maxCurrent * vout * (1.0 - efficiency);  // Loss in regulator
        } else if (type == ComponentType::Resistor) {
            // Power dissipation in resistors - would need actual current
            double maxPower = comp->parameter("power_rating_w").toDouble();
            power = maxPower * 0.5;  // Assume 50% rating
        }

        if (power > 0) {
            componentPower[comp->id()] = power;
            totalPower += power;
        }
    }

    if (totalPower > config.maxTotalPowerW) {
        Finding f;
        f.check = CheckType::PowerBudget;
        f.severity = Severity::Warning;
        f.code = "POWER_BUDGET_EXCEEDED";
        f.message = QString("Total estimated power %.2fW exceeds budget %.2fW")
            .arg(totalPower).arg(config.maxTotalPowerW);
        f.description = "Estimated power consumption exceeds prototype budget. Verify thermal design.";
        f.data["totalPower"] = totalPower;
        f.data["budget"] = config.maxTotalPowerW;
        findings.append(f);
    }

    // Check individual component power ratings
    for (auto it = componentPower.constBegin(); it != componentPower.constEnd(); ++it) {
        Component* comp = circuit->component(it.key());
        if (!comp) continue;

        if (comp->componentType() == ComponentType::Resistor) {
            double rating = comp->parameter("power_rating_w").toDouble();
            if (it.value() > rating) {
                Finding f;
                f.check = CheckType::PowerBudget;
                f.severity = Severity::Error;
                f.code = "RESISTOR_POWER_EXCEEDED";
                f.message = QString("%1 dissipates %.3fW but rated for %.3fW")
                    .arg(comp->id()).arg(it.value()).arg(rating);
                f.description = "Resistor power rating exceeded. Use higher wattage resistor.";
                f.component = comp;
                f.location = comp->pos();
                f.data["dissipatedPower"] = it.value();
                f.data["ratedPower"] = rating;
                findings.append(f);
            }
        }
    }

    return findings;
}

double ValidationPipeline::getNetVoltage(const Circuit::Netlist& netlist, const QString& netName) {
    // Simplified - would need full netlist with voltage info
    Q_UNUSED(netlist);
    Q_UNUSED(netName);
    return 0.0;
}

double ValidationPipeline::getNetMaxCurrent(const Circuit::Netlist& netlist, const QString& netName) {
    Q_UNUSED(netlist);
    Q_UNUSED(netName);
    return 0.0;
}

QString ValidationPipeline::getNetType(const Circuit::Netlist& netlist, const QString& netName) {
    Q_UNUSED(netlist);
    Q_UNUSED(netName);
    return "signal";
}

void ValidationPipeline::countFindings(const QVector<Finding>& findings, int& errors, int& warnings, int& infos) {
    errors = 0; warnings = 0; infos = 0;
    for (const auto& f : findings) {
        switch (f.severity) {
            case Severity::Error: errors++; break;
            case Severity::Warning: warnings++; break;
            case Severity::Info: infos++; break;
        }
    }
}

ValidationPipeline::Report::Readiness ValidationPipeline::assessReadiness(int errors, int warnings) {
    if (errors > 0) {
        return Report::Readiness::NotReady;
    } else if (warnings > 5) {
        return Report::Readiness::NeedsReview;
    } else if (warnings > 0) {
        return Report::Readiness::ReadyWithNotes;
    }
    return Report::Readiness::Ready;
}

QString ValidationPipeline::exportToJson(const Report& report) {
    QJsonDocument doc(report.toJson());
    return doc.toJson(QJsonDocument::Indented);
}

QString ValidationPipeline::exportToHtml(const Report& report) {
    QString html;
    html += "<!DOCTYPE html>\n<html><head><title>Validation Report: " + report.circuitName + "</title>";
    html += "<style>body{font-family:monospace;margin:20px;} .error{color:red;} .warning{color:orange;} .info{color:blue;} table{border-collapse:collapse;width:100%;} th,td{border:1px solid #ddd;padding:8px;} th{background:#f0f0f0;}</style>";
    html += "</head><body>";
    html += "<h1>Validation Report: " + report.circuitName + "</h1>";
    html += "<p>Generated: " + report.timestamp.toString(Qt::ISODate) + "</p>";

    QString readinessClass;
    QString readinessText;
    switch (report.readiness) {
        case Report::Readiness::Ready: readinessClass = "info"; readinessText = "READY FOR PROTOTYPE"; break;
        case Report::Readiness::ReadyWithNotes: readinessClass = "warning"; readinessText = "READY WITH NOTES"; break;
        case Report::Readiness::NeedsReview: readinessClass = "warning"; readinessText = "NEEDS REVIEW"; break;
        case Report::Readiness::NotReady: readinessClass = "error"; readinessText = "NOT READY"; break;
    }
    html += "<p><b>Readiness:</b> <span class='" + readinessClass + "'>" + readinessText + "</span></p>";
    html += "<p>Errors: " + QString::number(report.errorCount) + " | Warnings: " + QString::number(report.warningCount) + " | Info: " + QString::number(report.infoCount) + "</p>";

    html += "<table><tr><th>Severity</th><th>Check</th><th>Code</th><th>Message</th><th>Component</th><th>Description</th></tr>";

    for (const auto& f : report.findings) {
        QString sevClass = (f.severity == Severity::Error) ? "error" : (f.severity == Severity::Warning) ? "warning" : "info";
        QString sevText = (f.severity == Severity::Error) ? "ERROR" : (f.severity == Severity::Warning) ? "WARN" : "INFO";
        QString checkStr;
        switch (f.check) {
            case CheckType::NetlistExtraction: checkStr = "Netlist"; break;
            case CheckType::PinConflict: checkStr = "PinConflict"; break;
            case CheckType::VoltageCompatibility: checkStr = "Voltage"; break;
            case CheckType::CurrentCompatibility: checkStr = "Current"; break;
            case CheckType::DRC: checkStr = "DRC"; break;
            case CheckType::PeripheralMapping: checkStr = "Peripheral"; break;
            case CheckType::PowerBudget: checkStr = "Power"; break;
        }
        html += "<tr class='" + sevClass + "'>";
        html += "<td>" + sevText + "</td>";
        html += "<td>" + checkStr + "</td>";
        html += "<td>" + f.code + "</td>";
        html += "<td>" + f.message + "</td>";
        html += "<td>" + (f.component ? f.component->id() : "") + "</td>";
        html += "<td>" + f.description + "</td>";
        html += "</tr>";
    }

    html += "</table></body></html>";
    return html;
}

QString ValidationPipeline::exportToMarkdown(const Report& report) {
    QString md;
    md += "# Validation Report: " + report.circuitName + "\n\n";
    md += "**Generated:** " + report.timestamp.toString(Qt::ISODate) + "\n\n";

    QString readinessStr;
    switch (report.readiness) {
        case Report::Readiness::Ready: readinessStr = "✅ READY FOR PROTOTYPE"; break;
        case Report::Readiness::ReadyWithNotes: readinessStr = "⚠️ READY WITH NOTES"; break;
        case Report::Readiness::NeedsReview: readinessStr = "🔍 NEEDS REVIEW"; break;
        case Report::Readiness::NotReady: readinessStr = "❌ NOT READY"; break;
    }
    md += "**Readiness:** " + readinessStr + "\n\n";
    md += "**Summary:** " + QString::number(report.errorCount) + " errors, " + QString::number(report.warningCount) + " warnings, " + QString::number(report.infoCount) + " info\n\n";

    if (!report.findings.isEmpty()) {
        md += "## Findings\n\n";
        md += "| Severity | Check | Code | Message | Component | Description |\n";
        md += "|----------|-------|------|---------|-----------|-------------|\n";

        for (const auto& f : report.findings) {
            QString sev = (f.severity == Severity::Error) ? "🔴 ERROR" : (f.severity == Severity::Warning) ? "🟡 WARN" : "🔵 INFO";
            QString checkStr;
            switch (f.check) {
                case CheckType::NetlistExtraction: checkStr = "Netlist"; break;
                case CheckType::PinConflict: checkStr = "PinConflict"; break;
                case CheckType::VoltageCompatibility: checkStr = "Voltage"; break;
                case CheckType::CurrentCompatibility: checkStr = "Current"; break;
                case CheckType::DRC: checkStr = "DRC"; break;
                case CheckType::PeripheralMapping: checkStr = "Peripheral"; break;
                case CheckType::PowerBudget: checkStr = "Power"; break;
            }
            md += "| " + sev + " | " + checkStr + " | " + f.code + " | " + f.message + " | " + (f.component ? f.component->id() : "") + " | " + f.description + " |\n";
        }
    }

    return md;
}

ValidationPipeline::Config ValidationPipeline::defaultConfig() {
    return Config();
}

} // namespace picolab