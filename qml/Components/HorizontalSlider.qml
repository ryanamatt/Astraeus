// qml/Components/HorizontalSlider.qml

import Astraeus
import QtQuick

// Minimal horizontal slider. `value` is 0..1. Emits `moved` when the user drags or scrolls.
Item {
    id: root

    property real value: 0
    property int steps: 0   // 0 = continuous, N = N discrete intervals (N + 1 positions)
    property color fillColor: Theme.colors.accent
    readonly property int handleSize: 14
    readonly property bool pressed: mouse.pressed

    signal moved(real value)

    function clamp(v) {
        return Math.max(0, Math.min(1, v));
    }

    function snap(v) {
        const c = clamp(v);
        return steps > 0 ? Math.round(c * steps) / steps : c;
    }

    implicitWidth: 120
    implicitHeight: 20

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.right: parent.right
        height: 4
        radius: 2
        color: Theme.colors.overlay

        Rectangle {
            width: handle.x + root.handleSize / 2
            height: parent.height
            radius: parent.radius
            color: root.fillColor
        }
    }

    Rectangle {
        id: handle

        anchors.verticalCenter: parent.verticalCenter
        width: root.handleSize
        height: root.handleSize
        radius: width / 2
        x: root.clamp(root.value) * (root.width - width)
        color: Theme.colors.foreground
    }

    MouseArea {
        id: mouse

        function update(x) {
            const v = root.snap((x - root.handleSize / 2) / (root.width - root.handleSize));
            // In stepped mode, don't re-emit while the drag stays on the same step.
            if (root.steps > 0 && v === root.snap(root.value))
                return;
            root.moved(v);
        }

        anchors.fill: parent

        onPositionChanged: mouse => {
            if (pressed)
                update(mouse.x);
        }
        onPressed: mouse => update(mouse.x)
        onWheel: wheel => {
            const delta = root.steps > 0 ? 1 / root.steps : 0.05;
            root.moved(root.snap(root.value + (wheel.angleDelta.y > 0 ? delta : -delta)));
        }
    }
}
