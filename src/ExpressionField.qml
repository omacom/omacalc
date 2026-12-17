import QtQuick

// A one-line math input with a label above and the parse error below, in
// the calculator's mono face. Buttons insert at the cursor through insert().
Item {
    id: field

    property alias text: input.text
    property string label
    property string placeholder
    property string error
    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property color swatch: "transparent"
    property int fontPixelSize: 18
    property alias input: input

    signal accepted()

    implicitHeight: column.implicitHeight

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }

    function insert(snippet) {
        input.forceActiveFocus();
        // Typing over a selection replaces it, as in any text field.
        if (input.selectedText.length > 0)
            input.remove(input.selectionStart, input.selectionEnd);
        input.insert(input.cursorPosition, snippet);
    }

    function backspace() {
        input.forceActiveFocus();
        if (input.selectedText.length > 0)
            input.remove(input.selectionStart, input.selectionEnd);
        else if (input.cursorPosition > 0)
            input.remove(input.cursorPosition - 1, input.cursorPosition);
    }

    Column {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 4

        Text {
            visible: field.label !== ""
            text: field.label
            color: field.mixColors(field.pageColor, field.inkColor, 0.55)
            font.family: "iA Writer Mono S"
            font.pixelSize: Math.round(field.fontPixelSize * 0.72)
        }

        Rectangle {
            width: parent.width
            height: Math.round(field.fontPixelSize * 2.2)
            radius: Math.min(8, height * 0.2)
            color: field.mixColors(field.pageColor, field.inkColor, 0.05)
            border.width: input.activeFocus ? 2 : 1
            border.color: field.error !== ""
                ? "#e06c75"
                : (input.activeFocus ? field.accentColor
                                     : field.mixColors(field.pageColor, field.inkColor, 0.16))

            Rectangle {
                id: swatchMark
                visible: field.swatch.a > 0
                anchors.left: parent.left
                anchors.leftMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                width: 6
                height: parent.height * 0.5
                radius: 3
                color: field.swatch
            }

            TextInput {
                id: input
                anchors.fill: parent
                anchors.leftMargin: swatchMark.visible ? 24 : 12
                anchors.rightMargin: 12
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                color: field.inkColor
                selectionColor: field.accentColor
                selectedTextColor: field.pageColor
                selectByMouse: true
                font.family: "iA Writer Mono S"
                font.pixelSize: field.fontPixelSize
                onAccepted: field.accepted()

                Text {
                    anchors.fill: parent
                    verticalAlignment: Text.AlignVCenter
                    visible: input.text === ""
                    text: field.placeholder
                    color: field.mixColors(field.pageColor, field.inkColor, 0.35)
                    font: input.font
                    elide: Text.ElideRight
                }
            }
        }

        Text {
            visible: field.error !== ""
            width: parent.width
            text: field.error
            color: "#e06c75"
            wrapMode: Text.Wrap
            font.family: "iA Writer Mono S"
            font.pixelSize: Math.round(field.fontPixelSize * 0.68)
        }
    }
}
