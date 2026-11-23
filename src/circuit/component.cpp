#include "component.h"
#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include <QGraphicsSceneMouseEvent>
#include <QMenu>
#include <QAction>
#include <cmath>

namespace picolab {

Component::Component(ComponentType type, const QString& id, QObject* parent)
    : QObject(parent), m_type(type), m_id(id) {
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setFlag(QGraphicsItem::ItemIsMovable, true);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges, true);
    setCacheMode(QGraphicsItem::DeviceCoordinateCache);
    setZValue(1);  // Above wires
}

QRectF Component::boundingRect() const {
    QRectF rect = symbolRect();
    // Add padding for selection highlight and pin labels
    return rect.adjusted(-10, -10, 10, 10);
}

void Component::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget*) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);

    // Draw selection highlight
    if (m_selected || (option->state & QStyle::State_Selected)) {
        painter->setPen(QPen(QColor(0, 120, 215), 2, Qt::DashLine));
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(symbolRect().adjusted(-5, -5, 5, 5));
    }

    // Draw component symbol
    drawSymbol(painter);

    // Draw pins
    painter->setPen(QPen(Qt::black, 1));
    painter->setBrush(Qt::white);
    for (const auto& pin : m_pins) {
        QPointF globalPos = pinGlobalPos(pin);
        painter->drawEllipse(globalPos, 4, 4);
        // Pin label
        painter->drawText(globalPos + QPointF(6, 4), pin.name);
    }

    // Draw component ID
    if (!m_id.isEmpty()) {
        painter->setPen(Qt::darkGray);
        painter->drawText(symbolRect().bottomLeft() + QPointF(0, 15), m_id);
    }

    painter->restore();
}

void Component::addPin(const Pin& pin) {
    m_pins.append(pin);
}

Pin* Component::pin(int index) {
    if (index >= 0 && index < m_pins.size()) {
        return &m_pins[index];
    }
    return nullptr;
}

const Pin* Component::pin(int index) const {
    if (index >= 0 && index < m_pins.size()) {
        return &m_pins[index];
    }
    return nullptr;
}

Pin* Component::pin(const QString& name) {
    for (auto& pin : m_pins) {
        if (pin.name == name) return &pin;
    }
    return nullptr;
}

const Pin* Component::pin(const QString& name) const {
    for (const auto& pin : m_pins) {
        if (pin.name == name) return &pin;
    }
    return nullptr;
}

void Component::setParameter(const QString& name, const QVariant& value) {
    if (m_parameters.contains(name)) {
        m_parameters[name].value = value;
        emit parameterChanged(name, value);
        emit changed();
    }
}

QVariant Component::parameter(const QString& name) const {
    if (m_parameters.contains(name)) {
        return m_parameters[name].value;
    }
    return QVariant();
}

QString Component::displayName() const {
    switch (m_type) {
        case ComponentType::Resistor: return "Resistor";
        case ComponentType::Capacitor: return "Capacitor";
        case ComponentType::Inductor: return "Inductor";
        case ComponentType::VoltageSource: return "Voltage Source";
        case ComponentType::CurrentSource: return "Current Source";
        case ComponentType::MCU: return "MCU";
        case ComponentType::Ground: return "Ground";
        case ComponentType::Diode: return "Diode";
        case ComponentType::Transistor: return "Transistor";
        case ComponentType::IMU_MPU6050: return "IMU (MPU6050)";
        case ComponentType::RC_RECEIVER: return "RC Receiver";
        case ComponentType::ESC: return "ESC";
        case ComponentType::BLDC_MOTOR: return "BLDC Motor";
        case ComponentType::LIPO_PACK: return "LiPo Pack";
        case ComponentType::BEC: return "BEC";
        default: return "Unknown";
    }
}

QMap<QString, QVariant> Component::netlistData() const {
    QMap<QString, QVariant> data;
    data["type"] = static_cast<int>(m_type);
    data["id"] = m_id;
    data["pos_x"] = m_pos.x();
    data["pos_y"] = m_pos.y();
    data["rotation"] = m_rotation;

    // Pin connections
    QVariantList pinData;
    for (const auto& pin : m_pins) {
        QVariantMap pinMap;
        pinMap["name"] = pin.name;
        pinMap["nodeId"] = pin.nodeId;
        pinData.append(pinMap);
    }
    data["pins"] = pinData;

    // Parameters
    QVariantMap paramMap;
    for (auto it = m_parameters.constBegin(); it != m_parameters.constEnd(); ++it) {
        paramMap[it.key()] = it.value().value;
    }
    data["parameters"] = paramMap;

    return data;
}

QStringList Component::validate() const {
    QStringList errors;
    for (const auto& param : m_parameters) {
        if (param.value.isNull() || param.value.toString().isEmpty()) {
            errors.append(QString("%1: parameter '%2' is not set").arg(m_id).arg(param.name));
        }
    }
    return errors;
}

QPointF Component::pinGlobalPos(const Pin& pin) const {
    // Rotate pin position
    qreal rad = qDegreesToRadians(m_rotation);
    qreal cos_a = std::cos(rad);
    qreal sin_a = std::sin(rad);

    qreal x = pin.localPos.x() * cos_a - pin.localPos.y() * sin_a;
    qreal y = pin.localPos.x() * sin_a + pin.localPos.y() * cos_a;

    return m_pos + QPointF(x, y);
}

QPointF Component::pinGlobalPos(int pinIndex) const {
    if (pinIndex >= 0 && pinIndex < m_pins.size()) {
        return pinGlobalPos(m_pins[pinIndex]);
    }
    return m_pos;
}

QPointF Component::mapFromScene(const QPointF& scenePos) const {
    return scenePos - m_pos;
}

QPointF Component::mapToScene(const QPointF& localPos) const {
    return m_pos + localPos;
}

// ComponentFactory implementation
ComponentFactory& ComponentFactory::instance() {
    static ComponentFactory factory;
    return factory;
}

void ComponentFactory::registerComponent(ComponentType type, CreatorFunc creator) {
    m_creators[type] = creator;
}

std::unique_ptr<Component> ComponentFactory::create(ComponentType type) const {
    auto it = m_creators.find(type);
    if (it != m_creators.end()) {
        return it.value()();
    }
    return nullptr;
}

std::unique_ptr<Component> ComponentFactory::create(ComponentType type, Circuit* circuit) const {
    std::unique_ptr<Component> comp = create(type);
    if (comp) {
        comp->setCircuit(circuit);
    }
    return comp;
}

std::unique_ptr<Component> ComponentFactory::createFromStream(Circuit* circuit, QDataStream& stream) const {
    int typeInt;
    stream >> typeInt;
    ComponentType type = static_cast<ComponentType>(typeInt);

    std::unique_ptr<Component> comp = create(type);
    if (!comp) {
        // Skip remaining data for unknown type
        QString id; QPointF pos; qreal rot;
        stream >> id >> pos >> rot;
        quint32 pinCount; stream >> pinCount;
        for (quint32 i = 0; i < pinCount; ++i) {
            QString name; int dir; QPointF lpos; int nid; bool conn;
            stream >> name >> dir >> lpos >> nid >> conn;
        }
        quint32 paramCount; stream >> paramCount;
        for (quint32 i = 0; i < paramCount; ++i) {
            QString kname, pname, unit, desc; QVariant val;
            stream >> kname >> pname >> val >> unit >> desc;
        }
        return nullptr;
    }

    comp->setCircuit(circuit);

    QString id;
    stream >> id;
    comp->setId(id);

    QPointF pos; qreal rot;
    stream >> pos >> rot;
    comp->setPos(pos);
    comp->setRotation(rot);

    // Pins
    quint32 pinCount;
    stream >> pinCount;
    comp->pins().clear();
    for (quint32 i = 0; i < pinCount; ++i) {
        Pin pin;
        int dir;
        stream >> pin.name >> dir >> pin.localPos >> pin.nodeId >> pin.isConnected;
        pin.direction = static_cast<PinDirection>(dir);
        comp->addPin(pin);
    }

    // Parameters
    quint32 paramCount;
    stream >> paramCount;
    for (quint32 i = 0; i < paramCount; ++i) {
        QString key, name, unit, desc;
        QVariant value;
        stream >> key >> name >> value >> unit >> desc;
        Parameter param;
        param.name = name;
        param.value = value;
        param.unit = unit;
        param.description = desc;
        comp->parameters()[key] = param;
    }

    return comp;
}

QStringList ComponentFactory::availableTypes() const {
    QStringList types;
    for (auto it = m_creators.constBegin(); it != m_creators.constEnd(); ++it) {
        // Convert enum to string
        switch (it.key()) {
            case ComponentType::Resistor: types << "Resistor"; break;
            case ComponentType::Capacitor: types << "Capacitor"; break;
            case ComponentType::Inductor: types << "Inductor"; break;
            case ComponentType::VoltageSource: types << "VoltageSource"; break;
            case ComponentType::CurrentSource: types << "CurrentSource"; break;
            case ComponentType::MCU: types << "MCU"; break;
            case ComponentType::Ground: types << "Ground"; break;
            case ComponentType::Diode: types << "Diode"; break;
            case ComponentType::Transistor: types << "Transistor"; break;
            case ComponentType::IMU_MPU6050: types << "IMU_MPU6050"; break;
            case ComponentType::RC_RECEIVER: types << "RC_RECEIVER"; break;
            case ComponentType::ESC: types << "ESC"; break;
            case ComponentType::BLDC_MOTOR: types << "BLDC_MOTOR"; break;
            case ComponentType::LIPO_PACK: types << "LIPO_PACK"; break;
            case ComponentType::BEC: types << "BEC"; break;
            default: break;
        }
    }
    return types;
}

// Serialization
void Component::serialize(QDataStream& stream) const {
    stream << static_cast<int>(m_type);
    stream << m_id;
    stream << m_pos;
    stream << m_rotation;

    // Pins
    stream << static_cast<quint32>(m_pins.size());
    for (const auto& pin : m_pins) {
        stream << pin.name;
        stream << static_cast<int>(pin.direction);
        stream << pin.localPos;
        stream << pin.nodeId;
        stream << pin.isConnected;
    }

    // Parameters
    stream << static_cast<quint32>(m_parameters.size());
    for (auto it = m_parameters.constBegin(); it != m_parameters.constEnd(); ++it) {
        stream << it.key();
        stream << it.value().name;
        stream << it.value().value;
        stream << it.value().unit;
        stream << it.value().description;
    }
}

std::unique_ptr<Component> Component::deserialize(Circuit* circuit, QDataStream& stream) {
    int typeInt;
    stream >> typeInt;
    ComponentType type = static_cast<ComponentType>(typeInt);

    QString id;
    stream >> id;

    // Create component using factory
    std::unique_ptr<Component> comp = ComponentFactory::instance().create(type);
    if (!comp) {
        // Skip remaining data for unknown type
        QPointF pos; qreal rot;
        stream >> pos >> rot;
        quint32 pinCount; stream >> pinCount;
        for (quint32 i = 0; i < pinCount; ++i) {
            QString name; int dir; QPointF lpos; int nid; bool conn;
            stream >> name >> dir >> lpos >> nid >> conn;
        }
        quint32 paramCount; stream >> paramCount;
        for (quint32 i = 0; i < paramCount; ++i) {
            QString kname, pname, unit, desc; QVariant val;
            stream >> kname >> pname >> val >> unit >> desc;
        }
        return nullptr;
    }

    comp->setId(id);
    comp->setCircuit(circuit);

    QPointF pos; qreal rot;
    stream >> pos >> rot;
    comp->setPos(pos);
    comp->setRotation(rot);

    // Pins
    quint32 pinCount;
    stream >> pinCount;
    comp->pins().clear();
    for (quint32 i = 0; i < pinCount; ++i) {
        Pin pin;
        int dir;
        stream >> pin.name >> dir >> pin.localPos >> pin.nodeId >> pin.isConnected;
        pin.direction = static_cast<PinDirection>(dir);
        comp->addPin(pin);
    }

    // Parameters
    quint32 paramCount;
    stream >> paramCount;
    for (quint32 i = 0; i < paramCount; ++i) {
        QString key, name, unit, desc;
        QVariant value;
        stream >> key >> name >> value >> unit >> desc;
        Parameter param;
        param.name = name;
        param.value = value;
        param.unit = unit;
        param.description = desc;
        comp->parameters()[key] = param;
    }

    return comp;
}

// Explicit component registration - call this to ensure all components are registered
// This is needed when using the circuit library as a static library
void registerAllComponents() {
    // Force registration by creating dummy instances of each component type.
    // This ensures the REGISTER_COMPONENT static initializers run even when
    // the circuit library is used as a static library.
    // Note: We create and immediately destroy instances to trigger registration.

    // Core components
    ComponentFactory::instance().create(ComponentType::Resistor);
    ComponentFactory::instance().create(ComponentType::Capacitor);
    ComponentFactory::instance().create(ComponentType::Inductor);
    ComponentFactory::instance().create(ComponentType::VoltageSource);
    ComponentFactory::instance().create(ComponentType::CurrentSource);
    ComponentFactory::instance().create(ComponentType::MCU);
    ComponentFactory::instance().create(ComponentType::Ground);
    ComponentFactory::instance().create(ComponentType::Diode);
    ComponentFactory::instance().create(ComponentType::Transistor);

    // Drone-specific components
    ComponentFactory::instance().create(ComponentType::IMU_MPU6050);
    ComponentFactory::instance().create(ComponentType::RC_RECEIVER);
    ComponentFactory::instance().create(ComponentType::ESC);
    ComponentFactory::instance().create(ComponentType::BLDC_MOTOR);
    ComponentFactory::instance().create(ComponentType::LIPO_PACK);
    ComponentFactory::instance().create(ComponentType::BEC);
}

QString componentTypeToString(ComponentType type) {
    switch (type) {
        case ComponentType::Resistor: return "Resistor";
        case ComponentType::Capacitor: return "Capacitor";
        case ComponentType::Inductor: return "Inductor";
        case ComponentType::VoltageSource: return "Voltage Source";
        case ComponentType::CurrentSource: return "Current Source";
        case ComponentType::MCU: return "MCU";
        case ComponentType::Ground: return "Ground";
        case ComponentType::Diode: return "Diode";
        case ComponentType::Transistor: return "Transistor";
        case ComponentType::IMU_MPU6050: return "IMU (MPU6050)";
        case ComponentType::RC_RECEIVER: return "RC Receiver";
        case ComponentType::ESC: return "ESC";
        case ComponentType::BLDC_MOTOR: return "BLDC Motor";
        case ComponentType::LIPO_PACK: return "LiPo Pack";
        case ComponentType::BEC: return "BEC";
        default: return "Unknown";
    }
}

} // namespace picolab