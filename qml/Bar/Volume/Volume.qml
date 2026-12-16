// qml/Bar/Volume/Volume.qml

import Astraeus
import QtQuick

// Volume icon. Hover opens the popup, click toggles mute, scroll changes the volume.
BarWidget {
    id: root

    popup: VolumePopup {
        icon: root.icon
    }
    popupName: "volume"

    icon: {
        if (!Audio.available || Audio.muted || Audio.volume <= 0)
            return "audio-volume-muted";
        if (Audio.volume < 0.34)
            return "audio-volume-low";
        if (Audio.volume < 0.67)
            return "audio-volume-medium";
        return "audio-volume-high";
    }
    iconTint: Audio.muted ? Theme.colors.muted : Theme.colors.foreground

    interactive: true

    onClicked: Audio.toggleMute()
    onScrolled: wheel => Audio.setVolume(Audio.volume + (wheel.angleDelta.y > 0 ? 0.05 : -0.05))
}
