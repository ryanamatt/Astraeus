// src/system/PowerActions.hpp

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

namespace astra {

// QML-facing helper for session and power actions. Every action starts a detached
// process, so nothing here blocks the shell and the child outlives it
// (needed for logout, which kills the shell itself).
class PowerActions : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit PowerActions(QObject *parent = nullptr) : QObject(parent) {}

    Q_INVOKABLE static void lock();
    Q_INVOKABLE static void suspend();
    Q_INVOKABLE static void logout();
    Q_INVOKABLE static void reboot();
    Q_INVOKABLE static void shutdown();

private:
    static void run(const QString &program, const QStringList &args = {});
};

} // namespace astra
