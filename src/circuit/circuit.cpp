#include "circuit.h"
#include "wire.h"
#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include <QGraphicsSceneMouseEvent>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace picolab {

// Circuit implementation
Circuit::Circuit(QObject* parent) : QObject(parent) {
}

Circuit::~Circuit() {
    clear();
}

void Circuit::addComponent(Component* component) {
    if (!component) return;

    component->setCircuit(this);
    m_components.append(component);
    m_componentMap[component->id()] = component;

    if (m_scene) {
        m_scene->addItem(component);
    }

    emit componentAdded(component);
    emit changed();
}

void Circuit::removeComponent(Component* component) {
    if (!component) return;

    // Remove connected wires first
    QVector<Wire*> wiresToRemove;
    for (auto* wire : m_wires) {
        if (wire->startComponent() == component || wire->endComponent() == component) {
            wiresToRemove.append(wire);
        }
    }
    for (auto* wire : wiresToRemove) {
        removeWire(wire);
    }

    // Remove from scene
    if (m_scene) {
        m_scene->removeItem(component);
    }

    m_componentMap.remove(component->id());

    // Find and remove from vector
    m_components.removeAll(component);

    delete component;

    emit componentRemoved(component);
    emit changed();
}

Component* Circuit::component(const QString& id) const {
    return m_componentMap.value(id, nullptr);
}

QVector<Component*> Circuit::components() const {
    return m_components;
}

void Circuit::clear() {
    // Remove all wires first
    while (!m_wires.empty()) {
        removeWire(m_wires.last());
    }

    // Remove all components
    while (!m_components.empty()) {
        removeComponent(m_components.last());
    }

    m_componentMap.clear();
    emit changed();
}

void Circuit::addWire(Wire* wire) {
    if (!wire) return;

    m_wires.append(wire);

    if (m_scene) {
        m_scene->addItem(wire);
    }

    emit wireAdded(wire);
    emit changed();
}

void Circuit::removeWire(Wire* wire) {
    if (!wire) return;

    if (m_scene) {
        m_scene->removeItem(wire);
    }

    m_wires.removeAll(wire);

    delete wire;

    emit wireRemoved(wire);
    emit changed();
}

QVector<Wire*> Circuit::wires() const {
    return m_wires;
}

// Netlist extraction
Circuit::Netlist Circuit::extractNetlist() const {
    Netlist netlist;
    int nodeIdCounter = 1;  // Start at 1, node 0 is ground

    // First pass: assign node IDs to all connected pins
    QMap<Component*, QMap<int, int>> pinToNode;  // component -> pin index -> node ID

    // Find ground node
    int groundNodeId = 0;
    for (Component* comp : components()) {
        if (comp->componentType() == ComponentType::Ground) {
            for (int i = 0; i < comp->pinCount(); ++i) {
                Pin* pin = const_cast<Pin*>(&comp->pins()[i]);
                pin->nodeId = 0;
                pinToNode[comp][i] = 0;
            }
            netlist.groundNode = 0;
            break;
        }
    }

    // Build connectivity graph from wires
    QMap<int, QSet<std::pair<Component*, int>>> netConnections;  // netId -> set of (component, pinIndex)

    for (Wire* wire : wires()) {
        if (!wire->isComplete()) continue;

        int netId = wire->netId();
        if (netId < 0) {
            netId = nodeIdCounter++;
            const_cast<Wire*>(wire)->setNetId(netId);
        }

        Component* startComp = wire->startComponent();
        Component* endComp = wire->endComponent();
        Pin* startPin = startComp ? startComp->pin(wire->startPinName()) : nullptr;
        Pin* endPin = endComp ? endComp->pin(wire->endPinName()) : nullptr;

        if (startPin) {
            netConnections[netId].insert({startComp, startComp->pins().indexOf(*startPin)});
        }
        if (endPin) {
            netConnections[netId].insert({endComp, endComp->pins().indexOf(*endPin)});
        }
    }

    // Assign node IDs to connected pins
    for (auto it = netConnections.begin(); it != netConnections.end(); ++it) {
        int nodeId = it.key();
        const auto& connections = it.value();

        // Check if any pin is already connected to ground
        bool isGround = false;
        for (const auto& conn : connections) {
            if (pinToNode[conn.first].value(conn.second, -1) == 0) {
                isGround = true;
                break;
            }
        }

        int finalNodeId = isGround ? 0 : nodeId;
        if (!isGround && finalNodeId != nodeId) {
            // Need to remap - skip for now, use wire netId
            finalNodeId = nodeId;
        }

        for (const auto& conn : connections) {
            Pin* pin = const_cast<Pin*>(&conn.first->pins()[conn.second]);
            pin->nodeId = finalNodeId;
            pinToNode[conn.first][conn.second] = finalNodeId;

            // Add to netlist node
            Netlist::Node& node = netlist.nodes[finalNodeId];
            node.id = finalNodeId;
            node.name = QString("net%1").arg(finalNodeId);
            node.connections.append({conn.first, conn.second});
        }
    }

    // Second pass: assign node IDs to unconnected pins (floating)
    for (Component* comp : components()) {
        for (int i = 0; i < comp->pinCount(); ++i) {
            if (pinToNode[comp].value(i, -1) == -1) {
                Pin* pin = const_cast<Pin*>(&comp->pins()[i]);
                pin->nodeId = nodeIdCounter++;
                pinToNode[comp][i] = pin->nodeId;

                Netlist::Node& node = netlist.nodes[pin->nodeId];
                node.id = pin->nodeId;
                node.name = QString("%1_%2").arg(comp->id()).arg(pin->name);
                node.connections.append({comp, i});
            }
        }
    }

    // Extract SPICE elements
    for (Component* comp : components()) {
        Netlist::Element element;
        element.component = comp;
        element.spiceLine = comp->spiceModel();
        if (!element.spiceLine.isEmpty()) {
            netlist.elements.append(element);
        }
    }

    return netlist;
}

bool Circuit::validate(QStringList& errors) const {
    errors.clear();

    // Check for floating pins on critical components
    for (Component* comp : components()) {
        QStringList compErrors = comp->validate();
        for (const auto& err : compErrors) {
            errors.append(err);
        }

        // Check for unconnected pins (except MCU which has many)
        if (comp->componentType() != ComponentType::MCU) {
            for (int i = 0; i < comp->pinCount(); ++i) {
                const Pin* pin = comp->pin(i);
                if (pin && !pin->isConnected && comp->pinCount() > 1) {
                    // Check if any wire connects to this pin
                    bool connected = false;
                    for (Wire* wire : wires()) {
                        if ((wire->startComponent() == comp && wire->startPinName() == pin->name) ||
                            (wire->endComponent() == comp && wire->endPinName() == pin->name)) {
                            connected = true;
                            break;
                        }
                    }
                    if (!connected) {
                        errors.append(QString("%1: pin %2 is not connected").arg(comp->id()).arg(pin->name));
                    }
                }
            }
        }
    }

    // Check for short circuits (wire connecting same node)
    for (Wire* wire : wires()) {
        if (wire->startComponent() == wire->endComponent() &&
            wire->startPinName() == wire->endPinName()) {
            errors.append(QString("Wire creates short on %1:%2")
                         .arg(wire->startComponent()->id())
                         .arg(wire->startPinName()));
        }
    }

    // Must have ground
    bool hasGround = false;
    for (Component* comp : components()) {
        if (comp->componentType() == ComponentType::Ground) {
            hasGround = true;
            break;
        }
    }
    if (!hasGround) {
        errors.append("Circuit must have a ground reference");
    }

    // Must have at least one source for DC analysis
    bool hasSource = false;
    for (Component* comp : components()) {
        if (comp->componentType() == ComponentType::VoltageSource ||
            comp->componentType() == ComponentType::CurrentSource) {
            hasSource = true;
            break;
        }
    }
    if (!hasSource) {
        errors.append("Circuit must have at least one voltage or current source");
    }

    return errors.isEmpty();
}

bool Circuit::runDCAnalysis(QMap<QString, double>& nodeVoltages, QString& error) const {
    // Use modified nodal analysis (MNA)
    Netlist netlist = extractNetlist();

    int numNodes = netlist.nodes.size();
    if (numNodes == 0) {
        error = "No nodes in circuit";
        return false;
    }

    // Build conductance matrix G and source vector I
    // G * V = I
    // For now, implement a simple version handling resistors and voltage sources

    QMap<int, int> nodeToIndex;
    int idx = 0;
    for (auto it = netlist.nodes.begin(); it != netlist.nodes.end(); ++it) {
        if (it.key() != 0) {  // Skip ground node
            nodeToIndex[it.key()] = idx++;
        }
    }

    int n = nodeToIndex.size();
    if (n == 0) {
        error = "No non-ground nodes";
        return false;
    }

    // Use Eigen-like matrix (simplified with QVector)
    QVector<QVector<double>> G(n, QVector<double>(n, 0.0));
    QVector<double> I(n, 0.0);

    // Stamp components
    for (const auto& element : netlist.elements) {
        Component* comp = element.component;
        if (comp->componentType() == ComponentType::Resistor) {
            double r = comp->parameter("resistance").toDouble();
            if (r <= 0) continue;
            double g = 1.0 / r;

            Pin* p1 = comp->pin("1");
            Pin* p2 = comp->pin("2");
            if (!p1 || !p2) continue;

            int n1 = p1->nodeId;
            int n2 = p2->nodeId;

            if (n1 != 0 && n2 != 0) {
                int i1 = nodeToIndex[n1];
                int i2 = nodeToIndex[n2];
                G[i1][i1] += g;
                G[i2][i2] += g;
                G[i1][i2] -= g;
                G[i2][i1] -= g;
            } else if (n1 != 0) {
                int i1 = nodeToIndex[n1];
                G[i1][i1] += g;
            } else if (n2 != 0) {
                int i2 = nodeToIndex[n2];
                G[i2][i2] += g;
            }
        } else if (comp->componentType() == ComponentType::VoltageSource) {
            // Voltage source - need modified nodal analysis
            // For simplicity, handle DC voltage sources by creating supernode
            double v = comp->parameter("dc_value").toDouble();
            Pin* pp = comp->pin("+");
            Pin* pn = comp->pin("-");
            if (!pp || !pn) continue;

            int np = pp->nodeId;
            int nn = pn->nodeId;

            // Simple approach: if one side is ground, set the other node voltage directly
            if (nn == 0 && np != 0) {
                int ip = nodeToIndex[np];
                // Add equation V_np = v
                // We'll handle this by modifying the matrix
                for (int j = 0; j < n; ++j) G[ip][j] = 0;
                G[ip][ip] = 1;
                I[ip] = v;
            } else if (np == 0 && nn != 0) {
                int in = nodeToIndex[nn];
                for (int j = 0; j < n; ++j) G[in][j] = 0;
                G[in][in] = 1;
                I[in] = -v;
            }
            // For floating voltage sources, would need supernode - skipping for now
        }
    }

    // Solve G * V = I using Gaussian elimination
    QVector<double> V(n, 0.0);

    // Forward elimination
    for (int i = 0; i < n; ++i) {
        // Find pivot
        int pivot = i;
        for (int j = i + 1; j < n; ++j) {
            if (std::abs(G[j][i]) > std::abs(G[pivot][i])) {
                pivot = j;
            }
        }

        if (std::abs(G[pivot][i]) < 1e-12) {
            // Singular matrix
            continue;
        }

        if (pivot != i) {
            std::swap(G[pivot], G[i]);
            std::swap(I[pivot], I[i]);
        }

        // Normalize pivot row
        double piv = G[i][i];
        for (int j = i; j < n; ++j) G[i][j] /= piv;
        I[i] /= piv;

        // Eliminate below
        for (int k = i + 1; k < n; ++k) {
            double factor = G[k][i];
            if (std::abs(factor) < 1e-12) continue;
            for (int j = i; j < n; ++j) {
                G[k][j] -= factor * G[i][j];
            }
            I[k] -= factor * I[i];
        }
    }

    // Back substitution
    for (int i = n - 1; i >= 0; --i) {
        V[i] = I[i];
        for (int j = i + 1; j < n; ++j) {
            V[i] -= G[i][j] * V[j];
        }
    }

    // Map back to node names
    nodeVoltages["GND"] = 0.0;
    for (auto it = nodeToIndex.begin(); it != nodeToIndex.end(); ++it) {
        int nodeId = it.key();
        int index = it.value();
        auto nodeIt = netlist.nodes.find(nodeId);
        if (nodeIt != netlist.nodes.end()) {
            nodeVoltages[nodeIt.value().name] = V[index];
        }
    }

    return true;
}

bool Circuit::runTransientAnalysis(double tStart, double tStop, double tStep,
                                   QMap<QString, QVector<double>>& waveforms, QString& error) {
    // Placeholder for transient analysis
    // Would need to implement time-stepping with capacitor/inductor integration
    error = "Transient analysis not yet implemented";
    return false;
}

QVector<Circuit::DRCIssue> Circuit::runDRC() const {
    QVector<DRCIssue> issues;

    QStringList errors;
    validate(errors);

    for (const auto& err : errors) {
        DRCIssue issue;
        issue.severity = DRCIssue::Error;
        issue.message = err;
        issues.append(issue);
    }

    // Check for overlapping components
    for (size_t i = 0; i < m_components.size(); ++i) {
        for (size_t j = i + 1; j < m_components.size(); ++j) {
            Component* a = m_components[i];
            Component* b = m_components[j];

            QRectF ra = a->sceneBoundingRect();
            QRectF rb = b->sceneBoundingRect();

            if (ra.intersects(rb)) {
                DRCIssue issue;
                issue.severity = DRCIssue::Warning;
                issue.message = QString("Components %1 and %2 overlap").arg(a->id()).arg(b->id());
                issue.component = a;
                issues.append(issue);
            }
        }
    }

    // Check for wires crossing without junction
    for (size_t i = 0; i < m_wires.size(); ++i) {
        for (size_t j = i + 1; j < m_wires.size(); ++j) {
            Wire* a = m_wires[i];
            Wire* b = m_wires[j];

            // Simple check: any segment intersection
            for (int ai = 1; ai < a->points().size(); ++ai) {
                for (int bi = 1; bi < b->points().size(); ++bi) {
                    QPointF a1 = a->points()[ai-1], a2 = a->points()[ai];
                    QPointF b1 = b->points()[bi-1], b2 = b->points()[bi];

                    // Check line intersection (simplified)
                    // Skip if they share an endpoint (valid junction)
                    if ((a1 == b1 || a1 == b2 || a2 == b1 || a2 == b2)) continue;

                    // Line intersection test
                    auto intersect = [](QPointF p1, QPointF p2, QPointF p3, QPointF p4) -> bool {
                        auto ccw = [](QPointF a, QPointF b, QPointF c) {
                            return (c.y() - a.y()) * (b.x() - a.x()) > (b.y() - a.y()) * (c.x() - a.x());
                        };
                        return ccw(p1, p3, p4) != ccw(p2, p3, p4) && ccw(p1, p2, p3) != ccw(p1, p2, p4);
                    };

                    if (intersect(a1, a2, b1, b2)) {
                        DRCIssue issue;
                        issue.severity = DRCIssue::Error;
                        issue.message = QString("Wires cross without junction at intersection");
                        issue.wire = a;
                        issues.append(issue);
                    }
                }
            }
        }
    }

    return issues;
}

bool Circuit::saveToFile(const QString& filePath, QString& error) {
    QJsonObject root;
    root["name"] = m_name;
    root["description"] = m_description;
    root["version"] = 1;

    // Components
    QJsonArray compArray;
    for (const auto& comp : m_components) {
        QJsonObject compObj;
        auto data = comp->netlistData();
        for (auto it = data.constBegin(); it != data.constEnd(); ++it) {
            compObj[it.key()] = QJsonValue::fromVariant(it.value());
        }
        compArray.append(compObj);
    }
    root["components"] = compArray;

    // Wires
    QJsonArray wireArray;
    for (const auto& wire : m_wires) {
        QJsonObject wireObj;
        QJsonArray pointsArray;
        for (const auto& pt : wire->points()) {
            QJsonObject ptObj;
            ptObj["x"] = pt.x();
            ptObj["y"] = pt.y();
            pointsArray.append(ptObj);
        }
        wireObj["points"] = pointsArray;
        wireObj["start_component"] = wire->startComponent() ? wire->startComponent()->id() : "";
        wireObj["start_pin"] = wire->startPinName();
        wireObj["end_component"] = wire->endComponent() ? wire->endComponent()->id() : "";
        wireObj["end_pin"] = wire->endPinName();
        wireArray.append(wireObj);
    }
    root["wires"] = wireArray;

    QJsonDocument doc(root);
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        error = file.errorString();
        return false;
    }
    file.write(doc.toJson(QJsonDocument::Indented));
    return true;
}

bool Circuit::loadFromFile(const QString& filePath, QString& error) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (doc.isNull() || !doc.isObject()) {
        error = "Invalid JSON file";
        return false;
    }

    QJsonObject root = doc.object();
    clear();

    m_name = root["name"].toString();
    m_description = root["description"].toString();

    // Load components
    QJsonArray compArray = root["components"].toArray();
    for (const auto& val : compArray) {
        QJsonObject obj = val.toObject();
        int typeInt = obj["type"].toInt();
        ComponentType type = static_cast<ComponentType>(typeInt);
        QString id = obj["id"].toString();

        auto comp = ComponentFactory::instance().create(type);
        if (!comp) {
            error = QString("Unknown component type: %1").arg(typeInt);
            return false;
        }

        comp->setId(id);
        comp->setPos(QPointF(obj["pos_x"].toDouble(), obj["pos_y"].toDouble()));
        comp->setRotation(obj["rotation"].toDouble());

        // Parameters
        QJsonObject params = obj["parameters"].toObject();
        for (auto it = params.begin(); it != params.end(); ++it) {
            comp->setParameter(it.key(), it.value().toVariant());
        }

        // Pin node IDs
        QJsonArray pinsArray = obj["pins"].toArray();
        for (int i = 0; i < pinsArray.size(); ++i) {
            QJsonObject pinObj = pinsArray[i].toObject();
            QString pinName = pinObj["name"].toString();
            int nodeId = pinObj["nodeId"].toInt();
            Pin* pin = comp->pin(pinName);
            if (pin) {
                pin->nodeId = nodeId;
            }
        }

        addComponent(comp.release());
    }

    // Load wires
    QJsonArray wireArray = root["wires"].toArray();
    for (const auto& val : wireArray) {
        QJsonObject obj = val.toObject();

        Wire* wire = new Wire();
        QJsonArray pointsArray = obj["points"].toArray();
        for (const auto& ptVal : pointsArray) {
            QJsonObject ptObj = ptVal.toObject();
            wire->addPoint(QPointF(ptObj["x"].toDouble(), ptObj["y"].toDouble()));
        }

        QString startCompId = obj["start_component"].toString();
        QString startPin = obj["start_pin"].toString();
        QString endCompId = obj["end_component"].toString();
        QString endPin = obj["end_pin"].toString();

        Component* startComp = component(startCompId);
        Component* endComp = component(endCompId);

        if (startComp) wire->setStartComponent(startComp, startPin);
        if (endComp) wire->setEndComponent(endComp, endPin);

        addWire(wire);
    }

    return true;
}

} // namespace picolab