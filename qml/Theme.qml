// qml/Theme.qml

// qmllint disable import
pragma Singleton

import QtQuick

QtObject {
    readonly property int barHeight: 36
    readonly property int barPadding: 12
    readonly property int workspaceSpacing: 10

    readonly property int widgetPadding: 6
    readonly property int widgetSpacing: 6
    readonly property int widgetRadius: 6

    readonly property int popupGap: 4

    readonly property string fontFamily: "Noto Sans Mono"
    readonly property int fontSize: 14

    readonly property Colors colors: Colors {}

    component Colors : QtObject {
        // ---- Base palette (16 named colors) ----
        readonly property color red:      "#f2778f"
        readonly property color orange:   "#f7a072"
        readonly property color yellow:   "#f5c97a"
        readonly property color green:    "#8fd9a8"
        readonly property color teal:     "#6fd6c8"
        readonly property color cyan:     "#7cd4f0"
        readonly property color blue:     "#7aa2f7"
        readonly property color indigo:   "#8e7cf0"
        readonly property color purple:   "#b794f6"
        readonly property color magenta:  "#e08af0"
        readonly property color pink:     "#f4a3c8"
        readonly property color lavender: "#cdbdfa"
        readonly property color brown:    "#b08968"
        readonly property color black:    "#13101c"
        readonly property color gray:     "#7c7399"
        readonly property color white:    "#f1ecfc"

        // ---- Backgrounds and surfaces (darkest to lightest) ----
        readonly property color background:    "#13101c"
        readonly property color backgroundAlt: "#1a1626"
        readonly property color surface:       "#211c30"
        readonly property color surfaceAlt:    "#2a2440"
        readonly property color overlay:       "#352e50"

        // ---- Text ----
        readonly property color foreground:    "#e4def5"
        readonly property color foregroundAlt: "#b9b0d6"
        readonly property color muted:         "#7c7399"
        readonly property color disabled:      "#554d70"
        readonly property color onTopAccent:   "#13101c"   // text drawn on top of accent

        // ---- Accents ----
        readonly property color accent:      purple
        readonly property color accentAlt:   indigo
        readonly property color accentMuted: "#4a3a7a"     // subtle tinted fills

        // ---- Interaction states ----
        readonly property color hover:     "#2d2646"
        readonly property color pressed:   "#383058"
        readonly property color selection: "#4a3a7a"
        readonly property color focus:      accent

        // ---- Borders ----
        readonly property color border:       "#3d3558"
        readonly property color borderStrong: "#54487a"

        // ---- Status ----
        readonly property color success: green
        readonly property color warning: yellow
        readonly property color error:   red
        readonly property color info:    blue

        // ---- Misc ----
        readonly property color shadow: Qt.rgba(0, 0, 0, 0.45)
        readonly property color scrim:  Qt.rgba(0.07, 0.06, 0.11, 0.70)
    }
}
