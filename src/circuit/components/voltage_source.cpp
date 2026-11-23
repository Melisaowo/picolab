#include "voltage_source.h"
#include <QPainter>
#include <cmath>

namespace picolab {

VoltageSource::VoltageSource(const QString& id, QObject* parent)
    : Component(ComponentType::VoltageSource, id, parent) {
    addPin({"+", PinDirection::Output, QPointF(0, -SYMBOL_HEIGHT/2)});
    addPin({"-", PinDirection::Input, QPointF(0, SYMBOL_HEIGHT/2)});

    parameters()["type"] = Parameter{"type", static_cast<int>(VoltageSourceType::DC), "", "Source type"};
    parameters()["dc_value"] = Parameter{"dc_value", 5.0, "V", "DC voltage value"};

    // AC parameters
    parameters()["ac_amplitude"] = Parameter{"ac_amplitude", 1.0, "V", "AC amplitude"};
    parameters()["ac_phase"] = Parameter{"ac_phase", 0.0, "deg", "AC phase"};

    // Pulse parameters
    parameters()["pulse_v1"] = Parameter{"pulse_v1", 0.0, "V", "Initial voltage"};
    parameters()["pulse_v2"] = Parameter{"pulse_v2", 5.0, "V", "Pulsed voltage"};
    parameters()["pulse_td"] = Parameter{"pulse_td", 0.0, "s", "Delay time"};
    parameters()["pulse_tr"] = Parameter{"pulse_tr", 1e-9, "s", "Rise time"};
    parameters()["pulse_tf"] = Parameter{"pulse_tf", 1e-9, "s", "Fall time"};
    parameters()["pulse_pw"] = Parameter{"pulse_pw", 1e-6, "s", "Pulse width"};
    parameters()["pulse_period"] = Parameter{"pulse_period", 2e-6, "s", "Period"};
}

std::unique_ptr<Component> VoltageSource::clone() const {
    auto clone = std::make_unique<VoltageSource>(m_id);
    clone->setPos(m_pos);
    clone->setRotation(m_rotation);
    for (auto it = m_parameters.constBegin(); it != m_parameters.constEnd(); ++it) {
        clone->setParameter(it.key(), it.value().value);
    }
    return clone;
}

void VoltageSource::drawSymbol(QPainter* painter) {
    painter->save();
    painter->setPen(QPen(Qt::black, 2));

    // Circle
    int radius = SYMBOL_HEIGHT / 4;
    painter->drawEllipse(QPointF(0, 0), radius, radius);

    // Plus and minus signs
    painter->setFont(QFont("Monospace", 10, QFont::Bold));
    painter->drawText(QRectF(-radius, -radius*2, radius*2, radius*2), Qt::AlignCenter, "+");
    painter->drawText(QRectF(-radius, radius, radius*2, radius*2), Qt::AlignCenter, "−");

    // Connection lines
    painter->drawLine(0, -radius, 0, -SYMBOL_HEIGHT/2);
    painter->drawLine(0, radius, 0, SYMBOL_HEIGHT/2);

    // Value label
    painter->setPen(Qt::black);
    painter->setFont(QFont("Monospace", 8));
    QString valueStr = QString("%1 V").arg(dcValue(), 0, 'f', 1);
    painter->drawText(QRectF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2 - 20, SYMBOL_WIDTH, 20), Qt::AlignCenter, valueStr);

    // Type indicator
    QString typeStr;
    switch (sourceType()) {
        case VoltageSourceType::DC: typeStr = "DC"; break;
        case VoltageSourceType::AC: typeStr = "AC"; break;
        case VoltageSourceType::Pulse: typeStr = "PULSE"; break;
        case VoltageSourceType::Sine: typeStr = "SINE"; break;
        case VoltageSourceType::PiecewiseLinear: typeStr = "PWL"; break;
    }
    painter->drawText(QRectF(-SYMBOL_WIDTH/2, SYMBOL_HEIGHT/2, SYMBOL_WIDTH, 20), Qt::AlignCenter, typeStr);

    painter->restore();
}

QRectF VoltageSource::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2 - 5, -SYMBOL_HEIGHT/2 - 5, SYMBOL_WIDTH + 10, SYMBOL_HEIGHT + 10);
}

QMap<QString, QVariant> VoltageSource::netlistData() const {
    auto data = Component::netlistData();
    data["type"] = static_cast<int>(sourceType());
    data["dc_value"] = dcValue();
    data["ac_amplitude"] = acAmplitude();
    data["ac_phase"] = acPhase();
    data["pulse_v1"] = pulseV1();
    data["pulse_v2"] = pulseV2();
    data["pulse_td"] = pulseTd();
    data["pulse_tr"] = pulseTr();
    data["pulse_tf"] = pulseTf();
    data["pulse_pw"] = pulsePw();
    data["pulse_period"] = pulsePeriod();
    return data;
}

QString VoltageSource::spiceModel() const {
    QString type;
    QStringList params;

    switch (sourceType()) {
        case VoltageSourceType::DC:
            type = "DC";
            params << QString::number(dcValue());
            break;
        case VoltageSourceType::AC:
            type = "AC";
            params << QString::number(acAmplitude()) << QString::number(acPhase());
            break;
        case VoltageSourceType::Pulse:
            type = "PULSE";
            params << QString::number(pulseV1()) << QString::number(pulseV2())
                   << QString::number(pulseTd()) << QString::number(pulseTr())
                   << QString::number(pulseTf()) << QString::number(pulsePw())
                   << QString::number(pulsePeriod());
            break;
        case VoltageSourceType::Sine:
            type = "SIN";
            params << QString::number(dcValue()) << QString::number(acAmplitude())
                   << "0" << "0" << "0" << QString::number(acPhase());
            break;
        case VoltageSourceType::PiecewiseLinear:
            type = "PWL";
            // Would need additional parameters for PWL points
            break;
    }

    // V<name> <node+> <node-> <type> <params...>
    QString paramsStr = params.join(" ");
    return QString("V%1 %2 %3 %4 %5").arg(m_id).arg(pin("+")->nodeId).arg(pin("-")->nodeId).arg(type).arg(paramsStr);
}

QStringList VoltageSource::validate() const {
    QStringList errors = Component::validate();
    return errors;
}

REGISTER_COMPONENT(VoltageSource, VoltageSource)

} // namespace picolab