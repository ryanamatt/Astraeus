// src/main.cpp

#include <LayerShellQt/Shell>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QtQml/qqmlextensionplugin.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <qcoreapplication.h>
#include <qguiapplication.h>
#include <qloggingcategory.h>
#include <qqmlapplicationengine.h>
#include <qtenvironmentvariables.h>
#include <sys/file.h>
#include <unistd.h>

#include "CompositorFactory.hpp"
#include "Version.hpp"
#include "cli/Args.hpp"
#include "cli/ConfigCommand.hpp"
#include "cli/PopupCommand.hpp"
#include "compositor/Compositor.hpp"
#include "core/Log.hpp"
#include "ipc/Ipc.hpp"

Q_IMPORT_QML_PLUGIN(AstraeusPlugin)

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

// Makes sure only one shell runs per user. The kernel releases the lock when the process
// exits, even after a crash, so a leftover lock file never blocks the next start.
bool acquireInstanceLock() {
    QString dir = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (dir.isEmpty()) { dir = QDir::tempPath(); }
    const QString path = dir + "/astraeus-" + QString::number(getuid()) + ".lock";

    // O_CLOEXEC: programs started by the shell (e.g. from the launcher) must not inherit the lock.
    const int fd = open(QFile::encodeName(path).constData(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) {
        qCCritical(astra::log::lcApp) << "Cannot open lock file" << path << ":" << std::strerror(errno);
        return false;
    }

    if (flock(fd, LOCK_EX | LOCK_NB) < 0) {
        if (errno == EWOULDBLOCK) {
            qCCritical(astra::log::lcApp) << "Astraeus is already running, exiting";
        } else {
            qCCritical(astra::log::lcApp) << "Cannot lock" << path << ":" << std::strerror(errno);
        }
        close(fd);
        return false;
    }

    // fd is deliberately left open: it holds the lock for the lifetime of the process,
    // and a daemonized child inherits it across fork().
    return true;
}

// Detach from the controlling terminal. Must run before any threads or Qt
// objects exist, since fork() only duplicates the calling thread.
bool daemonize() {
    const pid_t pid = fork();
    if (pid < 0) {
        std::perror("astra: fork failed");
        return false;
    }
    if (pid > 0) { _exit(0); } // parent: skip destructors and buffer flushes

    if (setsid() < 0) {
        std::perror("astra: setsid failed");
        return false;
    }

    const int fd = open("/dev/null", O_RDWR);
    if (fd >= 0) {
        dup2(fd, STDIN_FILENO);
        dup2(fd, STDOUT_FILENO);
        dup2(fd, STDERR_FILENO);
        if (fd > STDERR_FILENO) { close(fd); }
    }
    return true;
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

    if (args.daemonize && !daemonize()) { return 1; }

    astra::log::init();

    // Lock before daemonizing, while stderr still reaches the terminal.
    // if (args.command == astra::cli::Command::Run) {
    //     if (!acquireInstanceLock() || (args.daemonize && !daemonize())) {
    //         astra::log::shutdown();
    //         return 1;
    //     }
    // }

    if ((args.command == astra::cli::Command::Run) && (!acquireInstanceLock() || (args.daemonize && !daemonize()))) {
        astra::log::shutdown();
        return 1;
    }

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
