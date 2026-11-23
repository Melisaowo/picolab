#include "capacitor.h"
#include <QPainter>
#include <cmath>

namespace picolab {

Capacitor::Capacitor(const QString& id, QObject* parent)
    : Component(ComponentType::Capacitor, id, parent) {
    addPin({"1", PinDirection::Bidirectional, QPointF(-SYMBOL_WIDTH/2, 0)});
    addPin({"2", PinDirection::Bidirectional, QPointF(SYMBOL_WIDTH/2, 0)});

    parameters()["capacitance"] = Parameter{"capacitance", 1e-6, "F", "Capacitance value"};
    parameters()["voltage_rating"] = Parameter{"voltage_rating", 50.0, "V", "Voltage rating"};
    parameters()["tolerance"] = Parameter{"tolerance", 10.0, "%", "Tolerance"};
}

std::unique_ptr<Component> Capacitor::clone() const {
    auto clone = std::make_unique<Capacitor>(m_id);
    clone->setPos(m_pos);
    clone->setRotation(m_rotation);
    for (auto it = m_parameters.constBegin(); it != m_parameters.constEnd(); ++it) {
        clone->setParameter(it.key(), it.value().value);
    }
    return clone;
}

void Capacitor::drawSymbol(QPainter* painter) {
    painter->save();
    painter->setPen(QPen(Qt::black, 2));

    // Two parallel plates
    const int plateWidth = 10;
    const int plateHeight = SYMBOL_HEIGHT;
    const int gap = 8;

    // Left plate
    painter->drawLine(-gap/2, -plateHeight/2, -gap/2, plateHeight/2);
    // Right plate
    painter->drawLine(gap/2, -plateHeight/2, gap/2, plateHeight/2);

    // Connection lines
    painter->drawLine(-SYMBOL_WIDTH/2, 0, -gap/2, 0);
    painter->drawLine(gap/2, 0, SYMBOL_WIDTH/2, 0);

    // Value label
    painter->setPen(Qt::black);
    painter->setFont(QFont("Monospace", 8));
    QString valueStr = QString("%1 F").arg(capacitance(), 0, 'e', 2);
    painter->drawText(QRectF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT, SYMBOL_WIDTH, SYMBOL_HEIGHT), Qt::AlignCenter, valueStr);

    painter->restore();
}

QRectF Capacitor::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2 - 5, -SYMBOL_HEIGHT/2 - 5, SYMBOL_WIDTH + 10, SYMBOL_HEIGHT + 10);
}

QMap<QString, QVariant> Capacitor::netlistData() const {
    auto data = Component::netlistData();
    data["capacitance"] = capacitance();
    data["voltage_rating"] = voltageRating();
    return data;
}

QString Capacitor::spiceModel() const {
    // C<name> <node1> <node2> <value>
    return QString("C%1 %2 %3 %4").arg(m_id).arg(pin("1")->nodeId).arg(pin("2")->nodeId).arg(capacitance());
}

QStringList Capacitor::validate() const {
    QStringList errors = Component::validate();
    double c = capacitance();
    if (c <= 0) {
        errors.append(QString("%1: capacitance must be positive").arg(m_id));
    }
    return errors;
}

REGISTER_COMPONENT(Capacitor, Capacitor)

} // namespace picolab