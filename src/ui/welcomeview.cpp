#include "welcomeview.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace picolab {

WelcomeView::WelcomeView(QWidget* parent)
    : QWidget(parent) {
    setupUi();
}

WelcomeView::~WelcomeView() = default;

void WelcomeView::setupUi() {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    auto* scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    layout->addWidget(scroll);

    auto* viewport = new QWidget(scroll);
    auto* viewportLayout = new QHBoxLayout(viewport);
    viewportLayout->setContentsMargins(28, 28, 28, 24);
    scroll->setWidget(viewport);

    auto* content = new QWidget(viewport);
    content->setMaximumWidth(660);
    viewportLayout->addStretch();
    viewportLayout->addWidget(content, 8);
    viewportLayout->addStretch();

    auto* column = new QVBoxLayout(content);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(12);

    auto* header = new QHBoxLayout();
    header->setSpacing(14);
    auto* logo = new QLabel(content);
    logo->setPixmap(QIcon(":/icons/picolab.svg").pixmap(QSize(42, 42)));
    header->addWidget(logo);

    auto* heading = new QVBoxLayout();
    heading->setSpacing(2);
    auto* title = new QLabel("PicoLab", content);
    title->setObjectName("welcomeTitle");
    heading->addWidget(title);
    auto* subtitle = new QLabel("Raspberry Pi Pico development environment", content);
    subtitle->setObjectName("welcomeSubtitle");
    subtitle->setWordWrap(true);
    heading->addWidget(subtitle);
    header->addLayout(heading, 1);
    column->addLayout(header);
    column->addSpacing(8);

    auto* actions = new QHBoxLayout();
    auto* newProject = new QPushButton("New Project…", content);
    newProject->setProperty("primary", true);
    connect(newProject, &QPushButton::clicked, this, &WelcomeView::newProjectRequested);
    actions->addWidget(newProject);

    auto* openProject = new QPushButton("Open Project…", content);
    connect(openProject, &QPushButton::clicked, this, &WelcomeView::openProjectRequested);
    actions->addWidget(openProject);
    actions->addStretch();
    column->addLayout(actions);
    column->addSpacing(12);

    auto* recentTitle = new QLabel("Recent Projects", content);
    recentTitle->setObjectName("welcomeSectionTitle");
    column->addWidget(recentTitle);

    m_recentEmptyLabel = new QLabel("Projects you open will appear here.", content);
    m_recentEmptyLabel->setObjectName("welcomeSubtitle");
    m_recentEmptyLabel->setWordWrap(true);
    column->addWidget(m_recentEmptyLabel);

    m_recentProjectsList = new QListWidget(content);
    m_recentProjectsList->setObjectName("welcomeRecentList");
    m_recentProjectsList->setAccessibleName("Recent Projects");
    m_recentProjectsList->setTextElideMode(Qt::ElideMiddle);
    m_recentProjectsList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(m_recentProjectsList, &QListWidget::itemActivated, this, [this](QListWidgetItem* item) {
        emit openRecentProject(item->data(Qt::UserRole).toString());
    });
    column->addWidget(m_recentProjectsList);

    m_envLabel = new QLabel(content);
    m_envLabel->setObjectName("welcomeEnvStatus");
    m_envLabel->setTextFormat(Qt::RichText);
    m_envLabel->setWordWrap(true);
    m_envLabel->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    m_envLabel->setFocusPolicy(Qt::StrongFocus);
    connect(m_envLabel, &QLabel::linkActivated, this, &WelcomeView::openSettingsRequested);
    column->addWidget(m_envLabel);
    column->addStretch();

    setRecentProjects({});
    setEnvironmentWarnings({});
}

void WelcomeView::setRecentProjects(const QStringList& paths) {
    m_recentProjectsList->clear();
    for (const QString& path : paths) {
        const QFileInfo project(path);
        auto* item = new QListWidgetItem(
            QString("%1\n%2").arg(project.completeBaseName(), QDir::toNativeSeparators(project.absolutePath())),
            m_recentProjectsList);
        item->setData(Qt::UserRole, path);
        item->setToolTip(QDir::toNativeSeparators(path));
    }

    const int rows = qMin(4, m_recentProjectsList->count());
    if (rows > 0) {
        m_recentProjectsList->setFixedHeight(rows * m_recentProjectsList->sizeHintForRow(0)
                                            + 2 * m_recentProjectsList->frameWidth() + 2);
    }
    m_recentProjectsList->setVisible(rows > 0);
    m_recentEmptyLabel->setVisible(rows == 0);
}

void WelcomeView::setEnvironmentWarnings(const QStringList& warnings) {
    if (warnings.isEmpty()) {
        m_envLabel->hide();
        return;
    }

    QString text = "<b>Firmware setup</b><ul>";
    for (const QString& warning : warnings) {
        text += "<li>" + warning.toHtmlEscaped() + "</li>";
    }
    text += QString("</ul><a href='picolab://settings' style='color:%1'>Open Settings…</a>")
                .arg(qApp->property("theme").toString() == "light" ? "#A05E2E" : "#C87A3E");
    m_envLabel->setText(text);
    m_envLabel->show();
}

} // namespace picolab
