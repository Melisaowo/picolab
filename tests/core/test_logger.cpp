#include <QtTest/QtTest>
#include <QTemporaryDir>
#include "logger.h"

using namespace picolab;

class TestLogger : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;

private slots:
    void initTestCase() {
        QVERIFY(m_tempDir.isValid());
        Logger::initialize(m_tempDir.path(), LogLevel::Trace);
    }

    void cleanupTestCase() {
        Logger::shutdown();
    }

    void testLogLevels() {
        Logger& logger = Logger::instance();

        logger.setLevel(LogLevel::Debug);
        QCOMPARE(logger.level(), LogLevel::Debug);

        logger.setLevel(LogLevel::Warning);
        QCOMPARE(logger.level(), LogLevel::Warning);

        // These should not crash
        LOG_TRACE("Trace message");
        LOG_DEBUG("Debug message");
        LOG_INFO("Info message");
        LOG_WARNING("Warning message");
        LOG_ERROR("Error message");
        LOG_CRITICAL("Critical message");

        // Formatted
        LOG_INFO_F("Formatted: %d, %s", 42, "test");
    }

    void testHandler() {
        Logger& logger = Logger::instance();

        // Reset level to Trace for this test
        logger.setLevel(LogLevel::Trace);

        QStringList receivedMessages;
        logger.setHandler([&receivedMessages](LogLevel level, const QString& msg,
            const QString& file, int line, const char* func) {
            receivedMessages.append(msg);
        });

        LOG_INFO("Test handler message");

        QVERIFY(!receivedMessages.isEmpty());
        QVERIFY(receivedMessages.first().contains("Test handler message"));

        logger.clearHandler();
    }
};

QTEST_MAIN(TestLogger)
#include "test_logger.moc"