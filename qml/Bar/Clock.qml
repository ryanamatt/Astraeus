// qml/Clock.qml

import Astraeus
import QtQuick

Text {
    id: root

    property date now: new Date()

    color: Theme.foreground
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontSize
    font.weight: Font.Medium
    text: Qt.formatDateTime(now, "ddd MMM d hh:mm")

    Timer {
        interval: 1000
        running: true
        repeat: true

        onTriggered: root.now = new Date()
    }
}
