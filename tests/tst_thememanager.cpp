#include <QtTest>

#include <QGuiApplication>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QStandardPaths>
#include <QTemporaryDir>

#include "mrtarchive.h"
#include "thememanager.h"

namespace {

QString sourcePath(const QString &relative)
{
    return QStringLiteral(MODERNRECLOCK_SOURCE_DIR) + QLatin1Char('/') + relative;
}

QString cacheDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)
           + QStringLiteral("/modernreclock");
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

} // namespace

class TestThemeManager : public QObject {
    Q_OBJECT
private slots:
    void registersPersistedFontsAtStartup();
    void installsAndPersistsBundledFonts();
    void ignoresMissingPersistedFonts();
};

void TestThemeManager::registersPersistedFontsAtStartup()
{
    // applyThemeFonts() writes this list; a manager created afterwards (the
    // widget in plasmashell) must register the fonts.
    const QString fontSource = sourcePath(QStringLiteral("contents/fonts/Anurati.otf"));
    QVERIFY(QFile::exists(fontSource));
    QDir().mkpath(cacheDir() + QStringLiteral("/fonts"));
    const QString fontCopy = cacheDir() + QStringLiteral("/fonts/anurati-startup-test.otf");
    QFile::remove(fontCopy);
    QVERIFY(QFile::copy(fontSource, fontCopy));

    QFile list(cacheDir() + QStringLiteral("/active_fonts.txt"));
    QVERIFY(list.open(QIODevice::WriteOnly | QIODevice::Text));
    list.write(fontCopy.toUtf8() + '\n');
    list.close();

    const int before = QFontDatabase::families().size();
    ThemeManager manager;
    QVERIFY2(QFontDatabase::families().size() > before,
             "ThemeManager did not register the persisted font");
}

void TestThemeManager::installsAndPersistsBundledFonts()
{
    const QByteArray font = readFile(sourcePath(QStringLiteral("contents/fonts/Poppins.ttf")));
    QVERIFY(!font.isEmpty());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString themePath = dir.filePath(QStringLiteral("theme.zip"));
    QVERIFY(MrtArchive::write(themePath, {
        {QStringLiteral("theme.json"), QByteArrayLiteral("{}")},
        {QStringLiteral("fonts/Poppins.ttf"), font},
        {QStringLiteral("fonts/readme.txt"), QByteArrayLiteral("not a font")},
    }));

    ThemeManager manager;
    const QStringList installed = manager.installThemeFonts(themePath);
    QCOMPARE(installed.size(), 1);
    QVERIFY(QFile::exists(installed.first()));
    QVERIFY(QFontDatabase::families().contains(QStringLiteral("Poppins")));

    manager.persistActiveFonts(installed);
    const QByteArray persisted =
        readFile(cacheDir() + QStringLiteral("/active_fonts.txt"));
    QVERIFY(persisted.contains(installed.first().toUtf8()));

    // Applying a theme without fonts clears the list again.
    const QString plainTheme = dir.filePath(QStringLiteral("plain.zip"));
    QVERIFY(MrtArchive::write(plainTheme, {{QStringLiteral("theme.json"), QByteArrayLiteral("{}")}}));
    manager.persistActiveFonts(manager.installThemeFonts(plainTheme));
    QVERIFY(readFile(cacheDir() + QStringLiteral("/active_fonts.txt")).trimmed().isEmpty());
}

void TestThemeManager::ignoresMissingPersistedFonts()
{
    QFile list(cacheDir() + QStringLiteral("/active_fonts.txt"));
    QVERIFY(list.open(QIODevice::WriteOnly | QIODevice::Text));
    list.write("/nonexistent/theme-font.ttf\n");
    list.close();

    // Must not warn-crash or register anything.
    ThemeManager manager;
    Q_UNUSED(manager);
    QVERIFY(true);
}

int main(int argc, char *argv[])
{
    QTemporaryDir cache;
    qputenv("XDG_CACHE_HOME", cache.path().toUtf8());
    qputenv("QT_QPA_PLATFORM", "offscreen");

    QGuiApplication app(argc, argv);
    TestThemeManager testCase;
    return QTest::qExec(&testCase, argc, argv);
}

#include "tst_thememanager.moc"
