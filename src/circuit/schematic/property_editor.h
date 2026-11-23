#pragma once

#include <QWidget>
#include <QMap>
#include <QVariant>
#include <QTreeWidget>
#include <QTreeWidgetItem>

#include "component.h"

namespace picolab {

class PropertyEditor : public QWidget {
    Q_OBJECT

public:
    explicit PropertyEditor(QWidget* parent = nullptr);
    ~PropertyEditor() override;

    void setComponent(Component* component);
    Component* component() const { return m_component; }

    void clear();

signals:
    void propertyChanged(const QString& name, const QVariant& value);

private slots:
    void onItemChanged(QTreeWidgetItem* item, int column);

private:
    void setupUI();
    void populateProperties();
    QTreeWidgetItem* createPropertyItem(const QString& name, const QVariant& value,
                                         const QString& description = "",
                                         bool readOnly = false);
    QWidget* createEditorForType(const QVariant& value);

    QTreeWidget* m_tree = nullptr;
    Component* m_component = nullptr;
    QMap<QTreeWidgetItem*, QString> m_itemToProperty;
};

} // namespace picolab