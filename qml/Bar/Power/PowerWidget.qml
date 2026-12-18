// qml/Bar/Power/PowerWidget.qml

import Astraeus
import QtQuick

// Power icon. Hovering it opens the power menu.
BarWidget {
    id: root

    icon: "system-shutdown"

    popup: PowerPopup {}
    popupName: "power"
}
