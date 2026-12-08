import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import dltool.data
import dltool.ui
import quickui
import "../component"

SidebarPanelBase {
    id: labelClassesView
    width: 200
    height: 200
    title: "标签类别:"
    actionText: "添加标签类别"
    onActionClicked: labelClassesView.openEditorForCreate(null)

    focus: true
    activeFocusOnTab: true

    property DataManager dataManager
    property LabelClassesModel labelClasses: dataManager ? dataManager.labelClasses : null
    property ItemSelectionModel selection: labelClasses ? labelClasses.selection : null
    readonly property var imageInstances: dataManager ? dataManager.imageInstances : null
    readonly property var imageLabelsList: dataManager ? dataManager.imageLabelsList : null
    property bool selectionFollowsCurrentImageClass: false
    property bool drawingToolActive: false
    property var viewModel: labelClasses
    property Component rowDelegateComponent: defaultRowDelegateComponent
    property Component editorComponent: null
    property alias listView: view
    property string createDefaultGroup: "anomaly"
    property bool syncingClassSelection: false

    Component {
        id: defaultRowDelegateComponent
        LabelClassDelegateBase {
            width: view.width - 8
            height: 32
            backgroundColor: model.selected ? QuiColor.Highlight : Qt.lighter(QuiColor.Primary, 1.2)
            className: model.name || ""
            classColor: model.color || "black"
            classShortcut: model.shortcut || ""
            classId: Number(model.label_class_id)
            ordinalIndex: Number(model.ordinal_index)
            listView: view
            labelClasses: labelClassesView.labelClasses
            dragEnabled: true
            onClicked: labelClassesView.activateClassIndex(index)
            onEditClicked: labelClassesView.openEditorForClass(this, Number(model.label_class_id),
                                                               model.name || "", model.color || "black",
                                                               model.shortcut || "", Number(model.ordinal_index),
                                                               model.group || "anomaly")
            onDeleteClicked: {
                labelClassesView.confirmDeleteClass(Number(model.label_class_id))
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: labelClassesView.forceActiveFocus()
        propagateComposedEvents: true
        onPressed: function(mouse) { mouse.accepted = false }
        onReleased: function(mouse) { mouse.accepted = false }
    }

    Keys.onPressed: function(event) {
        if (handleShortcutEvent(event)) {
            event.accepted = true
        }
    }

    onSelectionFollowsCurrentImageClassChanged: syncSelectionToContext()
    onDrawingToolActiveChanged: {
        if (!drawingToolActive) {
            syncSelectionToContext()
        }
    }
    onDataManagerChanged: {
        refreshViewModel()
        syncSelectionToContext()
    }
    onLabelClassesChanged: {
        refreshViewModel()
        syncSelectionToContext()
    }

    Connections {
        target: labelClassesView.imageInstances
        function onCurrentImageChanged() {
            labelClassesView.syncSelectionToContext()
        }
    }

    Connections {
        target: labelClassesView.imageLabelsList
        function onRowsInserted(parent, first, last) { labelClassesView.syncSelectionToContext() }
        function onRowsRemoved(parent, first, last) { labelClassesView.syncSelectionToContext() }
        function onDataChanged(topLeft, bottomRight, roles) { labelClassesView.syncSelectionToContext() }
        function onModelReset() { labelClassesView.syncSelectionToContext() }
    }

    Connections {
        target: labelClassesView.labelClasses
        function onRowsInserted(parent, first, last) {
            labelClassesView.refreshViewModel()
            labelClassesView.syncSelectionToContext()
        }
        function onRowsRemoved(parent, first, last) {
            labelClassesView.refreshViewModel()
            labelClassesView.syncSelectionToContext()
        }
        function onDataChanged(topLeft, bottomRight, roles) {
            labelClassesView.refreshViewModel(topLeft, bottomRight, roles)
            labelClassesView.syncSelectionToContext()
        }
        function onModelReset() {
            labelClassesView.refreshViewModel()
            labelClassesView.syncSelectionToContext()
        }
    }

    LabelClassCrudHost {
        id: classCrud
        dataManager: labelClassesView.dataManager
        editorComponent: labelClassesView.editorComponent
        createDefaultGroup: labelClassesView.createDefaultGroup
    }

    ListView {
        id: view
        anchors.fill: parent
        clip: true
        spacing: 5
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: QuiScrollBar {}
        model: labelClassesView.viewModel
        delegate: labelClassesView.rowDelegateComponent

        displaced: Transition {
            NumberAnimation { properties: "x,y"; duration: 200; easing.type: Easing.OutQuad }
        }

        move: Transition {
            NumberAnimation { properties: "x,y"; duration: 200; easing.type: Easing.OutQuad }
        }
    }

    function usedColors() {
        return classCrud.usedColors()
    }

    function nextRecommendedColor() {
        return classCrud.nextRecommendedColor()
    }

    function editorMaxOrdinalIndex() {
        return classCrud.editorMaxOrdinalIndex()
    }

    function openEditorForCreate(anchorItem) {
        classCrud.openEditorForCreate()
    }

    function openEditorForClass(anchorItem, classId, className, classColor, classShortcut, ordinalIndex, classGroup) {
        classCrud.openEditorForClass(classId, className, classColor, classShortcut, ordinalIndex, classGroup)
    }

    function confirmDeleteClass(classId) {
        classCrud.confirmDeleteClass(classId)
    }

    function refreshViewModel() {
    }

    function selectClassIndex(row, applyToImage) {
        if (!labelClasses || !selection || row < 0 || row >= labelClasses.rowCount()) {
            return false
        }

        let modelIndex = labelClasses.index(row, 0)
        let wasSyncing = syncingClassSelection
        syncingClassSelection = true
        selection.select(modelIndex, ItemSelectionModel.ClearAndSelect)
        selection.setCurrentIndex(modelIndex, ItemSelectionModel.Select)
        syncingClassSelection = wasSyncing

        if (applyToImage && selectionFollowsCurrentImageClass && !drawingToolActive) {
            applyClassToCurrentImage(classIdAt(row))
        }
        return true
    }

    // User action entry point. Programmatic selection synchronization must never
    // modify labels; only an explicit activation may apply a class to an image.
    function activateClassIndex(row) {
        return selectClassIndex(row, true)
    }

    function syncSelectionToContext() {
        if (!selectionFollowsCurrentImageClass || drawingToolActive || syncingClassSelection
                || !labelClasses || !selection) {
            return
        }

        let classId = contextClassId()
        syncingClassSelection = true
        if (classId >= 0) {
            let row = findClassRow(classId)
            if (row >= 0) {
                selectClassIndex(row, false)
            } else {
                selection.clear()
            }
        } else {
            selection.clear()
        }
        syncingClassSelection = false
    }

    // Kept as a compatibility entry point for callers outside this component.
    function syncSelectionToCurrentImageClass() {
        syncSelectionToContext()
    }

    function contextClassId() {
        return currentImageClassId()
    }

    function currentImageClassId() {
        let labelData = currentImageLabelData()
        return labelData && labelData.label_class_id !== undefined ? Number(labelData.label_class_id) : -1
    }

    function applyClassToCurrentImage(classId) {
        if (!selectionFollowsCurrentImageClass || !dataManager || !imageInstances || classId < 0) {
            return false
        }

        let imageId = imageInstances.currentImageId !== undefined ? Number(imageInstances.currentImageId) : -1
        if (imageId < 0) {
            return false
        }

        let labelData = currentImageLabelData()
        let labelId = labelData && labelData.label_id !== undefined ? Number(labelData.label_id) : -1
        let currentClassId = labelData && labelData.label_class_id !== undefined ? Number(labelData.label_class_id) : -1

        if (labelId >= 0) {
            if (currentClassId !== classId) {
                dataManager.updateLabelsClass([labelId], [classId])
            }
            return true
        }

        return dataManager.addLabel(imageId, classId, {})
    }

    function currentImageLabelData() {
        if (!imageLabelsList || imageLabelsList.rowCount() <= 0) {
            return null
        }
        return imageLabelsList.getData(0)
    }

    function classIdAt(row) {
        if (!labelClasses || row < 0 || row >= labelClasses.rowCount()) {
            return -1
        }
        let modelIndex = labelClasses.index(row, 0)
        let classId = labelClasses.data(modelIndex, LabelClassesModel.LabelClassIdRole)
        return classId !== undefined ? Number(classId) : -1
    }

    function findClassRow(classId) {
        if (!labelClasses || classId < 0) {
            return -1
        }

        for (let row = 0; row < labelClasses.rowCount(); ++row) {
            if (classIdAt(row) === classId) {
                return row
            }
        }
        return -1
    }

    function handleShortcutEvent(event) {
        if (!event || event.accepted || (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))) {
            return false
        }
        return handleShortcutText(event.text)
    }

    function handleShortcutText(shortcut) {
        if (shortcutEditorOpen() || !labelClasses || !selection || !shortcut || shortcut.length === 0) {
            return false
        }

        let matchIndex = labelClasses.findByShortcut(shortcut)
        if (matchIndex < 0) {
            return false
        }
        return activateClassIndex(matchIndex)
    }

    function shortcutEditorOpen() {
        return classCrud.isEditorOpen()
    }

    Component.onCompleted: {
        refreshViewModel()
        syncSelectionToContext()
    }
}
