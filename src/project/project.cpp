#include "project.h"
#include "paths.h"
#include "logger.h"
#include "config.h"
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QStandardPaths>
#include <QCoreApplication>

namespace picolab {

Project::Project(QObject* parent)
    : QObject(parent) {
}

Project::~Project() = default;

std::unique_ptr<Project> Project::create(const QString& name, const QString& path, Type type) {
    auto project = std::make_unique<Project>();

    project->m_metadata.name = name;
    project->m_metadata.displayName = name;
    project->m_metadata.type = type;
    project->m_metadata.created = QDateTime::currentDateTime();
    project->m_metadata.modified = project->m_metadata.created;

    project->m_projectFilePath = path + "/" + name + ".picolab";
    project->m_buildType = "Release";

    // Default build target
    BuildTarget target;
    target.name = name;
    target.type = type;
    target.outputName = name;
    project->m_buildTargets.append(target);
    project->m_activeBuildTarget = name;

    // Default source files for Pico application
    if (type == Type::PicoApplication || type == Type::Executable) {
        project->addSourceFile("src/main.c");
        project->addSourceFile("CMakeLists.txt");
    }

    project->setModified(true);
    return project;
}

bool Project::load(const QString& projectFilePath) {
    QFile file(projectFilePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        LOG_ERROR_F("Failed to open project file: %s", qPrintable(projectFilePath));
        return false;
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError) {
        LOG_ERROR_F("Failed to parse project file: %s", qPrintable(error.errorString()));
        return false;
    }

    if (!fromJson(doc.object())) {
        return false;
    }

    m_projectFilePath = projectFilePath;
    setModified(false);
    return true;
}

bool Project::save() {
    if (m_projectFilePath.isEmpty()) {
        return false;
    }
    return saveAs(m_projectFilePath);
}

bool Project::saveAs(const QString& projectFilePath) {
    QJsonObject obj = toJson();
    QJsonDocument doc(obj);

    QFile file(projectFilePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        LOG_ERROR_F("Failed to open project file for writing: %s", qPrintable(projectFilePath));
        return false;
    }

    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();

    m_projectFilePath = projectFilePath;
    setModified(false);
    return true;
}

const Project::Metadata& Project::metadata() const {
    return m_metadata;
}

void Project::setMetadata(const Metadata& metadata) {
    m_metadata = metadata;
    updateModifiedTime();
    emit metadataChanged();
}

void Project::setName(const QString& name) {
    if (m_metadata.name != name) {
        m_metadata.name = name;
        updateModifiedTime();
        emit metadataChanged();
    }
}

void Project::setDisplayName(const QString& name) {
    if (m_metadata.displayName != name) {
        m_metadata.displayName = name;
        updateModifiedTime();
        emit metadataChanged();
    }
}

void Project::setDescription(const QString& desc) {
    if (m_metadata.description != desc) {
        m_metadata.description = desc;
        updateModifiedTime();
        emit metadataChanged();
    }
}

QString Project::projectFilePath() const {
    return m_projectFilePath;
}

QString Project::projectDir() const {
    if (m_projectFilePath.isEmpty()) return QString();
    return QFileInfo(m_projectFilePath).absolutePath();
}

QString Project::sourceDir() const {
    return projectDir() + "/src";
}

QString Project::buildDir() const {
    return Paths::projectBuildDir(m_metadata.name);
}

QString Project::firmwareDir() const {
    return Paths::firmwareOutputDir(m_metadata.name);
}

QStringList Project::sourceFiles() const {
    return m_sourceFiles;
}

bool Project::addSourceFile(const QString& filePath) {
    QString relPath = relativePath(filePath);
    // If the path is already relative (not absolute), use it as-is
    if (!QDir::isAbsolutePath(filePath)) {
        relPath = filePath;
    }
    if (!m_sourceFiles.contains(relPath)) {
        m_sourceFiles.append(relPath);
        setModified(true);
        emit sourceFilesChanged();
        return true;
    }
    return false;
}

bool Project::removeSourceFile(const QString& filePath) {
    QString relPath = relativePath(filePath);
    // If the path is already relative (not absolute), use it as-is
    if (!QDir::isAbsolutePath(filePath)) {
        relPath = filePath;
    }
    if (m_sourceFiles.removeAll(relPath) > 0) {
        setModified(true);
        emit sourceFilesChanged();
        return true;
    }
    return false;
}

bool Project::renameSourceFile(const QString& oldPath, const QString& newPath) {
    QString oldRel = relativePath(oldPath);
    QString newRel = relativePath(newPath);
    // If paths are already relative (not absolute), use them as-is
    if (!QDir::isAbsolutePath(oldPath)) {
        oldRel = oldPath;
    }
    if (!QDir::isAbsolutePath(newPath)) {
        newRel = newPath;
    }

    int index = m_sourceFiles.indexOf(oldRel);
    if (index >= 0) {
        m_sourceFiles[index] = newRel;
        setModified(true);
        emit sourceFilesChanged();
        return true;
    }
    return false;
}

QList<Project::BuildTarget> Project::buildTargets() const {
    return m_buildTargets;
}

void Project::addBuildTarget(const BuildTarget& target) {
    m_buildTargets.append(target);
    if (m_activeBuildTarget.isEmpty()) {
        m_activeBuildTarget = target.name;
    }
    setModified(true);
    emit buildTargetsChanged();
}

void Project::removeBuildTarget(const QString& name) {
    for (int i = 0; i < m_buildTargets.size(); ++i) {
        if (m_buildTargets[i].name == name) {
            m_buildTargets.removeAt(i);
            if (m_activeBuildTarget == name) {
                m_activeBuildTarget.clear();
                if (!m_buildTargets.isEmpty()) {
                    m_activeBuildTarget = m_buildTargets.first().name;
                }
            }
            setModified(true);
            emit buildTargetsChanged();
            return;
        }
    }
}

Project::BuildTarget* Project::findBuildTarget(const QString& name) {
    for (BuildTarget& target : m_buildTargets) {
        if (target.name == name) return &target;
    }
    return nullptr;
}

const Project::BuildTarget* Project::findBuildTarget(const QString& name) const {
    for (const BuildTarget& target : m_buildTargets) {
        if (target.name == name) return &target;
    }
    return nullptr;
}

QString Project::activeBuildTarget() const {
    return m_activeBuildTarget;
}

void Project::setActiveBuildTarget(const QString& name) {
    if (m_activeBuildTarget != name) {
        m_activeBuildTarget = name;
        setModified(true);
        emit activeBuildTargetChanged(name);
    }
}

QString Project::buildType() const {
    return m_buildType;
}

void Project::setBuildType(const QString& type) {
    if (m_buildType != type) {
        m_buildType = type;
        setModified(true);
    }
}

QString Project::picoSdkPath() const {
    if (!m_picoSdkPath.isEmpty()) return m_picoSdkPath;
    return Config::instance().buildSettings().picoSdkPath;
}

void Project::setPicoSdkPath(const QString& path) {
    m_picoSdkPath = path;
    setModified(true);
}

bool Project::isModified() const {
    return m_modified;
}

void Project::setModified(bool modified) {
    if (m_modified != modified) {
        m_modified = modified;
        emit modifiedChanged(modified);
    }
}

QJsonObject Project::toJson() const {
    QJsonObject obj;

    // Metadata
    QJsonObject meta;
    meta["name"] = m_metadata.name;
    meta["displayName"] = m_metadata.displayName;
    meta["description"] = m_metadata.description;
    meta["version"] = m_metadata.version;
    meta["author"] = m_metadata.author;
    meta["license"] = m_metadata.license;
    meta["type"] = static_cast<int>(m_metadata.type);
    meta["created"] = m_metadata.created.toString(Qt::ISODate);
    meta["modified"] = m_metadata.modified.toString(Qt::ISODate);
    QJsonArray tagsArray;
    for (const QString& tag : m_metadata.tags) tagsArray.append(tag);
    meta["tags"] = tagsArray;
    obj["metadata"] = meta;

    // Project file path
    obj["projectFilePath"] = m_projectFilePath;

    // Source files
    QJsonArray sourcesArray;
    for (const QString& src : m_sourceFiles) sourcesArray.append(src);
    obj["sourceFiles"] = sourcesArray;

    // Build targets
    QJsonArray targetsArray;
    for (const BuildTarget& target : m_buildTargets) {
        QJsonObject t;
        t["name"] = target.name;
        t["type"] = static_cast<int>(target.type);
        QJsonArray srcsArray;
        for (const QString& src : target.sources) srcsArray.append(src);
        t["sources"] = srcsArray;
        QJsonArray incsArray;
        for (const QString& inc : target.includes) incsArray.append(inc);
        t["includes"] = incsArray;
        QJsonArray defsArray;
        for (const QString& def : target.definitions) defsArray.append(def);
        t["definitions"] = defsArray;
        QJsonArray optsArray;
        for (const QString& opt : target.compileOptions) optsArray.append(opt);
        t["compileOptions"] = optsArray;
        QJsonArray libsArray;
        for (const QString& lib : target.linkLibraries) libsArray.append(lib);
        t["linkLibraries"] = libsArray;
        t["outputName"] = target.outputName;
        targetsArray.append(t);
    }
    obj["buildTargets"] = targetsArray;

    // Active build target
    obj["activeBuildTarget"] = m_activeBuildTarget;

    // Build type
    obj["buildType"] = m_buildType;

    // Pico SDK path
    obj["picoSdkPath"] = m_picoSdkPath;

    return obj;
}

bool Project::fromJson(const QJsonObject& obj) {
    // Metadata
    QJsonObject meta = obj["metadata"].toObject();
    m_metadata.name = meta["name"].toString();
    m_metadata.displayName = meta["displayName"].toString();
    m_metadata.description = meta["description"].toString();
    m_metadata.version = meta["version"].toString();
    m_metadata.author = meta["author"].toString();
    m_metadata.license = meta["license"].toString();
    m_metadata.type = static_cast<Type>(meta["type"].toInt(0));
    m_metadata.created = QDateTime::fromString(meta["created"].toString(), Qt::ISODate);
    m_metadata.modified = QDateTime::fromString(meta["modified"].toString(), Qt::ISODate);
    QJsonArray tagsArray = meta["tags"].toArray();
    for (const QJsonValue& v : tagsArray) m_metadata.tags.append(v.toString());

    // Project file path
    m_projectFilePath = obj["projectFilePath"].toString();

    // Source files
    m_sourceFiles.clear();
    QJsonArray sourcesArray = obj["sourceFiles"].toArray();
    for (const QJsonValue& v : sourcesArray) m_sourceFiles.append(v.toString());

    // Build targets
    m_buildTargets.clear();
    QJsonArray targetsArray = obj["buildTargets"].toArray();
    for (const QJsonValue& v : targetsArray) {
        QJsonObject t = v.toObject();
        BuildTarget target;
        target.name = t["name"].toString();
        target.type = static_cast<Type>(t["type"].toInt(0));
        QJsonArray srcsArray = t["sources"].toArray();
        for (const QJsonValue& s : srcsArray) target.sources.append(s.toString());
        QJsonArray incsArray = t["includes"].toArray();
        for (const QJsonValue& s : incsArray) target.includes.append(s.toString());
        QJsonArray defsArray = t["definitions"].toArray();
        for (const QJsonValue& s : defsArray) target.definitions.append(s.toString());
        QJsonArray optsArray = t["compileOptions"].toArray();
        for (const QJsonValue& s : optsArray) target.compileOptions.append(s.toString());
        QJsonArray libsArray = t["linkLibraries"].toArray();
        for (const QJsonValue& s : libsArray) target.linkLibraries.append(s.toString());
        target.outputName = t["outputName"].toString();
        m_buildTargets.append(target);
    }

    // Active build target
    m_activeBuildTarget = obj["activeBuildTarget"].toString();

    // Build type
    m_buildType = obj["buildType"].toString("Release");

    // Pico SDK path
    m_picoSdkPath = obj["picoSdkPath"].toString();

    return true;
}

void Project::updateModifiedTime() {
    m_metadata.modified = QDateTime::currentDateTime();
    setModified(true);
}

QString Project::relativePath(const QString& absolutePath) const {
    QString projDir = projectDir();
    if (projDir.isEmpty()) return absolutePath;
    return QDir(projDir).relativeFilePath(absolutePath);
}

QString Project::absolutePath(const QString& relativePath) const {
    QString projDir = projectDir();
    if (projDir.isEmpty()) return relativePath;
    return QDir(projDir).absoluteFilePath(relativePath);
}

} // namespace picolab