// qml/Bar/Volume/Volume.qml

import Astraeus
import QtQuick
import QtQuick.Controls.impl

// Volume icon. Hover opens the popup, click toggles mute, scroll changes the volume.
BarWidget {
    id: root

    /// Hyprland monitor name, e.g. "DP-1". Matches QScreen.name.
    required property string monitorName

    readonly property string icon: {
        if (!Audio.available || Audio.muted || Audio.volume <= 0)
            return "audio-volume-muted";
        if (Audio.volume < 0.34)
            return "audio-volume-low";
        if (Audio.volume < 0.67)
            return "audio-volume-medium";
        return "audio-volume-high";
    }
    readonly property bool keepOpen: hovered || popup.hovered

    // A property instead of a child, so the Window is not parented to the bar window.
    readonly property VolumePopup popup: VolumePopup {
        monitorName: root.monitorName
        icon: root.icon
    }

    function openPopup() {
        if (!popup.visible) {
            // The bar spans the whole screen width, so window coordinates are screen coordinates.
            const p = root.mapToItem(null, 0, 0);
            const left = Math.max(0, Math.round(p.x + root.width / 2 - popup.width / 2));
            LayerShell.placePopup(popup, Config.barPosition, left, Theme.barHeight);
        }
        popup.open = true;
    }

    interactive: true

    onKeepOpenChanged: {
        if (keepOpen) {
            closeTimer.stop();
            openPopup();
        } else {
            closeTimer.restart();
        }
    }
    onClicked: Audio.toggleMute()
    onScrolled: wheel => Audio.setVolume(Audio.volume + (wheel.angleDelta.y > 0 ? 0.05 : -0.05))

    IconImage {
        name: root.icon
        sourceSize: Qt.size(16, 16)
        color: Audio.muted ? Theme.colors.muted : Theme.colors.foreground
    }

    // Short grace period so a brief pointer wobble does not close the popup.
    Timer {
        id: closeTimer

        interval: 250
        onTriggered: root.popup.open = false
    }
}

