import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// What the Earth is like at the current time: when it is, where it sits in
// the geological timescale, ice and sea level, and what is happening.
Pane {
    id: root
    Material.roundedScale: theme.radius
    Material.background: "#d9101216"
    Material.elevation: 0
    padding: 16

    signal unitClicked(real start, real end)

    function textColorOn(color) {
        var c = Qt.color(color)
        return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b > 0.45 ? "#15161a" : "white"
    }

    // The time heading keeps one size and one line while the time runs: it is
    // sized once per language so the longest form it can take fits ("for
    // 3,888 billion years ago"), and its digits are all the same width.
    // Otherwise it would wrap for some times and not others, and everything
    // under it would jump.
    FontMetrics {
        id: headingMetrics
        font.family: heading.font.family
        font.pixelSize: 26
        font.weight: Font.DemiBold
        font.features: { "tnum": 1 }
    }
    readonly property real headingSize: {
        translator.language  // the wording and number format change with it
        var widest = 1
        for (const ma of [0.88888, 8.88, 88.8, 888, 3888])
            widest = Math.max(widest, headingMetrics.advanceWidth(backend.timeTextAt(ma)))
        return Math.min(26, Math.floor(26 * 0.97 * heading.width / widest))
    }

    ColumnLayout {
        width: parent.width
        spacing: 8

        Label {
            id: heading
            text: backend.timeText
            font.pixelSize: root.headingSize
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
            Layout.fillWidth: true
            // Never wraps; shrinks rather than overflow if a form is wider
            // than the measured ones.
            wrapMode: Text.NoWrap
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 12
        }
        Label {
            text: backend.timeShort
            visible: text !== ""
            opacity: 0.6
            font.pixelSize: 13
        }

        Flow {
            Layout.fillWidth: true
            spacing: 4
            Repeater {
                model: backend.chain
                delegate: Rectangle {
                    required property var modelData
                    width: chipLabel.implicitWidth + 14
                    height: chipLabel.implicitHeight + 8
                    radius: Math.min(4, theme.radius)
                    color: modelData.color
                    Label {
                        id: chipLabel
                        anchors.centerIn: parent
                        text: parent.modelData.name
                        color: root.textColorOn(parent.modelData.color)
                        font.pixelSize: 13
                        font.weight: Font.Medium
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.unitClicked(parent.modelData.start, parent.modelData.end)
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            visible: backend.glaciation !== ""
            Label {
                text: "❄"
                color: "#a8dcff"
                font.pixelSize: 18
            }
            Label {
                text: backend.glaciation
                color: "#cfeeff"
                font.pixelSize: 14
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 14
            Label {
                text: qsTr("Sea level %1 m").arg((backend.seaLevel >= 0.5 ? "+" : "") +
                                                 Math.round(backend.seaLevel).toLocaleString(Qt.locale(), 'f', 0))
                opacity: 0.85
                font.pixelSize: 13
            }
            Label {
                text: qsTr("Ice")
                opacity: 0.85
                font.pixelSize: 13
            }
            Rectangle {
                Layout.preferredWidth: 90
                height: 6
                radius: 3
                color: "#30ffffff"
                Rectangle {
                    width: parent.width * backend.iceIntensity
                    height: parent.height
                    radius: 3
                    color: "#a8dcff"
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            visible: backend.schematic
            color: "#33f5a623"
            border.color: "#80f5a623"
            radius: Math.min(4, theme.radius)
            implicitHeight: warning.implicitHeight + 14
            Label {
                id: warning
                anchors.fill: parent
                anchors.margins: 7
                wrapMode: Text.Wrap
                font.pixelSize: 12
                color: "#ffd9a0"
                text: qsTr("Before %1 million years ago no reliable plate reconstruction exists. Continents are shown where crust of that age survives today, and their motion is schematic.")
                      .arg(Math.round(backend.modelStart).toLocaleString(Qt.locale(), 'f', 0))
            }
        }

        Repeater {
            model: backend.events
            delegate: Label {
                required property string modelData
                Layout.fillWidth: true
                text: "•  " + modelData
                wrapMode: Text.Wrap
                font.pixelSize: 13
                opacity: 0.9
            }
        }
    }
}
