// src/compositor/CompositorFactory.cpp

#include "compositor/CompositorFactory.hpp"

#include <QtEnvironmentVariables>
#include <memory>
#include <qlogging.h>
#include <qtenvironmentvariables.h>

#include "compositor/Hyprland.hpp"
#include "compositor/NullCompositor.hpp"
#include "core/Log.hpp"

namespace astra {

std::unique_ptr<Compositor> createCompositor() {
    if (qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE")) {
        qCInfo(log::lcApp) << "compsitor: Hyprland";
        return std::make_unique<Hyprland>();
    }

    qWarning(log::lcApp) << "no supported compositor detected, workspaces will be empty";
    return std::make_unique<NullCompositor>();
}

} // namespace astra
