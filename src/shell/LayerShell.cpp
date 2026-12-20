// src/shell/LayerShell.cpp

#include "shell/LayerShell.hpp"

#include <LayerShellQt/Window>
#include <QDebug>
#include <QMargins>
#include <QQuickWindow>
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

    if (auto *quick = qobject_cast<QQuickWindow *>(window)) {
        quick->update();
    } else {
        window->requestUpdate();
    }

    qCDebug(log::lcLayerShell) << "moved bar on"
                               << (window->screen() != nullptr ? window->screen()->name() : QStringLiteral("<unknown>"))
                               << "to" << position;
}

void LayerShell::configurePopup(QWindow *window, const QString &screenName) {
    if (window == nullptr) {
        qCWarning(log::lcLayerShell) << "configurePopup called with a null window";
        return;
    }

    using Layer = LayerShellQt::Window;

    QScreen *screen = findScreen(screenName);
    if (screen != nullptr) { window->setScreen(screen); }

    auto *layer = Layer::get(window);
    layer->setScreen(screen);
    layer->setScope("astraeus-popup");
    layer->setLayer(Layer::LayerOverlay);
    // -1 ignores the bar's exclusive zone, so margins are measured from the screen edge.
    layer->setExclusiveZone(-1);
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
}

void LayerShell::placePopup(QWindow *window, const QString &position, int left, int offset) {
    if (window == nullptr) {
        qCWarning(log::lcLayerShell) << "placePopup called with a null window";
        return;
    }

    using Layer = LayerShellQt::Window;

    const bool bottom = position == QStringLiteral("bottom");
    auto *layer = Layer::get(window);
    layer->setAnchors(Layer::Anchors(bottom ? Layer::AnchorBottom : Layer::AnchorTop) | Layer::AnchorLeft);
    // QMargins is (left, top, right, bottom)
    layer->setMargins(bottom ? QMargins(left, 0, 0, offset) : QMargins(left, offset, 0, 0));
    qCDebug(log::lcLayerShell) << "placed popup at" << position << "left" << left << "offset" << offset;
}

void LayerShell::configureToasts(QWindow *window, const QString &screenName) {
    if (window == nullptr) {
        qWarning(log::lcLayerShell) << "configureToasts called with a null window.";
        return;
    }

    using Layer = LayerShellQt::Window;

    QScreen *screen = findScreen(screenName);
    if (screen != nullptr) { window->setScreen(screen); }

    auto *layer = Layer::get(window);
    layer->setScreen(screen);
    layer->setScope("astraeus-toast");
    layer->setLayer(Layer::LayerOverlay);
    layer->setExclusiveZone(-1);
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
}

void LayerShell::placeToasts(QWindow *window, const QString &position, int offset, int rightMargin) {
    if (window == nullptr) {
        qCWarning(log::lcLayerShell) << "placeToasts called with a null window";
        return;
    }

    using Layer = LayerShellQt::Window;

    const bool bottom = position == QStringLiteral("bottom");
    auto *layer = Layer::get(window);
    layer->setAnchors(Layer::Anchors(bottom ? Layer::AnchorBottom : Layer::AnchorTop) | Layer::AnchorRight);
    // QMargins is (left, top, right, bottom)
    layer->setMargins(bottom ? QMargins(0, 0, rightMargin, offset) : QMargins(0, offset, rightMargin, 0));
    qCDebug(log::lcLayerShell) << "placed toasts at" << position << "offset" << offset << "right" << rightMargin;
}

void LayerShell::setKeyboardExclusive(QWindow *window, bool exclusive) {
    if (window == nullptr) {
        qCWarning(log::lcLayerShell) << "setKeyboardExclusive called with a null window";
        return;
    }
    using Layer = LayerShellQt::Window;
    LayerShellQt::Window::get(window)->setKeyboardInteractivity(exclusive ? Layer::KeyboardInteractivityExclusive
                                                                          : Layer::KeyboardInteractivityNone);
    qCDebug(log::lcLayerShell) << "keyboard exclusive:" << exclusive;
}

} // namespace astra
