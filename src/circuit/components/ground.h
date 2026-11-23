#pragma once

#include "component.h"

namespace picolab {

class Ground : public Component {
public:
    explicit Ground(const QString& id = "", QObject* parent = nullptr);
    ~Ground() override = default;

    std::unique_ptr<Component> clone() const override;
    QMap<QString, QVariant> netlistData() const override;
    QString spiceModel() const override;

protected:
    void drawSymbol(QPainter* painter) override;
    QRectF symbolRect() const override;

private:
    static const int SYMBOL_WIDTH = 30;
    static const int SYMBOL_HEIGHT = 30;
};

} // namespace picolab