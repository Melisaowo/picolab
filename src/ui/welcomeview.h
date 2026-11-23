#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QListWidget>
#include <QScrollArea>

namespace picolab {

class WelcomeView : public QWidget {
    Q_OBJECT

public:
    explicit WelcomeView(QWidget* parent = nullptr);
    ~WelcomeView() override;

signals:
    void newProjectRequested();
    void openProjectRequested();
    void openRecentProject(const QString& path);

private:
    void setupUi();
    void setupRecentProjects();
    void applyStyles();

    QListWidget* m_recentProjectsList = nullptr;
    QLabel* m_versionLabel = nullptr;
};

} // namespace picolab