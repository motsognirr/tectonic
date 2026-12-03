import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Which layers the globe draws, a legend for the plate boundaries, and the
// interface language.
Pane {
    id: root
    required property var globe
    Material.roundedScale: theme.radius
    Material.background: "#d9101216"
    Material.elevation: 0
    padding: 10

    component LayerSwitch: Switch {
        property string key
        Layout.fillWidth: true
        font.pixelSize: 13
        Label {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: parent.key
            opacity: 0.45
            font.pixelSize: 11
        }
    }

    component LegendLine: RowLayout {
        property color color
        property string label
        spacing: 8
        Rectangle { width: 18; height: 3; color: parent.color; radius: 1 }
        Label { text: parent.label; font.pixelSize: 12; opacity: 0.85 }
    }

    ColumnLayout {
        width: parent.width
        spacing: 0

        LayerSwitch {
            text: qsTr("Plate boundaries")
            key: "B"
            checked: root.globe.showBoundaries
            onToggled: root.globe.showBoundaries = checked
        }
        ColumnLayout {
            visible: root.globe.showBoundaries
            Layout.leftMargin: 14
            Layout.bottomMargin: 4
            spacing: 2
            LegendLine { color: "#ff5c3d"; label: qsTr("Spreading ridge") }
            LegendLine { color: "#6b9eff"; label: qsTr("Subduction zone") }
            LegendLine { color: "#59eb80"; label: qsTr("Transform fault") }
            LegendLine { color: "#ebe6d9"; label: qsTr("Other boundary") }
        }
        LayerSwitch {
            text: qsTr("Coastlines")
            key: "C"
            checked: root.globe.showCoastlines
            onToggled: root.globe.showCoastlines = checked
        }
        LayerSwitch {
            text: qsTr("Ice and snow")
            key: "I"
            checked: root.globe.showIce
            onToggled: root.globe.showIce = checked
        }
        LayerSwitch {
            text: qsTr("Sea level changes")
            key: "L"
            checked: root.globe.showSeaLevel
            onToggled: root.globe.showSeaLevel = checked
        }
        LayerSwitch {
            text: qsTr("Relief")
            key: "R"
            checked: root.globe.showRelief
            onToggled: root.globe.showRelief = checked
        }
        LayerSwitch {
            text: qsTr("Latitude grid")
            key: "G"
            checked: root.globe.showGrid
            onToggled: root.globe.showGrid = checked
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 6
            Label {
                text: qsTr("Language")
                font.pixelSize: 13
                opacity: 0.8
            }
            ComboBox {
                id: language
                Layout.fillWidth: true
                font.pixelSize: 13
                textRole: "label"
                valueRole: "code"
                model: [
                    { label: qsTr("Automatic"), code: "" },
                    { label: "Svenska", code: "sv" },
                    { label: "English", code: "en" }
                ]
                // The labels are translated, so a language change rebuilds the
                // model and resets the selection; pick the language again then,
                // and when the saved language is applied at startup.
                function sync() { currentIndex = Math.max(0, indexOfValue(translator.languageOverride)) }
                Component.onCompleted: sync()
                onModelChanged: sync()
                onActivated: translator.languageOverride = currentValue
                Connections {
                    target: translator
                    function onChanged() { language.sync() }
                }
            }
        }
    }
}
