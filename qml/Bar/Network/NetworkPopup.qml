// qml/Bar/Network/NetworkPopup.qml

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

BarPopup {
    id: root

    required property string icon

    readonly property int verticalPadding: 8
    readonly property bool connected: Network.state === "connected"

    readonly property string headline: {
        if (!Network.available)
            return "Network Unavailable";
        if (Network.name !== "")
            return Network.name;
        return Network.wifiSupported && !Network.wifiEnabled ? "Wi-Fi is off" : "Not connected";
    }

    readonly property string subtitle: {
        if (!Network.available)
            return "NetworkManager is not running";
        if (Network.state === "connecting")
            return "Connecting...";
        if (!connected)
            return "Disconnected";

        const kind = Network.type === "wifi" ? "Wi-Fi" : "Ethernet";
        if (Network.connectivity === "limited")
            return kind + ", limited connectivity";
        if (Network.connectivity === "portal")
            return kind + ", sign-in required";

        return kind + ", connected";
    }

    function speedText(): string {
        return Network.linkSpeed >= 1000 ? (Network.linkSpeed / 1000) + " Gbit/s" : Network.linkSpeed + " Mbit/s";
    }

    function bandText(): string {
        return (Network.frequency / 1000).toFixed(1) + " GHz";
    }

    width: 280
    height: layout.implicitHeight + verticalPadding * 2 + cornerRadius
    title: "astraeus-network"

    component DetailRow: RowLayout {
        id: detail

        required property string label
        required property string value

        visible: value !== ""
        spacing: Theme.widgetSpacing * 2
        Layout.fillWidth: true

        Text {
            text: detail.label
            color: Theme.colors.muted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSize - 2
        }

        Text {
            text: detail.value
            color: Theme.colors.foregroundAlt
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSize - 2
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }

    ColumnLayout {
        id: layout

        anchors.fill: parent
        anchors.topMargin: root.verticalPadding
        anchors.bottomMargin: root.verticalPadding
        spacing: Theme.widgetSpacing

        RowLayout {
            spacing: Theme.widgetSpacing * 2
            Layout.fillWidth: true

            IconImage {
                name: root.icon
                sourceSize: Qt.size(24, 24)
                color: root.connected ? Theme.colors.accent : Theme.colors.muted
                Layout.preferredWidth: 24
                Layout.preferredHeight: 24
            }

            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true

                Text {
                    text: root.headline
                    color: Theme.colors.foreground
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSize
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Text {
                    text: root.subtitle
                    color: Network.connectivity === "limited" || Network.connectivity === "portal"
                           ? Theme.colors.warning : Theme.colors.muted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSize - 2
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
        }

        Rectangle {
            visible: root.connected
            color: Theme.colors.border
            Layout.fillWidth: true
            Layout.preferredHeight: 1
        }

        DetailRow {
            label: "Network"
            value: root.connected && Network.type === "wifi" && Network.ssid !== Network.name ? Network.ssid : ""
        }

        DetailRow {
            label: "Signal"
            value: root.connected && Network.type === "wifi" ? Network.strength + "%" : ""
        }

        DetailRow {
            label: "Band"
            value: root.connected && Network.type === "wifi" && Network.frequency > 0 ? root.bandText() : ""
        }

        DetailRow {
            label: "Speed"
            value: root.connected && Network.linkSpeed > 0 ? root.speedText() : ""
        }

        DetailRow {
            label: "Interface"
            value: root.connected ? Network.interfaceName : ""
        }

        DetailRow {
            label: "IP address"
            value: root.connected ? Network.ipAddress : ""
        }

        DetailRow {
            label: "Gateway"
            value: root.connected ? Network.gateway : ""
        }

        RowLayout {
            visible: Network.available && Network.wifiSupported
            spacing: Theme.widgetSpacing * 2
            Layout.fillWidth: true

            Text {
                text: "Wi-Fi"
                color: Theme.colors.foregroundAlt
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSize
                Layout.fillWidth: true
            }

            // Pill switch, follows NetworkManager's radio state.
            Rectangle {
                implicitWidth: 36
                implicitHeight: 20
                radius: height / 2
                color: Network.wifiEnabled ? Theme.colors.accent : Theme.colors.overlay

                Rectangle {
                    width: 14
                    height: 14
                    radius: 7
                    anchors.verticalCenter: parent.verticalCenter
                    x: Network.wifiEnabled ? parent.width - width - 3 : 3
                    color: Network.wifiEnabled ? Theme.colors.onTopAccent : Theme.colors.foregroundAlt

                    Behavior on x {
                        NumberAnimation {
                            duration: 120
                            easing.type: Easing.OutCubic
                        }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: Network.toggleWifi()
                }
            }
        }
    }

    // Keyboard control while opened from the CLI: w toggles Wi-Fi, q or Escape closes.
    onKeyPressed: event => {
        let handled = true;
        switch (event.key) {
        case Qt.Key_W:
            Network.toggleWifi();
            break;
        case Qt.Key_Q:
            root.dismiss();
            break;
        default:
            handled = false;
        }
        event.accepted = handled;
    }
}
