#include "config.h"
#include "logger.h"
#include "paths.h"
#include <QDir>
#include <QCoreApplication>

namespace picolab {

static std::unique_ptr<Config> s_instance;

Config& Config::instance() {
    if (!s_instance) {
        s_instance = std::make_unique<Config>();
    }
    return *s_instance;
}

void Config::initialize(const QString& organization, const QString& application) {
    if (s_instance) {
        return;
    }

    // Use portable config directory (next to executable)
    QString configPath = Paths::configDir();
    QDir().mkpath(configPath);
    QString iniFile = configPath + "/" + application + ".ini";

    s_instance = std::make_unique<Config>();
    s_instance->m_settings = std::make_unique<QSettings>(iniFile, QSettings::IniFormat);
    s_instance->loadDefaults();

    LOG_INFO(QString("Configuration initialized: %1").arg(iniFile));
}

void Config::initializeWithPath(const QString& configPath, const QString& organization, const QString& application) {
    Q_UNUSED(organization);
    // Always re-initialize: this entry point is used to (re)bind the singleton
    // to a specific config file, e.g. to simulate an application restart.
    QDir().mkpath(configPath);
    QString iniFile = configPath + "/" + application + ".ini";

    s_instance = std::make_unique<Config>();
    s_instance->m_settings = std::make_unique<QSettings>(iniFile, QSettings::IniFormat);
    s_instance->loadDefaults();

    LOG_INFO(QString("Configuration initialized: %1").arg(iniFile));
}

// Destructor is defaulted in header

void Config::loadDefaults() {
    // Editor defaults
    if (!has("editor/fontSize")) set("editor/fontSize", 12);
    if (!has("editor/fontFamily")) set("editor/fontFamily", QString("Monospace"));
    if (!has("editor/showLineNumbers")) set("editor/showLineNumbers", true);
    if (!has("editor/showWhitespace")) set("editor/showWhitespace", false);
    if (!has("editor/highlightCurrentLine")) set("editor/highlightCurrentLine", true);
    if (!has("editor/autoIndent")) set("editor/autoIndent", true);
    if (!has("editor/tabSize")) set("editor/tabSize", 4);
    if (!has("editor/useSpacesForTabs")) set("editor/useSpacesForTabs", true);
    if (!has("editor/colorScheme")) set("editor/colorScheme", QString("default"));
    if (!has("editor/codeCompletion")) set("editor/codeCompletion", true);
    if (!has("editor/braceMatching")) set("editor/braceMatching", true);

    // Build defaults - no hardcoded paths, user must configure
    if (!has("build/picoSdkPath")) set("build/picoSdkPath", QString());
    if (!has("build/armGccPath")) set("build/armGccPath", QString("arm-none-eabi-gcc"));
    if (!has("build/cmakePath")) set("build/cmakePath", QString("cmake"));
    if (!has("build/ninjaPath")) set("build/ninjaPath", QString("ninja"));
    if (!has("build/buildJobs")) set("build/buildJobs", 2);
    if (!has("build/buildType")) set("build/buildType", QString("Release"));
    if (!has("build/verboseBuild")) set("build/verboseBuild", false);

    // Simulation defaults
    if (!has("simulation/physicsTimestep")) set("simulation/physicsTimestep", 0.001);
    if (!has("simulation/maxSimulationSteps")) set("simulation/maxSimulationSteps", 1000000);
    if (!has("simulation/enable3DVisualization")) set("simulation/enable3DVisualization", true);
    if (!has("simulation/enablePhysicsDebugDraw")) set("simulation/enablePhysicsDebugDraw", false);

    // UI defaults
    if (!has("ui/showStatusBar")) set("ui/showStatusBar", true);
    if (!has("ui/showToolBar")) set("ui/showToolBar", true);
    if (!has("ui/theme")) set("ui/theme", QString("system"));
    if (!has("ui/language")) set("ui/language", QString("en"));
    if (!has("ui/maxRecentProjects")) set("ui/maxRecentProjects", 10);
}

QString Config::normalizeKey(const QString& key) const {
    return key.toLower();
}

QVariant Config::get(const QString& key, const QVariant& defaultValue) const {
    QMutexLocker lock(&m_mutex);
    QString normKey = normalizeKey(key);
    if (m_cache.contains(normKey)) {
        return m_cache[normKey];
    }
    if (m_settings && m_settings->contains(normKey)) {
        QVariant value = m_settings->value(normKey);
        m_cache[normKey] = value;
        return value;
    }
    return defaultValue;
}

void Config::set(const QString& key, const QVariant& value) {
    QMutexLocker lock(&m_mutex);
    QString normKey = normalizeKey(key);
    m_cache[normKey] = value;
    m_dirty = true;
    if (m_settings) {
        m_settings->setValue(normKey, value);
    }
}

bool Config::has(const QString& key) const {
    QMutexLocker lock(&m_mutex);
    QString normKey = normalizeKey(key);
    if (m_cache.contains(normKey)) return true;
    if (m_settings && m_settings->contains(normKey)) return true;
    return false;
}

void Config::remove(const QString& key) {
    QMutexLocker lock(&m_mutex);
    QString normKey = normalizeKey(key);
    m_cache.remove(normKey);
    m_dirty = true;
    if (m_settings) {
        m_settings->remove(normKey);
    }
}

Config::EditorSettings Config::editorSettings() const {
    QMutexLocker lock(&m_mutex);
    EditorSettings s;
    s.fontSize = get<int>("editor/fontSize", 12);
    s.fontFamily = get<QString>("editor/fontFamily", QString("Monospace"));
    s.showLineNumbers = get<bool>("editor/showLineNumbers", true);
    s.showWhitespace = get<bool>("editor/showWhitespace", false);
    s.highlightCurrentLine = get<bool>("editor/highlightCurrentLine", true);
    s.autoIndent = get<bool>("editor/autoIndent", true);
    s.tabSize = get<int>("editor/tabSize", 4);
    s.useSpacesForTabs = get<bool>("editor/useSpacesForTabs", true);
    s.colorScheme = get<QString>("editor/colorScheme", QString("default"));
    s.codeCompletion = get<bool>("editor/codeCompletion", true);
    s.braceMatching = get<bool>("editor/braceMatching", true);
    return s;
}

void Config::setEditorSettings(const EditorSettings& s) {
    QMutexLocker lock(&m_mutex);
    set("editor/fontSize", s.fontSize);
    set("editor/fontFamily", s.fontFamily);
    set("editor/showLineNumbers", s.showLineNumbers);
    set("editor/showWhitespace", s.showWhitespace);
    set("editor/highlightCurrentLine", s.highlightCurrentLine);
    set("editor/autoIndent", s.autoIndent);
    set("editor/tabSize", s.tabSize);
    set("editor/useSpacesForTabs", s.useSpacesForTabs);
    set("editor/colorScheme", s.colorScheme);
    set("editor/codeCompletion", s.codeCompletion);
    set("editor/braceMatching", s.braceMatching);
}

Config::BuildSettings Config::buildSettings() const {
    BuildSettings s;
    s.picoSdkPath = get<QString>("build/picoSdkPath", QString());
    s.armGccPath = get<QString>("build/armGccPath", QString("arm-none-eabi-gcc"));
    s.cmakePath = get<QString>("build/cmakePath", QString("cmake"));
    s.ninjaPath = get<QString>("build/ninjaPath", QString("ninja"));
    s.buildJobs = get<int>("build/buildJobs", 2);
    s.buildType = get<QString>("build/buildType", QString("Release"));
    s.verboseBuild = get<bool>("build/verboseBuild", false);
    s.customCmakeArgs = get<QStringList>("build/customCmakeArgs", QStringList());
    return s;
}

void Config::setBuildSettings(const BuildSettings& s) {
    set("build/picoSdkPath", s.picoSdkPath);
    set("build/armGccPath", s.armGccPath);
    set("build/cmakePath", s.cmakePath);
    set("build/ninjaPath", s.ninjaPath);
    set("build/buildJobs", s.buildJobs);
    set("build/buildType", s.buildType);
    set("build/verboseBuild", s.verboseBuild);
    set("build/customCmakeArgs", s.customCmakeArgs);
}

Config::SimulationSettings Config::simulationSettings() const {
    SimulationSettings s;
    s.physicsTimestep = get<double>("simulation/physicsTimestep", 0.001);
    s.maxSimulationSteps = get<int>("simulation/maxSimulationSteps", 1000000);
    s.enable3DVisualization = get<bool>("simulation/enable3DVisualization", true);
    s.enablePhysicsDebugDraw = get<bool>("simulation/enablePhysicsDebugDraw", false);
    s.quadcopterConfigPath = get<QString>("simulation/quadcopterConfigPath", QString());
    return s;
}

void Config::setSimulationSettings(const SimulationSettings& s) {
    set("simulation/physicsTimestep", s.physicsTimestep);
    set("simulation/maxSimulationSteps", s.maxSimulationSteps);
    set("simulation/enable3DVisualization", s.enable3DVisualization);
    set("simulation/enablePhysicsDebugDraw", s.enablePhysicsDebugDraw);
    set("simulation/quadcopterConfigPath", s.quadcopterConfigPath);
}

Config::UISettings Config::uiSettings() const {
    UISettings s;
    s.showStatusBar = get<bool>("ui/showStatusBar", true);
    s.showToolBar = get<bool>("ui/showToolBar", true);
    s.theme = get<QString>("ui/theme", QString("system"));
    s.language = get<QString>("ui/language", QString("en"));
    s.windowGeometry = get<QByteArray>("ui/windowGeometry", QByteArray());
    s.windowState = get<QByteArray>("ui/windowState", QByteArray());
    s.recentProjects = get<QStringList>("ui/recentProjects", QStringList());
    s.maxRecentProjects = get<int>("ui/maxRecentProjects", 10);
    return s;
}

void Config::setUISettings(const UISettings& s) {
    set("ui/showStatusBar", s.showStatusBar);
    set("ui/showToolBar", s.showToolBar);
    set("ui/theme", s.theme);
    set("ui/language", s.language);
    set("ui/windowGeometry", s.windowGeometry);
    set("ui/windowState", s.windowState);
    set("ui/recentProjects", s.recentProjects);
    set("ui/maxRecentProjects", s.maxRecentProjects);
}

void Config::sync() {
    if (m_settings && m_dirty) {
        m_settings->sync();
        m_dirty = false;
        LOG_DEBUG("Configuration synced to disk");
    }
}

} // namespace picolab