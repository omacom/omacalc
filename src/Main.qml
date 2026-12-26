import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: win
    width: 400
    height: 568
    minimumWidth: 300
    minimumHeight: 430
    visible: false
    title: qsTr("Calculator")

    readonly property bool darkMode: backend.darkMode
    readonly property color pageColor: backend.themeBackground
    readonly property color inkColor: backend.themeForeground
    // Every hardcoded size in the interface is expressed at the 400 × 568
    // design size; resizing the window scales the whole face with it. The
    // launch size below already includes the desktop text scale. A scale
    // change while the window is open waits until the next launch.
    readonly property real uiScale: Math.min(width / 400, height / 568)

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }
    readonly property color mutedColor: mixColors(pageColor, inkColor, 0.5)

    function scaledSize(pixels) {
        return Math.max(1, Math.round(pixels * uiScale));
    }

    Material.theme: darkMode ? Material.Dark : Material.Light
    Material.accent: backend.themeAccent
    color: pageColor

    Shortcut {
        sequences: ["Ctrl+C", "Meta+C"]
        context: Qt.ApplicationShortcut
        enabled: win.mode === 0
        onActivated: backend.copyResult()
    }

    Shortcut {
        sequences: ["Ctrl+V", "Meta+V"]
        context: Qt.ApplicationShortcut
        enabled: win.mode === 0
        onActivated: backend.pasteNumber()
    }

    // Which face is showing: 0 Standard, 1 Scientific, 2 Graphing,
    // 3 Integral, 4 Solver, 5 Units, 6 Programmer.
    property int mode: 0
    readonly property int modeCount: 7
    function isWide(face) { return face >= 2 && face <= 4; }
    // Each face's comfortable size, as a multiple of the Standard keypad's:
    // the plots want room beside their inputs, and the busier keypads want
    // more height.
    function sizeFactors(face) {
        if (isWide(face)) return { w: 2.4, h: 1.2 };
        if (face === 1) return { w: 1.1, h: 1.2 };
        if (face === 5) return { w: 1.05, h: 1.15 };
        if (face === 6) return { w: 1.1, h: 1.28 };
        return { w: 1, h: 1 };
    }
    readonly property var curveColors: [backend.themeAccent, "#e5737f", "#7fc8a9",
                                    "#6fa8dc", "#c792ea", "#e0b36c"]

    function setMode(next) {
        if (next === mode)
            return;
        const size = backend.defaultWindowSize();
        const factors = sizeFactors(next);
        // Never larger than the screen, less a margin for the bar and gaps.
        const target = {
            w: Math.min(Math.round(size.width * factors.w), Math.round(Screen.desktopAvailableWidth * 0.94)),
            h: Math.min(Math.round(size.height * factors.h), Math.round(Screen.desktopAvailableHeight * 0.92))
        };
        // Grow whenever the face needs more room than the window has; shrink
        // only when leaving a plot for a keypad, so a size the user picked
        // survives switching back and forth.
        let w = width, h = height;
        if (w < target.w * 0.95) w = target.w;
        if (h < target.h * 0.95) h = target.h;
        if (!isWide(next) && isWide(mode) && w > target.w * 1.4) {
            w = target.w;
            h = target.h;
        }
        if (w !== width || h !== height) {
            width = w;
            height = h;
            // A compositor may ignore the window's own resize, as Hyprland
            // does for a floating window, so ask it too.
            backend.requestWindowSize(w, h);
        }
        mode = next;
        Qt.callLater(function() {
            if (mode === 0) face.forceActiveFocus();
            else if (mode === 1) scientificPage.focusEntry();
            else if (mode === 2) graphPage.focusEntry();
            else if (mode === 3) integralPage.focusEntry();
            else if (mode === 4) solverPage.focusEntry();
            else if (mode === 5) unitsPage.focusEntry();
            else programmerPage.focusEntry();
        });
    }

    Shortcut { sequence: "Ctrl+1"; context: Qt.ApplicationShortcut; onActivated: win.setMode(0) }
    Shortcut { sequence: "Ctrl+2"; context: Qt.ApplicationShortcut; onActivated: win.setMode(1) }
    Shortcut { sequence: "Ctrl+3"; context: Qt.ApplicationShortcut; onActivated: win.setMode(2) }
    Shortcut { sequence: "Ctrl+4"; context: Qt.ApplicationShortcut; onActivated: win.setMode(3) }
    Shortcut { sequence: "Ctrl+5"; context: Qt.ApplicationShortcut; onActivated: win.setMode(4) }
    Shortcut { sequence: "Ctrl+6"; context: Qt.ApplicationShortcut; onActivated: win.setMode(5) }
    Shortcut { sequence: "Ctrl+7"; context: Qt.ApplicationShortcut; onActivated: win.setMode(6) }
    // Ctrl+Tab steps through the modes, as through tabs in a browser.
    Shortcut { sequence: "Ctrl+Tab"; context: Qt.ApplicationShortcut; onActivated: win.setMode((win.mode + 1) % win.modeCount) }
    Shortcut { sequence: "Ctrl+Shift+Tab"; context: Qt.ApplicationShortcut; onActivated: win.setMode((win.mode + win.modeCount - 1) % win.modeCount) }

    ModeBar {
        id: modeBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 10
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        current: win.mode
        labels: [qsTr("Standard"), qsTr("Scientific"), qsTr("Graphing"), qsTr("Integral"),
                 qsTr("Solver"), qsTr("Units"), qsTr("Programmer")]
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        fontPixelSize: Math.max(11, Math.min(14, Math.round(win.width / 34)))
        onSelected: function(index) { win.setMode(index); }
    }

    readonly property real pageScale: Math.max(0.8, Math.min(1.4, Math.min(width / 900, height / 600) * 1.15))

    ScientificPage {
        id: scientificPage
        visible: win.mode === 1
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: Math.max(0.8, Math.min(1.6, Math.min(win.width / 420, win.height / 640)))
    }

    GraphPage {
        id: graphPage
        visible: win.mode === 2
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        curveColors: win.curveColors
        uiScale: win.pageScale
    }

    IntegralPage {
        id: integralPage
        visible: win.mode === 3
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: win.pageScale
    }

    SolverPage {
        id: solverPage
        visible: win.mode === 4
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        secondColor: win.curveColors[1]
        uiScale: win.pageScale
    }

    UnitsPage {
        id: unitsPage
        visible: win.mode === 5
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: Math.max(0.8, Math.min(1.6, Math.min(win.width / 420, win.height / 640)))
    }

    ProgrammerPage {
        id: programmerPage
        visible: win.mode === 6
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: Math.max(0.8, Math.min(1.6, Math.min(win.width / 420, win.height / 700)))
    }

    Shortcut {
        sequence: "Ctrl+Q"
        context: Qt.ApplicationShortcut
        onActivated: win.close()
    }

    Item {
        id: face
        visible: win.mode === 0
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: win.scaledSize(20)
        anchors.topMargin: win.scaledSize(12)
        focus: true

        // The numpad without NumLock sends navigation keys. A calculator has no
        // use for those, and a compositor can hand a freshly focused window a
        // keymap that drops NumLock, so read the numpad as digits either way.
        readonly property var numpadKeys: ({
            [Qt.Key_Insert]: "0", [Qt.Key_End]: "1", [Qt.Key_Down]: "2",
            [Qt.Key_PageDown]: "3", [Qt.Key_Left]: "4", [Qt.Key_Clear]: "5",
            [Qt.Key_Right]: "6", [Qt.Key_Home]: "7", [Qt.Key_Up]: "8",
            [Qt.Key_PageUp]: "9", [Qt.Key_Delete]: "."
        })

        Keys.onPressed: function(event) {
            if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
                return;

            if ((event.modifiers & Qt.KeypadModifier) && event.key in numpadKeys) {
                backend.pressKey(numpadKeys[event.key]);
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                    || event.text === "=") {
                backend.pressKey("=");
            } else if (event.key === Qt.Key_Backspace) {
                backend.pressKey("backspace");
            } else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Delete) {
                backend.pressKey("clear");
            } else if (event.text === "," || event.text === "." || event.text === backend.decimalPoint) {
                backend.pressKey(".");
            } else if (event.text === "s" || event.text === "S") {
                backend.pressKey("sign");
            } else if (event.text === "c" || event.text === "C") {
                backend.pressKey("clear");
            } else if (event.text === "x" || event.text === "X") {
                backend.pressKey("*");
            } else if (/^[0-9+\-*/%^]$/.test(event.text)) {
                backend.pressKey(event.text);
            } else {
                return;
            }
            event.accepted = true;
        }

        Item {
            id: displayArea
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: divider.top
            anchors.leftMargin: win.scaledSize(8)
            anchors.rightMargin: win.scaledSize(8)
            anchors.bottomMargin: win.scaledSize(24)

            Text {
                id: expressionText
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                text: backend.expression
                Accessible.role: Accessible.StaticText
                Accessible.name: text
                Accessible.ignored: text === ""
                color: win.mutedColor
                elide: Text.ElideLeft
                font.family: "iA Writer Mono S"
                font.pixelSize: win.scaledSize(21)
            }

            Text {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                horizontalAlignment: Text.AlignRight
                verticalAlignment: Text.AlignBottom
                text: backend.display
                Accessible.role: Accessible.StaticText
                Accessible.name: text
                color: win.inkColor
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: win.scaledSize(22)
                font.family: "iA Writer Mono S"
                font.pixelSize: win.scaledSize(76)
            }
        }

        Rectangle {
            id: divider
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: keypad.top
            anchors.bottomMargin: win.scaledSize(22)
            height: 1
            color: win.mixColors(win.pageColor, win.inkColor, 0.16)
        }

        GridLayout {
            id: keypad
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: Math.round(parent.height * 0.68)
            columns: 4
            rowSpacing: win.scaledSize(12)
            columnSpacing: win.scaledSize(12)

            Repeater {
                model: [
                    { label: "AC", key: "clear", kind: "number" },
                    { label: "±", key: "sign", kind: "number" },
                    { label: "%", key: "%", kind: "number" },
                    { label: "÷", key: "÷", kind: "operator" },
                    { label: "7", key: "7", kind: "number" },
                    { label: "8", key: "8", kind: "number" },
                    { label: "9", key: "9", kind: "number" },
                    { label: "×", key: "×", kind: "operator" },
                    { label: "4", key: "4", kind: "number" },
                    { label: "5", key: "5", kind: "number" },
                    { label: "6", key: "6", kind: "number" },
                    { label: "−", key: "-", kind: "operator" },
                    { label: "1", key: "1", kind: "number" },
                    { label: "2", key: "2", kind: "number" },
                    { label: "3", key: "3", kind: "number" },
                    { label: "+", key: "+", kind: "operator" },
                    { label: "0", key: "0", kind: "number" },
                    { label: backend.decimalPoint, key: ".", kind: "number" },
                    { label: "", key: "backspace", kind: "number", icon: "backspace" },
                    { label: "=", key: "=", kind: "equals" }
                ]

                CalcButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    label: modelData.label
                    keyValue: modelData.key
                    kind: modelData.kind
                    iconName: modelData.icon === undefined ? "" : modelData.icon
                    pageColor: win.pageColor
                    inkColor: win.inkColor
                    onActivated: backend.pressKey(keyValue)
                }
            }
        }
    }

    Component.onCompleted: {
        // Chosen once. Hyprland reports a normal float as maximized, so a
        // saved rectangle was the tiled size and the next launch filled the
        // screen. Position stays with the compositor.
        var size = backend.defaultWindowSize();
        width = size.width;
        height = size.height;
        visible = true;
    }
}
