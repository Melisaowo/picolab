#include "wire.h"
#include "component.h"
#include "circuit.h"

#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include <cmath>
#include <algorithm>

namespace picolab {

Wire::Wire(QObject* parent) : QObject(parent) {
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges, true);
    setCacheMode(QGraphicsItem::DeviceCoordinateCache);
    setZValue(0);  // Below components
}

Wire::Wire(Component* startComp, const QString& startPin, Component* endComp, const QString& endPin, QObject* parent)
    : QObject(parent) {
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges, true);
    setCacheMode(QGraphicsItem::DeviceCoordinateCache);
    setZValue(0);  // Below components

    setStartComponent(startComp, startPin);
    setEndComponent(endComp, endPin);
}

QRectF Wire::boundingRect() const {
    if (m_points.size() < 2) return QRectF();

    qreal minX = m_points[0].x(), maxX = m_points[0].x();
    qreal minY = m_points[0].y(), maxY = m_points[0].y();

    for (const auto& pt : m_points) {
        minX = std::min(minX, pt.x());
        maxX = std::max(maxX, pt.x());
        minY = std::min(minY, pt.y());
        maxY = std::max(maxY, pt.y());
    }

    return QRectF(minX - 3, minY - 3, maxX - minX + 6, maxY - minY + 6);
}

void Wire::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget*) {
    if (m_points.size() < 2) return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);

    QPen pen(Qt::black, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    if (m_selected || (option->state & QStyle::State_Selected)) {
        pen.setColor(QColor(0, 120, 215));
        pen.setWidth(3);
    }
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);

    // Draw wire segments
    for (int i = 1; i < m_points.size(); ++i) {
        painter->drawLine(m_points[i-1], m_points[i]);
    }

    // Draw junction dots at connection points
    painter->setBrush(Qt::black);
    for (const auto& pt : m_points) {
        painter->drawEllipse(pt, 3, 3);
    }

    painter->restore();
}

void Wire::addPoint(const QPointF& point) {
    m_points.append(point);
    prepareGeometryChange();
    emit geometryChanged();
}

void Wire::setPoint(int index, const QPointF& point) {
    if (index >= 0 && index < m_points.size()) {
        m_points[index] = point;
        prepareGeometryChange();
        emit geometryChanged();
    }
}

void Wire::setStartComponent(Component* comp, const QString& pinName) {
    m_startComponent = comp;
    m_startPinName = pinName;
    if (comp && comp->pin(pinName)) {
        if (m_points.isEmpty()) {
            m_points.append(comp->pinGlobalPos(*comp->pin(pinName)));
        } else {
            m_points[0] = comp->pinGlobalPos(*comp->pin(pinName));
        }
    }
    emit geometryChanged();
}

void Wire::setEndComponent(Component* comp, const QString& pinName) {
    m_endComponent = comp;
    m_endPinName = pinName;
    if (comp && comp->pin(pinName)) {
        if (m_points.size() < 2) {
            m_points.append(comp->pinGlobalPos(*comp->pin(pinName)));
        } else {
            m_points.last() = comp->pinGlobalPos(*comp->pin(pinName));
        }
    }
    emit geometryChanged();
}

void Wire::updateGeometry() {
    if (m_startComponent && m_startComponent->pin(m_startPinName)) {
        if (m_points.isEmpty()) {
            m_points.append(m_startComponent->pinGlobalPos(*m_startComponent->pin(m_startPinName)));
        } else {
            m_points[0] = m_startComponent->pinGlobalPos(*m_startComponent->pin(m_startPinName));
        }
    }
    if (m_endComponent && m_endComponent->pin(m_endPinName)) {
        if (m_points.size() < 2) {
            m_points.append(m_endComponent->pinGlobalPos(*m_endComponent->pin(m_endPinName)));
        } else {
            m_points.last() = m_endComponent->pinGlobalPos(*m_endComponent->pin(m_endPinName));
        }
    }
    prepareGeometryChange();
    emit geometryChanged();
}

// Wire serialization
void Wire::serialize(QDataStream& stream) const {
    stream << m_startPinName;
    stream << m_endPinName;
    stream << m_netId;
    stream << static_cast<quint32>(m_points.size());
    for (const auto& pt : m_points) {
        stream << pt;
    }
}

Wire* Wire::deserialize(Circuit* circuit, QDataStream& stream, const QMap<QString, QString>& idMap) {
    Q_UNUSED(circuit);
    Q_UNUSED(idMap);

    QString startPinName, endPinName;
    int netId;
    quint32 pointCount;

    stream >> startPinName >> endPinName >> netId >> pointCount;

    QVector<QPointF> points;
    for (quint32 i = 0; i < pointCount; ++i) {
        QPointF pt;
        stream >> pt;
        points.append(pt);
    }

    Wire* wire = new Wire();
    wire->m_startPinName = startPinName;
    wire->m_endPinName = endPinName;
    wire->m_netId = netId;
    wire->m_points = points;

    return wire;
}

} // namespace picolab