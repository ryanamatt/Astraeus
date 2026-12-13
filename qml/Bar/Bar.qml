// qml/Bar.qml

import Astraeus
import QtQuick
import QtQuick.Layouts

Window {
    id: root

    required property var modelData

    // Hidden until the layer-shell role is assigned, because the role
    // cannot be changed once the window has been shown.
    visible: false
    color: Theme.background
    width: modelData.width
    height: Theme.barHeight
    title: "astraeus-bar"

    Component.onCompleted: {
        LayerShell.configureBar(root, modelData.name, Theme.barHeight, Config.barPosition);
        root.visible = true;
    }

    Connections {
        function onBarPositionChanged() {
            LayerShell.setBarPosition(root, Config.barPosition);
        }

        target: Config
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.barPadding
        anchors.rightMargin: Theme.barPadding

        Text {
            text: "Astraeus"
            color: Theme.accent
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSize
            font.weight: Font.Bold
        }

        Workspaces {
            monitorName: root.modelData.name
            Layout.leftMargin: Theme.barPadding
        }

        ActiveWindow {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.barPadding
        }

        Item {
            Layout.fillWidth: true
        }
    }

    Clock {
        anchors.centerIn: parent
    }
}
