import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Shapes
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
    property string said: ""
    property real now: Date.now() / 1000
    Timer { interval: 1000; repeat: true; running: true; onTriggered: win.now = Date.now() / 1000 }
    readonly property bool onDashboard: buttons.some(b => b.id === 6990)
    readonly property bool onNews: buttons.some(b => b.text.indexOf("Read the news") === 0)
    function sessions(t) {
        const h = (t % 86400) / 3600, left = end => { const m = Math.round(((end - h + 24) % 24) * 60); return Math.floor(m / 60) + "h " + (m % 60) + "m" }
        return [["Asian", 0, 9], ["London", 7, 16], ["New York", 12, 21]].map(s => s[0] + (h >= s[1] && h < s[2] ? ":  OPEN, closes in " + left(s[2]) : ":  closed, opens in " + left(s[1]))).join("\n")
    }
    function setting(key) { return bridge.setup.find(s => s.indexOf(key) === 0) ?? "" }
    function tips() {
        const out = [], sl = parseFloat(setting("Stop loss").split(":")[1]), tp = parseFloat(setting("Take profit").split(":")[1])
        for (const k of ["Bias condition", "S&R gatekeeper", "Consensus override"]) if (/:\s*Off/.test(setting(k))) out.push(k + " is off. Turning it on filters more entries.")
        if (/No limit/.test(setting("Stop loss"))) out.push("No stop loss: one trade can lose without limit. Set one.")
        if (/No limit/.test(setting("Daily loss"))) out.push("No daily loss limit: consider setting one.")
        if (Math.abs(sl) > 0 && Math.abs(tp) > 0 && Math.abs(tp) < Math.abs(sl)) out.push("Take profit is smaller than stop loss: you need over " + Math.round(100 * Math.abs(sl) / (Math.abs(sl) + Math.abs(tp))) + "% winners just to break even, before spread.")
        return out.length ? out.join("\n") : "No setting warnings."
    }
    function closeInfo(label) {
        const bot = bridge.live.botWin ?? 0, yours = bridge.live.yourWin ?? 0
        if (label.indexOf("CLOSE PROFITABLE") === 0) return "Closes the bot's profitable trades only. In profit now: " + bot + " from the bot. Your own " + yours + " profitable trade(s) stay open."
        if (label.indexOf("CLOSE ALL IN PROFITS") === 0) return "Closes every profitable trade, including your own. In profit now: " + bot + " from the bot, " + yours + " yours."
        return ""
    }
    property var running: ({})
    readonly property var slow: /^(Scan|Check|Refresh|Update|Train|Study|Set up|Read the|Send to|Diagnostic)/i
    function mark(id, on) { const m = Object.assign({}, running); if (on) m[id] = Date.now(); else delete m[id]; running = m }
    Timer {
        interval: 300; repeat: true; running: Object.keys(win.running).length > 0
        onTriggered: {
            for (const id in win.running) { const t = Date.now() - win.running[id]; if ((t > 1500 && win.bridge.live.settled) || t > 120000) win.mark(id, false) }
        }
    }
    property int before: 0
    Timer { id: check; interval: 6000; onTriggered: { const now = win.bridge.live.count ?? 0; win.said = now < win.before ? (win.before - now) + " trade(s) closed" : "Nothing was closed. Check the message in Poneglyph."; hide.restart() } }
    Timer { id: hide; interval: 8000; onTriggered: win.said = "" }

    component Ink: Text { color: win.ink; font.family: "Segoe UI Variable Text"; font.pixelSize: 14 }
    component Btn: Button {
        id: b
        property bool drop: false
        property bool strong: false
        property bool busy: false
        implicitHeight: 36; implicitWidth: 60; leftPadding: 10; rightPadding: 8; topPadding: 2; bottomPadding: 2
        contentItem: RowLayout {
            Ink { text: b.text; Layout.fillWidth: true; font.pixelSize: 12; lineHeight: 0.95; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; font.bold: b.strong; color: b.strong ? win.onAccent : win.ink; opacity: b.enabled ? 1 : 0.45; horizontalAlignment: b.drop ? Text.AlignLeft : Text.AlignHCenter }
            Ink { visible: b.drop; text: "\u2304"; color: win.dim }
        }
        background: Rectangle {
            radius: 9; color: b.strong ? win.accent : win.ctl
            border.width: 1; border.color: b.hovered ? win.glow : "#14ffffff"
            Behavior on border.color { ColorAnimation { duration: 120 } }
            Shape {
                id: beam
                anchors.fill: parent; visible: b.busy; preferredRendererType: Shape.CurveRenderer
                readonly property real around: 2 * (width + height) - 16
                ShapePath {
                    strokeColor: "#8ff0e8"; strokeWidth: 2; fillColor: "transparent"; strokeStyle: ShapePath.DashLine; capStyle: ShapePath.RoundCap
                    dashPattern: [beam.around * 0.25 / 2, beam.around * 0.75 / 2]
                    NumberAnimation on dashOffset { from: 0; to: -beam.around / 2; duration: 1400; loops: Animation.Infinite; running: b.busy }
                    PathRectangle { x: 1; y: 1; width: beam.width - 2; height: beam.height - 2; radius: 9 }
                }
            }
        }
    }

    readonly property var buttons: bridge.buttons ?? []
    readonly property var tables: bridge.tables ?? []
    readonly property var infos: bridge.infos ?? []
    readonly property var mainKeys: ["Indicators that must agree", "Stop loss distance", "Take profit distance", "Trades per timeframe", "Majority rule"]
    function isMain(b) { return mainKeys.some(k => b.text.indexOf(k) === 0) }
    readonly property bool strategy: buttons.some(b => isMain(b))
    readonly property var actions: buttons.filter(b => b.kind !== "drop")
    readonly property var top3: strategy ? buttons.filter(b => isMain(b)) : []
    readonly property var bias: buttons.filter(b => b.id === 6119)
    readonly property var gate: buttons.filter(b => b.id === 6120)
    readonly property var override: buttons.filter(b => b.id === 6121)
    readonly property var settings: buttons.filter(b => b.kind === "drop" && !(strategy && isMain(b)) && (b.id < 6119 || b.id > 6121))

    component Part: ColumnLayout {
        property string head
        property string body
        Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
        Ink { text: parent.head; color: win.accent; font.bold: true; font.pixelSize: 12 }
        Ink { text: parent.body; Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12 }
    }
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
        Rectangle {
            id: strip
            readonly property var live: win.bridge.live ?? ({ state: "nodata" })
            Layout.fillWidth: true; Layout.preferredHeight: 40; radius: 10; color: win.side; border.color: Qt.alpha(win.accent, 0.28)
            function money(v) { return v === undefined ? "-" : Number(v).toFixed(2) }
            RowLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 18
                Rectangle {
                    width: 14; height: 14; radius: 7; color: "transparent"; border.width: 3
                    border.color: strip.live.state === "running" ? win.glow : strip.live.state === "busy" ? "#e0b060" : "#d08a90"
                    Rectangle { width: 5; height: 5; radius: 3; color: parent.border.color; x: 4.5; y: -1 }
                    RotationAnimator on rotation { from: 0; to: 360; duration: 1000; loops: Animation.Infinite; running: strip.live.state === "running" }
                }
                Ink { text: strip.live.state === "running" ? "Running" : strip.live.state === "busy" ? "Poneglyph is busy" : "No fresh MT5 data"; font.bold: true }
                Ink { text: "Balance " + strip.money(strip.live.balance) }
                Ink { text: "Equity " + strip.money(strip.live.equity) }
                Ink { text: "Floating " + strip.money(strip.live.floating); font.bold: true; color: (strip.live.floating ?? 0) >= 0 ? "#7cc4a0" : "#e07a82" }
                Ink { text: "Open " + (strip.live.count ?? "-") }
                Ink { text: win.said; color: win.glow; Layout.fillWidth: true; elide: Text.ElideRight }
            }
        }
        Group { list: win.top3; cols: Math.max(3, win.top3.length); cap: 60 }
        ColumnLayout {
            Layout.fillWidth: true; spacing: 8
            Group { list: win.actions; cols: page.wide - 1; cap: page.height * 0.30 }
            Rectangle {
                visible: win.onDashboard
                Layout.fillWidth: true; Layout.preferredHeight: Math.min(cards.implicitHeight + 24, page.height * 0.42)
                radius: 12; color: win.side; border.color: Qt.alpha(win.accent, 0.28)
                Flickable {
                    anchors.fill: parent; anchors.margins: 10; clip: true; contentHeight: cards.implicitHeight
                    ScrollBar.vertical: ScrollBar {}
                    RowLayout {
                        id: cards
                        width: parent.width - 8; spacing: 14
                        Part { head: "TRADING SESSION (approx.)"; body: win.sessions(win.now) }
                        Part { head: "ACTIVE SETTINGS"; body: win.bridge.setup.join("\n") || "Reading..." }
                        Part { head: "RECOMMENDATIONS (from your settings)"; body: win.tips() }
                    }
                }
            }
        }
        Group { list: win.settings; cols: win.strategy || win.settings.length > 12 ? page.wide : Math.max(3, page.wide - 2); cap: page.height * (win.strategy ? 0.40 : 0.45) }
        RowLayout {
            visible: win.bias.length + win.gate.length + win.override.length > 0
            Layout.fillWidth: true; spacing: 8
            Group { title: "Bias"; list: win.bias; cols: 1; cap: 96; Layout.preferredWidth: 1 }
            Group { title: "Support and Resistance"; list: win.gate; cols: 1; cap: 96; Layout.preferredWidth: 1 }
            Group { title: "Override"; list: win.override; cols: 1; cap: 96; Layout.preferredWidth: 1 }
        }
        Rectangle {
            visible: win.onDashboard
            Layout.fillWidth: true; Layout.preferredHeight: strip2.implicitHeight + 20
            radius: 12; color: win.side; border.color: Qt.alpha(win.accent, 0.28)
            readonly property var soon: win.bridge.news.filter(n => n.at > win.now && n.imp >= 2).slice(0, 3)
            id: news2
            ColumnLayout {
                id: strip2
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
                spacing: 3
                Ink { text: "NEWS AND GOLD (XAUUSD)"; color: win.accent; font.bold: true; font.pixelSize: 12 }
                Ink { Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12
                    text: news2.soon.length ? news2.soon.map(n => Qt.formatTime(new Date(n.at * 1000), "hh:mm") + "  " + n.cur + "  " + n.name + "  (in " + Math.round((n.at - win.now) / 60) + " min)").join("\n") : "No medium or high impact event coming up in the data from MetaTrader." }
                Ink { text: "AI gold prediction: not built yet."; color: win.dim; font.pixelSize: 12 }
            }
        }
        Rectangle {
            visible: win.onNews
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 160; Layout.preferredHeight: 260
            radius: 12; color: win.side; border.color: Qt.alpha(win.accent, 0.28)
            readonly property var cols: [70, 52, 92, 44, 30, -1, 74, 74, 74]
            id: cal
            function cell(n, c, t) {
                const d = new Date(n.at * 1000), s = Math.round(n.at - t), m = Math.floor(s / 60)
                return [Qt.formatDate(d, "ddd d MMM"), Qt.formatTime(d, "hh:mm"), s <= 0 ? "released" : s < 3600 ? m + "m " + (s % 60) + "s" : Math.floor(m / 60) + "h " + (m % 60) + "m", n.cur, "\u25CF", n.name, n.actual || "-", n.forecast || "-", n.previous || "-"][c]
            }
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 4
                Row {
                    Repeater {
                        model: ["Date", "Time", "Countdown", "Cur", "Imp", "Event", "Actual", "Forecast", "Previous"]
                        Ink { required property int index; required property string modelData; text: modelData; width: cal.cols[index] < 0 ? Math.max(140, cal.width - 540) : cal.cols[index]; color: win.accent; font.bold: true; font.pixelSize: 12 }
                    }
                }
                Ink { visible: win.bridge.news.length === 0; text: "No calendar events received from MetaTrader 5."; color: win.dim }
                ListView {
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true; model: win.bridge.news.length
                    ScrollBar.vertical: ScrollBar {}
                    delegate: Row {
                        id: ev
                        required property int index
                        readonly property var n: win.bridge.news[index] ?? ({ at: 0, imp: 0 })
                        Repeater {
                            model: 9
                            Ink {
                                required property int index
                                width: cal.cols[index] < 0 ? Math.max(140, cal.width - 540) : cal.cols[index]; height: 24; elide: Text.ElideRight; rightPadding: 6; font.pixelSize: 12
                                text: cal.cell(ev.n, index, win.now) ?? ""
                                color: index === 4 ? (ev.n.imp >= 3 ? "#ef6b73" : ev.n.imp === 2 ? "#e8a04c" : "#e0cf6a") : index === 2 && ev.n.at - win.now > 0 && ev.n.at - win.now < 1800 ? "#e8a04c" : win.ink
                            }
                        }
                    }
                }
            }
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
                property string title: win.strategy && !brief ? "LOG INFORMATION OF INDICATORS" : ""
                readonly property bool brief: entry.text.split("\n").length < 3 && entry.text.length < 200
                Layout.fillWidth: true; Layout.fillHeight: !brief
                Layout.preferredHeight: brief ? 46 : 100; Layout.minimumHeight: brief ? 40 : 90
                sourceComponent: infoView
            }
        }
        Loader {
            readonly property var entry: ({ text: win.bridge.log || "No Bias, S&R or Override events have been logged yet." })
            readonly property string title: "LOG INFORMATION"
            active: win.bias.length > 0; visible: active
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 120
            sourceComponent: infoView
        }
        Item { Layout.fillHeight: true; visible: win.bias.length === 0 && win.tables.length === 0 && win.infos.length === 0 }
    }

    Component {
        id: buttonView
        Btn {
            readonly property var entry: parent ? parent.entry : ({ kind: "button", text: "", table: ({}) })
            text: entry.text ?? ""; busy: win.running[entry.id] !== undefined; enabled: entry.enabled !== false && !busy; drop: entry.kind === "drop"
            strong: entry.text === "START BOT" || entry.text === "STOP BOT"
            onClicked: {
                if (text.indexOf("CLOSE") === 0) { win.pendingId = entry.id; win.pendingText = text; confirm.open() }
                else { if (!drop && win.slow.test(text)) win.mark(entry.id, true); win.bridge.press(entry.id, drop) }
            }
        }
    }
    Component {
        id: infoView
        Rectangle {
            id: panel
            readonly property var entry: parent ? parent.entry : ({ text: "" })
            readonly property string raw: (entry.text ?? "").replace(/\r/g, "")
            readonly property string source: raw.indexOf("Balance") === 0 && win.bridge.live.floating !== undefined ? raw + "    |    Floating P&L " + Number(win.bridge.live.floating).toFixed(2) : raw
            radius: 12; color: win.side; border.color: Qt.alpha(win.accent, 0.28)
            function refill() { const y = scroller.contentY; body.text = source; scroller.contentY = Math.max(0, Math.min(y, body.contentHeight - scroller.height)) }
            onSourceChanged: refill()
            Component.onCompleted: refill()
            readonly property string title: parent && parent.title ? parent.title : ""
            Ink { visible: panel.title !== ""; text: panel.title; x: 10; y: 8; color: win.accent; font.bold: true; font.pixelSize: 12 }
            Flickable {
                id: scroller
                anchors.fill: parent; anchors.margins: 10; anchors.topMargin: panel.title ? 30 : 10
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
            readonly property var entry: parent ? parent.entry : ({ table: ({}) })
            readonly property var head: (entry.table ?? ({})).head ?? []
            readonly property var source: (entry.table ?? ({})).rows ?? []
            property var widths: ({})
            property int sortBy: -1
            property bool up: true
            readonly property var lines: sorted(source, sortBy, up)
            function start(name) { return ({ "Ticket": 110, "Symbol": 100, "TF": 56, "Type": 60, "Type ": 60, "Lots": 60, "Entry Price": 100, "Stop": 90, "Profit": 90, "Pips / Trail": 190, "Hold": 260, "By": 60, "Rank": 60, "Indicator": 280, "Win rate": 110, "Effective to": 220 })[name] ?? 130 }
            function widthOf(i) { return widths[head[i]] ?? start(head[i]) }
            readonly property real total: head.reduce((sum, name) => sum + (widths[name] ?? start(name)), 0)
            function num(s) { const v = parseFloat(String(s).replace("#", "")); return isNaN(v) ? null : v }
            function sorted(rows, col, asc) {
                if (col < 0) return rows
                return rows.slice().sort((a, b) => {
                    const x = num(a.cells[col]), y = num(b.cells[col])
                    const d = x !== null && y !== null ? x - y : String(a.cells[col]).localeCompare(String(b.cells[col]))
                    return asc ? d : -d
                })
            }
            function tint(name, value, fallback) {
                if (name === "Type") return value.toLowerCase().indexOf("buy") === 0 ? "#5fd08a" : value.toLowerCase().indexOf("sell") === 0 ? "#ef6b73" : fallback
                if (name === "Profit") return value.indexOf("-") === 0 ? "#ef6b73" : num(value) > 0 ? "#5fd08a" : fallback
                return fallback
            }
            radius: 12; color: win.side; border.color: Qt.alpha(win.accent, 0.28)
            Flickable {
                id: across
                anchors.fill: parent; anchors.margins: 8
                contentWidth: Math.max(width, box.total); contentHeight: height; clip: true
                flickableDirection: Flickable.HorizontalFlick; boundsBehavior: Flickable.StopAtBounds
                ScrollBar.horizontal: ScrollBar { policy: across.contentWidth > across.width + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                Row {
                    Repeater {
                        model: box.head.length
                        Item {
                            id: column
                            required property int index
                            width: box.widthOf(index); height: 24
                            Ink { anchors.fill: parent; anchors.rightMargin: 8; elide: Text.ElideRight; font.bold: true; color: win.accent
                                text: (box.head[column.index] ?? "") + (box.sortBy === column.index ? (box.up ? " \u25B4" : " \u25BE") : "") }
                            MouseArea { anchors.fill: parent; anchors.rightMargin: 8; cursorShape: Qt.PointingHandCursor
                                onClicked: { if (box.sortBy === column.index) box.up = !box.up; else { box.sortBy = column.index; box.up = true } } }
                            MouseArea {
                                id: grip
                                anchors.right: parent.right; anchors.rightMargin: -3; width: 9; height: parent.height
                                hoverEnabled: true; preventStealing: true; cursorShape: Qt.SplitHCursor
                                property real from: 0
                                onPressed: mouse => from = mouse.x
                                onPositionChanged: mouse => { if (pressed) { const w = Object.assign({}, box.widths); w[box.head[column.index]] = Math.max(44, box.widthOf(column.index) + mouse.x - from); box.widths = w } }
                            }
                        }
                    }
                }
                ListView {
                    id: list
                    y: 28; width: across.contentWidth; height: across.height - 40; clip: true; model: box.lines.length
                    property real keep: 0
                    boundsBehavior: Flickable.StopAtBounds
                    onContentYChanged: if (moving || bar.pressed) keep = contentY
                    onCountChanged: Qt.callLater(() => contentY = Math.max(0, Math.min(keep, contentHeight - height)))
                    ScrollBar.vertical: ScrollBar { id: bar; parent: across.parent; anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.topMargin: 36
                        policy: list.contentHeight > list.height + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff; onPressedChanged: if (!pressed) list.keep = list.contentY }
                    delegate: Rectangle {
                        id: rowBox
                        required property int index
                        readonly property var row: box.lines[index] ?? ({ cells: [], selected: false })
                        width: list.width; height: 26; radius: 5; color: row.selected ? win.ctl : index % 2 ? "#08ffffff" : "transparent"
                        TapHandler { onTapped: win.bridge.selectRow(box.entry.id, rowBox.row.cells[0], !rowBox.row.selected) }
                        Row {
                            Repeater {
                                model: box.head.length
                                Ink {
                                    required property int index
                                    width: box.widthOf(index); height: 26; rightPadding: 8; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter
                                    text: rowBox.row.cells[index] ?? ""
                                    color: box.tint(box.head[index], String(text), win.ink)
                                }
                            }
                        }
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
            Ink { text: win.closeInfo(win.pendingText); visible: text !== ""; color: win.dim; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                Btn { text: "No"; onClicked: confirm.close() }
                Btn { text: "Yes"; strong: true; onClicked: { confirm.close(); win.before = win.bridge.live.count ?? 0; win.said = "Sent to Poneglyph..."; win.bridge.press(win.pendingId, false); check.restart() } }
            }
        }
    }
}
