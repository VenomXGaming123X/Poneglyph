import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Window {
    id: win
    required property var bridge
    title: "Poneglyph Trading"
    visible: false
    width: 900; height: 640
    readonly property var t: bridge.theme
    readonly property color bg: t.bg ?? "#0f171b"
    readonly property color side: t.side ?? "#152025"
    readonly property color ctl: t.ctl ?? "#1e2d33"
    readonly property color accent: t.accent ?? "#7db4bd"
    readonly property color ink: t.text ?? "#d9dee5"
    readonly property color dim: t.dim ?? "#8f99a6"
    readonly property color onAccent: t.onAccent ?? "#0b1014"
    readonly property color glow: "#6fc2bc"
    color: bg
    property int pendingId: 0
    property string pendingText: ""

    component Ink: Text { color: win.ink; font.family: "Segoe UI Variable Text"; font.pixelSize: 14 }
    component Btn: Button {
        id: b
        property bool drop: false
        property bool strong: false
        implicitHeight: 50; implicitWidth: 100; leftPadding: 14; rightPadding: 14
        contentItem: RowLayout {
            Ink { text: b.text; Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; font.bold: b.strong; color: b.strong ? win.onAccent : win.ink; opacity: b.enabled ? 1 : 0.45; horizontalAlignment: b.drop ? Text.AlignLeft : Text.AlignHCenter }
            Ink { visible: b.drop; text: "\u2304"; color: win.dim }
        }
        background: Rectangle {
            radius: 9; color: b.strong ? win.accent : win.ctl
            border.width: 1; border.color: b.hovered ? win.glow : "#14ffffff"
            Behavior on border.color { ColorAnimation { duration: 120 } }
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent; anchors.margins: 16
        contentHeight: page.implicitHeight; clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        ColumnLayout {
            id: page
            width: flick.width - 10
            spacing: 10
            GridLayout {
                Layout.fillWidth: true
                columns: Math.max(1, Math.floor(page.width / 300)); columnSpacing: 10; rowSpacing: 10
                uniformCellWidths: true
                Repeater {
                    model: (win.bridge.view.buttons ?? []).length
                    Loader {
                        required property int index
                        readonly property var entry: (win.bridge.view.buttons ?? [])[index] ?? ({ kind: "button", text: "" })
                        Layout.fillWidth: true
                        sourceComponent: buttonView
                    }
                }
            }
            Repeater {
                model: (win.bridge.view.tables ?? []).length
                Loader {
                    required property int index
                    readonly property var entry: (win.bridge.view.tables ?? [])[index] ?? ({ table: ({}) })
                    Layout.fillWidth: true
                    sourceComponent: tableView
                }
            }
            Repeater {
                model: (win.bridge.view.infos ?? []).length
                Loader {
                    required property int index
                    readonly property var entry: (win.bridge.view.infos ?? [])[index] ?? ({ text: "" })
                    Layout.fillWidth: true
                    sourceComponent: infoView
                }
            }
        }
    }

    Component {
        id: buttonView
        Btn {
            readonly property var entry: parent ? parent.entry : ({ kind: "button", text: "", table: ({}) })
            text: entry.text ?? ""; enabled: entry.enabled !== false; drop: entry.kind === "drop"
            strong: entry.text === "START BOT" || entry.text === "STOP BOT"
            onClicked: {
                if (text.indexOf("CLOSE") === 0) { win.pendingId = entry.id; win.pendingText = text; confirm.open() }
                else win.bridge.press(entry.id, drop)
            }
        }
    }
    Component {
        id: infoView
        Rectangle {
            readonly property var entry: parent ? parent.entry : ({ kind: "button", text: "", table: ({}) })
            implicitHeight: body.implicitHeight + 28; radius: 13; color: win.side; border.color: "#10ffffff"
            TextEdit {
                id: body
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
                text: (parent && parent.entry ? parent.entry.text ?? "" : "").replace(/\r/g, ""); readOnly: true; selectByMouse: true; wrapMode: TextEdit.Wrap
                color: win.ink; font.family: "Segoe UI Variable Text"; font.pixelSize: 14
            }
        }
    }
    Component {
        id: tableView
        Rectangle {
            id: box
            readonly property var entry: parent ? parent.entry : ({ kind: "button", text: "", table: ({}) })
            readonly property var head: (entry.table ?? ({})).head ?? []
            readonly property var lines: (entry.table ?? ({})).rows ?? []
            implicitHeight: 46 + Math.min(lines.length, 14) * 28; radius: 13; color: win.side; border.color: "#10ffffff"
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 4
                RowLayout {
                    Repeater { model: box.head; Ink { required property string modelData; text: modelData; color: win.accent; font.bold: true; Layout.fillWidth: true; Layout.preferredWidth: 1; elide: Text.ElideRight } }
                }
                ListView {
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true; model: box.lines.length
                    delegate: Rectangle {
                        id: rowBox
                        required property int index
                        readonly property var row: box.lines[index] ?? ({ cells: [], selected: false })
                        width: ListView.view.width; height: 28; radius: 6; color: row.selected ? win.ctl : "transparent"
                        RowLayout {
                            anchors.fill: parent
                            Repeater { model: rowBox.row.cells; Ink { required property string modelData; text: modelData; Layout.fillWidth: true; Layout.preferredWidth: 1; elide: Text.ElideRight } }
                        }
                        TapHandler { onTapped: win.bridge.selectRow(box.entry.id, rowBox.index, !rowBox.row.selected) }
                    }
                }
            }
        }
    }

    Popup {
        id: confirm
        anchors.centerIn: parent; modal: true; width: 420; padding: 20
        Overlay.modal: Rectangle { color: "#99000000" }
        background: Rectangle { radius: 14; color: win.side; border.color: win.accent }
        contentItem: ColumnLayout {
            spacing: 14
            Ink { text: "Please confirm"; font.bold: true; font.pixelSize: 17 }
            Ink { text: win.pendingText + "?"; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                Btn { text: "No"; onClicked: confirm.close() }
                Btn { text: "Yes"; strong: true; onClicked: { confirm.close(); win.bridge.press(win.pendingId, false) } }
            }
        }
    }
}
