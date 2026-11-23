#pragma once

#include <QObject>
#include <QGraphicsItem>
#include <QPointF>
#include <QRectF>
#include <QPainter>
#include <QVariant>
#include <QString>
#include <QMap>
#include <memory>
#include <vector>

namespace picolab {

class Circuit;

// Component types
enum class ComponentType {
    Resistor,
    Capacitor,
    Inductor,
    VoltageSource,
    CurrentSource,
    MCU,
    Ground,
    Diode,
    Transistor,
    // Drone-specific components
    IMU_MPU6050,
    RC_RECEIVER,
    ESC,
    BLDC_MOTOR,
    LIPO_PACK,
    BEC,
    Unknown
};

// Pin direction
enum class PinDirection {
    Input,
    Output,
    Bidirectional,
    Power,
    Ground
};

// Pin definition
struct Pin {
    QString name;
    PinDirection direction = PinDirection::Bidirectional;
    QPointF localPos;       // Position relative to component center
    int nodeId = -1;        // Assigned during netlist extraction
    bool isConnected = false;

    bool operator==(const Pin& other) const {
        return name == other.name &&
               direction == other.direction &&
               localPos == other.localPos &&
               nodeId == other.nodeId &&
               isConnected == other.isConnected;
    }
};

// Component parameter
struct Parameter {
    QString name;
    QVariant value;
    QString unit;
    QString description;
};

// Base component class
class Component : public QObject, public QGraphicsItem {
    Q_OBJECT
    Q_INTERFACES(QGraphicsItem)

public:
    explicit Component(ComponentType type, const QString& id = "", QObject* parent = nullptr);
    virtual ~Component() = default;

    // QGraphicsItem interface
    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget = nullptr) override;

    // Component identification
    ComponentType componentType() const { return m_type; }
    // For QGraphicsItem compatibility
    int type() const override { return QGraphicsItem::UserType + static_cast<int>(m_type); }
    QString id() const { return m_id; }
    void setId(const QString& id) { m_id = id; }
    QString displayName() const;

    // Position and rotation
    QPointF pos() const { return m_pos; }
    void setPos(const QPointF& pos) { m_pos = pos; update(); }
    qreal rotation() const { return m_rotation; }
    void setRotation(qreal angle) { m_rotation = angle; update(); }

    // Pins
    const QVector<Pin>& pins() const { return m_pins; }
    QVector<Pin>& pins() { return m_pins; }
    void addPin(const Pin& pin);
    Pin* pin(int index);
    const Pin* pin(int index) const;
    Pin* pin(const QString& name);
    const Pin* pin(const QString& name) const;
    int pinCount() const { return m_pins.size(); }

    // Parameters
    const QMap<QString, Parameter>& parameters() const { return m_parameters; }
    QMap<QString, Parameter>& parameters() { return m_parameters; }
    void setParameter(const QString& name, const QVariant& value);
    QVariant parameter(const QString& name) const;

    // Netlist support
    virtual QString spiceModel() const { return ""; }  // For SPICE simulation
    virtual QMap<QString, QVariant> netlistData() const;  // Component-specific data for netlist

    // Validation
    virtual QStringList validate() const;  // Returns list of errors/warnings

    // Cloning
    virtual std::unique_ptr<Component> clone() const = 0;

    // Serialization
    virtual void serialize(QDataStream& stream) const;
    static std::unique_ptr<Component> deserialize(Circuit* circuit, QDataStream& stream);

    // Selection
    bool isSelected() const { return m_selected; }
    void setSelected(bool selected) { m_selected = selected; update(); }

    // Circuit reference
    Circuit* circuit() const { return m_circuit; }
    void setCircuit(Circuit* circuit) { m_circuit = circuit; }

signals:
    void changed();
    void parameterChanged(const QString& name, const QVariant& value);
    void positionChanged(const QPointF& pos);

protected:
    virtual void drawSymbol(QPainter* painter) = 0;
    virtual QRectF symbolRect() const = 0;

    QPointF mapFromScene(const QPointF& scenePos) const;
    QPointF mapToScene(const QPointF& localPos) const;

public:
    QPointF pinGlobalPos(const Pin& pin) const;
    QPointF pinGlobalPos(int pinIndex) const;

    ComponentType m_type;
    QString m_id;
    QPointF m_pos;
    qreal m_rotation = 0;
    QVector<Pin> m_pins;
    QMap<QString, Parameter> m_parameters;
    Circuit* m_circuit = nullptr;
    bool m_selected = false;
};

// Component factory
class ComponentFactory {
public:
    using CreatorFunc = std::function<std::unique_ptr<Component>()>;

    static ComponentFactory& instance();

    void registerComponent(ComponentType type, CreatorFunc creator);
    std::unique_ptr<Component> create(ComponentType type) const;
    std::unique_ptr<Component> create(ComponentType type, Circuit* circuit) const;
    std::unique_ptr<Component> createFromStream(Circuit* circuit, QDataStream& stream) const;
    QStringList availableTypes() const;

private:
    ComponentFactory() = default;
    QMap<ComponentType, CreatorFunc> m_creators;
};

// Registration macro
#define REGISTER_COMPONENT(Type, Class) \
    namespace { \
        struct Class##_Registrar { \
            Class##_Registrar() { \
                picolab::ComponentFactory::instance().registerComponent( \
                    ComponentType::Type, \
                    []() { return std::make_unique<Class>(); } \
                ); \
            } \
        }; \
        static Class##_Registrar g_##Class##_registrar; \
    }

// Explicit component registration (for static library usage)
void registerAllComponents();

} // namespace picolab

// Helper function
namespace picolab {
QString componentTypeToString(ComponentType type);
}

Q_DECLARE_METATYPE(picolab::Component*)
Q_DECLARE_METATYPE(picolab::ComponentType)