// src/shell/LayerShell.cpp

#include "shell/LayerShell.hpp"

#include <LayerShellQt/Window>
#include <QDebug>
#include <QScreen>
#include <qguiapplication.h>

#include "core/Log.hpp"

namespace astra {

namespace {

QScreen *findScreen(const QString &name) {
    for (QScreen *screen : QGuiApplication::screens()) {
        if (screen->name() == name) { return screen; }
    }
    return nullptr;
}

LayerShellQt::Window::Anchors anchorsFor(const QString &position) {
    using Layer = LayerShellQt::Window;
    const Layer::Anchor edge = position == QStringLiteral("bottom") ? Layer::AnchorBottom : Layer::AnchorTop;
    return Layer::Anchors(edge) | Layer::AnchorLeft | Layer::AnchorRight;
}

} // namespace

void LayerShell::configureBar(QWindow *window, const QString &screenName, int height, const QString &position) {
    if (window == nullptr) {
        qCWarning(log::lcLayerShell) << "configureBar called with a null window";
        return;
    }

    using Layer = LayerShellQt::Window;

    QScreen *screen = findScreen(screenName);
    if (screen != nullptr) {
        window->setScreen(screen);
    } else {
        qCWarning(log::lcLayerShell) << "no screen named" << screenName << "- falling back to the default";
    }

    auto *layer = Layer::get(window);
    layer->setScreen(screen);
    layer->setScope("astraeus-bar");
    layer->setLayer(Layer::LayerTop);
    layer->setAnchors(anchorsFor(position));
    layer->setExclusiveZone(height);
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);

    qCDebug(log::lcLayerShell) << "configured" << position << "bar on"
                               << (screen != nullptr ? screenName : QStringLiteral("<default>"))
                               << "with exclusive zone" << height;
}

void LayerShell::setBarPosition(QWindow *window, const QString &position) {
    if (window == nullptr) {
        qCWarning(log::lcLayerShell) << "setBarPosition called with a null window";
        return;
    }
    LayerShellQt::Window::get(window)->setAnchors(anchorsFor(position));
    qCDebug(log::lcLayerShell) << "moved bar to" << position;
}

} // namespace astra
