#pragma once

#include <QObject>
#include <QGraphicsItem>
#include <QPointF>
#include <QVector>
#include <QVariant>

#include "component.h"

namespace picolab {

// Wire class for connections
class Wire : public QObject, public QGraphicsItem {
    Q_OBJECT
    Q_INTERFACES(QGraphicsItem)

public:
    struct Segment {
        QPointF start;
        QPointF end;
    };

    explicit Wire(QObject* parent = nullptr);
    Wire(Component* startComp, const QString& startPin, Component* endComp, const QString& endPin, QObject* parent = nullptr);
    ~Wire() override = default;

    // QGraphicsItem
    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget = nullptr) override;

    // Wire geometry
    void addPoint(const QPointF& point);
    void setPoint(int index, const QPointF& point);
    const QVector<QPointF>& points() const { return m_points; }
    int pointCount() const { return m_points.size(); }

    // Connection endpoints
    Component* startComponent() const { return m_startComponent; }
    void setStartComponent(Component* comp, const QString& pinName);
    Component* endComponent() const { return m_endComponent; }
    void setEndComponent(Component* comp, const QString& pinName);

    QString startPinName() const { return m_startPinName; }
    QString endPinName() const { return m_endPinName; }

    // Update geometry from connected components
    void updateGeometry();

    // Netlist
    int netId() const { return m_netId; }
    void setNetId(int id) { m_netId = id; }

    bool isComplete() const { return m_startComponent && m_endComponent; }

    // Serialization
    void serialize(QDataStream& stream) const;
    static Wire* deserialize(Circuit* circuit, QDataStream& stream, const QMap<QString, QString>& idMap);

signals:
    void geometryChanged();

private:
    QVector<QPointF> m_points;
    Component* m_startComponent = nullptr;
    Component* m_endComponent = nullptr;
    QString m_startPinName;
    QString m_endPinName;
    int m_netId = -1;
    bool m_selected = false;
};

} // namespace picolab

Q_DECLARE_METATYPE(picolab::Wire*)