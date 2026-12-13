// qml/Bar/ActiveWindow.qml

import Astraeus
import QtQuick

// Title of the focused Window. Ellides whenre there is not enough room.
Text {
    text: Hyprland.activeWindowTitle
    visible: text !== ""
    color: Theme.foreground
    elide: Text.ElideRight
    maximumLineCount: 1
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontSize
}

