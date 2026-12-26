import QtQuick
import QtQuick.Layouts

// Several y = f(x) curves on one plot, each in its own color.
Item {
    id: page

    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property var curveColors: []
    property real uiScale: 1

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }
    function scaled(pixels) { return Math.max(1, Math.round(pixels * uiScale)); }
    // Side by side when there is room; otherwise, as in a narrow or tall
    // tiled window, the inputs go on top and the plot fills the rest.
    readonly property bool stacked: width < scaled(560) || height > width * 1.1

    function focusEntry() {
        const first = functionList.itemAtIndex(0);
        if (first)
            first.field.input.forceActiveFocus();
    }

    property var functionTexts: ["sin(x)", "x^2/4 - 2"]
    readonly property int maxFunctions: 6

    function setFunction(index, text) {
        const next = functionTexts.slice();
        next[index] = text;
        functionTexts = next;
    }
    function addFunction() {
        if (functionTexts.length >= maxFunctions)
            return;
        functionTexts = functionTexts.concat([""]);
        Qt.callLater(function() {
            const item = functionList.itemAtIndex(functionTexts.length - 1);
            if (item)
                item.field.input.forceActiveFocus();
        });
    }
    function removeFunction(index) {
        const next = functionTexts.slice();
        next.splice(index, 1);
        functionTexts = next.length > 0 ? next : [""];
    }

    GridLayout {
        anchors.fill: parent
        columns: page.stacked ? 1 : 2
        columnSpacing: page.scaled(14)
        rowSpacing: page.scaled(12)

        ColumnLayout {
            Layout.preferredWidth: page.stacked ? -1 : Math.max(page.scaled(240), page.width * 0.3)
            Layout.maximumWidth: page.stacked ? Number.POSITIVE_INFINITY : page.scaled(360)
            Layout.fillWidth: page.stacked
            Layout.fillHeight: !page.stacked
            Layout.maximumHeight: page.stacked ? page.height * 0.45 : Number.POSITIVE_INFINITY
            spacing: page.scaled(10)

            ListView {
                id: functionList
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredHeight: contentHeight
                Layout.minimumHeight: Math.min(contentHeight, page.scaled(60))
                clip: true
                spacing: page.scaled(10)
                interactive: contentHeight > height
                // Rebuilt only when a function is added or removed, so typing
                // keeps the field's focus and cursor.
                model: page.functionTexts.length

                delegate: RowLayout {
                    property alias field: field
                    width: functionList.width
                    spacing: page.scaled(6)

                    ExpressionField {
                        id: field
                        Layout.fillWidth: true
                        label: "y" + (index + 1) + " ="
                        placeholder: qsTr("a function of x")
                        swatch: page.curveColors[index % page.curveColors.length]
                        error: mathTools.checkFunction(text)
                        pageColor: page.pageColor
                        inkColor: page.inkColor
                        accentColor: page.accentColor
                        fontPixelSize: page.scaled(15)
                        Component.onCompleted: text = page.functionTexts[index]
                        onTextChanged: if (page.functionTexts[index] !== text) page.setFunction(index, text)
                        onAccepted: page.addFunction()
                    }

                    Rectangle {
                        Layout.alignment: Qt.AlignBottom
                        Layout.bottomMargin: field.error !== "" ? field.height - field.input.parent.height - 4 : 0
                        implicitWidth: field.input.parent.height
                        implicitHeight: field.input.parent.height
                        radius: Math.min(8, width * 0.2)
                        color: removeHit.containsMouse
                            ? page.mixColors(page.pageColor, page.inkColor, 0.1) : "transparent"
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("Remove")

                        Text {
                            anchors.centerIn: parent
                            text: "×"
                            color: page.mixColors(page.pageColor, page.inkColor, 0.55)
                            font.family: "iA Writer Mono S"
                            font.pixelSize: page.scaled(18)
                        }
                        MouseArea {
                            id: removeHit
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: page.removeFunction(index)
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                visible: page.functionTexts.length < page.maxFunctions
                implicitHeight: page.scaled(36)
                radius: Math.min(8, height * 0.2)
                color: addHit.containsMouse ? page.mixColors(page.pageColor, page.inkColor, 0.1)
                                            : page.mixColors(page.pageColor, page.inkColor, 0.05)
                border.width: 1
                border.color: page.mixColors(page.pageColor, page.inkColor, 0.16)

                Text {
                    anchors.centerIn: parent
                    text: qsTr("+ Add function")
                    color: page.inkColor
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(14)
                }
                MouseArea {
                    id: addHit
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: page.addFunction()
                }
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Drag to move, scroll to zoom, double-click to reset. Try sin(x), x^3 - 2x, 1/x, sqrt(x), |x|, e^x, ln(x).")
                color: page.mixColors(page.pageColor, page.inkColor, 0.45)
                font.family: "iA Writer Mono S"
                font.pixelSize: page.scaled(11)
            }
        }

        GraphCanvas {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: page.scaled(160)
            functions: page.functionTexts
            colors: page.curveColors
            pageColor: page.pageColor
            inkColor: page.inkColor
            fontPixelSize: page.scaled(11)
        }
    }
}
