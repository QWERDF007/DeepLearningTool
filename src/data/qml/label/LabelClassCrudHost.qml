import QtQuick

import dltool.core
import dltool.data
import dltool.ui
import quickui

// 统一承载标签类别的新增、编辑、校验与删除确认弹窗，供标注页和检查页复用。
Item {
    id: host
    visible: false

    property DataManager dataManager
    readonly property LabelClassesModel labelClasses: dataManager ? dataManager.labelClasses : null
    readonly property bool anomalyMode: dataManager ? dataManager.method === DeepLearningMethod.AnomalyDetection : false
    property Component editorComponent: null
    property string createDefaultGroup: "anomaly"
    property bool useGroupMutations: anomalyMode
    property int _pendingDeleteClassId: -1

    signal classDeleted(int classId)

    Component {
        id: defaultEditorComponent
        LabelClassEditorBase {}
    }

    Component {
        id: anomalyEditorComponent
        AnomalyLabelClassEditor {
            allowUnlabeledGroup: !isCreate
        }
    }

    Loader {
        id: editorLoader
        sourceComponent: host.editorComponent
                         ? host.editorComponent
                         : (host.anomalyMode ? anomalyEditorComponent : defaultEditorComponent)
    }

    Connections {
        target: editorLoader.item
        function onLabelClassChanged(classId, className, classColor, classShortcut, ordinalIndex, classGroup) {
            host.validateEditorInput(classId, className, classColor, classShortcut, ordinalIndex)
        }
        function onLabelClassChangedAccepted(classId, className, classColor, classShortcut, ordinalIndex, classGroup) {
            if (!host.isEditorInputValid(classId, className, classColor, classShortcut, ordinalIndex)) {
                return
            }
            if (!host.dataManager) {
                return
            }
            if (editorLoader.item && editorLoader.item.isCreate) {
                if (host.useGroupMutations) {
                    host.dataManager.addLabelClassWithGroup(className, classColor, classShortcut, classGroup)
                } else {
                    host.dataManager.addLabelClass(className, classColor, classShortcut)
                }
            } else {
                if (host.useGroupMutations) {
                    host.dataManager.updateLabelClassWithGroup(classId, className, classColor, classShortcut,
                                                               ordinalIndex, classGroup)
                } else {
                    host.dataManager.updateLabelClass(classId, className, classColor, classShortcut, ordinalIndex)
                }
            }
        }
    }

    QuiContentDialog {
        id: deleteConfirmDialog
        title: "删除标签类别"
        message: "确定删除选中的标签类别吗?"
        usePositiveButton: true
        useNegativeButton: true
        onPositiveClicked: function () {
            if (host.dataManager && host._pendingDeleteClassId >= 0) {
                const deletedId = host._pendingDeleteClassId
                host._pendingDeleteClassId = -1
                host.dataManager.deleteLabelClass(deletedId)
                host.classDeleted(deletedId)
            }
        }
    }

    function usedColors() {
        let used = []
        if (!labelClasses) {
            return used
        }

        for (let row = 0; row < labelClasses.rowCount(); ++row) {
            let modelIndex = labelClasses.index(row, 0)
            let color = labelClasses.data(modelIndex, LabelClassesModel.ColorRole)
            if (color) {
                used.push(color)
            }
        }
        return used
    }

    function nextRecommendedColor() {
        return Utils.nextRecommendedColor(usedColors())
    }

    function editorMaxOrdinalIndex() {
        return labelClasses ? labelClasses.rowCount() : 0
    }

    function openEditorForCreate() {
        let editor = editorLoader.item
        if (!editor) {
            return
        }

        editor.maxOrdinalIndex = editorMaxOrdinalIndex()
        editor.openForCreate(nextRecommendedColor(), createDefaultGroup)
    }

    function openEditorForClass(classId, className, classColor, classShortcut, ordinalIndex, classGroup) {
        let editor = editorLoader.item
        if (!editor) {
            return
        }

        editor.maxOrdinalIndex = editorMaxOrdinalIndex()
        editor.openForEdit(classId, className, classColor, classShortcut, ordinalIndex, classGroup)
    }

    function confirmDeleteClass(classId) {
        _pendingDeleteClassId = classId
        deleteConfirmDialog.open()
    }

    function validateEditorInput(classId, className, classColor, classShortcut, ordinalIndex) {
        let editor = editorLoader.item
        if (!editor) {
            return ""
        }

        let msg = "error:数据管理器不可用"
        if (dataManager) {
            msg = dataManager.isValidClassName(className, classId)
        }
        if (msg.length === 0 && !labelClasses) {
            msg = "error:标签类别模型不可用"
        }
        if (msg.length === 0) {
            msg = labelClasses.isValid(classId, className, classColor, classShortcut, ordinalIndex)
        }
        editor.msg = msg
        return msg
    }

    function isEditorInputValid(classId, className, classColor, classShortcut, ordinalIndex) {
        let msg = validateEditorInput(classId, className, classColor, classShortcut, ordinalIndex)
        return msg.length === 0 || !msg.startsWith("error:")
    }

    function isEditorOpen() {
        let editor = editorLoader.item
        return editor ? editor.visible : false
    }
}
