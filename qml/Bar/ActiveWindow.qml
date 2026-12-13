// qml/Bar/ActiveWindow.qml

import Astraeus
import QtQuick
import QtQuick.Layouts

// Title of the focused Window. Ellides whenre there is not enough room.
BarWidget {
    visible: Hyprland.activeWindowTitle !== ""

    BarText {
        Layout.fillWidth: true
        text: Hyprland.activeWindowTitle
        elide: Text.ElideRight
        maximumLineCount: 1
    }
}

