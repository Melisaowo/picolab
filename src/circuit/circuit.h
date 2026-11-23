#pragma once

#include <QObject>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QMap>
#include <QVector>
#include <QVariant>
#include <memory>
#include <functional>

#include "component.h"
#include "wire.h"

namespace picolab {

class SchematicEditor;

class Circuit : public QObject {
    Q_OBJECT

public:
    explicit Circuit(QObject* parent = nullptr);
    ~Circuit() override;

    // Component management
    void addComponent(Component* component);
    void removeComponent(Component* component);
    Component* component(const QString& id) const;
    QVector<Component*> components() const;
    void clear();

    // Wire management
    void addWire(Wire* wire);
    void removeWire(Wire* wire);
    QVector<Wire*> wires() const;

    // Netlist extraction
    struct Netlist {
        struct Node {
            int id = -1;
            QString name;
            QVector<std::pair<Component*, int>> connections;  // component, pin index
            double voltage = 0.0;  // DC solution
        };
        struct Element {
            Component* component = nullptr;
            QString spiceLine;
        };

        QMap<int, Node> nodes;
        QVector<Element> elements;
        int groundNode = 0;
    };

    Netlist extractNetlist() const;
    bool validate(QStringList& errors) const;

    // Simulation
    bool runDCAnalysis(QMap<QString, double>& nodeVoltages, QString& error) const;
    bool runTransientAnalysis(double tStart, double tStop, double tStep,
                              QMap<QString, QVector<double>>& waveforms, QString& error);

    // DRC
    struct DRCIssue {
        enum Severity { Error, Warning, Info };
        Severity severity = Warning;
        QString message;
        Component* component = nullptr;
        Wire* wire = nullptr;
    };
    QVector<DRCIssue> runDRC() const;

    // File I/O
    bool saveToFile(const QString& filePath, QString& error);
    bool loadFromFile(const QString& filePath, QString& error);

    // Scene integration
    QGraphicsScene* scene() const { return m_scene; }
    void setScene(QGraphicsScene* scene) { m_scene = scene; }

    // Metadata
    QString name() const { return m_name; }
    void setName(const QString& name) { m_name = name; }

    QString description() const { return m_description; }
    void setDescription(const QString& desc) { m_description = desc; }

signals:
    void componentAdded(Component* component);
    void componentRemoved(Component* component);
    void wireAdded(Wire* wire);
    void wireRemoved(Wire* wire);
    void changed();

private:
    QString m_name;
    QString m_description;
    QGraphicsScene* m_scene = nullptr;
    QVector<Component*> m_components;
    QVector<Wire*> m_wires;
    QMap<QString, Component*> m_componentMap;
};

} // namespace picolab

Q_DECLARE_METATYPE(picolab::Circuit*)