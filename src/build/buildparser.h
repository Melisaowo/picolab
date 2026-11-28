#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QRegularExpression>

namespace picolab {

class BuildParser : public QObject {
    Q_OBJECT

public:
    enum class MessageType {
        Info,
        Warning,
        Error,
        Note,
        Progress,
        Unknown
    };

    struct ParsedMessage {
        MessageType type = MessageType::Unknown;
        QString file;
        int line = -1;
        int column = -1;
        QString message;
        QString rawLine;
    };

    explicit BuildParser(QObject* parent = nullptr);
    ~BuildParser() override;

    void parseLine(const QString& line, bool isStderr);
    void reset();

    // Patterns for different compilers/output formats
    void addPattern(MessageType type, const QRegularExpression& regex, int fileGroup, int lineGroup, int colGroup, int msgGroup);
    void clearPatterns();

signals:
    void messageParsed(const ParsedMessage& message);
    void progressUpdated(int percent, const QString& message);

private:
    struct Pattern {
        MessageType type;
        QRegularExpression regex;
        int fileGroup;
        int lineGroup;
        int colGroup;
        int msgGroup;
    };

    QList<Pattern> m_patterns;
    int m_lastProgress = 0;

    void setupDefaultPatterns();
    ParsedMessage parseWithPatterns(const QString& line, bool isStderr);
    void detectProgress(const QString& line);
};

} // namespace picolab