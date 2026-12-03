#include "editormanager.h"
#include "editor.h"
#include "editorwidget.h"
#include "config.h"
#include "logger.h"
#include <QFileInfo>
#include <QDir>
#include <QTextCursor>

namespace picolab {

EditorManager::EditorManager(QObject* parent)
    : QObject(parent) {
}

EditorManager::~EditorManager() {
    closeAllEditors();
}

Editor* EditorManager::createEditor() {
    auto editor = std::make_unique<Editor>();
    Editor* ptr = editor.get();
    m_editors.push_back(std::move(editor));

    // Apply current settings
    ptr->applySettings(Config::instance().editorSettings());

    connect(ptr, &Editor::fileOpened, this, [this](const QString& path) {
        addRecentFile(path);
    });

    emit editorCreated(ptr);
    emit editorListChanged();

    if (!m_currentEditor) {
        setCurrentEditor(ptr);
    }

    return ptr;
}

Editor* EditorManager::openFile(const QString& filePath) {
    // Check if already open
    Editor* existing = findEditorByFilePath(filePath);
    if (existing) {
        setCurrentEditor(existing);
        return existing;
    }

    Editor* editor = createEditor();
    if (editor->openFile(filePath)) {
        setCurrentEditor(editor);
        return editor;
    } else {
        closeEditor(editor);
        return nullptr;
    }
}

void EditorManager::closeEditor(Editor* editor) {
    if (!editor) return;

    // Find and remove
    for (auto it = m_editors.begin(); it != m_editors.end(); ++it) {
        if (it->get() == editor) {
            bool wasCurrent = (m_currentEditor == editor);
            auto closingEditor = std::move(*it);
            m_editors.erase(it);

            if (wasCurrent) {
                m_currentEditor = nullptr;
                updateCurrentEditor();
            }

            emit editorClosed(editor);
            emit editorListChanged();
            return;
        }
    }
}

void EditorManager::closeAllEditors() {
    while (!m_editors.empty()) {
        closeEditor(m_editors.back().get());
    }
}

Editor* EditorManager::currentEditor() const {
    return m_currentEditor;
}

void EditorManager::setCurrentEditor(Editor* editor) {
    if (m_currentEditor != editor) {
        m_currentEditor = editor;
        emit currentEditorChanged(editor);
    }
}

QList<Editor*> EditorManager::editors() const {
    QList<Editor*> result;
    for (const auto& editor : m_editors) {
        result.append(editor.get());
    }
    return result;
}

Editor* EditorManager::findEditorByFilePath(const QString& filePath) const {
    QString canonicalPath = QFileInfo(filePath).canonicalFilePath();
    for (const auto& editor : m_editors) {
        if (QFileInfo(editor->filePath()).canonicalFilePath() == canonicalPath) {
            return editor.get();
        }
    }
    return nullptr;
}

QStringList EditorManager::recentFiles() const {
    return m_recentFiles;
}

void EditorManager::addRecentFile(const QString& filePath) {
    QString canonical = QFileInfo(filePath).canonicalFilePath();
    if (canonical.isEmpty()) canonical = filePath;

    m_recentFiles.removeAll(canonical);
    m_recentFiles.prepend(canonical);

    while (m_recentFiles.size() > m_maxRecentFiles) {
        m_recentFiles.removeLast();
    }

    // Update config
    Config::instance().set("ui/recentProjects", m_recentFiles);
    Config::instance().sync();

    emit recentFilesChanged(m_recentFiles);
}

void EditorManager::removeRecentFile(const QString& filePath) {
    m_recentFiles.removeAll(filePath);
    Config::instance().set("ui/recentProjects", m_recentFiles);
    Config::instance().sync();
    emit recentFilesChanged(m_recentFiles);
}

void EditorManager::clearRecentFiles() {
    m_recentFiles.clear();
    Config::instance().set("ui/recentProjects", m_recentFiles);
    Config::instance().sync();
    emit recentFilesChanged(m_recentFiles);
}

void EditorManager::applySettingsToAll(const Config::EditorSettings& settings) {
    for (const auto& editor : m_editors) {
        editor->applySettings(settings);
    }
}

void EditorManager::updateCurrentEditor() {
    if (!m_currentEditor && !m_editors.empty()) {
        setCurrentEditor(m_editors.back().get());
    }
}

void EditorManager::openFileAtLine(const QString& filePath, int line, int column) {
    Editor* editor = openFile(filePath);
    if (editor && editor->widget()) {
        editor->widget()->goToLine(line);
        if (column > 0) {
            QTextCursor cursor = editor->widget()->textCursor();
            cursor.setPosition(cursor.position() + column - 1);
            editor->widget()->setTextCursor(cursor);
        }
        setCurrentEditor(editor);
    }
}

} // namespace picolab
