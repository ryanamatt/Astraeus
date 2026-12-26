// src/cli/Args.cpp

#include "cli/Args.hpp"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QTextStream>
#include <array>
#include <qcommandlineoption.h>

namespace astra::cli {

namespace {

const char *kCommandsHelp = "\nCommands:\n"
                            "  run               Start the shell (default).\n"
                            "  config open       Open the config file in $EDITOR.\n"
                            "  config validate   Check the config file for errors.\n"
                            "  open <target>     Open a popup, e.g. volume.\n"
                            "  close <target>    Close a popup.\n"
                            "  toggle <target>   Open the popup if closed, close it if open.";

void printOut(const QString &text) {
    QTextStream out(stdout);
    out << text;
    if (!text.endsWith('\n')) { out << '\n'; }
}

void printErr(const QString &text) {
    QTextStream err(stderr);
    err << text;
    if (!text.endsWith('\n')) { err << '\n'; }
}

QString buildHelp(const QCommandLineParser &parser) {
    // Reuse Qt's generated "Options:" block so it stays in sync with addHelpOption() etc.
    const QString qtHelp = parser.helpText();
    const qsizetype start = qtHelp.indexOf("Options:");
    const qsizetype end = qtHelp.indexOf("Arguments:");

    QString options;
    if (start >= 0) { options = qtHelp.mid(start, end > start ? end - start : -1).trimmed(); }

    return QStringLiteral("Usage: astra [options] [command]\n"
                          "Astraeus shell\n"
                          "\n"
                          "Commands:\n"
                          "  run               Start the shell (default)\n"
                          "  config open       Open the config file in $EDITOR\n"
                          "  config validate   Check the config file for errors\n"
                          "  open <target>     Open a popup, e.g. volume\n"
                          "  close <target>    Close a popup\n"
                          "  toggle <target>   Open the popup if closed, close it if open\n"
                          "\n") +
           options + '\n';
}

// Qt only lists its own flags through process(), and only the ones registered by
// the live application object, so a QGuiApplication has to exist. Never returns.
[[noreturn]] void showHelpAll(QCommandLineParser &parser, const QStringList &arguments) {
    // Offscreen so that help also works without a Wayland session (TTY, SSH).
    qputenv("QT_QPA_PLATFORM", "offscreen");

    int argc = 1;
    auto name = std::to_array("astra");
    std::array<char *, 2> argv = {name.data(), nullptr};
    const QGuiApplication app(argc, argv.data());

    parser.setApplicationDescription(QStringLiteral("Astraeus shell\n") + kCommandsHelp);
    parser.process(arguments); // prints the help and exits
    Q_UNREACHABLE();
}

} // namespace

Args parseArgs(const QStringList &arguments) {
    Args args;

    QCommandLineParser parser;
    parser.setApplicationDescription("Astraeus shell");
    const QCommandLineOption helpOption = parser.addHelpOption();
    const QCommandLineOption versionOption = parser.addVersionOption();
    parser.addPositionalArgument("command", "Command to run. Default to \"run\".", "[run|config]");

    const QCommandLineOption daemonOption({"d", "daemon"}, "Detach from the terminal (only valid with run).");
    parser.addOption(daemonOption);

    const QCommandLineOption monitorOption({"m", "monitor"}, "Monitor for open/close/toggle (default: focused).",
                                           "name");
    parser.addOption(monitorOption);

    // parse() never exits the process and does not need an application instance.
    if (!parser.parse(arguments)) {
        printErr(parser.errorText());
        printErr("Try --help for usage.");
        args.early_exit = 1;
        return args;
    }

    // addHelpOption() also registers --help-all, which parse() does not act on.
    if (parser.isSet("help-all")) { showHelpAll(parser, arguments); }

    if (parser.isSet(helpOption)) {
        printOut(buildHelp(parser));
        args.early_exit = 0;
        return args;
    }

    if (parser.isSet(versionOption)) {
        printOut(QCoreApplication::applicationName() + " " + QCoreApplication::applicationVersion());
        args.early_exit = 0;
        return args;
    }

    args.daemonize = parser.isSet(daemonOption);

    const QStringList positionals = parser.positionalArguments();

    // No command means run.
    if (positionals.isEmpty()) {
        args.command = Command::Run;
        return args;
    }

    const QString &name = positionals.first();
    if (name == "run") {
        args.command = Command::Run;
    } else if (name == "config") {
        args.command = Command::Config;
        if (positionals.size() <= 1) {
            printErr("Config requires a Config Command (open, validate)");
            args.early_exit = 1;
            return args;
        }
        const QString &configName = positionals.at(1);
        if (configName == "open") {
            args.configCommand = ConfigCommand::Open;
        } else if (configName == "validate") {
            args.configCommand = ConfigCommand::Validate;
        } else {
            printErr("Not a Config Command (open, validate)");
            args.early_exit = 1;
            return args;
        }
    } else if (name == "open" || name == "close" || name == "toggle") {
        args.command = Command::Popup;
        args.popupAction = name;
        if (positionals.size() < 2) {
            printErr("Usage: astra " + name + " <target>");
            args.early_exit = 1;
            return args;
        }
        args.popupTarget = positionals.at(1);
        args.monitor = parser.value(monitorOption);
    } else {
        printErr("Unknown command: " + name);
        printErr("Try --help for usage.");
        args.early_exit = 1;
        return args;
    }
    if (args.daemonize && args.command != Command::Run) {
        printErr("-d/--daemon can only be used with the run command");
        args.early_exit = 1;
        return args;
    }

    return args;
}

} // namespace astra::cli
