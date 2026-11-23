#pragma once

#include <QString>
#include <QMap>
#include <QVector>
#include <QVariant>

namespace picolab {

class Component;

// Netlist representation for SPICE export
class Netlist {
public:
    struct Node {
        int id = -1;
        QString name;
        QVector<std::pair<Component*, int>> connections;  // component, pin index
        double voltage = 0.0;
        bool isGround = false;
    };

    struct Element {
        Component* component = nullptr;
        QString type;  // R, C, L, V, I, etc.
        QString name;
        QVector<int> nodes;  // Node IDs
        QMap<QString, QVariant> parameters;
        QString spiceLine;
    };

    struct Subcircuit {
        QString name;
        QVector<Element> elements;
        QVector<int> ports;  // External node IDs
    };

    // Netlist management
    void clear();
    int addNode(const QString& name = "");
    int getOrCreateNode(const QString& name);
    void addElement(const Element& element);
    void addSubcircuit(const Subcircuit& subckt);

    // SPICE export
    QString toSpice() const;
    QString toSpice(const QString& title) const;

    // Access
    const QMap<int, Node>& nodes() const { return m_nodes; }
    QMap<int, Node>& nodes() { return m_nodes; }  // For NetlistBuilder
    const QVector<Element>& elements() const { return m_elements; }
    const QVector<Subcircuit>& subcircuits() const { return m_subcircuits; }

    Node* node(int id) { return m_nodes.contains(id) ? &m_nodes[id] : nullptr; }
    const Node* node(int id) const { auto it = m_nodes.constFind(id); return it != m_nodes.constEnd() ? &it.value() : nullptr; }

    // For NetlistBuilder
    void setGroundNode();
    void addConnection(int nodeId, Component* comp, int pinIndex);

private:
    QMap<int, Node> m_nodes;
    QVector<Element> m_elements;
    QVector<Subcircuit> m_subcircuits;
    int m_nextNodeId = 1;  // 0 is reserved for ground
};

// Netlist builder for extracting from circuit
class NetlistBuilder {
public:
    static Netlist buildFromCircuit(const QVector<Component*>& components, const QVector<class Wire*>& wires);

private:
    static void assignNodeIds(Netlist& netlist, const QVector<Component*>& components, const QVector<Wire*>& wires);
    static void createElements(Netlist& netlist, const QVector<Component*>& components);
};

} // namespace picolab