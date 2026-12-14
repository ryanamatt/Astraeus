// qml/Bar/Volume/VolumePopup.qml

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

// Layer-shell window that looks like it slides out of the bar.
// The window is fixed in size and flush with the bar. The card inside slides
// in and out, and the window clips it. Showing is driven by `open`.
Window {
    id: root

    required property string monitorName
    required property string icon

    // True while the popup should be out, false to slide it back into the bar.
    property bool open: false
    // 0 is fully tucked into the bar, 1 is fully out.
    property real progress: open ? 1 : 0

    readonly property bool atBottom: Config.barPosition === "bottom"
    readonly property bool hovered: hover.hovered || slider.pressed
    readonly property int cornerRadius: 12

    visible: false
    color: "transparent"
    width: 240
    height: 48
    title: "astraeus-volume"

    Component.onCompleted: LayerShell.configurePopup(root, monitorName)

    onOpenChanged: {
        if (open)
            visible = true;
    }

    // Hide the window only once the slide-back has finished.
    onProgressChanged: {
        if (progress === 0 && !open)
            visible = false;
    }

    Behavior on progress {
        NumberAnimation {
            duration: root.open ? 220 : 160
            easing.type: root.open ? Easing.OutCubic : Easing.InCubic
        }
    }

    Item {
        anchors.fill: parent
        clip: true

        HoverHandler {
            id: hover
        }

        // Taller than the window by one corner radius. The rounded corners on the
        // bar side end up outside the window and are clipped, so they look square.
        Rectangle {
            width: parent.width
            height: parent.height + root.cornerRadius
            y: root.atBottom ? (1 - root.progress) * root.height : -root.cornerRadius - (1 - root.progress)
                               * root.height
            radius: root.cornerRadius
            color: Theme.colors.background
            border.width: 1
            border.color: Theme.colors.border

            RowLayout {
                anchors.fill: parent
                anchors.topMargin: root.atBottom ? 0 : root.cornerRadius
                anchors.bottomMargin: root.atBottom ? root.cornerRadius : 0
                anchors.leftMargin: Theme.barPadding
                anchors.rightMargin: Theme.barPadding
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

                BarSlider {
                    id: slider

                    value: Audio.volume
                    fillColor: Audio.muted ? Theme.colors.muted : Theme.colors.accent
                    Layout.fillWidth: true

                    onMoved: v => Audio.setVolume(v)
                }

                BarText {
                    text: Math.round(Audio.volume * 100) + "%"
                    color: Audio.muted ? Theme.colors.muted : Theme.colors.foregroundAlt
                    horizontalAlignment: Text.AlignRight
                    Layout.preferredWidth: 40
                }
            }
        }
    }
}
