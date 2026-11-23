#pragma once

#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <memory>
#include <vector>

namespace picolab {

class ProjectTemplate {
public:
    struct FileTemplate {
        QString path;
        QString content;
        bool executable = false;
    };

    struct TemplateInfo {
        QString id;
        QString name;
        QString description;
        QString category;
        QStringList tags;
        QString iconPath;
    };

    explicit ProjectTemplate(const TemplateInfo& info);
    ~ProjectTemplate() = default;

    const TemplateInfo& info() const;

    void addFile(const FileTemplate& file);
    const QList<FileTemplate>& files() const;

    // Generate project from template
    bool generate(const QString& projectDir, const QString& projectName, QJsonObject* variables = nullptr) const;

    // Variable substitution
    QString substituteVariables(const QString& text, const QJsonObject& variables) const;

    // Built-in templates
    static std::vector<std::unique_ptr<ProjectTemplate>> builtInTemplates();

private:
    TemplateInfo m_info;
    QList<FileTemplate> m_files;
};

} // namespace picolab