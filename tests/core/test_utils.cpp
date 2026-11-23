#include <QtTest/QtTest>
#include "utils.h"

using namespace picolab::utils;

class TestUtils : public QObject {
    Q_OBJECT

private slots:
    void testStringUtilities() {
        QCOMPARE(toKebabCase("HelloWorld"), QString("hello-world"));
        QCOMPARE(toKebabCase("hello_world"), QString("hello-world"));
        QCOMPARE(toKebabCase("Hello World Test"), QString("hello-world-test"));
        QCOMPARE(toKebabCase("  spaces  "), QString("spaces"));

        QCOMPARE(toPascalCase("hello_world"), QString("HelloWorld"));
        QCOMPARE(toPascalCase("hello-world"), QString("HelloWorld"));
        QCOMPARE(toPascalCase("hello world"), QString("HelloWorld"));
        QCOMPARE(toPascalCase("simple"), QString("Simple"));

        QCOMPARE(toSnakeCase("HelloWorld"), QString("hello_world"));
        QCOMPARE(toSnakeCase("hello-world"), QString("hello_world"));
        QCOMPARE(toSnakeCase("Hello World"), QString("hello_world"));

        // Test escapeHtml - just verify it doesn't crash and produces output
        QString escaped = escapeHtml("<>&\"'");
        QVERIFY(!escaped.isEmpty());
        QVERIFY(escaped.length() > 5); // Should be expanded to entities

        // escapeJson test
        QCOMPARE(escapeJson("line1\nline2\ttab"), QString("line1\\nline2\\ttab"));
    }

    void testFileUtilities() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QString testFile = tempDir.path() + "/test.txt";
        QString content = "Hello\nWorld\nTest";

        QVERIFY(writeFile(testFile, content));
        QVERIFY(QFile::exists(testFile));

        QString readContent;
        QVERIFY(readFile(testFile, readContent));
        QCOMPARE(readContent, content);

        QCOMPARE(fileSize(testFile), (qint64)content.length());
        QCOMPARE(fileExtension(testFile), QString("txt"));
        QCOMPARE(fileName(testFile), QString("test.txt"));
        QCOMPARE(fileBaseName(testFile), QString("test"));
        QCOMPARE(parentDir(testFile), tempDir.path());

        QVERIFY(isAbsolutePath(testFile));
        QVERIFY(!isAbsolutePath("relative/path.txt"));

        QCOMPARE(resolvePath("/base", "relative/path"), QString("/base/relative/path"));
        QCOMPARE(resolvePath("/base", "/absolute"), QString("/absolute"));
    }

    void testVersion() {
        Version v1{1, 2, 3, "alpha"};
        QCOMPARE(v1.toString(), QString("1.2.3-alpha"));
        QVERIFY(v1.isValid());

        Version v2{2, 0, 0};
        QCOMPARE(v2.toString(), QString("2.0.0"));
        QVERIFY(v1 < v2);
        QVERIFY(!(v2 < v1));

        auto parsed = Version::fromString("3.4.5-beta");
        QVERIFY(parsed.has_value());
        QCOMPARE(parsed->major, 3);
        QCOMPARE(parsed->minor, 4);
        QCOMPARE(parsed->patch, 5);
        QCOMPARE(parsed->suffix, QString("beta"));

        QVERIFY(!Version::fromString("invalid").has_value());
        QVERIFY(!Version::fromString("1.2").has_value());
    }

    void testProcessResult() {
        // Test basic process execution
        ProcessResult result = runProcess("echo", {"hello world"});
        QCOMPARE(result.exitCode, 0);
        QVERIFY(result.stdoutOutput.contains("hello world"));
        QVERIFY(result.stderrOutput.isEmpty());

        // Test shell command
        ProcessResult result2 = runShellCommand("echo shell test");
        QCOMPARE(result2.exitCode, 0);
        QVERIFY(result2.stdoutOutput.contains("shell test"));
    }

    void testFormatUtilities() {
        QCOMPARE(formatDuration(500), QString("500 ms"));
        QCOMPARE(formatDuration(1500), QString("1 s"));
        QCOMPARE(formatDuration(65000), QString("1 min 5 s"));
        QCOMPARE(formatDuration(3661000), QString("1 h 1 min"));

        QCOMPARE(formatBytes(500), QString("500 B"));
        QCOMPARE(formatBytes(1500), QString("1.5 KB"));
        QCOMPARE(formatBytes(1500000), QString("1.4 MB"));
        QCOMPARE(formatBytes(1500000000), QString("1.4 GB"));
    }

    void testJsonUtilities() {
        QString json = "{\"name\":\"test\",\"value\":42,\"array\":[1,2,3]}";
        auto doc = parseJson(json);
        QVERIFY(doc.has_value());
        QCOMPARE(doc->object()["name"].toString(), QString("test"));
        QCOMPARE(doc->object()["value"].toInt(), 42);

        QString compact = jsonToString(*doc, true);
        QVERIFY(!compact.contains('\n'));

        QString pretty = jsonToString(*doc, false);
        QVERIFY(pretty.contains('\n'));
    }
};

QTEST_MAIN(TestUtils)
#include "test_utils.moc"