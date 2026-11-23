#pragma once

#include "component.h"

namespace picolab {

class IMU_MPU6050_Component : public Component {
public:
    explicit IMU_MPU6050_Component(const QString& id = "", QObject* parent = nullptr);
    ~IMU_MPU6050_Component() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;
    QStringList validate() const override;

    // MPU6050 specific
    enum class Model { MPU6050, ICM20602, BMI270 };
    Model model() const { return static_cast<Model>(parameter("model").toInt()); }
    void setModel(Model m) { setParameter("model", static_cast<int>(m)); }

    int i2cAddress() const { return parameter("i2c_address").toInt(); }
    void setI2cAddress(int addr) { setParameter("i2c_address", addr); }

    int sampleRateHz() const { return parameter("sample_rate_hz").toInt(); }
    void setSampleRateHz(int hz) { setParameter("sample_rate_hz", hz); }

    int dlpfConfig() const { return parameter("dlpf_config").toInt(); }
    void setDlpfConfig(int cfg) { setParameter("dlpf_config", cfg); }

    int accelFS() const { return parameter("accel_fs").toInt(); }
    void setAccelFS(int fs) { setParameter("accel_fs", fs); }

    int gyroFS() const { return parameter("gyro_fs").toInt(); }
    void setGyroFS(int fs) { setParameter("gyro_fs", fs); }

    QString orientation() const { return parameter("orientation").toString(); }
    void setOrientation(const QString& o) { setParameter("orientation", o); }

    // Physics model parameters
    double noiseDensityGyro() const { return parameter("noise_density_gyro").toDouble(); }
    void setNoiseDensityGyro(double v) { setParameter("noise_density_gyro", v); }

    double noiseDensityAccel() const { return parameter("noise_density_accel").toDouble(); }
    void setNoiseDensityAccel(double v) { setParameter("noise_density_accel", v); }

    double biasInstabilityGyro() const { return parameter("bias_instability_gyro").toDouble(); }
    void setBiasInstabilityGyro(double v) { setParameter("bias_instability_gyro", v); }

    double biasInstabilityAccel() const { return parameter("bias_instability_accel").toDouble(); }
    void setBiasInstabilityAccel(double v) { setParameter("bias_instability_accel", v); }

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

private:
    void initializePins();
    void initializeParameters();

    static const int SYMBOL_WIDTH = 60;
    static const int SYMBOL_HEIGHT = 40;
};

} // namespace picolab