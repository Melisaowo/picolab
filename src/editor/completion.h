#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMap>
#include <QTextCursor>

namespace picolab {

class EditorWidget;

class CompletionProvider : public QObject {
    Q_OBJECT

public:
    explicit CompletionProvider(QObject* parent = nullptr);
    ~CompletionProvider() override;

    void setEditor(EditorWidget* editor);

    // Keywords and built-ins for different languages
    void addKeywords(const QStringList& keywords);
    void addTypes(const QStringList& types);
    void addFunctions(const QStringList& functions);
    void addVariables(const QStringList& variables);

    // Get completions at cursor position
    QStringList completionsAt(const QTextCursor& cursor) const;

    // Trigger completion
    void showCompletion();

signals:
    void completionRequested(const QStringList& completions, const QString& prefix, int startPos, int endPos);

private:
    EditorWidget* m_editor = nullptr;

    QStringList m_keywords;
    QStringList m_types;
    QStringList m_functions;
    QStringList m_variables;

    QString extractPrefix(const QTextCursor& cursor) const;
    bool isCompletionTrigger(QChar ch) const;
};

} // namespace picolab