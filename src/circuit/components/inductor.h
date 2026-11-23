#pragma once

#include "component.h"

namespace picolab {

class Inductor : public Component {
public:
    explicit Inductor(const QString& id = "", QObject* parent = nullptr);
    ~Inductor() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;
    QStringList validate() const override;

    double inductance() const { return parameter("inductance").toDouble(); }
    void setInductance(double l) { setParameter("inductance", l); }
    double currentRating() const { return parameter("current_rating").toDouble(); }

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

private:
    static const int SYMBOL_WIDTH = 50;
    static const int SYMBOL_HEIGHT = 30;
};

} // namespace picolab