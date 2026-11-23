#pragma once

#include "component.h"

namespace picolab {

class BLDCMotor : public Component {
public:
    explicit BLDCMotor(const QString& id = "", QObject* parent = nullptr);
    ~BLDCMotor() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;
    QStringList validate() const override;

    int kvRating() const { return parameter("kv_rating").toInt(); }
    void setKvRating(int kv) { setParameter("kv_rating", kv); }

    double maxPowerW() const { return parameter("max_power_w").toDouble(); }
    void setMaxPowerW(double w) { setParameter("max_power_w", w); }

    double maxCurrentA() const { return parameter("max_current_a").toDouble(); }
    void setMaxCurrentA(double a) { setParameter("max_current_a", a); }

    int polePairs() const { return parameter("pole_pairs").toInt(); }
    void setPolePairs(int p) { setParameter("pole_pairs", p); }

    double rPhaseOhm() const { return parameter("r_phase_ohm").toDouble(); }
    void setRPhaseOhm(double r) { setParameter("r_phase_ohm", r); }

    double lPhaseUh() const { return parameter("l_phase_uh").toDouble(); }
    void setLPhaseUh(double l) { setParameter("l_phase_uh", l); }

    double lambdaFlux() const { return parameter("lambda_flux").toDouble(); }
    void setLambdaFlux(double l) { setParameter("lambda_flux", l); }

    double inertiaKgm2() const { return parameter("inertia_kgm2").toDouble(); }
    void setInertiaKgm2(double i) { setParameter("inertia_kgm2", i); }

    double massKg() const { return parameter("mass_kg").toDouble(); }
    void setMassKg(double m) { setParameter("mass_kg", m); }

    double propDiameterInch() const { return parameter("prop_diameter_inch").toDouble(); }
    void setPropDiameterInch(double d) { setParameter("prop_diameter_inch", d); }

    double propPitchInch() const { return parameter("prop_pitch_inch").toDouble(); }
    void setPropPitchInch(double p) { setParameter("prop_pitch_inch", p); }

    double thrustCoefficient() const { return parameter("thrust_coefficient").toDouble(); }
    void setThrustCoefficient(double c) { setParameter("thrust_coefficient", c); }

    double torqueCoefficient() const { return parameter("torque_coefficient").toDouble(); }
    void setTorqueCoefficient(double c) { setParameter("torque_coefficient", c); }

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

private:
    void initializePins();
    void initializeParameters();

    static const int SYMBOL_WIDTH = 70;
    static const int SYMBOL_HEIGHT = 70;
};

} // namespace picolab