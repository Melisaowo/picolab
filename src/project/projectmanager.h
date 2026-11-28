#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <memory>
#include "project.h"

namespace picolab {

class ProjectManager : public QObject {
    Q_OBJECT

public:
    explicit ProjectManager(QObject* parent = nullptr);
    ~ProjectManager() override;

    // Project lifecycle
    Project* createProject(const QString& name, const QString& path, Project::Type type = Project::Type::PicoApplication);

    // Wizard-driven creation: creates <path>/<name>/ and generates the
    // selected project template into it before opening the project.
    struct CreateProjectParams {
        QString name;        // project/directory name (required)
        QString path;        // parent directory (required)
        QString displayName; // defaults to name
        QString templateId;  // ProjectTemplate id; empty = no template files
        QString boardType;   // "pico", "pico2", "custom"
        QString sdkPath;     // optional, persisted to config when set
        Project::Type type = Project::Type::PicoApplication;
    };
    Project* createProjectFromWizard(const CreateProjectParams& params);
    bool openProject(const QString& projectFilePath);
    bool closeProject();
    bool saveProject();
    bool saveProjectAs(const QString& projectFilePath);

    // Current project
    Project* currentProject() const;
    bool hasProject() const;

    // Recent projects
    QStringList recentProjects() const;
    void addRecentProject(const QString& projectFilePath);
    void removeRecentProject(const QString& projectFilePath);
    void clearRecentProjects();

    // Templates
    QStringList availableTemplates() const;
    Project::Type templateType(const QString& templateName) const;

signals:
    void projectOpened(Project* project);
    void projectClosed(Project* project);
    void projectSaved(Project* project);
    void currentProjectChanged(Project* project);
    void recentProjectsChanged(const QStringList& projects);
    void errorOccurred(const QString& message);

private:
    std::unique_ptr<Project> m_currentProject;
    QStringList m_recentProjects;
    int m_maxRecentProjects = 10;

    void loadRecentProjects();
    void saveRecentProjects();
};

} // namespace picolab