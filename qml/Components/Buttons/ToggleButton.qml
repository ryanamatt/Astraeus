// qml/Components/Buttons/ToggleButton.qml

import Astraeus
import QtQuick

Item {
    id: root
    implicitWidth: fullRect.implicitWidth
    implicitHeight: fullRect.implicitHeight

    property bool condition: false

    signal toggled(bool newValue)

    Rectangle {
        id: fullRect

        implicitWidth: 34
        implicitHeight: 18
        radius: height / 2
        anchors.verticalCenter: parent.verticalCenter
        color: root.condition ? Theme.colors.accent : Theme.colors.overlay
        border.width: 1
        border.color: root.condition ? Theme.colors.accent : Theme.colors.border

        Behavior on color {
            ColorAnimation {
                duration: 120
            }
        }
        Behavior on border.color {
            ColorAnimation {
                duration: 120
            }
        }

        Rectangle {
            width: 14
            height: 14
            radius: 7
            color: Theme.colors.foreground
            anchors.verticalCenter: parent.verticalCenter
            x: root.condition ? parent.width - width - 2 : 2

            Behavior on x {
                NumberAnimation {
                    duration: 120
                    easing.type: Easing.OutCubic
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: root.toggled(!root.condition)
        }
    }
}
