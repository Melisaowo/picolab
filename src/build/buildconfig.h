#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMap>
#include "project.h"

namespace picolab {

class BuildConfig : public QObject {
    Q_OBJECT

public:
    struct Target {
        QString name;
        enum class Type { Executable, StaticLibrary, SharedLibrary, Interface } type = Type::Executable;
        QStringList sources;
        QStringList headers;
        QStringList includes;
        QStringList definitions;
        QStringList compileOptions;
        QStringList linkLibraries;
        QString outputName;
        QStringList dependencies; // Other target names
    };

    struct Config {
        QString projectName;
        QString projectVersion = "1.0.0";
        QString cmakeMinimumVersion = "3.13";
        QString cStandard = "11";
        QString cxxStandard = "17";
        QString picoSdkPath;
        QStringList defaultIncludes;
        QStringList defaultDefinitions;
        QStringList defaultCompileOptions;
        QList<Target> targets;
    };

    explicit BuildConfig(QObject* parent = nullptr);
    ~BuildConfig() override;

    // Generate CMakeLists.txt content
    QString generateCMakeLists() const;

    // Load from project
    void loadFromProject(const Project* project);

    // Getters/setters
    const Config& config() const;
    void setConfig(const Config& config);

    void addTarget(const Target& target);
    void removeTarget(const QString& name);
    Target* findTarget(const QString& name);
    const Target* findTarget(const QString& name) const;

signals:
    void configChanged();

private:
    Config m_config;
};

} // namespace picolab