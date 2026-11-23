#pragma once

#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QRegularExpression>
#include <QVector>

namespace picolab {

class SyntaxHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    enum class Language {
        C,
        Cpp,
        CMake,
        Python,
        JSON,
        Markdown,
        PlainText
    };

    explicit SyntaxHighlighter(QTextDocument* parent = nullptr);
    ~SyntaxHighlighter() override;

    void setLanguage(Language language);
    Language language() const;

    void setColorScheme(const QString& scheme);
    QString colorScheme() const;

protected:
    void highlightBlock(const QString& text) override;

private:
    struct HighlightingRule {
        QRegularExpression pattern;
        QTextCharFormat format;
        bool minimalMatch = false;
    };

    void initializeFormats();
    void initializeRules();
    void applyColorScheme();

    Language m_language = Language::C;
    QString m_colorScheme = "default";

    // Formats
    QTextCharFormat m_keywordFormat;
    QTextCharFormat m_typeFormat;
    QTextCharFormat m_functionFormat;
    QTextCharFormat m_numberFormat;
    QTextCharFormat m_stringFormat;
    QTextCharFormat m_charFormat;
    QTextCharFormat m_commentFormat;
    QTextCharFormat m_preprocessorFormat;
    QTextCharFormat m_operatorFormat;
    QTextCharFormat m_braceFormat;

    QVector<HighlightingRule> m_rules;

    // Multi-line comment patterns
    QRegularExpression m_commentStartPattern;
    QRegularExpression m_commentEndPattern;

    // String patterns for multi-line strings
    QRegularExpression m_stringPattern;
};

} // namespace picolab