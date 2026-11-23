#include "projectsettings.h"
#include "project.h"
#include "logger.h"
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>

namespace picolab {

ProjectSettings::ProjectSettings(QObject* parent)
    : QObject(parent) {
}

ProjectSettings::~ProjectSettings() = default;

bool ProjectSettings::loadFromProject(const QString& projectFilePath) {
    QFile file(projectFilePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError) {
        return false;
    }

    QJsonObject obj = doc.object();

    // Toolchain settings
    if (obj.contains("toolchain")) {
        QJsonObject tc = obj["toolchain"].toObject();
        m_toolchain.cmakePath = tc["cmakePath"].toString("cmake");
        m_toolchain.ninjaPath = tc["ninjaPath"].toString("ninja");
        m_toolchain.armGccPath = tc["armGccPath"].toString("arm-none-eabi-gcc");
        m_toolchain.picoSdkPath = tc["picoSdkPath"].toString();
        m_toolchain.buildJobs = tc["buildJobs"].toInt(2);
        m_toolchain.buildType = tc["buildType"].toString("Release");
        m_toolchain.verboseBuild = tc["verboseBuild"].toBool(false);
        QJsonArray args = tc["customCmakeArgs"].toArray();
        m_toolchain.customCmakeArgs.clear();
        for (const QJsonValue& v : args) m_toolchain.customCmakeArgs.append(v.toString());
        m_toolchainOverride = true;
    }

    // Editor settings
    if (obj.contains("editor")) {
        QJsonObject ed = obj["editor"].toObject();
        m_editor.fontSize = ed["fontSize"].toInt(12);
        m_editor.fontFamily = ed["fontFamily"].toString("Monospace");
        m_editor.showLineNumbers = ed["showLineNumbers"].toBool(true);
        m_editor.highlightCurrentLine = ed["highlightCurrentLine"].toBool(true);
        m_editor.tabSize = ed["tabSize"].toInt(4);
        m_editor.useSpacesForTabs = ed["useSpacesForTabs"].toBool(true);
        m_editor.colorScheme = ed["colorScheme"].toString("default");
        m_editorOverride = true;
    }

    // Simulation settings
    if (obj.contains("simulation")) {
        QJsonObject sim = obj["simulation"].toObject();
        m_simulation.physicsTimestep = sim["physicsTimestep"].toDouble(0.001);
        m_simulation.enable3DVisualization = sim["enable3DVisualization"].toBool(true);
        m_simulation.enablePhysicsDebug = sim["enablePhysicsDebug"].toBool(false);
        m_simulation.quadcopterConfig = sim["quadcopterConfig"].toString();
        m_simulationOverride = true;
    }

    return true;
}

bool ProjectSettings::saveToProject(const QString& projectFilePath) const {
    QFile file(projectFilePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError) {
        return false;
    }

    QJsonObject obj = doc.object();

    if (m_toolchainOverride) {
        QJsonObject tc;
        tc["cmakePath"] = m_toolchain.cmakePath;
        tc["ninjaPath"] = m_toolchain.ninjaPath;
        tc["armGccPath"] = m_toolchain.armGccPath;
        tc["picoSdkPath"] = m_toolchain.picoSdkPath;
        tc["buildJobs"] = m_toolchain.buildJobs;
        tc["buildType"] = m_toolchain.buildType;
        tc["verboseBuild"] = m_toolchain.verboseBuild;
        QJsonArray args;
        for (const QString& arg : m_toolchain.customCmakeArgs) args.append(arg);
        tc["customCmakeArgs"] = args;
        obj["toolchain"] = tc;
    } else {
        obj.remove("toolchain");
    }

    if (m_editorOverride) {
        QJsonObject ed;
        ed["fontSize"] = m_editor.fontSize;
        ed["fontFamily"] = m_editor.fontFamily;
        ed["showLineNumbers"] = m_editor.showLineNumbers;
        ed["highlightCurrentLine"] = m_editor.highlightCurrentLine;
        ed["tabSize"] = m_editor.tabSize;
        ed["useSpacesForTabs"] = m_editor.useSpacesForTabs;
        ed["colorScheme"] = m_editor.colorScheme;
        obj["editor"] = ed;
    } else {
        obj.remove("editor");
    }

    if (m_simulationOverride) {
        QJsonObject sim;
        sim["physicsTimestep"] = m_simulation.physicsTimestep;
        sim["enable3DVisualization"] = m_simulation.enable3DVisualization;
        sim["enablePhysicsDebug"] = m_simulation.enablePhysicsDebug;
        sim["quadcopterConfig"] = m_simulation.quadcopterConfig;
        obj["simulation"] = sim;
    } else {
        obj.remove("simulation");
    }

    QJsonDocument newDoc(obj);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        return false;
    }

    file.write(newDoc.toJson(QJsonDocument::Indented));
    file.close();

    return true;
}

const ProjectSettings::ToolchainSettings& ProjectSettings::toolchain() const {
    return m_toolchain;
}

void ProjectSettings::setToolchain(const ToolchainSettings& settings) {
    m_toolchain = settings;
    m_toolchainOverride = true;
    emit toolchainChanged(settings);
}

const ProjectSettings::EditorSettings& ProjectSettings::editor() const {
    return m_editor;
}

void ProjectSettings::setEditor(const EditorSettings& settings) {
    m_editor = settings;
    m_editorOverride = true;
    emit editorChanged(settings);
}

const ProjectSettings::SimulationSettings& ProjectSettings::simulation() const {
    return m_simulation;
}

void ProjectSettings::setSimulation(const SimulationSettings& settings) {
    m_simulation = settings;
    m_simulationOverride = true;
    emit simulationChanged(settings);
}

bool ProjectSettings::hasToolchainOverride() const {
    return m_toolchainOverride;
}

bool ProjectSettings::hasEditorOverride() const {
    return m_editorOverride;
}

bool ProjectSettings::hasSimulationOverride() const {
    return m_simulationOverride;
}

void ProjectSettings::clearToolchainOverride() {
    m_toolchainOverride = false;
    emit toolchainChanged(m_toolchain);
}

void ProjectSettings::clearEditorOverride() {
    m_editorOverride = false;
    emit editorChanged(m_editor);
}

void ProjectSettings::clearSimulationOverride() {
    m_simulationOverride = false;
    emit simulationChanged(m_simulation);
}

} // namespace picolab