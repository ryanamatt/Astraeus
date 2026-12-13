// src/shell/Hyprland.cpp

#include "shell/Hyprland.hpp"

#include <QDebug>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <algorithm>
#include <memory>
#include <qcontainerfwd.h>
#include <qjsondocument.h>
#include <qlocalsocket.h>
#include <qstringview.h>
#include <qtenvironmentvariables.h>

#include "core/Log.hpp"

namespace astra {

namespace {

// Events that can change which workspaces exist or which one is active on a monitor.
const QSet<QByteArray> &relevantEvents() {
    static const QSet<QByteArray> events = {
        "workspace",         "workspacev2",      "focusedmon",         "focusedmonv2",   "createworkspace",
        "createworkspacev2", "destroyworkspace", "destroyworkspacev2", "moveworkspace",  "moveworkspacev2",
        "renameworkspace",   "monitoradded",     "monitoraddedv2",     "monitorremoved", "monitorremovedv2",
    };
    return events;
}

// Events that can change which window is focused or what its title is.
const QSet<QByteArray> &windowEvents() {
    static const QSet<QByteArray> events = {
        "activewindow", "activewindowv2", "windowtitle", "windowtitlev2", "closewindow",
    };
    return events;
}

} // namespace

Hyprland::Hyprland(QObject *parent) : QObject(parent) {
    // Events often arrive in bursts (e.g. moving a workspace). Coalesce them into one refresh.
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(0);
    connect(&m_refreshTimer, &QTimer::timeout, this, &Hyprland::refresh);

    m_windowTimer.setSingleShot(true);
    m_windowTimer.setInterval(0);
    connect(&m_windowTimer, &QTimer::timeout, this, &Hyprland::refreshActiveWindow);

    connectEvents();
    refresh();
    refreshActiveWindow();
}

QString Hyprland::socketPath(const QString &file) {
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    const QString signature = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    return runtime + "/hypr/" + signature + "/" + file;
}

void Hyprland::connectEvents() {
    if (!qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE")) {
        qCWarning(log::lcHyprland) << "HYPRLAND_INSTANCE_SIGNATURE is not set, workspaces will be empty";
        return;
    }

    const QString path = socketPath(".socket2.sock");
    connect(&m_events, &QLocalSocket::connected, this,
            [path] { qCInfo(log::lcHyprland) << "connected to event socket" << path; });
    connect(&m_events, &QLocalSocket::disconnected, this,
            [] { qCWarning(log::lcHyprland) << "event socket disconnected, workspaces will stop updating"; });
    connect(&m_events, &QLocalSocket::readyRead, this, &Hyprland::handleEventData);
    connect(&m_events, &QLocalSocket::errorOccurred, this,
            [this] { qCWarning(log::lcHyprland) << "event socket error:" << m_events.errorString(); });

    qCDebug(log::lcHyprland) << "connecting to event socket" << path;
    m_events.connectToServer(path);
}

void Hyprland::handleEventData() {
    m_buffer += m_events.readAll();

    qsizetype newline;
    while ((newline = m_buffer.indexOf('\n')) != -1) {
        const QByteArray line = m_buffer.left(newline);
        m_buffer.remove(0, newline + 1);

        // Lines look like "EVENT>>Data"
        const qsizetype sep = line.indexOf(">>");
        const QByteArray name = sep == -1 ? line : line.left(sep);
        if (relevantEvents().contains(name)) {
            qCDebug(log::lcHyprland) << "event" << line;
            scheduleRefresh();
        }

        if (windowEvents().contains(name)) {
            qCDebug(log::lcHyprland) << "window event" << line;
            scheduleWindowRefresh();
        }
    }
}

void Hyprland::scheduleRefresh() {
    if (!m_refreshTimer.isActive()) { m_refreshTimer.start(); }
}

void Hyprland::request(const QByteArray &command, const std::function<void(const QJsonDocument &)> &done) {
    // Hyprland answers one request per connection and then closes it
    auto *socket = new QLocalSocket(this);
    auto reply = std::make_shared<QByteArray>();

    connect(socket, &QLocalSocket::connected, socket, [socket, command] { socket->write(command); });
    connect(socket, &QLocalSocket::readyRead, socket, [socket, reply] { *reply += socket->readAll(); });
    connect(socket, &QLocalSocket::disconnected, this, [socket, reply, done, command] {
        *reply += socket->readAll();

        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(*reply, &parseError);
        if (parseError.error == QJsonParseError::NoError) {
            done(doc);
        } else {
            // Do not call done(): an empty document would wipe the current state.
            qCWarning(log::lcHyprland) << "request" << command << "returned invalid JSON:" << parseError.errorString();
        }
        socket->deleteLater();
    });
    connect(socket, &QLocalSocket::errorOccurred, this, [socket, command](QLocalSocket::LocalSocketError error) {
        // Hyprland closes the connection after replying, which is expected.
        if (error == QLocalSocket::PeerClosedError) { return; }
        qCWarning(log::lcHyprland) << "request" << command << "failed:" << socket->errorString();
        socket->deleteLater();
    });

    socket->connectToServer(socketPath(".socket.sock"));
}

void Hyprland::refresh() {
    qCDebug(log::lcHyprland) << "refreshing workspaces and monitors";

    request("j/workspaces", [this](const QJsonDocument &doc) {
        QVariantList list;
        for (const auto &value : doc.array()) {
            const QJsonObject ws = value.toObject();
            const int id = ws["id"].toInt();
            const QString name = ws["name"].toString();

            // Only plain numbered workspaces. Named ones ("grave", "spotify", ...) and
            // special workspaces ("special:...") have a name that differs from their id.
            if (name != QString::number(id)) { continue; }

            list.append(QVariantMap{
                {"id", id},
                {"name", ws["name"].toString()},
                {"monitor", ws["monitor"].toString()},
            });
        }
        std::ranges::sort(list, [](const QVariant &a, const QVariant &b) {
            return a.toMap()["id"].toInt() < b.toMap()["id"].toInt();
        });

        if (list != m_workspaces) {
            m_workspaces = list;
            qCDebug(log::lcHyprland) << "workspaces changed, count:" << m_workspaces.size();
            emit workspacesChanged();
        }
    });

    request("j/monitors", [this](const QJsonDocument &doc) {
        QVariantMap active;
        for (const auto &value : doc.array()) {
            const QJsonObject mon = value.toObject();
            active.insert(mon["name"].toString(), mon["activeWorkspace"].toObject()["id"].toInt());
        }

        if (active != m_active) {
            m_active = active;
            qCDebug(log::lcHyprland) << "active workspaces changed:" << m_active;
            emit activeWorkspacesChanged();
        }
    });
}

void Hyprland::scheduleWindowRefresh() {
    if (!m_windowTimer.isActive()) { m_windowTimer.start(); }
}

void Hyprland::refreshActiveWindow() {
    // Hyprland replies with an empty object when no window is focused,
    // which gives an empty title.
    request("j/activewindow", [this](const QJsonDocument &doc) {
        const QString title = doc.object()["title"].toString();
        if (title != m_activeWindowTitle) {
            m_activeWindowTitle = title;
            qCDebug(log::lcHyprland) << "active window title changed:" << m_activeWindowTitle;
            emit activeWindowTitleChanged();
        }
    });
}

} // namespace astra
