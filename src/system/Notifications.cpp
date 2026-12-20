
// src/system/Notifications.cpp

#include "system/Notifications.hpp"

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusError>
#include <QDateTime>
#include <QRegularExpression>
#include <algorithm>

#include "Version.hpp"
#include "core/Log.hpp"

namespace astra {

namespace {

constexpr int kDefaultToastMs = 5000;
constexpr int kMaxToasts = 4;
constexpr qsizetype kMaxHistory = 100;

// CloseReason values from the Desktop Notifications spec
constexpr uint kReasonExpired = 1;
constexpr uint kReasonDismissed = 2;
constexpr uint kReasonClosedByCall = 3;

// Bodies may contain a small HTML subset. Keep only <b>, <i>, <u> and line breaks, so a sender can
// not make the shell load images or follow links. Qt's StyledText renders what is left.
QString sanitizeBody(QString body) {
    static const QRegularExpression lineBreak(QStringLiteral(R"(<br\s*/?>)"),
                                              QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression otherTags(QStringLiteral(R"(<(?!/?[biu]>)[^>]*>)"),
                                              QRegularExpression::CaseInsensitiveOption);
    body.replace(lineBreak, QStringLiteral("\n"));
    body.remove(otherTags);
    body.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
    body.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    body.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    return body;
}

// Icon order from the spec: image-path hint, then app_icon, then the desktop entry name.
QString resolveIcon(const QString &appIcon, const QVariantMap &hints) {
    QString imagePath = hints.value(QStringLiteral("image-path")).toString();
    if (!imagePath.isEmpty()) { return imagePath; }
    if (!appIcon.isEmpty()) { return appIcon; }
    return hints.value(QStringLiteral("desktop-entry")).toString();
}

} // namespace

// The wire side. Qt exports the public slots and signals of an adaptor as D-Bus methods and
// signals, so the names below must match the spec exactly.
class NotificationsAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")

public:
    explicit NotificationsAdaptor(Notifications *owner) : QDBusAbstractAdaptor(owner), m_owner(owner) {}

public slots:
    static QStringList GetCapabilities() { return Notifications::capabilities(); }

    uint Notify(const QString &appName, uint replacesId, const QString &appIcon, const QString &summary,
                const QString &body, const QStringList &actions, const QVariantMap &hints, int expireTimeout) {
        return m_owner->notify(appName, replacesId, appIcon, summary, body, actions, hints, expireTimeout);
    }

    void CloseNotification(uint id) { m_owner->closeFromBus(id); }

    // Non-const reference parameters are the "out" arguments, the return value is the name.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    static QString GetServerInformation(QString &vendor, QString &version, QString &specVersion) {
        vendor = QStringLiteral("astraeus");
        version = QString::fromUtf8(ASTRA_VERSION);
        specVersion = QStringLiteral("1.2");
        return QStringLiteral("Astraeus");
    }

signals:
    // moc names the generated definitions _t1, _t2
    // NOLINTBEGIN(readability-inconsistent-declaration-parameter-name)
    void NotificationClosed(uint id, uint reason);
    void ActionInvoked(uint id, const QString &actionKey);
    // NOLINTEND(readability-inconsistent-declaration-parameter-name)

private:
    Notifications *m_owner;
};

Notifications::Notifications(QObject *parent) : QObject(parent) {
    auto *adaptor = new NotificationsAdaptor(this);
    connect(this, &Notifications::closed, adaptor, &NotificationsAdaptor::NotificationClosed);
    connect(this, &Notifications::actionInvoked, adaptor, &NotificationsAdaptor::ActionInvoked);

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qCWarning(log::lcNotifications) << "no session bus, notifications are disabled";
        return;
    }
    if (!bus.registerObject(QStringLiteral("/org/freedesktop/Notifications"), this)) {
        qCWarning(log::lcNotifications) << "could not register the notification object:" << bus.lastError().message();
        return;
    }
    // Fails instead of queueing when the name is taken
    if (!bus.registerService(QStringLiteral("org.freedesktop.Notifications"))) {
        qCWarning(log::lcNotifications)
            << "org.freedesktop.Notifications is already owned (is dunst, mako or swaync running?),"
            << "notifications are disabled";
        return;
    }

    m_available = true;
    qCInfo(log::lcNotifications) << "listening on org.freedesktop.Notifications";
}

QStringList Notifications::capabilities() {
    return {
        QStringLiteral("body"),        QStringLiteral("body-markup"), QStringLiteral("actions"),
        QStringLiteral("icon-static"), QStringLiteral("persistence"),
    };
}

// ----- Queries -----

QVariantList Notifications::notifications() const {
    QVariantList list;
    list.reserve(m_entries.size());
    for (const Entry &entry : m_entries) { list.append(toVariant(entry)); }
    return list;
}

QVariantList Notifications::toasts() const {
    QVariantList list;
    for (const Entry &entry : m_entries) {
        if (entry.toast) { list.append(toVariant(entry)); }
    }
    return list;
}

QVariantMap Notifications::toVariant(const Entry &entry) {
    QVariantList actions;
    for (const Action &action : entry.actions) {
        actions.append(QVariantMap{{QStringLiteral("key"), action.key}, {QStringLiteral("label"), action.label}});
    }
    return {
        {QStringLiteral("id"), entry.id},
        {QStringLiteral("appName"), entry.appName},
        {QStringLiteral("icon"), entry.icon},
        {QStringLiteral("summary"), entry.summary},
        {QStringLiteral("body"), entry.body},
        {QStringLiteral("urgency"), entry.urgency},
        {QStringLiteral("timestamp"), entry.timestamp},
        {QStringLiteral("actions"), actions},
        {QStringLiteral("hasDefault"), entry.hasDefault},
    };
}

qsizetype Notifications::indexOf(uint id) const {
    const auto it = std::ranges::find(m_entries, id, &Entry::id);
    return it == m_entries.end() ? -1 : std::distance(m_entries.begin(), it);
}

uint Notifications::nextId() {
    uint id = m_nextId++;
    if (id == 0) { id = m_nextId++; } // 0 means "no id" on the wire
    return id;
}

// Critical notifications and "never expire" requests stay until the user acts.
int Notifications::toastDurationMs(const Entry &entry) {
    if (entry.urgency == 2 || entry.expireTimeout == 0) { return 0; }
    return entry.expireTimeout < 0 ? kDefaultToastMs : entry.expireTimeout;
}

// ----- Incoming -----

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
uint Notifications::notify(const QString &appName, uint replacesId, const QString &appIcon, const QString &summary,
                           const QString &body, const QStringList &actions, const QVariantMap &hints,
                           int expireTimeout) {
    Entry entry;
    entry.appName = appName;
    entry.icon = resolveIcon(appIcon, hints);
    entry.summary = summary;
    entry.body = sanitizeBody(body);
    entry.urgency = std::clamp(hints.value(QStringLiteral("urgency"), 1).toInt(), 0, 2);
    entry.transient = hints.value(QStringLiteral("transient")).toBool();
    entry.resident = hints.value(QStringLiteral("resident")).toBool();
    entry.timestamp = QDateTime::currentMSecsSinceEpoch();
    entry.expireTimeout = expireTimeout;

    // `actions` is a flat list: key, label, key, label, ...
    for (qsizetype i = 0; i + 1 < actions.size(); i += 2) {
        if (actions[i] == QStringLiteral("default")) {
            entry.hasDefault = true;
        } else {
            entry.actions.append({.key = actions[i], .label = actions[i + 1]});
        }
    }

    // A replacement keeps its id but moves to the top and gets a fresh toast.
    const bool replaced = replacesId != 0 && takeEntry(replacesId);
    entry.id = replaced ? replacesId : nextId();
    const uint id = entry.id;

    qCDebug(log::lcNotifications) << "notify" << id << (replaced ? "(replaces)" : "") << appName << summary;

    // Transient notifications are not meant for a history, and with Do Not Disturb they have no
    // other place to go.
    if (entry.transient && m_doNotDisturb) {
        emit notificationsChanged();
        emit toastsChanged();
        return id;
    }

    entry.toast = !m_doNotDisturb;
    m_entries.prepend(std::move(entry));
    if (m_entries.constFirst().toast) {
        startToastTimer(id);
        trimToasts();
    }
    while (m_entries.size() > kMaxHistory) { removeEntry(m_entries.constLast().id, kReasonExpired); }

    emit notificationsChanged();
    emit toastsChanged();
    return id;
}

void Notifications::closeFromBus(uint id) {
    qCDebug(log::lcNotifications) << "CloseNotification" << id;
    removeEntry(id, kReasonClosedByCall);
}

// ----- Actions from the UI -----

void Notifications::dismiss(uint id) { removeEntry(id, kReasonDismissed); }

void Notifications::clearAll() {
    if (m_entries.isEmpty()) { return; }

    QList<uint> ids;
    ids.reserve(m_entries.size());
    for (const Entry &entry : std::as_const(m_entries)) { ids.append(entry.id); }

    m_entries.clear();
    for (QTimer *timer : std::as_const(m_toastTimers)) {
        timer->stop();
        timer->deleteLater();
    }
    m_toastTimers.clear();

    emit notificationsChanged();
    emit toastsChanged();
    for (const uint id : std::as_const(ids)) { emit closed(id, kReasonDismissed); }
}

void Notifications::hideToast(uint id) {
    const qsizetype i = indexOf(id);
    if (i < 0 || !m_entries[i].toast) { return; }

    stopToastTimer(id);
    if (m_entries[i].transient) {
        removeEntry(id, kReasonExpired);
        return;
    }
    m_entries[i].toast = false;
    emit toastsChanged();
}

void Notifications::holdToast(uint id, bool hold) {
    const qsizetype i = indexOf(id);
    if (i < 0 || !m_entries[i].toast) { return; }

    if (hold) {
        stopToastTimer(id);
    } else {
        startToastTimer(id);
    }
}

void Notifications::invokeAction(uint id, const QString &key) {
    const qsizetype i = indexOf(id);
    if (i < 0) { return; }
    const bool resident = m_entries[i].resident;

    qCDebug(log::lcNotifications) << "action" << key << "on" << id;
    emit actionInvoked(id, key);

    // The spec closes a notification after an action unless the sender marked it resident.
    if (resident) {
        hideToast(id);
    } else {
        removeEntry(id, kReasonDismissed);
    }
}

void Notifications::setDoNotDisturb(bool enabled) {
    if (enabled == m_doNotDisturb) { return; }
    m_doNotDisturb = enabled;
    qCDebug(log::lcNotifications) << "do not disturb" << enabled;
    emit doNotDisturbChanged();
    if (!enabled) { return; }

    // Turning it on also clears whatever toast is on screen right now.
    QList<uint> ids;
    for (const Entry &entry : std::as_const(m_entries)) {
        if (entry.toast) { ids.append(entry.id); }
    }
    for (const uint id : std::as_const(ids)) { hideToast(id); }
}

// ----- Internals -----

bool Notifications::takeEntry(uint id) {
    const qsizetype i = indexOf(id);
    if (i < 0) { return false; }
    m_entries.removeAt(i);
    stopToastTimer(id);
    return true;
}

bool Notifications::removeEntry(uint id, uint reason) {
    const qsizetype i = indexOf(id);
    if (i < 0) { return false; }

    const bool hadToast = m_entries[i].toast;
    takeEntry(id);
    emit notificationsChanged();
    if (hadToast) { emit toastsChanged(); }
    emit closed(id, reason);
    return true;
}

// Only the newest few toasts are on screen. The older ones stay in the list.
void Notifications::trimToasts() {
    QList<uint> overflow;
    qsizetype shown = 0;
    for (const Entry &entry : std::as_const(m_entries)) {
        if (entry.toast && ++shown > kMaxToasts) { overflow.append(entry.id); }
    }
    for (const uint id : std::as_const(overflow)) { hideToast(id); }
}

void Notifications::startToastTimer(uint id) {
    stopToastTimer(id);

    const qsizetype i = indexOf(id);
    if (i < 0) { return; }
    const int duration = toastDurationMs(m_entries[i]);
    if (duration <= 0) { return; }

    auto *timer = new QTimer(this);
    timer->setSingleShot(true);
    timer->setInterval(duration);
    connect(timer, &QTimer::timeout, this, [this, id] { hideToast(id); });
    m_toastTimers.insert(id, timer);
    timer->start();
}

void Notifications::stopToastTimer(uint id) {
    if (QTimer *timer = m_toastTimers.take(id)) {
        timer->stop();
        timer->deleteLater();
    }
}

} // namespace astra

#include "Notifications.moc"
