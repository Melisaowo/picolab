#include "textdocument.h"
#include <QFile>
#include <QTextStream>
#include <QTextDocument>
#include <QRegularExpression>

namespace picolab {

TextDocument::TextDocument(QObject* parent)
    : QObject(parent) {
}

TextDocument::~TextDocument() = default;

bool TextDocument::isModified() const {
    return m_modified;
}

void TextDocument::setModified(bool modified) {
    if (m_modified != modified) {
        m_modified = modified;
        m_clean = !modified;
        emit modifiedChanged(modified);
    }
}

bool TextDocument::isReadOnly() const {
    return m_readOnly;
}

void TextDocument::setReadOnly(bool readOnly) {
    if (m_readOnly != readOnly) {
        m_readOnly = readOnly;
        emit readOnlyChanged(readOnly);
    }
}

QString TextDocument::filePath() const {
    return m_filePath;
}

void TextDocument::setFilePath(const QString& path) {
    if (m_filePath != path) {
        m_filePath = path;
        emit filePathChanged(path);
    }
}

QFileInfo TextDocument::fileInfo() const {
    return QFileInfo(m_filePath);
}

QString TextDocument::text() const {
    return m_text;
}

void TextDocument::setText(const QString& text) {
    if (m_text != text) {
        m_text = text;
        emit contentChanged();
    }
}

QString TextDocument::textAtLine(int line) const {
    QStringList lines = m_text.split('\n');
    if (line >= 1 && line <= lines.size()) {
        return lines[line - 1];
    }
    return QString();
}

int TextDocument::lineCount() const {
    if (m_text.isEmpty()) return 1;
    return m_text.count('\n') + (m_text.endsWith('\n') ? 0 : 1);
}

int TextDocument::lineLength(int line) const {
    QStringList lines = m_text.split('\n');
    if (line >= 1 && line <= lines.size()) {
        return lines[line - 1].length();
    }
    return 0;
}

QString TextDocument::encoding() const {
    return m_encoding;
}

void TextDocument::setEncoding(const QString& encoding) {
    if (m_encoding != encoding) {
        m_encoding = encoding;
        emit encodingChanged(encoding);
    }
}

TextDocument::LineEnding TextDocument::lineEnding() const {
    return m_lineEnding;
}

void TextDocument::setLineEnding(LineEnding ending) {
    if (m_lineEnding != ending) {
        m_lineEnding = ending;
        emit lineEndingChanged(ending);
    }
}

bool TextDocument::isUndoAvailable() const {
    return false; // Would need QTextDocument integration
}

bool TextDocument::isRedoAvailable() const {
    return false;
}

void TextDocument::undo() {
    // Would need QTextDocument integration
}

void TextDocument::redo() {
    // Would need QTextDocument integration
}

QList<TextDocument::SearchResult> TextDocument::findAll(const QString& text, bool caseSensitive, bool wholeWord) const {
    QList<SearchResult> results;
    if (text.isEmpty()) return results;

    Qt::CaseSensitivity cs = caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
    QString searchText = text;
    QRegularExpression re;

    if (wholeWord) {
        re = QRegularExpression("\\b" + QRegularExpression::escape(searchText) + "\\b",
                                cs == Qt::CaseSensitive ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption);
    } else {
        re = QRegularExpression(QRegularExpression::escape(searchText),
                                cs == Qt::CaseSensitive ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption);
    }

    QStringList lines = m_text.split('\n');
    for (int line = 0; line < lines.size(); ++line) {
        const QString& lineText = lines[line];
        QRegularExpressionMatchIterator it = re.globalMatch(lineText);
        while (it.hasNext()) {
            QRegularExpressionMatch match = it.next();
            SearchResult result;
            result.line = line + 1;
            result.column = match.capturedStart() + 1;
            result.length = match.capturedLength();
            results.append(result);
        }
    }

    return results;
}

TextDocument::SearchResult TextDocument::findNext(const QString& text, int fromLine, int fromColumn, bool caseSensitive, bool wholeWord) const {
    SearchResult result;
    if (text.isEmpty()) return result;

    Qt::CaseSensitivity cs = caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
    QRegularExpression re;

    if (wholeWord) {
        re = QRegularExpression("\\b" + QRegularExpression::escape(text) + "\\b",
                                cs == Qt::CaseSensitive ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption);
    } else {
        re = QRegularExpression(QRegularExpression::escape(text),
                                cs == Qt::CaseSensitive ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption);
    }

    QStringList lines = m_text.split('\n');
    for (int line = fromLine - 1; line < lines.size(); ++line) {
        const QString& lineText = lines[line];
        int startPos = (line == fromLine - 1) ? fromColumn - 1 : 0;
        QRegularExpressionMatchIterator it = re.globalMatch(lineText.mid(startPos));
        if (it.hasNext()) {
            QRegularExpressionMatch match = it.next();
            result.line = line + 1;
            result.column = startPos + match.capturedStart() + 1;
            result.length = match.capturedLength();
            return result;
        }
    }

    return result;
}

TextDocument::SearchResult TextDocument::findPrevious(const QString& text, int fromLine, int fromColumn, bool caseSensitive, bool wholeWord) const {
    SearchResult result;
    if (text.isEmpty()) return result;

    Qt::CaseSensitivity cs = caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
    QRegularExpression re;

    if (wholeWord) {
        re = QRegularExpression("\\b" + QRegularExpression::escape(text) + "\\b",
                                cs == Qt::CaseSensitive ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption);
    } else {
        re = QRegularExpression(QRegularExpression::escape(text),
                                cs == Qt::CaseSensitive ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption);
    }

    QStringList lines = m_text.split('\n');
    for (int line = fromLine - 1; line >= 0; --line) {
        const QString& lineText = lines[line];
        int endPos = (line == fromLine - 1) ? fromColumn - 1 : lineText.length();
        QString searchText = lineText.left(endPos);

        QRegularExpressionMatch match;
        QRegularExpressionMatchIterator it = re.globalMatch(searchText);
        QRegularExpressionMatch lastMatch;
        while (it.hasNext()) {
            lastMatch = it.next();
        }
        if (lastMatch.hasMatch()) {
            result.line = line + 1;
            result.column = lastMatch.capturedStart() + 1;
            result.length = lastMatch.capturedLength();
            return result;
        }
    }

    return result;
}

int TextDocument::replaceAll(const QString& findText, const QString& replaceText, bool caseSensitive, bool wholeWord) {
    if (findText.isEmpty()) return 0;

    Qt::CaseSensitivity cs = caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
    QRegularExpression re;

    if (wholeWord) {
        re = QRegularExpression("\\b" + QRegularExpression::escape(findText) + "\\b",
                                cs == Qt::CaseSensitive ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption);
    } else {
        re = QRegularExpression(QRegularExpression::escape(findText),
                                cs == Qt::CaseSensitive ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption);
    }

    int count = 0;
    QString newText = m_text;
    int offset = 0;

    QRegularExpressionMatchIterator it = re.globalMatch(m_text);
    QList<QRegularExpressionMatch> matches;
    while (it.hasNext()) {
        matches.append(it.next());
    }

    for (int i = matches.size() - 1; i >= 0; --i) {
        const QRegularExpressionMatch& match = matches[i];
        newText.replace(match.capturedStart(), match.capturedLength(), replaceText);
        count++;
    }

    if (count > 0) {
        m_text = newText;
        setModified(true);
        emit contentChanged();
    }

    return count;
}

void TextDocument::markClean() {
    m_clean = true;
    m_modified = false;
    emit modifiedChanged(false);
}

bool TextDocument::isClean() const {
    return m_clean;
}

} // namespace picolab