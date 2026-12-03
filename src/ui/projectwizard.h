#pragma once

#include <QWizard>
#include <QWizardPage>
#include <QLineEdit>
#include <QFileDialog>
#include <QLabel>
#include <QComboBox>
#include <QListWidget>
#include <QListWidgetItem>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QFormLayout>
#include <QTextEdit>
#include <QPushButton>
#include <QDir>
#include <QStandardPaths>
#include <memory>
#include "projectmanager.h"
#include "projecttemplate.h"

namespace picolab {

// Forward declarations for wizard pages (need to be friends)
class ProjectInfoPage;
class TemplateSelectionPage;
class BoardSelectionPage;
class SdkPathPage;
class SummaryPage;

class ProjectWizard : public QWizard {
    Q_OBJECT

    // Allow wizard pages to access protected members
    friend class ProjectInfoPage;
    friend class TemplateSelectionPage;
    friend class BoardSelectionPage;
    friend class SdkPathPage;
    friend class SummaryPage;

public:
    enum PageId {
        Page_ProjectInfo = 0,
        Page_TemplateSelection = 1,
        Page_BoardSelection = 2,
        Page_SdkPath = 3,
        Page_Summary = 4
    };

    explicit ProjectWizard(QWidget* parent = nullptr);
    ~ProjectWizard() override;

    // Provide the project manager used for project creation.
    // Falls back to searching the parent widget when not set explicitly.
    void setProjectManager(ProjectManager* manager);

    // Get the selected configuration
    struct WizardData {
        QString projectName;
        QString projectLocation;
        QString displayName;
        QString templateId;
        QString boardType;
        QString sdkPath;
    };

    WizardData wizardData() const;

    // Called when wizard finishes successfully
    void accept() override;

private:
    void setupPages();

    // SDK path detection
    QString detectSdkPath() const;

    // Member variables to store wizard data
    QString m_projectName;
    QString m_projectLocation;
    QString m_displayName;
    QString m_templateId;
    QString m_boardType;
    QString m_sdkPath;

protected:
    // UI elements for accessing data (accessible by wizard pages)
    QLineEdit* m_nameEdit = nullptr;
    QLineEdit* m_locationEdit = nullptr;
    QLineEdit* m_displayNameEdit = nullptr;
    QListWidget* m_templateList = nullptr;
    QTextEdit* m_templateDescription = nullptr;
    QComboBox* m_boardCombo = nullptr;
    QLineEdit* m_sdkPathEdit = nullptr;
    QTextEdit* m_summaryText = nullptr;

private:
    // Project manager reference
    ProjectManager* m_projectManager = nullptr;
};

// Forward declarations for wizard pages
class ProjectInfoPage : public QWizardPage {
    Q_OBJECT
public:
    explicit ProjectInfoPage(ProjectWizard* wizard);
    bool validatePage() override;

private:
    ProjectWizard* m_wizard;
};

class TemplateSelectionPage : public QWizardPage {
    Q_OBJECT
    Q_PROPERTY(QString templateId READ templateId NOTIFY templateIdChanged)
public:
    explicit TemplateSelectionPage(ProjectWizard* wizard);
    bool validatePage() override;

    QString templateId() const { return m_templateId; }

signals:
    void templateIdChanged();

private slots:
    void onTemplateSelectionChanged();

private:
    ProjectWizard* m_wizard;
    QString m_templateId;
};

class BoardSelectionPage : public QWizardPage {
    Q_OBJECT
    Q_PROPERTY(QString boardType READ boardType NOTIFY boardTypeChanged)
public:
    explicit BoardSelectionPage(ProjectWizard* wizard);
    void initializePage() override;
    bool validatePage() override;

    QString boardType() const { return m_boardType; }

signals:
    void boardTypeChanged();

private slots:
    void onBoardChanged(int index);

private:
    ProjectWizard* m_wizard;
    QString m_boardType;
};

class SdkPathPage : public QWizardPage {
    Q_OBJECT
public:
    explicit SdkPathPage(ProjectWizard* wizard);
    bool validatePage() override;

private slots:
    void onBrowseSdkPath();

private:
    ProjectWizard* m_wizard;
};

class SummaryPage : public QWizardPage {
    Q_OBJECT
public:
    explicit SummaryPage(ProjectWizard* wizard);
    void initializePage() override;
    bool validatePage() override;

private:
    ProjectWizard* m_wizard;
};

} // namespace picolab