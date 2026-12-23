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
        let level = "battery-full";
        if (Battery.percent <= 10)
            level = "battery-caution";
        else if (Battery.percent <= 30)
            level = "battery-low";
        else if (Battery.percent <= 80)
            level = "battery-good";
        return Battery.charging ? level + "-charging" : level;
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
