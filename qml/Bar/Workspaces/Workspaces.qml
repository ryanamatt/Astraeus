// qml/Bar/Workspaces/Workspaces.qml

pragma ComponentBehavior: Bound

import Astraeus
import QtQuick

// Numbered workpace indicator

BarWidget {
    id: root

    readonly property int activeId: Hyprland.activeWorkspaces[monitorName] ?? -1

    spacing: Theme.workspaceSpacing

    Repeater {
        model: Hyprland.workspaces.filter(ws => ws.monitor === root.monitorName)

        delegate: Text {
            required property var modelData

            readonly property bool active: modelData.id === root.activeId

            text: modelData.id
            color: active ? Theme.colors.accent : Theme.colors.muted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSize
            verticalAlignment: Text.AlignVCenter
            font.weight: active ? Font.Bold : Font.Normal
        }
    }
}
