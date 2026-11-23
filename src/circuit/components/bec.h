#pragma once

#include "component.h"

namespace picolab {

class BEC : public Component {
public:
    explicit BEC(const QString& id = "", QObject* parent = nullptr);
    ~BEC() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;
    QStringList validate() const override;

    enum class Type { LINEAR, SWITCHING };
    Type becType() const { return static_cast<Type>(parameter("bec_type").toInt()); }
    void setBecType(Type t) { setParameter("bec_type", static_cast<int>(t)); }

    double outputVoltageV() const { return parameter("output_voltage_v").toDouble(); }
    void setOutputVoltageV(double v) { setParameter("output_voltage_v", v); }

    double maxCurrentA() const { return parameter("max_current_a").toDouble(); }
    void setMaxCurrentA(double a) { setParameter("max_current_a", a); }

    double efficiency() const { return parameter("efficiency").toDouble(); }
    void setEfficiency(double e) { setParameter("efficiency", e); }

    double inputVoltageMin() const { return parameter("input_voltage_min").toDouble(); }
    void setInputVoltageMin(double v) { setParameter("input_voltage_min", v); }

    double inputVoltageMax() const { return parameter("input_voltage_max").toDouble(); }
    void setInputVoltageMax(double v) { setParameter("input_voltage_max", v); }

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

private:
    void initializePins();
    void initializeParameters();

    static const int SYMBOL_WIDTH = 70;
    static const int SYMBOL_HEIGHT = 50;
};

} // namespace picolab