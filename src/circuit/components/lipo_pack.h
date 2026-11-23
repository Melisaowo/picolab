#pragma once

#include "component.h"

namespace picolab {

class LiPo_Pack : public Component {
public:
    explicit LiPo_Pack(const QString& id = "", QObject* parent = nullptr);
    ~LiPo_Pack() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;
    QStringList validate() const override;

    int cellCount() const { return parameter("cell_count").toInt(); }
    void setCellCount(int c) { setParameter("cell_count", c); }

    int capacityMah() const { return parameter("capacity_mah").toInt(); }
    void setCapacityMah(int c) { setParameter("capacity_mah", c); }

    double cRating() const { return parameter("c_rating").toDouble(); }
    void setCRating(double c) { setParameter("c_rating", c); }

    double burstCRating() const { return parameter("burst_c_rating").toDouble(); }
    void setBurstCRating(double c) { setParameter("burst_c_rating", c); }

    double nominalVoltageV() const { return parameter("nominal_voltage_v").toDouble(); }
    void setNominalVoltageV(double v) { setParameter("nominal_voltage_v", v); }

    double maxVoltageV() const { return parameter("max_voltage_v").toDouble(); }
    void setMaxVoltageV(double v) { setParameter("max_voltage_v", v); }

    double minVoltageV() const { return parameter("min_voltage_v").toDouble(); }
    void setMinVoltageV(double v) { setParameter("min_voltage_v", v); }

    double internalResistanceMohm() const { return parameter("internal_resistance_mohm").toDouble(); }
    void setInternalResistanceMohm(double r) { setParameter("internal_resistance_mohm", r); }

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

private:
    void initializePins();
    void initializeParameters();

    static const int SYMBOL_WIDTH = 80;
    static const int SYMBOL_HEIGHT = 60;
};

} // namespace picolab