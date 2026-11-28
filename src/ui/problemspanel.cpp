#include "problemspanel.h"
#include "config.h"
#include <QHeaderView>
#include <QDesktopServices>
#include <QUrl>
#include <QClipboard>
#include <QApplication>

namespace picolab {

ProblemsPanel::ProblemsPanel(QWidget* parent)
    : QTreeWidget(parent) {
    setupColumns();
    setupContextMenu();

    setRootIsDecorated(false);
    setAlternatingRowColors(true);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setContextMenuPolicy(Qt::CustomContextMenu);

    connect(this, &QTreeWidget::itemDoubleClicked,
            this, &ProblemsPanel::onItemDoubleClicked);
    connect(this, &QTreeWidget::customContextMenuRequested,
            this, &ProblemsPanel::onCustomContextMenu);

    // Monospace font for messages
    QFont font = Config::instance().editorSettings().fontFamily.isEmpty()
        ? QFont("Monospace", Config::instance().editorSettings().fontSize - 1)
        : QFont(Config::instance().editorSettings().fontFamily, Config::instance().editorSettings().fontSize - 1);
    font.setStyleHint(QFont::Monospace);
    setFont(font);
}

ProblemsPanel::~ProblemsPanel() = default;

void ProblemsPanel::setupColumns() {
    setColumnCount(4);
    setHeaderLabels({"Type", "File", "Line", "Message"});
    header()->setStretchLastSection(true);
    header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    sortByColumn(1, Qt::AscendingOrder);
    setSortingEnabled(true);
}

void ProblemsPanel::setupContextMenu() {
    m_contextMenu = new QMenu(this);

    m_goToAction = m_contextMenu->addAction(QIcon::fromTheme("go-next"), "Go to Problem");
    connect(m_goToAction, &QAction::triggered, this, &ProblemsPanel::onGoToProblem);

    m_copyAction = m_contextMenu->addAction(QIcon::fromTheme("edit-copy"), "Copy");
    connect(m_copyAction, &QAction::triggered, this, &ProblemsPanel::onCopyProblem);

    m_contextMenu->addSeparator();

    m_clearAction = m_contextMenu->addAction(QIcon::fromTheme("edit-clear"), "Clear All");
    connect(m_clearAction, &QAction::triggered, this, &ProblemsPanel::clearProblems);
}

void ProblemsPanel::addProblem(const Problem& problem) {
    QTreeWidgetItem* item = createProblemItem(problem);
    addTopLevelItem(item);
}

void ProblemsPanel::clearProblems() {
    clear();
}

void ProblemsPanel::setProblems(const QList<Problem>& problems) {
    clear();
    for (const Problem& p : problems) {
        addProblem(p);
    }
}

int ProblemsPanel::errorCount() const {
    int count = 0;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        QTreeWidgetItem* item = topLevelItem(i);
        if (item->data(0, Qt::UserRole).value<ProblemType>() == ProblemType::Error) {
            count++;
        }
    }
    return count;
}

int ProblemsPanel::warningCount() const {
    int count = 0;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        QTreeWidgetItem* item = topLevelItem(i);
        if (item->data(0, Qt::UserRole).value<ProblemType>() == ProblemType::Warning) {
            count++;
        }
    }
    return count;
}

int ProblemsPanel::infoCount() const {
    int count = 0;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        QTreeWidgetItem* item = topLevelItem(i);
        if (item->data(0, Qt::UserRole).value<ProblemType>() == ProblemType::Info) {
            count++;
        }
    }
    return count;
}

QTreeWidgetItem* ProblemsPanel::createProblemItem(const Problem& problem) {
    QTreeWidgetItem* item = new QTreeWidgetItem();

    // Type column
    item->setIcon(0, iconForType(problem.type));
    item->setText(0, [problem]() -> QString {
        switch (problem.type) {
            case ProblemType::Error: return QString("Error");
            case ProblemType::Warning: return QString("Warning");
            case ProblemType::Info: return QString("Info");
        }
        return QString();
    }());
    item->setData(0, Qt::UserRole, QVariant::fromValue(problem.type));

    // File column
    QString displayFile = problem.file;
    if (displayFile.isEmpty()) displayFile = "<unknown>";
    item->setText(1, displayFile);
    item->setToolTip(1, problem.file);

    // Line column
    if (problem.line > 0) {
        item->setText(2, QString::number(problem.line));
        item->setData(2, Qt::UserRole, problem.line);
    } else {
        item->setText(2, "-");
    }

    // Message column
    item->setText(3, problem.message);
    item->setToolTip(3, problem.rawMessage);

    // Store full problem data
    item->setData(3, Qt::UserRole + 1, QVariant::fromValue(problem));

    return item;
}

QIcon ProblemsPanel::iconForType(ProblemType type) const {
    // Would return appropriate icons
    switch (type) {
        case ProblemType::Error:
            return QIcon::fromTheme("dialog-error");
        case ProblemType::Warning:
            return QIcon::fromTheme("dialog-warning");
        case ProblemType::Info:
            return QIcon::fromTheme("dialog-information");
    }
    return QIcon();
}

void ProblemsPanel::onItemDoubleClicked(QTreeWidgetItem* item, int column) {
    Q_UNUSED(column);
    Problem problem = item->data(3, Qt::UserRole + 1).value<Problem>();
    if (!problem.file.isEmpty() && problem.line > 0) {
        emit problemActivated(problem.file, problem.line, problem.column);
        emit problemDoubleClicked(problem);
    }
}

void ProblemsPanel::onCustomContextMenu(const QPoint& pos) {
    bool hasSelection = !selectedItems().isEmpty();
    m_goToAction->setEnabled(hasSelection);
    m_copyAction->setEnabled(hasSelection);
    m_contextMenu->exec(viewport()->mapToGlobal(pos));
}

void ProblemsPanel::onGoToProblem() {
    QList<QTreeWidgetItem*> items = selectedItems();
    if (!items.isEmpty()) {
        Problem problem = items.first()->data(3, Qt::UserRole + 1).value<Problem>();
        if (!problem.file.isEmpty() && problem.line > 0) {
            emit problemActivated(problem.file, problem.line, problem.column);
        }
    }
}

void ProblemsPanel::onCopyProblem() {
    QStringList lines;
    for (QTreeWidgetItem* item : selectedItems()) {
        Problem problem = item->data(3, Qt::UserRole + 1).value<Problem>();
        QString line = QString("%1:%2: %3: %4")
            .arg(problem.file)
            .arg(problem.line > 0 ? QString::number(problem.line) : "?")
            .arg(problem.type == ProblemType::Error ? "error" :
                 problem.type == ProblemType::Warning ? "warning" : "info")
            .arg(problem.message);
        lines.append(line);
    }
    QApplication::clipboard()->setText(lines.join("\n"));
}

void ProblemsPanel::onClearProblems() {
    clearProblems();
}

void ProblemsPanel::addProblem(const BuildParser::ParsedMessage& msg) {
    Problem problem = convertFromParsedMessage(msg);
    if (!problem.message.isEmpty()) {
        addProblem(problem);
    }
}

ProblemsPanel::Problem ProblemsPanel::convertFromParsedMessage(const BuildParser::ParsedMessage& msg) const {
    Problem problem;
    problem.file = msg.file;
    problem.line = msg.line;
    problem.column = msg.column;
    problem.message = msg.message;
    problem.rawMessage = msg.rawLine;

    switch (msg.type) {
        case BuildParser::MessageType::Error:
            problem.type = ProblemType::Error;
            break;
        case BuildParser::MessageType::Warning:
            problem.type = ProblemType::Warning;
            break;
        case BuildParser::MessageType::Note:
            problem.type = ProblemType::Info;
            break;
        default:
            problem.type = ProblemType::Info;
            break;
    }

    return problem;
}

} // namespace picolab