// qml/Bar/Battery/BatteryPopup.qml

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

BarPopup {
    id: root

    required property string icon

    width: 240
    height: 48
    title: "astraeus-battery"

    RowLayout {
        anchors.fill: parent
        spacing: Theme.widgetSpacing * 2
        visible: Battery.hasBattery

        IconImage {
            name: root.icon
            sourceSize: Qt.size(16, 16)
            color: Theme.colors.foreground
            Layout.preferredWidth: 20
            Layout.preferredHeight: 20
        }

        // Charge bar. Not a HorizontalSlider, because there is nothing to drag.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 6
            radius: height / 2
            color: Theme.colors.surfaceAlt

            Rectangle {
                width: parent.width * Battery.percent / 100
                height: parent.height
                radius: parent.radius
                color: Theme.colors.accent
            }
        }

        Text {
            text: Battery.percent + "%"
            color: Theme.colors.foregroundAlt
            font.family: Config.fontFamily
            font.pixelSize: Theme.fontSize
            horizontalAlignment: Text.AlignRight
            Layout.preferredWidth: 40
        }
    }

    Text {
        anchors.centerIn: parent
        visible: !Battery.hasBattery
        text: "No Battery Detected on System"
        color: Theme.colors.foregroundAlt
        font.family: Config.fontFamily
        font.pixelSize: Theme.fontSize * 0.75
    }

    onKeyPressed: event => {
        if (event.key === Qt.Key_Q) {
            root.dismiss();
            event.accepted = true;
        }
    }
}
