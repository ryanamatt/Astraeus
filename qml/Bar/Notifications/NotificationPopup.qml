// qml/Bar/Notifications/NotificationPopup.qml

pragma ComponentBehavior: Bound

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

// The notification list with a Do Not Disturb switch and a Clear all button.
// Window, animation and placement come from BarPopup.
BarPopup {
    id: root

    // Current time in ms, refresh while the popup is visible so "5m" labels stay right.
    property real now: Date.now()

    function scrollBy(dy: real): void {
        const max = Math.max(0, list.contentHeight - list.height);
        list.contentY = Math.max(0, Math.min(max, list.contentY + dy));
    }

    width: 380
    height: 460
    title: "astraeus-notifications"

    Timer {
        interval: 30000
        repeat: true
        running: root.visible
        triggeredOnStart: true
        onTriggered: root.now = Date.now()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: Theme.widgetSpacing
        anchors.bottomMargin: Theme.barPadding
        spacing: Theme.widgetSpacing * 2

        RowLayout {
            Layout.fillWidth: true

            Text {
                text: "Notifications"
                color: Theme.colors.foreground
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSize
                font.weight: Font.Bold
                verticalAlignment: Text.AlignVCenter
                Layout.fillWidth: true
            }

            Rectangle {
                id: clearButton

                readonly property bool hasItems: Notifications.count > 0

                implicitWidth: clearLabel.implicitWidth + Theme.widgetPadding * 4
                implicitHeight: clearLabel.implicitHeight + Theme.widgetPadding * 2
                radius: Theme.widgetRadius
                color: clearMouse.pressed ? Theme.colors.pressed : (clearMouse.containsMouse && hasItems
                                                                    ? Theme.colors.hover : Theme.colors.surface)
                border.width: 1
                border.color: Theme.colors.border

                Text {
                    id: clearLabel

                    anchors.centerIn: parent
                    text: "Clear all"
                    color: clearButton.hasItems ? Theme.colors.foreground : Theme.colors.disabled
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSize * 0.85
                }

                MouseArea {
                    id: clearMouse

                    anchors.fill: parent
                    enabled: clearButton.hasItems
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: Notifications.clearAll()
                }
            }
        }

        // The whole row is the switch
        Item {
            Layout.fillWidth: true
            implicitHeight: dndRow.implicitHeight

            RowLayout {
                id: dndRow

                anchors.fill: parent
                spacing: Theme.widgetSpacing * 2

                IconImage {
                    name: Notifications.doNotDisturb ? "notifications-disabled" : "notifications"
                    sourceSize: Qt.size(16, 16)
                    color: Notifications.doNotDisturb ? Theme.colors.accent : Theme.colors.foregroundAlt
                    Layout.preferredWidth: 20
                    Layout.preferredHeight: 20
                }

                Text {
                    text: "Do not disturb"
                    color: Theme.colors.foregroundAlt
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSize
                    verticalAlignment: Text.AlignVCenter
                    Layout.fillWidth: true
                }

                Rectangle {
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 20
                    radius: height / 2
                    color: Notifications.doNotDisturb ? Theme.colors.accent : Theme.colors.overlay

                    Rectangle {
                        width: 14
                        height: 14
                        radius: 7
                        y: 3
                        x: Notifications.doNotDisturb ? parent.width - width - 3 : 3
                        color: Notifications.doNotDisturb ? Theme.colors.onTopAccent : Theme.colors.foregroundAlt

                        Behavior on x {
                            NumberAnimation {
                                duration: 120
                                easing.type: Easing.OutCubic
                            }
                        }
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: Notifications.toggleDoNotDisturb()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Theme.colors.border
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: list

                anchors.fill: parent
                clip: true
                spacing: Theme.widgetSpacing
                boundsBehavior: Flickable.StopAtBounds
                model: Notifications.notifications

                delegate: NotificationCard {
                    required property var modelData

                    entry: modelData
                    now: root.now
                    width: ListView.view.width
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                spacing: Theme.widgetSpacing * 2
                visible: Notifications.count === 0

                IconImage {
                    name: Notifications.available ? "notifications" : "dialog-warning"
                    sourceSize: Qt.size(32, 32)
                    color: Theme.colors.disabled
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 32
                    Layout.preferredHeight: 32
                }

                Text {
                    text: Notifications.available ? "No notifications" : "Another notification daemon is running"
                    color: Theme.colors.muted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSize
                    horizontalAlignment: Text.AlignHCenter
                    Layout.alignment: Qt.AlignHCenter
                }
            }
        }
    }

    // Keyboard control while opened from the CLI (astra toggle notifications).
    // d toggles Do Not Disturb, c clears all, j/k or Down/Up scroll, q or Escape closes.
    onKeyPressed: event => {
        let handled = true;

        switch (event.key) {
        case Qt.Key_D:
            Notifications.toggleDoNotDisturb();
            break;
        case Qt.Key_C:
            Notifications.clearAll();
            break;
        case Qt.Key_J:
        case Qt.Key_Down:
            root.scrollBy(+80);
            break;
        case Qt.Key_K:
        case Qt.Key_Up:
            root.scrollBy(-80);
            break;
        case Qt.Key_Q:
            root.dismiss();
            break;
        default:
            handled = false;
        }
        event.accepted = handled;
    }
}
