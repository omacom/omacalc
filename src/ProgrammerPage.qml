import QtCore
import QtQuick
import QtQuick.Layouts

// Whole numbers the way a CPU holds them: a fixed width, signed or not, in
// hex, decimal, octal and binary at once. Typing happens in the chosen base;
// click another base's row to switch. Each bit below can be clicked to flip.
Item {
    id: page

    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property real uiScale: 1

    // The bit grid needs about a third of the page; in a short window the
    // keypad needs that room more, and the BIN row still shows the bits.
    readonly property bool showBits: height >= scaled(600)

    property int base: 10
    property int bitWidth: 64
    property bool signedMode: true

    readonly property var result: entry.text.trim() === ""
        ? programmer.evaluate("0", base, bitWidth, signedMode)
        : programmer.evaluate(entry.text, base, bitWidth, signedMode)
    // The last good value, so the rows and bits stay put while a half-typed
    // expression such as "12 +" does not parse.
    property var shown: ({})
    onResultChanged: if (result.ok) shown = result
    Component.onCompleted: shown = result.ok ? result : programmer.evaluate("0", base, bitWidth, signedMode)

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }
    function scaled(pixels) { return Math.max(1, Math.round(pixels * uiScale)); }
    function focusEntry() { entry.input.forceActiveFocus(); }

    function setBase(next) {
        if (next === base)
            return;
        entry.text = programmer.convertEntry(entry.text, base, next, bitWidth, bitWidth, signedMode);
        base = next;
        focusEntry();
    }
    function setWidth(next) {
        if (next === bitWidth)
            return;
        entry.text = programmer.convertEntry(entry.text, base, base, bitWidth, next, signedMode);
        bitWidth = next;
        focusEntry();
    }
    function setSigned(next) {
        if (next === signedMode)
            return;
        // The same bits, read the other way: FF is 255 or −1 in 8 bits.
        if (result.ok && entry.text.trim() !== "")
            entry.text = programmer.formatRaw(result.raw, base, bitWidth, next);
        signedMode = next;
        focusEntry();
    }
    function commit() {
        if (result.ok && entry.text.trim() !== "")
            entry.text = programmer.formatRaw(result.raw, base, bitWidth, signedMode);
    }
    function flipBit(bit) {
        entry.text = programmer.withBitFlipped(shown.raw, bit, base, bitWidth, signedMode);
        focusEntry();
    }
    function digitAllowed(key) {
        const value = parseInt(key, 16);
        return isNaN(value) || key.length !== 1 || value < base;
    }
    function press(key) {
        if (key === "=") { commit(); return; }
        if (key === "clear") { entry.text = ""; return; }
        if (key === "backspace") { entry.backspace(); return; }
        if (key === "negate") {
            entry.text = entry.text.trim() === "" ? "-" : "-(" + entry.text + ")";
            entry.input.cursorPosition = entry.text.length;
            return;
        }
        entry.insert(key);
    }

    Settings {
        category: "programmer"
        property alias base: page.base
        property alias bitWidth: page.bitWidth
        property alias signedMode: page.signedMode
        property alias entry: entry.text
    }

    Shortcut {
        sequences: ["Ctrl+C", "Meta+C"]
        enabled: page.visible && entry.input.selectedText.length === 0
        onActivated: unitConverter.copyText(programmer.formatRaw(page.shown.raw, page.base,
                                                                 page.bitWidth, page.signedMode))
    }

    component Segment: Rectangle {
        property string label
        property bool active
        signal picked()
        implicitWidth: segmentText.implicitWidth + page.scaled(16)
        implicitHeight: page.scaled(28)
        radius: Math.min(7, height * 0.25)
        color: active ? page.mixColors(page.pageColor, page.accentColor, 0.35)
                      : page.mixColors(page.pageColor, page.inkColor, segmentHit.containsMouse ? 0.1 : 0.05)
        Accessible.role: Accessible.RadioButton
        Accessible.name: label
        Accessible.checked: active
        Text {
            id: segmentText
            anchors.centerIn: parent
            text: parent.label
            color: page.inkColor
            font.family: "iA Writer Mono S"
            font.pixelSize: page.scaled(12)
            font.bold: parent.active
        }
        MouseArea {
            id: segmentHit
            anchors.fill: parent
            hoverEnabled: true
            onClicked: parent.picked()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: page.scaled(8)

        RowLayout {
            Layout.fillWidth: true
            spacing: page.scaled(4)
            Repeater {
                model: [8, 16, 32, 64]
                Segment {
                    label: modelData + qsTr("-bit")
                    active: page.bitWidth === modelData
                    onPicked: page.setWidth(modelData)
                }
            }
            Item { Layout.fillWidth: true }
            Segment {
                label: page.signedMode ? qsTr("Signed") : qsTr("Unsigned")
                active: true
                onPicked: page.setSigned(!page.signedMode)
            }
        }

        // The value in every base. The row being typed in is highlighted.
        Column {
            Layout.fillWidth: true
            spacing: page.scaled(2)
            Repeater {
                model: [
                    { name: "HEX", base: 16, key: "hex" },
                    { name: "DEC", base: 10, key: "dec" },
                    { name: "OCT", base: 8, key: "oct" },
                    { name: "BIN", base: 2, key: "bin" }
                ]
                Rectangle {
                    readonly property bool active: page.base === modelData.base
                    width: parent.width
                    height: Math.max(page.scaled(page.showBits ? 28 : 22), valueText.implicitHeight + page.scaled(4))
                    radius: Math.min(7, height * 0.2)
                    color: active ? page.mixColors(page.pageColor, page.accentColor, 0.16)
                                  : (baseHit.containsMouse ? page.mixColors(page.pageColor, page.inkColor, 0.06)
                                                           : "transparent")
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData.name
                    Accessible.checked: active

                    Text {
                        id: baseName
                        anchors.left: parent.left
                        anchors.leftMargin: page.scaled(8)
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.name
                        color: parent.active ? page.accentColor : page.mixColors(page.pageColor, page.inkColor, 0.5)
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(12)
                        font.bold: parent.active
                    }
                    Text {
                        id: valueText
                        anchors.left: baseName.right
                        anchors.leftMargin: page.scaled(10)
                        anchors.right: parent.right
                        anchors.rightMargin: page.scaled(8)
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignRight
                        wrapMode: Text.WrapAnywhere
                        text: page.shown[modelData.key] || "0"
                        color: page.inkColor
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(modelData.base === 2 ? 12 : 15)
                    }
                    MouseArea {
                        id: baseHit
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.setBase(modelData.base)
                    }
                }
            }
        }

        ExpressionField {
            id: entry
            Layout.fillWidth: true
            placeholder: qsTr("e.g. 0xFF & (1 << 4)")
            error: text.trim() !== "" && !page.result.ok ? page.result.error : ""
            pageColor: page.pageColor
            inkColor: page.inkColor
            accentColor: page.accentColor
            fontPixelSize: page.scaled(17)
            onAccepted: page.commit()
            Keys.onEscapePressed: text = ""
        }

        // The bits, sixteen to a line from the top bit down, in nibbles.
        Column {
            Layout.fillWidth: true
            visible: page.showBits
            spacing: page.scaled(3)
            Repeater {
                model: page.bitWidth / 16 >= 1 ? page.bitWidth / 16 : 1
                Item {
                    readonly property int high: page.bitWidth - 1 - index * 16
                    readonly property int count: Math.min(16, page.bitWidth)
                    width: parent.width
                    height: page.scaled(22)

                    Text {
                        id: lineLabel
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        width: page.scaled(20)
                        text: parent.high
                        color: page.mixColors(page.pageColor, page.inkColor, 0.4)
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(9)
                    }
                    Row {
                        anchors.left: lineLabel.right
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        readonly property real gap: page.scaled(6)
                        readonly property real cell: (width - gap * (parent.count / 4 - 1)) / parent.count
                        Repeater {
                            model: parent.parent.count
                            Rectangle {
                                readonly property int bit: parent.parent.high - index
                                readonly property bool on: page.shown.bits !== undefined
                                    && page.shown.bits[bit] === 1
                                width: parent.cell + ((index % 4 === 3 && index < parent.parent.count - 1) ? parent.gap : 0)
                                height: page.scaled(20)
                                color: "transparent"
                                Accessible.role: Accessible.CheckBox
                                Accessible.name: qsTr("Bit %1").arg(bit)
                                Accessible.checked: on
                                Rectangle {
                                    width: parent.parent.cell - 2
                                    height: parent.height
                                    radius: 3
                                    color: parent.on ? page.mixColors(page.pageColor, page.accentColor, bitHit.containsMouse ? 0.85 : 0.65)
                                                     : page.mixColors(page.pageColor, page.inkColor, bitHit.containsMouse ? 0.14 : 0.06)
                                    Text {
                                        anchors.centerIn: parent
                                        text: parent.parent.on ? "1" : "0"
                                        color: parent.parent.on ? page.pageColor : page.mixColors(page.pageColor, page.inkColor, 0.45)
                                        font.family: "iA Writer Mono S"
                                        font.pixelSize: page.scaled(11)
                                    }
                                    MouseArea {
                                        id: bitHit
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: page.flipBit(parent.parent.bit)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: page.scaled(150)
            Layout.topMargin: page.scaled(4)
            columns: 6
            rowSpacing: page.scaled(6)
            columnSpacing: page.scaled(6)

            Repeater {
                model: [
                    { label: "AND", key: " & ", kind: "operator" },
                    { label: "OR", key: " | ", kind: "operator" },
                    { label: "XOR", key: " ^ ", kind: "operator" },
                    { label: "NOT", key: "~", kind: "operator" },
                    { label: "", key: "backspace", kind: "number", icon: "backspace" },
                    { label: "AC", key: "clear", kind: "number" },
                    { label: "<<", key: " << ", kind: "operator" },
                    { label: ">>", key: " >> ", kind: "operator" },
                    { label: "(", key: "(", kind: "operator" },
                    { label: ")", key: ")", kind: "operator" },
                    { label: "mod", key: " % ", kind: "operator" },
                    { label: "÷", key: " ÷ ", kind: "operator" },
                    { label: "A", key: "A", kind: "number" },
                    { label: "B", key: "B", kind: "number" },
                    { label: "7", key: "7", kind: "number" },
                    { label: "8", key: "8", kind: "number" },
                    { label: "9", key: "9", kind: "number" },
                    { label: "×", key: " × ", kind: "operator" },
                    { label: "C", key: "C", kind: "number" },
                    { label: "D", key: "D", kind: "number" },
                    { label: "4", key: "4", kind: "number" },
                    { label: "5", key: "5", kind: "number" },
                    { label: "6", key: "6", kind: "number" },
                    { label: "−", key: " − ", kind: "operator" },
                    { label: "E", key: "E", kind: "number" },
                    { label: "F", key: "F", kind: "number" },
                    { label: "1", key: "1", kind: "number" },
                    { label: "2", key: "2", kind: "number" },
                    { label: "3", key: "3", kind: "number" },
                    { label: "+", key: " + ", kind: "operator" },
                    { label: "±", key: "negate", kind: "number" },
                    { label: "xʸ", key: " ** ", kind: "operator" },
                    { label: "0", key: "0", kind: "number" },
                    { label: "=", key: "=", kind: "equals", span: 3 }
                ]

                CalcButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 1
                    Layout.columnSpan: modelData.span === undefined ? 1 : modelData.span
                    label: modelData.label
                    keyValue: modelData.key
                    kind: modelData.kind
                    iconName: modelData.icon === undefined ? "" : modelData.icon
                    enabled: page.digitAllowed(modelData.key)
                    opacity: enabled ? 1 : 0.3
                    pageColor: page.pageColor
                    inkColor: page.inkColor
                    onActivated: page.press(keyValue)
                }
            }
        }
    }
}
