#pragma once

#include "component.h"

namespace picolab {

class Capacitor : public Component {
public:
    explicit Capacitor(const QString& id = "", QObject* parent = nullptr);
    ~Capacitor() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;
    QStringList validate() const override;

    double capacitance() const { return parameter("capacitance").toDouble(); }
    void setCapacitance(double c) { setParameter("capacitance", c); }
    double voltageRating() const { return parameter("voltage_rating").toDouble(); }

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

private:
    static const int SYMBOL_WIDTH = 40;
    static const int SYMBOL_HEIGHT = 40;
};

} // namespace picolab