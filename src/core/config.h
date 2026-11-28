#pragma once

#include <QString>
#include <QVariant>
#include <QMap>
#include <QSettings>
#include <QRecursiveMutex>
#include <QMutexLocker>
#include <memory>

namespace picolab {

class Config {
public:
    // Singleton access
    static Config& instance();
    static void initialize(const QString& organization = "PicoLab", const QString& application = "PicoLab");
    static void initializeWithPath(const QString& configPath, const QString& organization = "PicoLab", const QString& application = "PicoLab");

    // Prevent copying
    Config(const Config&) = delete;
    Config& operator=(const Config&) = delete;

    // Generic value access
    QVariant get(const QString& key, const QVariant& defaultValue = QVariant()) const;
    void set(const QString& key, const QVariant& value);
    bool has(const QString& key) const;
    void remove(const QString& key);

    // Typed accessors
    template<typename T>
    T get(const QString& key, const T& defaultValue = T()) const {
        QVariant v = get(key, QVariant::fromValue(defaultValue));
        return v.template value<T>();
    }

    template<typename T>
    void set(const QString& key, const T& value) {
        set(key, QVariant::fromValue(value));
    }

    // Editor settings
    struct EditorSettings {
        int fontSize = 12;
        QString fontFamily = "Monospace";
        bool showLineNumbers = true;
        bool showWhitespace = false;
        bool highlightCurrentLine = true;
        bool autoIndent = true;
        int tabSize = 4;
        bool useSpacesForTabs = true;
        QString colorScheme = "default";
        bool codeCompletion = true;
        bool braceMatching = true;
    };

    // Build settings
    struct BuildSettings {
        QString picoSdkPath;
        QString armGccPath;
        QString cmakePath;
        QString ninjaPath;
        int buildJobs = 2;
        QString buildType = "Release";
        bool verboseBuild = false;
        QStringList customCmakeArgs;
    };

    // Simulation settings
    struct SimulationSettings {
        double physicsTimestep = 0.001;
        int maxSimulationSteps = 1000000;
        bool enable3DVisualization = true;
        bool enablePhysicsDebugDraw = false;
        QString quadcopterConfigPath;
    };

    // UI settings
    struct UISettings {
        bool showStatusBar = true;
        bool showToolBar = true;
        QString theme = "system";
        QString language = "en";
        QByteArray windowGeometry;
        QByteArray windowState;
        QStringList recentProjects;
        int maxRecentProjects = 10;
    };

    // Get settings groups
    EditorSettings editorSettings() const;
    void setEditorSettings(const EditorSettings& settings);

    BuildSettings buildSettings() const;
    void setBuildSettings(const BuildSettings& settings);

    SimulationSettings simulationSettings() const;
    void setSimulationSettings(const SimulationSettings& settings);

    UISettings uiSettings() const;
    void setUISettings(const UISettings& settings);

    // Sync to disk
    void sync();

public:
    Config() = default;
    ~Config() = default;

private:

    std::unique_ptr<QSettings> m_settings;
    mutable QMap<QString, QVariant> m_cache;
    mutable bool m_dirty = false;
    // Recursive: composite accessors (editorSettings(), ...) call get()/set()
    // while already holding the lock.
    mutable QRecursiveMutex m_mutex;

    void loadDefaults();
    QString normalizeKey(const QString& key) const;
};

} // namespace picolab