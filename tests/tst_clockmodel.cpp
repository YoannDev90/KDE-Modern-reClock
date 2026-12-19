#include <QtTest>

#include "clockmodel.h"

class TestClockModel : public QObject {
    Q_OBJECT
private slots:
    void stripsSecondsAndZone_data();
    void stripsSecondsAndZone();
    void expandsTheTimezoneGroup();
    void dropsInvalidAndDuplicateOrderEntries();
    void visibilityFollowsConfig();
    void defaultOrderListsEveryElement();
    void uppercaseDayIsApplied();
};

void TestClockModel::stripsSecondsAndZone_data()
{
    QTest::addColumn<QString>("input");
    QTest::addColumn<QString>("expected");

    QTest::newRow("12h with seconds") << "hh:mm:ss AP" << "hh:mm AP";
    QTest::newRow("24h with seconds") << "HH:mm:ss" << "HH:mm";
    QTest::newRow("seconds and zone") << "hh:mm:ss AP z" << "hh:mm AP";
    QTest::newRow("lowercase am/pm") << "h:mm:ss a" << "h:mm a";
    QTest::newRow("quoted separator") << "HH'h'mm ss" << "HH'h'mm";
    QTest::newRow("milliseconds") << "HH:mm:ss.zzz" << "HH:mm";
    QTest::newRow("no seconds") << "HH:mm" << "HH:mm";
    QTest::newRow("empty") << "" << "";
}

void TestClockModel::stripsSecondsAndZone()
{
    QFETCH(QString, input);
    QFETCH(QString, expected);
    QCOMPARE(ClockModel::stripSecondsAndZone(input), expected);
}

void TestClockModel::expandsTheTimezoneGroup()
{
    ClockModel model;
    QVariantMap cfg;
    cfg.insert(QStringLiteral("elementOrder"), QStringLiteral("time,timezone"));
    cfg.insert(QStringLiteral("showTime"), true);
    cfg.insert(QStringLiteral("showTimezone"), true);
    model.setConfig(cfg);

    // "timezone" is one entry in the order but three lines on screen.
    QCOMPARE(model.rowCount(), 4);
}

void TestClockModel::dropsInvalidAndDuplicateOrderEntries()
{
    ClockModel model;
    QVariantMap cfg;
    cfg.insert(QStringLiteral("elementOrder"), QStringLiteral("time, bogus, ,time,DAY"));
    model.setConfig(cfg);

    QCOMPARE(model.rowCount(), 1);
    QVERIFY(!model.data(model.index(0), ClockModel::TextRole).toString().isEmpty());
}

void TestClockModel::visibilityFollowsConfig()
{
    ClockModel model;
    QVariantMap cfg;
    cfg.insert(QStringLiteral("elementOrder"), QStringLiteral("day,time,timezone"));
    cfg.insert(QStringLiteral("showDay"), false);
    cfg.insert(QStringLiteral("showTime"), true);
    cfg.insert(QStringLiteral("showTimezone"), true);
    cfg.insert(QStringLiteral("showTimezoneDay"), false);
    cfg.insert(QStringLiteral("showTimezoneDate"), true);
    cfg.insert(QStringLiteral("showTimezoneTime"), false);
    model.setConfig(cfg);

    QCOMPARE(model.rowCount(), 5);
    const QList<bool> expected{false, true, false, true, false};
    for (int i = 0; i < expected.size(); ++i)
        QCOMPARE(model.data(model.index(i), ClockModel::VisibleRole).toBool(), expected.at(i));
}

void TestClockModel::defaultOrderListsEveryElement()
{
    ClockModel model;
    model.setConfig(QVariantMap());

    // day, date, time, then the three timezone lines.
    QCOMPARE(model.rowCount(), 6);
    QVERIFY(model.roleNames().values().contains(QByteArrayLiteral("text")));
    QVERIFY(model.roleNames().values().contains(QByteArrayLiteral("visible")));
}

void TestClockModel::uppercaseDayIsApplied()
{
    ClockModel model;
    QVariantMap cfg;
    cfg.insert(QStringLiteral("elementOrder"), QStringLiteral("day"));
    cfg.insert(QStringLiteral("showDay"), true);
    cfg.insert(QStringLiteral("dayFormat"), QStringLiteral("dddd"));
    cfg.insert(QStringLiteral("uppercaseDay"), true);
    model.setConfig(cfg);

    const QString text = model.data(model.index(0), ClockModel::TextRole).toString();
    QVERIFY(!text.isEmpty());
    QCOMPARE(text, text.toUpper());
}

QTEST_GUILESS_MAIN(TestClockModel)
#include "tst_clockmodel.moc"
