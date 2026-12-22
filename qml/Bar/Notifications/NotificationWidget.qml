// qml/Bar/Notifications/NotificationWidget.qml

import Astraeus
import QtQuick

// Bell with the number of uncleared notifications. Hover opens the popup, click toggles
// Do not Disturb
BarWidget {
    id: root

    popup: NotificationPopup {}
    popupName: "notifications"

    icon: Notifications.doNotDisturb ? "notifications-disturb" : "notifications"
    iconTint: Notifications.doNotDisturb ? Theme.colors.muted : Theme.colors.foreground

    interactive: true
    onClicked: Notifications.toggleDoNotDisturb()

    Text {
        visible: Notifications.count > 0
        text: Notifications.count > 99 ? "99+" : Notifications.count
        color: Notifications.doNotDisturb ? Theme.colors.muted : Theme.colors.accent
        font.family: Config.fontFamily
        font.pixelSize: Theme.fontSize
        font.weight: Font.Bold
        verticalAlignment: Text.AlignVCenter
    }
}
