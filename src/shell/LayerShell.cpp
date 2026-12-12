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

} // namespace

void LayerShell::configureTopBar(QWindow *window, const QString &screenName, int height) {
    if (window == nullptr) {
        qCWarning(log::lcLayerShell) << "configureTopBar called with a null window";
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
    layer->setAnchors(Layer::Anchors(Layer::AnchorTop) | Layer::AnchorLeft | Layer::AnchorRight);
    layer->setExclusiveZone(height);
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);

    qCDebug(log::lcLayerShell) << "configured top bar on"
                               << (screen != nullptr ? screenName : QStringLiteral("<default>"))
                               << "with exclusive zone" << height;
}

} // namespace astra
