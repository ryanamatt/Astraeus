// qml/Bar/Notifications/NotificationToasts.qml

pragma ComponentBehavior: Bound

import Astraeus
import QtQuick

// Toast stack for new notifications: a transparent layer-shell window that sits under the bar's
// right end. There is one per screen, and only the one on the focused monitor is shown. The window
// is exactly as tall as the toasts, so it never blocks clicks on whatever is behind it.
Window {
    id: root

    required property string monitorName

    // Compositor.focusedMonitor is empty until known (and with no compositor backend). Show then.
    readonly property bool onFocusedMonitor: Compositor.focusedMonitor === "" || Compositor.focusedMonitor
                                             === monitorName
    // The layer-shell role has to be set before the first show.
    property bool configured: false

    function place(): void {
        LayerShell.placeToasts(root, Config.barPosition, Theme.barHeight + Theme.popupGap * 2, Theme.barPadding);
    }

    visible: configured && onFocusedMonitor && Notifications.toasts.length > 0
    color: "transparent"
    width: 360
    height: Math.max(1, stack.height)
    title: "astraeus-toasts"

    Component.onCompleted: {
        LayerShell.configureToasts(root, monitorName);
        place();
        configured = true;
    }

    Connections {
        function onBarPositionChanged() {
            root.place();
        }

        target: Config
    }

    Column {
        id: stack

        width: parent.width
        spacing: Theme.widgetSpacing * 2

        Repeater {
            model: Notifications.toasts

            NotificationCard {
                required property var modelData

                entry: modelData
                toast: true
                width: stack.width

                NumberAnimation on opacity {
                    from: 0
                    to: 1
                    duration: 160
                }
            }
        }
    }
}
