// tests/unit/test_config.cpp

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QSaveFile>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QtEnvironmentVariables>
#include <qtemporarydir.h>
#include <qtest.h>
#include <qtestcase.h>

#include "core/Config.hpp"

using astra::Config;

namespace {

// Writes `contents` to a throwaway config file and loads it.
Config::LoadResult loadText(const QByteArray &contents) {
    const QTemporaryDir dir;
    QFile file(dir.filePath("config.toml"));
    if (!file.open(QIODevice::WriteOnly) || file.write(contents) != contents.size()) {
        qFatal("cannot write the temporary config file");
    }
    file.close();
    return Config::load(file.fileName());
}

// Replaces the file by writing a temp file and renaming it, as many editors do.
void saveAtomically(const QString &path, const QByteArray &contents) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(contents) != contents.size() || !file.commit()) {
        qFatal("cannot save the config file");
    }
}

// Writes in place, without replacing the file.
void overwrite(const QString &path, const QByteArray &contents) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(contents) != contents.size()) {
        qFatal("cannot overwrite the config file");
    }
}

} // namespace

class TestConfig : public QObject {
    Q_OBJECT

private slots:
    static void missingFile() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("config.toml");

        const Config::LoadResult result = Config::load(path);

        QVERIFY(result.status == Config::LoadStatus::Missing);
        QVERIFY(result.warnings.isEmpty());
        QVERIFY(!QFile::exists(path));
    }

    static void values_data() {
        QTest::addColumn<QByteArray>("contents");
        QTest::addColumn<QString>("position");
        QTest::addColumn<QString>("timeFormat");
        QTest::addColumn<int>("warnings");

        const Config::BarConfig defaults;
        const QString top = defaults.position;
        const QString format = defaults.timeFormat;

        QTest::newRow("empty file") << QByteArray() << top << format << 0;
        QTest::newRow("empty section") << QByteArray("[bar]\n") << top << format << 0;
        QTest::newRow("both set") << QByteArray("[bar]\nposition = 'bottom'\ntimeFormat = 'hh:mm'\n") << "bottom"
                                  << "hh:mm" << 0;
        QTest::newRow("position is normalized")
            << QByteArray("[bar]\nposition = '  BOTTOM '\n") << "bottom" << format << 0;

        QTest::newRow("section is a string") << QByteArray("bar = 'bottom'\n") << top << format << 1;
        QTest::newRow("section is an array of tables")
            << QByteArray("[[bar]]\nposition = 'bottom'\n") << top << format << 1;
        QTest::newRow("inline table") << QByteArray("bar = { position = 'bottom' }\n") << "bottom" << format << 0;

        QTest::newRow("unknown position") << QByteArray("[bar]\nposition = 'left'\n") << top << format << 1;
        QTest::newRow("position wrong type") << QByteArray("[bar]\nposition = 1\n") << top << format << 1;
        QTest::newRow("format wrong type") << QByteArray("[bar]\ntimeFormat = true\n") << top << format << 1;
        QTest::newRow("format empty") << QByteArray("[bar]\ntimeFormat = ''\n") << top << format << 1;
        QTest::newRow("format blank") << QByteArray("[bar]\ntimeFormat = '   '\n") << top << format << 1;

        QTest::newRow("one bad, one good")
            << QByteArray("[bar]\nposition = 'left'\ntimeFormat = 'hh:mm'\n") << top << "hh:mm" << 1;
        QTest::newRow("both bad") << QByteArray("[bar]\nposition = 1\ntimeFormat = 2\n") << top << format << 2;
    }

    static void values() {
        QFETCH(QByteArray, contents);
        QFETCH(QString, position);
        QFETCH(QString, timeFormat);
        QFETCH(int, warnings);

        const Config::LoadResult result = loadText(contents);

        QVERIFY(result.status == Config::LoadStatus::Ok);
        QCOMPARE(result.bar.position, position);
        QCOMPARE(result.bar.timeFormat, timeFormat);
        QCOMPARE(result.warnings.size(), warnings);
        QVERIFY(result.error.isEmpty());
    }

    static void fontFamily_data() {
        QTest::addColumn<QByteArray>("contents");
        QTest::addColumn<QString>("family");
        QTest::addColumn<int>("warnings");

        const QString fallback = Config::FontConfig{}.family;

        QTest::newRow("empty file") << QByteArray() << fallback << 0;
        QTest::newRow("empty section") << QByteArray("[font]\n") << fallback << 0;
        QTest::newRow("set") << QByteArray("[font]\nfamily = 'Inter'\n") << "Inter" << 0;
        QTest::newRow("trimmed, case kept")
            << QByteArray("[font]\nfamily = '  JetBrains Mono '\n") << "JetBrains Mono" << 0;
        QTest::newRow("section is a string") << QByteArray("font = 'Inter'\n") << fallback << 1;
        QTest::newRow("wrong type") << QByteArray("[font]\nfamily = 12\n") << fallback << 1;
        QTest::newRow("empty") << QByteArray("[font]\nfamily = ''\n") << fallback << 1;
        QTest::newRow("blank") << QByteArray("[font]\nfamily = '   '\n") << fallback << 1;
    }

    static void fontFamily() {
        QFETCH(QByteArray, contents);
        QFETCH(QString, family);
        QFETCH(int, warnings);

        const Config::LoadResult result = loadText(contents);

        QVERIFY(result.status == Config::LoadStatus::Ok);
        QCOMPARE(result.font.family, family);
        QCOMPARE(result.warnings.size(), warnings);
        QVERIFY(result.error.isEmpty());
    }

    static void warningsFromBothSections() {
        const Config::LoadResult result = loadText("[font]\nfamily = 1\n[bar]\nposition = 'left'\n");

        QCOMPARE(result.warnings.size(), 2);
        QVERIFY(result.warnings.at(0).contains("font.family"));
        QVERIFY(result.warnings.at(1).contains("bar.position"));
    }

    static void warningNamesTheKey() {
        const Config::LoadResult result = loadText("[bar]\ntimeFormat = 2\n");

        QCOMPARE(result.warnings.size(), 1);
        QVERIFY(result.warnings.first().contains("bar.timeFormat"));
    }

    static void syntaxError() {
        // The first value is valid, but a broken file must not be half applied.
        const Config::LoadResult result = loadText("[bar]\nposition = 'bottom'\ntimeFormat = \n");

        QVERIFY(result.status == Config::LoadStatus::ParseError);
        QVERIFY2(result.error.startsWith("line 3, column "), qPrintable(result.error));
        QCOMPARE(result.bar.position, Config::BarConfig{}.position);
    }

    static void createsDefaultFile() {
        const QTemporaryDir dir;
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(dir.path()));

        const Config config;

        QCOMPARE(config.path(), dir.filePath("astraeus/config.toml"));
        const Config::LoadResult result = Config::load(config.path());
        QVERIFY(result.status == Config::LoadStatus::Ok);
        QVERIFY(result.warnings.isEmpty());
        QCOMPARE(result.font.family, Config::FontConfig{}.family);
        QCOMPARE(result.bar.position, Config::BarConfig{}.position);
        QCOMPARE(result.bar.timeFormat, Config::BarConfig{}.timeFormat);
    }

    static void readsExistingFileWithoutOverwritingIt() {
        const QTemporaryDir dir;
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(dir.path()));
        QVERIFY(QDir(dir.path()).mkpath("astraeus"));
        const QByteArray contents = "[font]\nfamily = 'Inter'\n[bar]\nposition = 'bottom'\ntimeFormat = 'hh:mm'\n";
        saveAtomically(Config::configPath(), contents);

        const Config config;

        QCOMPARE(config.fontFamily(), QString("Inter"));
        QCOMPARE(config.barPosition(), QString("bottom"));
        QCOMPARE(config.barTimeFormat(), QString("hh:mm"));
        QFile file(config.path());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), contents);
    }

    static void reloadEmitsOnlyForChangedValues() {
        const QTemporaryDir dir;
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(dir.path()));
        const Config config;
        const QSignalSpy font(&config, &Config::fontFamilyChanged);
        const QSignalSpy position(&config, &Config::barPositionChanged);
        const QSignalSpy format(&config, &Config::barTimeFormatChanged);

        saveAtomically(config.path(), "[font]\nfamily = 'Inter'\n");
        QTRY_COMPARE(font.size(), 1);
        QCOMPARE(config.fontFamily(), QString("Inter"));
        QCOMPARE(position.size(), 0);
        QCOMPARE(format.size(), 0);

        // A second save checks that the file is still watched after being replaced.
        saveAtomically(config.path(), "[font]\nfamily = 'Inter'\n[bar]\nposition = 'bottom'\n");
        QTRY_COMPARE(position.size(), 1);
        QCOMPARE(config.barPosition(), QString("bottom"));
        QCOMPARE(font.size(), 1);
        QCOMPARE(format.size(), 0);

        overwrite(config.path(), "[font]\nfamily = 'Inter'\n[bar]\nposition = 'bottom'\ntimeFormat = 'hh:mm'\n");
        QTRY_COMPARE(format.size(), 1);
        QCOMPARE(config.barTimeFormat(), QString("hh:mm"));
        QCOMPARE(font.size(), 1);
        QCOMPARE(position.size(), 1);
    }

    static void parseErrorKeepsPreviousValues() {
        const QTemporaryDir dir;
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(dir.path()));
        const Config config;
        saveAtomically(config.path(), "[font]\nfamily = 'Inter'\n");
        QTRY_COMPARE(config.fontFamily(), QString("Inter"));

        saveAtomically(config.path(), "[font]\nfamily = \n");
        QTest::qWait(500); // longer than the reload debounce
        QCOMPARE(config.fontFamily(), QString("Inter"));

        saveAtomically(config.path(), "[font]\nfamily = 'Fira Sans'\n");
        QTRY_COMPARE(config.fontFamily(), QString("Fira Sans"));
    }

    static void deletedFileRestoresDefaults() {
        const QTemporaryDir dir;
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(dir.path()));
        const Config config;
        saveAtomically(config.path(), "[bar]\nposition = 'bottom'\n");
        QTRY_COMPARE(config.barPosition(), QString("bottom"));

        QVERIFY(QFile::remove(config.path()));

        QTRY_COMPARE(config.barPosition(), Config::BarConfig{}.position);
    }

    static void pathUsesXdgConfigHome() {
        qputenv("XDG_CONFIG_HOME", "/tmp/xdg");

        QCOMPARE(Config::configPath(), QString("/tmp/xdg/astraeus/config.toml"));
    }

    static void pathFallsBackToHome() {
        qunsetenv("XDG_CONFIG_HOME");

        QCOMPARE(Config::configPath(), QDir::homePath() + "/.config/astraeus/config.toml");
    }
};

// The reload tests need an event loop for the file watcher and the debounce timer.
QTEST_GUILESS_MAIN(TestConfig)

#include "test_config.moc"
