import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Shapes

ApplicationWindow {
    id: win
    width: 1140; height: 720; minimumWidth: 1000; minimumHeight: 660
    visible: true
    title: "Poneglyph - Qt preview (sample data, not connected)"
    color: t.bg
    font.family: "Segoe UI Variable Text"; font.pixelSize: 14
    Behavior on color { ColorAnimation { duration: 260 } }
    palette.base: t.ctl
    palette.text: ink
    palette.button: t.ctl
    palette.buttonText: ink
    palette.mid: t.side
    onClosing: Qt.quit()

    readonly property var themes: [
        { name: "Silver Chrome", bg: "#10151d", side: "#161d27", ctl: "#1e2633", accent: "#7fa9c9" },
        { name: "Dark Purple Chrome", bg: "#14111f", side: "#1a1628", ctl: "#241f36", accent: "#a292c4" },
        { name: "Elbaf Aurora", bg: "#0e1613", side: "#131e1a", ctl: "#1c2a24", accent: "#b9a474" },
        { name: "Wano Night", bg: "#171115", side: "#1f171c", ctl: "#2a2027", accent: "#b9828a" },
        { name: "Egghead Lab", bg: "#0f171b", side: "#152025", ctl: "#1e2d33", accent: "#7db4bd" }]
    property int themeIndex: 0
    readonly property var t: themes[themeIndex]
    readonly property color ink: "#d9dee5"
    readonly property color dim: "#8f99a6"
    readonly property color glow: "#6fc2bc"

    component Label2: Text { color: win.ink; elide: Text.ElideRight }
    component Btn: Button {
        id: btn
        property bool primary: false
        implicitHeight: 38; leftPadding: 16; rightPadding: 16
        scale: down ? 0.97 : 1
        Behavior on scale { NumberAnimation { duration: 90 } }
        contentItem: Label2 { text: btn.text; font.bold: btn.primary; color: btn.primary ? "#0b1014" : win.ink; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle {
            radius: 9; color: btn.primary ? win.t.accent : win.t.ctl
            border.width: btn.hovered || btn.visualFocus ? 2 : 1
            border.color: btn.hovered || btn.visualFocus ? win.glow : "#14ffffff"
            Behavior on border.color { ColorAnimation { duration: 140 } }
        }
    }
    component Card: Rectangle {
        id: card
        property string title
        default property alias content: col.data
        Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
        implicitHeight: col.implicitHeight + 32
        radius: 13; color: win.t.side; border.color: "#10ffffff"
        ColumnLayout {
            id: col
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
            spacing: 10
            Label2 { text: card.title; color: win.t.accent; font.bold: true }
        }
    }
    component Tog: RowLayout {
        id: tog
        property string label
        property bool checkedAtStart: true
        Layout.fillWidth: true
        Label2 { text: tog.label; Layout.fillWidth: true }
        Switch {
            id: sw
            checked: tog.checkedAtStart
            indicator: Rectangle {
                implicitWidth: 38; implicitHeight: 22; radius: 11
                color: sw.checked ? win.t.accent : "#1cffffff"
                border.width: sw.hovered || sw.visualFocus ? 2 : 0; border.color: win.glow
                Behavior on color { ColorAnimation { duration: 180 } }
                Rectangle {
                    y: 4; width: 14; height: 14; radius: 7
                    x: sw.checked ? 20 : 4
                    color: sw.checked ? "#0b1014" : "#aab0bb"
                    Behavior on x { SpringAnimation { spring: 4; damping: 0.35 } }
                }
            }
        }
    }
    component Drop: RowLayout {
        id: drop
        property string label
        property var options: []
        property int current: 0
        signal picked(int index)
        Layout.fillWidth: true
        Label2 { text: drop.label; Layout.fillWidth: true }
        ComboBox {
            id: box
            model: drop.options; currentIndex: drop.current
            implicitWidth: 190; implicitHeight: 36
            onActivated: index => drop.picked(index)
            contentItem: Label2 { text: box.displayText; leftPadding: 12; verticalAlignment: Text.AlignVCenter }
            background: Rectangle { radius: 8; color: win.t.ctl; border.color: box.hovered || box.visualFocus ? win.glow : "#14ffffff" }
        }
    }
    component Ring: Shape {
        implicitWidth: 44; implicitHeight: 44
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: win.glow; strokeWidth: 4; fillColor: "transparent"; capStyle: ShapePath.RoundCap
            PathAngleArc { centerX: 22; centerY: 22; radiusX: 18; radiusY: 18; startAngle: 0; sweepAngle: 240 }
        }
        RotationAnimator on rotation { from: 0; to: 360; duration: 1400; loops: Animation.Infinite }
    }
    component Spark: Item {
        id: spark
        Layout.fillWidth: true; implicitHeight: 80
        property var values: Array.from({length: 50}, (_, i) => 0.5 + 0.3 * Math.sin(i / 5))
        property int step: 50
        Timer {
            interval: 150; repeat: true; running: spark.visible
            onTriggered: { spark.step++; spark.values = spark.values.slice(1).concat(0.5 + 0.3 * Math.sin(spark.step / 5) + 0.12 * Math.random()) }
        }
        Shape {
            anchors.fill: parent; preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeColor: "#306fc2bc"; strokeWidth: 7; fillColor: "transparent"; PathPolyline { path: spark.values.map((v, i) => Qt.point(i * spark.width / 49, spark.height * (1 - v))) } }
            ShapePath { strokeColor: win.glow; strokeWidth: 2; fillColor: "transparent"; PathPolyline { path: spark.values.map((v, i) => Qt.point(i * spark.width / 49, spark.height * (1 - v))) } }
        }
    }
    component Screen: ScrollView {
        id: page
        default property alias content: inner.data
        contentWidth: availableWidth
        clip: true
        NumberAnimation on opacity { id: fade; from: 0; to: 1; duration: 220 }
        onVisibleChanged: if (visible) fade.restart()
        ColumnLayout { id: inner; width: page.availableWidth; spacing: 12 }
    }

    readonly property var groups: [
        { title: "Game Mod Loader", items: ["Home","Add-ons","Performance","Memory (4 GB)","Game Options","Backups","Settings","Help","Sogeking","Developers Lounge"] },
        { title: "Poneglyph Trading Bot", items: ["Dashboard","Trades","Timeframes","Strategy","Risk","News","Journal","Setup"] }]
    property int curGroup: 0
    readonly property var sections: ({
        "Trades": { fields: [], toggles: [], buttons: ["Close selected","Close all in profits","Close all bot trades"] },
        "Timeframes": { fields: [], toggles: ["5 seconds","10 seconds","15 seconds","30 seconds","1 minute","3 minutes","5 minutes","15 minutes","1 hour","4 hours","1 day"], buttons: [] },
        "Strategy": { fields: ["Indicators that must agree","Stop loss distance","Take profit distance"], toggles: [], buttons: [] },
        "Risk": { fields: ["Lot size","Risk per trade","Fixed lot","Most open trades","Most trades per day","Daily loss limit","Losses in a row, then rest","Biggest spread","Trade from hour","Trade until hour"], toggles: [], buttons: [] },
        "News": { fields: ["Stay out before big news","Stay out after big news"], toggles: ["Stay out around big news events","Let the news hold back a trade (gold)","Read news from the internet"], buttons: ["Read the news now"] },
        "Journal": { fields: ["Journal view"], toggles: ["Auto-training"], buttons: ["Refresh","Open the journal folder","Train the bot now","Study now (Poneglyph and Local AI)","Send to the Trading Brain"] },
        "Setup": { fields: ["Gold strict mode (XAUUSD)","Overlay size","Overlay see-through level"], toggles: ["Holding time rule","Smart trailing stop","Let winners run","Volume surge protection","Math layer","Quality filters","Remember MT5 accounts"], buttons: ["Set up the bridge for me","Open the MetaTrader data folder","Check the connection","Symbols the bot may trade"] } })
    property string curPage: "Home"
    // Hooks for the real application. The preview only changes its sample rows.
    signal closeProfitableRequested()
    signal closeAllBotRequested()
    onCloseProfitableRequested: {
        for (let i = positions.count - 1; i >= 0; i--)
            if (positions.get(i).profit > 0) positions.remove(i)
    }
    onCloseAllBotRequested: positions.clear()
    ListModel {
        id: positions
        ListElement { symbol: "XAUUSDm"; side: "Sell"; lots: 0.05; profit: 3.10 }
        ListElement { symbol: "US500m"; side: "Buy"; lots: 0.14; profit: 1.24 }
        ListElement { symbol: "BTCUSDm"; side: "Sell"; lots: 0.25; profit: -5.76 }
    }

    RowLayout {
        anchors.fill: parent; spacing: 0
        Rectangle {
            Layout.fillHeight: true; Layout.preferredWidth: 206; color: win.t.side
            ColumnLayout {
                anchors { fill: parent; margins: 12 }
                spacing: 10
                RowLayout {
                    spacing: 8
                    Image { source: "qrc:/brand/logo.png"; Layout.preferredWidth: 36; Layout.preferredHeight: 36; fillMode: Image.PreserveAspectFit; smooth: true; mipmap: true }
                    Label2 { text: "PONEGLYPH"; font.pixelSize: 17; font.bold: true; font.letterSpacing: 1.5; Layout.fillWidth: true }
                }
                Flickable {
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                    contentHeight: menu.implicitHeight
                    Column {
                        id: menu
                        width: parent.width; spacing: 6
                        Repeater {
                            model: win.groups
                            Column {
                                id: group
                                required property var modelData
                                required property int index
                                property bool open: index === 0
                                width: menu.width
                                ItemDelegate {
                                    id: head
                                    width: parent.width; height: 40
                                    onClicked: group.open = !group.open
                                    background: Rectangle { radius: 8; color: head.hovered ? "#186fc2bc" : "#0cffffff" }
                                    contentItem: RowLayout {
                                        Label2 { text: group.modelData.title; font.bold: true; font.pixelSize: 13; color: win.t.accent; Layout.fillWidth: true }
                                        Label2 { text: "\u203A"; font.pixelSize: 18; rotation: group.open ? 90 : 0; Behavior on rotation { NumberAnimation { duration: 180 } } }
                                    }
                                }
                                Column {
                                    width: parent.width; clip: true
                                    height: group.open ? implicitHeight : 0
                                    Behavior on height { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                                    Repeater {
                                        model: group.modelData.items
                                        ItemDelegate {
                                            id: row
                                            required property string modelData
                                            readonly property bool current: win.curGroup === group.index && win.curPage === modelData
                                            width: menu.width; height: 32; leftPadding: 18
                                            enabled: group.open
                                            onClicked: { win.curGroup = group.index; win.curPage = modelData }
                                            background: Rectangle { radius: 8; color: row.current ? win.t.ctl : row.hovered ? "#186fc2bc" : "transparent"
                                                Rectangle { visible: row.current; width: 3; height: parent.height; radius: 2; color: win.t.accent } }
                                            contentItem: Label2 { text: row.modelData; color: row.current ? win.ink : win.dim; verticalAlignment: Text.AlignVCenter }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 22
            spacing: 12
            TabBar {
                visible: win.curGroup === 0
                background: null
                Repeater {
                    model: ["FINAL FANTASY XIII","FINAL FANTASY XIII-2","LIGHTNING RETURNS"]
                    TabButton {
                        id: tb
                        width: implicitWidth; text: modelData
                        contentItem: Label2 { text: tb.text; color: tb.checked ? win.ink : win.dim }
                        background: Rectangle { radius: 14; color: tb.checked ? win.t.ctl : "transparent" }
                    }
                }
            }
            Label2 { text: win.curPage; font.pixelSize: 24; font.bold: true }
            StackLayout {
                Layout.fillWidth: true; Layout.fillHeight: true
                currentIndex: win.curGroup === 1 ? (win.curPage === "Dashboard" ? 4 : 6) : ({ "Home": 0, "Game Options": 1, "Settings": 2, "Developers Lounge": 3 })[win.curPage] ?? 5

                Screen {  // 0 Home
                    Card { title: "Welcome to Poneglyph"; Label2 { text: "Poneglyph helps your game run mods safely."; color: win.dim } }
                    Card {
                        title: "Ready to play"
                        RowLayout { Label2 { text: "Poneglyph is installed and checked"; color: win.dim; Layout.fillWidth: true } Btn { text: "▶  Play the Game"; primary: true } }
                    }
                    RowLayout {
                        spacing: 12
                        Card { title: "Install"; Btn { text: "Install Poneglyph"; Layout.fillWidth: true } Btn { text: "Install ZIP..."; Layout.fillWidth: true } }
                        Card { title: "Memory (4 GB)"; Label2 { text: "Patched" } Label2 { text: "A backup is kept"; color: win.dim } }
                        Card { title: "Graphics"; Label2 { text: "DXVK (Vulkan)" } Label2 { text: "Change in Game Options"; color: win.dim } }
                    }
                }
                Screen {  // 1 Game Options
                    RowLayout {
                        spacing: 12
                        Card {
                            title: "Graphics"
                            Drop { label: "Engine"; options: ["DXVK (Vulkan)","Windows D3D9"] }
                            Drop { label: "Resolution"; options: ["Game default"] }
                            Drop { label: "Frame limit"; options: ["Uncapped","30 FPS","60 FPS"] }
                        }
                        Card { title: "While playing"; Tog { label: "FPS overlay"; checkedAtStart: false } Tog { label: "Load add-ons" } Tog { label: "Poneglyph engine" } }
                    }
                }
                Screen {  // 2 Settings
                    RowLayout {
                        spacing: 12
                        Card {
                            title: "Look"
                            Drop { label: "Theme"; options: win.themes.map(x => x.name); current: win.themeIndex; onPicked: i => win.themeIndex = i }
                            Drop { label: "Font"; options: ["Nunito","Inter","Segoe UI"] }
                            Tog { label: "Bold text"; checkedAtStart: false }
                            Tog { label: "Welcome note" }
                        }
                        Card { title: "Engine"; Tog { label: "Poneglyph engine" } Tog { label: "Load add-ons" } Tog { label: "Frame statistics"; checkedAtStart: false } Drop { label: "Log detail"; options: ["Normal","Detailed"] } }
                    }
                    RowLayout {
                        spacing: 12
                        Card { title: "While playing"; Tog { label: "Hide in tray while playing" } Tog { label: "Explain how the game ended" } }
                        Card { title: "This PC"; Btn { text: "Scan my PC (specs)"; Layout.fillWidth: true } Btn { text: "Save Settings"; primary: true; Layout.fillWidth: true } }
                    }
                }
                Screen {  // 3 Developers Lounge
                    Card {
                        title: "Brain Evolution"
                        ProgressBar {
                            id: bar
                            value: 0.882; Layout.fillWidth: true
                            background: Rectangle { implicitHeight: 8; radius: 4; color: "#12ffffff" }
                            contentItem: Item { Rectangle { width: bar.visualPosition * parent.width; height: 8; radius: 4; color: win.glow } }
                        }
                    }
                    RowLayout { Btn { text: "Train Brain Now" } Btn { text: "Evolve Brain" } Btn { text: "Attach File" } }
                    Card {
                        title: "Chat"
                        ListView {
                            id: chat
                            Layout.fillWidth: true; Layout.preferredHeight: 220; clip: true; spacing: 8
                            model: ListModel { id: messages; ListElement { body: "Ask Poneglyph or Sogeking." } }
                            add: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 220 } }
                            delegate: Rectangle { width: Math.min(chat.width, msg.implicitWidth + 24); height: 34; radius: 9; color: win.t.ctl; Label2 { id: msg; anchors.fill: parent; anchors.margins: 8; text: body } }
                        }
                        TextField {
                            id: input
                            Layout.fillWidth: true; placeholderText: "Type a message and press Enter"; color: win.ink; placeholderTextColor: win.dim
                            background: Rectangle { radius: 8; color: win.t.ctl; border.color: input.activeFocus ? win.glow : "#14ffffff" }
                            onAccepted: { if (text.length) { messages.append({ body: text }); chat.positionViewAtEnd(); clear() } }
                        }
                    }
                }
                Screen {  // 4 Trading dashboard
                    Flow {
                        Layout.fillWidth: true; spacing: 8
                        Btn { text: "Start bot"; primary: true }
                        Btn { text: "Pause" }
                        Btn { text: "Close all bot trades"; onClicked: win.closeAllBotRequested() }
                        Btn { text: "Close Profitable Positions"; onClicked: win.closeProfitableRequested() }
                        Btn { text: "Show overlay"; onClicked: botOverlay.visible = !botOverlay.visible }
                    }
                    RowLayout {
                        spacing: 12
                        Card { title: "Balance"; Label2 { text: "10016.29"; font.pixelSize: 20 } }
                        Card { title: "Equity"; Label2 { text: "10002.81"; font.pixelSize: 20 } }
                        Card { title: "Margin level"; Label2 { text: "19926%"; font.pixelSize: 20 } }
                    }
                    Label2 { text: positions.count ? "Active symbols (sample data)" : "No active trades"; color: win.dim }
                    GridLayout {
                        Layout.fillWidth: true; columnSpacing: 12; rowSpacing: 12
                        columns: width > 760 ? 3 : 2
                        Repeater {
                            model: positions
                            Card {
                                required property string symbol
                                required property string side
                                required property real lots
                                required property real profit
                                title: symbol
                                RowLayout { Label2 { text: side + "  " + lots.toFixed(2); color: win.dim; Layout.fillWidth: true } Label2 { text: (profit > 0 ? "+" : "") + profit.toFixed(2); font.bold: true; color: profit > 0 ? "#7cc4a0" : "#d08a90" } }
                                Spark { implicitHeight: Math.max(110, win.height - 600) }
                            }
                        }
                    }
                    RowLayout {
                        spacing: 12
                        Card {
                            title: "Daily loss guard (sample)"
                            Label2 { text: "Used 42.00 of 200.00 today"; color: win.dim }
                            Rectangle { Layout.fillWidth: true; height: 8; radius: 4; color: "#12ffffff"
                                Rectangle { width: parent.width * 0.21; height: 8; radius: 4; color: win.glow } }
                        }
                        Card {
                            title: "Lot size calculator (estimate)"
                            RowLayout {
                                Label2 { text: "Risk %"; color: win.dim; Layout.fillWidth: true }
                                SpinBox { id: risk; from: 1; to: 50; value: 5; editable: false; textFromValue: v => (v / 10).toFixed(1) }
                            }
                            RowLayout {
                                Label2 { text: "Stop in pips"; color: win.dim; Layout.fillWidth: true }
                                SpinBox { id: stopPips; from: 10; to: 500; stepSize: 10; value: 50 }
                            }
                            Label2 { text: "About " + (10016.29 * risk.value / 1000 / (stopPips.value * 10)).toFixed(2) + " lot, if 1 pip = 10.00 per lot"; font.bold: true; Layout.fillWidth: true }
                        }
                    }
                    RowLayout {
                        spacing: 12
                        Card {
                            title: "News for these pairs (sample)"
                            Label2 { text: "USD: inflation report due, affects XAUUSDm and BTCUSDm"; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                            Label2 { text: "US stocks: quiet session, affects US500m"; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                        }
                        Card { title: "Sogeking"; Label2 { text: "Status and insights appear here once connected."; color: win.dim; Layout.fillWidth: true; wrapMode: Text.WordWrap } }
                        Card { title: "Local AI"; Label2 { text: "Status and insights appear here once connected."; color: win.dim; Layout.fillWidth: true; wrapMode: Text.WordWrap } }
                    }
                }
                Screen {  // 5 other screens
                    Card { title: win.curPage; Label2 { text: "Same style. Built after you approve the screens above."; color: win.dim } }
                }
                Screen {  // 6 Trading sections, following the application's own tabs
                    id: tradeScreen
                    readonly property var info: win.sections[win.curPage] ?? { fields: [], toggles: [], buttons: [] }
                    Flow {
                        Layout.fillWidth: true; spacing: 8
                        Repeater {
                            model: tradeScreen.info.buttons
                            Btn {
                                required property string modelData
                                text: modelData
                                onClicked: { if (modelData === "Close all in profits") win.closeProfitableRequested(); else if (modelData === "Close all bot trades") win.closeAllBotRequested() }
                            }
                        }
                    }
                    Card {
                        title: "Open trades (sample)"; visible: win.curPage === "Trades"
                        Repeater {
                            model: positions
                            RowLayout {
                                required property string symbol
                                required property string side
                                required property real lots
                                required property real profit
                                Label2 { text: symbol; Layout.fillWidth: true }
                                Label2 { text: side + "  " + lots.toFixed(2); color: win.dim }
                                Label2 { text: profit.toFixed(2); color: profit > 0 ? "#7cc4a0" : "#d08a90"; Layout.preferredWidth: 80; horizontalAlignment: Text.AlignRight }
                            }
                        }
                    }
                    Card {
                        title: win.curPage + " settings"; visible: tradeScreen.info.fields.length + tradeScreen.info.toggles.length > 0
                        Repeater { model: tradeScreen.info.fields; Drop { required property string modelData; label: modelData; options: ["Set in the app"] } }
                        Repeater { model: tradeScreen.info.toggles; Tog { required property string modelData; label: modelData } }
                    }
                }
            }
        }
    }

    Window {
        id: botOverlay
        width: 300; height: 500; x: 60; y: 80
        visible: false
        flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
        color: "transparent"
        Rectangle {
            anchors.fill: parent; radius: 16; color: win.t.bg; border.color: "#20ffffff"
            DragHandler { target: null; onActiveChanged: if (active) botOverlay.startSystemMove() }
            ColumnLayout {
                anchors { fill: parent; margins: 12 }
                spacing: 10
                RowLayout { Label2 { text: "PG  Poneglyph BOT"; font.bold: true; Layout.fillWidth: true } Btn { text: "✕"; onClicked: botOverlay.visible = false } }
                Drop { id: overlayView; label: "View"; options: ["Signal","Trades","Risk","News"]; current: 0; onPicked: i => current = i }
                StackLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    currentIndex: overlayView.current
                    ColumnLayout {
                        Card {
                            title: "XAUUSDm (sample)"
                            RowLayout { Ring {} Label2 { text: "Buy"; font.pixelSize: 24; font.bold: true; color: "#7cc4a0"; Layout.fillWidth: true } Label2 { text: "3597.57" } }
                            Spark {}
                        }
                        Item { Layout.fillHeight: true }
                    }
                    ColumnLayout {
                        Card {
                            title: "Open trades (sample)"
                            Label2 { visible: positions.count === 0; text: "No open trades"; color: win.dim }
                            Repeater {
                                model: positions
                                RowLayout {
                                    required property string symbol
                                    required property real profit
                                    Label2 { text: symbol; Layout.fillWidth: true }
                                    Label2 { text: profit.toFixed(2); color: profit > 0 ? "#7cc4a0" : "#d08a90" }
                                }
                            }
                        }
                        Btn { text: "Close all bot trades"; Layout.fillWidth: true; onClicked: win.closeAllBotRequested() }
                        Btn { text: "Close Profitable Positions"; Layout.fillWidth: true; onClicked: win.closeProfitableRequested() }
                        Item { Layout.fillHeight: true }
                    }
                    ColumnLayout {
                        Card { title: "Risk (sample)"; Label2 { text: "Daily loss used: 42.00 of 200.00" } Label2 { text: "Open trades: " + positions.count } }
                        Item { Layout.fillHeight: true }
                    }
                    ColumnLayout {
                        Card { title: "News (sample)"; Label2 { text: "USD inflation report due"; Layout.fillWidth: true; wrapMode: Text.WordWrap } }
                        Item { Layout.fillHeight: true }
                    }
                }
                Btn { text: "Check now (no order is placed)"; primary: true; Layout.fillWidth: true }
            }
        }
    }
}
