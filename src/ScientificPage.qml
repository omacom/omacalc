import QtQuick
import QtQuick.Layouts

// Type or tap a whole expression, such as "2sin(30) + √16", and see its
// value as you go. Enter keeps it in the history and makes it "ans". A line
// "r = 5" stores a variable for later lines, as in "πr²". The history, the
// variables, ans and the angle unit are all kept between launches.
Item {
    id: page

    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property real uiScale: 1

    property bool degrees: true
    property double ans: 0
    property string shownExpression: ""
    property string shownResult: "0"
    property bool showingAnswer: false
    // Name to value. Replaced, never changed in place, so bindings notice.
    property var variables: ({})
    readonly property var variableNames: Object.keys(variables).sort()
    readonly property int historyLimit: 200
    readonly property var preview: entry.text.trim() === ""
        ? ({ ok: false, error: "" })
        : mathTools.evaluate(entry.text, degrees, ans, variables)

    function saveSession() {
        const lines = [];
        for (let i = 0; i < history.count; ++i)
            lines.push({ expression: history.get(i).expression, result: history.get(i).result });
        mathTools.saveSession({ ans: ans, degrees: degrees, variables: variables, history: lines });
    }

    function loadSession() {
        const session = mathTools.loadSession();
        if (session.ans !== undefined)
            ans = session.ans;
        if (session.degrees !== undefined)
            degrees = session.degrees;
        if (session.variables !== undefined)
            variables = session.variables;
        const lines = session.history || [];
        for (let i = 0; i < lines.length && i < historyLimit; ++i)
            history.append({ expression: String(lines[i].expression), result: String(lines[i].result) });
    }

    function setVariable(name, value) {
        const next = Object.assign({}, variables);
        if (value === undefined)
            delete next[name];
        else
            next[name] = value;
        variables = next;
        saveSession();
    }

    function clearHistory() {
        history.clear();
        saveSession();
    }

    Component.onCompleted: loadSession()

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }
    function scaled(pixels) { return Math.max(1, Math.round(pixels * uiScale)); }

    function focusEntry() { entry.input.forceActiveFocus(); }

    function commit() {
        const text = entry.text.trim();
        if (text === "")
            return;
        const result = mathTools.evaluate(text, degrees, ans, variables);
        shownExpression = text;
        if (result.ok) {
            ans = result.value;
            shownResult = result.text;
            history.insert(0, { expression: text, result: result.text });
            while (history.count > historyLimit)
                history.remove(history.count - 1);
            entry.text = "";
            if (result.assign !== undefined)
                setVariable(result.assign, result.value);
            else
                saveSession();
        } else {
            shownResult = result.error;
        }
        showingAnswer = true;
    }

    // Starting with an operator carries on from the last answer, so after
    // "2 + 2" Enter, typing "× 3" gives 12.
    function press(key) {
        if (key === "=") { commit(); return; }
        if (key === "clear") { entry.text = ""; showingAnswer = false; shownResult = "0"; shownExpression = ""; return; }
        if (key === "backspace") { entry.backspace(); return; }
        if (key === "deg") { degrees = !degrees; saveSession(); return; }
        if (entry.text === "" && showingAnswer && /^[+\-−×÷*\/^!²]/.test(key))
            entry.insert("ans");
        entry.insert(key);
    }

    ListModel { id: history }

    ColumnLayout {
        anchors.fill: parent
        spacing: page.scaled(10)

        Item {
            Layout.fillWidth: true
            visible: history.count > 0
            implicitHeight: clearText.implicitHeight

            Text {
                id: clearText
                anchors.right: parent.right
                text: qsTr("Clear history")
                color: clearHit.containsMouse ? page.inkColor
                                              : page.mixColors(page.pageColor, page.inkColor, 0.45)
                font.family: "iA Writer Mono S"
                font.pixelSize: page.scaled(11)
                Accessible.role: Accessible.Button
                Accessible.name: text
                MouseArea {
                    id: clearHit
                    anchors.fill: parent
                    anchors.margins: -4
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: page.clearHistory()
                }
            }
        }

        ListView {
            id: historyView
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: page.scaled(40)
            clip: true
            model: history
            verticalLayoutDirection: ListView.BottomToTop
            spacing: page.scaled(4)

            delegate: Item {
                width: historyView.width
                height: row.implicitHeight + page.scaled(6)

                Column {
                    id: row
                    anchors.right: parent.right
                    anchors.left: parent.left
                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignRight
                        text: model.expression + " ="
                        elide: Text.ElideLeft
                        color: page.mixColors(page.pageColor, page.inkColor, 0.45)
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(13)
                    }
                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignRight
                        text: model.result
                        color: page.mixColors(page.pageColor, page.inkColor, 0.75)
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(17)
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    // Clicking an old line brings its expression back to edit.
                    onClicked: { entry.text = model.expression; page.focusEntry(); }
                }
            }
        }

        // The stored variables: a click types the name, × forgets it.
        Flow {
            Layout.fillWidth: true
            visible: page.variableNames.length > 0
            spacing: page.scaled(6)
            layoutDirection: Qt.RightToLeft

            Repeater {
                model: page.variableNames

                Rectangle {
                    readonly property string name: modelData
                    width: chipRow.implicitWidth + page.scaled(14)
                    height: page.scaled(24)
                    radius: height / 2
                    color: page.mixColors(page.pageColor, page.inkColor, chipHit.containsMouse ? 0.12 : 0.06)
                    border.width: 1
                    border.color: page.mixColors(page.pageColor, page.accentColor, 0.5)
                    Accessible.role: Accessible.Button
                    Accessible.name: name

                    Row {
                        id: chipRow
                        anchors.centerIn: parent
                        spacing: page.scaled(6)
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: parent.parent.name + " = " + mathTools.evaluate(parent.parent.name, false, 0, page.variables).text
                            color: page.inkColor
                            font.family: "iA Writer Mono S"
                            font.pixelSize: page.scaled(12)
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "×"
                            color: removeHit.containsMouse ? "#e06c75"
                                                           : page.mixColors(page.pageColor, page.inkColor, 0.5)
                            font.family: "iA Writer Mono S"
                            font.pixelSize: page.scaled(13)
                            MouseArea {
                                id: removeHit
                                anchors.fill: parent
                                anchors.margins: -4
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.setVariable(name, undefined)
                            }
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Forget %1").arg(name)
                        }
                    }

                    MouseArea {
                        id: chipHit
                        anchors.fill: parent
                        anchors.rightMargin: page.scaled(20)
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.press(name)
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignRight
            text: page.showingAnswer ? page.shownExpression + " =" : ""
            color: page.mixColors(page.pageColor, page.inkColor, 0.5)
            elide: Text.ElideLeft
            font.family: "iA Writer Mono S"
            font.pixelSize: page.scaled(16)
        }

        Text {
            Layout.fillWidth: true
            Layout.preferredHeight: page.scaled(52)
            horizontalAlignment: Text.AlignRight
            verticalAlignment: Text.AlignBottom
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: page.scaled(14)
            // While typing, the value so far shows muted, the way desktop
            // calculators preview; a committed answer shows in full ink.
            text: entry.text.trim() !== ""
                ? (page.preview.ok ? page.preview.text : "")
                : page.shownResult
            color: entry.text.trim() !== ""
                ? page.mixColors(page.pageColor, page.inkColor, 0.55)
                : page.inkColor
            font.family: "iA Writer Mono S"
            font.pixelSize: page.scaled(46)
        }

        ExpressionField {
            id: entry
            Layout.fillWidth: true
            placeholder: width < page.scaled(330) ? qsTr("e.g. r = 5") : qsTr("e.g. 2sin(30) + √16, or r = 5")
            error: entry.text.trim() !== "" && !page.preview.ok ? page.preview.error : ""
            pageColor: page.pageColor
            inkColor: page.inkColor
            accentColor: page.accentColor
            fontPixelSize: page.scaled(18)
            onAccepted: page.commit()
            // The same carry-on from the keyboard: "*3" after an answer
            // becomes "ans*3".
            onTextChanged: {
                if (page.showingAnswer && page.shownResult !== "" && /^[+*\/^!−×÷²]$/.test(text)) {
                    text = "ans" + text;
                    input.cursorPosition = text.length;
                }
            }

            Keys.onEscapePressed: page.press("clear")
            Keys.onUpPressed: if (history.count > 0) entry.text = history.get(0).expression
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: page.height * 0.52
            columns: 5
            rowSpacing: page.scaled(8)
            columnSpacing: page.scaled(8)

            Repeater {
                model: [
                    { label: page.degrees ? "DEG" : "RAD", key: "deg", kind: "operator" },
                    { label: "sin", key: "sin(", kind: "operator" },
                    { label: "cos", key: "cos(", kind: "operator" },
                    { label: "tan", key: "tan(", kind: "operator" },
                    { label: "", key: "backspace", kind: "number", icon: "backspace" },
                    { label: "π", key: "π", kind: "operator" },
                    { label: "e", key: "e", kind: "operator" },
                    { label: "ln", key: "ln(", kind: "operator" },
                    { label: "log", key: "log(", kind: "operator" },
                    { label: "AC", key: "clear", kind: "number" },
                    { label: "x²", key: "^2", kind: "operator" },
                    { label: "√", key: "√(", kind: "operator" },
                    { label: "xʸ", key: "^", kind: "operator" },
                    { label: "n!", key: "!", kind: "operator" },
                    { label: "÷", key: "÷", kind: "operator" },
                    { label: "(", key: "(", kind: "operator" },
                    { label: "7", key: "7", kind: "number" },
                    { label: "8", key: "8", kind: "number" },
                    { label: "9", key: "9", kind: "number" },
                    { label: "×", key: "×", kind: "operator" },
                    { label: ")", key: ")", kind: "operator" },
                    { label: "4", key: "4", kind: "number" },
                    { label: "5", key: "5", kind: "number" },
                    { label: "6", key: "6", kind: "number" },
                    { label: "−", key: "−", kind: "operator" },
                    { label: "|x|", key: "abs(", kind: "operator" },
                    { label: "1", key: "1", kind: "number" },
                    { label: "2", key: "2", kind: "number" },
                    { label: "3", key: "3", kind: "number" },
                    { label: "+", key: "+", kind: "operator" },
                    { label: "ans", key: "ans", kind: "operator" },
                    { label: ",", key: ",", kind: "number" },
                    { label: "0", key: "0", kind: "number" },
                    { label: ".", key: ".", kind: "number" },
                    { label: "=", key: "=", kind: "equals" }
                ]

                CalcButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 1
                    label: modelData.label
                    keyValue: modelData.key
                    kind: modelData.kind
                    iconName: modelData.icon === undefined ? "" : modelData.icon
                    pageColor: page.pageColor
                    inkColor: page.inkColor
                    onActivated: page.press(keyValue)
                }
            }
        }
    }
}
