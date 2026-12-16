// src/cli/PopupCommand.hpp

#pragma once

#include "cli/Args.hpp"

namespace astra::cli {

// Sends open / close / toggle to the running shell. Needs a QCoreApplication instance.
int runPopupCommand(const Args &args);

} // namespace astra::cli
