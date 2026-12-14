// src/cli/Args.cpp

#include "cli/Args.hpp"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QTextStream>
#include <qcommandlineoption.h>

namespace astra::cli {

namespace {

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

} // namespace

Args parseArgs(const QStringList &arguments) {
    Args args;

    QCommandLineParser parser;
    parser.setApplicationDescription("Astraeus shell");
    const QCommandLineOption helpOption = parser.addHelpOption();
    const QCommandLineOption versionOption = parser.addVersionOption();
    parser.addPositionalArgument("command", "Command to run. Default to \"run\".", "[command]");

    // parse() never exits the process and does not need an application instance.
    if (!parser.parse(arguments)) {
        printErr(parser.errorText());
        printErr("Try --help for usage.");
        args.early_exit = 1;
        return args;
    }

    if (parser.isSet(helpOption)) {
        printOut(parser.helpText());
        args.early_exit = 0;
        return args;
    }

    if (parser.isSet(versionOption)) {
        printOut(QCoreApplication::applicationName() + " " + QCoreApplication::applicationVersion());
        args.early_exit = 0;
        return args;
    }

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
    } else {
        printErr("Unknown command: " + name);
        printErr("Try --help for usage.");
        args.early_exit = 1;
    }

    return args;
}

} // namespace astra::cli
