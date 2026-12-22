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

    property int currentIndex: 0   // keyboard/hover selection, -1 = none

    readonly property var entries: [
        {
            key: "lock",
            label: "Lock",
            icon: "system-lock-screen",
            danger: false,
            shortcut: Qt.Key_L
        },
        {
            key: "sleep",
            label: "Sleep",
            icon: "system-suspend",
            danger: false,
            shortcut: Qt.Key_S
        },
        {
            key: "logout",
            label: "Logout",
            icon: "system-log-out",
            danger: false,
            shortcut: Qt.Key_O
        },
        {
            key: "reboot",
            label: "Reboot",
            icon: "system-reboot",
            danger: true,
            shortcut: Qt.Key_R
        },
        {
            key: "shutdown",
            label: "Shutdown",
            icon: "system-shutdown",
            danger: true,
            shortcut: Qt.Key_P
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

    function move(delta: int): void {
        const n = entries.length;
        if (currentIndex < 0)
            currentIndex = delta > 0 ? 0 : n - 1;
        else
            currentIndex = (currentIndex + delta + n) % n;

        // Moving away from an armed entry disarms it.
        armedKey = "";
        confirmTimer.stop();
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
            if (!root.open) {
                root.armedKey = "";
                root.currentIndex = -1;
            }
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
                required property int index

                readonly property bool armed: root.armedKey === modelData.key
                readonly property bool selected: root.currentIndex === index
                readonly property color tint: armed ? Theme.colors.warning : selected && modelData.danger
                                                      ? Theme.colors.error : Theme.colors.foreground

                Layout.fillWidth: true
                Layout.preferredHeight: root.itemHeight
                radius: Theme.widgetRadius
                color: armed ? Theme.colors.accentMuted : mouse.pressed ? Theme.colors.pressed : selected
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
                        font.family: Config.fontFamily
                        font.pixelSize: Theme.fontSize
                        verticalAlignment: Text.AlignVCenter
                        Layout.fillWidth: true
                    }

                    Text {
                        visible: !item.armed
                        text: String.fromCharCode(item.modelData.shortcut)   // Qt.Key_L etc. match ASCII
                        color: Theme.colors.foregroundAlt
                        font.family: Config.fontFamily
                        font.pixelSize: Theme.fontSize * 0.75
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                MouseArea {
                    id: mouse

                    anchors.fill: parent
                    hoverEnabled: true
                    onEntered: root.currentIndex = item.index
                    onClicked: root.activate(item.modelData.key)
                }
            }
        }
    }

    onKeyPressed: event => {
        // Leave Ctrl/Alt/Meta combos to the rest of the system.
        if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) {
            event.accepted = false;
            return;
        }
        event.accepted = true;

        switch (event.key) {
        case Qt.Key_Down:
        case Qt.Key_J:
        case Qt.Key_Tab:
            root.move(+1);
            break;
        case Qt.Key_Up:
        case Qt.Key_K:
        case Qt.Key_Backtab:
            root.move(-1);
            break;
        case Qt.Key_Home:
            root.currentIndex = 0;
            root.armedKey = "";
            break;
        case Qt.Key_End:
            root.currentIndex = root.entries.length - 1;
            root.armedKey = "";
            break;
        case Qt.Key_Return:
        case Qt.Key_Enter:
        case Qt.Key_Space:
            if (root.currentIndex >= 0)
                root.activate(root.entries[root.currentIndex].key);
            break;
        default:
        {
            // Mnemonic letters: select the entry and arm it (second press confirms).
            const i = root.entries.findIndex(e => e.shortcut === event.key);
            if (i >= 0) {
                root.currentIndex = i;
                root.activate(root.entries[i].key);
            } else {
                event.accepted = false;   // let Escape etc. reach BarPopup
            }
        }
        }
    }
}
