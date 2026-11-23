#pragma once

#include "component.h"

namespace picolab {

enum class CurrentSourceType {
    DC,
    AC,
    Pulse,
    Sine
};

class CurrentSource : public Component {
public:
    explicit CurrentSource(const QString& id = "", QObject* parent = nullptr);
    ~CurrentSource() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;
    QStringList validate() const override;

    double dcValue() const { return parameter("dc_value").toDouble(); }
    void setDcValue(double v) { setParameter("dc_value", v); }
    CurrentSourceType sourceType() const { return static_cast<CurrentSourceType>(parameter("type").toInt()); }
    void setSourceType(CurrentSourceType t) { setParameter("type", static_cast<int>(t)); }

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

private:
    static const int SYMBOL_WIDTH = 40;
    static const int SYMBOL_HEIGHT = 60;
};

} // namespace picolab