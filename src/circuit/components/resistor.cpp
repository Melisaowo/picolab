#include "resistor.h"
#include <QPainter>
#include <cmath>

namespace picolab {

Resistor::Resistor(const QString& id, QObject* parent)
    : Component(ComponentType::Resistor, id, parent) {
    // Pins
    addPin({"1", PinDirection::Bidirectional, QPointF(-SYMBOL_WIDTH/2, 0)});
    addPin({"2", PinDirection::Bidirectional, QPointF(SYMBOL_WIDTH/2, 0)});

    // Parameters
    parameters()["resistance"] = Parameter{"resistance", 1000.0, "Ω", "Resistance value"};
    parameters()["tolerance"] = Parameter{"tolerance", 5.0, "%", "Tolerance"};
    parameters()["power"] = Parameter{"power", 0.25, "W", "Power rating"};
}

std::unique_ptr<Component> Resistor::clone() const {
    auto clone = std::make_unique<Resistor>(m_id);
    clone->setPos(m_pos);
    clone->setRotation(m_rotation);
    for (auto it = m_parameters.constBegin(); it != m_parameters.constEnd(); ++it) {
        clone->setParameter(it.key(), it.value().value);
    }
    return clone;
}

void Resistor::drawSymbol(QPainter* painter) {
    painter->save();

    // Body - zigzag
    painter->setPen(QPen(Qt::black, 2));

    const int segments = 6;
    const int width = SYMBOL_WIDTH;
    const int height = SYMBOL_HEIGHT;
    const qreal segmentWidth = width / static_cast<qreal>(segments);

    QPainterPath path;
    path.moveTo(-width/2, 0);

    for (int i = 0; i < segments; ++i) {
        qreal x1 = -width/2 + i * segmentWidth;
        qreal x2 = x1 + segmentWidth / 2;
        qreal x3 = x1 + segmentWidth;

        qreal y = (i % 2 == 0) ? height/2 : -height/2;

        path.lineTo(x2, y);
        path.lineTo(x3, 0);
    }

    painter->drawPath(path);

    // Pin connection lines
    painter->drawLine(-width/2 - 5, 0, -width/2, 0);
    painter->drawLine(width/2, 0, width/2 + 5, 0);

    // Value label
    painter->setPen(Qt::black);
    painter->setFont(QFont("Monospace", 8));
    QString valueStr = QString("%1 Ω").arg(resistance(), 0, 'f', 1);
    painter->drawText(QRectF(-width/2, -height, width, height), Qt::AlignCenter, valueStr);

    painter->restore();
}

QRectF Resistor::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2 - 5, -SYMBOL_HEIGHT/2 - 5, SYMBOL_WIDTH + 10, SYMBOL_HEIGHT + 10);
}

QMap<QString, QVariant> Resistor::netlistData() const {
    auto data = Component::netlistData();
    data["resistance"] = resistance();
    data["tolerance"] = parameter("tolerance").toDouble();
    data["power"] = parameter("power").toDouble();
    return data;
}

QString Resistor::spiceModel() const {
    // R<name> <node1> <node2> <value>
    return QString("R%1 %2 %3 %4").arg(m_id).arg(pin("1")->nodeId).arg(pin("2")->nodeId).arg(resistance());
}

QStringList Resistor::validate() const {
    QStringList errors = Component::validate();
    double r = resistance();
    if (r <= 0) {
        errors.append(QString("%1: resistance must be positive").arg(m_id));
    }
    if (r > 1e12) {
        errors.append(QString("%1: resistance unusually high (>1TΩ)").arg(m_id));
    }
    return errors;
}

REGISTER_COMPONENT(Resistor, Resistor)

} // namespace picolab