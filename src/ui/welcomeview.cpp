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
#include <QPalette>
#include <QColor>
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

    // Setup-check warnings (hidden unless external tools are missing - see
    // setEnvironmentWarnings)
    m_envLabel = new QLabel(this);
    m_envLabel->setObjectName("welcomeEnvStatus");
    m_envLabel->setTextFormat(Qt::RichText);
    m_envLabel->setWordWrap(true);
    m_envLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_envLabel->hide();
    connect(m_envLabel, &QLabel::linkActivated, this, [this](const QString& link) {
        if (link == QLatin1String("picolab://settings")) {
            emit openSettingsRequested();
        }
    });
    mainLayout->addWidget(m_envLabel);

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

    auto* docLink = new QLabel("<a href=\"https://github.com/raspberrypi/pico-sdk\" style=\"color:#C87A3E;\">Pico SDK Documentation</a>");
    docLink->setOpenExternalLinks(true);
    docLink->setAlignment(Qt::AlignCenter);
    linksLayout->addWidget(docLink);

    auto* repoLink = new QLabel("<a href=\"https://github.com\" style=\"color:#C87A3E;\">PicoLab Repository</a>");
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

void WelcomeView::setEnvironmentWarnings(const QStringList& warnings) {
    if (!m_envLabel) return;
    if (warnings.isEmpty()) {
        m_envLabel->hide();
        return;
    }
    QString text = "<div style='background:#3A2A1E; border:1px solid #C87A3E;"
                   " border-radius:6px; padding:10px;'>"
                   "<b style='color:#C87A3E;'>Setup check</b>"
                   "<ul style='color:#D8C8B8; margin:6px 0 0 0;'>";
    for (const QString& warning : warnings) {
        text += "<li>" + warning.toHtmlEscaped() + "</li>";
    }
    text += "</ul><div style='margin-top:6px;'>"
            "<a href='picolab://settings' style='color:#C87A3E;'>Open Settings&hellip;</a>"
            "</div></div>";
    m_envLabel->setText(text);
    m_envLabel->show();
}

void WelcomeView::applyStyles() {
    // DESIGN_PLAN.md dark theme (copper accent) - no flat-blue defaults
    setStyleSheet(R"(
        #welcomeTitle {
            color: #E8EBEF;
        }
        #welcomeSubtitle {
            color: #7A848E;
        }
        #welcomeVersion {
            color: #4A525A;
        }
        #welcomeSectionTitle {
            color: #7A848E;
            font-size: 16px;
            font-weight: bold;
        }
        #welcomeButton {
            background-color: #C87A3E;
            color: #0D0F11;
            border: none;
            border-radius: 2px;
            font-size: 14px;
            font-weight: bold;
            padding: 10px 20px;
        }
        #welcomeButton:hover {
            background-color: #9A5E2E;
        }
        #welcomeButton:pressed {
            background-color: #7C4A24;
        }
        #welcomeRecentList {
            border: 1px solid #2A3038;
            border-radius: 2px;
            background-color: #0D0F11;
            color: #E8EBEF;
            font-size: 13px;
        }
        #welcomeRecentList::item {
            padding: 8px;
            border-bottom: 1px solid #2A3038;
        }
        #welcomeRecentList::item:selected {
            background-color: #3A4A5A;
            color: #E8EBEF;
        }
        #welcomeRecentList::item:hover {
            background-color: #1C2229;
        }
    )");

    // Rich-text links pick up the palette link color (copper per DESIGN_PLAN)
    QPalette pal = palette();
    pal.setColor(QPalette::Link, QColor("#C87A3E"));
    pal.setColor(QPalette::LinkVisited, QColor("#C87A3E"));
    setPalette(pal);
}

} // namespace picolab