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
};

} // namespace astra
