#include "ground.h"
#include <QPainter>

namespace picolab {

Ground::Ground(const QString& id, QObject* parent)
    : Component(ComponentType::Ground, id, parent) {
    addPin({"gnd", PinDirection::Ground, QPointF(0, SYMBOL_HEIGHT/2)});

    // Ground has no parameters - it's always 0V reference
}

std::unique_ptr<Component> Ground::clone() const {
    auto clone = std::make_unique<Ground>(m_id);
    clone->setPos(m_pos);
    clone->setRotation(m_rotation);
    return clone;
}

void Ground::drawSymbol(QPainter* painter) {
    painter->save();
    painter->setPen(QPen(Qt::black, 2));

    // Ground symbol - triangle with horizontal lines
    QPainterPath path;
    path.moveTo(0, -SYMBOL_HEIGHT/2);
    path.lineTo(-SYMBOL_WIDTH/2, SYMBOL_HEIGHT/2);
    path.lineTo(SYMBOL_WIDTH/2, SYMBOL_HEIGHT/2);
    path.closeSubpath();
    painter->drawPath(path);

    // Horizontal lines
    int lineY = SYMBOL_HEIGHT/4;
    int lineWidth = SYMBOL_WIDTH/2;
    for (int i = 0; i < 3; ++i) {
        painter->drawLine(-lineWidth, lineY + i * 4, lineWidth, lineY + i * 4);
        lineWidth = static_cast<int>(lineWidth * 0.7);
    }

    // Connection line
    painter->drawLine(0, -SYMBOL_HEIGHT/2, 0, -SYMBOL_HEIGHT/2 - 5);

    painter->restore();
}

QRectF Ground::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2 - 5, -SYMBOL_HEIGHT/2 - 10, SYMBOL_WIDTH + 10, SYMBOL_HEIGHT + 15);
}

QMap<QString, QVariant> Ground::netlistData() const {
    return Component::netlistData();
}

QString Ground::spiceModel() const {
    // Ground is node 0 in SPICE
    return QString("# Ground %1 connected to node 0").arg(m_id);
}

REGISTER_COMPONENT(Ground, Ground)

} // namespace picolab