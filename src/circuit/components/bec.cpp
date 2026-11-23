#include "bec.h"
#include <QPainter>
#include <QFont>

namespace picolab {

BEC::BEC(const QString& id, QObject* parent)
    : Component(ComponentType::BEC, id, parent) {
    initializePins();
    initializeParameters();
}

void BEC::initializePins() {
    addPin({"VIN", PinDirection::Power, QPointF(-35, -15)});
    addPin({"GND", PinDirection::Ground, QPointF(-35, 15)});
    addPin({"VOUT", PinDirection::Power, QPointF(35, 0)});
}

void BEC::initializeParameters() {
    // Type: 0=LINEAR, 1=SWITCHING
    m_parameters["bec_type"] = Parameter{"Type", 1, "", "0=LINEAR, 1=SWITCHING"};
    m_parameters["output_voltage_v"] = Parameter{"Output Voltage", 5.0, "V", "Regulated output voltage"};
    m_parameters["max_current_a"] = Parameter{"Max Current", 3.0, "A", "Maximum output current"};
    m_parameters["efficiency"] = Parameter{"Efficiency", 0.92, "", "Efficiency at max load (0.7-0.98)"};
    m_parameters["input_voltage_min"] = Parameter{"Vin Min", 6.0, "V", "Minimum input voltage"};
    m_parameters["input_voltage_max"] = Parameter{"Vin Max", 25.2, "V", "Maximum input voltage"};
}

std::unique_ptr<Component> BEC::clone() const {
    auto copy = std::make_unique<BEC>(m_id);
    copy->setPos(m_pos);
    copy->setRotation(m_rotation);
    copy->m_parameters = m_parameters;
    copy->m_pins = m_pins;
    return copy;
}

QMap<QString, QVariant> BEC::netlistData() const {
    return Component::netlistData();
}

QString BEC::spiceModel() const {
    // Simplified: voltage source with series resistance representing regulation
    double vout = outputVoltageV();
    double r = (1.0 - efficiency()) * vout / maxCurrentA(); // rough approximation
    return QString("Vout %1 %2 DC %3\nRreg %1 %4 %5")
        .arg("VOUT").arg("GND").arg(vout).arg("VOUT_int").arg(r);
}

QStringList BEC::validate() const {
    QStringList errors = Component::validate();

    double vout = outputVoltageV();
    if (vout != 3.3 && vout != 5.0 && vout != 6.0 && vout != 9.0 && vout != 12.0) {
        errors.append(QString("%1: output voltage %2V not standard (3.3/5/6/9/12)").arg(m_id).arg(vout));
    }
    if (maxCurrentA() < 0.5 || maxCurrentA() > 10) {
        errors.append(QString("%1: max current %2A out of range (0.5-10)").arg(m_id).arg(maxCurrentA()));
    }
    if (efficiency() < 0.7 || efficiency() > 0.98) {
        errors.append(QString("%1: efficiency %2 out of range (0.7-0.98)").arg(m_id).arg(efficiency()));
    }
    if (inputVoltageMax() <= inputVoltageMin()) {
        errors.append(QString("%1: input voltage max must be > min").arg(m_id));
    }

    return errors;
}

void BEC::drawSymbol(QPainter* painter) {
    painter->save();

    QRectF rect = symbolRect();
    QRectF body = rect.adjusted(5, 5, -5, -5);
    QColor becColor(180, 150, 0);  // Dark yellow

    // Body
    painter->setBrush(QColor(255, 250, 230));
    painter->setPen(QPen(becColor.darker(), 1));
    painter->drawRoundedRect(body, 4, 4);

    // Arrow symbol for regulator
    painter->setPen(QPen(becColor.darker(), 2));
    painter->setBrush(becColor.darker());
    QPointF center = body.center();
    QPolygonF arrow;
    arrow << QPointF(center.x() - 15, center.y())
          << QPointF(center.x() + 15, center.y() - 8)
          << QPointF(center.x() + 15, center.y() + 8);
    painter->drawPolygon(arrow);

    // Label
    painter->setFont(QFont("Monospace", 8));
    painter->setPen(becColor.darker());
    painter->drawText(body.topLeft() + QPointF(5, 15), "BEC");

    // Type
    QString typeStr = (becType() == Type::LINEAR) ? "LIN" : "SMPS";
    painter->setFont(QFont("Monospace", 6));
    painter->drawText(body.bottomLeft() + QPointF(2, -2), typeStr);

    // Voltage
    painter->drawText(body.topRight() + QPointF(-30, 12), QString("%1V").arg(outputVoltageV(), 0, 'f', 1));

    // Pin labels
    painter->setFont(QFont("Monospace", 7));
    for (const auto& pin : m_pins) {
        QPointF gp = pinGlobalPos(pin);
        QString label = pin.name;
        if (pin.direction == PinDirection::Power) painter->setPen(Qt::red);
        else if (pin.direction == PinDirection::Ground) painter->setPen(Qt::darkGreen);
        else painter->setPen(Qt::black);

        QPointF textPos = gp;
        if (pin.localPos.x() < 0) textPos -= QPointF(painter->fontMetrics().horizontalAdvance(label) + 8, -3);
        else textPos += QPointF(8, 3);
        painter->drawText(textPos, label);
    }

    painter->restore();
}

QRectF BEC::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2, SYMBOL_WIDTH, SYMBOL_HEIGHT);
}

REGISTER_COMPONENT(BEC, BEC)

} // namespace picolab