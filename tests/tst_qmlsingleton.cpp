#include <QtTest>

#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QScopedPointer>
#include <QTemporaryDir>

#include "logger.h"
#include "pluginregistration.h"

namespace {

constexpr auto kUri = "org.kde.plasma.private.modernreclock";

// Same import and singleton use as the config pages: the settings dialog
// creates a QQmlEngine, the pages touch Log while they are being built.
QObject *createLoggerUser(QQmlEngine &engine)
{
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQml
        import org.kde.plasma.private.modernreclock 1.0
        QtObject {
            property int loggerCount: Log.count
        }
    )", QUrl());
    if (component.isError())
        qWarning() << component.errors();
    return component.create();
}

} // namespace

class TestQmlSingleton : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void loggerOutlivesEngineTeardown();
};

void TestQmlSingleton::initTestCase()
{
    registerModernRecClockTypes(kUri);
}

void TestQmlSingleton::loggerOutlivesEngineTeardown()
{
    // First settings dialog: the engine instantiates Log.
    {
        QQmlEngine engine;
        QScopedPointer<QObject> page(createLoggerUser(engine));
        QVERIFY2(page, "the Log singleton could not be resolved");
        // The logger is process-wide, so the engine must not own it: closing
        // the dialog would delete it and the next open would crash.
        QCOMPARE(QQmlEngine::objectOwnership(Logger::instance()),
                 QQmlEngine::CppOwnership);
    }

    // The dialog is gone; the logger must still be usable from C++...
    QCOMPARE(Logger::instance()->count(), 0);

    // ...and a second dialog must resolve the same singleton again.
    {
        QQmlEngine engine;
        QScopedPointer<QObject> page(createLoggerUser(engine));
        QVERIFY2(page, "the Log singleton could not be resolved a second time");
        QCOMPARE(QQmlEngine::objectOwnership(Logger::instance()),
                 QQmlEngine::CppOwnership);
    }
}

int main(int argc, char *argv[])
{
    QTemporaryDir cache;
    qputenv("XDG_CACHE_HOME", cache.path().toUtf8());
    qputenv("QT_QPA_PLATFORM", "offscreen");

    QGuiApplication app(argc, argv);
    TestQmlSingleton testCase;
    return QTest::qExec(&testCase, argc, argv);
}

#include "tst_qmlsingleton.moc"
