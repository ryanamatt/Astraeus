// src/core/Log.cpp

#include "core/Log.hpp"

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QtEnvironmentVariables>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <qfiledevice.h>
#include <qhashfunctions.h>
#include <qlogging.h>
#include <qtenvironmentvariables.h>
#include <unistd.h>

namespace astra::log {

Q_LOGGING_CATEGORY(lcApp, "astra.app")
Q_LOGGING_CATEGORY(lcCli, "astra.cli")
Q_LOGGING_CATEGORY(lcIpc, "astra.ipc")
Q_LOGGING_CATEGORY(lcConfig, "astra.config")
Q_LOGGING_CATEGORY(lcHyprland, "astra.hyprland")
Q_LOGGING_CATEGORY(lcLayerShell, "astra.layershell")
Q_LOGGING_CATEGORY(lcLauncher, "astra.launcher")
Q_LOGGING_CATEGORY(lcAudio, "astra.audio")
Q_LOGGING_CATEGORY(lcBattery, "astra.battery")
Q_LOGGING_CATEGORY(lcBrightness, "astra.brightness")
Q_LOGGING_CATEGORY(lcNetwork, "astra.network")
Q_LOGGING_CATEGORY(lcNotifications, "astra.lcNotifications")

namespace {

constexpr qint64 kMaxLogBytes = static_cast<qint64>(5 * 1024 * 1024);

struct State {
    std::mutex mutex;
    QFile file;
    QString path;
    int minRank = 1; // info
    bool color = false;
};

State &state() {
    static State s;
    return s;
}

// Orders levels by severity. QtMsgType itself is not ordered (QtInfoMsg is 4)
int rank(QtMsgType type) {
    switch (type) {
        case QtDebugMsg: return 0;
        case QtInfoMsg: return 1;
        case QtWarningMsg: return 2;
        case QtCriticalMsg: return 3;
        case QtFatalMsg: return 4;
    }
    return 1;
}

int rankFromName(const QByteArray &name, int fallback) {
    const QByteArray n = name.trimmed().toLower();
    if (n == "debug") { return 0; }
    if (n == "info") { return 1; }
    if (n == "warning" || n == "warn") { return 2; }
    if (n == "critical" || n == "error") { return 3; }
    return fallback;
}

struct Level {
    const char *label;
    const char *color;
};

Level levelFor(QtMsgType type) {
    switch (type) {
        case QtDebugMsg: return {.label = "DEBUG", .color = "\033[36m"};
        case QtInfoMsg: return {.label = "INFO ", .color = "\033[32m"};
        case QtWarningMsg: return {.label = "WARN ", .color = "\033[33m"};
        case QtCriticalMsg: return {.label = "ERROR", .color = "\033[31m"};
        case QtFatalMsg: return {.label = "FATAL", .color = "\033[1;31m"};
    }
    return {.label = "INFO ", .color = "\033[32m"};
}

QString logDirectory() {
    const QString stateHome = qEnvironmentVariable("XDG_STATE_HOME");
    const QString base = stateHome.isEmpty() ? QDir::homePath() + "/.local/state" : stateHome;
    return base + "/astraeus";
}

// Keep the file from growing forever: one previous generation is kept as astraeus.log.1
void rotateIfLarge(const QString &path) {
    if (QFileInfo(path).size() <= kMaxLogBytes) { return; }
    const QString backupPath = path + ".1";
    QFile::remove(backupPath);
    QFile::rename(path, backupPath);
}

void handler(QtMsgType type, const QMessageLogContext &context, const QString &message) {
    State &s = state();
    if (rank(type) < s.minRank) { return; }

    const Level level = levelFor(type);
    const bool hasCategory = context.category != nullptr && std::strcmp(context.category, "default") != 0;
    const QByteArray category = hasCategory ? QByteArray(context.category) + ": " : QByteArray();
    const QByteArray time = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz").toUtf8();
    const QByteArray body = category + message.toUtf8() + '\n';

    {
        std::scoped_lock lock(s.mutex);

        QByteArray terminal;
        if (s.color) {
            terminal = time + " " + level.color + "[" + level.label + "]\033[0m " + body;
        } else {
            terminal = time + " [" + level.label + "] " + body;
        }
        std::fwrite(terminal.constData(), 1, static_cast<size_t>(terminal.size()), stderr);
        std::fflush(stderr);

        if (s.file.isOpen()) {
            const QByteArray plain = time + " [" + level.label + "] " + body;
            s.file.write(plain);
            s.file.flush();
        }
    }

    // Matches Qt's default handler: a fatal message ends the process.
    if (type == QtFatalMsg) { std::abort(); }
}

} // namespace

void init() {
    State &s = state();
    std::scoped_lock lock(s.mutex);

    s.minRank = rankFromName(qgetenv("ASTRA_LOG_LEVEL"), 1);
    s.color = isatty(fileno(stderr)) != 0 && !qEnvironmentVariableIsSet("NO_COLOR");

    const QString dir = logDirectory();
    if (QDir().mkpath(dir)) {
        const QString path = dir + "/astraeus.log";
        rotateIfLarge(path);
        s.file.setFileName(path);
        if (s.file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            s.path = path;
        } else {
            std::fprintf(stderr, "Log: cannot be open %s: %s\n", qPrintable(path), qPrintable(s.file.errorString()));
        }
    } else {
        std::fprintf(stderr, "Log: cannot create %s\n", qPrintable(dir));
    }

    qInstallMessageHandler(handler);
}

void shutdown() {
    State &s = state();
    std::scoped_lock lock(s.mutex);
    if (s.file.isOpen()) {
        s.file.flush();
        s.file.close();
    }
}

QString filePath() {
    State &s = state();
    std::scoped_lock lock(s.mutex);
    return s.path;
}

} // namespace astra::log
