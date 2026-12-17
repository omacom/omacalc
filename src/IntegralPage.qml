import QtQuick
import QtQuick.Layouts

// A definite integral ∫ f(x) dx from a to b, worked out as you type and
// drawn as the shaded area under the curve.
Item {
    id: page

    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property real uiScale: 1

    property var result: ({ ok: false, error: "" })
    readonly property string antiderivative: result.antiderivative || ""
    // F(x) is drawn dashed in a tint between the ink and the accent, so it
    // reads as related to f(x) but not the same curve.
    readonly property color antiderivativeColor: mixColors(inkColor, accentColor, 0.35)

    // The parser's text made easier to read; the curve is drawn from the
    // original, so this only has to look right.
    function pretty(text) {
        return text.replace(/sqrt/g, "√").replace(/pi/g, "π").replace(/ - /g, " − ")
                   .replace(/^-/, "−").replace(/\(-/g, "(−");
    }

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
        result = mathTools.integrate(functionField.text, fromField.text, toField.text);
        if (result.from !== undefined) {
            plot.shadeFrom = result.from;
            plot.shadeTo = result.to;
        }
        plot.graph.showRange(plot.shadeFrom, plot.shadeTo);
    }

    // Integrating takes a moment for hard functions, so wait for a pause in
    // typing rather than redoing it on every key.
    Timer {
        id: debounce
        interval: 160
        onTriggered: page.recalculate()
    }

    Component.onCompleted: Qt.callLater(recalculate)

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
            spacing: page.scaled(12)

            ExpressionField {
                id: functionField
                Layout.fillWidth: true
                label: qsTr("Function f(x)")
                text: "sin(x)"
                placeholder: "x^2"
                error: page.result.ok || text.trim() === "" ? "" : (mathTools.checkFunction(text) )
                pageColor: page.pageColor
                inkColor: page.inkColor
                accentColor: page.accentColor
                swatch: page.accentColor
                fontPixelSize: page.scaled(15)
                onTextChanged: debounce.restart()
                onAccepted: fromField.input.forceActiveFocus()
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: page.scaled(10)

                ExpressionField {
                    id: fromField
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    label: qsTr("From a")
                    text: "0"
                    placeholder: "0"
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
                    label: qsTr("To b")
                    text: "pi"
                    placeholder: "pi"
                    pageColor: page.pageColor
                    inkColor: page.inkColor
                    accentColor: page.accentColor
                    fontPixelSize: page.scaled(15)
                    onTextChanged: debounce.restart()
                    onAccepted: page.recalculate()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: page.scaled(6)
                implicitHeight: resultColumn.implicitHeight + page.scaled(24)
                radius: Math.min(10, height * 0.1)
                color: page.mixColors(page.pageColor, page.inkColor, 0.05)
                border.width: 1
                border.color: page.mixColors(page.pageColor, page.inkColor, 0.14)

                Column {
                    id: resultColumn
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: page.scaled(14)
                    spacing: page.scaled(6)

                    Text {
                        width: parent.width
                        text: "∫ " + (fromField.text || "a") + " → " + (toField.text || "b")
                              + "  (" + (functionField.text || "f(x)") + ") dx"
                        elide: Text.ElideRight
                        color: page.mixColors(page.pageColor, page.inkColor, 0.5)
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(13)
                    }
                    Text {
                        width: parent.width
                        text: page.result.ok ? "= " + page.result.text : (page.result.error || "—")
                        color: page.result.ok ? page.inkColor : "#e06c75"
                        wrapMode: page.result.ok ? Text.NoWrap : Text.Wrap
                        fontSizeMode: page.result.ok ? Text.HorizontalFit : Text.FixedSize
                        minimumPixelSize: page.scaled(14)
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.result.ok ? page.scaled(34) : page.scaled(14)
                    }
                    Text {
                        width: parent.width
                        visible: page.antiderivative !== ""
                        topPadding: page.scaled(4)
                        wrapMode: Text.Wrap
                        text: "F(x) = " + page.pretty(page.antiderivative) + " + C"
                        color: page.antiderivativeColor
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(14)
                    }
                    Text {
                        width: parent.width
                        visible: page.antiderivative === "" && functionField.text.trim() !== ""
                                 && functionField.error === ""
                        wrapMode: Text.Wrap
                        text: qsTr("No antiderivative in elementary functions found, so the value above is worked out numerically.")
                        color: page.mixColors(page.pageColor, page.inkColor, 0.45)
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(11)
                    }
                    Text {
                        width: parent.width
                        visible: page.result.ok
                        wrapMode: Text.Wrap
                        text: page.result.converged
                            ? qsTr("Accurate to about ±%1").arg(Number(page.result.errorEstimate).toExponential(1))
                            : qsTr("May be inaccurate: the function is hard to integrate in this range")
                        color: page.result.converged
                            ? page.mixColors(page.pageColor, page.inkColor, 0.45) : "#e5c07b"
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(11)
                    }
                }
            }

            Item { Layout.fillHeight: true; visible: !page.stacked }

            Text {
                visible: !page.stacked
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Limits can be expressions like pi/2, or inf and -inf for improper integrals. Try e^(-x^2) from -inf to inf.")
                color: page.mixColors(page.pageColor, page.inkColor, 0.45)
                font.family: "iA Writer Mono S"
                font.pixelSize: page.scaled(11)
            }
        }

        GraphCanvas {
            id: plot
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: page.scaled(160)
            functions: page.antiderivative !== "" ? [functionField.text, page.antiderivative]
                                                  : [functionField.text]
            colors: [page.accentColor, page.antiderivativeColor]
            dashedCurve: 1
            shadeEnabled: page.result.ok
            pageColor: page.pageColor
            inkColor: page.inkColor
            fontPixelSize: page.scaled(11)
        }
    }
}
