// src/system/Notifications.hpp

#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <qqmlintegration.h>

namespace astra {

// Desktop notification server. Claims org.freedesktop.Notifications on the session bus, keeps the
// notifications the user has not cleared yet, and decides which of them are shown as toasts.
//
// Nothing else on the bus can own the name at the same time, so a running dunst, mako or swaync
// makes `available` false (stop it first).
class Notifications : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Uncleared notifications, newest first. Every entry is a map with:
    //   id, appName, icon, summary (plain text), body (Text.StyledText, only <b> <i> <u> <br> left),
    //   urgency (0 low, 1 normal, 2 critical), timestamp (ms since epoch),
    //   actions ([{key, label}], without "default"), hasDefault
    Q_PROPERTY(QVariantList notifications READ notifications NOTIFY notificationsChanged)
    // The subset that is currently shown as a toast, newest first. Same entry shape.
    Q_PROPERTY(QVariantList toasts READ toasts NOTIFY toastsChanged)
    Q_PROPERTY(int count READ count NOTIFY notificationsChanged)
    // While on, new notifications are stored but no toast is shown.
    Q_PROPERTY(bool doNotDisturb READ doNotDisturb NOTIFY doNotDisturbChanged)
    // False when the bus name could not be claimed, for example because another daemon runs.
    Q_PROPERTY(bool available READ available CONSTANT)

public:
    explicit Notifications(QObject *parent = nullptr);

    [[nodiscard]] QVariantList notifications() const;
    [[nodiscard]] QVariantList toasts() const;
    [[nodiscard]] int count() const { return static_cast<int>(m_entries.size()); }
    [[nodiscard]] bool doNotDisturb() const { return m_doNotDisturb; }
    [[nodiscard]] bool available() const { return m_available; }

    // Remove a notification for good. The sender is told it was dismissed.
    Q_INVOKABLE void dismiss(uint id);
    Q_INVOKABLE void clearAll();
    // Hide the toast but keep the notification in the list.
    Q_INVOKABLE void hideToast(uint id);
    // Pause (true) or restart (false) the toast's expiry timer, used while the pointer is over it.
    Q_INVOKABLE void holdToast(uint id, bool hold);
    // Tell the sending app that an action was chosen. "default" is the click on the body.
    Q_INVOKABLE void invokeAction(uint id, const QString &key);

    Q_INVOKABLE void setDoNotDisturb(bool enabled);
    Q_INVOKABLE void toggleDoNotDisturb() { setDoNotDisturb(!m_doNotDisturb); }

    // ----- Called by the D-Bus adaptor (not part of the QML API) -----
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    uint notify(const QString &appName, uint replacesId, const QString &appIcon, const QString &summary,
                const QString &body, const QStringList &actions, const QVariantMap &hints, int expireTimeout);
    void closeFromBus(uint id);
    [[nodiscard]] static QStringList capabilities();

signals:
    void notificationsChanged();
    void toastsChanged();
    void doNotDisturbChanged();

    // Relayed to the bus by the adaptor
    void closed(uint id, uint reason);
    void actionInvoked(uint id, const QString &actionKey);

private:
    struct Action {
        QString key;
        QString label;
    };

    struct Entry {
        uint id = 0;
        QString appName;
        QString icon;
        QString summary;
        QString body;
        int urgency = 1;
        qint64 timestamp = 0;
        int expireTimeout = -1;
        QList<Action> actions;
        bool hasDefault = false;
        bool transient = false;
        bool resident = false;
        bool toast = false;
    };

    [[nodiscard]] qsizetype indexOf(uint id) const;
    [[nodiscard]] uint nextId();
    [[nodiscard]] static QVariantMap toVariant(const Entry &entry);
    [[nodiscard]] static int toastDurationMs(const Entry &entry);

    // Drops the entry without telling anyone. Returns false if it does not exist.
    bool takeEntry(uint id);
    // Drops the entry, emits the change signals and tells the sender why.
    bool removeEntry(uint id, uint reason);
    void trimToasts();
    void startToastTimer(uint id);
    void stopToastTimer(uint id);

    QList<Entry> m_entries; // newest first
    QHash<uint, QTimer *> m_toastTimers;
    uint m_nextId = 1;
    bool m_doNotDisturb = false;
    bool m_available = false;
};

} // namespace astra
