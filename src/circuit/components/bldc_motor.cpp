#include "bldc_motor.h"
#include <QPainter>
#include <QFont>
#include <cmath>

namespace picolab {

BLDCMotor::BLDCMotor(const QString& id, QObject* parent)
    : Component(ComponentType::BLDC_MOTOR, id, parent) {
    initializePins();
    initializeParameters();
}

void BLDCMotor::initializePins() {
    // Three phase connections
    addPin({"PHASE_A", PinDirection::Power, QPointF(-35, -20)});
    addPin({"PHASE_B", PinDirection::Power, QPointF(-35, 0)});
    addPin({"PHASE_C", PinDirection::Power, QPointF(-35, 20)});
}

void BLDCMotor::initializeParameters() {
    m_parameters["kv_rating"] = Parameter{"KV Rating", 1950, "RPM/V", "Motor KV"};
    m_parameters["max_power_w"] = Parameter{"Max Power", 500.0, "W", "Max mechanical power"};
    m_parameters["max_current_a"] = Parameter{"Max Current", 40.0, "A", "Max continuous current"};
    m_parameters["pole_pairs"] = Parameter{"Pole Pairs", 7, "", "Number of pole pairs"};
    m_parameters["r_phase_ohm"] = Parameter{"Phase R", 0.05, "Ω", "Phase resistance"};
    m_parameters["l_phase_uh"] = Parameter{"Phase L", 10.0, "µH", "Phase inductance"};
    m_parameters["lambda_flux"] = Parameter{"Flux Linkage", 0.01, "Wb", "Rotor flux linkage"};
    m_parameters["inertia_kgm2"] = Parameter{"Inertia", 1e-5, "kg·m²", "Rotor inertia"};
    m_parameters["mass_kg"] = Parameter{"Mass", 0.05, "kg", "Motor mass"};
    m_parameters["prop_diameter_inch"] = Parameter{"Prop Diameter", 5.0, "in", "Propeller diameter"};
    m_parameters["prop_pitch_inch"] = Parameter{"Prop Pitch", 4.5, "in", "Propeller pitch"};
    m_parameters["thrust_coefficient"] = Parameter{"Thrust Coeff", 1e-4, "N/(RPM²)", "Ct"};
    m_parameters["torque_coefficient"] = Parameter{"Torque Coeff", 1e-5, "N·m/(RPM²)", "Cq"};
}

std::unique_ptr<Component> BLDCMotor::clone() const {
    auto copy = std::make_unique<BLDCMotor>(m_id);
    copy->setPos(m_pos);
    copy->setRotation(m_rotation);
    copy->m_parameters = m_parameters;
    copy->m_pins = m_pins;
    return copy;
}

QMap<QString, QVariant> BLDCMotor::netlistData() const {
    return Component::netlistData();
}

QString BLDCMotor::spiceModel() const {
    return "";
}

QStringList BLDCMotor::validate() const {
    QStringList errors = Component::validate();

    if (kvRating() < 500 || kvRating() > 3000) {
        errors.append(QString("%1: KV %2 out of range (500-3000)").arg(m_id).arg(kvRating()));
    }
    if (polePairs() < 3 || polePairs() > 7) {
        errors.append(QString("%1: pole pairs %2 out of range (3-7)").arg(m_id).arg(polePairs()));
    }
    if (propDiameterInch() < 3 || propDiameterInch() > 12) {
        errors.append(QString("%1: prop diameter %2 out of range (3-12)").arg(m_id).arg(propDiameterInch()));
    }

    return errors;
}

void BLDCMotor::drawSymbol(QPainter* painter) {
    painter->save();

    QRectF rect = symbolRect();
    QRectF body = rect.adjusted(5, 5, -5, -5);

    // Circular motor body
    painter->setBrush(QColor(245, 245, 255));
    painter->setPen(QPen(Qt::darkCyan, 2));
    QPointF center = body.center();
    double radius = std::min(body.width(), body.height()) / 2 - 5;
    painter->drawEllipse(center, radius, radius);

    // Stator windings (3-phase symbol)
    painter->setPen(QPen(Qt::darkCyan, 1.5));
    for (int i = 0; i < 3; ++i) {
        double angle = i * 120.0 * M_PI / 180.0;
        double x1 = center.x() + (radius * 0.3) * std::cos(angle);
        double y1 = center.y() + (radius * 0.3) * std::sin(angle);
        double x2 = center.x() + (radius * 0.8) * std::cos(angle);
        double y2 = center.y() + (radius * 0.8) * std::sin(angle);
        painter->drawLine(QPointF(x1, y1), QPointF(x2, y2));
    }

    // Rotor (inner circle)
    painter->setBrush(QColor(200, 200, 220));
    painter->drawEllipse(center, radius * 0.3, radius * 0.3);

    // Label
    painter->setFont(QFont("Monospace", 8));
    painter->setPen(Qt::darkCyan);
    painter->drawText(body.bottomLeft() + QPointF(2, -2), "BLDC");

    // KV rating
    painter->setFont(QFont("Monospace", 6));
    painter->drawText(body.topLeft() + QPointF(2, 12), QString("%1KV").arg(kvRating()));

    // Pin labels
    painter->setFont(QFont("Monospace", 7));
    for (const auto& pin : m_pins) {
        QPointF gp = pinGlobalPos(pin);
        QString label = pin.name;
        painter->setPen(Qt::magenta);
        QPointF textPos = gp;
        if (pin.localPos.x() < 0) textPos -= QPointF(painter->fontMetrics().horizontalAdvance(label) + 8, -3);
        else textPos += QPointF(8, 3);
        painter->drawText(textPos, label);
    }

    painter->restore();
}

QRectF BLDCMotor::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2, SYMBOL_WIDTH, SYMBOL_HEIGHT);
}

REGISTER_COMPONENT(BLDC_MOTOR, BLDCMotor)

} // namespace picolab