#pragma once

#include <QTreeWidget>
#include <QMap>

#include "component.h"

namespace picolab {

class ComponentPalette : public QTreeWidget {
    Q_OBJECT

public:
    explicit ComponentPalette(QWidget* parent = nullptr);
    ~ComponentPalette() override;

signals:
    void componentSelected(picolab::ComponentType type);
    void componentDoubleClicked(picolab::ComponentType type);

private:
    void setupCategories();
    QTreeWidgetItem* createCategory(const QString& name);
    QTreeWidgetItem* createComponentItem(const QString& name, ComponentType type, const QString& description = "");

    QMap<QTreeWidgetItem*, ComponentType> m_itemToType;
};

} // namespace picolab