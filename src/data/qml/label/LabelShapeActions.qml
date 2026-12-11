import QtQuick
import QtQuick.Controls
import dltool.data

QtObject {
    id: actions
    required property DataManager manager
    required property var labelModel
    property var selectedIds: []
    property int available: 0
    readonly property bool editable: !!manager && !manager.dataOperationRunning
    signal editRequested(var label)

    function refresh() {
        selectedIds = labelModel?.getSelectedLabelIds() ?? [];
        available = manager ? manager.shapeActionsFor(selectedIds) : 0;
    }
    onManagerChanged: refresh()
    onLabelModelChanged: refresh()
    readonly property Connections selectionChanges: Connections {
        target: actions.labelModel?.selection ?? null
        function onSelectionChanged() {
            actions.refresh();
        }
    }
    readonly property Connections modelChanges: Connections {
        target: actions.labelModel
        function onModelReset() {
            actions.refresh();
        }
    }
    readonly property Connections geometryChanges: Connections {
        target: actions.manager?.labelSource ?? null
        function onDataChanged() {
            Qt.callLater(actions.refresh);
        }
    }

    readonly property Action edit: Action {
        text: "编辑 Mask"
        enabled: actions.split.enabled
        onTriggered: {
            const id = actions.selectedIds[0];
            const data = actions.manager.labelData(id);
            data.label_id = id;
            actions.editRequested(data);
        }
    }
    readonly property Action toMask: Action {
        text: "转换为 Mask"
        enabled: actions.editable && (actions.available & DataManager.ToMask) !== 0
        onTriggered: actions.manager.convertLabelsToMask(actions.selectedIds)
    }
    readonly property Action toPolygon: Action {
        text: "转换为多边形"
        enabled: actions.editable && (actions.available & DataManager.ToPolygon) !== 0
        onTriggered: actions.manager.convertLabelsToPolygon(actions.selectedIds)
    }
    readonly property Action merge: Action {
        text: "合并选中区域"
        enabled: actions.editable && (actions.available & DataManager.Merge) !== 0
        onTriggered: actions.manager.mergeSelectedLabels(actions.selectedIds)
    }
    readonly property Action split: Action {
        text: "拆分连通区域"
        enabled: actions.editable && (actions.available & DataManager.Split) !== 0
        onTriggered: actions.manager.splitMaskLabel(actions.selectedIds[0])
    }
}
