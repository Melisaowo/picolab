#pragma once

#include "component.h"

namespace picolab {

enum class MCUType {
    RP2040,
    RP2350,
    Generic
};

class MCU : public Component {
public:
    explicit MCU(const QString& id = "", QObject* parent = nullptr);
    ~MCU() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;
    QStringList validate() const override;

    MCUType mcuType() const { return static_cast<MCUType>(parameter("mcu_type").toInt()); }
    void setMcuType(MCUType t) { setParameter("mcu_type", static_cast<int>(t)); }

    QString firmwarePath() const { return parameter("firmware_path").toString(); }
    void setFirmwarePath(const QString& path) { setParameter("firmware_path", path); }

    // Get GPIO pins
    QVector<Pin*> gpioPins();
    Pin* gpioPin(int gpioNum);

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

    void initializePins();

private:
    static const int SYMBOL_WIDTH = 100;
    static const int SYMBOL_HEIGHT = 80;
    static const int NUM_GPIO = 30;
};

} // namespace picolab