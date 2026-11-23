#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMap>

namespace picolab {

class ProjectSettings : public QObject {
    Q_OBJECT

public:
    struct ToolchainSettings {
        QString cmakePath = "cmake";
        QString ninjaPath = "ninja";
        QString armGccPath = "arm-none-eabi-gcc";
        QString picoSdkPath;
        int buildJobs = 2;
        QString buildType = "Release";
        bool verboseBuild = false;
        QStringList customCmakeArgs;
    };

    struct EditorSettings {
        int fontSize = 12;
        QString fontFamily = "Monospace";
        bool showLineNumbers = true;
        bool highlightCurrentLine = true;
        int tabSize = 4;
        bool useSpacesForTabs = true;
        QString colorScheme = "default";
    };

    struct SimulationSettings {
        double physicsTimestep = 0.001;
        bool enable3DVisualization = true;
        bool enablePhysicsDebug = false;
        QString quadcopterConfig;
    };

    explicit ProjectSettings(QObject* parent = nullptr);
    ~ProjectSettings() override;

    // Load/save from project file
    bool loadFromProject(const QString& projectFilePath);
    bool saveToProject(const QString& projectFilePath) const;

    // Getters/setters
    const ToolchainSettings& toolchain() const;
    void setToolchain(const ToolchainSettings& settings);

    const EditorSettings& editor() const;
    void setEditor(const EditorSettings& settings);

    const SimulationSettings& simulation() const;
    void setSimulation(const SimulationSettings& settings);

    // Per-project overrides
    bool hasToolchainOverride() const;
    bool hasEditorOverride() const;
    bool hasSimulationOverride() const;

    void clearToolchainOverride();
    void clearEditorOverride();
    void clearSimulationOverride();

signals:
    void toolchainChanged(const ToolchainSettings& settings);
    void editorChanged(const EditorSettings& settings);
    void simulationChanged(const SimulationSettings& settings);

private:
    ToolchainSettings m_toolchain;
    EditorSettings m_editor;
    SimulationSettings m_simulation;

    bool m_toolchainOverride = false;
    bool m_editorOverride = false;
    bool m_simulationOverride = false;
};

} // namespace picolab