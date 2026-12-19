// src/ipc/Ipc.cpp

#include "ipc/Ipc.hpp"

#include <QGuiApplication>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QQmlEngine>
#include <QScreen>
#include <QStringList>
#include <algorithm>
#include <qguiapplication.h>
#include <qjsengine.h>
#include <qjsonarray.h>
#include <qjsondocument.h>
#include <qjsonparseerror.h>
#include <qlocalsocket.h>
#include <qobject.h>

#include "compositor/Compositor.hpp"
#include "core/Log.hpp"
#include "ipc/Protocol.hpp"

namespace astra {

namespace {

QByteArray reply(bool ok, const QString &error = {}) {
    QJsonObject obj{{QStringLiteral("ok"), ok}};
    if (!ok) { obj.insert(QStringLiteral("error"), error); }
    return QJsonDocument(obj).toJson(QJsonDocument::Compact) + '\n';
}

bool screenExists(const QString &name) {
    return std::ranges::any_of(QGuiApplication::screens(),
                               [&](const QScreen *screen) { return screen->name() == name; });
}

// The monitor Hyprland says has focus. Falls back to the primary screen when Hyprland is not
// available (or has not answered yet), so the command still does something sensible.
QString defaultMonitor() {
    if (const Compositor *compositor = Compositor::instance(); compositor != nullptr) {
        const QString focused = compositor->focusedMonitor();
        if (screenExists(focused)) { return focused; }
    }
    const QScreen *screen = QGuiApplication::primaryScreen();
    return screen != nullptr ? screen->name() : QString();
}

} // namespace

Ipc *Ipc::s_instance = nullptr;

Ipc::Ipc(QObject *parent) : QObject(parent) {
    s_instance = this;
    connect(&m_server, &QLocalServer::newConnection, this, &Ipc::onNewConnection);
}

Ipc::~Ipc() {
    if (s_instance == this) { s_instance = nullptr; }
}

Ipc *Ipc::create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/) {
    // main() owns the instance, the engine must not delete it
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

bool Ipc::listen() {
    const QString path = ipc::socketPath();

    // If something answers on the socket, another shell is running.
    {
        QLocalSocket probe;
        probe.connectToServer(path);
        if (probe.waitForConnected(100)) {
            qCWarning(log::lcIpc) << "another instance is already listening on" << path;
            return false;
        }
    }

    // Otherwise the file is a leftover from a crash
    QLocalServer::removeServer(path);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(path)) {
        qCWarning(log::lcIpc) << "cannot listen on" << path << ":" << m_server.errorString();
        return false;
    }
    qCInfo(log::lcIpc) << "listening on" << path;
    return true;
}

void Ipc::registerTarget(const QString &name) {
    if (m_targets.contains(name)) { return; }
    m_targets.insert(name);
    qCDebug(log::lcIpc) << "registered target" << name;
}

void Ipc::onNewConnection() {
    while (QLocalSocket *socket = m_server.nextPendingConnection()) {
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
            if (socket->state() != QLocalSocket::ConnectedState || !socket->canReadLine()) { return; }
            socket->write(handle(socket->readLine()));
            // Waits for the reply to be written before closing.
            socket->disconnectFromServer();
        });
    }
}

QByteArray Ipc::handle(const QByteArray &line) {
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(line, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        return reply(false, QStringLiteral("malformed request"));
    }

    const QJsonObject req = doc.object();
    const QString cmd = req.value(QStringLiteral("cmd")).toString();
    if (cmd != QStringLiteral("popup")) { return reply(false, QStringLiteral("unknown command: ") + cmd); }

    const QString action = req.value(QStringLiteral("action")).toString();
    const QString target = req.value(QStringLiteral("target")).toString();
    QString monitor = req.value(QStringLiteral("monitor")).toString();

    if (action != QStringLiteral("open") && action != QStringLiteral("close") && action != QStringLiteral("toggle")) {
        return reply(false, QStringLiteral("unknown action: ") + action);
    }
    if (m_targets.isEmpty()) { return reply(false, QStringLiteral("the shell is still starting up")); }
    if (!m_targets.contains(target)) {
        QStringList known = m_targets.values();
        known.sort();
        return reply(false, QStringLiteral("unknown target '%1' (available: %2)").arg(target, known.join(", ")));
    }

    if (monitor.isEmpty()) {
        monitor = defaultMonitor();
    } else if (!screenExists(monitor)) {
        return reply(false, QStringLiteral("no monitor named ") + monitor);
    }

    qCDebug(log::lcIpc) << action << target << "on" << monitor;
    emit popupRequested(action, target, monitor);
    return reply(true);
}

} // namespace astra
