// src/cli/Args.hpp

#pragma once

#include <QStringList>
#include <cstdint>
#include <optional>

namespace astra::cli {

enum class Command : std::uint8_t { Run };

struct Args {
    Command command = Command::Run;

    std::optional<int> early_exit;
};

Args parseArgs(const QStringList &arguments);

} // namespace astra::cli
