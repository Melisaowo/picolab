#include "imu_mpu6050.h"
#include <QPainter>
#include <QFont>

namespace picolab {

IMU_MPU6050_Component::IMU_MPU6050_Component(const QString& id, QObject* parent)
    : Component(ComponentType::IMU_MPU6050, id, parent) {
    initializePins();
    initializeParameters();
}

void IMU_MPU6050_Component::initializePins() {
    // MPU6050 pins: VCC, GND, SCL, SDA, AD0, INT
    addPin({"VCC", PinDirection::Power, QPointF(-30, -15)});
    addPin({"GND", PinDirection::Ground, QPointF(-30, 15)});
    addPin({"SCL", PinDirection::Input, QPointF(30, -10)});
    addPin({"SDA", PinDirection::Bidirectional, QPointF(30, 0)});
    addPin({"AD0", PinDirection::Input, QPointF(30, 10)});
    addPin({"INT", PinDirection::Output, QPointF(0, 25)});
}

void IMU_MPU6050_Component::initializeParameters() {
    // Model: 0=MPU6050, 1=ICM20602, 2=BMI270
    m_parameters["model"] = Parameter{"Model", 0, "", "IMU model (0=MPU6050, 1=ICM20602, 2=BMI270)"};
    m_parameters["i2c_address"] = Parameter{"I2C Address", 0x68, "", "I2C 7-bit address (0x68 or 0x69)"};
    m_parameters["sample_rate_hz"] = Parameter{"Sample Rate (Hz)", 1000, "Hz", "Internal sample rate"};
    m_parameters["dlpf_config"] = Parameter{"DLPF Config", 0, "", "Digital Low Pass Filter (0-6)"};
    m_parameters["accel_fs"] = Parameter{"Accel FS (±g)", 8, "g", "Accelerometer full scale"};
    m_parameters["gyro_fs"] = Parameter{"Gyro FS (°/s)", 1000, "°/s", "Gyroscope full scale"};
    m_parameters["orientation"] = Parameter{"Orientation", "NED", "", "Mounting frame: NED, ENU, NWU"};

    // Physics model parameters
    m_parameters["noise_density_gyro"] = Parameter{"Gyro Noise Density", 0.003, "°/s/√Hz", "Gyro noise density"};
    m_parameters["noise_density_accel"] = Parameter{"Accel Noise Density", 100.0, "µg/√Hz", "Accel noise density"};
    m_parameters["bias_instability_gyro"] = Parameter{"Gyro Bias Instability", 10.0, "°/hr", "Gyro bias instability"};
    m_parameters["bias_instability_accel"] = Parameter{"Accel Bias Instability", 0.5, "mg", "Accel bias instability"};
}

std::unique_ptr<Component> IMU_MPU6050_Component::clone() const {
    auto copy = std::make_unique<IMU_MPU6050_Component>(m_id);
    copy->setPos(m_pos);
    copy->setRotation(m_rotation);
    copy->m_parameters = m_parameters;
    copy->m_pins = m_pins;
    return copy;
}

QMap<QString, QVariant> IMU_MPU6050_Component::netlistData() const {
    return Component::netlistData();
}

QString IMU_MPU6050_Component::spiceModel() const {
    // IMU is a digital I2C device - no SPICE model
    return "";
}

QStringList IMU_MPU6050_Component::validate() const {
    QStringList errors = Component::validate();

    int addr = i2cAddress();
    if (addr != 0x68 && addr != 0x69) {
        errors.append(QString("%1: invalid I2C address 0x%2 (must be 0x68 or 0x69)")
                     .arg(m_id).arg(addr, 0, 16));
    }

    int rate = sampleRateHz();
    if (rate < 4 || rate > 1000) {
        errors.append(QString("%1: sample rate %2 Hz out of range (4-1000)")
                     .arg(m_id).arg(rate));
    }

    int dlpf = dlpfConfig();
    if (dlpf < 0 || dlpf > 6) {
        errors.append(QString("%1: DLPF config %2 out of range (0-6)")
                     .arg(m_id).arg(dlpf));
    }

    return errors;
}

void IMU_MPU6050_Component::drawSymbol(QPainter* painter) {
    painter->save();

    QRectF rect = symbolRect();
    QRectF body = rect.adjusted(5, 5, -5, -5);

    // Body
    painter->setBrush(QColor(240, 240, 240));
    painter->setPen(QPen(Qt::darkGray, 1));
    painter->drawRoundedRect(body, 4, 4);

    // Label
    painter->setFont(QFont("Monospace", 8));
    painter->setPen(Qt::black);
    painter->drawText(body, Qt::AlignCenter, "MPU6050");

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

QRectF IMU_MPU6050_Component::symbolRect() const {
    return QRectF(-SYMBOL_WIDTH/2, -SYMBOL_HEIGHT/2, SYMBOL_WIDTH, SYMBOL_HEIGHT);
}

REGISTER_COMPONENT(IMU_MPU6050, IMU_MPU6050_Component)

} // namespace picolab