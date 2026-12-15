// src/system/PowerActions.cpp

#include "system/PowerActions.hpp"

#include <QDebug>
#include <QProcess>
#include <QtEnvironmentVariables>

#include "core/Log.hpp"

namespace astra {

void PowerActions::run(const QString &program, const QStringList &args) {
    qCInfo(log::lcApp) << "running" << program << args;
    if (!QProcess::startDetached(program, args)) { qCWarning(log::lcApp) << "failed to start" << program << args; }
}

void PowerActions::lock() { run(QStringLiteral("hyprlock")); }

void PowerActions::suspend() { run(QStringLiteral("systemctl"), {QStringLiteral("suspend")}); }

void PowerActions::logout() {
    // Ends the whole login session, which also takes Hyprland down cleanly.
    const QString session = qEnvironmentVariable("XDG_SESSION_ID");
    if (!session.isEmpty()) {
        run(QStringLiteral("loginctl"), {QStringLiteral("terminate-session"), session});
    } else {
        run(QStringLiteral("loginctl"), {QStringLiteral("terminate-user"), qEnvironmentVariable("USER")});
    }
}

void PowerActions::reboot() { run(QStringLiteral("systemctl"), {QStringLiteral("reboot")}); }

void PowerActions::shutdown() { run(QStringLiteral("systemctl"), {QStringLiteral("poweroff")}); }

} // namespace astra
