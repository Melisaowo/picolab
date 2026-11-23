#include "completion.h"
#include "editorwidget.h"
#include <QTextCursor>
#include <QTextBlock>
#include <QRegularExpression>

namespace picolab {

CompletionProvider::CompletionProvider(QObject* parent)
    : QObject(parent) {
}

CompletionProvider::~CompletionProvider() = default;

void CompletionProvider::setEditor(EditorWidget* editor) {
    m_editor = editor;
}

void CompletionProvider::addKeywords(const QStringList& keywords) {
    m_keywords = keywords;
}

void CompletionProvider::addTypes(const QStringList& types) {
    m_types = types;
}

void CompletionProvider::addFunctions(const QStringList& functions) {
    m_functions = functions;
}

void CompletionProvider::addVariables(const QStringList& variables) {
    m_variables = variables;
}

QStringList CompletionProvider::completionsAt(const QTextCursor& cursor) const {
    QString prefix = extractPrefix(cursor);
    if (prefix.length() < 1) return QStringList();

    QStringList results;
    QString lowerPrefix = prefix.toLower();

    // Match keywords
    for (const QString& kw : m_keywords) {
        if (kw.toLower().startsWith(lowerPrefix)) {
            results.append(kw);
        }
    }

    // Match types
    for (const QString& type : m_types) {
        if (type.toLower().startsWith(lowerPrefix)) {
            results.append(type);
        }
    }

    // Match functions
    for (const QString& func : m_functions) {
        if (func.toLower().startsWith(lowerPrefix)) {
            results.append(func + "()");
        }
    }

    // Match variables
    for (const QString& var : m_variables) {
        if (var.toLower().startsWith(lowerPrefix)) {
            results.append(var);
        }
    }

    // Also check current document for identifiers
    if (m_editor) {
        QTextDocument* doc = m_editor->document();
        QRegularExpression re("\\b[A-Za-z_][A-Za-z0-9_]*\\b");
        QRegularExpressionMatchIterator it = re.globalMatch(doc->toPlainText());
        while (it.hasNext()) {
            QRegularExpressionMatch match = it.next();
            QString word = match.captured();
            if (word.toLower().startsWith(lowerPrefix) && !results.contains(word)) {
                results.append(word);
            }
        }
    }

    results.removeDuplicates();
    results.sort(Qt::CaseInsensitive);
    return results;
}

void CompletionProvider::showCompletion() {
    if (!m_editor) return;

    QTextCursor cursor = m_editor->textCursor();
    QStringList completions = completionsAt(cursor);
    if (completions.isEmpty()) return;

    QString prefix = extractPrefix(cursor);
    int startPos = cursor.position() - prefix.length();
    int endPos = cursor.position();

    emit completionRequested(completions, prefix, startPos, endPos);
}

QString CompletionProvider::extractPrefix(const QTextCursor& cursor) const {
    QTextCursor tc = cursor;
    tc.movePosition(QTextCursor::StartOfWord, QTextCursor::KeepAnchor);
    return tc.selectedText();
}

bool CompletionProvider::isCompletionTrigger(QChar ch) const {
    return ch.isLetterOrNumber() || ch == '_';
}

} // namespace picolab