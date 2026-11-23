#pragma once

#include <QObject>
#include <QString>
#include <QFileInfo>
#include <memory>
#include "config.h"

namespace picolab {

class EditorWidget;
class TextDocument;

class Editor : public QObject {
    Q_OBJECT

public:
    explicit Editor(QObject* parent = nullptr);
    ~Editor() override;

    // File operations
    bool openFile(const QString& filePath);
    bool saveFile();
    bool saveFileAs(const QString& filePath);
    bool closeFile();

    // Internal file operations
    bool saveToFile(const QString& filePath);

    // Document access
    TextDocument* document() const;
    EditorWidget* widget() const;

    // State
    QString filePath() const;
    bool isModified() const;
    bool isReadOnly() const;
    void setReadOnly(bool readOnly);

    // Editor settings
    void applySettings(const Config::EditorSettings& settings);

signals:
    void fileOpened(const QString& filePath);
    void fileSaved(const QString& filePath);
    void fileClosed(const QString& filePath);
    void modifiedChanged(bool modified);
    void cursorPositionChanged(int line, int column);
    void statusMessage(const QString& message, int timeoutMs = 0);

private:
    std::unique_ptr<EditorWidget> m_widget;
    std::unique_ptr<TextDocument> m_document;
    QString m_filePath;
    bool m_readOnly = false;

    void setupConnections();
};

} // namespace picolab