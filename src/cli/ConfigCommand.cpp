// src/cli/ConfigCommand.cpp

#include "ConfigCommand.hpp"

#include <QFile>
#include <QProcess>
#include <QTextStream>

#include "cli/Args.hpp"
#include "core/Log.hpp"
#include "shell/Config.hpp"

namespace astra::cli {

namespace {

int runConfigOpenCommand() {
    const QString editorEnv = qEnvironmentVariable("EDITOR").trimmed();
    if (editorEnv.isEmpty()) {
        qCDebug(astra::log::lcCli) << "EDITOR not set. Can't open Config.";
        return 1;
    }

    // Handle commands with arguments, such as "nvim -u NONE" or "code --wait".
    QStringList parts = QProcess::splitCommand(editorEnv);
    if (parts.isEmpty()) {
        qCInfo(astra::log::lcConfig) << "Invalid EDITOR value: " << editorEnv.toStdString();
        return 1;
    }

    const QString program = parts.takeFirst();
    const QString path = Config::configPath();
    if (!QFile::exists(path)) {
        qCDebug(astra::log::lcCli) << "Config File Does not Exist.";
        return 1;
    }
    parts.append(path);

    qCDebug(astra::log::lcCli) << "Launching editor" << program << "with args" << parts;

    QProcess process;
    process.setProcessChannelMode(QProcess::ForwardedChannels);
    process.setInputChannelMode(QProcess::ForwardedInputChannel);
    process.start(program, parts);

    if (!process.waitForStarted()) {
        qCWarning(astra::log::lcCli) << "Failed to start editor" << program << ":" << process.errorString();
        return -2;
    }

    // Wait indefinitely (-1) until you save and quit the editor
    process.waitForFinished(-1);

    const int exitCode = process.exitCode();
    if (process.exitStatus() != QProcess::NormalExit || exitCode != 0) {
        qCWarning(astra::log::lcCli) << "Editor exited with status" << exitCode;
    } else {
        qCDebug(astra::log::lcCli) << "Editor exited with status" << exitCode;
    }

    return exitCode;
}

int runConfigValidateCommand() {
    QTextStream out(stdout);
    QTextStream err(stderr);

    const QString path = Config::configPath();
    const Config::LoadResult result = Config::load(path);

    switch (result.status) {
        case Config::LoadStatus::Missing:
            err << "Config file does not exist: " << path << '\n';
            return 1;
        case Config::LoadStatus::ParseError:
            err << path << ": parse error at " << result.error << '\n';
            return 1;
        case Config::LoadStatus::Ok: break;
    }

    if (!result.warnings.isEmpty()) {
        for (const QString &warning : result.warnings) { err << path << ": " << warning << '\n'; }
        return 1;
    }

    out << "Config OK: " << path << '\n';
    return 0;
}

} // namespace

int runConfigCommand(ConfigCommand configCommand) {
    switch (configCommand) {
        case ConfigCommand::Open: return runConfigOpenCommand();
        case ConfigCommand::Validate: return runConfigValidateCommand();
        case ConfigCommand::None: return 1;     // Do Nothing, incorrect
    }
    return 1;
}

} // namespace astra::cli
