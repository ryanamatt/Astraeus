// qml/Bar/Workspaces/Workspaces.qml

pragma ComponentBehavior: Bound

import Astraeus
import QtQuick
import QtQuick.Layouts

// Numbered workpace indicator

BarWidget {
    id: root

    readonly property int activeId: Compositor.activeWorkspaces[monitorName] ?? -1

    spacing: Theme.workspaceSpacing

    Repeater {
        model: Compositor.workspaces.filter(ws => ws.monitor === root.monitorName)

        delegate: Rectangle {
            id: delegate

            required property var modelData

            readonly property bool active: modelData.id === root.activeId

            Layout.fillHeight: true
            implicitWidth: label.implicitWidth + Theme.widgetPadding * 2
            implicitHeight: label.implicitHeight

            radius: Theme.widgetRadius
            color: tap.pressed ? Theme.colors.pressed : hover.hovered ? Theme.colors.hover : "transparent"

            Text {
                id: label

                anchors.centerIn: parent
                text: delegate.modelData.name
                color: delegate.active ? Theme.colors.accent : Theme.colors.muted
                font.family: Config.fontFamily
                font.pixelSize: Theme.fontSize
                verticalAlignment: Text.AlignVCenter
                font.weight: delegate.active ? Font.Bold : Font.Normal
            }

            HoverHandler {
                id: hover

                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                id: tap

                onTapped: Compositor.switchToWorkspace(delegate.modelData.id)
            }
        }
    }
}
