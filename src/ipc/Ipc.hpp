// src/ipc/Ipc.hpp

#pragma once

#include <QLocalServer>
#include <QObject>
#include <QSet>
#include <QString>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;
class QLocalSocket;

namespace astra {

// Receives commands from the CLI and forwards them to QML as signals.
// main() creates the one instance before the QML engine loads
class Ipc : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit Ipc(QObject *parent);
    ~Ipc() override;

    static Ipc *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    // Starts listening. Returns false if another instance already owns the socket.
    bool listen();

    // Widgets with a popup call this so the CLI can reject unknown targets with a useful message
    Q_INVOKABLE void registerTarget(const QString &name);

signals:
    // `monitor` is always resolved to a real screen name before this is emitted.
    void popupRequested(const QString &action, const QString &target, const QString &monitor);

private:
    void onNewConnection();
    QByteArray handle(const QByteArray &line);

    static Ipc *s_instance;

    QLocalServer m_server;
    QSet<QString> m_targets;
};

} // namespace astra
