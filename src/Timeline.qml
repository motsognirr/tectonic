import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The time slider and the geological timescale under it. Scroll over the
// scale to zoom in time, drag with the middle button (or Shift) to pan,
// click or drag to move through time, double-click a unit to zoom to it.
Item {
    id: root

    property real viewOld: backend.oldest
    property real viewYoung: 0
    readonly property real span: viewOld - viewYoung
    readonly property real minSpan: 0.002
    readonly property int rowHeight: 19
    readonly property int tickHeight: 18
    readonly property var rowNames: [qsTr("Eon"), qsTr("Era"), qsTr("Period"), qsTr("Epoch"), qsTr("Ice ages")]
    property var iceSamples: []

    implicitHeight: slider.implicitHeight + chart.height + 4

    function xOf(t) { return chart.width * (viewOld - t) / span }
    function tOf(x) { return viewOld - x / chart.width * span }

    function setView(older, younger) {
        var s = Math.min(backend.oldest, Math.max(minSpan, older - younger))
        var mid = (older + younger) / 2
        var o = mid + s / 2, y = mid - s / 2
        if (y < 0) { y = 0; o = s }
        if (o > backend.oldest) { o = backend.oldest; y = o - s }
        viewOld = o
        viewYoung = y
    }
    function zoomAround(t, factor) {
        setView(t + (viewOld - t) * factor, t - (t - viewYoung) * factor)
    }
    function showRange(older, younger) {
        var pad = (older - younger) * 0.03
        setView(older + pad, Math.max(0, younger - pad))
    }
    // Pages the view when t leaves it, leaving most of the new view ahead of
    // t in the direction it was moving.
    function follow(t) {
        if (t > viewOld)
            setView(t + span * 0.9, t - span * 0.1)
        else if (t < viewYoung)
            setView(t + span * 0.1, t - span * 0.9)
    }
    function unitAt(level, t) {
        var units = backend.units
        for (var i = 0; i < units.length; ++i) {
            var u = units[i]
            if (u.level === level && t <= u.start && t >= u.end)
                return u
        }
        return null
    }
    function glaciationAt(t) {
        var g = backend.glaciations
        for (var i = 0; i < g.length; ++i)
            if (t <= g[i].start && t >= g[i].end)
                return g[i]
        return null
    }

    onViewOldChanged: refresh.restart()
    onViewYoungChanged: refresh.restart()
    onWidthChanged: refresh.restart()
    Connections {
        target: backend
        function onLanguageChanged() { chart.requestPaint() }
    }
    Timer {
        id: refresh
        interval: 1
        onTriggered: {
            root.iceSamples = backend.iceCurve(root.viewOld, root.viewYoung, Math.max(2, Math.floor(chart.width / 2)))
            chart.requestPaint()
        }
    }

    Slider {
        id: slider
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: -leftPadding
        anchors.rightMargin: -rightPadding
        from: root.viewOld
        to: root.viewYoung
        value: backend.time
        stepSize: 0
        focusPolicy: Qt.NoFocus
        onMoved: backend.time = value
    }

    Canvas {
        id: chart
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: slider.bottom
        anchors.topMargin: 2
        height: root.rowHeight * 5 + root.tickHeight
        renderStrategy: Canvas.Cooperative

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.clearRect(0, 0, width, height)
            ctx.font = "11px sans-serif"
            ctx.textBaseline = "middle"
            var units = backend.units
            for (var level = 0; level < 4; ++level) {
                var y = level * root.rowHeight
                ctx.fillStyle = "rgba(255,255,255,0.04)"
                ctx.fillRect(0, y, width, root.rowHeight - 2)
                for (var i = 0; i < units.length; ++i) {
                    var u = units[i]
                    if (u.level !== level || u.end > root.viewOld || u.start < root.viewYoung)
                        continue
                    var x0 = Math.max(0, root.xOf(u.start))
                    var x1 = Math.min(width, root.xOf(u.end))
                    if (x1 - x0 < 0.5)
                        continue
                    ctx.fillStyle = u.color
                    ctx.fillRect(x0, y, x1 - x0, root.rowHeight - 2)
                    ctx.fillStyle = "rgba(0,0,0,0.35)"
                    ctx.fillRect(x1 - 1, y, 1, root.rowHeight - 2)
                    var label = u.name
                    var w = ctx.measureText(label).width
                    if (w + 8 > x1 - x0) {
                        label = label.substring(0, 2)
                        w = ctx.measureText(label).width
                        if (w + 6 > x1 - x0)
                            continue
                    }
                    ctx.fillStyle = luminance(u.color) > 0.45 ? "#15161a" : "#ffffff"
                    ctx.fillText(label, (x0 + x1) / 2 - w / 2, y + (root.rowHeight - 2) / 2 + 0.5)
                }
            }

            // Ice ages: how glaciated the Earth was, as a filled curve.
            var iy = 4 * root.rowHeight
            var ih = root.rowHeight - 2
            ctx.fillStyle = "rgba(255,255,255,0.04)"
            ctx.fillRect(0, iy, width, ih)
            var samples = root.iceSamples
            if (samples.length > 1) {
                var step = width / samples.length
                for (var k = 0; k < samples.length; ++k) {
                    var v = samples[k]
                    if (v <= 0.001)
                        continue
                    ctx.fillStyle = Qt.rgba(0.62, 0.85, 1.0, 0.35 + 0.65 * v)
                    ctx.fillRect(k * step, iy + ih * (1 - v), step + 0.5, ih * v)
                }
            }
            var glaciations = backend.glaciations
            ctx.fillStyle = "#e8f6ff"
            for (var g = 0; g < glaciations.length; ++g) {
                var gl = glaciations[g]
                if (gl.end > root.viewOld || gl.start < root.viewYoung)
                    continue
                var gx0 = Math.max(0, root.xOf(gl.start)), gx1 = Math.min(width, root.xOf(gl.end))
                var gw = ctx.measureText(gl.name).width
                if (gw + 8 < gx1 - gx0) {
                    ctx.fillStyle = "rgba(10,20,30,0.75)"
                    ctx.fillText(gl.name, (gx0 + gx1) / 2 - gw / 2 + 1, iy + ih / 2 + 1.5)
                    ctx.fillStyle = "#ffffff"
                    ctx.fillText(gl.name, (gx0 + gx1) / 2 - gw / 2, iy + ih / 2 + 0.5)
                }
            }

            // Ticks at a round step, about one per 110 pixels.
            var target = root.span * 110 / Math.max(1, width)
            var p = Math.pow(10, Math.floor(Math.log(target) / Math.LN10))
            var tick = p
            if (target / p > 5) tick = 10 * p
            else if (target / p > 2) tick = 5 * p
            else if (target / p > 1) tick = 2 * p
            var ty = 5 * root.rowHeight
            ctx.fillStyle = "rgba(255,255,255,0.6)"
            ctx.strokeStyle = "rgba(255,255,255,0.35)"
            ctx.textBaseline = "top"
            var first = Math.ceil(root.viewYoung / tick) * tick
            for (var t = first; t <= root.viewOld + 1e-9; t += tick) {
                var tx = Math.round(root.xOf(t)) + 0.5
                ctx.beginPath()
                ctx.moveTo(tx, ty)
                ctx.lineTo(tx, ty + 4)
                ctx.stroke()
                var text = backend.formatAge(t, tick)
                var tw = ctx.measureText(text).width
                ctx.fillText(text, Math.min(width - tw, Math.max(0, tx - tw / 2)), ty + 5)
            }
        }

        function luminance(color) {
            var c = Qt.color(color)
            return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton | Qt.MiddleButton
            hoverEnabled: true
            preventStealing: true
            property real panStart: 0
            property real panOld: 0
            property bool panning: false

            onPressed: (m) => {
                panning = m.button === Qt.MiddleButton || (m.modifiers & Qt.ShiftModifier)
                if (panning) {
                    panStart = m.x
                    panOld = root.viewOld
                } else {
                    backend.time = Math.min(root.viewOld, Math.max(root.viewYoung, root.tOf(m.x)))
                }
            }
            onPositionChanged: (m) => {
                if (pressed && panning) {
                    var dt = (m.x - panStart) / chart.width * root.span
                    root.setView(panOld + dt, panOld + dt - root.span)
                } else if (pressed) {
                    backend.time = Math.min(root.viewOld, Math.max(root.viewYoung, root.tOf(m.x)))
                }
                tip.update(m.x, m.y)
            }
            onExited: tip.visible = false
            onDoubleClicked: (m) => {
                var row = Math.floor(m.y / root.rowHeight)
                var t = root.tOf(m.x)
                var target = row < 4 ? root.unitAt(row, t) : root.glaciationAt(t)
                if (target)
                    root.showRange(target.start, target.end)
            }
            onWheel: (w) => {
                var steps = (w.angleDelta.y || w.angleDelta.x) / 120
                root.zoomAround(root.tOf(w.x), Math.pow(0.8, steps))
            }
        }

        ToolTip {
            id: tip
            delay: 300
            function update(x, y) {
                var row = Math.floor(y / root.rowHeight)
                var t = root.tOf(x)
                var target = row < 4 ? root.unitAt(row, t) : (row === 4 ? root.glaciationAt(t) : null)
                if (!target) {
                    visible = false
                    return
                }
                text = root.rowNames[row] + ": " + target.name + "\n" +
                       backend.formatAge(target.start, target.start >= 1 ? 1 : 0.001) + " – " +
                       backend.formatAge(target.end, target.end >= 1 || target.end === 0 ? 1 : 0.001) +
                       "\n" + qsTr("Double-click to zoom in")
                x = Math.min(chart.width - implicitWidth, Math.max(0, x - implicitWidth / 2))
                y = -implicitHeight - 6
                visible = true
            }
        }
    }

    // The current time across the slider and the scale.
    Rectangle {
        x: root.xOf(backend.time) - 1
        y: chart.y - 2
        width: 2
        height: chart.height - root.tickHeight + 2
        color: "white"
        opacity: 0.9
        visible: backend.time <= root.viewOld && backend.time >= root.viewYoung
    }
}
