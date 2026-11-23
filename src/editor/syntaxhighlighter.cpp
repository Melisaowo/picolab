#include "syntaxhighlighter.h"
#include <QColor>
#include <QGuiApplication>
#include <QStyleHints>

namespace picolab {

SyntaxHighlighter::SyntaxHighlighter(QTextDocument* parent)
    : QSyntaxHighlighter(parent) {
    initializeFormats();
    initializeRules();
}

SyntaxHighlighter::~SyntaxHighlighter() = default;

void SyntaxHighlighter::setLanguage(Language language) {
    if (m_language != language) {
        m_language = language;
        initializeRules();
        rehighlight();
    }
}

SyntaxHighlighter::Language SyntaxHighlighter::language() const {
    return m_language;
}

void SyntaxHighlighter::setColorScheme(const QString& scheme) {
    if (m_colorScheme != scheme) {
        m_colorScheme = scheme;
        applyColorScheme();
        rehighlight();
    }
}

QString SyntaxHighlighter::colorScheme() const {
    return m_colorScheme;
}

void SyntaxHighlighter::initializeFormats() {
    // Default colors (will be overridden by applyColorScheme)
    m_keywordFormat.setFontWeight(QFont::Bold);
    m_keywordFormat.setForeground(QColor(170, 85, 200)); // Purple

    m_typeFormat.setFontWeight(QFont::Bold);
    m_typeFormat.setForeground(QColor(85, 170, 170)); // Teal

    m_functionFormat.setFontItalic(true);
    m_functionFormat.setForeground(QColor(85, 170, 255)); // Blue

    m_numberFormat.setForeground(QColor(170, 85, 85)); // Red-brown

    m_stringFormat.setForeground(QColor(85, 170, 85)); // Green

    m_charFormat.setForeground(QColor(170, 130, 85)); // Orange

    m_commentFormat.setFontItalic(true);
    m_commentFormat.setForeground(QColor(128, 128, 128)); // Gray

    m_preprocessorFormat.setForeground(QColor(200, 150, 50)); // Gold

    m_operatorFormat.setForeground(QColor(180, 180, 180)); // Light gray

    m_braceFormat.setFontWeight(QFont::Bold);
    m_braceFormat.setForeground(QColor(255, 255, 100)); // Yellow
}

void SyntaxHighlighter::applyColorScheme() {
    bool dark = (m_colorScheme == "dark" ||
                 (m_colorScheme == "system" &&
                  QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark));

    if (dark) {
        m_keywordFormat.setForeground(QColor(200, 120, 255));
        m_typeFormat.setForeground(QColor(100, 220, 220));
        m_functionFormat.setForeground(QColor(100, 180, 255));
        m_numberFormat.setForeground(QColor(255, 120, 120));
        m_stringFormat.setForeground(QColor(120, 255, 120));
        m_charFormat.setForeground(QColor(255, 180, 100));
        m_commentFormat.setForeground(QColor(160, 160, 160));
        m_preprocessorFormat.setForeground(QColor(255, 200, 80));
        m_operatorFormat.setForeground(QColor(200, 200, 200));
        m_braceFormat.setForeground(QColor(255, 255, 150));
    } else {
        m_keywordFormat.setForeground(QColor(170, 85, 200));
        m_typeFormat.setForeground(QColor(85, 170, 170));
        m_functionFormat.setForeground(QColor(85, 170, 255));
        m_numberFormat.setForeground(QColor(170, 85, 85));
        m_stringFormat.setForeground(QColor(85, 170, 85));
        m_charFormat.setForeground(QColor(170, 130, 85));
        m_commentFormat.setForeground(QColor(128, 128, 128));
        m_preprocessorFormat.setForeground(QColor(200, 150, 50));
        m_operatorFormat.setForeground(QColor(100, 100, 100));
        m_braceFormat.setForeground(QColor(200, 150, 0));
    }
}

void SyntaxHighlighter::initializeRules() {
    m_rules.clear();

    // Common patterns for all languages
    // Numbers
    m_rules.append({QRegularExpression("\\b\\d+(\\.\\d+)?([eE][+-]?\\d+)?\\b"), m_numberFormat});
    m_rules.append({QRegularExpression("\\b0[xX][0-9a-fA-F]+\\b"), m_numberFormat});
    m_rules.append({QRegularExpression("\\b0[bB][01]+\\b"), m_numberFormat});

    // Operators
    m_rules.append({QRegularExpression("[+\\-*/%=<>!&|^~?:]+"), m_operatorFormat});
    m_rules.append({QRegularExpression("[{}()\\[\\];,]"), m_braceFormat});

    // Preprocessor
    m_rules.append({QRegularExpression("^\\s*#\\s*(include|define|undef|ifdef|ifndef|if|elif|else|endif|pragma|error|warning|line)\\b"), m_preprocessorFormat});
    m_rules.append({QRegularExpression("^\\s*#.*"), m_preprocessorFormat});

    // Language-specific rules
    switch (m_language) {
        case Language::C:
        case Language::Cpp: {
            // Keywords
            QStringList keywords = {
                "auto", "break", "case", "char", "const", "continue", "default",
                "do", "double", "else", "enum", "extern", "float", "for", "goto",
                "if", "int", "long", "register", "return", "short", "signed",
                "sizeof", "static", "struct", "switch", "typedef", "union",
                "unsigned", "void", "volatile", "while",
                "bool", "true", "false", "nullptr",
                "alignas", "alignof", "atomic_bool", "atomic_int", "constexpr",
                "decltype", "noexcept", "static_assert", "thread_local"
            };

            if (m_language == Language::Cpp) {
                keywords += {"class", "namespace", "template", "typename", "using",
                           "virtual", "override", "final", "public", "private", "protected",
                           "friend", "this", "new", "delete", "try", "catch", "throw",
                           "dynamic_cast", "static_cast", "const_cast", "reinterpret_cast",
                           "typeid", "explicit", "mutable", "inline", "constinit", "consteval",
                           "requires", "concept", "co_await", "co_yield", "co_return"};
            }

            for (const QString& keyword : keywords) {
                m_rules.append({QRegularExpression("\\b" + keyword + "\\b"), m_keywordFormat});
            }

            // Types
            QStringList types = {
                "int8_t", "int16_t", "int32_t", "int64_t",
                "uint8_t", "uint16_t", "uint32_t", "uint64_t",
                "size_t", "ptrdiff_t", "intptr_t", "uintptr_t",
                "FILE", "DIR", "va_list", "jmp_buf", "clock_t", "time_t",
                "string", "vector", "map", "unordered_map", "shared_ptr", "unique_ptr"
            };

            for (const QString& type : types) {
                m_rules.append({QRegularExpression("\\b" + type + "\\b"), m_typeFormat});
            }

            // Functions (word followed by '(')
            m_rules.append({QRegularExpression("\\b[A-Za-z_][A-Za-z0-9_]*(?=\\s*\\()"), m_functionFormat});

            // Strings
            m_rules.append({QRegularExpression("\"([^\"\\\\]|\\\\.)*\""), m_stringFormat, true});
            m_rules.append({QRegularExpression("'([^'\\\\]|\\\\.)*'"), m_charFormat, true});

            // Comments
            m_rules.append({QRegularExpression("//[^\n]*"), m_commentFormat});
            m_commentStartPattern = QRegularExpression("/\\*");
            m_commentEndPattern = QRegularExpression("\\*/");
            break;
        }

        case Language::CMake: {
            QStringList keywords = {
                "cmake_minimum_required", "project", "add_executable", "add_library",
                "target_link_libraries", "target_include_directories", "target_compile_options",
                "target_compile_definitions", "find_package", "find_library", "find_path",
                "find_file", "include", "add_subdirectory", "set", "option", "if", "else",
                "elseif", "endif", "foreach", "endforeach", "while", "endwhile",
                "function", "endfunction", "macro", "endmacro", "return", "message",
                "configure_file", "install", "add_test", "enable_testing"
            };

            for (const QString& keyword : keywords) {
                m_rules.append({QRegularExpression("\\b" + keyword + "\\b", QRegularExpression::CaseInsensitiveOption), m_keywordFormat});
            }

            m_rules.append({QRegularExpression("\"([^\"\\\\]|\\\\.)*\""), m_stringFormat, true});
            m_rules.append({QRegularExpression("#[^\n]*"), m_commentFormat});
            break;
        }

        case Language::Python: {
            QStringList keywords = {
                "and", "as", "assert", "async", "await", "break", "class", "continue",
                "def", "del", "elif", "else", "except", "finally", "for", "from",
                "global", "if", "import", "in", "is", "lambda", "nonlocal", "not",
                "or", "pass", "raise", "return", "try", "while", "with", "yield",
                "True", "False", "None", "self", "cls"
            };

            for (const QString& keyword : keywords) {
                m_rules.append({QRegularExpression("\\b" + keyword + "\\b"), m_keywordFormat});
            }

            m_rules.append({QRegularExpression("\"\"\"([^\"\\\\]|\\\\.)*\"\"\""), m_stringFormat, true});
            m_rules.append({QRegularExpression("'''([^'\\\\]|\\\\.)*'''"), m_stringFormat, true});
            m_rules.append({QRegularExpression("\"([^\"\\\\]|\\\\.)*\""), m_stringFormat, true});
            m_rules.append({QRegularExpression("'([^'\\\\]|\\\\.)*'"), m_stringFormat, true});
            m_rules.append({QRegularExpression("#[^\n]*"), m_commentFormat});
            break;
        }

        case Language::JSON: {
            m_rules.append({QRegularExpression("\"([^\"\\\\]|\\\\.)*\"\\s*:"), m_keywordFormat});
            m_rules.append({QRegularExpression("\"([^\"\\\\]|\\\\.)*\""), m_stringFormat, true});
            m_rules.append({QRegularExpression("\\b(true|false|null)\\b"), m_keywordFormat});
            m_rules.append({QRegularExpression("\\b\\d+(\\.\\d+)?([eE][+-]?\\d+)?\\b"), m_numberFormat});
            break;
        }

        case Language::Markdown: {
            m_rules.append({QRegularExpression("^#{1,6}\\s.*$"), m_keywordFormat}); // Headers
            m_rules.append({QRegularExpression("\\*\\*([^*]*)\\*\\*"), m_functionFormat}); // Bold
            m_rules.append({QRegularExpression("__([^_]*)__"), m_functionFormat});
            m_rules.append({QRegularExpression("\\*([^*]*)\\*"), m_functionFormat}); // Italic
            m_rules.append({QRegularExpression("_([^_]*)_"), m_functionFormat});
            m_rules.append({QRegularExpression("`([^`]*)`"), m_stringFormat}); // Inline code
            m_rules.append({QRegularExpression("^\\s*```.*$"), m_commentFormat}); // Code blocks
            m_rules.append({QRegularExpression("\\[([^\\]]*)\\]\\([^)]*\\)"), m_stringFormat}); // Links
            break;
        }

        case Language::PlainText:
        default:
            // No highlighting
            break;
    }
}

void SyntaxHighlighter::highlightBlock(const QString& text) {
    // Apply single-line rules
    for (const HighlightingRule& rule : m_rules) {
        QRegularExpressionMatchIterator it = rule.pattern.globalMatch(text);
        while (it.hasNext()) {
            QRegularExpressionMatch match = it.next();
            int start = match.capturedStart();
            int length = match.capturedLength();
            setFormat(start, length, rule.format);
        }
    }

    // Handle multi-line comments for C/C++
    if (m_language == Language::C || m_language == Language::Cpp) {
        setCurrentBlockState(0);

        int startIndex = 0;
        if (previousBlockState() != 1) {
            startIndex = text.indexOf(m_commentStartPattern);
        }

        while (startIndex >= 0) {
            QRegularExpressionMatch match = m_commentEndPattern.match(text, startIndex);
            int endIndex = match.capturedStart();
            int commentLength;

            if (endIndex == -1) {
                setCurrentBlockState(1);
                commentLength = text.length() - startIndex;
            } else {
                commentLength = endIndex - startIndex + match.capturedLength();
            }

            setFormat(startIndex, commentLength, m_commentFormat);

            if (endIndex == -1) {
                break;
            }

            startIndex = text.indexOf(m_commentStartPattern, startIndex + commentLength);
        }
    }
}

} // namespace picolab