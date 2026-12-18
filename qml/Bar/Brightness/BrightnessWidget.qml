// src/Brightness/BrightnessWidget.qml

import Astraeus
import QtQuick

BarWidget {
    id: root

    popup: BrightnessPopup {
        icon: root.icon
    }
    popupName: "brightness"

    icon: {
        return "brightness-high";
    }
    iconTint: Theme.colors.foreground

    interactive: true

    onScrolled: wheel => Brightness.setBrightness(Brightness.brightnessValue + (wheel.angleDelta.y > 0 ? 0.05 : -0.05))
}
