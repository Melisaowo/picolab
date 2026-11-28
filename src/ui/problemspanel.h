#pragma once

#include <QTreeWidget>
#include <QMenu>
#include <QAction>
#include "buildparser.h"

namespace picolab {

class ProblemsPanel : public QTreeWidget {
    Q_OBJECT

public:
    enum class ProblemType {
        Error,
        Warning,
        Info
    };

    struct Problem {
        ProblemType type;
        QString file;
        int line = -1;
        int column = -1;
        QString message;
        QString rawMessage;
    };

    explicit ProblemsPanel(QWidget* parent = nullptr);
    ~ProblemsPanel() override;

    void addProblem(const Problem& problem);
    void addProblem(const BuildParser::ParsedMessage& msg); // From build parser
    void clearProblems();
    void setProblems(const QList<Problem>& problems);

    int errorCount() const;
    int warningCount() const;
    int infoCount() const;

signals:
    void problemActivated(const QString& file, int line, int column);
    void problemDoubleClicked(const Problem& problem);

private slots:
    void onItemDoubleClicked(QTreeWidgetItem* item, int column);
    void onCustomContextMenu(const QPoint& pos);
    void onGoToProblem();
    void onCopyProblem();
    void onClearProblems();

private:
    void setupColumns();
    void setupContextMenu();
    QTreeWidgetItem* createProblemItem(const Problem& problem);
    QIcon iconForType(ProblemType type) const;
    Problem convertFromParsedMessage(const BuildParser::ParsedMessage& msg) const;

    QMenu* m_contextMenu = nullptr;
    QAction* m_goToAction = nullptr;
    QAction* m_copyAction = nullptr;
    QAction* m_clearAction = nullptr;
};

} // namespace picolab