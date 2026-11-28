#pragma once

#include <QDialog>
#include <QTabWidget>
#include <QWidget>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QFormLayout>
#include <QSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QLineEdit>
#include <QFontComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QPushButton>

namespace picolab {

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget* parent = nullptr);
    ~SettingsDialog() override;

private slots:
    void onBrowsePicoSdk();
    void onBrowseArmGcc();
    void onBrowseCmake();
    void onBrowseNinja();
    void onAccepted();
    void onRejected();

private:
    void setupUi();
    void loadSettings();
    void saveSettings();
    void updateEnvironmentStatus();

    QTabWidget* m_tabWidget = nullptr;

    // Editor tab
    QWidget* m_editorTab = nullptr;
    QFontComboBox* m_fontFamily = nullptr;
    QSpinBox* m_fontSize = nullptr;
    QCheckBox* m_showLineNumbers = nullptr;
    QCheckBox* m_highlightCurrentLine = nullptr;
    QCheckBox* m_showWhitespace = nullptr;
    QCheckBox* m_autoIndent = nullptr;
    QSpinBox* m_tabSize = nullptr;
    QCheckBox* m_useSpacesForTabs = nullptr;
    QCheckBox* m_braceMatching = nullptr;
    QComboBox* m_colorScheme = nullptr;

    // Build tab
    QWidget* m_buildTab = nullptr;
    QLineEdit* m_picoSdkPath = nullptr;
    QLineEdit* m_armGccPath = nullptr;
    QLineEdit* m_cmakePath = nullptr;
    QLineEdit* m_ninjaPath = nullptr;
    QGroupBox* m_envGroup = nullptr;
    QVBoxLayout* m_envLayout = nullptr;
    QSpinBox* m_buildJobs = nullptr;
    QComboBox* m_buildType = nullptr;
    QCheckBox* m_verboseBuild = nullptr;

    // Simulation tab
    QWidget* m_simulationTab = nullptr;
    QDoubleSpinBox* m_physicsTimestep = nullptr;
    QCheckBox* m_enable3DVisualization = nullptr;
    QCheckBox* m_enablePhysicsDebug = nullptr;

    // UI tab
    QWidget* m_uiTab = nullptr;
    QCheckBox* m_showStatusBar = nullptr;
    QCheckBox* m_showToolBar = nullptr;
    QComboBox* m_theme = nullptr;

    QDialogButtonBox* m_buttonBox = nullptr;
};

} // namespace picolab