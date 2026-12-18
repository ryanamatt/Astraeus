// qml/Bar/Brightness/BrightnessPopup.qml

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

BarPopup {
    id: root

    required property string icon

    // Which row the adjust keys control. Only matters when both rows exist.
    property bool preferKeyboard: false

    readonly property bool keyboardActive: Brightness.hasKeyboardBacklight && (!Brightness.hasBacklight
                                                                               || preferKeyboard)

    function clamp01(v) {
        return Math.max(0, Math.min(1, v));
    }

    function nudge(direction, amount) {
        if (keyboardActive) {
            // Keyboard backlight has discrete levels (0..2), so move one level at a time.
            const level = Math.max(0, Math.min(2, Brightness.keyboardBacklightValue + direction));
            Brightness.updateKeyboardBacklightValue(level / 2);
        } else if (Brightness.hasBacklight) {
            Brightness.setBrightness(clamp01(Brightness.brightnessValue + direction * amount));
        }
    }

    function setFraction(f) {
        if (keyboardActive)
            Brightness.updateKeyboardBacklightValue(Math.round(clamp01(f) * 2) / 2);
        else if (Brightness.hasBacklight)
            Brightness.setBrightness(clamp01(f));
    }

    function toggleTarget() {
        if (Brightness.hasBacklight && Brightness.hasKeyboardBacklight)
            target = target === 0 ? 1 : 0;
    }

    width: 240
    height: 96
    title: "astraeus-brightness"

    // Stay open while the slider is being dragged, even if the pointer leaves.
    pinned: brightnessSlider.pressed || keyboardBacklightslider.pressed

    ColumnLayout {
        anchors.fill: parent

        RowLayout {
            id: brightnessSliderLayout

            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.widgetSpacing * 2
            visible: Brightness.hasBacklight
            opacity: (Brightness.hasKeyboardBacklight && root.keyboardActive) ? 0.5 : 1

            IconImage {
                name: root.icon
                sourceSize: Qt.size(16, 16)
                color: Theme.colors.foreground
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
            }

            HorizontalSlider {
                id: brightnessSlider

                value: Brightness.brightnessValue
                fillColor: Theme.colors.accent
                Layout.fillWidth: true

                onMoved: v => Brightness.setBrightness(v)
            }

            Text {
                text: Math.round(Brightness.brightnessValue * 100) + "%"
                color: Theme.colors.foregroundAlt
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSize
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignRight
                Layout.preferredWidth: 40
            }
        }

        RowLayout {
            id: keyboardBacklightSliderLayout

            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.widgetSpacing * 2
            visible: Brightness.hasKeyboardBacklight
            opacity: (Brightness.hasBacklight && !root.keyboardActive) ? 0.5 : 1

            IconImage {
                name: "input-keyboard-brightness"
                sourceSize: Qt.size(16, 16)
                color: Theme.colors.foreground
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
            }

            HorizontalSlider {
                id: keyboardBacklightslider

                value: Brightness.keyboardBacklightValue / 2
                steps: 2
                fillColor: Theme.colors.accent
                Layout.fillWidth: true

                onMoved: v => Brightness.updateKeyboardBacklightValue(v)
            }

            Text {
                text: Brightness.keyboardBacklightValue
                color: Theme.colors.foregroundAlt
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSize
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignRight
                Layout.preferredWidth: 40
            }
        }
    }

    RowLayout {
        id: noBacklightLayout

        anchors.fill: parent
        spacing: Theme.widgetSpacing * 2
        visible: !Brightness.hasBacklight && !Brightness.hasKeyboardBacklight

        Text {
            text: "No Backlight Detected on Monitor"
            color: Theme.colors.foregroundAlt
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSize * 0.75
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }
    }

    onKeyPressed: event => {
        const step = (event.modifiers & Qt.shiftModifier) ? 0.01 : 0.05;
        event.accepted = true;

        switch (event.key) {
            // Switch target row
        case Qt.Key_Up:
        case Qt.Key_K:
            preferKeyboard = false;
            break;
        case Qt.Key_Down:
        case Qt.Key_J:
            preferKeyboard = true;
            break;

            // Adjust the active row
        case Qt.Key_Right:
        case Qt.Key_L:
            root.nudge(+1, step);
            break;
        case Qt.Key_Left:
        case Qt.Key_H:
            root.nudge(-1, step);
            break;
        case Qt.Key_PageUp:
            root.nudge(+1, 0.20);
            break;
        case Qt.Key_PageDown:
            root.nudge(-1, 0.20);
            break;
        case Qt.Key_Home:
            root.setFraction(0.01);   // near-zero, avoids a fully black screen
            break;
        case Qt.Key_End:
            root.setFraction(1.0);
            break;
        case Qt.Key_1:
        case Qt.Key_2:
        case Qt.Key_3:
        case Qt.Key_4:
        case Qt.Key_5:
        case Qt.Key_6:
        case Qt.Key_7:
        case Qt.Key_8:
        case Qt.Key_9:
            root.setFraction((event.key - Qt.Key_0) / 10);   // 1 = 10% ... 9 = 90%
            break;
        case Qt.Key_0:
            root.setFraction(1.0);
            break;
        default:
            event.accepted = false;   // let Escape etc. reach the base popup
        }
    }
}
