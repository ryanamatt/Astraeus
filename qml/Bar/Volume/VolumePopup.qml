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
            font.family: Config.fontFamily
            font.pixelSize: Theme.fontSize
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignRight
            Layout.preferredWidth: 40
        }
    }

    // Keyboard control while opened from the CLI.
    // Up/Right/k/l raise, Down/Left/j/h lower, Shift for 1% steps,
    // 0-9 jump to 0-90%, m mutes, q or Escape closes.
    onKeyPressed: event => {
        const step = (event.modifiers & Qt.ShiftModifier) ? 0.01 : 0.05;
        const clamp = v => Math.max(0, Math.min(1, v));
        let handled = true;

        switch (event.key) {
        case Qt.Key_Up:
        case Qt.Key_Right:
        case Qt.Key_K:
        case Qt.Key_L:
            Audio.setVolume(clamp(Audio.volume + step));
            break;
        case Qt.Key_Down:
        case Qt.Key_Left:
        case Qt.Key_J:
        case Qt.Key_H:
            Audio.setVolume(clamp(Audio.volume - step));
            break;
        case Qt.Key_M:
            Audio.toggleMute();
            break;
        case Qt.Key_Q:
            root.dismiss();
            break;
        default:
            if (event.key >= Qt.Key_0 && event.key <= Qt.Key_9)
                Audio.setVolume((event.key - Qt.Key_0) / 10);
            else
                handled = false;
        }
        event.accepted = handled;
    }
}
