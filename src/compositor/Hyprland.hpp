// src/compositor/Hyprland.hpp

#pragma once

#include <QJsonDocument>
#include <QLocalSocket>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <functional>
#include <qcontainerfwd.h>
#include <qjsondocument.h>
#include <qstringview.h>

class QQmlEngine;
class QJSEngine;

namespace astra {

// Talks to Hyprland over its two unix sockets:
//   .socket2.sock  event stream (we listen here and refresh on relevant events)
//   .socket.sock   request/reply (we ask for monitors and workspaces as JSON)
// Monitors are never hardcoded: everything is keyed by the monitor name Hyprland reports,
// which matches QScreen::name() under Wayland.
class Hyprland : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // [{ id: int, name: string, monitor: string }, ...] excluding special workspaces
    Q_PROPERTY(QVariantList workspaces READ workspaces NOTIFY workspacesChanged)
    // { "DP-1": 2, "HDMI-A-1": 5, ... } monitor name -> active workspace id.
    Q_PROPERTY(QVariantMap activeWorkspaces READ activeWorkspaces NOTIFY activeWorkspacesChanged)

    // Name of the monitor that currently has focus, e.g. "DP-1". Empty until the first refresh
    // finishes or when Hyprland is not running.
    Q_PROPERTY(QString focusedMonitor READ focusedMonitor NOTIFY focusedMonitorChanged)

public:
    explicit Hyprland(QObject *parent);
    ~Hyprland() override;

    // main() creates the one instance before the QML engine loads.
    static Hyprland *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);
    // For C++ callers such as Ipc. May be null before main() has created it.
    static Hyprland *instance() { return s_instance; }

    [[nodiscard]] QString focusedMonitor() const { return m_focused; }

    // Switch to the numbered workspace `id`.
    Q_INVOKABLE void switchToWorkspace(int id);

    [[nodiscard]] QVariantList workspaces() const { return m_workspaces; }
    [[nodiscard]] QVariantMap activeWorkspaces() const { return m_active; }

signals:
    void focusedMonitorChanged();
    void workspacesChanged();
    void activeWorkspacesChanged();

private:
    static Hyprland *s_instance;

    static QString socketPath(const QString &file);
    void connectEvents();
    void handleEventData();
    void scheduleRefresh();
    void refresh();
    void refreshWorkspaces();
    void refreshMonitors();
    void request(const QByteArray &command, const std::function<void(const QJsonDocument &)> &done);
    // Fire and forget command such as "dispatch workspace 3". Hyprland replies with plain "ok".
    void dispatch(const QByteArray &command);

    QString m_focused;
    QLocalSocket m_events;
    QByteArray m_buffer;
    QTimer m_refreshTimer;
    QVariantList m_workspaces;
    QVariantMap m_active;
};

} // namespace astra
