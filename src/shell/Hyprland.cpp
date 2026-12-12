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

} // namespace

Hyprland::Hyprland(QObject *parent) : QObject(parent) {
    // Events often arrive in bursts (e.g. moving a workspace). Coalesce them into one refresh.
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(0);
    connect(&m_refreshTimer, &QTimer::timeout, this, &Hyprland::refresh);

    connectEvents();
    refresh();
}

QString Hyprland::socketPath(const QString &file) {
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    const QString signature = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    return runtime + "/hypr/" + signature + "/" + file;
}

void Hyprland::connectEvents() {
    if (!qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE")) {
        qWarning() << "Hyprland: HYPRLAND_INSTANCE_SIGNATURE is not set, workspaces will be empty";
        return;
    }

    connect(&m_events, &QLocalSocket::readyRead, this, &Hyprland::handleEventData);
    connect(&m_events, &QLocalSocket::errorOccurred, this,
            [this] { qWarning() << "Hyprland: event socket error:" << m_events.errorString(); });
    m_events.connectToServer(socketPath(".socket2.sock"));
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
        if (relevantEvents().contains(name)) { scheduleRefresh(); }
    }
}

void Hyprland::scheduleRefresh() {
    if (!m_refreshTimer.isActive()) { m_refreshTimer.start(); }
}

void Hyprland::request(const QByteArray &command, const std::function<void(const QJsonDocument &)> &done) {
    // Hyprland awnsers one request per connection and then closes it
    auto *socket = new QLocalSocket(this);
    auto reply = std::make_shared<QByteArray>();

    connect(socket, &QLocalSocket::connected, socket, [socket, command] { socket->write(command); });
    connect(socket, &QLocalSocket::readyRead, socket, [socket, reply] { *reply += socket->readAll(); });
    connect(socket, &QLocalSocket::disconnected, this, [socket, reply, done] {
        *reply += socket->readAll();
        done(QJsonDocument::fromJson(*reply));
        socket->deleteLater();
    });
    connect(socket, &QLocalSocket::errorOccurred, this, [socket, command](QLocalSocket::LocalSocketError error) {
        // Hyprland closes the connection after replying, which is expected.
        if (error == QLocalSocket::PeerClosedError) { return; }
        qWarning() << "Hyprland: request" << command << "failed:" << socket->errorString();
        socket->deleteLater();
    });

    socket->connectToServer(socketPath(".socket.sock"));
}

void Hyprland::refresh() {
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
            emit activeWorkspacesChanged();
        }
    });
}

} // namespace astra
