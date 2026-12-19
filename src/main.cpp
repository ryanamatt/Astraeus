// src/main.cpp

#include <LayerShellQt/Shell>
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <qcoreapplication.h>
#include <qguiapplication.h>
#include <qqmlapplicationengine.h>

#include "CompositorFactory.hpp"
#include "Version.hpp"
#include "cli/Args.hpp"
#include "cli/ConfigCommand.hpp"
#include "cli/PopupCommand.hpp"
#include "compositor/Compositor.hpp"
#include "core/Log.hpp"
#include "ipc/Ipc.hpp"

namespace {

int runShell(std::span<char *> args) {
    qCInfo(astra::log::lcApp) << "Astraeus" << ASTRA_VERSION << "starting, logging to" << astra::log::filePath();

    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
        qCDebug(astra::log::lcApp) << "QT_QPA_PLATFORM not set, defaulting to wayland";
        qputenv("QT_QPA_PLATFORM", "wayland");
    }

    auto argc = static_cast<int>(args.size());
    char **argv = args.data();

    QGuiApplication app(argc, argv);

    QIcon::setThemeName("breeze");

    const auto compositor = astra::createCompositor();
    astra::Ipc ipc(nullptr);
    ipc.listen();

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] {
            qCCritical(astra::log::lcApp) << "Failed to create the root QML object, exiting";
            QCoreApplication::exit(1);
        },
        Qt::QueuedConnection);

    qCInfo(astra::log::lcApp) << "Loading QML module Astraeus/Shell";
    engine.loadFromModule("Astraeus", "Shell");

    const int code = QGuiApplication::exec();
    qCInfo(astra::log::lcApp) << "Event loop finished with exit code" << code;
    return code;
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

    astra::log::init();

    int code = 0;
    switch (args.command) {
        case astra::cli::Command::Run: code = runShell({argv, static_cast<std::size_t>(argc)}); break;
        case astra::cli::Command::Config: code = astra::cli::runConfigCommand(args.configCommand); break;
        case astra::cli::Command::Popup: {
            QCoreApplication app(argc, argv);
            code = astra::cli::runPopupCommand(args);
            break;
        }
    }

    astra::log::shutdown();
    return code;
}
