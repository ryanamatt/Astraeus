// qml/Launcher/AppLauncher.qml

pragma ComponentBehavior: Bound

import Astraeus
import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts

// Full screen overlay with a centered search card. One per monitor, like the bar.
// Opened from the CLI: `astra toggle appLauncher`
Window {
    id: root

    required property string monitorName

    readonly property string targetName: "appLauncher"
    readonly property int itemHeight: 44
    property bool configured: false
    property var results: []

    function open(): void {
        if (!configured) {
            LayerShell.configurePopup(root, monitorName);
            configured = true;
        }
        if (!visible)
            LayerShell.placePopup(root, "top", 0, 0);

        AppLibrary.reload();
        input.clear();
        refresh();
        LayerShell.setKeyboardExclusive(root, true);
        visible = true;
        input.forceActiveFocus();
    }

    function dismiss(): void {
        if (!visible)
            return;
        LayerShell.setKeyboardExclusive(root, false);
        visible = false;
    }

    function refresh(): void {
        results = AppLibrary.search(input.text);
        list.currentIndex = 0;
        list.positionViewAtBeginning();
    }

    function launch(index: int): void {
        if (index < 0 || index >= results.length)
            return;
        const id = results[index].id;
        dismiss();
        AppLibrary.launch(id);
    }

    function move(delta: int): void {
        const n = results.length;
        if (n > 0)
            list.currentIndex = (list.currentIndex + delta + n) % n;
    }

    visible: false
    color: "transparent"
    width: Screen.width
    height: Screen.height
    title: "astraeus-launcher"

    Component.onCompleted: Ipc.registerTarget(targetName)

    onActiveChanged: {
        if (!active)
            dismiss();
    }

    Connections {
        function onPopupRequested(action, target, monitor) {
            if (target !== root.targetName)
                return;
            // Opening on one monitor closes the launcher on the others.
            if (monitor !== root.monitorName) {
                root.dismiss();
                return;
            }
            if (action === "close" || (action === "toggle" && root.visible))
                root.dismiss();
            else
                root.open();
        }

        target: Ipc
    }

    // Dimmed backdrop, click to close
    Rectangle {
        anchors.fill: parent

        MouseArea {
            anchors.fill: parent
            onClicked: root.dismiss()
        }
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.round(parent.height * 0.2)
        width: 520
        height: 480
        radius: 12
        color: Theme.colors.background
        border.width: 1
        border.color: Theme.colors.border

        // Swallow clicks so they do not reach the backdrop
        MouseArea {
            anchors.fill: parent
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Theme.barPadding
            spacing: Theme.barPadding

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 40
                radius: Theme.widgetRadius
                color: Theme.colors.surface

                TextInput {
                    id: input

                    anchors.fill: parent
                    anchors.leftMargin: Theme.barPadding
                    anchors.rightMargin: Theme.barPadding
                    verticalAlignment: TextInput.AlignVCenter
                    clip: true
                    color: Theme.colors.foreground
                    selectionColor: Theme.colors.selection
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSize

                    onTextEdited: root.refresh()
                    onAccepted: root.launch(list.currentIndex)

                    Keys.onEscapePressed: root.dismiss()
                    Keys.onUpPressed: root.move(-1)
                    Keys.onDownPressed: root.move(1)
                    Keys.onTabPressed: root.move(1)
                    Keys.onBacktabPressed: root.move(-1)

                    Text {
                        anchors.fill: parent
                        verticalAlignment: Text.AlignVCenter
                        visible: input.text === ""
                        text: "Search apps..."
                        color: Theme.colors.muted
                        font: input.font
                    }
                }
            }

            ListView {
                id: list

                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                model: root.results

                delegate: Rectangle {
                    id: item

                    required property var modelData
                    required property int index

                    width: ListView.view.width
                    height: root.itemHeight
                    radius: Theme.widgetRadius
                    color: ListView.isCurrentItem ? Theme.colors.hover : "transparent"

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.widgetPadding * 2
                        anchors.rightMargin: Theme.widgetPadding * 2
                        spacing: Theme.barPadding

                        Item {
                            Layout.preferredWidth: 28
                            Layout.preferredHeight: 28

                            IconImage {
                                id: appIcon

                                readonly property bool isPath: item.modelData.icon.startsWith("/")

                                anchors.fill: parent
                                name: isPath ? "" : item.modelData.icon
                                source: isPath ? "file://" + item.modelData.icon : ""
                                sourceSize: Qt.size(28, 28)
                            }

                            // First letter when the icon cannot be found
                            Text {
                                anchors.centerIn: parent
                                visible: appIcon.status !== Image.Ready
                                text: item.modelData.name.charAt(0).toUpperCase()
                                color: Theme.colors.accent
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSize
                                font.bold: true
                            }
                        }

                        Text {
                            text: item.modelData.name
                            textFormat: Text.PlainText
                            color: Theme.colors.foreground
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSize
                        }

                        Text {
                            Layout.fillWidth: true
                            text: item.modelData.description
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            horizontalAlignment: Text.AlignRight
                            color: Theme.colors.muted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSize * 0.75
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        // Only real pointer movement changes the selection
                        onPositionChanged: list.currentIndex = item.index
                        onClicked: root.launch(item.index)
                    }
                }
            }
        }
    }
}
