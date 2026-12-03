#include "projectexplorer.h"
#include "project.h"
#include "logger.h"
#include <QFileSystemModel>
#include <QFileInfo>
#include <QDir>
#include <QInputDialog>
#include <QMessageBox>
#include <QHeaderView>

namespace picolab {

ProjectExplorer::ProjectExplorer(QWidget* parent)
    : QTreeView(parent) {
    setHeaderHidden(true);
    setAnimated(true);
    setIndentation(20);
    setSortingEnabled(true);
    setContextMenuPolicy(Qt::CustomContextMenu);
    setUniformRowHeights(true);

    setupModel();
    setupContextMenu();

    connect(this, &QTreeView::doubleClicked, this, &ProjectExplorer::onDoubleClicked);
    connect(this, &QTreeView::customContextMenuRequested, this, &ProjectExplorer::onCustomContextMenu);
}

ProjectExplorer::~ProjectExplorer() = default;

void ProjectExplorer::setupModel() {
    m_model = new QFileSystemModel(this);
    m_model->setFilter(QDir::AllEntries | QDir::AllDirs | QDir::NoDotAndDotDot | QDir::Hidden);
    m_model->setNameFilterDisables(false);
    setModel(m_model);

    // Hide columns except name
    for (int i = 1; i < m_model->columnCount(); ++i) {
        hideColumn(i);
    }

    header()->setStretchLastSection(false);
    header()->setSectionResizeMode(QHeaderView::ResizeToContents);
}

void ProjectExplorer::setupContextMenu() {
    m_contextMenu = new QMenu(this);

    m_openAction = m_contextMenu->addAction(QIcon::fromTheme("document-open"), "Open");
    connect(m_openAction, &QAction::triggered, this, &ProjectExplorer::onOpenFile);

    m_contextMenu->addSeparator();

    m_newFileAction = m_contextMenu->addAction(QIcon::fromTheme("document-new"), "New File");
    connect(m_newFileAction, &QAction::triggered, this, &ProjectExplorer::onNewFile);

    m_newFolderAction = m_contextMenu->addAction(QIcon::fromTheme("folder-new"), "New Folder");
    connect(m_newFolderAction, &QAction::triggered, this, &ProjectExplorer::onNewFolder);

    m_contextMenu->addSeparator();

    m_renameAction = m_contextMenu->addAction(QIcon::fromTheme("edit-rename"), "Rename");
    connect(m_renameAction, &QAction::triggered, this, &ProjectExplorer::onRename);

    m_deleteAction = m_contextMenu->addAction(QIcon::fromTheme("edit-delete"), "Delete");
    connect(m_deleteAction, &QAction::triggered, this, &ProjectExplorer::onDelete);

    m_contextMenu->addSeparator();

    m_refreshAction = m_contextMenu->addAction(QIcon::fromTheme("view-refresh"), "Refresh");
    connect(m_refreshAction, &QAction::triggered, this, &ProjectExplorer::onRefresh);
}

void ProjectExplorer::setProject(Project* project) {
    m_project = project;

    if (project) {
        m_projectRoot = project->projectDir();
        m_model->setRootPath(m_projectRoot);
        setRootIndex(m_model->index(m_projectRoot));

        // Set name filters for source files
        QStringList filters = {"*.c", "*.h", "*.cpp", "*.hpp", "*.cmake", "*.txt", "*.json", "*.md"};
        m_model->setNameFilters(filters);
    } else {
        m_projectRoot.clear();
        setRootIndex(QModelIndex());
    }
}

Project* ProjectExplorer::project() const {
    return m_project;
}

QString ProjectExplorer::currentFilePath() const {
    QModelIndex index = currentIndex();
    if (!index.isValid()) return QString();
    return m_model->filePath(index);
}

void ProjectExplorer::onDoubleClicked(const QModelIndex& index) {
    if (!index.isValid()) return;

    QString path = m_model->filePath(index);
    QFileInfo info(path);

    if (info.isFile()) {
        emit fileOpened(path);
    }
}

void ProjectExplorer::onCustomContextMenu(const QPoint& pos) {
    QModelIndex index = indexAt(pos);
    bool hasSelection = index.isValid();
    if (hasSelection) setCurrentIndex(index);

    m_openAction->setEnabled(hasSelection && m_model->fileInfo(index).isFile());
    m_newFileAction->setEnabled(hasSelection);
    m_newFolderAction->setEnabled(hasSelection);
    m_renameAction->setEnabled(hasSelection);
    m_deleteAction->setEnabled(hasSelection);

    m_contextMenu->exec(viewport()->mapToGlobal(pos));
}

void ProjectExplorer::onOpenFile() {
    QString path = currentFilePath();
    if (!path.isEmpty()) {
        emit fileOpened(path);
    }
}

void ProjectExplorer::onNewFile() {
    QModelIndex index = currentIndex();
    QString dir = m_model->filePath(index);
    QFileInfo info(dir);
    if (info.isFile()) {
        dir = info.absolutePath();
    }
    emit newFileRequested(dir);
}

void ProjectExplorer::onNewFolder() {
    QModelIndex index = currentIndex();
    QString dir = m_model->filePath(index);
    QFileInfo info(dir);
    if (info.isFile()) {
        dir = info.absolutePath();
    }
    emit newFolderRequested(dir);
}

void ProjectExplorer::onDelete() {
    QString path = currentFilePath();
    if (path.isEmpty()) return;

    QFileInfo info(path);
    QString name = info.fileName();

    QMessageBox::StandardButton btn = QMessageBox::question(this,
        "Delete " + name,
        "Are you sure you want to delete '" + name + "'?",
        QMessageBox::Yes | QMessageBox::No);

    if (btn == QMessageBox::Yes) {
        emit deleteRequested(path);
    }
}

void ProjectExplorer::onRename() {
    QString path = currentFilePath();
    if (path.isEmpty()) return;

    QFileInfo info(path);
    QString oldName = info.fileName();

    bool ok;
    QString newName = QInputDialog::getText(this, "Rename",
        "New name:", QLineEdit::Normal, oldName, &ok);

    if (ok && !newName.isEmpty() && newName != oldName) {
        QString newPath = info.absolutePath() + "/" + newName;
        emit renameRequested(path);
    }
}

void ProjectExplorer::onRefresh() {
    if (!m_projectRoot.isEmpty()) {
        m_model->setRootPath(QString());
        m_model->setRootPath(m_projectRoot);
        setRootIndex(m_model->index(m_projectRoot));
    }
}

} // namespace picolab
