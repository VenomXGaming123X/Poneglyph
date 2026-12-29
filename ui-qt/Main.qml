import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Shapes

ApplicationWindow {
    id: win
    required property var themes
    property int themeIndex: 0
    readonly property var t: themes[themeIndex]
    readonly property color glow: "#63c3bd"
    width: 1160; height: 740; minimumWidth: 940; minimumHeight: 640
    visible: true
    title: "Poneglyph - Qt 6 preview (not connected)"
    color: t.bg
    font.family: "Segoe UI Variable Text"
    font.pixelSize: 14
    Behavior on color { ColorAnimation { duration: 260 } }

    component Label2: Text { color: win.t.text; renderType: Text.QtRendering }
    component Card: Rectangle {
        id: card
        default property alias content: col.data
        property string title
        Layout.fillWidth: true; Layout.alignment: Qt.AlignTop
        implicitHeight: col.implicitHeight + 36
        radius: 16; color: win.t.side
        border.color: Qt.alpha(win.t.border, 0.45)
        ColumnLayout {
            id: col
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 18 }
            spacing: 12
            Label2 { text: card.title; color: win.t.accent; font.bold: true }
        }
    }
    component Toggle: RowLayout {
        property alias label: name.text
        property bool on: true
        Layout.fillWidth: true
        Label2 { id: name; Layout.fillWidth: true }
        Switch {
            id: sw; checked: parent.on
            indicator: Rectangle {
                implicitWidth: 42; implicitHeight: 24; radius: 12
                color: sw.checked ? win.t.accent : win.t.lo
                border.width: sw.hovered || sw.visualFocus ? 2 : 0; border.color: win.glow
                Behavior on color { ColorAnimation { duration: 180 } }
                Rectangle {
                    y: 4; width: 16; height: 16; radius: 8
                    x: sw.checked ? 22 : 4
                    color: sw.checked ? win.t.onAccent : win.t.dim
                    Behavior on x { SpringAnimation { spring: 4; damping: 0.35 } }
                }
            }
        }
    }
    component Drop: ComboBox {
        id: box
        Layout.fillWidth: true; implicitHeight: 38
        contentItem: Label2 { text: box.displayText; leftPadding: 12; verticalAlignment: Text.AlignVCenter }
        background: Rectangle {
            radius: 10; color: win.t.lo
            border.color: box.hovered || box.visualFocus ? win.glow : Qt.alpha(win.t.border, 0.6)
            Behavior on border.color { ColorAnimation { duration: 140 } }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0
        Rectangle {
            Layout.fillHeight: true; Layout.preferredWidth: 220
            color: win.t.side
            ColumnLayout {
                anchors { fill: parent; margins: 14 }
                spacing: 2
                Label2 { text: "PONEGLYPH"; font.pixelSize: 20; font.bold: true; font.letterSpacing: 2; Layout.bottomMargin: 14 }
                ListView {
                    id: nav
                    Layout.fillWidth: true; Layout.fillHeight: true
                    clip: true
                    currentIndex: 6
                    model: ["Home","Add-ons","Performance","Memory (4 GB)","Game Options","Backups","Settings","Help","Sogeking","Developers Lounge","Trading"]
                    highlightMoveDuration: 180
                    highlight: Rectangle { radius: 10; color: Qt.alpha(win.t.accent, 0.14) }
                    delegate: ItemDelegate {
                        id: row
                        width: nav.width; height: 38
                        onClicked: nav.currentIndex = index
                        background: Rectangle { radius: 10; color: row.hovered ? Qt.alpha(win.glow, 0.10) : "transparent" }
                        contentItem: Label2 { text: modelData; verticalAlignment: Text.AlignVCenter; color: nav.currentIndex === index ? win.t.accent : win.t.dim }
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 24
            spacing: 16
            RowLayout {
                Label2 { text: nav.model[nav.currentIndex]; font.pixelSize: 24; font.bold: true; Layout.fillWidth: true }
                Shape {
                    Layout.preferredWidth: 28; Layout.preferredHeight: 28
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: win.glow; strokeWidth: 3; fillColor: "transparent"; capStyle: ShapePath.RoundCap
                        PathAngleArc { centerX: 14; centerY: 14; radiusX: 11; radiusY: 11; startAngle: 0; sweepAngle: 100 }
                    }
                    RotationAnimator on rotation { from: 0; to: 360; duration: 1100; loops: Animation.Infinite }
                }
            }
            GridLayout {
                columns: 2; columnSpacing: 16; rowSpacing: 16
                Layout.fillWidth: true
                Card {
                    title: "Look"
                    Drop { model: win.themes.map(x => x.name); currentIndex: win.themeIndex; onActivated: i => win.themeIndex = i }
                    Toggle { label: "Bold text"; on: false }
                    Toggle { label: "Welcome note" }
                }
                Card {
                    title: "Engine"
                    Toggle { label: "Poneglyph engine" }
                    Toggle { label: "Load add-ons" }
                    Drop { model: ["Log detail: Normal", "Log detail: Detailed"] }
                }
                Card {
                    title: "While playing"
                    Toggle { label: "Hide in tray while playing" }
                    Toggle { label: "Explain how the game ended" }
                }
                Card {
                    title: "Live graph (sample numbers)"
                    Item {
                        id: graph
                        Layout.fillWidth: true; Layout.preferredHeight: 80
                        property var values: Array.from({length: 60}, (_, i) => 0.5 + 0.3 * Math.sin(i / 5))
                        property int step: 60
                        Timer {
                            interval: 120; running: true; repeat: true
                            onTriggered: {
                                graph.step++
                                graph.values = graph.values.slice(1).concat(0.5 + 0.3 * Math.sin(graph.step / 5) + 0.1 * Math.random())
                            }
                        }
                        Shape {
                            anchors.fill: parent
                            preferredRendererType: Shape.CurveRenderer
                            ShapePath {
                                strokeColor: win.glow; strokeWidth: 2; fillColor: "transparent"
                                PathPolyline { path: graph.values.map((v, i) => Qt.point(i * graph.width / 59, graph.height * (1 - v))) }
                            }
                        }
                    }
                }
            }
            Item { Layout.fillHeight: true }
        }
    }
}
