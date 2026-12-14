#include <QtTest/QtTest>
#include <QApplication>
#include <QAction>
#include <QComboBox>
#include <QFileInfo>
#include <QFile>
#include <QListWidget>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QWizard>

#include "projectwizard.h"
#include "buildmanager.h"
#include "editor.h"
#include "editormanager.h"
#include "editorwidget.h"
#include "mainwindow.h"
#include "projectexplorer.h"
#include "config.h"
#include "logger.h"
#include "paths.h"

using namespace picolab;

// Regression test: the wizard must allow proceeding past the Board Selection
// page (Next was stuck disabled once a board was chosen).
class TestWizardFlow : public QObject {
    Q_OBJECT

    QTemporaryDir m_tempDir;

private slots:
    void initTestCase() {
        QVERIFY(m_tempDir.isValid());
        Paths::initialize(m_tempDir.path() + "/data");
        Logger::initialize(m_tempDir.path() + "/logs", LogLevel::Warning);
        Config::initializeWithPath(m_tempDir.path() + "/config", "PicoLab", "PicoLab");
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void boardPageAllowsNext() {
        ProjectWizard wizard;
        wizard.setStartId(ProjectWizard::Page_BoardSelection);
        wizard.show();
        QVERIFY(QTest::qWaitForWindowExposed(&wizard));

        QCOMPARE(wizard.currentId(), int(ProjectWizard::Page_BoardSelection));

        auto* nextBtn = wizard.button(QWizard::NextButton);
        qDebug() << "boardType property:" << wizard.currentPage()->property("boardType")
                 << "next enabled:" << nextBtn->isEnabled();
        QVERIFY2(nextBtn->isEnabled(),
                 "Next must be enabled on the Board Selection page (boardType field filled)");

        // Choosing each board keeps Next enabled and clicking it advances
        auto* combo = wizard.currentPage()->findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        for (int i = 0; i < combo->count(); ++i) {
            combo->setCurrentIndex(i);
            if (combo->currentData().toString() == "custom") continue; // custom may add fields
            QVERIFY2(nextBtn->isEnabled(),
                     qPrintable(QString("Next disabled after selecting board '%1'")
                                    .arg(combo->currentData().toString())));
            wizard.next();
            QCOMPARE(wizard.currentId(), int(ProjectWizard::Page_SdkPath));
            wizard.back();
            QCOMPARE(wizard.currentId(), int(ProjectWizard::Page_BoardSelection));
        }
    }
    void wifiQuadTemplateCreatesPicoWProject() {
        ProjectWizard wizard;
        wizard.setStartId(ProjectWizard::Page_TemplateSelection);
        wizard.show();
        auto* list = wizard.currentPage()->findChild<QListWidget*>();
        QVERIFY(list);
        const auto matches = list->findItems("Pico W Wi-Fi Quadcopter", Qt::MatchExactly);
        QCOMPARE(matches.size(), 1);
        list->setCurrentItem(matches.front());
        wizard.next();
        QCOMPARE(wizard.currentId(), int(ProjectWizard::Page_BoardSelection));
        auto* combo = wizard.currentPage()->findChild<QComboBox*>();
        QVERIFY(combo);
        QCOMPARE(combo->currentData().toString(), QStringLiteral("pico_w"));
        QVERIFY(!combo->isEnabled());

        QTemporaryDir root;
        QVERIFY(root.isValid());
        ProjectManager manager;
        ProjectManager::CreateProjectParams params;
        params.name = "WifiQuad";
        params.path = root.path();
        params.boardType = "pico_w";
        params.templateId = "quad_wifi";
        auto* project = manager.createProjectFromWizard(params);
        QVERIFY(project);
        const QString path = root.filePath("WifiQuad/");
        for (const QString& name : {"CMakeLists.txt", "index.html", "wifi.c", "flight/main.c",
                                    "flight/controls.h", "dhcpserver/LICENSE", "wiring.svg"}) {
            QVERIFY2(QFileInfo::exists(path + name), qPrintable(name));
        }
    }

    void projectOpenSurvivesWelcomeSwap() {
        // Regression: opening the first project swapped the central widget
        // (welcome view <-> editor tabs) and crashed on a destroyed widget.
        QTemporaryDir projRoot;
        QVERIFY(projRoot.isValid());

        MainWindow window;
        window.initialize();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        ProjectManager::CreateProjectParams params;
        params.name = "CrashProbe";
        params.path = projRoot.path();
        params.boardType = "pico";
        Project* project = window.projectManager()->createProjectFromWizard(params);
        QVERIFY(project != nullptr);
        const QString projectFile = project->projectFilePath();
        QCoreApplication::processEvents();
        QVERIFY(window.centralWidget() != nullptr);

        // Closing it swaps back to the welcome view - must not touch freed widgets
        QVERIFY(window.projectManager()->closeProject());
        QCoreApplication::processEvents();
        QVERIFY(window.centralWidget() != nullptr);

        auto* recent = window.findChild<QListWidget*>("welcomeRecentList");
        QVERIFY(recent && recent->isVisible());
        QVERIFY(recent->count() > 0);
        QCOMPARE(recent->item(0)->data(Qt::UserRole).toString(), projectFile);
        recent->setCurrentRow(0);
        recent->setFocus();
        QTest::keyClick(recent, Qt::Key_Return);
        QTRY_VERIFY(window.projectManager()->hasProject());
        QCOMPARE(window.projectManager()->currentProject()->projectFilePath(), projectFile);
    }

    void generatedFirmwareRunsAfterReopen() {
        const QString sdkPath = BuildManager::autoDetectPicoSdkPath();
        if (sdkPath.isEmpty()
            || QStandardPaths::findExecutable("arm-none-eabi-gcc").isEmpty()
            || QStandardPaths::findExecutable("arm-none-eabi-g++").isEmpty()
            || QStandardPaths::findExecutable("ninja").isEmpty()) {
            QSKIP("Firmware lifecycle requires the Pico SDK, ARM GCC/G++, and Ninja");
        }

        QTemporaryDir root;
        QVERIFY(root.isValid());
        MainWindow window;
        window.initialize();
        auto* projects = window.projectManager();
        auto* builder = window.buildManager();
        // Emulation consumes the ELF. Disable picotool to keep this build offline.
        builder->addCmakeArg("-DPICO_NO_PICOTOOL=1");

        ProjectManager::CreateProjectParams params;
        params.name = "ReopenQuad";
        params.path = root.path();
        params.displayName = "Reopen Quadcopter";
        params.templateId = "quadcopter";
        params.boardType = "pico";
        params.sdkPath = sdkPath;
        const Project* project = projects->createProjectFromWizard(params);
        QVERIFY(project);
        const QString projectFile = project->projectFilePath();
        const QString buildDir = project->buildDir();
        const QString target = project->activeBuildTarget();
        QCOMPARE(target, params.name);
        QVERIFY(QFileInfo::exists(projectFile));
        QVERIFY(QFileInfo::exists(project->projectDir() + "/src/main.c"));
        QVERIFY(builder->findElfFile(target).isEmpty());

        QAction* buildAction = nullptr;
        QAction* runAction = nullptr;
        QAction* stopAction = nullptr;
        for (auto* action : window.findChildren<QAction*>()) {
            if (action->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_B)) buildAction = action;
            if (action->shortcut() == QKeySequence(Qt::Key_F5)) runAction = action;
            if (action->shortcut() == QKeySequence(Qt::SHIFT | Qt::Key_F5)) stopAction = action;
        }
        QVERIFY(buildAction && buildAction->isEnabled());
        QVERIFY(runAction && stopAction);

        QSignalSpy finished(builder, &BuildManager::buildFinished);
        QSignalSpy output(builder, &BuildManager::buildOutput);
        buildAction->trigger();
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 90000);
        const auto& result = builder->lastResult();
        QStringList buildLog;
        for (const auto& line : output) {
            buildLog.append(line.first().toString());
        }
        QVERIFY2(result.status == BuildManager::BuildStatus::Success,
                 qPrintable(buildLog.join('\n') + "\n" + result.errorOutput));
        const QString elf = builder->findElfFile(target);
        QVERIFY(QFileInfo(elf).size() > 0);
        QVERIFY(result.artifacts.contains(elf));

        QVERIFY(runAction->isEnabled());
        runAction->trigger();
        QTest::qWait(50);
        QVERIFY(stopAction->isEnabled());
        QVERIFY(!runAction->isEnabled());

        QVERIFY(projects->closeProject());
        QVERIFY(!projects->hasProject());
        QCOMPARE(builder->buildDirectory(), Paths::buildsDir());
        QVERIFY(!stopAction->isEnabled());
        QVERIFY(!runAction->isEnabled());

        QVERIFY(projects->openProject(projectFile));
        project = projects->currentProject();
        QVERIFY(project);
        QCOMPARE(project->metadata().displayName, params.displayName);
        QCOMPARE(project->activeBuildTarget(), target);
        QCOMPARE(builder->buildDirectory(), buildDir);
        QCOMPARE(builder->findElfFile(target), elf);
        QVERIFY(runAction->isEnabled());
        runAction->trigger();
        QTest::qWait(50);
        QVERIFY(stopAction->isEnabled());
        QVERIFY(!runAction->isEnabled());
        QCOMPARE(finished.count(), 1);
        stopAction->trigger();
        QVERIFY(runAction->isEnabled());
    }

    void quadcopterFilesOpenFromExplorer() {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        MainWindow window;
        window.initialize();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        ProjectManager::CreateProjectParams params;
        params.name = "ExplorerQuad";
        params.path = root.path();
        params.templateId = "quadcopter";
        const auto* project = window.projectManager()->createProjectFromWizard(params);
        QVERIFY(project);

        auto* explorer = window.projectExplorer();
        auto* model = qobject_cast<QFileSystemModel*>(explorer->model());
        QVERIFY(model);
        QTRY_VERIFY(model->rowCount(explorer->rootIndex()) >= 3);
        const auto src = model->index(project->projectDir() + "/src");
        QVERIFY(src.isValid());
        explorer->expand(src);
        if (model->canFetchMore(src)) model->fetchMore(src);

        const QStringList files = {"README.md", "CMakeLists.txt", "src/main.c"};
        for (const auto& file : files) {
            const QString path = project->projectDir() + "/" + file;
            const QModelIndex parent = file.startsWith("src/") ? src : explorer->rootIndex();
            QTRY_VERIFY(model->rowCount(parent) > 0);
            const QModelIndex index = model->index(path);
            QVERIFY(index.isValid());
            QVERIFY(!model->fileInfo(index).isDir());
            emit explorer->doubleClicked(index);
            auto* editor = window.editorManager()->currentEditor();
            QVERIFY(editor);
            QCOMPARE(editor->filePath(), path);
            QFile source(path);
            QVERIFY(source.open(QIODevice::ReadOnly | QIODevice::Text));
            const QString contents = QString::fromUtf8(source.readAll());
            QVERIFY(!contents.isEmpty());
            QCOMPARE(editor->widget()->toPlainText(), contents);
        }

        auto* editor = window.editorManager()->currentEditor();
        editor->widget()->appendPlainText("\n// saved from the editor");
        QVERIFY(editor->isModified());
        QVERIFY(editor->saveFile());
        QVERIFY(!editor->isModified());
        QFile saved(editor->filePath());
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QVERIFY(saved.readAll().contains("// saved from the editor"));

        auto* tabs = window.centralWidget()->findChild<QTabWidget*>();
        QVERIFY(tabs);
        const int index = tabs->indexOf(editor->widget());
        QVERIFY(index >= 0);
        emit tabs->tabCloseRequested(index);
        QCOMPARE(tabs->count(), 2);
        QCOMPARE(window.editorManager()->editors().size(), 2);
    }
};

int main(int argc, char* argv[]) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    TestWizardFlow tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "test_wizard_flow.moc"
