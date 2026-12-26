import QtQuick
import QtQuick.Controls

// The row of modes along the top, like the mode menu in desktop calculators
// but always in view. Ctrl+1 to Ctrl+7 switch between them too. When the
// window is too narrow for every tab, the row folds into one button that
// names the current mode and opens a menu of all of them.
Item {
    id: bar

    property int current: 0
    property var labels: []
    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property int fontPixelSize: 14

    signal selected(int index)

    readonly property bool folded: tabs.implicitWidth > width
    implicitHeight: Math.round(fontPixelSize * 2.1)

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }

    Row {
        id: tabs
        visible: !bar.folded
        spacing: 4

        Repeater {
            model: bar.labels

            Rectangle {
                readonly property bool active: index === bar.current
                width: label.implicitWidth + bar.fontPixelSize * 1.4
                height: bar.implicitHeight
                radius: Math.min(8, height * 0.25)
                color: active ? bar.mixColors(bar.pageColor, bar.inkColor, 0.12)
                              : (hit.containsMouse ? bar.mixColors(bar.pageColor, bar.inkColor, 0.06)
                                                   : "transparent")

                Accessible.role: Accessible.PageTab
                Accessible.name: modelData
                Accessible.onPressAction: bar.selected(index)

                Text {
                    id: label
                    anchors.centerIn: parent
                    text: modelData
                    color: parent.active ? bar.inkColor : bar.mixColors(bar.pageColor, bar.inkColor, 0.55)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: bar.fontPixelSize
                    font.bold: parent.active
                }

                Rectangle {
                    visible: parent.active
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width * 0.5
                    height: 2
                    color: bar.accentColor
                }

                MouseArea {
                    id: hit
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: bar.selected(index)
                }
            }
        }
    }

    Rectangle {
        id: foldedButton
        visible: bar.folded
        width: foldedLabel.implicitWidth + bar.fontPixelSize * 1.6
        height: bar.implicitHeight
        radius: Math.min(8, height * 0.25)
        color: bar.mixColors(bar.pageColor, bar.inkColor,
                             menu.visible ? 0.16 : (foldedHit.containsMouse ? 0.12 : 0.08))
        Accessible.role: Accessible.ButtonMenu
        Accessible.name: qsTr("Mode: %1").arg(bar.labels[bar.current] || "")
        Accessible.onPressAction: menu.open()

        Text {
            id: foldedLabel
            anchors.centerIn: parent
            text: (bar.labels[bar.current] || "") + "  ▾"
            color: bar.inkColor
            font.family: "iA Writer Mono S"
            font.pixelSize: bar.fontPixelSize
            font.bold: true
        }

        Rectangle {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width * 0.5
            height: 2
            color: bar.accentColor
        }

        MouseArea {
            id: foldedHit
            anchors.fill: parent
            hoverEnabled: true
            onClicked: menu.visible ? menu.close() : menu.open()
        }

        Menu {
            id: menu
            y: foldedButton.height + 4
            font.family: "iA Writer Mono S"

            Instantiator {
                model: bar.labels
                onObjectAdded: function(index, object) { menu.insertItem(index, object); }
                onObjectRemoved: function(index, object) { menu.removeItem(object); }

                MenuItem {
                    text: modelData
                    font.bold: index === bar.current
                    // The shortcut sits on the right, as menus show it.
                    contentItem: Item {
                        implicitWidth: itemLabel.implicitWidth + hint.implicitWidth + bar.fontPixelSize * 3
                        implicitHeight: itemLabel.implicitHeight
                        Text {
                            id: itemLabel
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData
                            color: bar.inkColor
                            font.family: "iA Writer Mono S"
                            font.pixelSize: bar.fontPixelSize + 1
                            font.bold: index === bar.current
                        }
                        Text {
                            id: hint
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            text: "Ctrl+" + (index + 1)
                            color: bar.mixColors(bar.pageColor, bar.inkColor, 0.5)
                            font.family: "iA Writer Mono S"
                            font.pixelSize: bar.fontPixelSize
                        }
                    }
                    onTriggered: bar.selected(index)
                }
            }
        }
    }
}
