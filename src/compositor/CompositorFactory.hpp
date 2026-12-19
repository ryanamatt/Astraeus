// src/compositor/CompositorFactory.hpp

#pragma once

#include <memory>

#include "compositor/Compositor.hpp"

namespace astra {

// Picks a backend from the environment. Never returns null: falls back to NullCompositor.
std::unique_ptr<Compositor> createCompositor();

} // namespace astra
