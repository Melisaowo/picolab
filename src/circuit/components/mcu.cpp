#include "mcu.h"
#include <QPainter>
#include <QFontMetrics>

namespace picolab {

MCU::MCU(const QString& id, QObject* parent)
    : Component(ComponentType::MCU, id, parent) {
    parameters()["mcu_type"] = Parameter{"mcu_type", static_cast<int>(MCUType::RP2040), "", "MCU type"};
    parameters()["firmware_path"] = Parameter{"firmware_path", "", "Path to firmware UF2/ELF"};
    parameters()["vdd_core"] = Parameter{"vdd_core", 1.1, "V", "Core voltage"};
    parameters()["vdd_io"] = Parameter{"vdd_io", 3.3, "V", "I/O voltage"};

    initializePins();
}

void MCU::initializePins() {
    // Power pins
    addPin({"VDD_CORE", PinDirection::Power, QPointF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2 + 10)});
    addPin({"GND", PinDirection::Ground, QPointF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2 + 30)});
    addPin({"VDD_IO", PinDirection::Power, QPointF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2 + 50)});
    addPin({"RUN", PinDirection::Input, QPointF(-SYMBOL_WIDTH/2, SYMBOL_HEIGHT/2 - 10)});

    // GPIO pins - left side (GPIO0-GPIO14)
    for (int i = 0; i <= 14; ++i) {
        qreal y = -SYMBOL_HEIGHT/2 + 10 + i * (SYMBOL_HEIGHT - 20) / 15.0;
        addPin({QString("GPIO%1").arg(i), PinDirection::Bidirectional, QPointF(-SYMBOL_WIDTH/2, y)});
    }

    // GPIO pins - right side (GPIO15-GPIO29)
    for (int i = 15; i <= 29; ++i) {
        qreal y = -SYMBOL_HEIGHT/2 + 10 + (i - 15) * (SYMBOL_HEIGHT - 20) / 15.0;
        addPin({QString("GPIO%1").arg(i), PinDirection::Bidirectional, QPointF(SYMBOL_WIDTH/2, y)});
    }

    // Special pins
    addPin({"USB_DP", PinDirection::Bidirectional, QPointF(SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2 + 10)});
    addPin({"USB_DM", PinDirection::Bidirectional, QPointF(SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2 + 30)});
    addPin({"XTAL_IN", PinDirection::Input, QPointF(SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2 + 50)});
    addPin({"XTAL_OUT", PinDirection::Output, QPointF(SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2 + 70)});
    addPin({"ADC_VREF", PinDirection::Power, QPointF(-SYMBOL_WIDTH/2, SYMBOL_HEIGHT/2 - 30)});
    addPin({"ADC_GND", PinDirection::Ground, QPointF(-SYMBOL_WIDTH/2, SYMBOL_HEIGHT/2 - 50)});
}

std::unique_ptr<Component> MCU::clone() const {
    auto clone = std::make_unique<MCU>(m_id);
    clone->setPos(m_pos);
    clone->setRotation(m_rotation);
    for (auto it = m_parameters.constBegin(); it != m_parameters.constEnd(); ++it) {
        clone->setParameter(it.key(), it.value().value);
    }
    return clone;
}

QVector<Pin*> MCU::gpioPins() {
    QVector<Pin*> gpios;
    for (auto& pin : m_pins) {
        if (pin.name.startsWith("GPIO")) {
            gpios.append(&pin);
        }
    }
    return gpios;
}

Pin* MCU::gpioPin(int gpioNum) {
    return pin(QString("GPIO%1").arg(gpioNum));
}

void MCU::drawSymbol(QPainter* painter) {
    painter->save();
    painter->setPen(QPen(Qt::black, 2));

    // Main body
    QRectF bodyRect(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2, SYMBOL_WIDTH, SYMBOL_HEIGHT);
    painter->setBrush(QColor(240, 240, 240));
    painter->drawRoundedRect(bodyRect, 5, 5);

    // MCU label
    painter->setFont(QFont("Monospace", 10, QFont::Bold));
    QString typeStr;
    switch (mcuType()) {
        case MCUType::RP2040: typeStr = "RP2040"; break;
        case MCUType::RP2350: typeStr = "RP2350"; break;
        default: typeStr = "MCU"; break;
    }
    painter->drawText(bodyRect, Qt::AlignCenter, typeStr);

    // Pin labels
    painter->setFont(QFont("Monospace", 6));
    painter->setPen(Qt::black);

    for (const auto& pin : m_pins) {
        QPointF globalPos = pinGlobalPos(pin);

        // Pin marker
        painter->setBrush(Qt::white);
        painter->drawEllipse(globalPos, 3, 3);

        // Pin name
        QString label = pin.name;
        if (pin.direction == PinDirection::Power) label = "+" + label;
        else if (pin.direction == PinDirection::Ground) label = "⏚" + label;

        QFontMetrics fm(painter->font());
        QRectF textRect = fm.boundingRect(label);

        if (pin.localPos.x() < 0) {
            // Left side - text to the left
            painter->drawText(globalPos - QPointF(textRect.width() + 6, textRect.height()/2), label);
        } else {
            // Right side - text to the right
            painter->drawText(globalPos + QPointF(6, textRect.height()/2), label);
        }
    }

    // Firmware indicator
    if (!firmwarePath().isEmpty()) {
        painter->setPen(QColor(0, 150, 0));
        painter->setFont(QFont("Monospace", 7));
        painter->drawText(bodyRect.bottomLeft() + QPointF(0, -5), "FW: Loaded");
    }

    painter->restore();
}

QRectF MCU::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2 - 5, -SYMBOL_HEIGHT/2 - 5, SYMBOL_WIDTH + 10, SYMBOL_HEIGHT + 10);
}

QMap<QString, QVariant> MCU::netlistData() const {
    auto data = Component::netlistData();
    data["mcu_type"] = static_cast<int>(mcuType());
    data["firmware_path"] = firmwarePath();
    data["vdd_core"] = parameter("vdd_core").toDouble();
    data["vdd_io"] = parameter("vdd_io").toDouble();
    return data;
}

QString MCU::spiceModel() const {
    // MCU is a behavioral model - would need subcircuit definition
    return QString("# MCU %1 - behavioral model not implemented in SPICE").arg(m_id);
}

QStringList MCU::validate() const {
    QStringList errors = Component::validate();
    if (firmwarePath().isEmpty()) {
        errors.append(QString("%1: no firmware loaded").arg(m_id));
    }
    return errors;
}

REGISTER_COMPONENT(MCU, MCU)

} // namespace picolab