import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Where a function is zero, where it turns, and how steep it is at a point.
// The function may also be an equation, "cos x = x", which is solved as
// cos x − x = 0. Roots and turning points are marked on the plot, and the
// tangent at the point is drawn through it.
Item {
    id: page

    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property color secondColor: "#e5737f"
    property real uiScale: 1

    property var analysis: ({ ok: false, error: "", roots: [], extrema: [] })
    property var slope: ({ ok: false, error: "" })

    readonly property color rootColor: "#7fc8a9"
    readonly property color turnColor: "#e0b36c"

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

    function focusEntry() { functionField.input.forceActiveFocus(); }

    function recalculate() {
        analysis = mathTools.analyze(functionField.text, fromField.text, toField.text);
        slope = mathTools.differentiate(functionField.text, atField.text);
        if (analysis.ok)
            frame();
    }

    // Shows the roots and turning points with some room around them, rather
    // than the whole range, where a steep curve would flatten them onto the
    // axis. Without any, the whole range.
    function frame() {
        const xs = analysis.roots.map(p => p.x).concat(analysis.extrema.map(p => p.x));
        if (xs.length === 0) {
            plot.graph.showRange(analysis.from, analysis.to);
            return;
        }
        const low = Math.min(...xs), high = Math.max(...xs);
        const pad = Math.max(1, (high - low) * 0.5);
        plot.graph.showRange(Math.max(analysis.from, low - pad), Math.min(analysis.to, high + pad));
    }

    // Scanning thousands of points takes a moment for heavy functions, so
    // wait for a pause in typing.
    Timer {
        id: debounce
        interval: 160
        onTriggered: page.recalculate()
    }

    Component.onCompleted: Qt.callLater(recalculate)

    readonly property var markers: {
        const list = [];
        if (analysis.ok) {
            for (const root of analysis.roots)
                list.push({ x: root.x, y: 0, color: String(rootColor) });
            for (const turn of analysis.extrema)
                list.push({ x: turn.x, y: turn.y, color: String(turnColor) });
        }
        if (slope.ok)
            list.push({ x: slope.x, y: slope.y, color: String(secondColor) });
        return list;
    }

    component Card: Rectangle {
        default property alias content: cardColumn.data
        property string title
        Layout.fillWidth: true
        implicitHeight: cardColumn.implicitHeight + page.scaled(20)
        radius: Math.min(10, height * 0.1)
        color: page.mixColors(page.pageColor, page.inkColor, 0.05)
        border.width: 1
        border.color: page.mixColors(page.pageColor, page.inkColor, 0.14)

        Column {
            id: cardColumn
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: page.scaled(12)
            spacing: page.scaled(6)

            Text {
                width: parent.width
                text: parent.parent.title
                color: page.mixColors(page.pageColor, page.inkColor, 0.55)
                font.family: "iA Writer Mono S"
                font.pixelSize: page.scaled(12)
            }
        }
    }

    // A value to click: it becomes the point the derivative is taken at.
    component Chip: Rectangle {
        property string label
        property string target
        property color mark: page.accentColor
        width: chipText.implicitWidth + page.scaled(16)
        height: page.scaled(26)
        radius: height / 2
        color: page.mixColors(page.pageColor, page.inkColor, chipHit.containsMouse ? 0.13 : 0.07)
        border.width: 1
        border.color: page.mixColors(page.pageColor, mark, 0.6)
        Accessible.role: Accessible.Button
        Accessible.name: label

        Text {
            id: chipText
            anchors.centerIn: parent
            text: parent.label
            color: page.inkColor
            font.family: "iA Writer Mono S"
            font.pixelSize: page.scaled(12)
        }
        MouseArea {
            id: chipHit
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: atField.text = parent.target
        }
    }

    GridLayout {
        anchors.fill: parent
        columns: page.stacked ? 1 : 2
        columnSpacing: page.scaled(14)
        rowSpacing: page.scaled(12)

        // The results can run longer than the window, so they scroll, with
        // a bar that shows there is more below.
        Flickable {
            id: sideScroll
            readonly property bool scrolls: contentHeight > height + 1
            Layout.preferredWidth: page.stacked ? -1 : Math.max(page.scaled(260), page.width * 0.32)
            Layout.maximumWidth: page.stacked ? Number.POSITIVE_INFINITY : page.scaled(380)
            Layout.fillWidth: page.stacked
            Layout.fillHeight: !page.stacked
            Layout.preferredHeight: page.stacked ? Math.min(side.implicitHeight, page.height * 0.55) : -1
            contentHeight: side.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                policy: sideScroll.scrolls ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                contentItem: Rectangle {
                    implicitWidth: page.scaled(4)
                    radius: width / 2
                    color: page.mixColors(page.pageColor, page.inkColor, parent.pressed ? 0.5 : 0.3)
                }
                background: null
            }

            ColumnLayout {
                id: side
                width: parent.width - (sideScroll.scrolls ? page.scaled(12) : 0)
                spacing: page.scaled(12)

                ExpressionField {
                    id: functionField
                    Layout.fillWidth: true
                    label: qsTr("Function f(x) or equation")
                    text: "x^3 - 3x"
                    placeholder: "cos x = x"
                    error: page.analysis.ok || text.trim() === "" ? "" : page.analysis.error
                    pageColor: page.pageColor
                    inkColor: page.inkColor
                    accentColor: page.accentColor
                    swatch: page.accentColor
                    fontPixelSize: page.scaled(15)
                    onTextChanged: debounce.restart()
                    onAccepted: page.recalculate()
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: page.scaled(10)

                    ExpressionField {
                        id: fromField
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        label: qsTr("From")
                        text: "-10"
                        placeholder: "-10"
                        pageColor: page.pageColor
                        inkColor: page.inkColor
                        accentColor: page.accentColor
                        fontPixelSize: page.scaled(15)
                        onTextChanged: debounce.restart()
                        onAccepted: toField.input.forceActiveFocus()
                    }
                    ExpressionField {
                        id: toField
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        label: qsTr("To")
                        text: "10"
                        placeholder: "10"
                        pageColor: page.pageColor
                        inkColor: page.inkColor
                        accentColor: page.accentColor
                        fontPixelSize: page.scaled(15)
                        onTextChanged: debounce.restart()
                        onAccepted: atField.input.forceActiveFocus()
                    }
                }

                Card {
                    title: page.analysis.ok
                        ? qsTr("Roots: f(x) = 0") + (page.analysis.roots.length > 0
                              ? "  (" + page.analysis.roots.length + (page.analysis.truncated ? "+" : "") + ")" : "")
                        : qsTr("Roots: f(x) = 0")

                    Text {
                        width: parent.width
                        visible: !page.analysis.ok || page.analysis.roots.length === 0
                        wrapMode: Text.Wrap
                        text: page.analysis.ok ? qsTr("None in this range") : (page.analysis.error || "—")
                        color: page.analysis.ok ? page.mixColors(page.pageColor, page.inkColor, 0.6) : "#e06c75"
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(13)
                    }
                    Flow {
                        width: parent.width
                        spacing: page.scaled(6)
                        visible: page.analysis.ok && page.analysis.roots.length > 0
                        Repeater {
                            model: page.analysis.ok ? page.analysis.roots : []
                            Chip {
                                label: "x = " + modelData.text
                                target: modelData.exact
                                mark: page.rootColor
                            }
                        }
                    }
                }

                Card {
                    title: qsTr("Minima and maxima")
                    visible: page.analysis.ok

                    Text {
                        width: parent.width
                        visible: page.analysis.ok && page.analysis.extrema.length === 0
                        text: qsTr("None in this range")
                        color: page.mixColors(page.pageColor, page.inkColor, 0.6)
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(13)
                    }
                    Flow {
                        width: parent.width
                        spacing: page.scaled(6)
                        Repeater {
                            model: page.analysis.ok ? page.analysis.extrema : []
                            Chip {
                                label: (modelData.maximum ? qsTr("max") : qsTr("min"))
                                       + " (" + modelData.xText + ", " + modelData.yText + ")"
                                target: String(modelData.x)
                                mark: page.turnColor
                            }
                        }
                    }
                }

                ExpressionField {
                    id: atField
                    Layout.fillWidth: true
                    label: qsTr("Derivative at x =")
                    text: "2"
                    placeholder: "pi/4"
                    error: page.slope.ok || text.trim() === "" || !page.analysis.ok ? "" : page.slope.error
                    pageColor: page.pageColor
                    inkColor: page.inkColor
                    accentColor: page.accentColor
                    swatch: page.secondColor
                    fontPixelSize: page.scaled(15)
                    onTextChanged: debounce.restart()
                    onAccepted: page.recalculate()
                }

                Card {
                    visible: page.slope.ok
                    title: qsTr("At x = %1").arg(page.slope.xText || "")

                    Repeater {
                        model: [
                            { name: "f(x)", value: page.slope.yText },
                            { name: "f′(x)", value: page.slope.slopeText },
                            { name: "f″(x)", value: page.slope.curvatureText }
                        ]
                        Item {
                            width: parent.width
                            height: valueText.implicitHeight
                            Text {
                                anchors.left: parent.left
                                anchors.baseline: valueText.baseline
                                text: modelData.name + " ="
                                color: page.mixColors(page.pageColor, page.inkColor, 0.6)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(13)
                            }
                            Text {
                                id: valueText
                                anchors.right: parent.right
                                width: parent.width * 0.62
                                horizontalAlignment: Text.AlignRight
                                text: modelData.value || "—"
                                color: page.inkColor
                                fontSizeMode: Text.HorizontalFit
                                minimumPixelSize: page.scaled(11)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(19)
                            }
                        }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: page.slope.slopeText === "0"
                            ? qsTr("Flat here: a turning point or a pause.")
                            : qsTr("The dashed line on the plot is the tangent.")
                        color: page.mixColors(page.pageColor, page.inkColor, 0.45)
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(11)
                    }
                }

                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("Click a root or turning point to take the derivative there. Try sin(x) = 0.5, e^x = 3x, or x^4 - 4x^2.")
                    color: page.mixColors(page.pageColor, page.inkColor, 0.45)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(11)
                }
            }
        }

        GraphCanvas {
            id: plot
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: page.scaled(160)
            functions: page.slope.ok && page.slope.tangent !== undefined
                ? [page.analysis.function || functionField.text, page.slope.tangent]
                : [page.analysis.function || functionField.text]
            colors: [page.accentColor, page.secondColor]
            markers: page.markers
            dashedCurve: 1
            pageColor: page.pageColor
            inkColor: page.inkColor
            fontPixelSize: page.scaled(11)
        }
    }
}
