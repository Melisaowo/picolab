#include "projectmanager.h"
#include "project.h"
#include "config.h"
#include "logger.h"
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonArray>

namespace picolab {

ProjectManager::ProjectManager(QObject* parent)
    : QObject(parent) {
    loadRecentProjects();
}

ProjectManager::~ProjectManager() {
    closeProject();
}

Project* ProjectManager::createProject(const QString& name, const QString& path, Project::Type type) {
    QDir dir(path);
    if (!dir.exists()) {
        if (!dir.mkpath(".")) {
            emit errorOccurred(QString("Failed to create project directory: %1").arg(path));
            return nullptr;
        }
    }

    auto project = Project::create(name, path, type);

    // Save initial project file
    if (!project->save()) {
        emit errorOccurred("Failed to save project file");
        return nullptr;
    }

    // Set as current project
    m_currentProject = std::move(project);
    addRecentProject(m_currentProject->projectFilePath());

    emit projectOpened(m_currentProject.get());
    emit currentProjectChanged(m_currentProject.get());

    return m_currentProject.get();
}

bool ProjectManager::openProject(const QString& projectFilePath) {
    auto project = std::make_unique<Project>();
    if (!project->load(projectFilePath)) {
        emit errorOccurred(QString("Failed to load project: %1").arg(projectFilePath));
        return false;
    }

    // Close current project if any
    if (m_currentProject) {
        closeProject();
    }

    m_currentProject = std::move(project);
    addRecentProject(m_currentProject->projectFilePath());

    emit projectOpened(m_currentProject.get());
    emit currentProjectChanged(m_currentProject.get());

    return true;
}

bool ProjectManager::closeProject() {
    if (!m_currentProject) return true;

    if (m_currentProject->isModified()) {
        // Should prompt user - for now just save
        if (!m_currentProject->save()) {
            emit errorOccurred("Failed to save project before closing");
            return false;
        }
    }

    emit projectClosed(m_currentProject.get());
    m_currentProject.reset();
    emit currentProjectChanged(nullptr);

    return true;
}

bool ProjectManager::saveProject() {
    if (!m_currentProject) return false;

    if (!m_currentProject->save()) {
        emit errorOccurred("Failed to save project");
        return false;
    }

    emit projectSaved(m_currentProject.get());
    return true;
}

bool ProjectManager::saveProjectAs(const QString& projectFilePath) {
    if (!m_currentProject) return false;

    if (!m_currentProject->saveAs(projectFilePath)) {
        emit errorOccurred(QString("Failed to save project as: %1").arg(projectFilePath));
        return false;
    }

    addRecentProject(projectFilePath);
    emit projectSaved(m_currentProject.get());
    return true;
}

Project* ProjectManager::currentProject() const {
    return m_currentProject.get();
}

bool ProjectManager::hasProject() const {
    return m_currentProject != nullptr;
}

QStringList ProjectManager::recentProjects() const {
    return m_recentProjects;
}

void ProjectManager::addRecentProject(const QString& projectFilePath) {
    m_recentProjects.removeAll(projectFilePath);
    m_recentProjects.prepend(projectFilePath);

    while (m_recentProjects.size() > m_maxRecentProjects) {
        m_recentProjects.removeLast();
    }

    saveRecentProjects();
    emit recentProjectsChanged(m_recentProjects);
}

void ProjectManager::removeRecentProject(const QString& projectFilePath) {
    m_recentProjects.removeAll(projectFilePath);
    saveRecentProjects();
    emit recentProjectsChanged(m_recentProjects);
}

void ProjectManager::clearRecentProjects() {
    m_recentProjects.clear();
    saveRecentProjects();
    emit recentProjectsChanged(m_recentProjects);
}

QStringList ProjectManager::availableTemplates() const {
    return {"Blink LED", "Button Input", "GPIO Output", "PWM", "ADC",
            "I2C", "SPI", "UART", "Timer", "Interrupts",
            "Motor Control", "MPU6050 Sensor"};
}

Project::Type ProjectManager::templateType(const QString& templateName) const {
    Q_UNUSED(templateName);
    return Project::Type::PicoApplication;
}

void ProjectManager::loadRecentProjects() {
    QStringList recent = Config::instance().get<QStringList>("ui/recentProjects", QStringList());
    // Filter out non-existent files
    for (const QString& path : recent) {
        if (QFile::exists(path)) {
            m_recentProjects.append(path);
        }
    }
}

void ProjectManager::saveRecentProjects() {
    Config::instance().set("ui/recentProjects", m_recentProjects);
    Config::instance().sync();
}

} // namespace picolab