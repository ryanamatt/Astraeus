// qml/Components/BarPopup.qml

import Astraeus
import QtQuick

// Base for every bar popup. A layer-shell window that looks like it slides out
// of the bar. The window is fixed in size and flush with the bar. The card
// inside slides in and out, and the window clips it.
//
// Usage: set `width` and `height`, then declare your content as children.
// Children are placed in a content area that already accounts for the bar
// padding and the corner radius, so `anchors.fill: parent` just works.
//
// A BarWidget drives the popup through openFrom() and dismiss(). Nothing
// outside this file needs to know about layer-shell placement.
Window {
    id: root

    // Everything declared inside BarPopup ends up in the content area
    default property alias content: contentArea.data

    // Filled in by the BarWidget that wons this popup
    property string monitorName: ""

    // Set to true to hold the popup open with over, e..g while dragging a slider
    property bool pinned: false
    // True while the popup should be out, false to slide it back into the bar.
    property bool open: false
    // 0 is fully tucked into the bar, 1 is fully out
    property real progress: open ? 1 : 0

    readonly property bool atBottom: Config.barPosition === "bottom"
    readonly property bool hovered: hover.hovered || pinned
    readonly property int cornerRadius: 12

    // Window is configured lazily on first open, so monitorName is known by then.
    property bool configured: false

    // True while the popup was opened from the CLI and owns the keyboard
    property bool keyboardMode: false

    // Emitted for every key the popup does not handle itself. Escape always closes.
    signal keyPressed(var event)

    // Configure and position the window, ready to be shown.
    function prepare(anchor: Item): void {
        if (!configured) {
            LayerShell.configurePopup(root, monitorName);
            configured = true;
        }
        if (!visible) {
            // The bar spans the whole screen width, so window coords == screen coords
            const p = anchor.mapToItem(null, 0, 0);
            const centered = Math.round(p.x + anchor.width / 2 - width / 2);
            // Wide popups under a widget at the right edge would run off screen, so clamp them.
            const screenWidth = anchor.Window.window ? anchor.Window.window.width : Infinity;
            const left = Math.max(0, Math.min(centered, screenWidth - width - Theme.barPadding));
            LayerShell.placePopup(root, Config.barPosition, left, Theme.barHeight);
        }
    }

    // Slide the popup out, centered under `anchor`. Hover mode, no keyboard.
    function openFrom(anchor: Item): void {
        prepare(anchor);
        open = true;
    }

    // Same, but the popup takes the keyboard until it is dismissed.
    function openWithKeyboard(anchor: Item): void {
        prepare(anchor);
        keyboardMode = true;
        open = true;
    }

    function dismiss(): void {
        open = false;
        keyboardMode = false;
    }

    visible: false
    color: "transparent"
    width: 240
    height: 48
    title: "astraeus-popup"

    onOpenChanged: {
        if (open)
            visible = true;
    }

    onKeyboardModeChanged: {
        if (configured)
            LayerShell.setKeyboardExclusive(root, keyboardMode);
    }

    // Lost the keyboard (for example a compositor keybind moved focus): do not linger.
    onActiveChanged: {
        if (!active && keyboardMode)
            dismiss();
    }

    // Hide the window only once the slide-back has finished.
    onProgressChanged: {
        if (progress === 0 && !open)
            visible = false;
    }

    Behavior on progress {
        NumberAnimation {
            duration: root.open ? 220 : 160
            easing.type: root.open ? Easing.OutCubic : Easing.InCubic
        }
    }

    Item {
        anchors.fill: parent
        focus: true

        Keys.onPressed: event => {
            if (event.key === Qt.Key_Escape) {
                root.dismiss();
                event.accepted = true;
            } else {
                root.keyPressed(event);
            }
        }
    }

    Item {
        anchors.fill: parent
        clip: true

        HoverHandler {
            id: hover
        }

        // Taller than the window by one corner radius. The rounded corners on the
        // bar side end up outside the window and are clipped, so they look square.
        Rectangle {
            width: parent.width
            height: parent.height + root.cornerRadius
            y: root.atBottom ? (1 - root.progress) * root.height : -root.cornerRadius - (1 - root.progress)
                               * root.height
            radius: root.cornerRadius
            color: Theme.colors.background
            border.width: 1
            border.color: Theme.colors.border

            Item {
                id: contentArea

                anchors.fill: parent
                anchors.topMargin: root.atBottom ? 0 : root.cornerRadius
                anchors.bottomMargin: root.atBottom ? root.cornerRadius : 0
                anchors.leftMargin: Theme.barPadding
                anchors.rightMargin: Theme.barPadding
            }
        }
    }
}
