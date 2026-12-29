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

    readonly property var names: ["Home","Add-ons","Performance","Memory (4 GB)","Game Options","Backups","Settings","Help","Sogeking","Developers Lounge","Trading"]

    RowLayout {
        anchors.fill: parent; spacing: 0
        Rectangle {
            Layout.fillHeight: true; Layout.preferredWidth: 206; color: win.t.side
            ColumnLayout {
                anchors { fill: parent; margins: 12 }
                spacing: 10
                Label2 { text: "PONEGLYPH"; font.pixelSize: 18; font.bold: true; font.letterSpacing: 2 }
                Btn { text: "▶  Play"; primary: true; Layout.fillWidth: true }
                ListView {
                    id: nav
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                    model: win.names
                    highlightMoveDuration: 180
                    highlight: Rectangle { radius: 8; color: win.t.ctl; Rectangle { width: 3; height: parent.height; radius: 2; color: win.t.accent } }
                    delegate: ItemDelegate {
                        id: row
                        width: nav.width; height: 36
                        onClicked: nav.currentIndex = index
                        background: Rectangle { radius: 8; color: row.hovered ? "#186fc2bc" : "transparent" }
                        contentItem: Label2 { text: modelData; color: nav.currentIndex === index ? win.ink : win.dim; verticalAlignment: Text.AlignVCenter }
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 22
            spacing: 12
            TabBar {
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
            Label2 { text: win.names[nav.currentIndex]; font.pixelSize: 24; font.bold: true }
            StackLayout {
                Layout.fillWidth: true; Layout.fillHeight: true
                currentIndex: [0,6,7,8,1,9,2,10,11,3,4][nav.currentIndex] < 6 ? [0,6,7,8,1,9,2,10,11,3,4][nav.currentIndex] : 5

                Screen {  // 0 Home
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
                Screen {  // 4 Trading
                    RowLayout { Btn { text: "Start bot"; primary: true } Btn { text: "Pause" } Btn { text: "Close all bot trades" } Btn { text: "Show overlay"; onClicked: botOverlay.visible = !botOverlay.visible } }
                    RowLayout {
                        spacing: 12
                        Card { title: "Balance"; Label2 { text: "10016.29"; font.pixelSize: 20 } }
                        Card { title: "Equity"; Label2 { text: "10002.81"; font.pixelSize: 20 } }
                        Card { title: "Margin level"; Label2 { text: "19926%"; font.pixelSize: 20 } }
                    }
                    Card { title: "Market (sample)"; Spark {} }
                }
                Screen {  // 5 other screens
                    Card { title: win.names[nav.currentIndex]; Label2 { text: "Same style. Built after you approve the screens above."; color: win.dim } }
                }
            }
        }
    }

    Window {
        id: botOverlay
        width: 280; height: 420; x: 60; y: 80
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
                Card {
                    title: "XAUUSDm (sample)"
                    RowLayout { Ring {} Label2 { text: "Buy"; font.pixelSize: 24; font.bold: true; color: "#7cc4a0"; Layout.fillWidth: true } Label2 { text: "3597.57" } }
                    Spark {}
                }
                Item { Layout.fillHeight: true }
                Btn { text: "Check now (no order is placed)"; primary: true; Layout.fillWidth: true }
            }
        }
    }
}
