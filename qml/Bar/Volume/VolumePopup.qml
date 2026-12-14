// qml/Bar/Volume/VolumePopup.qml

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

// Volume slider card. Window, animation and placement come from BarPopup.
BarPopup {
    id: root

    required property string icon

    width: 240
    height: 48
    title: "astraeus-volume"

    // Stay open while the slider is being dragged, even if the pointer leaves.
    pinned: slider.pressed

    RowLayout {
        anchors.fill: parent
        spacing: Theme.widgetSpacing * 2

        IconImage {
            name: root.icon
            sourceSize: Qt.size(16, 16)
            color: Audio.muted ? Theme.colors.muted : Theme.colors.foreground
            Layout.preferredWidth: 20
            Layout.preferredHeight: 20

            MouseArea {
                anchors.fill: parent
                onClicked: Audio.toggleMute()
            }
        }

        HorizontalSlider {
            id: slider

            value: Audio.volume
            fillColor: Audio.muted ? Theme.colors.muted : Theme.colors.accent
            Layout.fillWidth: true

            onMoved: v => Audio.setVolume(v)
        }

        Text {
            text: Math.round(Audio.volume * 100) + "%"
            color: Audio.muted ? Theme.colors.muted : Theme.colors.foregroundAlt
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSize
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignRight
            Layout.preferredWidth: 40
        }
    }
}
