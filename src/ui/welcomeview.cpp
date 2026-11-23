#include "welcomeview.h"
#include "projectmanager.h"
#include "config.h"
#include "logger.h"
#include "version.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QListWidget>
#include <QListWidgetItem>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>
#include <QPixmap>

namespace picolab {

WelcomeView::WelcomeView(QWidget* parent)
    : QWidget(parent) {
    setupUi();
    setupRecentProjects();
    applyStyles();
}

WelcomeView::~WelcomeView() = default;

void WelcomeView::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
    mainLayout->setSpacing(20);
    mainLayout->setContentsMargins(40, 40, 40, 40);

    // Logo / Title
    auto* titleLabel = new QLabel("PicoLab");
    titleLabel->setObjectName("welcomeTitle");
    titleLabel->setAlignment(Qt::AlignCenter);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(36);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    mainLayout->addWidget(titleLabel);

    // Subtitle
    auto* subtitleLabel = new QLabel("Professional Development Environment for Raspberry Pi Pico");
    subtitleLabel->setObjectName("welcomeSubtitle");
    subtitleLabel->setAlignment(Qt::AlignCenter);
    QFont subFont = subtitleLabel->font();
    subFont.setPointSize(14);
    subtitleLabel->setFont(subFont);
    mainLayout->addWidget(subtitleLabel);

    // Version
    m_versionLabel = new QLabel(QString("Version %1").arg(picolab::versionString()));
    m_versionLabel->setObjectName("welcomeVersion");
    m_versionLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(m_versionLabel);

    mainLayout->addSpacing(20);

    // Action buttons
    auto* actionsLayout = new QHBoxLayout();
    actionsLayout->setAlignment(Qt::AlignCenter);
    actionsLayout->setSpacing(16);

    auto* newProjectBtn = new QPushButton("New Project");
    newProjectBtn->setObjectName("welcomeButton");
    newProjectBtn->setMinimumSize(180, 50);
    newProjectBtn->setIcon(QIcon::fromTheme("document-new"));
    connect(newProjectBtn, &QPushButton::clicked, this, &WelcomeView::newProjectRequested);
    actionsLayout->addWidget(newProjectBtn);

    auto* openProjectBtn = new QPushButton("Open Project");
    openProjectBtn->setObjectName("welcomeButton");
    openProjectBtn->setMinimumSize(180, 50);
    openProjectBtn->setIcon(QIcon::fromTheme("document-open"));
    connect(openProjectBtn, &QPushButton::clicked, this, &WelcomeView::openProjectRequested);
    actionsLayout->addWidget(openProjectBtn);

    mainLayout->addLayout(actionsLayout);

    mainLayout->addSpacing(30);

    // Recent projects
    auto* recentLabel = new QLabel("Recent Projects");
    recentLabel->setObjectName("welcomeSectionTitle");
    recentLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(recentLabel);

    m_recentProjectsList = new QListWidget();
    m_recentProjectsList->setObjectName("welcomeRecentList");
    m_recentProjectsList->setMaximumHeight(200);
    m_recentProjectsList->setIconSize(QSize(24, 24));
    connect(m_recentProjectsList, &QListWidget::itemDoubleClicked,
            this, [this](QListWidgetItem* item) {
                QString path = item->data(Qt::UserRole).toString();
                if (!path.isEmpty()) {
                    emit openRecentProject(path);
                }
            });
    mainLayout->addWidget(m_recentProjectsList);

    mainLayout->addStretch();

    // Links
    auto* linksLayout = new QHBoxLayout();
    linksLayout->setAlignment(Qt::AlignCenter);
    linksLayout->setSpacing(24);

    auto* docLink = new QLabel("<a href=\"https://github.com/raspberrypi/pico-sdk\">Pico SDK Documentation</a>");
    docLink->setOpenExternalLinks(true);
    docLink->setAlignment(Qt::AlignCenter);
    linksLayout->addWidget(docLink);

    auto* repoLink = new QLabel("<a href=\"https://github.com\">PicoLab Repository</a>");
    repoLink->setOpenExternalLinks(true);
    repoLink->setAlignment(Qt::AlignCenter);
    linksLayout->addWidget(repoLink);

    mainLayout->addLayout(linksLayout);
}

void WelcomeView::setupRecentProjects() {
    m_recentProjectsList->clear();

    // Would get from ProjectManager - for now empty
    // In real implementation, connect to ProjectManager::recentProjectsChanged
}

void WelcomeView::applyStyles() {
    setStyleSheet(R"(
        #welcomeTitle {
            color: #2c3e50;
        }
        #welcomeSubtitle {
            color: #7f8c8d;
        }
        #welcomeVersion {
            color: #95a5a6;
        }
        #welcomeSectionTitle {
            color: #2c3e50;
            font-size: 16px;
            font-weight: bold;
        }
        #welcomeButton {
            background-color: #3498db;
            color: white;
            border: none;
            border-radius: 6px;
            font-size: 14px;
            font-weight: bold;
            padding: 10px 20px;
        }
        #welcomeButton:hover {
            background-color: #2980b9;
        }
        #welcomeButton:pressed {
            background-color: #1c6ea4;
        }
        #welcomeRecentList {
            border: 1px solid #bdc3c7;
            border-radius: 4px;
            background-color: white;
            font-size: 13px;
        }
        #welcomeRecentList::item {
            padding: 8px;
            border-bottom: 1px solid #ecf0f1;
        }
        #welcomeRecentList::item:selected {
            background-color: #3498db;
            color: white;
        }
        #welcomeRecentList::item:hover {
            background-color: #e8f4fd;
        }
    )");
}

} // namespace picolab