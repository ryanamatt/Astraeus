// src/system/Network.hpp

#pragma once

#include <NetworkManagerQt/AccessPoint>
#include <NetworkManagerQt/ActiveConnection>
#include <NetworkManagerQt/Device>
#include <QList>
#include <QMetaObject>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <qtmetamacros.h>
#include <type_traits>

namespace astra {

// Primary network link (Wi-Fi or Ethernet), via NetworkManager over D-Bus
// (NetworkManagerQt). NetworkManagerQt caches the daemon state and emits
// signals, so nothing here blocks or polls.
class Network : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // False when the NetworkManager daemon is not running
    Q_PROPERTY(bool available READ available NOTIFY availableChanged);
    // "unavailable", "disconnected", "connecting", or "connected"
    Q_PROPERTY(QString state READ state NOTIFY stateChanged);
    // "wifi", "ethernet", or "none"
    Q_PROPERTY(QString type READ type NOTIFY typeChanged);
    // NetworkManager profile name, .e.g "Home" or "Wired Connection 1"
    Q_PROPERTY(QString name READ name NOTIFY nameChanged);
    // Name of the access point, empty unless type is "wifi"
    Q_PROPERTY(QString ssid READ ssid NOTIFY ssidChanged);
    // 0 to 100, only meaningful when type is "wifi"
    Q_PROPERTY(int strength READ strength NOTIFY strengthChanged);
    // Center frequency in Mhz, 0 when unknown or not Wi-fi
    Q_PROPERTY(int frequency READ frequency NOTIFY frequencyChanged);
    // Negotiated Link speed in Mbit/s, 0 when unkown
    Q_PROPERTY(int linkSpeed READ linkSpeed NOTIFY linkSpeedChanged);
    Q_PROPERTY(QString interfaceName READ interfaceName NOTIFY interfaceNameChanged);
    Q_PROPERTY(QString ipAddress READ ipAddress NOTIFY ipAddressChanged);
    Q_PROPERTY(QString gateway READ gateway NOTIFY gatewayChanged);
    // "full", "limited", "portal", "none", or "unknown" (unknown when NM connectivity checking is off)
    Q_PROPERTY(QString connectivity READ connectivity NOTIFY connectivityChanged);
    // Radio Switch state, and whether this machine has a Wi-Fi adapter at all.
    Q_PROPERTY(bool wifiEnabled READ wifiEnabled NOTIFY wifiEnabledChanged);
    Q_PROPERTY(bool wifiSupported READ wifiSupported NOTIFY wifiSupportedChanged);

public:
    explicit Network(QObject *parent = nullptr);

    [[nodiscard]] bool available() const { return m_available; }
    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] QString type() const { return m_type; }
    [[nodiscard]] QString name() const { return m_name; }
    [[nodiscard]] QString ssid() const { return m_ssid; }
    [[nodiscard]] int strength() const { return m_strength; }
    [[nodiscard]] int frequency() const { return m_frequency; }
    [[nodiscard]] int linkSpeed() const { return m_linkSpeed; }
    [[nodiscard]] QString interfaceName() const { return m_interfaceName; }
    [[nodiscard]] QString ipAddress() const { return m_ipAddress; }
    [[nodiscard]] QString gateway() const { return m_gateway; }
    [[nodiscard]] QString connectivity() const { return m_connectivity; }
    [[nodiscard]] bool wifiEnabled() const { return m_wifiEnabled; }
    [[nodiscard]] bool wifiSupported() const { return m_wifiSupported; }

    Q_INVOKABLE static void setWifiEnabled(bool enabled);
    Q_INVOKABLE void toggleWifi() const { setWifiEnabled(!m_wifiEnabled); }

signals:
    void availableChanged();
    void stateChanged();
    void typeChanged();
    void nameChanged();
    void ssidChanged();
    void strengthChanged();
    void frequencyChanged();
    void linkSpeedChanged();
    void interfaceNameChanged();
    void ipAddressChanged();
    void gatewayChanged();
    void connectivityChanged();
    void wifiEnabledChanged();
    void wifiSupportedChanged();

private:
    void scheduleRefresh();
    void refresh();
    // Follow the object that belong to the active link, and drop the old ones.
    void track(const NetworkManager::ActiveConnection::Ptr &active);

    template <typename T> void apply(T &field, const std::type_identity_t<T> &value, void (Network::*changed)());

    bool m_available = false;
    QString m_state = QStringLiteral("unavailable");
    QString m_type = QStringLiteral("none");
    QString m_name;
    QString m_ssid;
    int m_strength = 0;
    int m_frequency = 0;
    int m_linkSpeed = 0;
    QString m_interfaceName;
    QString m_ipAddress;
    QString m_gateway;
    QString m_connectivity = QStringLiteral("unknown");
    bool m_wifiEnabled = false;
    bool m_wifiSupported = false;

    // Kept alive on purpose: NetworkManagerQt hands out shared pointers and
    // drops its cached object once the last one goes away.
    NetworkManager::ActiveConnection::Ptr m_active;
    NetworkManager::Device::Ptr m_device;
    NetworkManager::AccessPoint::Ptr m_accessPoint;
    QList<QMetaObject::Connection> m_links;

    QTimer m_refreshTimer;
};

} // namespace astra
