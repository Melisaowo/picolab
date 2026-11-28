#include <QtTest/QtTest>
#include <QApplication>
#include <QComboBox>
#include <QTemporaryDir>
#include <QWizard>

#include "projectwizard.h"
#include "config.h"
#include "logger.h"
#include "paths.h"

using namespace picolab;

// Regression test: the wizard must allow proceeding past the Board Selection
// page (Next was stuck disabled once a board was chosen).
class TestWizardFlow : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        auto* tmp = new QTemporaryDir(); // lives for the test process
        Paths::initialize(tmp->path() + "/data");
        Logger::initialize(tmp->path() + "/logs", LogLevel::Warning);
        Config::initializeWithPath(tmp->path() + "/config", "PicoLab", "PicoLab");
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
};

int main(int argc, char* argv[]) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    TestWizardFlow tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "test_wizard_flow.moc"
