// qml/Battery/BatteryWidget.qml

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

BarWidget {
    id: root

    property int index: 0
    readonly property int count: Battery.devices.length
    readonly property var current: count > 0 ? Battery.devices[index % count] : null

    popup: BatteryPopup {}
    popupName: "battery"
    // The face below draws the icon itself so that it can flip.
    icon: ""

    Timer {
        interval: 4000
        repeat: true
        running: root.count > 1 && !hover.hovered
        onTriggered: flip.restart()
    }

    // Icon and number turn over together like a split-flap board.
    SequentialAnimation {
        id: flip

        NumberAnimation {
            target: turn
            property: "angle"
            to: 90
            duration: 180
            easing.type: Easing.InCubic
        }
        ScriptAction {
            script: {
                root.index = (root.index + 1) % Math.max(root.count, 1);
                turn.angle = -90;
            }
        }
        NumberAnimation {
            target: turn
            property: "angle"
            to: 0
            duration: 320
            easing.type: Easing.OutBack
        }
    }

    Item {
        implicitWidth: face.implicitWidth
        implicitHeight: face.implicitHeight
        Layout.alignment: Qt.AlignVCenter

        HoverHandler {
            id: hover
        }

        Row {
            id: face

            readonly property color tint: {
                if (!root.current)
                    return Theme.colors.foreground;
                if (root.current.charging)
                    return Theme.colors.success;
                if (root.current.stale)
                    return Theme.colors.muted;
                return root.current.percent <= 10 ? Theme.colors.error : Theme.colors.foreground;
            }

            spacing: Theme.widgetSpacing
            transform: Rotation {
                id: turn
                axis {
                    x: 1
                    y: 0
                    z: 0
                }
                origin.x: face.width / 2
                origin.y: face.height / 2
            }

            IconImage {
                name: {
                    if (!root.current)
                        return "battery-missing";
                    if (root.current.kind === "mouse")
                        return "input-mouse";
                    if (root.current.kind === "keyboard")
                        return "input-keyboard";
                    return root.current.icon;
                }
                sourceSize: Qt.size(16, 16)
                color: face.tint
                anchors.verticalCenter: parent.verticalCenter
            }

            Text {
                visible: root.current !== null
                text: root.current ? root.current.percent + "%" : ""
                color: face.tint
                font.family: Config.fontFamily
                font.pixelSize: Theme.fontSize
                // Fixed width stops the bar shifting as the number changes.
                width: Theme.fontSize * 2.8
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
}
