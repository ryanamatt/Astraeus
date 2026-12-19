// qml/Bar/Network/NetworkWidget.qml

import Astraeus
import QtQuick

BarWidget {
    id: root

    popup: NetworkPopup {
        icon: root.icon
    }
    popupName: "network"

    icon: {
        if (!Network.available)
            return "network-error";
        if (Network.state === "connecting")
            return "network-wireless-acquiring";
        if (Network.state !== "connected")
            return Network.wifiSupported && !Network.wifiEnabled ? "network-wireless-offline" : "network-offline";
        if (Network.type === "ethernet")
            return "network-wired";
        if (Network.strength < 20)
            return "network-wireless-signal-none";
        if (Network.strength < 40)
            return "network-wireless-signal-weak";
        if (Network.strength < 60)
            return "network-wireless-signal-ok";
        if (Network.strength < 80)
            return "network-wireless-signal-good";
        return "network-wireless-signal-excellent";
    }
    iconTint: {
        if (Network.state !== "connected")
            return Theme.colors.muted;
        if (Network.connectivity === "limited" || Network.connectivity === "portal")
            return Theme.colors.warning;
        return Theme.colors.foreground;
    }
}
