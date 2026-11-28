#include <QtTest/QtTest>
#include <QTemporaryDir>
#include "project.h"
#include "projectmanager.h"
#include "projecttemplate.h"
#include "config.h"
#include "logger.h"
#include "paths.h"

using namespace picolab;

class TestProject : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        Logger::initialize(QTemporaryDir().path(), LogLevel::Debug);
        Config::initialize("PicoLabTest", "Test");
        Paths::initialize();
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void init() {
        // Clean up temp dir
    }

    void testCreateProject() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        auto project = Project::create("TestProject", tempDir.path(), Project::Type::PicoApplication);
        QVERIFY(project != nullptr);

        QCOMPARE(project->metadata().name, QString("TestProject"));
        QCOMPARE(project->metadata().type, Project::Type::PicoApplication);
        QVERIFY(!project->projectFilePath().isEmpty());
        QVERIFY(!project->projectDir().isEmpty());

        // Save project
        QVERIFY(project->save());
        QVERIFY(QFile::exists(project->projectFilePath()));
    }

    void testLoadProject() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        auto project = Project::create("LoadTest", tempDir.path());
        QVERIFY(project->save());

        QString projectFile = project->projectFilePath();

        // Load in new project instance
        auto loaded = std::make_unique<Project>();
        QVERIFY(loaded->load(projectFile));

        QCOMPARE(loaded->metadata().name, QString("LoadTest"));
        QCOMPARE(loaded->metadata().type, Project::Type::PicoApplication);
    }

    void testSourceFiles() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        auto project = Project::create("SourceTest", tempDir.path());
        // PicoApplication already has src/main.c and CMakeLists.txt by default
        QStringList sources = project->sourceFiles();
        QVERIFY(sources.contains("src/main.c"));
        QVERIFY(sources.contains("CMakeLists.txt"));

        // Add new source files
        QVERIFY(project->addSourceFile("src/utils.c"));
        QVERIFY(project->addSourceFile("include/config.h"));

        sources = project->sourceFiles();
        QCOMPARE(sources.size(), 4); // main.c, CMakeLists.txt, utils.c, config.h
        QVERIFY(sources.contains("src/main.c"));
        QVERIFY(sources.contains("CMakeLists.txt"));
        QVERIFY(sources.contains("src/utils.c"));
        QVERIFY(sources.contains("include/config.h"));

        QVERIFY(project->removeSourceFile("src/utils.c"));
        sources = project->sourceFiles();
        QCOMPARE(sources.size(), 3);
        QVERIFY(!sources.contains("src/utils.c"));
    }

    void testBuildTargets() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        auto project = Project::create("TargetTest", tempDir.path());

        Project::BuildTarget target;
        target.name = "custom_target";
        target.type = Project::Type::Executable;
        target.sources = {"src/custom.c"};
        target.outputName = "custom_firmware";

        project->addBuildTarget(target);

        QCOMPARE(project->buildTargets().size(), 2); // default + custom
        QVERIFY(project->findBuildTarget("custom_target") != nullptr);
        QCOMPARE(project->findBuildTarget("custom_target")->outputName, QString("custom_firmware"));

        project->removeBuildTarget("custom_target");
        QCOMPARE(project->buildTargets().size(), 1);
    }

    void testProjectManager() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ProjectManager manager;
        auto project = manager.createProject("ManagerTest", tempDir.path());
        QVERIFY(project != nullptr);
        QVERIFY(manager.hasProject());
        QCOMPARE(manager.currentProject()->metadata().name, QString("ManagerTest"));

        QVERIFY(manager.saveProject());

        QVERIFY(manager.closeProject());
        QVERIFY(!manager.hasProject());
    }

    void testProjectTemplates() {
        auto templates = ProjectTemplate::builtInTemplates();
        QVERIFY(!templates.empty());

        // Check for specific templates
        bool hasBlink = false, hasMpu6050 = false;
        for (const auto& tmpl : templates) {
            if (tmpl->info().id == "blink") hasBlink = true;
            if (tmpl->info().id == "mpu6050") hasMpu6050 = true;
        }
        QVERIFY(hasBlink);
        QVERIFY(hasMpu6050);

        // Test template generation
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        for (const auto& tmpl : templates) {
            if (tmpl->info().id == "blink") {
                QJsonObject vars;
                vars["PROJECT_NAME"] = "GeneratedBlink";
                QVERIFY(tmpl->generate(tempDir.path() + "/generated_blink", "GeneratedBlink", &vars));
                QVERIFY(QFile::exists(tempDir.path() + "/generated_blink/CMakeLists.txt"));
                QVERIFY(QFile::exists(tempDir.path() + "/generated_blink/src/main.c"));
                break;
            }
        }
    }

    void testCreateProjectFromWizard() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ProjectManager manager;
        ProjectManager::CreateProjectParams params;
        params.name = "WizardProject";
        params.path = tempDir.path();
        params.displayName = "Wizard Project";
        params.templateId = "blink";
        params.boardType = "pico";
        params.sdkPath = tempDir.path() + "/fake-sdk";

        Project* project = manager.createProjectFromWizard(params);
        QVERIFY(project != nullptr);
        QVERIFY(manager.hasProject());

        QString projectDir = tempDir.path() + "/WizardProject";
        QVERIFY(QDir(projectDir).exists());
        QVERIFY(QFile::exists(projectDir + "/CMakeLists.txt"));  // from template
        QVERIFY(QFile::exists(projectDir + "/src/main.c"));      // from template
        QVERIFY(QFile::exists(project->projectFilePath()));

        QCOMPARE(project->metadata().displayName, QString("Wizard Project"));
        QVERIFY(!project->sourceFiles().isEmpty());

        // Selected SDK path is remembered in the config
        QCOMPARE(Config::instance().buildSettings().picoSdkPath, params.sdkPath);

        // Unknown template must fail cleanly and leave no project behind
        ProjectManager::CreateProjectParams bad = params;
        bad.name = "BadProject";
        bad.templateId = "does-not-exist";
        QVERIFY(manager.createProjectFromWizard(bad) == nullptr);
        QVERIFY(!QDir(tempDir.path() + "/BadProject").exists());
    }
};

QTEST_MAIN(TestProject)
#include "test_project.moc"