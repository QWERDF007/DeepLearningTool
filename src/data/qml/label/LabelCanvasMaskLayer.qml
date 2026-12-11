import QtQuick
import QtQml.Models
import QtQuick.Controls
import dltool.data
import dltool.ui

Item {
    id: layer
    required property var canvas
    property var afterAdded: function (image, cls, data) {}
    readonly property alias session: session
    readonly property bool enabledTool: canvas && canvas.toolMode === LabelCanvasEnums.MaskTool
    property var nextAction: null
    property string draftPath: ""
    property int draftImage: -1
    property point hover: Qt.point(0, 0)
    property bool shiftHeld: false
    property point rightStart: Qt.point(0, 0)
    property bool rightMoved: false
    anchors.fill: parent
    MaskEditSession {
        id: session
        onStatusMessage: message => SignalHelper.notifyInfo("Mask", message)
    }
    function start(label) {
        if (!enabledTool || session.active || !canvas.imageInstances || canvas.imageView.image.status !== Image.Ready)
            return false;
        const img = canvas.imageInstances, size = canvas.imageView.image.sourceSize;
        draftImage = img.currentImageId;
        draftPath = img.currentImagePath;
        return label ? session.beginEditMask(label.label_id, draftImage, img.currentImagePath, size.width, size.height, label.mask_blob) : session.beginNewMask(draftImage, img.currentImagePath, size.width, size.height);
    }
    function openLabel(label) {
        if (!label || label.region_kind !== "mask")
            return false;
        leave(function () {
            canvas.setToolMode(LabelCanvasEnums.MaskTool);
            layer.start(label);
        });
        return true;
    }
    function save() {
        session.endStroke();
        if (session.hasWatershedPreview && !session.applyWatershedPreview())
            return false;
        const data = session.buildCommitData(), cls = canvas.labelClasses?.currentLabelClassId ?? -1;
        if (!data.mask_blob) {
            SignalHelper.notifyWarn("保存 Mask", "区域为空，无法保存");
            return false;
        }
        const edit = session.isEditingExisting;
        if (!edit && cls < 0) {
            SignalHelper.notifyWarn("保存 Mask", "请选择标注类别");
            return false;
        }
        const ok = edit ? canvas.dataManager.updateLabels([session.editingLabelId], [data]) : canvas.dataManager.addLabel(draftImage, cls, data);
        if (!ok) {
            SignalHelper.notifyError("保存 Mask", "写入失败，已保留当前草稿");
            return false;
        }
        if (!edit)
            afterAdded(draftImage, cls, data);
        session.endSession();
        return true;
    }
    function cancel() {
        if (session.hasWatershedSeeds) {
            session.clearWatershedSeeds();
            return;
        }
        session.endSession();
        canvas.setToolMode(LabelCanvasEnums.SelectTool);
    }
    function confirm() {
        if (session.hasWatershedPreview)
            return session.applyWatershedPreview();
        const edit = session.isEditingExisting;
        if (!save())
            return false;
        if (edit)
            canvas.setToolMode(LabelCanvasEnums.SelectTool);
        return true;
    }
    function leave(next) {
        session.endStroke();
        if (session.dirty || session.hasWatershedPreview || session.hasWatershedSeeds) {
            if (!nextAction) {
                nextAction = next;
                leaveDialog.open();
            }
            return false;
        }
        session.endSession();
        next();
        return true;
    }
    function finishLeave(keep) {
        const action = nextAction;
        nextAction = null;
        leaveDialog.close();
        if (!keep) {
            session.endSession();
            if (action)
                action();
        }
    }
    Dialog {
        id: leaveDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        parent: Overlay.overlay
        title: "保存当前 Mask？"
        closePolicy: Popup.NoAutoClose
        footer: DialogButtonBox {
            Button {
                text: "保存"
                onClicked: {
                    if (layer.save())
                        layer.finishLeave(false);
                }
            }
            Button {
                text: "丢弃"
                onClicked: layer.finishLeave(false)
            }
            Button {
                text: "继续编辑"
                onClicked: layer.finishLeave(true)
            }
        }
    }
    function press(pos, event) {
        if (!enabledTool)
            return false;
        if (!session.active && !start(null))
            return true;
        rightStart = Qt.point(event.x, event.y);
        rightMoved = false;
        session.temporaryErase = !!(event.modifiers & Qt.AltModifier);
        session.beginStroke(pos, event.button === Qt.RightButton, !!(event.modifiers & Qt.ShiftModifier));
        return true;
    }
    function move(pos, event) {
        if (!enabledTool)
            return false;
        hover = pos;
        shiftHeld = !!(event.modifiers & Qt.ShiftModifier);
        if (event.buttons) {
            if (Math.abs(event.x - rightStart.x) + Math.abs(event.y - rightStart.y) > 4)
                rightMoved = true;
            session.continueStroke(pos);
        }
        return true;
    }
    function release(event) {
        if (!enabledTool)
            return false;
        session.endStroke();
        if (event.button === Qt.RightButton && !rightMoved && session.active && session.subTool !== LabelCanvasEnums.WatershedSeedTool)
            confirm();
        return true;
    }
    function key(e, pressed) {
        if (!enabledTool)
            return false;
        if (e.key === Qt.Key_Alt) {
            session.temporaryErase = pressed;
            return true;
        }
        if (e.key === Qt.Key_Shift) {
            shiftHeld = pressed;
            return true;
        }
        if (!pressed)
            return false;
        if (e.matches(StandardKey.Undo))
            session.undo();
        else if (e.matches(StandardKey.Redo))
            session.redo();
        else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space) {
            if (session.active)
                confirm();
        } else if (e.key === Qt.Key_Escape) {
            cancel();
        } else
            return false;
        return true;
    }
    Connections {
        target: layer.canvas?.imageInstances ?? null
        function onCurrentImageChanged() {
            if (!session.active || layer.canvas.imageInstances.currentImageId === layer.draftImage)
                return;
            session.endStroke();
            if (!session.dirty && !session.hasWatershedSeeds && !session.hasWatershedPreview) {
                session.endSession();
                return;
            }
            const model = layer.canvas.imageInstances, target = model.currentImageId, original = model.findRowByImageId(layer.draftImage);
            if (original >= 0)
                model.selection.setCurrentIndex(model.index(original, 0), ItemSelectionModel.ClearAndSelect);
            layer.leave(function () {
                const row = model.findRowByImageId(target);
                if (row >= 0)
                    model.selection.setCurrentIndex(model.index(row, 0), ItemSelectionModel.ClearAndSelect);
            });
        }
    }
    MaskEditOverlayItem {
        anchors.fill: parent
        visible: layer.enabledTool && layer.canvas.imageView.image.status === Image.Ready
        session: layer.session
        fillColor: layer.canvas?.drawingColor ?? "red"
        offsetX: layer.canvas?.imageView.image.x ?? 0
        offsetY: layer.canvas?.imageView.image.y ?? 0
        factor: layer.canvas?.imageView.image.scale ?? 1
        hoverImagePos: layer.hover
        hoverValid: layer.canvas?.canvasMouseArea.containsMouse ?? false
        shiftHeld: layer.shiftHeld
    }
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.width: 2
        border.color: layer.canvas.drawingColor
        visible: session.isEditingExisting
    }
}
