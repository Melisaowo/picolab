#include "inductor.h"
#include <QPainter>
#include <cmath>

namespace picolab {

Inductor::Inductor(const QString& id, QObject* parent)
    : Component(ComponentType::Inductor, id, parent) {
    addPin({"1", PinDirection::Bidirectional, QPointF(-SYMBOL_WIDTH/2, 0)});
    addPin({"2", PinDirection::Bidirectional, QPointF(SYMBOL_WIDTH/2, 0)});

    parameters()["inductance"] = Parameter{"inductance", 1e-3, "H", "Inductance value"};
    parameters()["current_rating"] = Parameter{"current_rating", 1.0, "A", "Current rating"};
    parameters()["resistance"] = Parameter{"resistance", 0.1, "Ω", "DC resistance (DCR)"};
}

std::unique_ptr<Component> Inductor::clone() const {
    auto clone = std::make_unique<Inductor>(m_id);
    clone->setPos(m_pos);
    clone->setRotation(m_rotation);
    for (auto it = m_parameters.constBegin(); it != m_parameters.constEnd(); ++it) {
        clone->setParameter(it.key(), it.value().value);
    }
    return clone;
}

void Inductor::drawSymbol(QPainter* painter) {
    painter->save();
    painter->setPen(QPen(Qt::black, 2));

    const int loops = 4;
    const int loopWidth = SYMBOL_WIDTH / loops;
    const int loopHeight = SYMBOL_HEIGHT;

    QPainterPath path;
    path.moveTo(-SYMBOL_WIDTH/2, 0);

    for (int i = 0; i < loops; ++i) {
        qreal x1 = -SYMBOL_WIDTH/2 + i * loopWidth;
        qreal x2 = x1 + loopWidth/2;
        qreal x3 = x1 + loopWidth;

        // Semi-circle
        path.arcTo(QRectF(x1, -loopHeight/2, loopWidth, loopHeight), 90, 180);
    }

    painter->drawPath(path);

    // Connection lines
    painter->drawLine(-SYMBOL_WIDTH/2 - 5, 0, -SYMBOL_WIDTH/2, 0);
    painter->drawLine(SYMBOL_WIDTH/2, 0, SYMBOL_WIDTH/2 + 5, 0);

    // Value label
    painter->setPen(Qt::black);
    painter->setFont(QFont("Monospace", 8));
    QString valueStr = QString("%1 H").arg(inductance(), 0, 'e', 2);
    painter->drawText(QRectF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT, SYMBOL_WIDTH, SYMBOL_HEIGHT), Qt::AlignCenter, valueStr);

    painter->restore();
}

QRectF Inductor::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2 - 5, -SYMBOL_HEIGHT/2 - 5, SYMBOL_WIDTH + 10, SYMBOL_HEIGHT + 10);
}

QMap<QString, QVariant> Inductor::netlistData() const {
    auto data = Component::netlistData();
    data["inductance"] = inductance();
    data["current_rating"] = currentRating();
    data["resistance"] = parameter("resistance").toDouble();
    return data;
}

QString Inductor::spiceModel() const {
    // L<name> <node1> <node2> <value>
    return QString("L%1 %2 %3 %4").arg(m_id).arg(pin("1")->nodeId).arg(pin("2")->nodeId).arg(inductance());
}

QStringList Inductor::validate() const {
    QStringList errors = Component::validate();
    double l = inductance();
    if (l <= 0) {
        errors.append(QString("%1: inductance must be positive").arg(m_id));
    }
    return errors;
}

REGISTER_COMPONENT(Inductor, Inductor)

} // namespace picolab