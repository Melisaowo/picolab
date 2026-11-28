#pragma once

#include <QPlainTextEdit>
#include <QCompleter>
#include <QWidget>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QAction>
#include <QTextCursor>
#include <QTextBlock>
#include <QColor>
#include <QFont>
#include <QMargins>
#include <QInputDialog>
#include <QGuiApplication>
#include <QStyleHints>

namespace picolab {

class LineNumberArea;
class SyntaxHighlighter;

class EditorWidget : public QPlainTextEdit {
    Q_OBJECT

public:
    explicit EditorWidget(QWidget* parent = nullptr);
    ~EditorWidget() override;

    // Line number area
    LineNumberArea* lineNumberArea() const;

    // Settings
    void setShowLineNumbers(bool show);
    bool showLineNumbers() const;

    void setHighlightCurrentLine(bool highlight);
    bool highlightCurrentLine() const;

    void setShowWhitespace(bool show);
    bool showWhitespace() const;

    void setFontSize(int size);
    int fontSize() const;

    void setFontFamily(const QString& family);
    QString fontFamily() const;

    void setTabSize(int size);
    int tabSize() const;

    void setUseSpacesForTabs(bool useSpaces);
    bool useSpacesForTabs() const;

    void setAutoIndent(bool enabled);
    bool autoIndent() const;

    void setBraceMatching(bool enabled);
    bool braceMatching() const;

    void setColorScheme(const QString& scheme);
    QString colorScheme() const;

    // Basic autocomplete (spec 10.1)
    void setCompleter(QCompleter* completer);
    QCompleter* completer() const;

    // Syntax highlighter
    SyntaxHighlighter* syntaxHighlighter() const;
    void setSyntaxHighlighter(SyntaxHighlighter* highlighter);

    // Line/column info
    int currentLine() const;
    int currentColumn() const;
    int lineCount() const;

    // Text operations
    void selectLine(int line);
    void goToLine(int line);
    QString textAtLine(int line) const;

    // Whitespace visualization
    void updateWhitespaceVisualization();

    // Brace matching
    void highlightMatchingBrace();

public slots:
    // Show the completion popup for the word under the cursor
    void triggerCompletion();
    // Format the document with clang-format (false if unavailable)
    bool formatDocument();

signals:
    void lineNumberAreaWidthChanged(int width);
    void cursorPositionChanged(int line, int column);
    void modificationChanged(bool modified);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool focusNextPrevChild(bool next) override;
    void wheelEvent(QWheelEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

public:
    void lineNumberAreaPaintEvent(QPaintEvent* event);
    int lineNumberAreaWidth() const;

private slots:
    void onBlockCountChanged(int newBlockCount);
    void onUpdateRequest(const QRect& rect, int dy);
    void onCursorPositionChanged();
    void onModificationChanged(bool modified);
    void insertCompletion(const QString& completion);

private:
    void initSettings();
    void setupConnections();
    void updateLineNumberAreaWidth();
    void highlightCurrentLine();
    void applyColorScheme();
    QMenu* createStandardContextMenu();
    QString textUnderCursor() const;

    QCompleter* m_completer = nullptr;

    LineNumberArea* m_lineNumberArea = nullptr;
    SyntaxHighlighter* m_syntaxHighlighter = nullptr;
    QList<QAction*> m_standardActions;

    // Settings
    bool m_showLineNumbers = true;
    bool m_highlightCurrentLine = true;
    bool m_showWhitespace = false;
    bool m_autoIndent = true;
    bool m_braceMatching = true;
    int m_tabSize = 4;
    bool m_useSpacesForTabs = true;
    int m_fontSize = 12;
    QString m_fontFamily = "Monospace";
    QString m_colorScheme = "default";
};

class LineNumberArea : public QWidget {
public:
    explicit LineNumberArea(EditorWidget* editor);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    EditorWidget* m_editor;
};

} // namespace picolab