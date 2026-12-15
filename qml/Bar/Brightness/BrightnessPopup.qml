// qml/Bar/Brightness/BrightnessPopup.qml

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

BarPopup {
    id: root

    required property string icon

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
}


