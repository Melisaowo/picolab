#include "component_palette.h"
#include "component.h"

#include <QHeaderView>
#include <QMouseEvent>

namespace picolab {

ComponentPalette::ComponentPalette(QWidget* parent)
    : QTreeWidget(parent)
{
    setHeaderHidden(true);
    setRootIsDecorated(true);
    setAnimated(true);
    setExpandsOnDoubleClick(true);
    setUniformRowHeights(true);
    setIconSize(QSize(24, 24));
    setSelectionMode(QAbstractItemView::SingleSelection);

    setupCategories();

    connect(this, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int) {
        if (m_itemToType.contains(item)) {
            emit componentSelected(m_itemToType[item]);
        }
    });

    connect(this, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, int) {
        if (m_itemToType.contains(item)) {
            emit componentDoubleClicked(m_itemToType[item]);
        }
    });
}

ComponentPalette::~ComponentPalette() = default;

void ComponentPalette::setupCategories() {
    // Passive components
    QTreeWidgetItem* passive = createCategory("Passive Components");
    createComponentItem("Resistor", ComponentType::Resistor, "Resistor (R)");
    createComponentItem("Capacitor", ComponentType::Capacitor, "Capacitor (C)");
    createComponentItem("Inductor", ComponentType::Inductor, "Inductor (L)");

    // Sources
    QTreeWidgetItem* sources = createCategory("Sources");
    createComponentItem("Voltage Source", ComponentType::VoltageSource, "DC/AC/Pulse/Sine voltage source");
    createComponentItem("Current Source", ComponentType::CurrentSource, "DC/AC/Pulse/Sine current source");

    // Ground
    QTreeWidgetItem* ground = createCategory("Ground");
    createComponentItem("Ground", ComponentType::Ground, "Ground reference (0V)");

    // Microcontrollers
    QTreeWidgetItem* mcu = createCategory("Microcontrollers");
    createComponentItem("RP2040", ComponentType::MCU, "Raspberry Pi RP2040 (QFN-56)");
    createComponentItem("RP2350", ComponentType::MCU, "Raspberry Pi RP2350 (QFN-80)");

    expandAll();
}

QTreeWidgetItem* ComponentPalette::createCategory(const QString& name) {
    QTreeWidgetItem* item = new QTreeWidgetItem(this);
    item->setText(0, name);
    item->setFlags(item->flags() & ~Qt::ItemIsSelectable);
    QFont font = item->font(0);
    font.setBold(true);
    item->setFont(0, font);
    item->setBackground(0, QBrush(QColor(240, 240, 240)));
    addTopLevelItem(item);
    return item;
}

QTreeWidgetItem* ComponentPalette::createComponentItem(const QString& name, ComponentType type, const QString& description) {
    QTreeWidgetItem* item = new QTreeWidgetItem();
    item->setText(0, name);
    item->setToolTip(0, description);
    item->setData(0, Qt::UserRole, static_cast<int>(type));
    m_itemToType[item] = type;
    return item;
}

} // namespace picolab