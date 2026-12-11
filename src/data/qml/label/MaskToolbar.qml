import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import dltool.data
import quickui

RowLayout {
    id: toolbar
    required property MaskEditSession session
    signal confirmRequested
    signal cancelRequested
    spacing: 3

    component IconButton: QuiTextIconButton {
        Layout.preferredWidth: 32
        Layout.preferredHeight: 32
    }
    component ModeButton: IconButton {
        required property int mode
        checked: toolbar.session.subTool === mode
        normalColor: checked ? QuiColor.Highlight : QuiColor.Button
        onClicked: toolbar.session.subTool = mode
    }
    ModeButton {
        text: "画笔"
        iconSource: QuiFontIcon.Draw
        mode: LabelCanvasEnums.BrushTool
    }
    ModeButton {
        text: "橡皮擦"
        iconSource: QuiFontIcon.EraseTool
        mode: LabelCanvasEnums.EraserTool
    }
    ModeButton {
        objectName: "fillToolButton"
        text: "油漆桶"
        iconSource: QuiFontIcon.Color
        mode: LabelCanvasEnums.FloodFillTool
    }
    ModeButton {
        text: "贴边笔刷"
        iconSource: QuiFontIcon.Highlight
        mode: LabelCanvasEnums.SnappingBrushTool
    }
    ModeButton {
        objectName: "seedToolButton"
        text: "分水岭种子"
        iconSource: QuiFontIcon.MapPin
        mode: LabelCanvasEnums.WatershedSeedTool
    }

    ComboBox {
        visible: toolbar.session.subTool !== LabelCanvasEnums.FloodFillTool && toolbar.session.subTool !== LabelCanvasEnums.WatershedSeedTool
        model: ["圆形", "方形"]
        currentIndex: toolbar.session.brushShape
        onActivated: toolbar.session.brushShape = currentIndex
        Accessible.name: "笔头形状"
    }
    Slider {
        id: diameter
        visible: toolbar.session.subTool !== LabelCanvasEnums.FloodFillTool
        Layout.preferredWidth: 72
        from: 1
        to: 200
        stepSize: 1
        value: toolbar.session.brushSize
        Accessible.name: "笔刷直径"
        ToolTip.visible: hovered || pressed
        ToolTip.text: "笔刷直径：" + toolbar.session.brushSize + " px"
        onMoved: toolbar.session.brushSize = Math.round(value)
    }
    Label {
        visible: diameter.visible
        text: toolbar.session.brushSize + " px"
    }
    Slider {
        visible: toolbar.session.subTool === LabelCanvasEnums.SnappingBrushTool
        Layout.preferredWidth: 70
        from: 0
        to: 1
        value: toolbar.session.edgeSensitivity
        Accessible.name: "贴边灵敏度"
        ToolTip.visible: hovered || pressed
        ToolTip.text: "贴边灵敏度：" + Math.round(value * 100) + "%"
        onMoved: toolbar.session.edgeSensitivity = value
    }
    ToolButton {
        visible: toolbar.session.subTool === LabelCanvasEnums.FloodFillTool
        text: "填孔"
        enabled: toolbar.session.pixelCount > 0
        onClicked: toolbar.session.fillAllHoles()
    }
    ToolButton {
        visible: toolbar.session.subTool === LabelCanvasEnums.WatershedSeedTool
        text: "清种子"
        enabled: toolbar.session.hasWatershedSeeds
        onClicked: toolbar.session.clearWatershedSeeds()
    }
    ToolButton {
        visible: toolbar.session.hasWatershedPreview
        text: "减去预览"
        onClicked: toolbar.session.applyWatershedPreview(true)
    }
    ToolButton {
        text: "精修"
        enabled: toolbar.session.pixelCount > 0
        onClicked: toolbar.session.runAutoEdgeSnap()
    }
    IconButton {
        iconSource: QuiFontIcon.Settings
        text: "精修参数"
        onClicked: settings.open()
        Popup {
            id: settings
            y: parent.height
            ColumnLayout {
                Label {
                    text: "边缘带宽 (px)"
                }
                SpinBox {
                    from: 1
                    to: 64
                    value: toolbar.session.edgeSnapBandRadius
                    onValueModified: toolbar.session.edgeSnapBandRadius = value
                }
                Label {
                    text: "平滑强度"
                }
                Slider {
                    from: 0
                    to: 1
                    value: toolbar.session.watershedSmoothStrength
                    onMoved: toolbar.session.watershedSmoothStrength = value
                }
            }
        }
    }
    IconButton {
        text: "撤销"
        iconSource: QuiFontIcon.Undo
        enabled: toolbar.session.canUndo
        onClicked: toolbar.session.undo()
    }
    IconButton {
        text: "重做"
        iconSource: QuiFontIcon.Redo
        enabled: toolbar.session.canRedo
        onClicked: toolbar.session.redo()
    }
    ToolButton {
        text: toolbar.session.hasWatershedPreview ? "应用预览" : "保存"
        enabled: toolbar.session.pixelCount > 0 || toolbar.session.hasWatershedPreview
        onClicked: toolbar.confirmRequested()
    }
    IconButton {
        text: "取消"
        iconSource: QuiFontIcon.Cancel
        onClicked: toolbar.cancelRequested()
    }
}
