#include "settingsdialog.h"
#include "buildmanager.h"
#include <QLabel>
#include "config.h"
#include "paths.h"
#include <QFileDialog>
#include <QDir>
#include <QMessageBox>

namespace picolab {

SettingsDialog::SettingsDialog(QWidget* parent)
    : QDialog(parent) {
    setWindowTitle("Settings");
    setMinimumSize(600, 500);
    setupUi();
    loadSettings();
}

SettingsDialog::~SettingsDialog() = default;

void SettingsDialog::setupUi() {
    auto* layout = new QVBoxLayout(this);

    m_tabWidget = new QTabWidget(this);

    // Editor tab
    m_editorTab = new QWidget();
    auto* editorLayout = new QFormLayout(m_editorTab);

    m_fontFamily = new QFontComboBox(this);
    m_fontFamily->setFontFilters(QFontComboBox::MonospacedFonts);
    editorLayout->addRow("Font Family:", m_fontFamily);

    m_fontSize = new QSpinBox(this);
    m_fontSize->setRange(6, 72);
    editorLayout->addRow("Font Size:", m_fontSize);

    m_showLineNumbers = new QCheckBox(this);
    editorLayout->addRow("Show Line Numbers:", m_showLineNumbers);

    m_highlightCurrentLine = new QCheckBox(this);
    editorLayout->addRow("Highlight Current Line:", m_highlightCurrentLine);

    m_showWhitespace = new QCheckBox(this);
    editorLayout->addRow("Show Whitespace:", m_showWhitespace);

    m_autoIndent = new QCheckBox(this);
    editorLayout->addRow("Auto Indent:", m_autoIndent);

    m_tabSize = new QSpinBox(this);
    m_tabSize->setRange(1, 16);
    editorLayout->addRow("Tab Size:", m_tabSize);

    m_useSpacesForTabs = new QCheckBox(this);
    editorLayout->addRow("Use Spaces for Tabs:", m_useSpacesForTabs);

    m_braceMatching = new QCheckBox(this);
    editorLayout->addRow("Brace Matching:", m_braceMatching);

    m_colorScheme = new QComboBox(this);
    m_colorScheme->addItems({"Default", "Light", "Dark", "System"});
    editorLayout->addRow("Color Scheme:", m_colorScheme);

    m_tabWidget->addTab(m_editorTab, "Editor");

    // Build tab
    m_buildTab = new QWidget();
    auto* buildLayout = new QFormLayout(m_buildTab);

    // Environment self-check (green/red status per tool - a fresh machine
    // sees at a glance what is missing before building firmware)
    m_envGroup = new QGroupBox("Environment", m_buildTab);
    m_envLayout = new QVBoxLayout(m_envGroup);
    buildLayout->addRow(m_envGroup);

    auto* picoSdkLayout = new QHBoxLayout();
    m_picoSdkPath = new QLineEdit(this);
    m_picoSdkPath->setPlaceholderText("Path to Pico SDK");
    QPushButton* browsePicoSdk = new QPushButton("Browse...", this);
    connect(browsePicoSdk, &QPushButton::clicked, this, &SettingsDialog::onBrowsePicoSdk);
    picoSdkLayout->addWidget(m_picoSdkPath);
    picoSdkLayout->addWidget(browsePicoSdk);
    buildLayout->addRow("Pico SDK Path:", picoSdkLayout);

    auto* armGccLayout = new QHBoxLayout();
    m_armGccPath = new QLineEdit(this);
    m_armGccPath->setPlaceholderText("arm-none-eabi-gcc");
    QPushButton* browseArmGcc = new QPushButton("Browse...", this);
    connect(browseArmGcc, &QPushButton::clicked, this, &SettingsDialog::onBrowseArmGcc);
    armGccLayout->addWidget(m_armGccPath);
    armGccLayout->addWidget(browseArmGcc);
    buildLayout->addRow("ARM GCC Path:", armGccLayout);

    auto* cmakeLayout = new QHBoxLayout();
    m_cmakePath = new QLineEdit(this);
    m_cmakePath->setPlaceholderText("cmake");
    QPushButton* browseCmake = new QPushButton("Browse...", this);
    connect(browseCmake, &QPushButton::clicked, this, &SettingsDialog::onBrowseCmake);
    cmakeLayout->addWidget(m_cmakePath);
    cmakeLayout->addWidget(browseCmake);
    buildLayout->addRow("CMake Path:", cmakeLayout);

    auto* ninjaLayout = new QHBoxLayout();
    m_ninjaPath = new QLineEdit(this);
    m_ninjaPath->setPlaceholderText("ninja");
    QPushButton* browseNinja = new QPushButton("Browse...", this);
    connect(browseNinja, &QPushButton::clicked, this, &SettingsDialog::onBrowseNinja);
    ninjaLayout->addWidget(m_ninjaPath);
    ninjaLayout->addWidget(browseNinja);
    buildLayout->addRow("Ninja Path:", ninjaLayout);

    m_buildJobs = new QSpinBox(this);
    m_buildJobs->setRange(1, 16);
    buildLayout->addRow("Build Jobs:", m_buildJobs);

    m_buildType = new QComboBox(this);
    m_buildType->addItems({"Debug", "Release", "MinSizeRel", "RelWithDebInfo"});
    buildLayout->addRow("Build Type:", m_buildType);

    m_verboseBuild = new QCheckBox(this);
    buildLayout->addRow("Verbose Build:", m_verboseBuild);

    m_tabWidget->addTab(m_buildTab, "Build");

    // Re-check the environment whenever the tool paths change
    for (QLineEdit* edit : {m_picoSdkPath, m_armGccPath, m_cmakePath, m_ninjaPath}) {
        connect(edit, &QLineEdit::textChanged, this, &SettingsDialog::updateEnvironmentStatus);
    }

    // Simulation tab
    m_simulationTab = new QWidget();
    auto* simLayout = new QFormLayout(m_simulationTab);

    m_physicsTimestep = new QDoubleSpinBox(this);
    m_physicsTimestep->setRange(0.0001, 0.1);
    m_physicsTimestep->setDecimals(4);
    m_physicsTimestep->setSingleStep(0.001);
    simLayout->addRow("Physics Timestep:", m_physicsTimestep);

    m_enable3DVisualization = new QCheckBox(this);
    simLayout->addRow("Enable 3D Visualization:", m_enable3DVisualization);

    m_enablePhysicsDebug = new QCheckBox(this);
    simLayout->addRow("Enable Physics Debug Draw:", m_enablePhysicsDebug);

    m_tabWidget->addTab(m_simulationTab, "Simulation");

    // UI tab
    m_uiTab = new QWidget();
    auto* uiLayout = new QFormLayout(m_uiTab);

    m_showStatusBar = new QCheckBox(this);
    uiLayout->addRow("Show Status Bar:", m_showStatusBar);

    m_showToolBar = new QCheckBox(this);
    uiLayout->addRow("Show Toolbar:", m_showToolBar);

    m_theme = new QComboBox(this);
    m_theme->addItems({"System", "Light", "Dark"});
    uiLayout->addRow("Theme:", m_theme);

    m_tabWidget->addTab(m_uiTab, "UI");

    layout->addWidget(m_tabWidget);

    // Buttons
    m_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply, this);
    connect(m_buttonBox, &QDialogButtonBox::accepted, this, &SettingsDialog::onAccepted);
    connect(m_buttonBox, &QDialogButtonBox::rejected, this, &SettingsDialog::onRejected);
    connect(m_buttonBox->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, &SettingsDialog::onAccepted);
    layout->addWidget(m_buttonBox);
}

void SettingsDialog::updateEnvironmentStatus() {
    if (!m_envLayout) return;

    while (QLayoutItem* item = m_envLayout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->deleteLater();
        }
        delete item;
    }

    const auto items = BuildManager::checkEnvironment(
        m_picoSdkPath->text().trimmed(), m_armGccPath->text().trimmed(),
        m_cmakePath->text().trimmed(), m_ninjaPath->text().trimmed());

    for (const auto& item : items) {
        const QString icon = item.ok
                ? "<span style=\"color:#5DBB63; font-weight:bold;\">&#10003;</span>"
                : "<span style=\"color:#E05A4E; font-weight:bold;\">&#10007;</span>";
        auto* label = new QLabel(
                QString("%1 <b>%2</b> &mdash; %3")
                        .arg(icon, item.name.toHtmlEscaped(), item.detail.toHtmlEscaped()),
                m_envGroup);
        label->setWordWrap(true);
        m_envLayout->addWidget(label);
    }
}

void SettingsDialog::loadSettings() {
    Config::EditorSettings ed = Config::instance().editorSettings();
    m_fontFamily->setCurrentFont(QFont(ed.fontFamily));
    m_fontSize->setValue(ed.fontSize);
    m_showLineNumbers->setChecked(ed.showLineNumbers);
    m_highlightCurrentLine->setChecked(ed.highlightCurrentLine);
    m_showWhitespace->setChecked(ed.showWhitespace);
    m_autoIndent->setChecked(ed.autoIndent);
    m_tabSize->setValue(ed.tabSize);
    m_useSpacesForTabs->setChecked(ed.useSpacesForTabs);
    m_braceMatching->setChecked(ed.braceMatching);
    m_colorScheme->setCurrentText(ed.colorScheme.isEmpty() ? QString() : ed.colorScheme[0].toUpper() + ed.colorScheme.mid(1));

    Config::BuildSettings bs = Config::instance().buildSettings();
    m_picoSdkPath->setText(bs.picoSdkPath);
    m_armGccPath->setText(bs.armGccPath);
    m_cmakePath->setText(bs.cmakePath);
    m_ninjaPath->setText(bs.ninjaPath);
    m_buildJobs->setValue(bs.buildJobs);
    m_buildType->setCurrentText(bs.buildType);
    m_verboseBuild->setChecked(bs.verboseBuild);

    Config::SimulationSettings ss = Config::instance().simulationSettings();
    m_physicsTimestep->setValue(ss.physicsTimestep);
    m_enable3DVisualization->setChecked(ss.enable3DVisualization);
    m_enablePhysicsDebug->setChecked(ss.enablePhysicsDebugDraw);

    Config::UISettings us = Config::instance().uiSettings();
    m_showStatusBar->setChecked(us.showStatusBar);
    m_showToolBar->setChecked(us.showToolBar);
    m_theme->setCurrentText(us.theme.isEmpty() ? QString() : us.theme[0].toUpper() + us.theme.mid(1));
    updateEnvironmentStatus();
}

void SettingsDialog::saveSettings() {
    // Read-modify-write each settings struct so unrelated fields
    // (recent projects, window geometry, custom cmake args, ...) are preserved.
    Config::EditorSettings ed = Config::instance().editorSettings();
    ed.fontFamily = m_fontFamily->currentFont().family();
    ed.fontSize = m_fontSize->value();
    ed.showLineNumbers = m_showLineNumbers->isChecked();
    ed.highlightCurrentLine = m_highlightCurrentLine->isChecked();
    ed.showWhitespace = m_showWhitespace->isChecked();
    ed.autoIndent = m_autoIndent->isChecked();
    ed.tabSize = m_tabSize->value();
    ed.useSpacesForTabs = m_useSpacesForTabs->isChecked();
    ed.braceMatching = m_braceMatching->isChecked();
    ed.colorScheme = m_colorScheme->currentText().toLower();
    Config::instance().setEditorSettings(ed);

    Config::BuildSettings bs = Config::instance().buildSettings();
    bs.picoSdkPath = m_picoSdkPath->text();
    bs.armGccPath = m_armGccPath->text();
    bs.cmakePath = m_cmakePath->text();
    bs.ninjaPath = m_ninjaPath->text();
    bs.buildJobs = m_buildJobs->value();
    bs.buildType = m_buildType->currentText();
    bs.verboseBuild = m_verboseBuild->isChecked();
    Config::instance().setBuildSettings(bs);

    Config::SimulationSettings ss = Config::instance().simulationSettings();
    ss.physicsTimestep = m_physicsTimestep->value();
    ss.enable3DVisualization = m_enable3DVisualization->isChecked();
    ss.enablePhysicsDebugDraw = m_enablePhysicsDebug->isChecked();
    Config::instance().setSimulationSettings(ss);

    Config::UISettings us = Config::instance().uiSettings();
    us.showStatusBar = m_showStatusBar->isChecked();
    us.showToolBar = m_showToolBar->isChecked();
    us.theme = m_theme->currentText().toLower();
    Config::instance().setUISettings(us);

    Config::instance().sync();
}

void SettingsDialog::onBrowsePicoSdk() {
    QString dir = QFileDialog::getExistingDirectory(this, "Select Pico SDK Directory", m_picoSdkPath->text());
    if (!dir.isEmpty()) {
        m_picoSdkPath->setText(dir);
    }
}

void SettingsDialog::onBrowseArmGcc() {
    QString file = QFileDialog::getOpenFileName(this, "Select ARM GCC", m_armGccPath->text(), "Executable (*)");
    if (!file.isEmpty()) {
        m_armGccPath->setText(file);
    }
}

void SettingsDialog::onBrowseCmake() {
    QString file = QFileDialog::getOpenFileName(this, "Select CMake", m_cmakePath->text(), "Executable (*)");
    if (!file.isEmpty()) {
        m_cmakePath->setText(file);
    }
}

void SettingsDialog::onBrowseNinja() {
    QString file = QFileDialog::getOpenFileName(this, "Select Ninja", m_ninjaPath->text(), "Executable (*)");
    if (!file.isEmpty()) {
        m_ninjaPath->setText(file);
    }
}

void SettingsDialog::onAccepted() {
    saveSettings();
    accept();
}

void SettingsDialog::onRejected() {
    reject();
}

} // namespace picolab