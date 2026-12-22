// qml/Bar/Clock/Clock.qml

import Astraeus
import QtQuick

BarWidget {
    id: root

    property string format: "ddd MMM d hh:mm"
    property date now: new Date()

    Text {
        text: Qt.formatDateTime(root.now, Config.barTimeFormat)
        color: Theme.colors.foreground
        font.family: Config.fontFamily
        font.pixelSize: Theme.fontSize
        verticalAlignment: Text.AlignVCenter
        font.weight: Font.Medium
    }

    Timer {
        interval: 1000
        running: true
        repeat: true

        onTriggered: root.now = new Date()
    }
}
