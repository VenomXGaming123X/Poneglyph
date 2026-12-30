import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Shapes
import QtCore

ApplicationWindow {
    id: win
    required property var bridge
    width: 1140; height: 720; minimumWidth: 1000; minimumHeight: 660
    visible: true
    title: "Poneglyph Trading"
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
        Layout.fillWidth: true; implicitHeight: 110
        property var values: []
        readonly property real lo: values.length ? Math.min(...values) : 0
        readonly property real hi: values.length ? Math.max(...values) : 1
        function points() { return values.map((v, i) => Qt.point(i * width / Math.max(1, values.length - 1), 4 + (height - 8) * (1 - (v - lo) / Math.max(1e-9, hi - lo)))) }
        Label2 { anchors.centerIn: parent; visible: spark.values.length < 2; text: "Waiting for candles"; color: win.dim }
        Shape {
            anchors.fill: parent; visible: spark.values.length > 1; preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeColor: "#306fc2bc"; strokeWidth: 7; fillColor: "transparent"; PathPolyline { path: spark.points() } }
            ShapePath { strokeColor: win.glow; strokeWidth: 2; fillColor: "transparent"; PathPolyline { path: spark.points() } }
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

    readonly property var d: bridge.data
    property string page: "Dashboard"
    property string note: ""
    property int pending: 0
    property string pendingText: ""
    function run(id) { note = bridge.press(id); noteTimer.restart() }
    function ask(id, what) { pending = id; pendingText = what; confirm.open() }
    function num(v) { return v === undefined ? "-" : Number(v).toFixed(2) }
    Timer { id: noteTimer; interval: 4000; onTriggered: win.note = "" }
    Settings { property alias theme: win.themeIndex }

    component Actions: Flow {
        Layout.fillWidth: true; spacing: 8
        Btn { text: win.d.startText || "Start bot"; primary: true; onClicked: win.run(6010) }
        Btn { text: win.d.pauseText || "Pause"; onClicked: win.run(6011) }
        Btn { text: "Close all bot trades"; onClicked: win.ask(6012, "Close ALL trades opened by the bot?") }
        Btn { text: "Close profitable positions"; onClicked: win.ask(6600, "Close every bot trade that is in profit?") }
    }
    component TradeList: Card {
        title: "Open trades"
        Label2 { visible: !(win.d.positions && win.d.positions.length); text: "No open trades"; color: win.dim }
        Repeater {
            model: win.d.positions || []
            RowLayout {
                required property var modelData
                Label2 { text: modelData.symbol; Layout.fillWidth: true }
                Label2 { text: modelData.side + "  " + modelData.lots.toFixed(2) + (modelData.bot ? "  bot" : "  yours"); color: win.dim }
                Label2 { text: modelData.profit.toFixed(2); color: modelData.profit > 0 ? "#7cc4a0" : "#d08a90"; Layout.preferredWidth: 80; horizontalAlignment: Text.AlignRight }
            }
        }
    }

    Dialog {
        id: confirm
        anchors.centerIn: parent; modal: true; title: "Please confirm"
        standardButtons: Dialog.Yes | Dialog.No
        Label2 { text: win.pendingText }
        onAccepted: win.run(win.pending)
    }

    ColumnLayout {
        anchors.fill: parent; anchors.margins: 18; spacing: 12
        RowLayout {
            spacing: 10
            Image { source: "qrc:/brand/logo.png"; Layout.preferredWidth: 34; Layout.preferredHeight: 34; fillMode: Image.PreserveAspectFit; mipmap: true }
            Label2 { text: "PONEGLYPH TRADING"; font.bold: true; font.pixelSize: 17; font.letterSpacing: 1.5 }
            Rectangle { width: 9; height: 9; radius: 5; color: win.d.connected ? win.glow : "#d08a90" }
            Label2 { text: !win.d.app ? "Open Poneglyph and its Trading window" : win.d.connected ? (win.d.mode || "") + " account, live" : "MetaTrader 5 is not sending data"; color: win.dim; Layout.fillWidth: true }
            Label2 { text: win.note; color: win.glow }
            ComboBox { model: win.themes.map(x => x.name); currentIndex: win.themeIndex; onActivated: i => win.themeIndex = i; implicitWidth: 190 }
            Btn { text: "Overlay"; onClicked: botOverlay.visible = !botOverlay.visible }
        }
        Flow {
            Layout.fillWidth: true; spacing: 6
            Repeater {
                model: ["Dashboard","Trades","Journal","News","Setup"]
                Btn { required property string modelData; text: modelData; primary: win.page === modelData; onClicked: win.page = modelData }
            }
        }
        Actions {}
        StackLayout {
            Layout.fillWidth: true; Layout.fillHeight: true
            currentIndex: ["Dashboard","Trades","Journal","News","Setup"].indexOf(win.page)
            Screen {
                RowLayout {
                    spacing: 12
                    Card { title: "Balance"; Label2 { text: win.num(win.d.balance); font.pixelSize: 20 } }
                    Card { title: "Equity"; Label2 { text: win.num(win.d.equity); font.pixelSize: 20 } }
                    Card { title: "Margin level"; Label2 { text: win.d.marginLevel ? win.num(win.d.marginLevel) + "%" : "-"; font.pixelSize: 20 } }
                }
                GridLayout {
                    Layout.fillWidth: true; columns: width > 820 ? 3 : 2; columnSpacing: 12; rowSpacing: 12
                    Repeater {
                        model: win.d.cards || []
                        Card {
                            required property var modelData
                            title: modelData.symbol
                            Label2 { text: modelData.count ? modelData.count + " open, " + modelData.profit.toFixed(2) : "No open trade"; color: modelData.profit > 0 ? "#7cc4a0" : win.dim }
                            Spark { values: modelData.points }
                        }
                    }
                }
                Card {
                    title: "Bot report (Sogeking, Local AI, last decision)"
                    Label2 { text: win.d.report || "Appears here when Poneglyph's Trading window is on its Dashboard section."; Layout.fillWidth: true; wrapMode: Text.WordWrap; elide: Text.ElideNone }
                }
            }
            Screen {
                Flow { Layout.fillWidth: true; spacing: 8
                    Btn { text: "Close all in profits (includes yours)"; onClicked: win.ask(6515, "Close EVERY profitable trade on the account, including your own?") }
                }
                TradeList {}
            }
            Screen { Flow { Layout.fillWidth: true; spacing: 8
                Btn { text: "Refresh"; onClicked: win.run(6016) }
                Btn { text: "Open the journal folder"; onClicked: win.run(6017) } } }
            Screen { Card { title: "News from MetaTrader 5"
                Label2 { visible: !(win.d.news && win.d.news.length); text: "No news received"; color: win.dim }
                Repeater { model: win.d.news || []; Label2 { required property string modelData; text: modelData; Layout.fillWidth: true; wrapMode: Text.WordWrap } } } }
            Screen { Flow { Layout.fillWidth: true; spacing: 8
                Btn { text: "Set up the bridge for me"; onClicked: win.run(6018) }
                Btn { text: "Open the MetaTrader data folder"; onClicked: win.run(6019) }
                Btn { text: "Check the connection"; onClicked: win.run(6020) } } }
        }
    }

    Window {
        id: botOverlay
        width: 310; height: 520; x: 60; y: 80
        visible: false
        flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool | Qt.WindowDoesNotAcceptFocus
        color: "transparent"
        Rectangle {
            anchors.fill: parent; radius: 16; color: win.t.bg; border.color: "#20ffffff"
            DragHandler { target: null; onActiveChanged: if (active) botOverlay.startSystemMove() }
            ColumnLayout {
                anchors { fill: parent; margins: 12 }
                spacing: 8
                RowLayout { Label2 { text: "PG  Poneglyph BOT"; font.bold: true; Layout.fillWidth: true } Btn { text: "\u2715"; onClicked: botOverlay.visible = false } }
                ComboBox { id: view; Layout.fillWidth: true; model: ["Signal","Trades","Risk","News"] }
                StackLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true; currentIndex: view.currentIndex
                    ColumnLayout { Card { title: win.d.symbol || "No symbol"; Spark { values: win.d.cards && win.d.cards.length ? win.d.cards[0].points : [] } } Item { Layout.fillHeight: true } }
                    ColumnLayout { TradeList {} Item { Layout.fillHeight: true } }
                    ColumnLayout { Card { title: "Account"; Label2 { text: "Balance " + win.num(win.d.balance) } Label2 { text: "Equity " + win.num(win.d.equity) } } Item { Layout.fillHeight: true } }
                    ColumnLayout { Card { title: "News"; Repeater { model: (win.d.news || []).slice(0, 4); Label2 { required property string modelData; text: modelData; Layout.fillWidth: true } } } Item { Layout.fillHeight: true } }
                }
                Btn { text: "Close profitable positions"; Layout.fillWidth: true; onClicked: { win.requestActivate(); win.ask(6600, "Close every bot trade that is in profit?") } }
                Btn { text: "Close all bot trades"; Layout.fillWidth: true; onClicked: { win.requestActivate(); win.ask(6012, "Close ALL trades opened by the bot?") } }
            }
        }
    }
}
