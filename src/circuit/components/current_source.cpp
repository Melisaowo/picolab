#include "current_source.h"
#include <QPainter>
#include <cmath>

namespace picolab {

CurrentSource::CurrentSource(const QString& id, QObject* parent)
    : Component(ComponentType::CurrentSource, id, parent) {
    addPin({"+", PinDirection::Output, QPointF(0, -SYMBOL_HEIGHT/2)});
    addPin({"-", PinDirection::Input, QPointF(0, SYMBOL_HEIGHT/2)});

    parameters()["type"] = Parameter{"type", static_cast<int>(CurrentSourceType::DC), "", "Source type"};
    parameters()["dc_value"] = Parameter{"dc_value", 1e-3, "A", "DC current value"};
    parameters()["ac_amplitude"] = Parameter{"ac_amplitude", 1e-3, "A", "AC amplitude"};
    parameters()["ac_phase"] = Parameter{"ac_phase", 0.0, "deg", "AC phase"};
}

std::unique_ptr<Component> CurrentSource::clone() const {
    auto clone = std::make_unique<CurrentSource>(m_id);
    clone->setPos(m_pos);
    clone->setRotation(m_rotation);
    for (auto it = m_parameters.constBegin(); it != m_parameters.constEnd(); ++it) {
        clone->setParameter(it.key(), it.value().value);
    }
    return clone;
}

void CurrentSource::drawSymbol(QPainter* painter) {
    painter->save();
    painter->setPen(QPen(Qt::black, 2));

    // Circle
    int radius = SYMBOL_HEIGHT / 4;
    painter->drawEllipse(QPointF(0, 0), radius, radius);

    // Arrow inside circle
    QPainterPath arrow;
    arrow.moveTo(0, -radius/2);
    arrow.lineTo(-radius/2, radius/2);
    arrow.lineTo(radius/2, radius/2);
    arrow.closeSubpath();
    painter->drawPath(arrow);
    painter->fillPath(arrow, Qt::black);

    // Connection lines
    painter->drawLine(0, -radius, 0, -SYMBOL_HEIGHT/2);
    painter->drawLine(0, radius, 0, SYMBOL_HEIGHT/2);

    // Value label
    painter->setPen(Qt::black);
    painter->setFont(QFont("Monospace", 8));
    QString valueStr = QString("%1 A").arg(dcValue(), 0, 'e', 2);
    painter->drawText(QRectF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2 - 20, SYMBOL_WIDTH, 20), Qt::AlignCenter, valueStr);

    // Type indicator
    QString typeStr;
    switch (sourceType()) {
        case CurrentSourceType::DC: typeStr = "DC"; break;
        case CurrentSourceType::AC: typeStr = "AC"; break;
        case CurrentSourceType::Pulse: typeStr = "PULSE"; break;
        case CurrentSourceType::Sine: typeStr = "SINE"; break;
    }
    painter->drawText(QRectF(-SYMBOL_WIDTH/2, SYMBOL_HEIGHT/2, SYMBOL_WIDTH, 20), Qt::AlignCenter, typeStr);

    painter->restore();
}

QRectF CurrentSource::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2 - 5, -SYMBOL_HEIGHT/2 - 5, SYMBOL_WIDTH + 10, SYMBOL_HEIGHT + 10);
}

QMap<QString, QVariant> CurrentSource::netlistData() const {
    auto data = Component::netlistData();
    data["type"] = static_cast<int>(sourceType());
    data["dc_value"] = dcValue();
    data["ac_amplitude"] = parameter("ac_amplitude").toDouble();
    data["ac_phase"] = parameter("ac_phase").toDouble();
    return data;
}

QString CurrentSource::spiceModel() const {
    QString type;
    QStringList params;

    switch (sourceType()) {
        case CurrentSourceType::DC:
            type = "DC";
            params << QString::number(dcValue());
            break;
        case CurrentSourceType::AC:
            type = "AC";
            params << QString::number(parameter("ac_amplitude").toDouble()) << QString::number(parameter("ac_phase").toDouble());
            break;
        case CurrentSourceType::Pulse:
            type = "PULSE";
            break;
        case CurrentSourceType::Sine:
            type = "SIN";
            break;
    }

    QString paramsStr = params.join(" ");
    return QString("I%1 %2 %3 %4 %5").arg(m_id).arg(pin("+")->nodeId).arg(pin("-")->nodeId).arg(type).arg(paramsStr);
}

QStringList CurrentSource::validate() const {
    QStringList errors = Component::validate();
    return errors;
}

REGISTER_COMPONENT(CurrentSource, CurrentSource)

} // namespace picolab