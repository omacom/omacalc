import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Converts one value into every unit of a kind at once: type 5 in miles
// and read kilometres, metres, feet and the rest together. Clicking a row
// copies its number; ⇄ makes that unit the one being typed in.
Item {
    id: page

    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property real uiScale: 1

    property string category: "length"
    property string fromUnit: "m"
    property string copiedUnit: ""

    readonly property var categoryList: unitConverter.categories()
    readonly property var unitList: unitConverter.units(category)
    readonly property var result: unitConverter.convert(category, fromUnit, valueField.text)

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }
    function scaled(pixels) { return Math.max(1, Math.round(pixels * uiScale)); }
    function focusEntry() { valueField.input.forceActiveFocus(); }

    function indexOfId(list, id) {
        for (let i = 0; i < list.length; ++i) {
            if (list[i].id === id)
                return i;
        }
        return 0;
    }

    function setCategory(id) {
        if (id === category)
            return;
        category = id;
        // Start from the kind's first everyday unit rather than a random one.
        const defaults = { length: "m", mass: "kg", temperature: "c", area: "m2", volume: "l",
                           speed: "kmh", time: "s", data: "mb", energy: "j", power: "w",
                           pressure: "bar", angle: "deg" };
        fromUnit = defaults[id] || unitList[0].id;
    }

    // Keeps the quantity: 5 km made the source in metres reads 5000 m.
    function useAsSource(row) {
        valueField.text = row.plain;
        fromUnit = row.id;
        focusEntry();
    }

    Settings {
        category: "units"
        property alias unitCategory: page.category
        property alias fromUnit: page.fromUnit
        property alias value: valueField.text
    }

    // A ComboBox sets its own index when picked from, which ends a binding,
    // so both are set from the page's state whenever it changes.
    function syncBoxes() {
        categoryBox.currentIndex = indexOfId(categoryList, category);
        unitBox.currentIndex = indexOfId(unitList, fromUnit);
    }
    onCategoryChanged: Qt.callLater(syncBoxes)
    onFromUnitChanged: Qt.callLater(syncBoxes)
    Component.onCompleted: Qt.callLater(syncBoxes)

    Timer {
        id: copiedReset
        interval: 1200
        onTriggered: page.copiedUnit = ""
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: page.scaled(10)

        ComboBox {
            id: categoryBox
            Layout.fillWidth: true
            model: page.categoryList
            topInset: 0
            bottomInset: 0
            Layout.preferredHeight: Math.round(page.scaled(18) * 2.2)
            textRole: "name"
            valueRole: "id"
            font.family: "iA Writer Mono S"
            font.pixelSize: page.scaled(15)
            onActivated: page.setCategory(currentValue)
            Accessible.name: qsTr("Kind of unit")
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: page.scaled(8)

            ExpressionField {
                id: valueField
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBottom
                text: "1"
                placeholder: "1"
                error: text.trim() !== "" && !page.result.ok ? (page.result.error || "") : ""
                pageColor: page.pageColor
                inkColor: page.inkColor
                accentColor: page.accentColor
                fontPixelSize: page.scaled(18)
                Keys.onEscapePressed: text = ""
            }

            ComboBox {
                id: unitBox
                Layout.preferredWidth: Math.max(page.scaled(120), page.width * 0.38)
                Layout.alignment: Qt.AlignTop
                Layout.preferredHeight: Math.round(page.scaled(18) * 2.2)
                topInset: 0
                bottomInset: 0
                model: page.unitList
                textRole: "name"
                valueRole: "id"
                font.family: "iA Writer Mono S"
                font.pixelSize: page.scaled(14)
                onActivated: page.fromUnit = currentValue
                Accessible.name: qsTr("Unit")
                displayText: currentIndex >= 0 && page.unitList[currentIndex]
                    ? page.unitList[currentIndex].symbol : ""
            }
        }

        ListView {
            id: rows
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: page.scaled(2)
            model: page.result.ok ? page.result.rows : []
            boundsBehavior: Flickable.StopAtBounds

            delegate: Rectangle {
                readonly property bool source: modelData.id === page.fromUnit
                width: rows.width
                height: page.scaled(44)
                radius: Math.min(8, height * 0.2)
                color: source ? page.mixColors(page.pageColor, page.accentColor, 0.16)
                              : (rowHit.containsMouse ? page.mixColors(page.pageColor, page.inkColor, 0.07)
                                                      : "transparent")

                Text {
                    id: nameText
                    anchors.left: parent.left
                    anchors.leftMargin: page.scaled(10)
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width * 0.38
                    text: page.copiedUnit === modelData.id ? qsTr("Copied") : modelData.name
                    elide: Text.ElideRight
                    color: page.copiedUnit === modelData.id ? page.accentColor
                                                            : page.mixColors(page.pageColor, page.inkColor, 0.6)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(12)
                }

                Text {
                    anchors.left: nameText.right
                    anchors.right: swapButton.left
                    anchors.rightMargin: page.scaled(8)
                    anchors.verticalCenter: parent.verticalCenter
                    horizontalAlignment: Text.AlignRight
                    text: modelData.text + " " + modelData.symbol
                    color: page.inkColor
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: page.scaled(10)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(17)
                    font.bold: parent.source
                }

                MouseArea {
                    id: rowHit
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        unitConverter.copyText(modelData.plain);
                        page.copiedUnit = modelData.id;
                        copiedReset.restart();
                    }
                }

                Rectangle {
                    id: swapButton
                    anchors.right: parent.right
                    anchors.rightMargin: page.scaled(6)
                    anchors.verticalCenter: parent.verticalCenter
                    width: page.scaled(30)
                    height: width
                    radius: width / 2
                    visible: !parent.source
                    opacity: rowHit.containsMouse || swapHit.containsMouse ? 1 : 0.35
                    color: swapHit.containsMouse ? page.mixColors(page.pageColor, page.inkColor, 0.14) : "transparent"
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Type in %1").arg(modelData.name)

                    Text {
                        anchors.centerIn: parent
                        text: "⇄"
                        color: page.inkColor
                        font.pixelSize: page.scaled(15)
                    }
                    MouseArea {
                        id: swapHit
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.useAsSource(modelData)
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: qsTr("Click a row to copy its number, or ⇄ to type in that unit. The value can be a sum, like 6 * 12 + 3.")
            color: page.mixColors(page.pageColor, page.inkColor, 0.45)
            font.family: "iA Writer Mono S"
            font.pixelSize: page.scaled(11)
        }
    }
}
