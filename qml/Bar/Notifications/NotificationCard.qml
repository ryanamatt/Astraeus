// qml/Bar/Notifications/NotificationCard.qml

pragma ComponentBehavior: Bound

import Astraeus
import QtQuick
import QtQuick.Controls.impl

// One notification. Used by the toast stack (toast: true) and by the popup list.
// The parent decides the width, the height follows the content.
Rectangle {
    id: root

    // One element of Notifications.notifications
    required property var entry
    property bool toast: false
    // Current time in ms. The popup passes its own ticking value so all cards update together.
    property real now: Date.now()

    readonly property int pad: Theme.widgetPadding * 2
    readonly property bool critical: entry.urgency === 2
    readonly property bool iconIsFile: entry.icon.startsWith("/") || entry.icon.startsWith("file://")

    function ago(): string {
        const s = Math.max(0, Math.floor((now - entry.timestamp) / 1000));
        if (s < 60)
            return "now";
        if (s < 3600)
            return Math.floor(s / 60) + "m";
        if (s < 86400)
            return Math.floor(s / 3600) + "h";
        return Math.floor(s / 86400) + "d";
    }

    implicitHeight: Math.max(textColumn.height, iconItem.height) + pad * 2
    radius: Theme.widgetRadius
    color: hover.hovered ? Theme.colors.hover : Theme.colors.surface
    border.width: 1
    border.color: critical ? Theme.colors.error : Theme.colors.border

    HoverHandler {
        id: hover

        // Keep a toast on screen while the pointer is on it
        onHoveredChanged: {
            if (root.toast)
                Notifications.holdToast(root.entry.id, hovered);
        }
    }

    // Click on the body: run the sender's default action, or just hide the toast.
    // Declared first so the close button and action chips sit on top of it.
    MouseArea {
        anchors.fill: parent
        cursorShape: root.entry.hasDefault ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: {
            if (root.entry.hasDefault)
                Notifications.invokeAction(root.entry.id, "default");
            else if (root.toast)
                Notifications.hideToast(root.entry.id);
        }
    }

    IconImage {
        id: iconItem

        x: root.pad
        y: root.pad
        width: 28
        height: 28
        sourceSize: Qt.size(28, 28)
        // Themed icon name, or a file path sent by the app. Colors are left alone.
        name: root.iconIsFile ? "" : (root.entry.icon !== "" ? root.entry.icon : "preferences-desktop-notification")
        source: root.iconIsFile ? (root.entry.icon.startsWith("/") ? "file://" + root.entry.icon : root.entry.icon) : ""
    }

    Column {
        id: textColumn

        x: root.pad + iconItem.width + Theme.widgetSpacing * 2
        y: root.pad
        width: root.width - x - closeButton.width - root.pad - Theme.widgetSpacing
        spacing: 2

        Text {
            width: parent.width
            text: root.entry.appName + (root.toast ? "" : "  ·  " + root.ago())
            color: Theme.colors.muted
            font.family: Config.fontFamily
            font.pixelSize: Theme.fontSize * 0.8
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            visible: text !== ""
            text: root.entry.summary
            textFormat: Text.PlainText
            color: Theme.colors.foreground
            font.family: Config.fontFamily
            font.pixelSize: Theme.fontSize
            font.weight: Font.Bold
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            visible: text !== ""
            text: root.entry.body
            // Sanitized in C++ down to <b>, <i>, <u> and <br>
            textFormat: Text.StyledText
            color: Theme.colors.foregroundAlt
            font.family: Config.fontFamily
            font.pixelSize: Theme.fontSize * 0.85
            wrapMode: Text.Wrap
            maximumLineCount: root.toast ? 3 : 4
            elide: Text.ElideRight
        }

        Flow {
            width: parent.width
            visible: root.entry.actions.length > 0
            spacing: Theme.widgetSpacing
            topPadding: Theme.widgetSpacing

            Repeater {
                model: root.entry.actions

                Rectangle {
                    id: chip

                    required property var modelData

                    implicitWidth: chipLabel.implicitWidth + Theme.widgetPadding * 3
                    implicitHeight: chipLabel.implicitHeight + Theme.widgetPadding
                    radius: Theme.widgetRadius
                    color: chipMouse.pressed ? Theme.colors.pressed : (chipMouse.containsMouse ? Theme.colors.overlay :
                                                                                                 Theme.colors.surfaceAlt)

                    Text {
                        id: chipLabel

                        anchors.centerIn: parent
                        text: chip.modelData.label
                        textFormat: Text.PlainText
                        color: Theme.colors.foreground
                        font.family: Config.fontFamily
                        font.pixelSize: Theme.fontSize * 0.85
                    }

                    MouseArea {
                        id: chipMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Notifications.invokeAction(root.entry.id, chip.modelData.key)
                    }
                }
            }
        }
    }

    // Clears the notification for good (toast and list)
    IconImage {
        id: closeButton

        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: root.pad
        anchors.rightMargin: root.pad
        width: 16
        height: 16
        sourceSize: Qt.size(14, 14)
        name: "window-close"
        color: closeMouse.containsMouse ? Theme.colors.error : Theme.colors.muted

        MouseArea {
            id: closeMouse

            anchors.fill: parent
            anchors.margins: -4
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: Notifications.dismiss(root.entry.id)
        }
    }
}
