// src/cli/Args.hpp

#pragma once

#include <QStringList>
#include <cstdint>
#include <optional>

namespace astra::cli {

enum class Command : std::uint8_t { Run, Config };

enum class ConfigCommand : std::uint8_t { None, Open, Validate };

struct Args {
    Command command = Command::Run;

    ConfigCommand configCommand = ConfigCommand::None;

    std::optional<int> early_exit;
};

Args parseArgs(const QStringList &arguments);

} // namespace astra::cli
