#pragma once

#include "component.h"

namespace picolab {

class RC_Receiver : public Component {
public:
    explicit RC_Receiver(const QString& id = "", QObject* parent = nullptr);
    ~RC_Receiver() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;
    QStringList validate() const override;

    enum class Protocol { PWM, PPM, SBUS, CRSF, ELRS, IBUS };
    Protocol protocol() const { return static_cast<Protocol>(parameter("protocol").toInt()); }
    void setProtocol(Protocol p) { setParameter("protocol", static_cast<int>(p)); }

    int channelCount() const { return parameter("channel_count").toInt(); }
    void setChannelCount(int c) { setParameter("channel_count", c); }

    int frameRateHz() const { return parameter("frame_rate_hz").toInt(); }
    void setFrameRateHz(int hz) { setParameter("frame_rate_hz", hz); }

    QVector<double> failsafeValues() const {
        QVariant v = parameter("failsafe_values");
        QVector<double> result;
        if (v.canConvert<QVariantList>()) {
            for (const auto& val : v.toList()) {
                result.append(val.toDouble());
            }
        }
        return result;
    }
    void setFailsafeValues(const QVector<double>& values) {
        QVariantList list;
        for (double v : values) list.append(v);
        setParameter("failsafe_values", list);
    }

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

private:
    void initializePins();
    void initializeParameters();

    static const int SYMBOL_WIDTH = 80;
    static const int SYMBOL_HEIGHT = 50;
};

} // namespace picolab