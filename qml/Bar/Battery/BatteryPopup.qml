// qml/Bar/Battery/BatteryPopup.qml

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

BarPopup {
    id: root

    width: 280
    height: Math.max(48, list.implicitHeight + Theme.barPadding * 2)
    title: "astraeus-battery"

    ColumnLayout {
        id: list

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.widgetSpacing * 2

        Repeater {
            model: Battery.devices

            ColumnLayout {
                id: row

                required property var modelData
                readonly property color levelColor: modelData.charging ? Theme.colors.success : modelData.stale
                                                                         ? Theme.colors.muted : modelData.percent <= 10
                                                                           ? Theme.colors.error : Theme.colors.accent

                Layout.fillWidth: true
                spacing: Theme.widgetSpacing / 2

                RowLayout {
                    spacing: Theme.widgetSpacing

                    IconImage {
                        name: row.modelData.kind === "mouse" ? "input-mouse" : row.modelData.kind === "keyboard" ? "input-keyboard" :
                                                                                                                   "computer-laptop"
                        sourceSize: Qt.size(16, 16)
                        color: Theme.colors.foreground
                    }

                    Text {
                        text: row.modelData.name
                        color: Theme.colors.foreground
                        font.family: Config.fontFamily
                        font.pixelSize: Theme.fontSize
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    IconImage {
                        name: row.modelData.icon
                        sourceSize: Qt.size(16, 16)
                        color: row.levelColor
                    }

                    Text {
                        text: row.modelData.percent + "%"
                        color: Theme.colors.foregroundAlt
                        font.family: Config.fontFamily
                        font.pixelSize: Theme.fontSize
                        horizontalAlignment: Text.AlignRight
                        Layout.preferredWidth: 40
                    }
                }

                // Charge bar. Not a HorizontalSlider, because there is nothing to drag.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 6
                    radius: height / 2
                    color: Theme.colors.surfaceAlt

                    Rectangle {
                        width: parent.width * row.modelData.percent / 100
                        height: parent.height
                        radius: parent.radius
                        color: row.levelColor
                    }
                }

                Text {
                    visible: row.modelData.stale
                    text: "Asleep or off, showing last reading"
                    color: Theme.colors.muted
                    font.family: Config.fontFamily
                    font.pixelSize: Theme.fontSize * 0.75
                }
            }
        }

        Text {
            visible: Battery.devices.length === 0
            text: "No batteries detected"
            color: Theme.colors.foregroundAlt
            font.family: Config.fontFamily
            font.pixelSize: Theme.fontSize * 0.75
            Layout.alignment: Qt.AlignHCenter
        }
    }

    onKeyPressed: event => {
        if (event.key === Qt.Key_Q) {
            root.dismiss();
            event.accepted = true;
        }
    }
}
