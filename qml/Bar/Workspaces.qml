// qml/Bar/Workspaces.qml

pragma ComponentBehavior: Bound

import Astraeus
import QtQuick

// Numbered workpace indicator

Row {
    id: root

    /// Hyprland monitor name, e.g. "DP-1". Matches QScreen.name.
    required property string monitorName
    readonly property int activeId: Hyprland.activeWorkspaces[monitorName] ?? -1

    spacing: Theme.workspaceSpacing

    Repeater {
        model: Hyprland.workspaces.filter(ws => ws.monitor === root.monitorName)

        delegate: Text {
            required property var modelData

            readonly property bool active: modelData.id === root.activeId

            text: modelData.id
            color: active ? Theme.accent : Theme.muted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSize
            font.weight: active ? Font.Bold : Font.Normal
        }
    }
}
