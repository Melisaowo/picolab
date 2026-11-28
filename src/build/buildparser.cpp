#include "buildparser.h"
#include <QRegularExpression>

namespace picolab {

BuildParser::BuildParser(QObject* parent)
    : QObject(parent) {
    setupDefaultPatterns();
}

BuildParser::~BuildParser() = default;

void BuildParser::setupDefaultPatterns() {
    // GCC/Clang error/warning format: file:line:col: type: message
    addPattern(MessageType::Error,
        QRegularExpression(R"(([^:\n]+):(\d+):(\d+):\s*(?:error|fatal error):\s*(.+))"),
        1, 2, 3, 4);
    addPattern(MessageType::Warning,
        QRegularExpression(R"(([^:\n]+):(\d+):(\d+):\s*warning:\s*(.+))"),
        1, 2, 3, 4);
    addPattern(MessageType::Note,
        QRegularExpression(R"(([^:\n]+):(\d+):(\d+):\s*note:\s*(.+))"),
        1, 2, 3, 4);

    // Ninja build progress: [X/Y] or [XX%]
    addPattern(MessageType::Progress,
        QRegularExpression(R"(\[(\d+)/(\d+)\])"),
        -1, -1, -1, 0);
    addPattern(MessageType::Progress,
        QRegularExpression(R"(\[(\d+)%\])"),
        -1, -1, -1, 0);

    // CMake configure output
    addPattern(MessageType::Info,
        QRegularExpression(R"(--\s*(.+))"),
        -1, -1, -1, 1);

    // Linker errors
    addPattern(MessageType::Error,
        QRegularExpression(R"(([^:\n]+):(\d+):\s*undefined reference to\s*`(.+)')"),
        1, 2, -1, 3);

    // Generic file:line: message
    addPattern(MessageType::Unknown,
        QRegularExpression(R"(([^:\n]+):(\d+):\s*(.+))"),
        1, 2, -1, 3);
}

void BuildParser::addPattern(MessageType type, const QRegularExpression& regex,
                             int fileGroup, int lineGroup, int colGroup, int msgGroup) {
    Pattern p;
    p.type = type;
    p.regex = regex;
    p.fileGroup = fileGroup;
    p.lineGroup = lineGroup;
    p.colGroup = colGroup;
    p.msgGroup = msgGroup;
    m_patterns.append(p);
}

void BuildParser::clearPatterns() {
    m_patterns.clear();
}

void BuildParser::parseLine(const QString& line, bool isStderr) {
    if (line.trimmed().isEmpty()) return;

    ParsedMessage msg = parseWithPatterns(line, isStderr);
    msg.rawLine = line;

    if (msg.type != MessageType::Unknown || isStderr) {
        emit messageParsed(msg);
    }

    detectProgress(line);
}

void BuildParser::reset() {
    m_lastProgress = 0;
}

BuildParser::ParsedMessage BuildParser::parseWithPatterns(const QString& line, bool isStderr) {
    ParsedMessage msg;
    msg.rawLine = line;

    // Default type based on stderr
    if (isStderr) {
        msg.type = MessageType::Error;
    }

    for (const Pattern& pattern : m_patterns) {
        QRegularExpressionMatch match = pattern.regex.match(line);
        if (match.hasMatch()) {
            msg.type = pattern.type;

            if (pattern.fileGroup >= 0 && pattern.fileGroup < match.lastCapturedIndex() + 1) {
                msg.file = match.captured(pattern.fileGroup);
            }
            if (pattern.lineGroup >= 0 && pattern.lineGroup < match.lastCapturedIndex() + 1) {
                msg.line = match.captured(pattern.lineGroup).toInt();
            }
            if (pattern.colGroup >= 0 && pattern.colGroup < match.lastCapturedIndex() + 1) {
                msg.column = match.captured(pattern.colGroup).toInt();
            }
            if (pattern.msgGroup >= 0 && pattern.msgGroup < match.lastCapturedIndex() + 1) {
                msg.message = match.captured(pattern.msgGroup);
            } else if (match.lastCapturedIndex() >= 0) {
                msg.message = match.captured(0);
            }

            return msg;
        }
    }

    // No pattern matched
    msg.message = line;
    return msg;
}

void BuildParser::detectProgress(const QString& line) {
    // Ninja: [3/10] or [30%]
    QRegularExpression re1(R"(\[(\d+)/(\d+)\])");
    QRegularExpressionMatch match1 = re1.match(line);
    if (match1.hasMatch()) {
        int current = match1.captured(1).toInt();
        int total = match1.captured(2).toInt();
        if (total > 0) {
            int percent = (current * 100) / total;
            if (percent != m_lastProgress) {
                m_lastProgress = percent;
                emit progressUpdated(percent, QString("Building... %1%").arg(percent));
            }
        }
        return;
    }

    QRegularExpression re2(R"(\[(\d+)%\])");
    QRegularExpressionMatch match2 = re2.match(line);
    if (match2.hasMatch()) {
        int percent = match2.captured(1).toInt();
        if (percent != m_lastProgress) {
            m_lastProgress = percent;
            emit progressUpdated(percent, QString("Building... %1%").arg(percent));
        }
        return;
    }

    // CMake configure steps
    if (line.contains("-- Configuring")) {
        emit progressUpdated(10, "Configuring...");
    } else if (line.contains("-- Generating")) {
        emit progressUpdated(50, "Generating build files...");
    } else if (line.contains("-- Build files have been written")) {
        emit progressUpdated(100, "Configuration complete");
    }
}

} // namespace picolab