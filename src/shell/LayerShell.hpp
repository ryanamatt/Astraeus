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

    // Call this once, before the window is made visible.
    Q_INVOKABLE static void configureBar(QWindow *window, const QString &screenName, int height,
                                         const QString &position);

    // Move an already configured bar to "top" or "bottom". Safe to call while visible.
    Q_INVOKABLE static void setBarPosition(QWindow *window, const QString &position);

    // Call once while the popup window is still hidden.
    Q_INVOKABLE static void configurePopup(QWindow *window, const QString &screenName);

    // Call before each show. `left` is the distance from the screen's left edge,
    // `offset` the distance from the bar's edge (top or bottom).
    Q_INVOKABLE static void placePopup(QWindow *window, const QString &position, int left, int offset);

    // Call once while the toast window is still hidden.
    Q_INVOKABLE static void configureToasts(QWindow *window, const QString &screenName);

    // Anchor the toast window to the bar's edge and the right screen edge. `offset` is the distance
    // from the bar's edge (top or bottom), `rightMargin` from the right screen edge.
    Q_INVOKABLE static void placeToasts(QWindow *window, const QString &position, int offset, int rightMargin);

    // Grab the keyboard while the popup is open (true), or let it go (false).
    Q_INVOKABLE static void setKeyboardExclusive(QWindow *window, bool exclusive);
};

} // namespace astra
