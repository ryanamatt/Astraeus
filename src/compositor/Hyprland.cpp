// src/compositor/Hyprland.cpp

#include "compositor/Hyprland.hpp"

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

} // namespace

Hyprland *Hyprland::s_instance = nullptr;

Hyprland::Hyprland(QObject *parent) : Compositor(parent) {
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

    // Is Integer Workspace
    if (id > 0) {
        dispatch("dispatch hl.dsp.focus({ workspace = " + QByteArray::number(id) + " })");
        return;
    }

    QString address = m_addresses.value(id);
    if (address.isEmpty()) { return; }

    // Escape for use inside a lua string
    address.replace("\\", "\\\\").replace("\"", "\\\"");

    if (address.startsWith("special:")) {
        dispatch("dispatch hl.dsp.workspace.toggle_special(\"" + address.mid(8).toUtf8() + "\")");
    } else {
        if (!address.startsWith("name:")) { address.prepend("name:"); }
        dispatch("dispatch hl.dsp.focus({ workspace = \"" + address.toUtf8() + "\" })");
    }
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
            const int id = idFor(ws);
            QString label = ws["name"].toString();

            if (id < 0) {
                if (label.startsWith("special:")) { label.remove(0, 8); }
                label = label.left(1).toUpper();
            }

            list.append(QVariantMap{
                {"id", id},
                {"name", label},
                {"monitor", ws["monitor"].toString()},
            });
        }
        // Numbered first in order, then the others in the order first seen.
        std::ranges::sort(list, [](const QVariant &a, const QVariant &b) {
            const int x = a.toMap()["id"].toInt();
            const int y = b.toMap()["id"].toInt();
            if ((x > 0) != (y > 0)) { return x > 0; }
            return x > 0 ? x < y : x > y;
        });

        if (applyWorkspaces(list)) { qCDebug(log::lcHyprland) << "workspaces changed, count:" << list.size(); }
    });
}

void Hyprland::refreshMonitors() {
    request("j/monitors", [this](const QJsonDocument &doc) {
        QVariantMap active;
        QString focused;
        for (const auto &value : doc.array()) {
            const QJsonObject mon = value.toObject();
            active.insert(mon["name"].toString(), idFor(mon["activeWorkspace"].toObject()));
            if (mon["focused"].toBool()) { focused = mon["name"].toString(); }
        }

        if (applyActiveWorkspaces(active)) { qCDebug(log::lcHyprland) << "active workspaces changed:" << active; }

        if (applyFocusedMonitor(focused)) { qCDebug(log::lcHyprland) << "focused monitor changed:" << focused; }
    });
}

int Hyprland::idFor(const QJsonObject &workspace) {
    const int id = workspace["id"].toInt(); // 0 when missing
    if (id > 0) { return id; }

    const QString address = workspace["address"].toString();
    if (address.isEmpty()) { return 0; }

    const auto found = m_fakeIds.constFind(address);
    if (found != m_fakeIds.cend()) { return found.value(); }

    const int fake = -2 - static_cast<int>(m_fakeIds.size());
    m_fakeIds.insert(address, fake);
    m_addresses.insert(fake, address);
    return fake;
}

} // namespace astra
