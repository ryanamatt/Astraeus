// qml/Bar/Power/PowerPopup.qml

pragma ComponentBehavior: Bound

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

// Power menu card. Window, animation and placement come from BarPopup.
BarPopup {
    id: root

    readonly property int itemHeight: 32
    readonly property int itemSpacing: 2
    readonly property int verticalPadding: 6

    // Key of the entry waiting for a second click, or "" when nothing is armed.
    property string armedKey: ""
    // How long an armed entry waits before disarming itself.
    property int confirmTimeout: 3000

    readonly property var entries: [
        {
            key: "lock",
            label: "Lock",
            icon: "system-lock-screen",
            danger: false
        },
        {
            key: "sleep",
            label: "Sleep",
            icon: "system-suspend",
            danger: false
        },
        {
            key: "logout",
            label: "Logout",
            icon: "system-log-out",
            danger: false
        },
        {
            key: "reboot",
            label: "Reboot",
            icon: "system-reboot",
            danger: true
        },
        {
            key: "shutdown",
            label: "Shutdown",
            icon: "system-shutdown",
            danger: true
        }
    ]

    // First click arms an entry, a second click on the same entry confirms it.
    // Clicking a different entry moves the arming to that one instead.
    function activate(key: string): void {
        if (armedKey === key) {
            armedKey = "";
            perform(key);
        } else {
            armedKey = key;
            confirmTimer.restart();
        }
    }

    function perform(key: string): void {
        // Slide the menu away first, then fire the action.
        dismiss();
        switch (key) {
        case "lock":
            PowerActions.lock();
            break;
        case "sleep":
            PowerActions.suspend();
            break;
        case "logout":
            PowerActions.logout();
            break;
        case "reboot":
            PowerActions.reboot();
            break;
        case "shutdown":
            PowerActions.shutdown();
            break;
        }
    }

    width: 160
    height: entries.length * itemHeight + (entries.length - 1) * itemSpacing + verticalPadding * 2
    title: "astraeus-power"

    Timer {
        id: confirmTimer

        interval: root.confirmTimeout
        onTriggered: root.armedKey = ""
    }

    // Never leave an entry armed once the menu has slid away.
    Connections {
        function onOpenChanged() {
            if (!root.open)
                root.armedKey = "";
        }

        target: root
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: root.verticalPadding
        anchors.bottomMargin: root.verticalPadding
        spacing: root.itemSpacing

        Repeater {
            model: root.entries

            delegate: Rectangle {
                id: item

                required property var modelData

                readonly property bool armed: root.armedKey === modelData.key
                readonly property color tint: armed ? Theme.colors.warning : mouse.containsMouse && modelData.danger
                                                      ? Theme.colors.error : Theme.colors.foreground

                Layout.fillWidth: true
                Layout.preferredHeight: root.itemHeight
                radius: Theme.widgetRadius
                color: armed ? Theme.colors.accentMuted : mouse.pressed ? Theme.colors.pressed : mouse.containsMouse
                                                                          ? Theme.colors.hover : "transparent"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Theme.widgetPadding * 2
                    anchors.rightMargin: Theme.widgetPadding * 2
                    spacing: Theme.widgetSpacing * 2

                    IconImage {
                        name: item.modelData.icon
                        sourceSize: Qt.size(16, 16)
                        color: item.tint
                        Layout.preferredWidth: 20
                        Layout.preferredHeight: 20
                    }

                    Text {
                        text: item.armed ? "Confirm?" : item.modelData.label
                        color: item.tint
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSize
                        verticalAlignment: Text.AlignVCenter
                        Layout.fillWidth: true
                    }
                }

                MouseArea {
                    id: mouse

                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: root.activate(item.modelData.key)
                }
            }
        }
    }
}
