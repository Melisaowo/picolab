#include "projectmanager.h"
#include "project.h"
#include "projecttemplate.h"
#include "config.h"
#include "logger.h"
#include <QFile>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonObject>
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

Project* ProjectManager::createProjectFromWizard(const CreateProjectParams& params) {
    if (params.name.trimmed().isEmpty() || params.path.trimmed().isEmpty()) {
        emit errorOccurred("Project name and location are required");
        return nullptr;
    }

    const QString projectDir = params.path + "/" + params.name;

    // Resolve the template first so an unknown id leaves nothing behind
    std::unique_ptr<ProjectTemplate> selected;
    if (!params.templateId.isEmpty()) {
        auto templates = ProjectTemplate::builtInTemplates();
        for (auto& tmpl : templates) {
            if (tmpl->info().id == params.templateId) {
                selected = std::move(tmpl);
                break;
            }
        }
        if (!selected) {
            emit errorOccurred(QString("Unknown project template: %1").arg(params.templateId));
            return nullptr;
        }
    }

    QDir dir(projectDir);
    if (!dir.exists() && !dir.mkpath(".")) {
        emit errorOccurred(QString("Failed to create project directory: %1").arg(projectDir));
        return nullptr;
    }

    // Generate template files (CMakeLists.txt, sources, ...) if requested
    if (selected) {
        QJsonObject variables;
        variables["DISPLAY_NAME"] = params.displayName.isEmpty() ? params.name : params.displayName;
        variables["BOARD_TYPE"] = params.boardType;
        variables["SDK_PATH"] = params.sdkPath;
        if (!selected->generate(projectDir, params.name, &variables)) {
            emit errorOccurred(QString("Failed to generate template '%1'").arg(params.templateId));
            return nullptr;
        }
        LOG_INFO_F("Generated template '%s' into %s", qPrintable(params.templateId), qPrintable(projectDir));
    }

    auto project = Project::create(params.name, projectDir, params.type);
    if (!project) {
        emit errorOccurred("Failed to create project");
        return nullptr;
    }

    if (!params.displayName.isEmpty()) {
        project->setDisplayName(params.displayName);
    }
    if (!params.boardType.isEmpty()) {
        project->setDescription(QString("Target board: %1").arg(params.boardType));
    }

    // Register generated sources with the default build target
    const QStringList patterns = {"*.c", "*.cpp", "*.S", "*.s"};
    QDirIterator it(projectDir, patterns, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QString filePath = it.next();
        // Skip anything inside a build directory
        if (!filePath.contains("/build/")) {
            project->addSourceFile(filePath);
        }
    }

    if (!project->save()) {
        emit errorOccurred("Failed to save project file");
        return nullptr;
    }

    // Remember the SDK path chosen in the wizard
    if (!params.sdkPath.trimmed().isEmpty()) {
        Config::BuildSettings bs = Config::instance().buildSettings();
        bs.picoSdkPath = params.sdkPath.trimmed();
        Config::instance().setBuildSettings(bs);
        Config::instance().sync();
    }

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
