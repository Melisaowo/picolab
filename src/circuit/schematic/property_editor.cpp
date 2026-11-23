#include "property_editor.h"
#include "component.h"

#include <QTreeWidget>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QPushButton>
#include <QFileDialog>
#include <QHeaderView>
#include <QApplication>
#include <QBrush>

namespace picolab {

PropertyEditor::PropertyEditor(QWidget* parent)
    : QWidget(parent)
{
    setupUI();
}

PropertyEditor::~PropertyEditor() = default;

void PropertyEditor::setupUI() {
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_tree = new QTreeWidget();
    m_tree->setHeaderLabels({"Property", "Value"});
    m_tree->setHeaderHidden(false);
    m_tree->setRootIsDecorated(false);
    m_tree->setAlternatingRowColors(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setColumnWidth(0, 150);
    m_tree->header()->setStretchLastSection(true);

    connect(m_tree, &QTreeWidget::itemChanged, this, &PropertyEditor::onItemChanged);

    layout->addWidget(m_tree);
}

void PropertyEditor::setComponent(Component* component) {
    m_component = component;
    populateProperties();
}

void PropertyEditor::clear() {
    m_component = nullptr;
    m_tree->clear();
    m_itemToProperty.clear();
}

void PropertyEditor::populateProperties() {
    m_tree->clear();
    m_itemToProperty.clear();

    if (!m_component) return;

    // Component type (read-only)
    createPropertyItem("Type", componentTypeToString(m_component->componentType()),
                       "Component type", true);

    // Component ID (read-only)
    createPropertyItem("ID", m_component->id(), "Unique identifier", true);

    // Position
    QPointF pos = m_component->pos();
    createPropertyItem("X Position", pos.x(), "X coordinate");
    createPropertyItem("Y Position", pos.y(), "Y coordinate");

    // Rotation
    createPropertyItem("Rotation", m_component->rotation(), "Rotation in degrees");

    // Component-specific parameters
    const auto& params = m_component->parameters();
    for (auto it = params.constBegin(); it != params.constEnd(); ++it) {
        const Parameter& param = it.value();

        createPropertyItem(param.name, param.value, param.description, false);
    }

    // Pin information (read-only)
    for (int i = 0; i < m_component->pinCount(); ++i) {
        Pin* pin = m_component->pin(i);
        if (pin) {
            QString pinInfo = QString("%1 (%2)").arg(pin->name).arg(pin->nodeId >= 0 ? QString::number(pin->nodeId) : "unconnected");
            createPropertyItem(QString("Pin %1").arg(i + 1), pinInfo, "Pin connection", true);
        }
    }
}

QTreeWidgetItem* PropertyEditor::createPropertyItem(const QString& name, const QVariant& value,
                                                     const QString& description,
                                                     bool readOnly) {
    QTreeWidgetItem* item = new QTreeWidgetItem(m_tree);
    item->setText(0, name);
    item->setToolTip(0, description);
    item->setFlags(item->flags() | Qt::ItemIsEditable);
    if (readOnly) {
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
        item->setForeground(1, QBrush(Qt::gray));
    }
    m_itemToProperty[item] = name;

    // Create appropriate editor widget
    QWidget* editor = createEditorForType(value);
    if (editor) {
        m_tree->setItemWidget(item, 1, editor);
    } else {
        item->setText(1, value.toString());
    }

    return item;
}

QWidget* PropertyEditor::createEditorForType(const QVariant& value) {
    switch (value.typeId()) {
        case QMetaType::Int: {
            QSpinBox* spin = new QSpinBox();
            spin->setRange(-2147483648, 2147483647);
            spin->setValue(value.toInt());
            spin->setButtonSymbols(QAbstractSpinBox::PlusMinus);
            return spin;
        }
        case QMetaType::Double: {
            QDoubleSpinBox* spin = new QDoubleSpinBox();
            spin->setRange(-1e308, 1e308);
            spin->setDecimals(6);
            spin->setValue(value.toDouble());
            spin->setButtonSymbols(QAbstractSpinBox::PlusMinus);
            return spin;
        }
        case QMetaType::Bool: {
            QCheckBox* check = new QCheckBox();
            check->setChecked(value.toBool());
            return check;
        }
        case QMetaType::QString: {
            QLineEdit* edit = new QLineEdit();
            edit->setText(value.toString());
            return edit;
        }
        default:
            return nullptr;
    }
}

void PropertyEditor::onItemChanged(QTreeWidgetItem* item, int column) {
    if (column != 1 || !m_component) return;

    if (!m_itemToProperty.contains(item)) return;

    QString propertyName = m_itemToProperty[item];
    QWidget* editor = m_tree->itemWidget(item, 1);
    if (!editor) return;

    QVariant newValue;

    if (auto* spin = qobject_cast<QSpinBox*>(editor)) {
        newValue = spin->value();
    } else if (auto* spin = qobject_cast<QDoubleSpinBox*>(editor)) {
        newValue = spin->value();
    } else if (auto* check = qobject_cast<QCheckBox*>(editor)) {
        newValue = check->isChecked();
    } else if (auto* edit = qobject_cast<QLineEdit*>(editor)) {
        newValue = edit->text();
    } else {
        return;
    }

    // Update component
    m_component->setParameter(propertyName, newValue);
    emit propertyChanged(propertyName, newValue);
}

} // namespace picolab