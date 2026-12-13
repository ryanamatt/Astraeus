// qml/Bar/Clock/Clock.qml

import Astraeus
import QtQuick

BarWidget {
    id: root

    property string format: "ddd MMM d hh:mm"
    property date now: new Date()

    BarText {
        text: Qt.formatDateTime(root.now, root.format)
        font.weight: Font.Medium
    }

    Timer {
        interval: 1000
        running: true
        repeat: true

        onTriggered: root.now = new Date()
    }
}
