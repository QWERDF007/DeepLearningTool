import QtQuick

import dltool.feature
import dltool.data

ClassificationLabelCanvas {
    id: labelCanvas

    property FeatureManager featureManager
    property alias showBoundingBoxes: annotationLayer.showBoundingBoxes
    property alias actions: annotationLayer.actions
    property alias smartPromptMode: annotationLayer.smartPromptMode
    readonly property bool drawingToolActive: annotationLayer.rectangleToolMode || annotationLayer.polygonToolMode || labelCanvas.toolMode === LabelCanvasEnums.MaskTool
    labelClassShortcutHandler: function(classId, event) {
        if (drawingToolActive) {
            return selectDrawingClassByShortcut(event)
        }

        let selectedIds = selectedLabelIds()
        return selectedIds.length > 0
                ? applyClassToSelectedLabels(selectedIds, classId)
                : applyClassToCurrentImage(classId)
    }

    badgeDataProvider: function() {
        if (!dataManager || !imageInstances || imageInstances.currentImageId < 0) {
            return null
        }

        let data = dataManager.getImageLevelLabelData(imageInstances.currentImageId)
        return data && data.label_class_id !== undefined ? data : null
    }

    LabelCanvasAnnotationLayer {
        id: annotationLayer
        canvas: labelCanvas
        rectangleToolAvailable: true
        polygonRegionMode: true
    }

    function selectedLabelIds() {
        if (!imageLabelsList) {
            return []
        }

        let ids = imageLabelsList.getSelectedLabelIds()
        return ids ? ids : []
    }

    function applyClassToSelectedLabels(labelIds, classId) {
        if (!dataManager || !labelIds || labelIds.length <= 0 || classId < 0) {
            return false
        }

        let classIds = new Array(labelIds.length).fill(classId)
        dataManager.updateLabelsClass(labelIds, classIds)
        return true
    }

    function selectDrawingClassByShortcut(event) {
        if (!labelClasses || !event || !event.text || event.text.length <= 0) {
            return false
        }
        return labelClasses.selectByShortcut(event.text)
    }

    function applyClassToCurrentImage(classId) {
        if (!dataManager || !imageInstances || classId < 0) {
            return false
        }

        let imageId = imageInstances.currentImageId !== undefined ? Number(imageInstances.currentImageId) : -1
        if (imageId < 0) {
            return false
        }

        return dataManager.setImageLabelClass(imageId, classId)
    }
}
