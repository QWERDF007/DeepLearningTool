import QtQuick
import QtQuick.Controls

import quickui

Item {
    id: control

    property var heatmapData: ({})
    property string title: ""
    property string xLabel: ""
    property string yLabel: ""
    property bool reverseY: false
    property bool showPercent: true
    property string valueFormat: "decimal"
    property string emptyText: qsTr("暂无统计数据")

    readonly property color textPrimaryColor: QuiColor.FontPrimary
    readonly property color borderHighlightColor: QuiColor.FontPrimary
    readonly property int tickFontSize: QuiFont.Caption.pixelSize > 0 ? QuiFont.Caption.pixelSize : 12
    readonly property string canvasFontFamily: {
        var family = QuiFont.Caption.family
        return family && family.length > 0 ? ("\"" + family + "\", sans-serif") : "sans-serif"
    }
    readonly property string tickFontCss: tickFontSize + "px " + canvasFontFamily
    readonly property string titleFontCss: "bold " + (tickFontSize + 1) + "px " + canvasFontFamily

    readonly property var paletteStops: [
        [49, 54, 149],
        [69, 117, 180],
        [116, 173, 209],
        [171, 217, 233],
        [224, 243, 248],
        [255, 255, 191],
        [254, 224, 144],
        [253, 174, 97],
        [244, 109, 67],
        [215, 48, 39],
        [165, 0, 38]
    ]

    function hasValidData() {
        var data = control.heatmapData
        if (!data || typeof data !== "object")
            return false
        var hasSeq = function(seq, minLen) {
            return !!seq && typeof seq === "object"
                   && typeof seq.length === "number" && seq.length >= minLen
        }
        return hasSeq(data.xEdges, 2)
                && hasSeq(data.yEdges, 2)
                && hasSeq(data.cells, 1)
                && Number(data.totalCount || 0) > 0
    }

    function formatNumber(value, formatKind) {
        var num = Number(value)
        if (!isFinite(num))
            return ""
        if (formatKind === "percent")
            return (num * 100).toFixed(1) + "%"
        if (formatKind === "integer")
            return Math.round(num).toLocaleString(Qt.locale("zh_CN"), "f", 0)
        if (Math.abs(num) >= 1000)
            return Number(num.toPrecision(5)).toLocaleString(Qt.locale("zh_CN"), "f", 1).replace(/\.0$/, "")
        if (Math.abs(num) >= 1)
            return String(Number(num.toPrecision(5)))
        if (num === 0)
            return "0"
        return String(Number(num.toPrecision(4)))
    }

    function interpolateColor(ratio) {
        var stops = control.paletteStops
        var t = Math.max(0, Math.min(1, Number(ratio) || 0))
        var scaled = t * (stops.length - 1)
        var idx = Math.min(stops.length - 2, Math.floor(scaled))
        var frac = scaled - idx
        var c0 = stops[idx]
        var c1 = stops[idx + 1]
        var r = Math.round(c0[0] + (c1[0] - c0[0]) * frac)
        var g = Math.round(c0[1] + (c1[1] - c0[1]) * frac)
        var b = Math.round(c0[2] + (c1[2] - c0[2]) * frac)
        return "rgb(" + r + "," + g + "," + b + ")"
    }

    QtObject {
        id: d

        property var countMap: ({})
        property int nx: 0
        property int ny: 0
        property int peakCount: 0
        property int totalCount: 0
        property real plotX: 0
        property real plotY: 0
        property real plotW: 0
        property real plotH: 0
        property int hoverX: -1
        property int hoverY: -1
    }

    function rebuildIndex() {
        d.hoverX = -1
        d.hoverY = -1
        if (!control.hasValidData()) {
            d.countMap = ({})
            d.nx = 0
            d.ny = 0
            d.peakCount = 0
            d.totalCount = 0
            canvas.requestPaint()
            return
        }

        var data = control.heatmapData
        var cells = data.cells
        var map = ({})
        var peak = 0
        for (var i = 0; i < cells.length; ++i) {
            var c = cells[i]
            var count = Number(c.count || 0)
            if (count <= 0)
                continue
            map[c.x + "," + c.y] = count
            if (count > peak)
                peak = count
        }
        d.countMap = map
        d.nx = data.xEdges.length - 1
        d.ny = data.yEdges.length - 1
        d.peakCount = Math.max(1, Number(data.peakCount || peak))
        d.totalCount = Number(data.totalCount || 0)
        canvas.requestPaint()
    }

    onHeatmapDataChanged: control.rebuildIndex()
    onReverseYChanged: canvas.requestPaint()
    onXLabelChanged: canvas.requestPaint()
    onYLabelChanged: canvas.requestPaint()
    onTextPrimaryColorChanged: canvas.requestPaint()
    onTickFontCssChanged: canvas.requestPaint()
    onVisibleChanged: {
        if (visible)
            canvas.requestPaint()
    }
    Component.onCompleted: control.rebuildIndex()

    Canvas {
        id: canvas
        anchors.fill: parent
        antialiasing: true

        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        onPaint: {
            var ctx = getContext("2d")
            if (!ctx)
                return

            var w = Math.floor(width)
            var h = Math.floor(height)
            ctx.clearRect(0, 0, w, h)

            if (w <= 20 || h <= 20 || !control.hasValidData()) {
                d.plotW = 0
                d.plotH = 0
                return
            }

            var data = control.heatmapData
            var xEdges = data.xEdges
            var yEdges = data.yEdges
            var nx = d.nx
            var ny = d.ny
            var peak = d.peakCount

            ctx.font = control.tickFontCss

            var maxYLabelW = 0
            for (var yi = 0; yi < ny; ++yi) {
                var yMid = (Number(yEdges[yi]) + Number(yEdges[yi + 1])) * 0.5
                var yText = control.formatNumber(yMid, control.valueFormat)
                var measured = ctx.measureText(yText).width
                if (measured > maxYLabelW)
                    maxYLabelW = measured
            }

            var peakLabelText = control.formatNumber(peak, "integer")
            var legendHeaderW = ctx.measureText(qsTr("数量")).width
            var peakLabelW = ctx.measureText(peakLabelText).width

            var leftMargin = Math.max(76, Math.ceil(maxYLabelW) + (control.yLabel.length > 0 ? 36 : 16))
            var rightMargin = Math.max(88, 18 + 14 + Math.max(Math.ceil(legendHeaderW), 6 + Math.ceil(peakLabelW)) + 8)
            var topMargin = control.title.length > 0 ? 34 : 16
            var bottomMargin = control.xLabel.length > 0 ? 56 : 32

            var availW = Math.max(40, w - leftMargin - rightMargin)
            var availH = Math.max(40, h - topMargin - bottomMargin)
            var plotW = Math.min(availW, availH * 1.4)
            var plotH = availH
            var plotX = Math.floor(leftMargin + (availW - plotW) * 0.5)
            var plotY = Math.floor(topMargin)

            d.plotX = plotX
            d.plotY = plotY
            d.plotW = plotW
            d.plotH = plotH

            // 1. 标题
            if (control.title.length > 0) {
                ctx.fillStyle = control.textPrimaryColor.toString()
                ctx.font = control.titleFontCss
                ctx.textAlign = "center"
                ctx.textBaseline = "middle"
                ctx.fillText(control.title, plotX + plotW * 0.5, 16)
            }

            // 2. 低值底色铺满绘图区
            ctx.fillStyle = control.interpolateColor(0)
            ctx.fillRect(plotX, plotY, plotW, plotH)

            // 3. 绘制非零网格单元（整数对齐边界避免缝隙）
            var cells = data.cells
            for (var i = 0; i < cells.length; ++i) {
                var cell = cells[i]
                var count = Number(cell.count || 0)
                if (count <= 0)
                    continue
                var ix = Number(cell.x)
                var iy = Number(cell.y)
                if (ix < 0 || ix >= nx || iy < 0 || iy >= ny)
                    continue

                var visualRow = control.reverseY ? iy : (ny - 1 - iy)
                var x0 = Math.floor(plotX + (ix / nx) * plotW)
                var x1 = Math.floor(plotX + ((ix + 1) / nx) * plotW)
                var y0 = Math.floor(plotY + (visualRow / ny) * plotH)
                var y1 = Math.floor(plotY + ((visualRow + 1) / ny) * plotH)

                ctx.fillStyle = control.interpolateColor(count / peak)
                ctx.fillRect(x0, y0, Math.max(1, x1 - x0), Math.max(1, y1 - y0))
            }

            // 4. 绘制坐标轴刻度（字体颜色与字号对齐 Chart.js / 评估图表）
            ctx.fillStyle = control.textPrimaryColor.toString()
            ctx.font = control.tickFontCss

            var cellW = plotW / nx
            var minXGap = 68
            var xStep = Math.max(1, Math.ceil(minXGap / Math.max(1, cellW)))
            ctx.textAlign = "center"
            ctx.textBaseline = "top"
            for (var tx = 0; tx < nx; tx += xStep) {
                var xCenter = plotX + (tx + 0.5) * cellW
                var xVal = (Number(xEdges[tx]) + Number(xEdges[tx + 1])) * 0.5
                ctx.fillText(control.formatNumber(xVal, control.valueFormat), xCenter, plotY + plotH + 6)
            }

            var cellH = plotH / ny
            var minYGap = 24
            var yStep = Math.max(1, Math.ceil(minYGap / Math.max(1, cellH)))
            ctx.textAlign = "right"
            ctx.textBaseline = "middle"
            for (var ty = 0; ty < ny; ty += yStep) {
                var vRow = control.reverseY ? ty : (ny - 1 - ty)
                var yCenter = plotY + (vRow + 0.5) * cellH
                var yVal = (Number(yEdges[ty]) + Number(yEdges[ty + 1])) * 0.5
                ctx.fillText(control.formatNumber(yVal, control.valueFormat), plotX - 6, yCenter)
            }

            // 5. 坐标轴标题
            ctx.font = control.tickFontCss
            if (control.xLabel.length > 0) {
                ctx.textAlign = "center"
                ctx.textBaseline = "bottom"
                ctx.fillText(control.xLabel, plotX + plotW * 0.5, h - 4)
            }
            if (control.yLabel.length > 0) {
                ctx.save()
                ctx.translate(16, plotY + plotH * 0.5)
                ctx.rotate(-Math.PI / 2)
                ctx.textAlign = "center"
                ctx.textBaseline = "middle"
                ctx.fillText(control.yLabel, 0, 0)
                ctx.restore()
            }

            // 6. 右侧连续色阶图例条 (visualMap)
            var barW = 14
            var barH = Math.min(160, Math.max(60, plotH * 0.45))
            var barX = plotX + plotW + 18
            var barY = Math.floor(plotY + (plotH - barH) * 0.5)

            var grad = ctx.createLinearGradient(barX, barY + barH, barX, barY)
            var stops = control.paletteStops
            for (var s = 0; s < stops.length; ++s) {
                grad.addColorStop(s / (stops.length - 1), control.interpolateColor(s / (stops.length - 1)))
            }
            ctx.fillStyle = grad
            ctx.fillRect(barX, barY, barW, barH)

            ctx.fillStyle = control.textPrimaryColor.toString()
            ctx.font = control.tickFontCss
            ctx.textAlign = "left"
            ctx.textBaseline = "bottom"
            ctx.fillText(qsTr("数量"), barX, barY - 18)
            ctx.fillText(peakLabelText, barX + barW + 6, barY + 10)
            ctx.textBaseline = "top"
            ctx.fillText("0", barX + barW + 6, barY + barH - 10)
        }
    }

    // 悬停高亮框（不重绘 Canvas）
    Rectangle {
        id: hoverHighlight
        visible: d.hoverX >= 0 && d.hoverY >= 0 && d.plotW > 0 && d.plotH > 0
        color: "transparent"
        border.color: control.borderHighlightColor
        border.width: 1.5
        x: d.hoverX >= 0 && d.nx > 0 ? Math.floor(d.plotX + (d.hoverX / d.nx) * d.plotW) : 0
        y: {
            if (d.hoverY < 0 || d.ny <= 0)
                return 0
            var visualRow = control.reverseY ? d.hoverY : (d.ny - 1 - d.hoverY)
            return Math.floor(d.plotY + (visualRow / d.ny) * d.plotH)
        }
        width: d.hoverX >= 0 && d.nx > 0 ? Math.max(1, Math.floor(d.plotX + ((d.hoverX + 1) / d.nx) * d.plotW) - x) : 0
        height: {
            if (d.hoverY < 0 || d.ny <= 0)
                return 0
            var visualRow = control.reverseY ? d.hoverY : (d.ny - 1 - d.hoverY)
            return Math.max(1, Math.floor(d.plotY + ((visualRow + 1) / d.ny) * d.plotH) - y)
        }
    }

    MouseArea {
        id: hoverArea
        anchors.fill: parent
        hoverEnabled: true
        enabled: control.hasValidData()

        onPositionChanged: function(mouse) {
            if (d.plotW <= 0 || d.plotH <= 0 || d.nx <= 0 || d.ny <= 0) {
                d.hoverX = -1
                d.hoverY = -1
                return
            }
            if (mouse.x < d.plotX || mouse.x >= d.plotX + d.plotW
                    || mouse.y < d.plotY || mouse.y >= d.plotY + d.plotH) {
                d.hoverX = -1
                d.hoverY = -1
                return
            }

            var ix = Math.min(d.nx - 1, Math.max(0, Math.floor(((mouse.x - d.plotX) / d.plotW) * d.nx)))
            var rawIy = Math.min(d.ny - 1, Math.max(0, Math.floor(((mouse.y - d.plotY) / d.plotH) * d.ny)))
            var iy = control.reverseY ? rawIy : (d.ny - 1 - rawIy)
            d.hoverX = ix
            d.hoverY = iy
        }

        onExited: {
            d.hoverX = -1
            d.hoverY = -1
        }
    }

    QuiToolTip {
        id: cellTooltip
        visible: hoverHighlight.visible && text.length > 0
        closePolicy: Popup.NoAutoClose
        x: Math.max(4, Math.min(control.width - width - 4, hoverHighlight.x + hoverHighlight.width * 0.5 - width * 0.5))
        y: hoverHighlight.y - height - 6 >= 4 ? hoverHighlight.y - height - 6 : hoverHighlight.y + hoverHighlight.height + 6
        text: {
            if (d.hoverX < 0 || d.hoverY < 0 || !control.hasValidData())
                return ""

            var data = control.heatmapData
            var xEdges = data.xEdges
            var yEdges = data.yEdges
            var xText = (control.xLabel.length > 0 ? control.xLabel + " " : "X ")
                        + control.formatNumber(xEdges[d.hoverX], control.valueFormat)
                        + "–"
                        + control.formatNumber(xEdges[d.hoverX + 1], control.valueFormat)
            var yText = (control.yLabel.length > 0 ? control.yLabel + " " : "Y ")
                        + control.formatNumber(yEdges[d.hoverY], control.valueFormat)
                        + "–"
                        + control.formatNumber(yEdges[d.hoverY + 1], control.valueFormat)
            var count = Number(d.countMap[d.hoverX + "," + d.hoverY] || 0)
            var total = d.totalCount
            var lines = [
                xText,
                yText,
                qsTr("数量：") + control.formatNumber(count, "integer")
                    + (control.showPercent && total > 0 ? "/" + control.formatNumber(total, "integer") : "")
            ]
            if (control.showPercent && total > 0) {
                lines.push(qsTr("占比：") + control.formatNumber(count / total, "percent"))
            }
            return lines.join("\n")
        }
    }

    QuiText {
        anchors.centerIn: parent
        visible: control.emptyText.length > 0 && !control.hasValidData()
        text: control.emptyText
        color: QuiColor.FontDark
    }
}
