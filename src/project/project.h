#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonDocument>
#include <memory>

namespace picolab {

class Project : public QObject {
    Q_OBJECT

public:
    enum class Type {
        Empty,
        Executable,
        Library,
        PicoApplication,
        PicoLibrary
    };

    struct Metadata {
        QString name;
        QString displayName;
        QString description;
        QString version = "1.0.0";
        QString author;
        QString license;
        Type type = Type::PicoApplication;
        QDateTime created;
        QDateTime modified;
        QStringList tags;
    };

    struct BuildTarget {
        QString name;
        Type type = Type::Executable;
        QStringList sources;
        QStringList includes;
        QStringList definitions;
        QStringList compileOptions;
        QStringList linkLibraries;
        QString outputName;
    };

    explicit Project(QObject* parent = nullptr);
    ~Project() override;

    // Create new project
    static std::unique_ptr<Project> create(const QString& name, const QString& path, Type type = Type::PicoApplication);

    // Load/save
    bool load(const QString& projectFilePath);
    bool save();
    bool saveAs(const QString& projectFilePath);

    // Metadata
    const Metadata& metadata() const;
    void setMetadata(const Metadata& metadata);
    void setName(const QString& name);
    void setDisplayName(const QString& name);
    void setDescription(const QString& desc);

    // Paths
    QString projectFilePath() const;
    QString projectDir() const;
    QString sourceDir() const;
    QString buildDir() const;
    QString firmwareDir() const;

    // Source files
    QStringList sourceFiles() const;
    bool addSourceFile(const QString& filePath);
    bool removeSourceFile(const QString& filePath);
    bool renameSourceFile(const QString& oldPath, const QString& newPath);

    // Build targets
    QList<BuildTarget> buildTargets() const;
    void addBuildTarget(const BuildTarget& target);
    void removeBuildTarget(const QString& name);
    BuildTarget* findBuildTarget(const QString& name);
    const BuildTarget* findBuildTarget(const QString& name) const;

    // Build configuration
    QString activeBuildTarget() const;
    void setActiveBuildTarget(const QString& name);
    QString buildType() const; // Debug, Release, etc.
    void setBuildType(const QString& type);

    // Pico SDK
    QString picoSdkPath() const;
    void setPicoSdkPath(const QString& path);

    // Modified state
    bool isModified() const;
    void setModified(bool modified);

    // Serialization
    QJsonObject toJson() const;
    bool fromJson(const QJsonObject& obj);

signals:
    void modifiedChanged(bool modified);
    void metadataChanged();
    void sourceFilesChanged();
    void buildTargetsChanged();
    void activeBuildTargetChanged(const QString& name);

private:
    Metadata m_metadata;
    QString m_projectFilePath;
    QStringList m_sourceFiles;
    QList<BuildTarget> m_buildTargets;
    QString m_activeBuildTarget;
    QString m_buildType = "Release";
    QString m_picoSdkPath;
    bool m_modified = false;

    void updateModifiedTime();
    QString relativePath(const QString& absolutePath) const;
    QString absolutePath(const QString& relativePath) const;
};

} // namespace picolab