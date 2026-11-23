#include "lipo_pack.h"
#include <QPainter>
#include <QFont>

namespace picolab {

LiPo_Pack::LiPo_Pack(const QString& id, QObject* parent)
    : Component(ComponentType::LIPO_PACK, id, parent) {
    initializePins();
    initializeParameters();
}

void LiPo_Pack::initializePins() {
    // Main power pins
    addPin({"POS", PinDirection::Power, QPointF(-40, -10)});
    addPin({"NEG", PinDirection::Ground, QPointF(-40, 10)});

    // Balance connector pins (for 6S max)
    for (int i = 1; i <= 6; ++i) {
        double y = -25 + (i - 1) * 10;
        addPin({QString("BAL%1").arg(i), PinDirection::Power, QPointF(40, y)});
    }
}

void LiPo_Pack::initializeParameters() {
    m_parameters["cell_count"] = Parameter{"Cell Count", 4, "", "Series cells (1-6)"};
    m_parameters["capacity_mah"] = Parameter{"Capacity", 1500, "mAh", "Battery capacity"};
    m_parameters["c_rating"] = Parameter{"C Rating", 75.0, "", "Continuous discharge C-rating"};
    m_parameters["burst_c_rating"] = Parameter{"Burst C Rating", 150.0, "", "Burst discharge C-rating"};
    m_parameters["nominal_voltage_v"] = Parameter{"Nominal V/Cell", 3.7, "V", "Nominal cell voltage"};
    m_parameters["max_voltage_v"] = Parameter{"Max V/Cell", 4.2, "V", "Max cell voltage"};
    m_parameters["min_voltage_v"] = Parameter{"Min V/Cell", 3.0, "V", "Min cell voltage"};
    m_parameters["internal_resistance_mohm"] = Parameter{"IR/Cell", 5.0, "mΩ", "Internal resistance per cell"};
}

std::unique_ptr<Component> LiPo_Pack::clone() const {
    auto copy = std::make_unique<LiPo_Pack>(m_id);
    copy->setPos(m_pos);
    copy->setRotation(m_rotation);
    copy->m_parameters = m_parameters;
    copy->m_pins = m_pins;
    return copy;
}

QMap<QString, QVariant> LiPo_Pack::netlistData() const {
    return Component::netlistData();
}

QString LiPo_Pack::spiceModel() const {
    // Battery as voltage source with series resistance
    double v = cellCount() * nominalVoltageV();
    double r = cellCount() * internalResistanceMohm() / 1000.0;
    return QString("Vbat %1 %2 DC %3\nRbat %1 %4 %5")
        .arg("POS").arg("NEG").arg(v).arg("POS_int").arg(r);
}

QStringList LiPo_Pack::validate() const {
    QStringList errors = Component::validate();

    if (cellCount() < 1 || cellCount() > 6) {
        errors.append(QString("%1: cell count %2 out of range (1-6)").arg(m_id).arg(cellCount()));
    }
    if (capacityMah() < 100 || capacityMah() > 10000) {
        errors.append(QString("%1: capacity %2 out of range (100-10000)").arg(m_id).arg(capacityMah()));
    }
    if (cRating() < 10 || cRating() > 200) {
        errors.append(QString("%1: C rating %2 out of range (10-200)").arg(m_id).arg(cRating()));
    }
    if (maxVoltageV() <= minVoltageV()) {
        errors.append(QString("%1: max voltage must be > min voltage").arg(m_id));
    }

    return errors;
}

void LiPo_Pack::drawSymbol(QPainter* painter) {
    painter->save();

    QRectF rect = symbolRect();

    // Battery symbol - multiple cells
    painter->setPen(QPen(Qt::darkGreen, 2));
    painter->setBrush(Qt::white);

    int cells = cellCount();
    double cellWidth = 12;
    double cellHeight = 30;
    double startX = -(cells * cellWidth) / 2;
    double centerY = 0;

    for (int i = 0; i < cells; ++i) {
        double x = startX + i * cellWidth;
        QRectF cellRect(x, centerY - cellHeight/2, cellWidth, cellHeight);

        // Cell body
        painter->drawRect(cellRect);

        // Terminals
        painter->drawLine(cellRect.topLeft() + QPointF(2, -5), cellRect.topLeft() + QPointF(2, -10));
        painter->drawLine(cellRect.topRight() + QPointF(-2, -5), cellRect.topRight() + QPointF(-2, -10));
        painter->drawLine(cellRect.bottomLeft() + QPointF(2, 5), cellRect.bottomLeft() + QPointF(2, 10));
        painter->drawLine(cellRect.bottomRight() + QPointF(-2, 5), cellRect.bottomRight() + QPointF(-2, 10));

        // + and - labels
        painter->setFont(QFont("Monospace", 6));
        painter->drawText(cellRect.topLeft() + QPointF(4, -12), "+");
        painter->drawText(cellRect.bottomLeft() + QPointF(4, 16), "-");
    }

    // Label
    painter->setFont(QFont("Monospace", 8));
    painter->setPen(Qt::darkGreen);
    painter->drawText(QRectF(startX, centerY + cellHeight/2 + 2, cells * cellWidth, 15),
                     Qt::AlignCenter, QString("%1S %2mAh").arg(cells).arg(capacityMah()));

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

QRectF LiPo_Pack::symbolRect() const {
    int cells = cellCount();
    double cellWidth = 12;
    double cellHeight = 30;
    double w = cells * cellWidth + 20;
    double h = cellHeight + 30;
    return QRectF(-w/2, -h/2, w, h);
}

REGISTER_COMPONENT(LIPO_PACK, LiPo_Pack)

} // namespace picolab