// src/main.cpp

#include <LayerShellQt/Shell>
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <qcoreapplication.h>
#include <qguiapplication.h>
#include <qqmlapplicationengine.h>

#include "Version.hpp"
#include "cli/Args.hpp"

namespace {

int runShell(std::span<char *> args) {
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) { qputenv("QT_QPA_PLATFORM", "wayland"); }

    auto argc = static_cast<int>(args.size());
    char **argv = args.data();

    QGuiApplication app(argc, argv);

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);
    engine.loadFromModule("Astraeus", "Shell");

    return QGuiApplication::exec();
}

} // namespace

int main(int argc, char *argv[]) {
    QCoreApplication::setApplicationName("astraeus");
    QCoreApplication::setApplicationVersion(ASTRA_VERSION);

    QStringList arguments;
    arguments.reserve(argc);
    for (int i = 0; i < argc; ++i) { arguments << QString::fromLocal8Bit(argv[i]); }

    const astra::cli::Args args = astra::cli::parseArgs(arguments);
    if (args.early_exit) { return *args.early_exit; }

    switch (args.command) {
        case astra::cli::Command::Run: return runShell({argv, static_cast<std::size_t>(argc)});
    }
}
