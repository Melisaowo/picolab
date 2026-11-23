#include "editorwidget.h"
#include "syntaxhighlighter.h"
#include "config.h"
#include "logger.h"
#include <QPainter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QScrollBar>
#include <QFontMetrics>
#include <QColor>
#include <QPalette>
#include <QApplication>
#include <QClipboard>
#include <QMenu>
#include <QAction>
#include <QKeySequence>
#include <QWheelEvent>
#include <QContextMenuEvent>
#include <QFocusEvent>
#include <QRegularExpression>

namespace picolab {

// LineNumberArea implementation
LineNumberArea::LineNumberArea(EditorWidget* editor)
    : QWidget(editor), m_editor(editor) {
}

QSize LineNumberArea::sizeHint() const {
    return QSize(m_editor->lineNumberAreaWidth(), 0);
}

void LineNumberArea::paintEvent(QPaintEvent* event) {
    m_editor->lineNumberAreaPaintEvent(event);
}

// EditorWidget implementation
EditorWidget::EditorWidget(QWidget* parent)
    : QPlainTextEdit(parent) {
    m_lineNumberArea = new LineNumberArea(this);

    initSettings();
    setupConnections();

    // Connect document signals
    connect(document(), &QTextDocument::modificationChanged,
            this, &EditorWidget::onModificationChanged);
    connect(document(), &QTextDocument::blockCountChanged,
            this, &EditorWidget::onBlockCountChanged);

    // Initial setup
    updateLineNumberAreaWidth();
    highlightCurrentLine();
    applyColorScheme();
}

EditorWidget::~EditorWidget() {
    delete m_lineNumberArea;
}

void EditorWidget::initSettings() {
    // Default font
    QFont font(m_fontFamily, m_fontSize);
    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);
    setFont(font);

    // Tab behavior
    setTabStopDistance(QFontMetricsF(font).horizontalAdvance(' ') * m_tabSize);

    // Line wrapping
    setLineWrapMode(QPlainTextEdit::NoWrap);

    // Undo/redo
    setUndoRedoEnabled(true);

    // Context menu
    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &QWidget::customContextMenuRequested,
            this, &EditorWidget::createStandardContextMenu);
}

void EditorWidget::setupConnections() {
    connect(this, &QPlainTextEdit::updateRequest,
            this, &EditorWidget::onUpdateRequest);
    connect(this, &QPlainTextEdit::cursorPositionChanged,
            this, &EditorWidget::onCursorPositionChanged);
}

int EditorWidget::lineNumberAreaWidth() const {
    if (!m_showLineNumbers) return 0;

    int digits = 1;
    int max = qMax(1, blockCount());
    while (max >= 10) {
        max /= 10;
        ++digits;
    }

    int space = 10 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * digits;
    return space;
}

void EditorWidget::updateLineNumberAreaWidth() {
    int width = lineNumberAreaWidth();
    setViewportMargins(width, 0, 0, 0);
    emit lineNumberAreaWidthChanged(width);
}

void EditorWidget::onBlockCountChanged(int newBlockCount) {
    Q_UNUSED(newBlockCount);
    updateLineNumberAreaWidth();
}

void EditorWidget::onUpdateRequest(const QRect& rect, int dy) {
    if (dy != 0) {
        m_lineNumberArea->scroll(0, dy);
    } else {
        m_lineNumberArea->update(0, rect.y(), m_lineNumberArea->width(), rect.height());
    }

    if (rect.contains(viewport()->rect())) {
        updateLineNumberAreaWidth();
    }
}

void EditorWidget::onCursorPositionChanged() {
    int line = currentLine();
    int column = currentColumn();
    emit cursorPositionChanged(line, column);

    if (m_highlightCurrentLine) {
        highlightCurrentLine();
    }

    if (m_braceMatching) {
        highlightMatchingBrace();
    }
}

void EditorWidget::onModificationChanged(bool modified) {
    emit modificationChanged(modified);
}

void EditorWidget::paintEvent(QPaintEvent* event) {
    QPlainTextEdit::paintEvent(event);

    // Draw line numbers
    if (m_showLineNumbers) {
        QPainter painter(m_lineNumberArea);
        painter.fillRect(event->rect(), palette().alternateBase());

        QTextBlock block = firstVisibleBlock();
        int blockNumber = block.blockNumber();
        int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
        int bottom = top + qRound(blockBoundingRect(block).height());

        while (block.isValid() && top <= event->rect().bottom()) {
            if (block.isVisible() && bottom >= event->rect().top()) {
                QString number = QString::number(blockNumber + 1);
                painter.setPen(palette().color(QPalette::Text).lighter(150));
                painter.drawText(0, top, m_lineNumberArea->width() - 5,
                               fontMetrics().height(),
                               Qt::AlignRight, number);
            }

            block = block.next();
            top = bottom;
            bottom = top + qRound(blockBoundingRect(block).height());
            ++blockNumber;
        }
    }
}

void EditorWidget::resizeEvent(QResizeEvent* event) {
    QPlainTextEdit::resizeEvent(event);

    QRect cr = contentsRect();
    m_lineNumberArea->setGeometry(QRect(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height()));
}

void EditorWidget::keyPressEvent(QKeyEvent* event) {
    // Handle tab key
    if (event->key() == Qt::Key_Tab && !event->modifiers().testFlag(Qt::ControlModifier)) {
        if (m_useSpacesForTabs) {
            insertPlainText(QString(m_tabSize, ' '));
        } else {
            insertPlainText("\t");
        }
        event->accept();
        return;
    }

    // Handle backspace for space-based tabs
    if (event->key() == Qt::Key_Backspace && m_useSpacesForTabs && !textCursor().hasSelection()) {
        QTextCursor cursor = textCursor();
        int pos = cursor.positionInBlock();
        if (pos > 0 && pos % m_tabSize == 0) {
            // Check if previous chars are spaces
            QString text = cursor.block().text();
            bool allSpaces = true;
            for (int i = pos - m_tabSize; i < pos; ++i) {
                if (i < 0 || text[i] != ' ') {
                    allSpaces = false;
                    break;
                }
            }
            if (allSpaces) {
                cursor.setPosition(cursor.position() - m_tabSize, QTextCursor::KeepAnchor);
                cursor.removeSelectedText();
                setTextCursor(cursor);
                event->accept();
                return;
            }
        }
    }

    // Auto-indent on Enter
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (m_autoIndent) {
            QTextCursor cursor = textCursor();
            QString currentLineText = cursor.block().text();
            int indent = 0;
            for (QChar ch : currentLineText) {
                if (ch == ' ' || ch == '\t') {
                    indent++;
                } else {
                    break;
                }
            }
            QPlainTextEdit::keyPressEvent(event);
            if (indent > 0) {
                insertPlainText(currentLineText.left(indent));
            }
            event->accept();
            return;
        }
    }

    QPlainTextEdit::keyPressEvent(event);
}

void EditorWidget::wheelEvent(QWheelEvent* event) {
    if (event->modifiers() & Qt::ControlModifier) {
        // Zoom with Ctrl+Wheel
        int delta = event->angleDelta().y();
        if (delta > 0) {
            zoomIn(1);
        } else {
            zoomOut(1);
        }
        event->accept();
    } else {
        QPlainTextEdit::wheelEvent(event);
    }
}

void EditorWidget::contextMenuEvent(QContextMenuEvent* event) {
    QMenu* menu = createStandardContextMenu();
    menu->exec(event->globalPos());
    delete menu;
}

void EditorWidget::focusInEvent(QFocusEvent* event) {
    QPlainTextEdit::focusInEvent(event);
    highlightCurrentLine();
}

void EditorWidget::focusOutEvent(QFocusEvent* event) {
    QPlainTextEdit::focusOutEvent(event);
    highlightCurrentLine();
}

void EditorWidget::highlightCurrentLine() {
    QList<QTextEdit::ExtraSelection> extraSelections;

    if (m_highlightCurrentLine && !isReadOnly()) {
        QTextEdit::ExtraSelection selection;
        QColor lineColor = palette().color(QPalette::Highlight).lighter(180);
        selection.format.setBackground(lineColor);
        selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        selection.cursor = textCursor();
        selection.cursor.clearSelection();
        extraSelections.append(selection);
    }

    setExtraSelections(extraSelections);
}

void EditorWidget::highlightMatchingBrace() {
    QTextCursor cursor = textCursor();
    int pos = cursor.position();

    QChar charAtCursor = document()->characterAt(pos);
    QChar charBeforeCursor = document()->characterAt(pos - 1);

    QTextCursor matchCursor;
    QChar openChar, closeChar;
    int direction = 0;

    if (charAtCursor == '(' || charAtCursor == '[' || charAtCursor == '{') {
        openChar = charAtCursor;
        closeChar = (openChar == '(') ? ')' : (openChar == '[') ? ']' : '}';
        direction = 1;
        matchCursor = cursor;
    } else if (charBeforeCursor == ')' || charBeforeCursor == ']' || charBeforeCursor == '}') {
        closeChar = charBeforeCursor;
        openChar = (closeChar == ')') ? '(' : (closeChar == ']') ? '[' : '{';
        direction = -1;
        matchCursor = cursor;
        matchCursor.setPosition(pos - 1);
    } else {
        return;
    }

    int depth = 1;
    QTextDocument* doc = document();
    int startPos = matchCursor.position();
    int endPos = direction > 0 ? doc->characterCount() : 0;

    for (int i = startPos + direction; direction > 0 ? i < endPos : i > endPos; i += direction) {
        QChar ch = doc->characterAt(i);
        if (ch == openChar) {
            depth++;
        } else if (ch == closeChar) {
            depth--;
            if (depth == 0) {
                QList<QTextEdit::ExtraSelection> selections = extraSelections();
                QTextEdit::ExtraSelection selection;
                QColor braceColor = palette().color(QPalette::Highlight);
                selection.format.setBackground(braceColor);
                selection.format.setForeground(Qt::white);
                selection.cursor = QTextCursor(doc);
                selection.cursor.setPosition(i);
                selection.cursor.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor);
                selections.append(selection);

                selection.cursor = QTextCursor(doc);
                selection.cursor.setPosition(matchCursor.position());
                selection.cursor.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor);
                selections.append(selection);

                setExtraSelections(selections);
                return;
            }
        }
    }
}

void EditorWidget::applyColorScheme() {
    QPalette p = palette();

    if (m_colorScheme == "dark" || (m_colorScheme == "system" &&
        QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark)) {
        // Dark theme
        p.setColor(QPalette::Base, QColor(30, 30, 30));
        p.setColor(QPalette::Text, QColor(220, 220, 220));
        p.setColor(QPalette::Highlight, QColor(60, 100, 160));
        p.setColor(QPalette::HighlightedText, Qt::white);
        p.setColor(QPalette::AlternateBase, QColor(40, 40, 40));
    } else {
        // Light theme
        p.setColor(QPalette::Base, Qt::white);
        p.setColor(QPalette::Text, Qt::black);
        p.setColor(QPalette::Highlight, QColor(0, 100, 200));
        p.setColor(QPalette::HighlightedText, Qt::white);
        p.setColor(QPalette::AlternateBase, QColor(240, 240, 240));
    }

    setPalette(p);

    // Update line number area
    m_lineNumberArea->update();
}

QMenu* EditorWidget::createStandardContextMenu() {
    QMenu* menu = QPlainTextEdit::createStandardContextMenu();

    // Add custom actions
    menu->addSeparator();

    QAction* gotoAction = menu->addAction("Go to Line...", this, [this]() {
        bool ok;
        int line = QInputDialog::getInt(this, "Go to Line", "Line number:",
                                        currentLine(), 1, lineCount(), 1, &ok);
        if (ok) goToLine(line);
    });
    gotoAction->setShortcut(QKeySequence::StandardKey::Find);

    return menu;
}

// Settings accessors
void EditorWidget::setShowLineNumbers(bool show) {
    m_showLineNumbers = show;
    updateLineNumberAreaWidth();
    m_lineNumberArea->setVisible(show);
}

bool EditorWidget::showLineNumbers() const { return m_showLineNumbers; }

void EditorWidget::setHighlightCurrentLine(bool highlight) {
    m_highlightCurrentLine = highlight;
    highlightCurrentLine();
}

bool EditorWidget::highlightCurrentLine() const { return m_highlightCurrentLine; }

void EditorWidget::setShowWhitespace(bool show) {
    m_showWhitespace = show;
    updateWhitespaceVisualization();
}

bool EditorWidget::showWhitespace() const { return m_showWhitespace; }

void EditorWidget::setFontSize(int size) {
    m_fontSize = qBound(6, size, 72);
    QFont font = this->font();
    font.setPointSize(m_fontSize);
    setFont(font);
    setTabStopDistance(QFontMetricsF(font).horizontalAdvance(' ') * m_tabSize);
}

int EditorWidget::fontSize() const { return m_fontSize; }

void EditorWidget::setFontFamily(const QString& family) {
    m_fontFamily = family;
    QFont font = this->font();
    font.setFamily(m_fontFamily);
    setFont(font);
}

QString EditorWidget::fontFamily() const { return m_fontFamily; }

void EditorWidget::setTabSize(int size) {
    m_tabSize = qBound(1, size, 16);
    setTabStopDistance(QFontMetricsF(font()).horizontalAdvance(' ') * m_tabSize);
}

int EditorWidget::tabSize() const { return m_tabSize; }

void EditorWidget::setUseSpacesForTabs(bool useSpaces) {
    m_useSpacesForTabs = useSpaces;
}

bool EditorWidget::useSpacesForTabs() const { return m_useSpacesForTabs; }

void EditorWidget::setAutoIndent(bool enabled) {
    m_autoIndent = enabled;
}

bool EditorWidget::autoIndent() const { return m_autoIndent; }

void EditorWidget::setBraceMatching(bool enabled) {
    m_braceMatching = enabled;
}

bool EditorWidget::braceMatching() const { return m_braceMatching; }

void EditorWidget::setColorScheme(const QString& scheme) {
    m_colorScheme = scheme;
    applyColorScheme();
}

QString EditorWidget::colorScheme() const { return m_colorScheme; }

SyntaxHighlighter* EditorWidget::syntaxHighlighter() const {
    return m_syntaxHighlighter;
}

void EditorWidget::setSyntaxHighlighter(SyntaxHighlighter* highlighter) {
    if (m_syntaxHighlighter) {
        delete m_syntaxHighlighter;
    }
    m_syntaxHighlighter = highlighter;
    if (m_syntaxHighlighter) {
        m_syntaxHighlighter->setDocument(document());
    }
}

int EditorWidget::currentLine() const {
    return textCursor().blockNumber() + 1;
}

int EditorWidget::currentColumn() const {
    return textCursor().positionInBlock() + 1;
}

int EditorWidget::lineCount() const {
    return document()->blockCount();
}

void EditorWidget::selectLine(int line) {
    QTextCursor cursor(document());
    cursor.movePosition(QTextCursor::Start);
    cursor.movePosition(QTextCursor::Down, QTextCursor::MoveAnchor, line - 1);
    cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    setTextCursor(cursor);
}

void EditorWidget::goToLine(int line) {
    QTextCursor cursor(document());
    cursor.movePosition(QTextCursor::Start);
    cursor.movePosition(QTextCursor::Down, QTextCursor::MoveAnchor, qBound(0, line - 1, lineCount() - 1));
    setTextCursor(cursor);
    ensureCursorVisible();
}

QString EditorWidget::textAtLine(int line) const {
    if (line < 1 || line > lineCount()) return QString();
    QTextBlock block = document()->findBlockByLineNumber(line - 1);
    return block.text();
}

void EditorWidget::updateWhitespaceVisualization() {
    // This would require a custom QSyntaxHighlighter or QTextDocument layout
    // For now, we just trigger a repaint
    viewport()->update();
}

void EditorWidget::lineNumberAreaPaintEvent(QPaintEvent* event) {
    QPainter painter(m_lineNumberArea);
    painter.fillRect(event->rect(), palette().alternateBase());

    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            QString number = QString::number(blockNumber + 1);
            painter.setPen(palette().color(QPalette::Text).lighter(150));
            painter.drawText(0, top, m_lineNumberArea->width() - 5,
                           fontMetrics().height(),
                           Qt::AlignRight, number);
        }

        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++blockNumber;
    }
}

} // namespace picolab