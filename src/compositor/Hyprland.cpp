// src/compositor/Hyprland.cpp

#include "compositor/Hyprland.hpp"

#include <QDebug>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonObject>
#include <QQmlEngine>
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

} // namespace

Hyprland *Hyprland::s_instance = nullptr;

Hyprland::Hyprland(QObject *parent) : QObject(parent) {
    s_instance = this;
    // Events often arrive in bursts (e.g. moving a workspace). Coalesce them into one refresh.
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(0);
    connect(&m_refreshTimer, &QTimer::timeout, this, &Hyprland::refresh);

    connectEvents();
    refresh();
}

Hyprland::~Hyprland() {
    if (s_instance == this) { s_instance = nullptr; }
}

Hyprland *Hyprland::create(QQmlEngine * /*unused*/, QJSEngine * /*unused*/) {
    // main() owns the instance, the engine must not delete it.
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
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

void Hyprland::dispatch(const QByteArray &command) {
    auto *socket = new QLocalSocket(this);

    connect(socket, &QLocalSocket::connected, socket, [socket, command] { socket->write(command); });
    connect(socket, &QLocalSocket::disconnected, this, [socket, command] {
        const QByteArray reply = socket->readAll().trimmed();
        if (reply != "ok") { qCWarning(log::lcHyprland) << "command" << command << "replied:" << reply; }
        socket->deleteLater();
    });
    connect(socket, &QLocalSocket::errorOccurred, this, [socket, command](QLocalSocket::LocalSocketError error) {
        if (error == QLocalSocket::PeerClosedError) { return; }
        qCWarning(log::lcHyprland) << "command" << command << "failed:" << socket->errorString();
        socket->deleteLater();
    });

    socket->connectToServer(socketPath(".socket.sock"));
}

void Hyprland::switchToWorkspace(int id) {
    qCDebug(log::lcHyprland) << "switching to workspace" << id;
    // The "workspace" event Hyprland emits afterwards triggers our normal refresh.
    dispatch("dispatch hl.dsp.focus({ workspace = " + QByteArray::number(id) + " })");
}

void Hyprland::refresh() {
    qCDebug(log::lcHyprland) << "refreshing workspaces and monitors";

    refreshWorkspaces();
    refreshMonitors();
}

void Hyprland::refreshWorkspaces() {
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

}

void Hyprland::refreshMonitors() {
    request("j/monitors", [this](const QJsonDocument &doc) {
        QVariantMap active;
        QString focused;
        for (const auto &value : doc.array()) {
            const QJsonObject mon = value.toObject();
            active.insert(mon["name"].toString(), mon["activeWorkspace"].toObject()["id"].toInt());
            if (mon["focused"].toBool()) { focused = mon["name"].toString(); }
        }

        if (active != m_active) {
            m_active = active;
            qCDebug(log::lcHyprland) << "active workspaces changed:" << m_active;
            emit activeWorkspacesChanged();
        }

        if (focused != m_focused) {
            m_focused = focused;
            qCDebug(log::lcHyprland) << "focused monitor changed:" << m_focused;
            emit focusedMonitorChanged();
        }
    });
}

} // namespace astra
