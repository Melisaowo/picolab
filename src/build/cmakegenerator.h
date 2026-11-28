#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

namespace picolab {

class CMakeGenerator : public QObject {
    Q_OBJECT

public:
    explicit CMakeGenerator(QObject* parent = nullptr);
    ~CMakeGenerator() override;

    // Generate various CMake files
    static QString generateToolchainFile(const QString& armGccPath, const QString& picoSdkPath);
    static QString generatePicoSdkImport(const QString& picoSdkPath);
    static QString generateCMakePresets(const QString& buildDir, const QString& generator = "Ninja");
    static QString generateCTestConfig();

    // CMake helpers
    static QString quotePath(const QString& path);
    static QString cmakeList(const QStringList& items, int indent = 4);
    static QString cmakeSet(const QString& var, const QString& value);
    static QString cmakeAddDefinition(const QString& def);
    static QString cmakeIncludeDirs(const QStringList& dirs);

signals:
    void fileGenerated(const QString& path);

private:
    static QString toolchainTemplate();
    static QString picoSdkImportTemplate();
    static QString presetsTemplate();
};

} // namespace picolab