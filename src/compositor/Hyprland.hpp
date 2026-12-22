// src/compositor/Hyprland.hpp

#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QTimer>
#include <functional>

#include "compositor/Compositor.hpp"

namespace astra {

// Talks to Hyprland over its two unix sockets:
//   .socket2.sock  event stream (we listen here and refresh on relevant events)
//   .socket.sock   request/reply (we ask for monitors and workspaces as JSON)
// Monitors are never hardcoded: everything is keyed by the monitor name Hyprland reports,
// which matches QScreen::name() under Wayland.
class Hyprland : public Compositor {
    Q_OBJECT

public:
    explicit Hyprland(QObject *parent = nullptr);

    [[nodiscard]] QString name() const override { return QStringLiteral("Hyprland"); }
    void switchToWorkspace(int id) override;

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

    // Returns the real id for numbered workspaces, otherwise a stable fake negative one.
    int idFor(const QJsonObject &workspaces);

    QHash<QString, int> m_fakeIds;   // address -> fake id
    QHash<int, QString> m_addresses; // fake id -> address

    QLocalSocket m_events;
    QByteArray m_buffer;
    QTimer m_refreshTimer;
};

} // namespace astra
