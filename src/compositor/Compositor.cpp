// src/compositor//Compositor.cpp

#include "compositor/Compositor.hpp"

#include <QJSEngine>
#include <QQmlEngine>
#include <qjsengine.h>
#include <qqmlengine.h>

namespace astra {

Compositor *Compositor::s_instance = nullptr;

Compositor::Compositor(QObject *parent) : QObject(parent) { s_instance = this; }

Compositor::~Compositor() {
    if (s_instance == this) { s_instance = nullptr; }
}

Compositor *Compositor::create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/) {
    // main() owns the instance, the engine must not delte it.
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

bool Compositor::applyWorkspaces(const QVariantList &workspaces) {
    if (workspaces == m_workspaces) { return false; }
    m_workspaces = workspaces;
    emit workspacesChanged();
    return true;
}

bool Compositor::applyActiveWorkspaces(const QVariantMap &active) {
    if (active == m_active) { return false; }
    m_active = active;
    emit activeWorkspacesChanged();
    return true;
}

bool Compositor::applyFocusedMonitor(const QString &monitor) {
    if (monitor == m_focused) { return false; }
    m_focused = monitor;
    emit focusedMonitorChanged();
    return true;
}

} // namespace astra
