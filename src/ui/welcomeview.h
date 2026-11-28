#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QLabel>
#include <QStringList>
#include <QPushButton>
#include <QListWidget>
#include <QScrollArea>

namespace picolab {

class WelcomeView : public QWidget {
    Q_OBJECT

public:
    explicit WelcomeView(QWidget* parent = nullptr);
    ~WelcomeView() override;

    // Show/hide the setup-check warnings box (missing external tools)
    void setEnvironmentWarnings(const QStringList& warnings);

signals:
    void newProjectRequested();
    void openProjectRequested();
    void openRecentProject(const QString& path);
    void openSettingsRequested();

private:
    void setupUi();
    void setupRecentProjects();
    void applyStyles();

    QListWidget* m_recentProjectsList = nullptr;
    QLabel* m_versionLabel = nullptr;
    QLabel* m_envLabel = nullptr;
};

} // namespace picolab