import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Every shortcut, shown with `?`.
Rectangle {
    id: root
    color: "#cc000000"

    // The window owns whether help shows; assigning `visible` here would
    // break its binding and keep help from opening again.
    signal closeRequested()

    MouseArea {
        anchors.fill: parent
        onClicked: root.closeRequested()
    }

    Pane {
        anchors.centerIn: parent
        Material.roundedScale: theme.radius
        Material.background: "#f0141619"
        padding: 24

        ColumnLayout {
            spacing: 12
            Label {
                text: qsTr("Keyboard and mouse")
                font.pixelSize: 20
                font.weight: Font.DemiBold
            }
            GridLayout {
                columns: 2
                columnSpacing: 24
                rowSpacing: 6
                Repeater {
                    model: [
                        ["Space", qsTr("Play or pause (time runs towards today)")],
                        ["← / →", qsTr("Step back or forward in time (Shift: ten times further)")],
                        ["[ / ]", qsTr("Slower or faster playback")],
                        ["PgUp / PgDn", qsTr("Zoom the timeline in or out around the current time")],
                        ["1 – 6", qsTr("Show all of Earth history, Phanerozoic, Mesozoic, Cenozoic, Quaternary, last 150,000 years")],
                        ["N", qsTr("Jump to today")],
                        ["W A S D", qsTr("Turn the globe")],
                        ["+ / −", qsTr("Zoom in or out")],
                        ["Home", qsTr("Reset the view")],
                        ["B C I L R G", qsTr("Plate boundaries, coastlines, ice, sea level, relief, grid")],
                        ["F", qsTr("Full screen")],
                        ["?", qsTr("Show or hide this help")],
                        ["Q", qsTr("Quit")],
                        [qsTr("Drag"), qsTr("Turn the globe")],
                        [qsTr("Scroll"), qsTr("Zoom towards the pointer")],
                        [qsTr("Double-click"), qsTr("Zoom in (right button: out)")],
                        [qsTr("Scroll on timeline"), qsTr("Zoom in time")],
                        [qsTr("Shift-drag on timeline"), qsTr("Move along the timeline")],
                        [qsTr("Double-click a unit"), qsTr("Zoom the timeline to that period")]
                    ]
                    delegate: Item {
                        required property var modelData
                        required property int index
                        Layout.columnSpan: 2
                        Layout.fillWidth: true
                        implicitHeight: row.implicitHeight
                        implicitWidth: row.implicitWidth
                        RowLayout {
                            id: row
                            width: parent.width
                            Label {
                                text: modelData[0]
                                font.family: "monospace"
                                font.pixelSize: 13
                                color: Material.accent
                                Layout.preferredWidth: 190
                            }
                            Label {
                                text: modelData[1]
                                font.pixelSize: 13
                                Layout.preferredWidth: 460
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }
            }
            Label {
                Layout.preferredWidth: 650
                Layout.topMargin: 8
                wrapMode: Text.Wrap
                font.pixelSize: 11
                opacity: 0.55
                text: qsTr("Data: plate model by Müller et al. (2025), based on Cao et al. (2024), CC BY 4.0 · coastlines GSHHG 2.3.7 (Wessel & Smith) · relief SRTM15+ v2.7 (Tozer et al. 2019) · ice volume LR04 (Lisiecki & Raymo 2005) · timescale ICS 2024. Plate motion before 1.8 billion years ago, the shapes of the ice sheets, land colours and high sea levels drawn on today's topography are schematic.")
            }
        }
    }
}
