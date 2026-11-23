#include "outputconsole.h"
#include "config.h"
#include <QTextCharFormat>
#include <QTextCursor>
#include <QColor>
#include <QClipboard>
#include <QApplication>

namespace picolab {

OutputConsole::OutputConsole(QWidget* parent)
    : QPlainTextEdit(parent) {
    setReadOnly(true);
    setMaximumBlockCount(10000);
    setLineWrapMode(QPlainTextEdit::WidgetWidth);

    // Monospace font
    QFont font = Config::instance().editorSettings().fontFamily.isEmpty()
        ? QFont("Monospace", Config::instance().editorSettings().fontSize)
        : QFont(Config::instance().editorSettings().fontFamily, Config::instance().editorSettings().fontSize);
    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);
    setFont(font);

    setupContextMenu();
}

OutputConsole::~OutputConsole() = default;

void OutputConsole::appendOutput(const QString& text, bool isError) {
    QTextCursor cursor = textCursor();
    cursor.movePosition(QTextCursor::End);

    QTextCharFormat format;
    if (isError) {
        format.setForeground(QColor(255, 100, 100));
    } else {
        format.setForeground(palette().color(QPalette::Text));
    }

    cursor.insertText(text + "\n", format);
    ensureCursorVisible();

    emit outputAppended(text, isError);
}

void OutputConsole::clearOutput() {
    clear();
}

void OutputConsole::setChannelFilter(Channel channel) {
    m_channelFilter = channel;
    // Would filter output based on channel
}

OutputConsole::Channel OutputConsole::channelFilter() const {
    return m_channelFilter;
}

void OutputConsole::setupContextMenu() {
    m_contextMenu = new QMenu(this);

    m_clearAction = m_contextMenu->addAction(QIcon::fromTheme("edit-clear"), "Clear");
    connect(m_clearAction, &QAction::triggered, this, &OutputConsole::clearOutput);

    m_contextMenu->addSeparator();

    m_copyAction = m_contextMenu->addAction(QIcon::fromTheme("edit-copy"), "Copy");
    connect(m_copyAction, &QAction::triggered, this, &OutputConsole::copy);

    m_selectAllAction = m_contextMenu->addAction("Select All");
    connect(m_selectAllAction, &QAction::triggered, this, &OutputConsole::selectAll);

    m_contextMenu->addSeparator();

    QMenu* filterMenu = m_contextMenu->addMenu("Filter");

    m_filterAllAction = filterMenu->addAction("All");
    m_filterAllAction->setCheckable(true);
    m_filterAllAction->setChecked(true);
    connect(m_filterAllAction, &QAction::triggered, this, [this]() { setChannelFilter(All); });

    m_filterBuildAction = filterMenu->addAction("Build");
    m_filterBuildAction->setCheckable(true);
    connect(m_filterBuildAction, &QAction::triggered, this, [this]() { setChannelFilter(Build); });

    m_filterAppAction = filterMenu->addAction("Application");
    m_filterAppAction->setCheckable(true);
    connect(m_filterAppAction, &QAction::triggered, this, [this]() { setChannelFilter(Application); });

    m_filterDebugAction = filterMenu->addAction("Debug");
    m_filterDebugAction->setCheckable(true);
    connect(m_filterDebugAction, &QAction::triggered, this, [this]() { setChannelFilter(Debug); });
}

void OutputConsole::contextMenuEvent(QContextMenuEvent* event) {
    m_copyAction->setEnabled(!textCursor().selectedText().isEmpty());
    m_contextMenu->exec(event->globalPos());
}

} // namespace picolab