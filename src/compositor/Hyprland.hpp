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

public:
    explicit Hyprland(QObject *parent = nullptr);

    // Switch to the numbered workspace `id`.
    Q_INVOKABLE void switchToWorkspace(int id);

    [[nodiscard]] QVariantList workspaces() const { return m_workspaces; }
    [[nodiscard]] QVariantMap activeWorkspaces() const { return m_active; }

signals:
    void workspacesChanged();
    void activeWorkspacesChanged();

private:
    static QString socketPath(const QString &file);
    void connectEvents();
    void handleEventData();
    void scheduleRefresh();
    void refresh();
    void request(const QByteArray &command, const std::function<void(const QJsonDocument &)> &done);
    // Fire and forget command such as "dispatch workspace 3". Hyprland replies with plain "ok".
    void dispatch(const QByteArray &command);

    QLocalSocket m_events;
    QByteArray m_buffer;
    QTimer m_refreshTimer;
    QVariantList m_workspaces;
    QVariantMap m_active;
};

} // namespace astra
