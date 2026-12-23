// qml/Battery/BatteryWidget.qml

import Astraeus
import QtQuick
import QtQuick.Layouts

BarWidget {
    id: root

    popup: BatteryPopup {
        icon: root.icon
    }
    popupName: "battery"

    icon: {
        if (!Battery.hasBattery)
            return "battery-missing";
        if (Battery.percent <= 10)
            return "battery-caution";
        if (Battery.percent <= 30)
            return "battery-low";
        if (Battery.percent <= 80)
            return "battery-good";
        return "battery-full";
    }

    Text {
        visible: Battery.hasBattery
        text: Battery.percent + "%"
        color: Theme.colors.foreground
        font.family: Config.fontFamily
        font.pixelSize: Theme.fontSize
        Layout.alignment: Qt.AlignVCenter
    }
}
