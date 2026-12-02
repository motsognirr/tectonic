import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Tectonic

ApplicationWindow {
    id: win
    width: 1440
    height: 920
    minimumWidth: 900
    minimumHeight: 600
    visible: true
    title: "Tectonic"
    color: "#08090c"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    property real speedFactor: 1.0
    readonly property var speeds: [0.125, 0.25, 0.5, 1, 2, 4, 8, 16]

    Settings {
        id: settings
        property alias boundaries: globe.showBoundaries
        property alias coastlines: globe.showCoastlines
        property alias grid: globe.showGrid
        property alias ice: globe.showIce
        property alias seaLevel: globe.showSeaLevel
        property alias relief: globe.showRelief
        property alias speedFactor: win.speedFactor
        property string language: ""
        property real time: 0
        property real viewOld: 4400
        property real viewYoung: 0
    }

    Component.onCompleted: {
        translator.languageOverride = settings.language
        timeline.setView(settings.viewOld, settings.viewYoung)
        backend.time = settings.time
    }
    Component.onDestruction: {
        if (!persistSettings)
            return
        settings.language = translator.languageOverride
        settings.time = backend.time
        settings.viewOld = timeline.viewOld
        settings.viewYoung = timeline.viewYoung
    }

    // Playback crosses the visible stretch of the timeline in 40 seconds at
    // normal speed, so it is as useful for 4 billion years as for 20,000.
    Binding {
        target: backend
        property: "speed"
        value: timeline.span / 40 * win.speedFactor
    }
    Binding {
        target: backend
        property: "eventWindow"
        value: timeline.span / 250
    }
    Connections {
        target: backend
        function onTimeChanged() {
            if (backend.playing)
                timeline.follow(backend.time)
        }
    }

    function stepTime(fraction) {
        backend.time = backend.time - timeline.span * fraction
        timeline.follow(backend.time)
    }
    function changeSpeed(delta) {
        var i = speeds.indexOf(speedFactor)
        if (i < 0) i = 3
        speedFactor = speeds[Math.max(0, Math.min(speeds.length - 1, i + delta))]
    }
    function preset(older, younger) {
        timeline.showRange(older, younger)
        if (backend.time > older || backend.time < younger)
            backend.time = older
    }
    function play() {
        if (!backend.playing && backend.time <= 0)
            backend.time = timeline.viewOld
        backend.togglePlaying()
    }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut { sequence: "Esc"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = false }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; onActivated: win.play() }
    Shortcut { sequence: "Right"; context: Qt.ApplicationShortcut; autoRepeat: true; onActivated: win.stepTime(0.005) }
    Shortcut { sequence: "Left"; context: Qt.ApplicationShortcut; autoRepeat: true; onActivated: win.stepTime(-0.005) }
    Shortcut { sequence: "Shift+Right"; context: Qt.ApplicationShortcut; autoRepeat: true; onActivated: win.stepTime(0.05) }
    Shortcut { sequence: "Shift+Left"; context: Qt.ApplicationShortcut; autoRepeat: true; onActivated: win.stepTime(-0.05) }
    Shortcut { sequence: "]"; context: Qt.ApplicationShortcut; onActivated: win.changeSpeed(1) }
    Shortcut { sequence: "["; context: Qt.ApplicationShortcut; onActivated: win.changeSpeed(-1) }
    Shortcut { sequence: "PgUp"; context: Qt.ApplicationShortcut; onActivated: timeline.zoomAround(backend.time, 0.5) }
    Shortcut { sequence: "PgDown"; context: Qt.ApplicationShortcut; onActivated: timeline.zoomAround(backend.time, 2.0) }
    Shortcut { sequence: "1"; context: Qt.ApplicationShortcut; onActivated: win.preset(backend.oldest, 0) }
    Shortcut { sequence: "2"; context: Qt.ApplicationShortcut; onActivated: win.preset(538.8, 0) }
    Shortcut { sequence: "3"; context: Qt.ApplicationShortcut; onActivated: win.preset(251.902, 66) }
    Shortcut { sequence: "4"; context: Qt.ApplicationShortcut; onActivated: win.preset(66, 0) }
    Shortcut { sequence: "5"; context: Qt.ApplicationShortcut; onActivated: win.preset(2.58, 0) }
    Shortcut { sequence: "6"; context: Qt.ApplicationShortcut; onActivated: win.preset(0.15, 0) }
    Shortcut { sequence: "N"; context: Qt.ApplicationShortcut; onActivated: { backend.playing = false; backend.time = 0; timeline.follow(0) } }
    Shortcut { sequence: "W"; context: Qt.ApplicationShortcut; autoRepeat: true; onActivated: globe.pan(0, 1) }
    Shortcut { sequence: "S"; context: Qt.ApplicationShortcut; autoRepeat: true; onActivated: globe.pan(0, -1) }
    Shortcut { sequence: "A"; context: Qt.ApplicationShortcut; autoRepeat: true; onActivated: globe.pan(-1, 0) }
    Shortcut { sequence: "D"; context: Qt.ApplicationShortcut; autoRepeat: true; onActivated: globe.pan(1, 0) }
    Shortcut { sequences: ["+", "="]; context: Qt.ApplicationShortcut; autoRepeat: true; onActivated: globe.zoomBy(0.8) }
    Shortcut { sequences: ["-", "_"]; context: Qt.ApplicationShortcut; autoRepeat: true; onActivated: globe.zoomBy(1.25) }
    Shortcut { sequence: "Home"; context: Qt.ApplicationShortcut; onActivated: globe.resetView() }
    Shortcut { sequence: "B"; context: Qt.ApplicationShortcut; onActivated: globe.showBoundaries = !globe.showBoundaries }
    Shortcut { sequence: "C"; context: Qt.ApplicationShortcut; onActivated: globe.showCoastlines = !globe.showCoastlines }
    Shortcut { sequence: "I"; context: Qt.ApplicationShortcut; onActivated: globe.showIce = !globe.showIce }
    Shortcut { sequence: "L"; context: Qt.ApplicationShortcut; onActivated: globe.showSeaLevel = !globe.showSeaLevel }
    Shortcut { sequence: "R"; context: Qt.ApplicationShortcut; onActivated: globe.showRelief = !globe.showRelief }
    Shortcut { sequence: "G"; context: Qt.ApplicationShortcut; onActivated: globe.showGrid = !globe.showGrid }
    Shortcut {
        sequences: ["F", "F11"]
        context: Qt.ApplicationShortcut
        onActivated: win.visibility = win.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
    }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        Globe {
            id: globe
            anchors.fill: parent
            anchors.bottomMargin: bottomBar.height - 12
            time: backend.time
        }

        InfoPanel {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 14
            width: 380
            onUnitClicked: (start, end) => timeline.showRange(start, end)
        }

        LayerPanel {
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 14
            width: 250
            globe: globe
        }

        Label {
            anchors.left: parent.left
            anchors.bottom: bottomBar.top
            anchors.margins: 14
            text: globe.pointerText
            font.pixelSize: 12
            opacity: 0.7
        }
        Label {
            anchors.right: parent.right
            anchors.bottom: bottomBar.top
            anchors.margins: 14
            text: qsTr("Altitude %1 km").arg(Math.round(globe.altitudeKm).toLocaleString(Qt.locale(), 'f', 0))
            font.pixelSize: 12
            opacity: 0.7
        }

        Pane {
            id: bottomBar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            Material.background: "#ee0d0f12"
            Material.elevation: 0
            Material.roundedScale: Material.NotRounded
            topPadding: 6
            bottomPadding: 10
            leftPadding: 18
            rightPadding: 18

            ColumnLayout {
                width: parent.width
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    RoundButton {
                        text: backend.playing ? "⏸" : "▶"
                        font.pixelSize: 16
                        highlighted: true
                        focusPolicy: Qt.NoFocus
                        onClicked: win.play()
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Play or pause (Space)")
                    }
                    ToolButton {
                        text: "−"
                        focusPolicy: Qt.NoFocus
                        onClicked: win.changeSpeed(-1)
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Slower ([)")
                    }
                    Label {
                        text: qsTr("Speed ×%1").arg(win.speedFactor.toLocaleString(Qt.locale(), 'f', win.speedFactor < 1 ? 3 : 0).replace(/[.,]?0+$/, ""))
                        font.pixelSize: 13
                        Layout.preferredWidth: 110
                        horizontalAlignment: Text.AlignHCenter
                    }
                    ToolButton {
                        text: "+"
                        focusPolicy: Qt.NoFocus
                        onClicked: win.changeSpeed(1)
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Faster (])")
                    }

                    Item { Layout.preferredWidth: 12 }

                    Repeater {
                        model: [
                            { label: qsTr("All of Earth history"), older: backend.oldest, younger: 0 },
                            { label: qsTr("Phanerozoic"), older: 538.8, younger: 0 },
                            { label: qsTr("Mesozoic"), older: 251.902, younger: 66 },
                            { label: qsTr("Cenozoic"), older: 66, younger: 0 },
                            { label: qsTr("Quaternary"), older: 2.58, younger: 0 },
                            { label: qsTr("Last 150,000 years"), older: 0.15, younger: 0 }
                        ]
                        delegate: Button {
                            required property var modelData
                            required property int index
                            text: modelData.label
                            flat: true
                            font.pixelSize: 12
                            font.capitalization: Font.MixedCase
                            focusPolicy: Qt.NoFocus
                            onClicked: win.preset(modelData.older, modelData.younger)
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Key %1").arg(index + 1)
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        text: backend.formatAge(timeline.viewOld, timeline.span >= 10 ? 1 : timeline.span >= 0.01 ? 0.001 : 0.000001)
                              + " – " + backend.formatAge(timeline.viewYoung, timeline.span >= 10 ? 1 : timeline.span >= 0.01 ? 0.001 : 0.000001)
                        font.pixelSize: 12
                        opacity: 0.6
                    }
                    ToolButton {
                        text: "?"
                        focusPolicy: Qt.NoFocus
                        onClicked: win.helpVisible = !win.helpVisible
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Keyboard and mouse (?)")
                    }
                }

                Timeline {
                    id: timeline
                    Layout.fillWidth: true
                }
            }
        }

        HelpOverlay {
            anchors.fill: parent
            visible: win.helpVisible
            onVisibleChanged: win.helpVisible = visible
        }

        Rectangle {
            anchors.fill: parent
            visible: backend.dataError !== ""
            color: "#ee08090c"
            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width - 80, 640)
                Label {
                    text: qsTr("Tectonic cannot start")
                    font.pixelSize: 22
                    font.weight: Font.DemiBold
                }
                Label {
                    Layout.fillWidth: true
                    text: backend.dataError
                    wrapMode: Text.Wrap
                    font.pixelSize: 14
                }
            }
        }
    }
}
