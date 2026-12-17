import QtQuick
import Omacalc 1.0

// The plot with its mouse handling: drag to pan, wheel to zoom around the
// pointer, hover to read values, plus zoom buttons for trackpad-less use.
Rectangle {
    id: canvas

    property alias functions: graph.functions
    property alias colors: graph.colors
    property alias shadeEnabled: graph.shadeEnabled
    property alias shadeFrom: graph.shadeFrom
    property alias shadeTo: graph.shadeTo
    property alias markers: graph.markers
    property alias dashedCurve: graph.dashedCurve
    property alias graph: graph
    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property int fontPixelSize: 12

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }

    color: pageColor
    border.width: 1
    border.color: mixColors(pageColor, inkColor, 0.16)
    radius: 8
    clip: true

    GraphView {
        id: graph
        anchors.fill: parent
        anchors.margins: 1
        backgroundColor: canvas.pageColor
        inkColor: canvas.inkColor
        fontPixelSize: canvas.fontPixelSize
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.CrossCursor
        property point last

        onPressed: function(mouse) { last = Qt.point(mouse.x, mouse.y); }
        onPositionChanged: function(mouse) {
            if (pressed) {
                graph.pan(mouse.x - last.x, mouse.y - last.y);
                last = Qt.point(mouse.x, mouse.y);
            }
            graph.hoverPoint = Qt.point(mouse.x, mouse.y);
        }
        onContainsMouseChanged: graph.hovering = containsMouse
        onDoubleClicked: graph.resetView()
        onWheel: function(wheel) {
            const steps = wheel.angleDelta.y / 120;
            graph.zoomAt(Math.pow(0.85, steps), wheel.x, wheel.y);
        }
    }

    PinchHandler {
        target: null
        property real previous: 1
        onActiveChanged: previous = 1
        onActiveScaleChanged: {
            graph.zoomAt(previous / activeScale, centroid.position.x, centroid.position.y);
            previous = activeScale;
        }
    }

    Column {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 10
        spacing: 6

        Repeater {
            model: [
                { label: "+", tip: qsTr("Zoom in"), action: function() { graph.zoom(0.7); } },
                { label: "−", tip: qsTr("Zoom out"), action: function() { graph.zoom(1 / 0.7); } },
                { label: "⌂", tip: qsTr("Reset view"), action: function() { graph.resetView(); } }
            ]

            Rectangle {
                width: canvas.fontPixelSize * 2.6
                height: width
                radius: Math.min(8, width * 0.25)
                color: canvas.mixColors(canvas.pageColor, canvas.inkColor,
                                        zoomHit.pressed ? 0.2 : (zoomHit.containsMouse ? 0.13 : 0.08))
                border.width: 1
                border.color: canvas.mixColors(canvas.pageColor, canvas.inkColor, 0.18)
                Accessible.role: Accessible.Button
                Accessible.name: modelData.tip

                Text {
                    anchors.centerIn: parent
                    text: modelData.label
                    color: canvas.inkColor
                    font.family: "iA Writer Mono S"
                    font.pixelSize: canvas.fontPixelSize * 1.4
                }

                MouseArea {
                    id: zoomHit
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: modelData.action()
                }
            }
        }
    }
}
