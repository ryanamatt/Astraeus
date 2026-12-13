// qml/Components/BarWidget.qml

import Astraeus
import QtQuick
import QtQuick.Layouts

// Base container for every bar widget. Children are laid out in a row with
// consistent padding and spacing. Set `interactive: true` to get a hover
// highlight and the clicked / scrolled signals.

Rectangle {
    id: root

    // Everything declared inside a BarWidget ends up in the row below
    default property alias content: row.data

    property int horizontalPadding: Theme.widgetPadding
    property int verticalPadding: 0
    property int spacing: Theme.widgetSpacing
    property bool interactive: false

    readonly property bool hovered: mouse.containsMouse

    signal clicked(var mouse)
    signal scrolled(var wheel)

    implicitWidth: row.implicitWidth + horizontalPadding * 2
    implicitHeight: row.implicitHeight + verticalPadding * 2
    radius: Theme.widgetRadius
    color: interactive && hovered ? Theme.colors.hover : "transparent"

    RowLayout {
        id: row

        anchors.fill: parent
        anchors.leftMargin: root.horizontalPadding
        anchors.rightMargin: root.horizontalPadding
        anchors.topMargin: root.verticalPadding
        anchors.bottomMargin: root.verticalPadding
        spacing: root.spacing
    }

    MouseArea {
        id: mouse

        anchors.fill: parent
        enabled: root.interactive
        hoverEnabled: true

        onClicked: event => root.clicked(event)
        onWheel: event => root.scrolled(event)

    }
}

