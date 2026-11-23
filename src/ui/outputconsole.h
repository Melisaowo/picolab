#pragma once

#include <QPlainTextEdit>
#include <QAction>
#include <QMenu>

namespace picolab {

class OutputConsole : public QPlainTextEdit {
    Q_OBJECT

public:
    explicit OutputConsole(QWidget* parent = nullptr);
    ~OutputConsole() override;

    void appendOutput(const QString& text, bool isError = false);
    void clearOutput();

    // Output channels
    enum Channel { Build, Application, Debug, All };
    void setChannelFilter(Channel channel);
    Channel channelFilter() const;

signals:
    void outputAppended(const QString& text, bool isError);

protected:
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    void setupContextMenu();

    Channel m_channelFilter = All;
    QMenu* m_contextMenu = nullptr;
    QAction* m_clearAction = nullptr;
    QAction* m_copyAction = nullptr;
    QAction* m_selectAllAction = nullptr;
    QAction* m_filterBuildAction = nullptr;
    QAction* m_filterAppAction = nullptr;
    QAction* m_filterDebugAction = nullptr;
    QAction* m_filterAllAction = nullptr;
};

} // namespace picolab