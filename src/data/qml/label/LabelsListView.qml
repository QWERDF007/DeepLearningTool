import QtQuick
import dltool.data

Repeater {
    id: repeater
    property int editingMaskLabelId: -1
    property real offsetX: 0
    property real offsetY: 0
    property real factor: 0
    property bool showBoundingBoxes: false
    property real fillOpacity: 0.3

    delegate: Item {
        id: labelDelegate

        readonly property bool isMask: labelData?.region_kind === "mask"
        property var labelData: model.data
        property color labelColor: model.color
        property bool labelSelected: modelBool(model.selected)
        property bool labelHovered: modelBool(model.hovered)
        property real bboxX: dataNumber("x")
        property real bboxY: dataNumber("y")
        property real bboxWidth: dataNumber("width")
        property real bboxHeight: dataNumber("height")
        property real screenMargin: currentScreenMargin()
        property real safeFactor: Math.max(repeater.factor, 0.0001)
        property real imageMargin: screenMargin / safeFactor
        property real rawLeft: bboxX - imageMargin
        property real rawTop: bboxY - imageMargin
        property real rawRight: bboxX + bboxWidth + imageMargin
        property real rawBottom: bboxY + bboxHeight + imageMargin
        property real viewportLeft: -repeater.offsetX / safeFactor
        property real viewportTop: -repeater.offsetY / safeFactor
        property real viewportRight: viewportLeft + (parent ? parent.width : 0) / safeFactor
        property real viewportBottom: viewportTop + (parent ? parent.height : 0) / safeFactor
        property real visibleLeft: Math.max(rawLeft, viewportLeft)
        property real visibleTop: Math.max(rawTop, viewportTop)
        property real visibleRight: Math.min(rawRight, viewportRight)
        property real visibleBottom: Math.min(rawBottom, viewportBottom)
        x: repeater.offsetX + visibleLeft * safeFactor
        y: repeater.offsetY + visibleTop * safeFactor
        width: Math.max(1, (visibleRight - visibleLeft) * safeFactor)
        height: Math.max(1, (visibleBottom - visibleTop) * safeFactor)
        visible: model.label_id !== repeater.editingMaskLabelId && labelData !== undefined && labelData !== null
                 && visibleRight > visibleLeft && visibleBottom > visibleTop

        Loader {
            anchors.fill: parent
            active: labelDelegate.isMask
            sourceComponent: MaskOverlayItem {
                maskBlob: labelDelegate.labelData?.mask_blob ?? new ArrayBuffer(0)
                offsetX: -labelDelegate.visibleLeft * factor; offsetY: -labelDelegate.visibleTop * factor; factor: labelDelegate.safeFactor
                fillColor: labelDelegate.labelColor; fillOpacity: repeater.fillOpacity; selected: labelDelegate.labelSelected; hovered: labelDelegate.labelHovered; showBoundingBox: repeater.showBoundingBoxes
            }
        }
        Loader {id: vectorLoader;active: !labelDelegate.isMask;anchors.fill:parent;sourceComponent: Canvas {
            id: canvas
            anchors.fill: parent
            antialiasing: true

            onPaint: {
                let ctx = getContext("2d")
                labelDelegate.paint(ctx)
            }
        }

        }
        onLabelDataChanged: vectorLoader.item?.requestPaint()
        onLabelColorChanged: vectorLoader.item?.requestPaint()
        onLabelSelectedChanged: vectorLoader.item?.requestPaint()
        onLabelHoveredChanged: vectorLoader.item?.requestPaint()
        onWidthChanged: vectorLoader.item?.requestPaint()
        onHeightChanged: vectorLoader.item?.requestPaint()
        onVisibleLeftChanged: vectorLoader.item?.requestPaint()
        onVisibleTopChanged: vectorLoader.item?.requestPaint()

        Connections {
            target: repeater
            function onFactorChanged() { vectorLoader.item?.requestPaint() }
            function onShowBoundingBoxesChanged() { vectorLoader.item?.requestPaint() }
            function onFillOpacityChanged() { vectorLoader.item?.requestPaint() }
        }

        function toScreen(point) {
            return Qt.point((point.x - labelDelegate.visibleLeft) * labelDelegate.safeFactor,
                            (point.y - labelDelegate.visibleTop) * labelDelegate.safeFactor)
        }

        function modelBool(value) {
            if (value === undefined || value === null) {
                return false
            }
            return value
        }

        function dataNumber(fieldName) {
            if (!labelData) {
                return 0
            }

            let value = labelData[fieldName]
            if (value === undefined || value === null) {
                return 0
            }
            return value
        }

        function labelPoints() {
            if (!labelData || !labelData.points) {
                return []
            }
            return labelData.points
        }

        function currentScreenMargin() {
            if (labelSelected) {
                return 8
            }
            if (labelHovered) {
                return 6
            }
            return 4
        }

        function strokeLineWidth() {
            if (labelSelected) {
                return 3
            }
            if (labelHovered) {
                return 2
            }
            return 1
        }

        function paint(ctx) {
            ctx.clearRect(0, 0, labelDelegate.width, labelDelegate.height)
            if (!labelData) {
                return
            }

            let lineWidth = strokeLineWidth()
            let points = labelPoints()

            ctx.save()
            ctx.strokeStyle = labelColor
            ctx.fillStyle = labelColor
            ctx.lineWidth = lineWidth

            if (points.length >= 3) {
                let first = toScreen(points[0])
                ctx.beginPath()
                ctx.moveTo(first.x, first.y)
                for (let i = 1; i < points.length; ++i) {
                    let point = toScreen(points[i])
                    ctx.lineTo(point.x, point.y)
                }
                ctx.closePath()
                ctx.globalAlpha = Math.max(0, Math.min(1, repeater.fillOpacity))
                ctx.fill()
                ctx.globalAlpha = 1
                ctx.stroke()

                if (labelSelected) {
                    let handleSize = 6
                    for (let point of points) {
                        let screenPoint = toScreen(point)
                        ctx.fillRect(screenPoint.x - handleSize / 2,
                                     screenPoint.y - handleSize / 2,
                                     handleSize,
                                     handleSize)
                    }
                }

                if (repeater.showBoundingBoxes) {
                    ctx.save()
                    ctx.setLineDash([6, 4])
                    ctx.globalAlpha = labelSelected || labelHovered ? 0.9 : 0.65
                    ctx.strokeRect((labelData.x - labelDelegate.visibleLeft) * labelDelegate.safeFactor,
                                   (labelData.y - labelDelegate.visibleTop) * labelDelegate.safeFactor,
                                   labelData.width * labelDelegate.safeFactor,
                                   labelData.height * labelDelegate.safeFactor)
                    ctx.restore()
                }
            } else {
                ctx.globalAlpha = Math.max(0, Math.min(1, repeater.fillOpacity))
                ctx.fillRect((labelData.x - labelDelegate.visibleLeft) * labelDelegate.safeFactor,
                             (labelData.y - labelDelegate.visibleTop) * labelDelegate.safeFactor,
                             labelData.width * labelDelegate.safeFactor,
                             labelData.height * labelDelegate.safeFactor)
                ctx.globalAlpha = 1
                ctx.strokeRect((labelData.x - labelDelegate.visibleLeft) * labelDelegate.safeFactor,
                               (labelData.y - labelDelegate.visibleTop) * labelDelegate.safeFactor,
                               labelData.width * labelDelegate.safeFactor,
                               labelData.height * labelDelegate.safeFactor)
            }

            ctx.restore()
        }
    }
}
