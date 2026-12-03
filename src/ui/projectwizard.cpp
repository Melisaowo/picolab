#include "projectwizard.h"
#include "projectmanager.h"
#include "projecttemplate.h"
#include "config.h"
#include "paths.h"
#include "logger.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace picolab {

// ============================================================================
// ProjectWizard Implementation
// ============================================================================

ProjectWizard::ProjectWizard(QWidget* parent)
    : QWizard(parent), m_projectManager(nullptr) {
    setWindowTitle("New Project Wizard");
    setMinimumSize(700, 550);
    setWizardStyle(QWizard::ModernStyle);
    setOption(QWizard::NoBackButtonOnStartPage, false);
    setOption(QWizard::NoCancelButton, false);
    setOption(QWizard::HaveHelpButton, false);

    // Get project manager from parent MainWindow
    if (parent) {
        m_projectManager = parent->findChild<ProjectManager*>();
    }

    setupPages();
}

ProjectWizard::~ProjectWizard() = default;

void ProjectWizard::setProjectManager(ProjectManager* manager) {
    m_projectManager = manager;
}

ProjectWizard::WizardData ProjectWizard::wizardData() const {
    WizardData data;
    data.projectName = m_projectName;
    data.projectLocation = m_projectLocation;
    data.displayName = m_displayName;
    data.templateId = m_templateId;
    data.boardType = m_boardType;
    data.sdkPath = m_sdkPath;
    return data;
}

void ProjectWizard::accept() {
    // Store final values before accepting
    m_projectName = m_nameEdit->text().trimmed();
    m_projectLocation = m_locationEdit->text().trimmed();
    m_displayName = m_displayNameEdit->text().trimmed();

    if (m_displayName.isEmpty()) {
        m_displayName = m_projectName;
    }

    // Get template selection
    QListWidgetItem* currentItem = m_templateList->currentItem();
    if (currentItem) {
        m_templateId = currentItem->data(Qt::UserRole).toString();
    }

    // Get board selection
    m_boardType = m_boardCombo->currentData().toString();

    // Get SDK path
    m_sdkPath = m_sdkPathEdit->text().trimmed();

    // Create the project using ProjectManager's wizard-driven creation
    if (m_projectManager && !m_templateId.isEmpty()) {
        ProjectManager::CreateProjectParams params;
        params.name = m_projectName;
        params.path = m_projectLocation;
        params.displayName = m_displayName;
        params.templateId = m_templateId;
        params.boardType = m_boardType;
        params.sdkPath = m_sdkPath;
        params.type = Project::Type::PicoApplication;

        Project* project = m_projectManager->createProjectFromWizard(params);
        if (!project) {
            QMessageBox::critical(this, "Error", "Failed to create project. Check the output console for details.");
            return;
        }

        LOG_INFO_F("Project created successfully: %s", qPrintable(project->projectFilePath()));
    }

    QWizard::accept();
}

void ProjectWizard::setupPages() {
    setPage(Page_ProjectInfo, new ProjectInfoPage(this));
    setPage(Page_TemplateSelection, new TemplateSelectionPage(this));
    setPage(Page_BoardSelection, new BoardSelectionPage(this));
    setPage(Page_SdkPath, new SdkPathPage(this));
    setPage(Page_Summary, new SummaryPage(this));

    // Set start page
    setStartId(Page_ProjectInfo);
}

QString ProjectWizard::detectSdkPath() const {
    // Check environment variable first
    QString envPath = qgetenv("PICO_SDK_PATH");
    if (!envPath.isEmpty() && QDir(envPath).exists()) {
        return envPath;
    }

    // Check common installation paths
    QStringList commonPaths = {
        "/opt/pico-sdk",
        "/usr/local/pico-sdk",
        Paths::dataDir() + "/pico-sdk",
    };

    for (const QString& path : commonPaths) {
        if (QDir(path).exists()) {
            return path;
        }
    }

    // Check config for previously saved SDK path
    QString savedPath = Config::instance().get<QString>("build/sdkPath", "");
    if (!savedPath.isEmpty() && QDir(savedPath).exists()) {
        return savedPath;
    }

    return "";
}

// ============================================================================
// ProjectInfoPage Implementation
// ============================================================================

ProjectInfoPage::ProjectInfoPage(ProjectWizard* wizard)
    : QWizardPage(wizard), m_wizard(wizard) {
    setTitle("Project Information");
    setSubTitle("Enter the basic information for your new project.");

    QVBoxLayout* layout = new QVBoxLayout(this);
    QFormLayout* formLayout = new QFormLayout();

    // Project name
    m_wizard->m_nameEdit = new QLineEdit(this);
    m_wizard->m_nameEdit->setPlaceholderText("e.g., my_pico_project");
    m_wizard->m_nameEdit->setToolTip("Project name (used for directory and executable name). Only alphanumeric characters and underscores.");
    connect(m_wizard->m_nameEdit, &QLineEdit::textChanged, this, [this]() {
        // Auto-generate display name from project name
        if (m_wizard->m_displayNameEdit->text().isEmpty() ||
            m_wizard->m_displayNameEdit->text() == m_wizard->m_nameEdit->text()) {
            QString displayName = m_wizard->m_nameEdit->text();
            displayName.replace('_', ' ');
            displayName = displayName.toLower();
            // Capitalize first letter of each word
            QStringList words = displayName.split(' ');
            for (QString& word : words) {
                if (!word.isEmpty()) {
                    word[0] = word[0].toUpper();
                }
            }
            m_wizard->m_displayNameEdit->setText(words.join(' '));
        }
        completeChanged();
    });
    formLayout->addRow("Project Name:", m_wizard->m_nameEdit);

    // Project location
    QHBoxLayout* locationLayout = new QHBoxLayout();
    m_wizard->m_locationEdit = new QLineEdit(this);
    m_wizard->m_locationEdit->setPlaceholderText(Paths::projectsDir());
    m_wizard->m_locationEdit->setToolTip("Directory where the project will be created");
    locationLayout->addWidget(m_wizard->m_locationEdit);

    QPushButton* browseBtn = new QPushButton("Browse...", this);
    connect(browseBtn, &QPushButton::clicked, this, [this]() {
        QString dir = QFileDialog::getExistingDirectory(this, "Select Project Location",
            m_wizard->m_locationEdit->text().isEmpty() ? Paths::projectsDir() : m_wizard->m_locationEdit->text());
        if (!dir.isEmpty()) {
            m_wizard->m_locationEdit->setText(dir);
        }
    });
    locationLayout->addWidget(browseBtn);
    formLayout->addRow("Location:", locationLayout);

    // Display name
    m_wizard->m_displayNameEdit = new QLineEdit(this);
    m_wizard->m_displayNameEdit->setPlaceholderText("e.g., My Pico Project");
    m_wizard->m_displayNameEdit->setToolTip("Human-readable project name shown in the UI");
    formLayout->addRow("Display Name:", m_wizard->m_displayNameEdit);

    layout->addLayout(formLayout);

    // Validation label
    QLabel* validationLabel = new QLabel(this);
    validationLabel->setWordWrap(true);
    validationLabel->setStyleSheet("color: #cc0000;");
    validationLabel->setVisible(false);
    layout->addWidget(validationLabel);

    // Register fields for validation
    registerField("projectName*", m_wizard->m_nameEdit);
    registerField("projectLocation*", m_wizard->m_locationEdit);
    registerField("displayName", m_wizard->m_displayNameEdit);

    setLayout(layout);
}

bool ProjectInfoPage::validatePage() {
    QString name = m_wizard->m_nameEdit->text().trimmed();
    QString location = m_wizard->m_locationEdit->text().trimmed();

    if (name.isEmpty()) {
        QMessageBox::warning(this, "Invalid Input", "Please enter a project name.");
        return false;
    }

    // Validate project name (alphanumeric and underscore only)
    QRegularExpression nameRegex("^[a-zA-Z][a-zA-Z0-9_]*$");
    if (!nameRegex.match(name).hasMatch()) {
        QMessageBox::warning(this, "Invalid Project Name",
            "Project name must start with a letter and contain only letters, numbers, and underscores.");
        return false;
    }

    if (location.isEmpty()) {
        QMessageBox::warning(this, "Invalid Input", "Please select a project location.");
        return false;
    }

    // Check if directory exists or can be created
    QDir dir(location);
    if (!dir.exists()) {
        if (!dir.mkpath(".")) {
            QMessageBox::warning(this, "Invalid Location",
                "Cannot create the specified directory. Please choose a different location.");
            return false;
        }
    }

    // Check if project directory already exists
    QString projectDir = location + "/" + name;
    if (QDir(projectDir).exists()) {
        QMessageBox::StandardButton btn = QMessageBox::question(this, "Directory Exists",
            QString("A directory named '%1' already exists in the selected location. "
                    "Do you want to overwrite it?").arg(name),
            QMessageBox::Yes | QMessageBox::No);
        if (btn != QMessageBox::Yes) {
            return false;
        }
    }

    return true;
}

// ============================================================================
// TemplateSelectionPage Implementation
// ============================================================================

TemplateSelectionPage::TemplateSelectionPage(ProjectWizard* wizard)
    : QWizardPage(wizard), m_wizard(wizard) {
    setTitle("Template Selection");
    setSubTitle("Choose a project template to start with.");

    QHBoxLayout* mainLayout = new QHBoxLayout(this);

    // Left side - template list
    QGroupBox* listGroup = new QGroupBox("Available Templates", this);
    QVBoxLayout* listLayout = new QVBoxLayout(listGroup);

    m_wizard->m_templateList = new QListWidget(this);
    m_wizard->m_templateList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_wizard->m_templateList->setMinimumWidth(250);
    connect(m_wizard->m_templateList, &QListWidget::currentItemChanged,
            this, &TemplateSelectionPage::onTemplateSelectionChanged);
    listLayout->addWidget(m_wizard->m_templateList);

    mainLayout->addWidget(listGroup, 1);

    // Right side - template preview
    QGroupBox* previewGroup = new QGroupBox("Template Preview", this);
    QVBoxLayout* previewLayout = new QVBoxLayout(previewGroup);

    m_wizard->m_templateDescription = new QTextEdit(this);
    m_wizard->m_templateDescription->setReadOnly(true);
    m_wizard->m_templateDescription->setMaximumHeight(300);
    previewLayout->addWidget(m_wizard->m_templateDescription);

    QLabel* tagsLabel = new QLabel(this);
    tagsLabel->setWordWrap(true);
    tagsLabel->setStyleSheet("color: #666; font-size: 11px;");
    previewLayout->addWidget(tagsLabel);
    m_wizard->m_templateDescription->setProperty("tagsLabel", QVariant::fromValue<QLabel*>(tagsLabel));

    mainLayout->addWidget(previewGroup, 1);

    // Populate template list
    auto templates = ProjectTemplate::builtInTemplates();
    for (const auto& tmpl : templates) {
        const auto& info = tmpl->info();
        QListWidgetItem* item = new QListWidgetItem(info.name, m_wizard->m_templateList);
        item->setData(Qt::UserRole, info.id);
        item->setToolTip(info.description);

        // Set category as secondary info
        item->setData(Qt::UserRole + 1, info.category);
        item->setData(Qt::UserRole + 2, info.tags.join(", "));
    }

    // Select first item by default
    if (m_wizard->m_templateList->count() > 0) {
        m_wizard->m_templateList->setCurrentRow(0);
    }

    setLayout(mainLayout);
    // Register a dynamic property for the template ID
    registerField("templateId*", this, "templateId");
}

void TemplateSelectionPage::onTemplateSelectionChanged() {
    QListWidgetItem* item = m_wizard->m_templateList->currentItem();
    if (!item) return;

    QString templateId = item->data(Qt::UserRole).toString();

    // Update the property
    if (m_templateId != templateId) {
        m_templateId = templateId;
        emit templateIdChanged();
    }

    // Find the template and show its details
    auto templates = ProjectTemplate::builtInTemplates();
    for (const auto& tmpl : templates) {
        if (tmpl->info().id == templateId) {
            const auto& info = tmpl->info();

            QString html = QString("<h3>%1</h3>"
                                   "<p><b>Category:</b> %2</p>"
                                   "<p>%3</p>")
                .arg(info.name)
                .arg(info.category)
                .arg(info.description);

            m_wizard->m_templateDescription->setHtml(html);

            // Update tags label
            QLabel* tagsLabel = m_wizard->m_templateDescription->property("tagsLabel").value<QLabel*>();
            if (tagsLabel) {
                tagsLabel->setText(QString("<b>Tags:</b> %1").arg(info.tags.join(", ")));
            }
            break;
        }
    }

    emit completeChanged();
}

bool TemplateSelectionPage::validatePage() {
    if (!m_wizard->m_templateList->currentItem()) {
        QMessageBox::warning(this, "No Template Selected", "Please select a project template.");
        return false;
    }
    return true;
}

// ============================================================================
// BoardSelectionPage Implementation
// ============================================================================

BoardSelectionPage::BoardSelectionPage(ProjectWizard* wizard)
    : QWizardPage(wizard), m_wizard(wizard), m_boardType("pico") {
    setTitle("Board Selection");
    setSubTitle("Select the target board for your project.");

    QVBoxLayout* layout = new QVBoxLayout(this);

    QFormLayout* formLayout = new QFormLayout();

    m_wizard->m_boardCombo = new QComboBox(this);
    m_wizard->m_boardCombo->addItem("Raspberry Pi Pico (RP2040)", "pico");
    m_wizard->m_boardCombo->addItem("Raspberry Pi Pico W (RP2040 + WiFi)", "pico_w");
    m_wizard->m_boardCombo->addItem("Raspberry Pi Pico 2 (RP2350)", "pico2");
    m_wizard->m_boardCombo->addItem("Custom Board...", "custom");
    connect(m_wizard->m_boardCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BoardSelectionPage::onBoardChanged);
    formLayout->addRow("Target Board:", m_wizard->m_boardCombo);

    layout->addLayout(formLayout);

    // Board info display
    QGroupBox* infoGroup = new QGroupBox("Board Information", this);
    QVBoxLayout* infoLayout = new QVBoxLayout(infoGroup);

    QLabel* infoLabel = new QLabel(this);
    infoLabel->setWordWrap(true);
    infoLabel->setTextFormat(Qt::RichText);
    infoLayout->addWidget(infoLabel);
    m_wizard->m_boardCombo->setProperty("infoLabel", QVariant::fromValue<QLabel*>(infoLabel));

    layout->addWidget(infoGroup);
    layout->addStretch();

    // Initialize with first board
    onBoardChanged(0);

    setLayout(layout);
    // Register with the change signal so the wizard re-evaluates Next
    // Note: no "*" (mandatory) marker - the field always holds the combo's
    // current value; the mandatory check misbehaves for property-only fields
    // and left Next permanently disabled.
    registerField("boardType", this, "boardType", SIGNAL(boardTypeChanged()));
}

void BoardSelectionPage::initializePage() {
    const bool requiresPicoW = field("templateId").toString() == QLatin1String("quad_wifi");
    auto* combo = m_wizard->m_boardCombo;
    if (requiresPicoW) {
        combo->setCurrentIndex(combo->findData(QStringLiteral("pico_w")));
    }
    combo->setEnabled(!requiresPicoW);
}

void BoardSelectionPage::onBoardChanged(int index) {
    Q_UNUSED(index);
    QString boardId = m_wizard->m_boardCombo->currentData().toString();

    // Update the property
    if (m_boardType != boardId) {
        m_boardType = boardId;
        emit boardTypeChanged();
        emit completeChanged();
    }

    QLabel* infoLabel = m_wizard->m_boardCombo->property("infoLabel").value<QLabel*>();
    if (!infoLabel) return;

    QString infoHtml;
    if (boardId == "pico") {
        infoHtml = "<b>Raspberry Pi Pico</b><br/>"
                   "MCU: RP2040 (Dual-core ARM Cortex-M0+ @ 133 MHz)<br/>"
                   "Flash: 2 MB<br/>"
                   "RAM: 264 KB<br/>"
                   "GPIO: 26 multi-function pins<br/>"
                   "Interfaces: 2×SPI, 2×I2C, 2×UART, 3×ADC, 16×PWM";
    } else if (boardId == "pico_w") {
        infoHtml = "<b>Raspberry Pi Pico W</b><br/>"
                   "MCU: RP2040 (Dual-core ARM Cortex-M0+ @ 133 MHz)<br/>"
                   "Wireless: Infineon CYW43439 (2.4 GHz WiFi 802.11n + Bluetooth 5.2)<br/>"
                   "Flash: 2 MB<br/>"
                   "RAM: 264 KB<br/>"
                   "GPIO: 26 multi-function pins<br/>"
                   "Interfaces: 2×SPI, 2×I2C, 2×UART, 3×ADC, 16×PWM";
    } else if (boardId == "pico2") {
        infoHtml = "<b>Raspberry Pi Pico 2</b><br/>"
                   "MCU: RP2350 (Dual-core ARM Cortex-M33 @ 150 MHz + Dual-core Hazard3 RISC-V)<br/>"
                   "Flash: 4 MB<br/>"
                   "RAM: 520 KB<br/>"
                   "GPIO: 26 multi-function pins<br/>"
                   "Interfaces: 2×SPI, 2×I2C, 2×UART, 4×ADC, 16×PWM, PIO<br/>"
                   "Security: Arm TrustZone, SHA-256, TRNG";
    } else if (boardId == "custom") {
        infoHtml = "<b>Custom Board</b><br/>"
                   "Select this option for custom RP2040/RP2350-based boards.<br/>"
                   "You will need to configure the board definition in CMakeLists.txt manually.";
    }

    infoLabel->setText(infoHtml);
}

bool BoardSelectionPage::validatePage() {
    // All options are valid, including custom
    return true;
}

// ============================================================================
// SdkPathPage Implementation
// ============================================================================

SdkPathPage::SdkPathPage(ProjectWizard* wizard)
    : QWizardPage(wizard), m_wizard(wizard) {
    setTitle("Pico SDK Path");
    setSubTitle("Configure the Pico SDK location. It will be auto-detected if possible.");

    QVBoxLayout* layout = new QVBoxLayout(this);

    QFormLayout* formLayout = new QFormLayout();

    m_wizard->m_sdkPathEdit = new QLineEdit(this);
    m_wizard->m_sdkPathEdit->setPlaceholderText("Auto-detected or enter path manually");
    m_wizard->m_sdkPathEdit->setToolTip("Path to the Pico SDK installation");

    QString detectedPath = m_wizard->detectSdkPath();
    if (!detectedPath.isEmpty()) {
        m_wizard->m_sdkPathEdit->setText(detectedPath);
        m_wizard->m_sdkPathEdit->setToolTip("Auto-detected: " + detectedPath);
    }

    QHBoxLayout* sdkLayout = new QHBoxLayout();
    sdkLayout->addWidget(m_wizard->m_sdkPathEdit);

    QPushButton* browseBtn = new QPushButton("Browse...", this);
    connect(browseBtn, &QPushButton::clicked, this, &SdkPathPage::onBrowseSdkPath);
    sdkLayout->addWidget(browseBtn);

    formLayout->addRow("SDK Path:", sdkLayout);
    layout->addLayout(formLayout);

    // Info label
    QLabel* infoLabel = new QLabel(this);
    infoLabel->setWordWrap(true);
    infoLabel->setStyleSheet("color: #666; font-size: 11px;");
    infoLabel->setText("The Pico SDK is required for building projects. "
                       "If not auto-detected, download it from <a href='https://github.com/raspberrypi/pico-sdk'>github.com/raspberrypi/pico-sdk</a> "
                       "and select the root directory (containing CMakeLists.txt).");
    infoLabel->setOpenExternalLinks(true);
    layout->addWidget(infoLabel);

    layout->addStretch();

    setLayout(layout);
    registerField("sdkPath", m_wizard->m_sdkPathEdit);
}

void SdkPathPage::onBrowseSdkPath() {
    QString dir = QFileDialog::getExistingDirectory(this, "Select Pico SDK Directory",
        m_wizard->m_sdkPathEdit->text().isEmpty() ? QCoreApplication::applicationDirPath() : m_wizard->m_sdkPathEdit->text());
    if (!dir.isEmpty()) {
        // Verify it's a valid SDK directory
        if (QFileInfo(dir + "/CMakeLists.txt").exists() ||
            QFileInfo(dir + "/external/pico_sdk_import.cmake").exists()) {
            m_wizard->m_sdkPathEdit->setText(dir);
        } else {
            QMessageBox::warning(this, "Invalid SDK Directory",
                "The selected directory does not appear to be a valid Pico SDK installation. "
                "Please select the root directory of the Pico SDK (containing CMakeLists.txt).");
        }
    }
}

bool SdkPathPage::validatePage() {
    // SDK path is optional - can be configured later in settings
    QString sdkPath = m_wizard->m_sdkPathEdit->text().trimmed();
    if (!sdkPath.isEmpty() && !QDir(sdkPath).exists()) {
        QMessageBox::warning(this, "Invalid Path", "The specified SDK path does not exist.");
        return false;
    }
    return true;
}

// ============================================================================
// SummaryPage Implementation
// ============================================================================

SummaryPage::SummaryPage(ProjectWizard* wizard)
    : QWizardPage(wizard), m_wizard(wizard) {
    setTitle("Summary");
    setSubTitle("Review your project configuration before creating the project.");

    QVBoxLayout* layout = new QVBoxLayout(this);

    m_wizard->m_summaryText = new QTextEdit(this);
    m_wizard->m_summaryText->setReadOnly(true);
    m_wizard->m_summaryText->setStyleSheet("font-family: monospace; font-size: 12px;");
    layout->addWidget(m_wizard->m_summaryText);

    setLayout(layout);
}

void SummaryPage::initializePage() {
    QString projectName = m_wizard->field("projectName").toString();
    QString projectLocation = m_wizard->field("projectLocation").toString();
    QString displayName = m_wizard->field("displayName").toString();
    QString templateId = m_wizard->field("templateId").toString();
    QString boardType = m_wizard->field("boardType").toString();
    QString sdkPath = m_wizard->field("sdkPath").toString();

    // Get template name for display
    QString templateName = templateId;
    auto templates = ProjectTemplate::builtInTemplates();
    for (const auto& tmpl : templates) {
        if (tmpl->info().id == templateId) {
            templateName = tmpl->info().name;
            break;
        }
    }

    // Get board name for display
    QString boardName = boardType;
    for (int i = 0; i < m_wizard->m_boardCombo->count(); ++i) {
        if (m_wizard->m_boardCombo->itemData(i).toString() == boardType) {
            boardName = m_wizard->m_boardCombo->itemText(i);
            break;
        }
    }

    QString summary = QString(
        "Project Name: %1\n"
        "Display Name: %2\n"
        "Location: %3\n"
        "Template: %4 (%5)\n"
        "Target Board: %6\n"
        "SDK Path: %7\n"
        "\n"
        "The project will be created at: %8/%1"
    ).arg(projectName)
     .arg(displayName.isEmpty() ? projectName : displayName)
     .arg(projectLocation)
     .arg(templateName)
     .arg(templateId)
     .arg(boardName)
     .arg(sdkPath.isEmpty() ? "(not set - can be configured later)" : sdkPath)
     .arg(projectLocation);

    m_wizard->m_summaryText->setPlainText(summary);
}

bool SummaryPage::validatePage() {
    return true;
}

} // namespace picolab