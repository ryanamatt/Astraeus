// qml/Components/BarWidget.qml

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

// Base container for every bar widget. Children are laid out in a row with
// consistent padding and spacing.
//
// Optional features, each off by default:
//   interactive: true   hover highlight plus the clicked / scrolled signals
//   popup: MyPopup {}   a BarPopup that slides out while the widget (or the
//                       popup itself) is hovered
//
// A widget with no icon and no popup is just a padded row, so text-only
// widgets like a clock need nothing extra.
Rectangle {
    id: root

    // Everything declared inside a BarWidget ends up in the row below
    default property alias content: row.data

    property string icon: ""
    property color iconTint: Theme.colors.foreground
    property int iconSize: Theme.barHeight / 2

    property int horizontalPadding: Theme.widgetPadding
    property int verticalPadding: 0
    property int spacing: Theme.widgetSpacing
    property bool interactive: false

    // Hyprland monitor name, e.g. "DP-1". Matches QScreen.name.
    // Only needed by widgets that have a popup.
    property string monitorName: ""

    // Optional popup. Declare it inline: popup: MyPopup { ... }
    property BarPopup popup: null
    // Name the CLI uses to address this widget's popup: `astra toggle <popupName>`
    property string popupName: ""
    // Grace period so a brief pointer wobble does not close the popup.
    property int popupCloseDelay: 250

    readonly property bool hasPopup: popup !== null
    readonly property bool hovered: hover.hovered
    readonly property bool popupWanted: hasPopup && (hovered || (popup?.hovered ?? false))

    signal clicked(int button)
    signal scrolled(var wheel)

    implicitWidth: row.implicitWidth + horizontalPadding * 2
    implicitHeight: row.implicitHeight + verticalPadding * 2
    radius: Theme.widgetRadius
    color: (interactive || hasPopup) && hovered ? Theme.colors.hover : "transparent"

    onPopupWantedChanged: {
        if (!hasPopup)
            return;
        if (popupWanted) {
            closeTimer.stop();
            popup.openFrom(root);
        } else
            closeTimer.restart();
    }

    Component.onCompleted: {
        if (hasPopup && popupName !== "")
            Ipc.registerTarget(popupName);
    }

    Connections {
        function onPopupRequested(action, target, monitor) {
            if (target !== root.popupName || monitor !== root.monitorName)
                return;
            closeTimer.stop();
            const wantOpen = action === "open" || (action === "toggle" && !root.popup.open);
            if (wantOpen)
                root.popup.openWithKeyboard(root);
            else
                root.popup.dismiss();
        }

        target: Ipc
        enabled: root.hasPopup && root.popupName !== ""
    }

    // Hand the monitor name down so each widget only declares it once
    Binding {
        target: root.popup
        property: "monitorName"
        value: root.monitorName
        when: root.hasPopup
    }

    Timer {
        id: closeTimer

        interval: root.popupCloseDelay
        onTriggered: {
            if (root.hasPopup)
                root.popup.dismiss();
        }
    }

    RowLayout {
        id: row

        anchors.fill: parent
        anchors.leftMargin: root.horizontalPadding
        anchors.rightMargin: root.horizontalPadding
        anchors.topMargin: root.verticalPadding
        anchors.bottomMargin: root.verticalPadding
        spacing: root.spacing

        IconImage {
            visible: root.icon !== ""
            name: root.icon
            sourceSize: Qt.size(root.iconSize, root.iconSize)
            color: root.iconTint
        }
    }

    HoverHandler {
        id: hover

        enabled: root.interactive || root.hasPopup
    }

    TapHandler {
        enabled: root.interactive
        acceptedButtons: Qt.LeftButton || Qt.RightButton || Qt.MiddleButton

        onTapped: (eventPoint, button) => root.clicked(button)
    }

    WheelHandler {
        enabled: root.interactive

        onWheel: event => root.scrolled(event)
    }
}
