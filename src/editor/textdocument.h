#pragma once

#include <QObject>
#include <QString>
#include <QFileInfo>
#include <QDateTime>
#include <memory>

namespace picolab {

class TextDocument : public QObject {
    Q_OBJECT

public:
    explicit TextDocument(QObject* parent = nullptr);
    ~TextDocument() override;

    // Document state
    bool isModified() const;
    void setModified(bool modified);

    bool isReadOnly() const;
    void setReadOnly(bool readOnly);

    // File info
    QString filePath() const;
    void setFilePath(const QString& path);
    QFileInfo fileInfo() const;

    // Content
    QString text() const;
    void setText(const QString& text);
    QString textAtLine(int line) const;
    int lineCount() const;
    int lineLength(int line) const;

    // Encoding
    QString encoding() const;
    void setEncoding(const QString& encoding);

    // Line endings
    enum class LineEnding { LF, CRLF, CR };
    LineEnding lineEnding() const;
    void setLineEnding(LineEnding ending);

    // Undo/redo
    bool isUndoAvailable() const;
    bool isRedoAvailable() const;
    void undo();
    void redo();

    // Search
    struct SearchResult {
        int line = -1;
        int column = -1;
        int length = 0;
    };
    QList<SearchResult> findAll(const QString& text, bool caseSensitive = true, bool wholeWord = false) const;
    SearchResult findNext(const QString& text, int fromLine, int fromColumn, bool caseSensitive = true, bool wholeWord = false) const;
    SearchResult findPrevious(const QString& text, int fromLine, int fromColumn, bool caseSensitive = true, bool wholeWord = false) const;

    // Replace
    int replaceAll(const QString& findText, const QString& replaceText, bool caseSensitive = true, bool wholeWord = false);

    // Dirty tracking
    void markClean();
    bool isClean() const;

signals:
    void modifiedChanged(bool modified);
    void filePathChanged(const QString& filePath);
    void readOnlyChanged(bool readOnly);
    void encodingChanged(const QString& encoding);
    void lineEndingChanged(LineEnding ending);
    void contentChanged();
    void undoAvailableChanged(bool available);
    void redoAvailableChanged(bool available);

private:
    QString m_filePath;
    QString m_text;
    QString m_encoding = "UTF-8";
    LineEnding m_lineEnding = LineEnding::LF;
    bool m_modified = false;
    bool m_readOnly = false;
    bool m_clean = true;
};

} // namespace picolab