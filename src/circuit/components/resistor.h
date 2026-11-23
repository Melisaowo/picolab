#pragma once

#include "component.h"

namespace picolab {

class Resistor : public Component {
public:
    explicit Resistor(const QString& id = "", QObject* parent = nullptr);
    ~Resistor() override = default;

    // Cloning
    std::unique_ptr<Component> clone() const override;

    // Netlist
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;

    // Validation
    QStringList validate() const override;

    // Value access
    double resistance() const { return parameter("resistance").toDouble(); }
    void setResistance(double r) { setParameter("resistance", r); }

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

private:
    static const int SYMBOL_WIDTH = 60;
    static const int SYMBOL_HEIGHT = 20;
};

} // namespace picolab