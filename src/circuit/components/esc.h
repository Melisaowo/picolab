#pragma once

#include "component.h"

namespace picolab {

class ESC_Component : public Component {
public:
    explicit ESC_Component(const QString& id = "", QObject* parent = nullptr);
    ~ESC_Component() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;
    QStringList validate() const override;

    enum class Type { BLHELI_S, BLHELI_32, AM32, KISS, SIMONK, GENERIC };
    Type escType() const { return static_cast<Type>(parameter("esc_type").toInt()); }
    void setEscType(Type t) { setParameter("esc_type", static_cast<int>(t)); }

    double maxCurrentA() const { return parameter("max_current_a").toDouble(); }
    void setMaxCurrentA(double a) { setParameter("max_current_a", a); }

    double burstCurrentA() const { return parameter("burst_current_a").toDouble(); }
    void setBurstCurrentA(double a) { setParameter("burst_current_a", a); }

    int kvRating() const { return parameter("kv_rating").toInt(); }
    void setKvRating(int kv) { setParameter("kv_rating", kv); }

    enum class InputProtocol { PWM, ONESHOT125, ONESHOT42, MULTISHOT, DSHOT150, DSHOT300, DSHOT600, DSHOT1200 };
    InputProtocol inputProtocol() const { return static_cast<InputProtocol>(parameter("input_protocol").toInt()); }
    void setInputProtocol(InputProtocol p) { setParameter("input_protocol", static_cast<int>(p)); }

    int pwmFreqHz() const { return parameter("pwm_freq_hz").toInt(); }
    void setPwmFreqHz(int hz) { setParameter("pwm_freq_hz", hz); }

    int deadTimeNs() const { return parameter("dead_time_ns").toInt(); }
    void setDeadTimeNs(int ns) { setParameter("dead_time_ns", ns); }

    int motorPoles() const { return parameter("motor_poles").toInt(); }
    void setMotorPoles(int p) { setParameter("motor_poles", p); }

    double rPhaseOhm() const { return parameter("r_phase_ohm").toDouble(); }
    void setRPhaseOhm(double r) { setParameter("r_phase_ohm", r); }

    double lPhaseUh() const { return parameter("l_phase_uh").toDouble(); }
    void setLPhaseUh(double l) { setParameter("l_phase_uh", l); }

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