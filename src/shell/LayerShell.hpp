// src/shell/LayerShell.hpp

#pragma once

#include <QObject>
#include <QString>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

namespace astra {

// QML-facing helper that turns a plain Window into a wlr-layer-shell surface.
class LayerShell : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit LayerShell(QObject *parent = nullptr) : QObject(parent) {}

    // Anchor `window` to the top edge, spanning the full width, and reserve `height` pixels.
    // Call this before the window is made visible.
    Q_INVOKABLE static void configureTopBar(QWindow *window, const QString &screenName, int height);
};

} // namespace astra
