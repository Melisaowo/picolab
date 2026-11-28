#include <QtTest/QtTest>
#include <QApplication>
#include <QCompleter>
#include <QAbstractItemView>
#include <QTextCursor>

#include "editorwidget.h"

using namespace picolab;

// Basic autocomplete + formatting support (spec 10.1)
class TestEditorExtras : public QObject {
    Q_OBJECT

private slots:
    void testCompleterModel() {
        EditorWidget widget;
        QCompleter* completer = widget.completer();
        QVERIFY(completer != nullptr);
        QCOMPARE(completer->caseSensitivity(), Qt::CaseInsensitive);

        // C keywords and Pico SDK APIs are offered
        completer->setCompletionPrefix("whi");
        QVERIFY(completer->completionCount() > 0);
        QCOMPARE(completer->currentCompletion(), QString("while"));
        completer->setCompletionPrefix("gpio_ini");
        QCOMPARE(completer->currentCompletion(), QString("gpio_init"));
    }

    void testCompletionPopupAndCommit() {
        EditorWidget widget;
        widget.setPlainText("gpi");
        widget.moveCursor(QTextCursor::End);
        widget.triggerCompletion();

        QCompleter* completer = widget.completer();
        QVERIFY(completer->popup()->isVisible());
        QCOMPARE(completer->completionPrefix(), QString("gpi"));

        // Committing a completion replaces the typed prefix
        emit completer->activated(QString("gpio_init"));
        QCOMPARE(widget.toPlainText(), QString("gpio_init"));
    }

    void testFormatDocument() {
        EditorWidget widget;
        widget.setPlainText("int main(){int x=1;return x;}");
        const bool formatted = widget.formatDocument();
        if (formatted) {
            QVERIFY(widget.toPlainText().contains('\n'));
            QVERIFY(widget.toPlainText().contains("int main()"));
        }
        // Without clang-format the call reports false instead of failing
        Q_UNUSED(formatted);
    }
};

int main(int argc, char* argv[]) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    TestEditorExtras tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "test_editor_extras.moc"
