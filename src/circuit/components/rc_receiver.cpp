#include "rc_receiver.h"
#include <QPainter>
#include <QFont>

namespace picolab {

RC_Receiver::RC_Receiver(const QString& id, QObject* parent)
    : Component(ComponentType::RC_RECEIVER, id, parent) {
    initializePins();
    initializeParameters();
}

void RC_Receiver::initializePins() {
    // Pins: VCC, GND, TX (to MCU RX), RX (from MCU TX), RSSI
    addPin({"VCC", PinDirection::Power, QPointF(-40, -20)});
    addPin({"GND", PinDirection::Ground, QPointF(-40, 20)});
    addPin({"TX", PinDirection::Output, QPointF(40, -10)});
    addPin({"RX", PinDirection::Input, QPointF(40, 0)});
    addPin({"RSSI", PinDirection::Output, QPointF(40, 10)});
}

void RC_Receiver::initializeParameters() {
    // Protocol: 0=PWM, 1=PPM, 2=SBUS, 3=CRSF, 4=ELRS, 5=IBUS
    m_parameters["protocol"] = Parameter{"Protocol", 3, "", "0=PWM,1=PPM,2=SBUS,3=CRSF,4=ELRS,5=IBUS"};
    m_parameters["channel_count"] = Parameter{"Channel Count", 12, "", "Number of RC channels (4-16)"};
    m_parameters["frame_rate_hz"] = Parameter{"Frame Rate (Hz)", 500, "Hz", "Frame rate for digital protocols"};
    m_parameters["failsafe_values"] = Parameter{"Failsafe Values", QVariantList{0.5, 0.5, 0.0, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5}, "", "Normalized failsafe per channel (0-1)"};
}

std::unique_ptr<Component> RC_Receiver::clone() const {
    auto copy = std::make_unique<RC_Receiver>(m_id);
    copy->setPos(m_pos);
    copy->setRotation(m_rotation);
    copy->m_parameters = m_parameters;
    copy->m_pins = m_pins;
    return copy;
}

QMap<QString, QVariant> RC_Receiver::netlistData() const {
    return Component::netlistData();
}

QString RC_Receiver::spiceModel() const {
    return "";
}

QStringList RC_Receiver::validate() const {
    QStringList errors = Component::validate();

    int proto = static_cast<int>(protocol());
    if (proto < 0 || proto > 5) {
        errors.append(QString("%1: invalid protocol %2").arg(m_id).arg(proto));
    }

    int ch = channelCount();
    if (ch < 4 || ch > 16) {
        errors.append(QString("%1: channel count %2 out of range (4-16)").arg(m_id).arg(ch));
    }

    int rate = frameRateHz();
    if (rate != 50 && rate != 100 && rate != 200 && rate != 400 && rate != 500) {
        errors.append(QString("%1: frame rate %2 Hz not supported").arg(m_id).arg(rate));
    }

    return errors;
}

void RC_Receiver::drawSymbol(QPainter* painter) {
    painter->save();

    QRectF rect = symbolRect();
    QRectF body = rect.adjusted(5, 5, -5, -5);

    // Body
    painter->setBrush(QColor(230, 240, 255));
    painter->setPen(QPen(Qt::darkBlue, 1));
    painter->drawRoundedRect(body, 4, 4);

    // Antenna symbol
    painter->setPen(QPen(Qt::darkBlue, 2));
    QPointF antStart = body.topRight() + QPointF(2, -2);
    painter->drawLine(antStart, antStart + QPointF(10, -10));
    painter->drawLine(antStart + QPointF(10, -10), antStart + QPointF(15, -5));

    // Label
    painter->setFont(QFont("Monospace", 8));
    painter->setPen(Qt::darkBlue);
    painter->drawText(body, Qt::AlignCenter, "RC RX");

    // Protocol indicator
    QString protoStr;
    switch (protocol()) {
        case Protocol::PWM: protoStr = "PWM"; break;
        case Protocol::PPM: protoStr = "PPM"; break;
        case Protocol::SBUS: protoStr = "SBUS"; break;
        case Protocol::CRSF: protoStr = "CRSF"; break;
        case Protocol::ELRS: protoStr = "ELRS"; break;
        case Protocol::IBUS: protoStr = "IBUS"; break;
    }
    painter->setFont(QFont("Monospace", 6));
    painter->drawText(body.bottomLeft() + QPointF(2, -2), protoStr);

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

QRectF RC_Receiver::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2, SYMBOL_WIDTH, SYMBOL_HEIGHT);
}

REGISTER_COMPONENT(RC_RECEIVER, RC_Receiver)

} // namespace picolab