// src/compositor/NullCompositor.hpp

#pragma once

#include "compositor/Compositor.hpp"

namespace astra {

// Used when no supported compositor is detected. The shell still runs, with no workspaces.
class NullCompositor final : public Compositor {
    Q_OBJECT

public:
    explicit NullCompositor(QObject *parent = nullptr) : Compositor(parent) {}

    [[nodiscard]] QString name() const override { return QStringLiteral("None"); }
    void switchToWorkspace(int /*id*/) override {}
};

} // namespace astra
