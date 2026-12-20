// src/cli/Args.hpp

#pragma once

#include <QStringList>
#include <cstdint>
#include <optional>

namespace astra::cli {

enum class Command : std::uint8_t { Run, Config, Popup };

enum class ConfigCommand : std::uint8_t { None, Open, Validate };

struct Args {
    Command command = Command::Run;

    bool daemonize = false; // -d: detach from the terminal and keep running

    ConfigCommand configCommand = ConfigCommand::None;

    // Command::Popup
    QString popupAction; // "open", "close" or "toggle"
    QString popupTarget; // e.g. "volume"
    QString monitor;     // empty means the default monitor

    std::optional<int> early_exit;
};

Args parseArgs(const QStringList &arguments);

} // namespace astra::cli
