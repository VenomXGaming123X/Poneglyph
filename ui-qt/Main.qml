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
        implicitHeight: 36; implicitWidth: 60; leftPadding: 10; rightPadding: 8; topPadding: 2; bottomPadding: 2
        contentItem: RowLayout {
            Ink { text: b.text; Layout.fillWidth: true; font.pixelSize: 12; lineHeight: 0.95; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; font.bold: b.strong; color: b.strong ? win.onAccent : win.ink; opacity: b.enabled ? 1 : 0.45; horizontalAlignment: b.drop ? Text.AlignLeft : Text.AlignHCenter }
            Ink { visible: b.drop; text: "\u2304"; color: win.dim }
        }
        background: Rectangle {
            radius: 9; color: b.strong ? win.accent : win.ctl
            border.width: 1; border.color: b.hovered ? win.glow : "#14ffffff"
            Behavior on border.color { ColorAnimation { duration: 120 } }
        }
    }

    readonly property var buttons: bridge.view.buttons ?? []
    readonly property var tables: bridge.view.tables ?? []
    readonly property var infos: bridge.view.infos ?? []
    readonly property var mainKeys: ["Indicators that must agree", "Stop loss distance", "Take profit distance"]
    function isMain(b) { return mainKeys.some(k => b.text.indexOf(k) === 0) }
    readonly property bool strategy: buttons.some(b => isMain(b))
    readonly property var actions: buttons.filter(b => b.kind !== "drop")
    readonly property var top3: strategy ? buttons.filter(b => isMain(b)) : []
    readonly property var bias: buttons.filter(b => b.id === 6119)
    readonly property var gate: buttons.filter(b => b.id === 6120)
    readonly property var override: buttons.filter(b => b.id === 6121)
    readonly property var settings: buttons.filter(b => b.kind === "drop" && !(strategy && isMain(b)) && (b.id < 6119 || b.id > 6121))

    component Group: Rectangle {
        id: group
        property var list: []
        property int cols: 4
        property real cap: 200
        property string title: ""
        readonly property int head: title ? 20 : 0
        visible: list.length > 0
        Layout.fillWidth: true
        implicitHeight: Math.min(grid.implicitHeight + 16 + head, cap)
        Layout.preferredHeight: implicitHeight
        radius: 12; color: win.side; border.color: Qt.alpha(win.accent, 0.28)
        Ink { visible: group.title !== ""; text: group.title; x: 10; y: 6; color: win.accent; font.bold: true; font.pixelSize: 12 }
        Flickable {
            id: area
            anchors.fill: parent; anchors.margins: 8; anchors.topMargin: 8 + group.head
            contentHeight: grid.implicitHeight; clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: area.contentHeight > area.height + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
            GridLayout {
                id: grid
                width: area.width - (area.contentHeight > area.height + 1 ? 12 : 0)
                columns: group.cols; columnSpacing: 6; rowSpacing: 6
                uniformCellWidths: true
                Repeater {
                    model: group.list.length
                    Loader {
                        required property int index
                        readonly property var entry: group.list[index] ?? ({ kind: "button", text: "" })
                        Layout.fillWidth: true
                        sourceComponent: buttonView
                    }
                }
            }
        }
    }

    ColumnLayout {
        id: page
        anchors.fill: parent; anchors.margins: 12
        spacing: 8
        readonly property int wide: width >= 1080 ? 6 : width >= 880 ? 5 : width >= 640 ? 4 : 3
        Group { list: win.top3; cols: 3; cap: 60 }
        Group { list: win.actions; cols: page.wide - 1; cap: page.height * 0.22 }
        Group { list: win.settings; cols: win.strategy || win.settings.length > 12 ? page.wide : Math.max(3, page.wide - 2); cap: page.height * (win.strategy ? 0.66 : 0.45) }
        RowLayout {
            visible: win.bias.length + win.gate.length + win.override.length > 0
            Layout.fillWidth: true; spacing: 8
            Group { title: "Bias"; list: win.bias; cols: 1; cap: 70; Layout.preferredWidth: 1 }
            Group { title: "Support and Resistance"; list: win.gate; cols: 1; cap: 70; Layout.preferredWidth: 1 }
            Group { title: "Override"; list: win.override; cols: 1; cap: 70; Layout.preferredWidth: 1 }
        }
        Repeater {
            model: win.tables.length
            Loader {
                required property int index
                readonly property var entry: win.tables[index] ?? ({ table: ({}) })
                Layout.fillWidth: true; Layout.fillHeight: true
                Layout.preferredHeight: 100; Layout.minimumHeight: 90
                sourceComponent: tableView
            }
        }
        Repeater {
            model: win.infos.length
            Loader {
                required property int index
                readonly property var entry: win.infos[index] ?? ({ text: "" })
                readonly property bool brief: entry.text.split("\n").length < 3 && entry.text.length < 200
                Layout.fillWidth: true; Layout.fillHeight: !brief
                Layout.preferredHeight: brief ? 46 : 100; Layout.minimumHeight: brief ? 40 : 90
                sourceComponent: infoView
            }
        }
        Item { Layout.fillHeight: true; visible: win.tables.length === 0 && win.infos.length === 0 }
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
            id: panel
            readonly property var entry: parent ? parent.entry : ({ text: "" })
            readonly property string source: (entry.text ?? "").replace(/\r/g, "")
            radius: 12; color: win.side; border.color: Qt.alpha(win.accent, 0.28)
            function refill() { const y = scroller.contentY; body.text = source; scroller.contentY = Math.max(0, Math.min(y, body.contentHeight - scroller.height)) }
            onSourceChanged: refill()
            Component.onCompleted: refill()
            Flickable {
                id: scroller
                anchors.fill: parent; anchors.margins: 10
                contentHeight: body.contentHeight; clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: scroller.contentHeight > scroller.height + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                TextEdit {
                    id: body
                    width: scroller.width - 14
                    readOnly: true; selectByMouse: false; wrapMode: TextEdit.Wrap
                    color: win.ink; font.family: "Segoe UI Variable Text"; font.pixelSize: 13
                }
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
            radius: 12; color: win.side; border.color: Qt.alpha(win.accent, 0.28)
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 4
                RowLayout {
                    Repeater { model: box.head; Ink { required property string modelData; required property int index; text: modelData; color: win.accent; font.bold: true; Layout.fillWidth: true; Layout.preferredWidth: index === 0 ? 0.4 : 1; elide: Text.ElideRight } }
                }
                ListView {
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true; model: box.lines.length
                    id: list
                    property real keep: 0
                    boundsBehavior: Flickable.StopAtBounds
                    onContentYChanged: if (moving || bar.pressed) keep = contentY
                    onCountChanged: Qt.callLater(() => contentY = Math.max(0, Math.min(keep, contentHeight - height)))
                    ScrollBar.vertical: ScrollBar { id: bar; policy: list.contentHeight > list.height + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff; onPressedChanged: if (!pressed) list.keep = list.contentY }
                    delegate: Rectangle {
                        id: rowBox
                        required property int index
                        readonly property var row: box.lines[index] ?? ({ cells: [], selected: false })
                        width: ListView.view.width; height: 28; radius: 6; color: row.selected ? win.ctl : "transparent"
                        RowLayout {
                            anchors.fill: parent
                            Repeater { model: rowBox.row.cells; Ink { required property string modelData; required property int index; text: modelData; Layout.fillWidth: true; Layout.preferredWidth: index === 0 ? 0.4 : 1; elide: Text.ElideRight } }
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
