// src/compositor/Compositor.hpp

#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <qcontainerfwd.h>

class QQmlEngine;
class QJSEngine;

namespace astra {

// Base class for every compositor backend (Hyprland, and later Sway, niri, ...).
//
// This class is the whole contract between the shell and a compositor. QML and the rest of
// the C++ code only ever see `Compositor`, never a concrete backend.
//
// A backend must:
//   1. Keep the three pieces of state below up to date by calling the apply*() helpers.
//   2. Implement name() and switchToWorkspace().
//
// Monitors are keyed by the name the compositor reports, which must equal QScreen::name()
// under Wayland.
//
// The QML singleton is this base type. create() hands QML whichever backend main() built.
class Compositor : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Compositor)
    QML_SINGLETON

    // Human Readable backend name e.g. "Hyprland". "None" when no compositor detected.
    Q_PROPERTY(QString name READ name CONSTANT)

    // [{ id: int, name: string, monitor: string }, ...] sorted by id.
    // Only plain workspaces the user should see. Backends filter out special or hidden ones.
    Q_PROPERTY(QVariantList workspaces READ workspaces NOTIFY workspacesChanged)

    // { "DP-1": 2, "HDMI-A-1": 5, ... } monitor name -> active workspace id.
    Q_PROPERTY(QVariantMap activeWorkspaces READ activeWorkspaces NOTIFY activeWorkspacesChanged)

    // Name of the focused monitor. Empty until known.
    Q_PROPERTY(QString focusedMonitor READ focusedMonitor NOTIFY focusedMonitorChanged)

public:
    ~Compositor() override;

    // main() creates the one instance before the QML engine loads.
    static Compositor *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);
    // For C++ callers such as Ipc. May be null before main() has created it.
    static Compositor *instance() { return s_instance; }

    [[nodiscard]] virtual QString name() const = 0;

    // Switch to workspacew with this id (an id from `workspace`)
    Q_INVOKABLE virtual void switchToWorkspace(int id) = 0;

    [[nodiscard]] QVariantList workspaces() const { return m_workspaces; }
    [[nodiscard]] QVariantMap activeWorkspaces() const { return m_active; }
    [[nodiscard]] QString focusedMonitor() const { return m_focused; }

signals:
    void workspacesChanged();
    void activeWorkspacesChanged();
    void focusedMonitorChanged();

protected:
    explicit Compositor(QObject *parent = nullptr);

    // Each helper compares before assigning and emits only on a real change.
    // They return true when the value changed, so a backend can log it.
    bool applyWorkspaces(const QVariantList &workspaces);
    bool applyActiveWorkspaces(const QVariantMap &active);
    bool applyFocusedMonitor(const QString &monitor);

private:
    static Compositor *s_instance;

    QVariantList m_workspaces;
    QVariantMap m_active;
    QString m_focused;
};

} // namespace astra
