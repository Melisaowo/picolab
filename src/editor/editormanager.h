#pragma once

#include <QObject>
#include <QList>
#include <QString>
#include <memory>
#include <vector>
#include "config.h"

namespace picolab {

class Editor;
class TextDocument;

class EditorManager : public QObject {
    Q_OBJECT

public:
    explicit EditorManager(QObject* parent = nullptr);
    ~EditorManager() override;

    // Editor lifecycle
    Editor* createEditor();
    Editor* openFile(const QString& filePath);
    void closeEditor(Editor* editor);
    void closeAllEditors();

    // Current editor
    Editor* currentEditor() const;
    void setCurrentEditor(Editor* editor);

    // Editor list
    QList<Editor*> editors() const;
    Editor* findEditorByFilePath(const QString& filePath) const;

    // Recent files
    QStringList recentFiles() const;
    void addRecentFile(const QString& filePath);
    void removeRecentFile(const QString& filePath);
    void clearRecentFiles();

    // Settings
    void applySettingsToAll(const Config::EditorSettings& settings);

signals:
    void editorCreated(Editor* editor);
    void editorClosed(Editor* editor);
    void currentEditorChanged(Editor* editor);
    void editorListChanged();
    void recentFilesChanged(const QStringList& files);

public slots:
    void openFileAtLine(const QString& filePath, int line, int column);

private:
    std::vector<std::unique_ptr<Editor>> m_editors;
    Editor* m_currentEditor = nullptr;
    QStringList m_recentFiles;
    int m_maxRecentFiles = 10;

    void updateCurrentEditor();
};

} // namespace picolab