#include "esc.h"
#include <QPainter>
#include <QFont>

namespace picolab {

ESC_Component::ESC_Component(const QString& id, QObject* parent)
    : Component(ComponentType::ESC, id, parent) {
    initializePins();
    initializeParameters();
}

void ESC_Component::initializePins() {
    // Pins: VBAT, GND, PWM_IN, PHASE_A, PHASE_B, PHASE_C, TELEMETRY
    addPin({"VBAT", PinDirection::Power, QPointF(-40, -30)});
    addPin({"GND", PinDirection::Ground, QPointF(-40, 30)});
    addPin({"PWM_IN", PinDirection::Input, QPointF(-40, 0)});
    addPin({"PHASE_A", PinDirection::Output, QPointF(40, -20)});
    addPin({"PHASE_B", PinDirection::Output, QPointF(40, 0)});
    addPin({"PHASE_C", PinDirection::Output, QPointF(40, 20)});
    addPin({"TELEMETRY", PinDirection::Output, QPointF(0, -35)});
}

void ESC_Component::initializeParameters() {
    // Type: 0=BLHELI_S, 1=BLHELI_32, 2=AM32, 3=KISS, 4=SIMONK, 5=GENERIC
    m_parameters["esc_type"] = Parameter{"ESC Type", 1, "", "0=BLHELI_S,1=BLHELI_32,2=AM32,3=KISS,4=SIMONK,5=GENERIC"};
    m_parameters["max_current_a"] = Parameter{"Max Current (A)", 50.0, "A", "Continuous current rating"};
    m_parameters["burst_current_a"] = Parameter{"Burst Current (A)", 60.0, "A", "10s burst current"};
    m_parameters["kv_rating"] = Parameter{"Motor KV", 1950, "RPM/V", "Motor KV rating"};

    // Input protocol: 0=PWM, 1=ONESHOT125, 2=ONESHOT42, 3=MULTISHOT, 4=DSHOT150, 5=DSHOT300, 6=DSHOT600, 7=DSHOT1200
    m_parameters["input_protocol"] = Parameter{"Input Protocol", 6, "", "0=PWM..7=DSHOT1200"};
    m_parameters["pwm_freq_hz"] = Parameter{"PWM Freq (Hz)", 24000, "Hz", "Switching frequency"};
    m_parameters["dead_time_ns"] = Parameter{"Dead Time (ns)", 300, "ns", "Dead time insertion"};
    m_parameters["motor_poles"] = Parameter{"Motor Poles", 14, "", "Number of motor poles"};
    m_parameters["r_phase_ohm"] = Parameter{"Phase R (Ω)", 0.05, "Ω", "Phase resistance"};
    m_parameters["l_phase_uh"] = Parameter{"Phase L (µH)", 10.0, "µH", "Phase inductance"};
}

std::unique_ptr<Component> ESC_Component::clone() const {
    auto copy = std::make_unique<ESC_Component>(m_id);
    copy->setPos(m_pos);
    copy->setRotation(m_rotation);
    copy->m_parameters = m_parameters;
    copy->m_pins = m_pins;
    return copy;
}

QMap<QString, QVariant> ESC_Component::netlistData() const {
    return Component::netlistData();
}

QString ESC_Component::spiceModel() const {
    return "";
}

QStringList ESC_Component::validate() const {
    QStringList errors = Component::validate();

    if (maxCurrentA() <= 0) {
        errors.append(QString("%1: max current must be positive").arg(m_id));
    }
    if (burstCurrentA() < maxCurrentA()) {
        errors.append(QString("%1: burst current must be >= max current").arg(m_id));
    }
    if (kvRating() < 500 || kvRating() > 3000) {
        errors.append(QString("%1: KV rating %2 out of range (500-3000)").arg(m_id).arg(kvRating()));
    }
    if (pwmFreqHz() < 8000 || pwmFreqHz() > 48000) {
        errors.append(QString("%1: PWM freq %2 out of range (8k-48k)").arg(m_id).arg(pwmFreqHz()));
    }
    if (motorPoles() % 2 != 0 || motorPoles() < 6 || motorPoles() > 14) {
        errors.append(QString("%1: motor poles must be even 6-14").arg(m_id));
    }

    return errors;
}

void ESC_Component::drawSymbol(QPainter* painter) {
    painter->save();

    QRectF rect = symbolRect();
    QRectF body = rect.adjusted(5, 5, -5, -5);

    // Body
    painter->setBrush(QColor(255, 240, 230));
    painter->setPen(QPen(Qt::darkMagenta, 1));
    painter->drawRoundedRect(body, 4, 4);

    // Three-phase output symbol
    painter->setPen(QPen(Qt::darkMagenta, 2));
    double cx = body.center().x();
    double cy = body.center().y();
    for (int i = 0; i < 3; ++i) {
        double y = cy - 15 + i * 15;
        painter->drawLine(QPointF(cx - 10, y), QPointF(cx + 10, y));
        painter->drawText(QPointF(cx - 25, y + 3), QString("φ%1").arg(i+1));
    }

    // Label
    painter->setFont(QFont("Monospace", 8));
    painter->setPen(Qt::darkMagenta);
    painter->drawText(body.topLeft() + QPointF(5, 15), "ESC");

    // Type indicator
    QString typeStr;
    switch (escType()) {
        case Type::BLHELI_S: typeStr = "BLH_S"; break;
        case Type::BLHELI_32: typeStr = "BLH_32"; break;
        case Type::AM32: typeStr = "AM32"; break;
        case Type::KISS: typeStr = "KISS"; break;
        case Type::SIMONK: typeStr = "SIMONK"; break;
        case Type::GENERIC: typeStr = "GEN"; break;
    }
    painter->setFont(QFont("Monospace", 6));
    painter->drawText(body.bottomLeft() + QPointF(2, -2), typeStr);

    // Pin labels
    painter->setFont(QFont("Monospace", 7));
    for (const auto& pin : m_pins) {
        QPointF gp = pinGlobalPos(pin);
        QString label = pin.name;
        if (pin.direction == PinDirection::Power) painter->setPen(Qt::red);
        else if (pin.direction == PinDirection::Ground) painter->setPen(Qt::darkGreen);
        else if (pin.direction == PinDirection::Input) painter->setPen(Qt::blue);
        else if (pin.direction == PinDirection::Output) painter->setPen(Qt::magenta);
        else painter->setPen(Qt::black);

        QPointF textPos = gp;
        if (pin.localPos.x() < 0) textPos -= QPointF(painter->fontMetrics().horizontalAdvance(label) + 8, -3);
        else textPos += QPointF(8, 3);
        painter->drawText(textPos, label);
    }

    painter->restore();
}

QRectF ESC_Component::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2, SYMBOL_WIDTH, SYMBOL_HEIGHT);
}

REGISTER_COMPONENT(ESC, ESC_Component)

} // namespace picolab