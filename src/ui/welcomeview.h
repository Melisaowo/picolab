#pragma once

#include <QWidget>
#include <QStringList>

class QLabel;
class QListWidget;

namespace picolab {

class WelcomeView : public QWidget {
    Q_OBJECT

public:
    explicit WelcomeView(QWidget* parent = nullptr);
    ~WelcomeView() override;

    // Show/hide the setup-check warnings box (missing external tools)
    void setEnvironmentWarnings(const QStringList& warnings);
    void setRecentProjects(const QStringList& paths);

signals:
    void newProjectRequested();
    void openProjectRequested();
    void openRecentProject(const QString& path);
    void openSettingsRequested();

private:
    void setupUi();
    QListWidget* m_recentProjectsList = nullptr;
    QLabel* m_recentEmptyLabel = nullptr;
    QLabel* m_envLabel = nullptr;
};

} // namespace picolab
