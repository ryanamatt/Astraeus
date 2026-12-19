// src/system/Network.cpp

#include "system/Network.hpp"

#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/IpConfig>
#include <NetworkManagerQt/Manager>
#include <NetworkManagerQt/WiredDevice>
#include <NetworkManagerQt/WirelessDevice>
#include <algorithm>
#include <networkmanagerqt/accesspoint.h>
#include <networkmanagerqt/connectionsettings.h>
#include <networkmanagerqt/device.h>
#include <networkmanagerqt/manager.h>
#include <networkmanagerqt/wireddevice.h>
#include <qloggingcategory.h>
#include <utility>

#include "core/Log.hpp"

namespace astra {

namespace {

using ConnType = NetworkManager::ConnectionSettings::ConnectionType;
using Active = NetworkManager::ActiveConnection;

bool isLink(const Active::Ptr &connection) {
    return connection && (connection->type() == ConnType::Wired || connection->type() == ConnType::Wireless);
}

// The link the bar should show: the primary connection if it is a real link,
// otherwise any activated link, otherwise one that is still coming up.
// VPNs and bridges are skipped, they have no signal strength to show.
Active::Ptr pickConnection() {
    auto primary = NetworkManager::primaryConnection();
    if (isLink(primary) && primary->state() == Active::Activated) { return primary; }

    const auto all = NetworkManager::activeConnections();
    for (const auto state : {Active::Activated, Active::Activating}) {
        for (const auto &connection : all) {
            if (isLink(connection) && connection->state() == state) { return connection; }
        }
    }
    return {};
}

bool hasWifiDevice() {
    const auto devices = NetworkManager::networkInterfaces();
    return std::ranges::any_of(devices, [](const auto &d) { return d->type() == NetworkManager::Device::Wifi; });
}

QString connectivityName(NetworkManager::Connectivity connectivity) {
    switch (connectivity) {
        case NetworkManager::Full: return QStringLiteral("full");
        case NetworkManager::Limited: return QStringLiteral("limited");
        case NetworkManager::Portal: return QStringLiteral("portal");
        case NetworkManager::NoConnectivity: return QStringLiteral("none");
        default: return QStringLiteral("unknown");
    }
}

} // namespace

Network::Network(QObject *parent) : QObject(parent) {
    // Events come in bursts (a roam touches the connection, device, access point at once),
    // coalesce them into one refresh
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(0);
    connect(&m_refreshTimer, &QTimer::timeout, this, &Network::refresh);

    auto *notifier = NetworkManager::notifier();
    connect(notifier, &NetworkManager::Notifier::serviceAppeared, this, &Network::scheduleRefresh);
    connect(notifier, &NetworkManager::Notifier::serviceDisappeared, this, &Network::scheduleRefresh);
    connect(notifier, &NetworkManager::Notifier::statusChanged, this, &Network::scheduleRefresh);
    connect(notifier, &NetworkManager::Notifier::connectivityChanged, this, &Network::scheduleRefresh);
    connect(notifier, &NetworkManager::Notifier::primaryConnectionChanged, this, &Network::scheduleRefresh);
    connect(notifier, &NetworkManager::Notifier::activeConnectionsChanged, this, &Network::scheduleRefresh);
    connect(notifier, &NetworkManager::Notifier::wirelessEnabledChanged, this, &Network::scheduleRefresh);
    connect(notifier, &NetworkManager::Notifier::wirelessHardwareEnabledChanged, this, &Network::scheduleRefresh);
    connect(notifier, &NetworkManager::Notifier::deviceAdded, this, &Network::scheduleRefresh);
    connect(notifier, &NetworkManager::Notifier::deviceRemoved, this, &Network::scheduleRefresh);

    refresh();
}

void Network::setWifiEnabled(bool enabled) {
    qCDebug(log::lcNetwork) << "setWifiEnabeld" << enabled;
    // No optimistic update: NetworkManager answers with wirelessEnabledChanged.
    NetworkManager::setWirelessEnabled(enabled);
}

void Network::scheduleRefresh() {
    if (!m_refreshTimer.isActive()) { m_refreshTimer.start(); }
}

void Network::refresh() {
    const bool up = NetworkManager::status() != NetworkManager::Unknown;
    apply(m_available, up, &Network::availableChanged);
    apply(m_wifiEnabled, NetworkManager::isWirelessEnabled(), &Network::wifiEnabledChanged);
    apply(m_wifiSupported, hasWifiDevice(), &Network::wifiSupportedChanged);
    apply(m_connectivity, connectivityName(NetworkManager::connectivity()), &Network::connectivityChanged);

    const auto active = up ? pickConnection() : Active::Ptr();
    track(active);

    QString state = up ? QStringLiteral("disconnected") : QStringLiteral("unavailable");
    QString type = QStringLiteral("none");
    QString name;
    QString ssid;
    QString interfaceName;
    QString ipAddress;
    QString gateway;
    int strength = 0;
    int frequency = 0;
    int linkSpeed = 0;

    if (active) {
        const bool connected = active->state() == Active::Activated;
        state = connected ? QStringLiteral("connected") : QStringLiteral("connecting");
        type = active->type() == ConnType::Wireless ? QStringLiteral("wifi") : QStringLiteral("ethernet");
        name = active->id();
    }

    if (m_device) {
        interfaceName = m_device->interfaceName();
        const auto ipConfig = m_device->ipV4Config();
        const auto addresses = ipConfig.addresses();
        if (!addresses.isEmpty()) {
            ipAddress = addresses.first().ip().toString();
            gateway = ipConfig.gateway();
        }
    }

    // NetworkManagerQt reports bit rates in kbit/s.
    if (const auto wifi = m_device.objectCast<NetworkManager::WirelessDevice>()) {
        linkSpeed = wifi->bitRate() / 1000;
    } else if (const auto wired = m_device.objectCast<NetworkManager::WiredDevice>()) {
        linkSpeed = wired->bitRate() / 1000;
    }

    if (m_accessPoint) {
        ssid = m_accessPoint->ssid();
        strength = m_accessPoint->signalStrength();
        frequency = static_cast<int>(m_accessPoint->frequency());
    }

    qCDebug(log::lcNetwork) << "refresh" << state << type << name << interfaceName << ipAddress << "strength"
                            << strength << "speed" << linkSpeed;

    apply(m_state, state, &Network::stateChanged);
    apply(m_type, type, &Network::typeChanged);
    apply(m_name, name, &Network::nameChanged);
    apply(m_ssid, ssid, &Network::ssidChanged);
    apply(m_strength, strength, &Network::strengthChanged);
    apply(m_frequency, frequency, &Network::frequencyChanged);
    apply(m_linkSpeed, linkSpeed, &Network::linkSpeedChanged);
    apply(m_interfaceName, interfaceName, &Network::interfaceNameChanged);
    apply(m_ipAddress, ipAddress, &Network::ipAddressChanged);
    apply(m_gateway, gateway, &Network::gatewayChanged);
}

void Network::track(const Active::Ptr &active) {
    NetworkManager::Device::Ptr device;
    if (active && !active->devices().isEmpty()) {
        device = NetworkManager::findNetworkInterface(active->devices().constFirst());
    }

    const auto wifi = device.objectCast<NetworkManager::WirelessDevice>();
    const auto wired = device.objectCast<NetworkManager::WiredDevice>();
    NetworkManager::AccessPoint::Ptr accessPoint;
    if (wifi) { accessPoint = wifi->activeAccessPoint(); }

    if (active == m_active && device == m_device && accessPoint == m_accessPoint) { return; }

    for (const auto &link : std::as_const(m_links)) { disconnect(link); }
    m_links.clear();
    m_active = active;
    m_device = device;
    m_accessPoint = accessPoint;

    auto watch = [this](const auto *sender, auto signal) {
        m_links << connect(sender, signal, this, &Network::scheduleRefresh);
    };

    if (active) { watch(active.data(), &Active::stateChanged); }
    if (device) {
        watch(device.data(), &NetworkManager::Device::stateChanged);
        watch(device.data(), &NetworkManager::Device::ipV4ConfigChanged);
    }
    if (wifi) {
        watch(wifi.data(), &NetworkManager::WirelessDevice::activeAccessPointChanged);
        watch(wifi.data(), &NetworkManager::WirelessDevice::bitRateChanged);
    }
    if (wired) { watch(wired.data(), &NetworkManager::WiredDevice::bitRateChanged); }
    if (accessPoint) { watch(accessPoint.data(), &NetworkManager::AccessPoint::signalStrengthChanged); }
}

template <typename T> void Network::apply(T &field, const std::type_identity_t<T> &value, void (Network::*changed)()) {
    if (field == value) { return; }
    field = value;
    emit(this->*changed)();
}

} // namespace astra
