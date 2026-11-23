#pragma once

#include <QTreeView>
#include <QFileSystemModel>
#include <QMenu>
#include <QAction>

namespace picolab {

class Project;

class ProjectExplorer : public QTreeView {
    Q_OBJECT

public:
    explicit ProjectExplorer(QWidget* parent = nullptr);
    ~ProjectExplorer() override;

    void setProject(Project* project);
    Project* project() const;

    QString currentFilePath() const;

signals:
    void fileOpened(const QString& filePath);
    void fileRequested(const QString& filePath);
    void newFileRequested(const QString& directory);
    void newFolderRequested(const QString& directory);
    void deleteRequested(const QString& filePath);
    void renameRequested(const QString& filePath);

private slots:
    void onDoubleClicked(const QModelIndex& index);
    void onCustomContextMenu(const QPoint& pos);
    void onOpenFile();
    void onNewFile();
    void onNewFolder();
    void onDelete();
    void onRename();
    void onRefresh();

private:
    void setupModel();
    void setupContextMenu();

    QFileSystemModel* m_model = nullptr;
    Project* m_project = nullptr;
    QString m_projectRoot;

    QMenu* m_contextMenu = nullptr;
    QAction* m_openAction = nullptr;
    QAction* m_newFileAction = nullptr;
    QAction* m_newFolderAction = nullptr;
    QAction* m_renameAction = nullptr;
    QAction* m_deleteAction = nullptr;
    QAction* m_refreshAction = nullptr;
};

} // namespace picolab