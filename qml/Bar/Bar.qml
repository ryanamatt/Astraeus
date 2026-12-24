// qml/Bar/Bar.qml

import Astraeus
import QtQuick
import QtQuick.Layouts

Window {
    id: root

    required property var modelData

    // Hidden until the layer-shell role is assigned, because the role
    // cannot be changed once the window has been shown.
    visible: false
    color: Theme.colors.background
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
            color: Theme.colors.accent
            font.family: Config.fontFamily
            font.pixelSize: Theme.fontSize
            verticalAlignment: Text.AlignVCenter
            font.weight: Font.Bold
        }

        Workspaces {
            monitorName: root.modelData.name
            Layout.leftMargin: Theme.barPadding
        }

        Item {
            Layout.fillWidth: true
        }
    }

    PowerWidget {
        id: powerWidget
        anchors.right: clock.left
        anchors.leftMargin: Theme.barPadding
        anchors.verticalCenter: parent.verticalCenter
        monitorName: root.modelData.name
    }

    Clock {
        id: clock
        anchors.centerIn: parent
    }

    Volume {
        id: volumeWidget
        anchors.left: clock.right
        anchors.leftMargin: Theme.barPadding
        anchors.verticalCenter: parent.verticalCenter
        monitorName: root.modelData.name
    }

    BrightnessWidget {
        id: brightnessWidget
        anchors.left: volumeWidget.right
        anchors.leftMargin: Theme.barPadding
        anchors.verticalCenter: parent.verticalCenter
        monitorName: root.modelData.name
    }

    NetworkWidget {
        id: networkWidget
        anchors.left: brightnessWidget.right
        anchors.leftMargin: Theme.barPadding
        anchors.verticalCenter: parent.verticalCenter
        monitorName: root.modelData.name
    }

    BatteryWidget {
        id: batteryWidget
        anchors.left: networkWidget.right
        anchors.leftMargin: Theme.barPadding
        anchors.verticalCenter: parent.verticalCenter
        monitorName: root.modelData.name
    }

    NotificationWidget {
        id: notificationWidget
        anchors.right: parent.right
        anchors.rightMargin: Theme.barPadding
        anchors.verticalCenter: parent.verticalCenter
        monitorName: root.modelData.name
    }

    NotificationToasts {
        monitorName: root.modelData.name
    }
}
