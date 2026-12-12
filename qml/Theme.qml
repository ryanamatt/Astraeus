// qml/Theme.qml

// qmllint disable import
pragma Singleton

import QtQuick

QtObject {
    readonly property int barHeight: 36
    readonly property int barPadding: 12
    readonly property int workspaceSpacing: 10

    readonly property color background: "#11111b"
    readonly property color foreground: "#cdd6f4"
    readonly property color accent: "#b4befe"
    readonly property color muted: "#6c7086"

    readonly property string fontFamily: "Noto Sans Mono"
    readonly property int fontSize: 14
}
