// tests/unit/test_args.cpp

#include <QCoreApplication>
#include <QTest>
#include <qcoreapplication.h>

#include "cli/Args.hpp"

using astra::cli::Args;
using astra::cli::Command;
using astra::cli::ConfigCommand;

namespace {

// parseArgs expects argv[0] to be the program name.
Args parse(const QStringList &arguments) { return astra::cli::parseArgs(QStringList{"astra"} + arguments); }

} // namespace

class TestArgs : public QObject {
    Q_OBJECT

private slots:
    static void initTestCase() {
        QCoreApplication::setApplicationName("astraeus");
        QCoreApplication::setApplicationVersion("test");
    }

    static void run_data() {
        QTest::addColumn<QStringList>("arguments");
        QTest::addColumn<bool>("daemonize");

        QTest::newRow("no arguments") << QStringList{} << false;
        QTest::newRow("run") << QStringList{"run"} << false;
        QTest::newRow("-d") << QStringList{"-d"} << true;
        QTest::newRow("--daemon run") << QStringList{"--daemon", "run"} << true;
        QTest::newRow("--daemon") << QStringList{"--daemon"} << true;
        QTest::newRow("run -d") << QStringList{"run", "-d"} << true;
    }

    static void run() {
        QFETCH(QStringList, arguments);
        QFETCH(bool, daemonize);

        const Args args = parse(arguments);

        QVERIFY(!args.early_exit);
        QVERIFY(args.command == Command::Run);
        QVERIFY(args.configCommand == ConfigCommand::None);
        QCOMPARE(args.daemonize, daemonize);
    }

    static void config_data() {
        QTest::addColumn<QString>("subcommand");
        QTest::addColumn<int>("expected");

        QTest::newRow("open") << "open" << static_cast<int>(ConfigCommand::Open);
        QTest::newRow("validate") << "validate" << static_cast<int>(ConfigCommand::Validate);
    }

    static void config() {
        QFETCH(QString, subcommand);
        QFETCH(int, expected);

        const Args args = parse({"config", subcommand});

        QVERIFY(!args.early_exit);
        QVERIFY(args.command == Command::Config);
        QCOMPARE(static_cast<int>(args.configCommand), expected);
        QVERIFY(!args.daemonize);
    }

    static void popup_data() {
        QTest::addColumn<QStringList>("arguments");
        QTest::addColumn<QString>("action");
        QTest::addColumn<QString>("target");
        QTest::addColumn<QString>("monitor");

        QTest::newRow("open") << QStringList{"open", "volume"} << "open" << "volume" << "";
        QTest::newRow("close") << QStringList{"close", "volume"} << "close" << "volume" << "";
        QTest::newRow("toggle") << QStringList{"toggle", "volume"} << "toggle" << "volume" << "";
        QTest::newRow("-m after") << QStringList{"open", "volume", "-m", "DP-1"} << "open" << "volume" << "DP-1";
        QTest::newRow("-m before") << QStringList{"-m", "DP-1", "open", "volume"} << "open" << "volume" << "DP-1";
        QTest::newRow("--monitor=") << QStringList{"open", "volume", "--monitor=DP-1"} << "open" << "volume" << "DP-1";
        QTest::newRow("other target") << QStringList{"toggle", "network"} << "toggle" << "network" << "";
    }

    static void popup() {
        QFETCH(QStringList, arguments);
        QFETCH(QString, action);
        QFETCH(QString, target);
        QFETCH(QString, monitor);

        const Args args = parse(arguments);

        QVERIFY(!args.early_exit);
        QVERIFY(args.command == Command::Popup);
        QCOMPARE(args.popupAction, action);
        QCOMPARE(args.popupTarget, target);
        QCOMPARE(args.monitor, monitor);
        QVERIFY(args.configCommand == ConfigCommand::None);
        QVERIFY(!args.daemonize);
    }

    static void earlyExit_data() {
        QTest::addColumn<QStringList>("arguments");
        QTest::addColumn<int>("code");

        QTest::newRow("-h") << QStringList{"-h"} << 0;
        QTest::newRow("--help") << QStringList{"--help"} << 0;
        QTest::newRow("-v") << QStringList{"-v"} << 0;
        QTest::newRow("--version") << QStringList{"--version"} << 0;

        QTest::newRow("help with command") << QStringList{"config", "--help"} << 0;

        QTest::newRow("unknown command") << QStringList{"bogus"} << 1;
        QTest::newRow("unknown option") << QStringList{"--bogus"} << 1;
        QTest::newRow("config alone") << QStringList{"config"} << 1;
        QTest::newRow("config bogus") << QStringList{"config", "bogus"} << 1;
        QTest::newRow("open without target") << QStringList{"open"} << 1;
        QTest::newRow("close without target") << QStringList{"close"} << 1;
        QTest::newRow("toggle without target") << QStringList{"toggle"} << 1;
        QTest::newRow("-m without value") << QStringList{"open", "volume", "-m"} << 1;
        QTest::newRow("run with extra") << QStringList{"run", "foo"} << 1;
        QTest::newRow("config open with extra") << QStringList{"config", "open", "extra"} << 1;
        QTest::newRow("config validate with extra") << QStringList{"config", "validate", "typo"} << 1;
        QTest::newRow("open with extra") << QStringList{"open", "volume", "extra"} << 1;
        QTest::newRow("close with extra") << QStringList{"close", "volume", "extra"} << 1;
        QTest::newRow("toggle with extra") << QStringList{"toggle", "volume", "extra"} << 1;
        QTest::newRow("monitor alone") << QStringList{"-m", "DP-1"} << 1;
        QTest::newRow("monitor with run") << QStringList{"run", "-m", "DP-1"} << 1;
        QTest::newRow("monitor with config open") << QStringList{"config", "open", "--monitor", "DP-1"} << 1;
        QTest::newRow("monitor with config validate") << QStringList{"--monitor=DP-1", "config", "validate"} << 1;
        QTest::newRow("daemon with config") << QStringList{"-d", "config", "validate"} << 1;
        QTest::newRow("daemon with config open") << QStringList{"config", "open", "--daemon"} << 1;
        QTest::newRow("daemon with open") << QStringList{"-d", "open", "volume"} << 1;
        QTest::newRow("daemon with close") << QStringList{"-d", "close", "volume"} << 1;
        QTest::newRow("daemon with popup") << QStringList{"-d", "toggle", "volume"} << 1;
    }

    static void earlyExit() {
        QFETCH(QStringList, arguments);
        QFETCH(int, code);

        const Args args = parse(arguments);

        QVERIFY(args.early_exit.has_value());
        QCOMPARE(args.early_exit, std::optional{code});
    }
};

// No application object, matching how main() calls parseArgs.
QTEST_APPLESS_MAIN(TestArgs)

#include "test_args.moc"
