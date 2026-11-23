#pragma once

#include "component.h"

namespace picolab {

enum class VoltageSourceType {
    DC,
    AC,
    Pulse,
    Sine,
    PiecewiseLinear
};

class VoltageSource : public Component {
public:
    explicit VoltageSource(const QString& id = "", QObject* parent = nullptr);
    ~VoltageSource() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;
    QStringList validate() const override;

    double dcValue() const { return parameter("dc_value").toDouble(); }
    void setDcValue(double v) { setParameter("dc_value", v); }
    VoltageSourceType sourceType() const { return static_cast<VoltageSourceType>(parameter("type").toInt()); }
    void setSourceType(VoltageSourceType t) { setParameter("type", static_cast<int>(t)); }

    // AC parameters
    double acAmplitude() const { return parameter("ac_amplitude").toDouble(); }
    double acPhase() const { return parameter("ac_phase").toDouble(); }

    // Pulse parameters
    double pulseV1() const { return parameter("pulse_v1").toDouble(); }
    double pulseV2() const { return parameter("pulse_v2").toDouble(); }
    double pulseTd() const { return parameter("pulse_td").toDouble(); }
    double pulseTr() const { return parameter("pulse_tr").toDouble(); }
    double pulseTf() const { return parameter("pulse_tf").toDouble(); }
    double pulsePw() const { return parameter("pulse_pw").toDouble(); }
    double pulsePeriod() const { return parameter("pulse_period").toDouble(); }

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

private:
    static const int SYMBOL_WIDTH = 40;
    static const int SYMBOL_HEIGHT = 60;
};

} // namespace picolab