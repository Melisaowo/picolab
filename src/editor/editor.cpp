#include "editor.h"
#include "editorwidget.h"
#include "textdocument.h"
#include "syntaxhighlighter.h"
#include "findreplace.h"
#include "completion.h"
#include "config.h"
#include "logger.h"
#include <QFile>
#include <QTextStream>
#include <QFileInfo>
#include <QDir>
#include <QMessageBox>
#include <QApplication>

namespace picolab {

Editor::Editor(QObject* parent)
    : QObject(parent),
      m_widget(new EditorWidget()),
      m_document(new TextDocument()) {
    setupConnections();
}

Editor::~Editor() = default;

void Editor::setupConnections() {
    // Document signals
    connect(m_document.get(), &TextDocument::modifiedChanged,
            this, &Editor::modifiedChanged);
    connect(m_document.get(), &TextDocument::contentChanged, this, [this] {
        if (m_widget->toPlainText() != m_document->text()) {
            m_widget->setPlainText(m_document->text());
        }
    });

    // Widget signals
    connect(m_widget.get(), &EditorWidget::textChanged, this, [this] {
        m_document->setText(m_widget->toPlainText());
    });
    connect(m_widget.get(), &EditorWidget::cursorPositionChanged,
            this, &Editor::cursorPositionChanged);
    connect(m_widget.get(), &EditorWidget::modificationChanged,
            this, [this](bool modified) {
                m_document->setModified(modified);
            });

    // Set up syntax highlighter
    auto* highlighter = new SyntaxHighlighter(m_widget->document());
    highlighter->setLanguage(SyntaxHighlighter::Language::C);
    m_widget->setSyntaxHighlighter(highlighter);

    // Set up completion provider
    auto* completion = new CompletionProvider(this);
    completion->setEditor(m_widget.get());
    connect(completion, &CompletionProvider::completionRequested,
            this, [this](const QStringList& completions, const QString& prefix, int start, int end) {
                // Would show completion popup here
                Q_UNUSED(completions); Q_UNUSED(prefix); Q_UNUSED(start); Q_UNUSED(end);
            });
}

bool Editor::openFile(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        LOG_ERROR_F("Failed to open file: %s", qPrintable(filePath));
        emit statusMessage(QString("Failed to open: %1").arg(filePath), 5000);
        return false;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    QString content = stream.readAll();
    file.close();

    m_document->setText(content);
    m_document->setFilePath(filePath);
    m_filePath = filePath;
    m_readOnly = !QFileInfo(filePath).isWritable();
    m_widget->setReadOnly(m_readOnly);
    m_widget->document()->setModified(false);
    m_document->markClean();

    // Detect language from extension
    QString ext = QFileInfo(filePath).suffix().toLower();
    SyntaxHighlighter::Language lang = SyntaxHighlighter::Language::PlainText;
    if (ext == "c" || ext == "h") lang = SyntaxHighlighter::Language::C;
    else if (ext == "cpp" || ext == "cc" || ext == "cxx" || ext == "hpp" || ext == "hxx")
        lang = SyntaxHighlighter::Language::Cpp;
    else if (ext == "cmake" || ext == "txt") lang = SyntaxHighlighter::Language::CMake;
    else if (ext == "py") lang = SyntaxHighlighter::Language::Python;
    else if (ext == "json") lang = SyntaxHighlighter::Language::JSON;
    else if (ext == "md") lang = SyntaxHighlighter::Language::Markdown;

    if (auto* highlighter = m_widget->syntaxHighlighter()) {
        highlighter->setLanguage(lang);
    }

    emit fileOpened(filePath);
    emit statusMessage(QString("Opened: %1").arg(QFileInfo(filePath).fileName()), 3000);
    return true;
}

bool Editor::saveFile() {
    if (m_filePath.isEmpty()) {
        return saveFileAs(m_filePath);
    }

    return saveToFile(m_filePath);
}

bool Editor::saveFileAs(const QString& filePath) {
    if (filePath.isEmpty()) return false;
    return saveToFile(filePath);
}

bool Editor::saveToFile(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        LOG_ERROR_F("Failed to open file for writing: %s", qPrintable(filePath));
        emit statusMessage(QString("Failed to save: %1").arg(filePath), 5000);
        return false;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << m_document->text();
    file.close();

    m_filePath = filePath;
    m_document->setFilePath(filePath);
    m_readOnly = !QFileInfo(filePath).isWritable();
    m_widget->setReadOnly(m_readOnly);
    m_widget->document()->setModified(false);
    m_document->markClean();

    emit fileSaved(filePath);
    emit statusMessage(QString("Saved: %1").arg(QFileInfo(filePath).fileName()), 3000);
    return true;
}

bool Editor::closeFile() {
    if (m_document->isModified()) {
        // Should prompt user - for now just return false
        return false;
    }

    QString path = m_filePath;
    m_filePath.clear();
    m_document->setFilePath("");
    m_document->setText("");
    emit fileClosed(path);
    return true;
}

TextDocument* Editor::document() const {
    return m_document.get();
}

EditorWidget* Editor::widget() const {
    return m_widget.get();
}

QString Editor::filePath() const {
    return m_filePath;
}

bool Editor::isModified() const {
    return m_document->isModified();
}

bool Editor::isReadOnly() const {
    return m_readOnly;
}

void Editor::setReadOnly(bool readOnly) {
    m_readOnly = readOnly;
    m_widget->setReadOnly(readOnly);
}

void Editor::applySettings(const Config::EditorSettings& settings) {
    m_widget->setFontSize(settings.fontSize);
    m_widget->setFontFamily(settings.fontFamily);
    m_widget->setShowLineNumbers(settings.showLineNumbers);
    m_widget->setShowWhitespace(settings.showWhitespace);
    m_widget->setHighlightCurrentLine(settings.highlightCurrentLine);
    m_widget->setAutoIndent(settings.autoIndent);
    m_widget->setTabSize(settings.tabSize);
    m_widget->setUseSpacesForTabs(settings.useSpacesForTabs);
    m_widget->setBraceMatching(settings.braceMatching);
    m_widget->setColorScheme(settings.colorScheme);
}

} // namespace picolab
