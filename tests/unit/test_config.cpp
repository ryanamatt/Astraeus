// tests/unit/test_config.cpp

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QIODevice>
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

    static void pathUsesXdgConfigHome() {
        qputenv("XDG_CONFIG_HOME", "/tmp/xdg");

        QCOMPARE(Config::configPath(), QString("/tmp/xdg/astraeus/config.toml"));
    }

    static void pathFallsBackToHome() {
        qunsetenv("XDG_CONFIG_HOME");

        QCOMPARE(Config::configPath(), QDir::homePath() + "/.config/astraeus/config.toml");
    }
};

QTEST_APPLESS_MAIN(TestConfig);

#include "test_config.moc"
