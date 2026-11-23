#include "aboutdialog.h"
#include "version.h"
#include <QLabel>
#include <QVBoxLayout>
#include <QDialogButtonBox>
#include <QTabWidget>
#include <QTextBrowser>
#include <QPixmap>
#include <QApplication>
#include <QStyle>

namespace picolab {

AboutDialog::AboutDialog(QWidget* parent)
    : QDialog(parent) {
    setWindowTitle("About PicoLab");
    setMinimumSize(500, 400);
    setModal(true);
    setupUi();
}

AboutDialog::~AboutDialog() = default;

void AboutDialog::setupUi() {
    auto* layout = new QVBoxLayout(this);

    // Main info
    auto* mainWidget = new QWidget();
    auto* mainLayout = new QVBoxLayout(mainWidget);
    mainLayout->setAlignment(Qt::AlignCenter);

    // Icon
    auto* iconLabel = new QLabel();
    QPixmap icon = QApplication::style()->standardIcon(QStyle::SP_ComputerIcon).pixmap(64, 64);
    iconLabel->setPixmap(icon);
    iconLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(iconLabel);

    // Title
    auto* titleLabel = new QLabel("PicoLab");
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(24);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(titleLabel);

    // Version
    auto* versionLabel = new QLabel(QString("Version %1").arg(picolab::versionString()));
    versionLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(versionLabel);

    // Build info
    auto* buildLabel = new QLabel(QString("Built on %1").arg(picolab::buildDate()));
    buildLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(buildLabel);

    // Description
    auto* descLabel = new QLabel(
        "Professional desktop development environment for<br>"
        "Raspberry Pi Pico and RP2040-based embedded systems."
    );
    descLabel->setAlignment(Qt::AlignCenter);
    descLabel->setWordWrap(true);
    mainLayout->addWidget(descLabel);

    mainLayout->addSpacing(20);

    // Tabs for additional info
    auto* tabWidget = new QTabWidget();

    // License tab
    auto* licenseTab = new QTextBrowser();
    licenseTab->setOpenExternalLinks(true);
    licenseTab->setHtml(R"(
        <h3>License</h3>
        <p>PicoLab is free and open-source software licensed under the MIT License.</p>
        <pre>
MIT License

Copyright (c) 2024 PicoLab Contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
        </pre>
    )");
    tabWidget->addTab(licenseTab, "License");

    // Dependencies tab
    auto* depsTab = new QTextBrowser();
    depsTab->setOpenExternalLinks(true);
    depsTab->setHtml(R"(
        <h3>Dependencies</h3>
        <ul>
            <li><b>Qt 6</b> - Cross-platform application framework</li>
            <li><b>Raspberry Pi Pico SDK</b> - Official SDK for RP2040</li>
            <li><b>ARM GCC</b> - GNU Compiler Collection for ARM</li>
            <li><b>CMake</b> - Cross-platform build system</li>
            <li><b>Ninja</b> - Small build system</li>
        </ul>
        <h3>Third-party Libraries</h3>
        <p>This project uses components from the Raspberry Pi Pico SDK which includes
        various third-party libraries under their respective licenses.</p>
    )");
    tabWidget->addTab(depsTab, "Dependencies");

    // Credits tab
    auto* creditsTab = new QTextBrowser();
    creditsTab->setHtml(R"(
        <h3>Credits</h3>
        <p>PicoLab is developed by the PicoLab team and contributors.</p>
        <p>Special thanks to:</p>
        <ul>
            <li>Raspberry Pi Foundation for the Pico SDK</li>
            <li>The Qt Company for the Qt framework</li>
            <li>ARM for the ARM architecture</li>
            <li>All open-source contributors</li>
        </ul>
    )");
    tabWidget->addTab(creditsTab, "Credits");

    mainLayout->addWidget(tabWidget);

    layout->addWidget(mainWidget);

    // Buttons
    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    layout->addWidget(buttonBox);
}

} // namespace picolab