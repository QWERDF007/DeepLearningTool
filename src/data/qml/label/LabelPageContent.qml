import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import dltool.core
import dltool.ui
import dltool.data
import dltool.feature

import "../gallery"
import "../component"
import quickui

Rectangle {
    id: page
    width: 1080
    height: 1920
    color: QuiColor.Background
    focus: true

    property DataManager dataManager
    property FeatureManager featureManager

    readonly property int method: dataManager ? dataManager.method : -1
    readonly property bool classificationMode: method === DeepLearningMethod.Classification
    readonly property bool segmentationMode: method === DeepLearningMethod.Segmentation
    readonly property bool anomalyMode: method === DeepLearningMethod.AnomalyDetection
    readonly property bool annotationToolbarVisible: !classificationMode
    readonly property bool labelInstanceEditorVisible: !classificationMode
    readonly property SmartAnnotationController smartAnnotation: featureManager ? featureManager.smartAnnotation : null
    readonly property bool smartAnnotationLoading: smartAnnotation ? smartAnnotation.loadingModel : false
    readonly property var activeLabelCanvas: labelCanvasLoader.item
    readonly property string currentSidebarState: sidebarStateText(
        activeLabelCanvas ? activeLabelCanvas.toolMode : LabelCanvasEnums.SelectTool,
        activeLabelCanvas && activeLabelCanvas.smartPromptMode !== undefined
            ? activeLabelCanvas.smartPromptMode : LabelCanvasEnums.PointPrompt)
    readonly property string currentImageName: dataManager && dataManager.imageInstances
                                               ? dataManager.imageInstances.currentImageName : ""
    readonly property string currentDatasetName: {
        const images = dataManager ? dataManager.imageInstances : null
        const imageId = images ? images.currentImageId : -1
        return dataManager && imageId >= 0 ? dataManager.getImageDatasetName(imageId) : ""
    }

    QuiContentDialog {
        id: deleteConfirmDialog
        title: "删除选中标签实例"
        message: "确定删除选中的标签实例吗?"
        onPositiveClicked: function() {
            if (!page.dataManager || !page.activeLabelCanvas || !page.activeLabelCanvas.imageLabelsList) {
                return
            }
            let labelIds = page.activeLabelCanvas.imageLabelsList.getSelectedLabelIds()
            if (labelIds.length > 0) {
                page.dataManager.deleteLabels(labelIds)
            }
        }
    }

    Keys.priority: Keys.AfterItem
    Keys.onPressed: function(event) {
        if (page.handleProjectShortcut(event)) {
            event.accepted = true
        }
    }

    QuiSplitView {
        anchors.fill: parent
        anchors.margins: 5

        QuiSplitView {
            SplitView.fillHeight: true
            SplitView.minimumWidth: 200
            SplitView.maximumWidth: parent.width / 2
            SplitView.preferredWidth: 300
            orientation: Qt.Vertical

            DatasetsView {
                SplitView.fillWidth: true
                SplitView.minimumHeight: 200
                SplitView.preferredHeight: parent.height / 2
                color: QuiColor.Primary
                dataManager: page.dataManager
                featureManager: page.featureManager
            }

            Loader {
                id: labelClassesLoader
                SplitView.fillWidth: true
                SplitView.fillHeight: true
                SplitView.minimumHeight: 200
                sourceComponent: page.anomalyMode ? anomalyLabelClassesViewComponent : defaultLabelClassesViewComponent
            }

            Component {
                id: defaultLabelClassesViewComponent
                LabelClassesViewBase {
                    anchors.fill: parent
                    dataManager: page.dataManager
                    selectionFollowsCurrentImageClass: page.classificationMode
                }
            }

            Component {
                id: anomalyLabelClassesViewComponent
                AnomalyLabelClassesView {
                    anchors.fill: parent
                    dataManager: page.dataManager
                    imageLevelClassEditing: page.anomalyImageLevelClassEditing()
                    drawingToolActive: page.activeLabelCanvas
                        && (page.activeLabelCanvas.toolMode === LabelCanvasEnums.RectangleTool
                            || page.activeLabelCanvas.toolMode === LabelCanvasEnums.PolygonTool || page.activeLabelCanvas.toolMode === LabelCanvasEnums.MaskTool)
                }
            }

            ImageTagView {
                id: imageTagView
                SplitView.fillWidth: true
                SplitView.minimumHeight: 120
                SplitView.preferredHeight: 120
                color: QuiColor.Primary
                multiSelect: false
                dataManager: page.dataManager
            }
        }

        Item {
            SplitView.fillHeight: true
            SplitView.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 4

                LabelTSidebar {
                    Layout.fillWidth: true
                    Layout.leftMargin: 42
                    Layout.preferredHeight: visible ? 42 : 0
                    visible: page.annotationToolbarVisible
                    canvas: page.activeLabelCanvas
                    hasSelection: page.activeLabelCanvas && page.activeLabelCanvas.selection ? page.activeLabelCanvas.selection.hasSelection : false
                    showBoundingBoxes: page.currentShowBoundingBoxes()
                    onDeleteSelected: page.deleteSelectedLabels()
                    onToggleBoundingBoxes: page.toggleBoundingBoxes()
                    onCopySelected: if (page.activeLabelCanvas && page.activeLabelCanvas.dataManager) page.activeLabelCanvas.dataManager.duplicateSelectedLabels()
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 4

                    LabelLSidebar {
                        Layout.preferredWidth: 42
                        Layout.fillHeight: true
                        currentTool: page.activeLabelCanvas ? page.activeLabelCanvas.toolMode : LabelCanvasEnums.SelectTool
                        smartPromptMode: page.activeLabelCanvas && page.activeLabelCanvas.smartPromptMode !== undefined
                                         ? page.activeLabelCanvas.smartPromptMode : LabelCanvasEnums.PointPrompt
                        featureManager: page.featureManager
                        dataManager: page.dataManager
                        onToolSelected: function(mode) {
                            if (page.activeLabelCanvas) {
                                page.activeLabelCanvas.setToolMode(mode)
                            }
                        }
                        onSmartPromptModeSelected: function(mode) {
                            if (page.activeLabelCanvas && page.activeLabelCanvas.smartPromptMode !== undefined) {
                                page.activeLabelCanvas.smartPromptMode = mode
                                page.activeLabelCanvas.setToolMode(LabelCanvasEnums.SmartTool)
                            }
                        }
                    }

                    Loader {
                        id: labelCanvasLoader
                        Layout.fillHeight: true
                        Layout.fillWidth: true
                        sourceComponent: page.labelCanvasComponent()
                    }

                    Component {
                        id: detectionLabelCanvasComponent
                        DetectionLabelCanvas {
                            anchors.fill: parent
                            dataManager: page.dataManager
                            featureManager: page.featureManager
                        }
                    }

                    Component {
                        id: classificationLabelCanvasComponent
                        ClassificationLabelCanvas {
                            anchors.fill: parent
                            dataManager: page.dataManager
                        }
                    }

                    Component {
                        id: segmentationLabelCanvasComponent
                        SegmentationLabelCanvas {
                            anchors.fill: parent
                            dataManager: page.dataManager
                            featureManager: page.featureManager
                        }
                    }

                    Component {
                        id: anomalyLabelCanvasComponent
                        AnomalyLabelCanvas {
                            anchors.fill: parent
                            dataManager: page.dataManager
                            featureManager: page.featureManager
                        }
                    }
                }
            }

            Rectangle {
                anchors.fill: parent
                z: 100
                visible: page.smartAnnotationLoading
                color: "#66000000"

                MouseArea {
                    anchors.fill: parent
                }

                Column {
                    anchors.centerIn: parent
                    spacing: 10

                    BusyIndicator {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 48
                        height: 48
                        running: page.smartAnnotationLoading
                    }

                    QuiText {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "正在加载智能标注模型..."
                        font: QuiFont.Body
                    }
                }
            }
        }

        QuiSplitView {
            SplitView.fillHeight: true
            SplitView.minimumWidth: 200
            SplitView.maximumWidth: parent.width / 2
            SplitView.preferredWidth: 320
            orientation: Qt.Vertical

            ImageEnhancementPanel {
                SplitView.fillWidth: true
                SplitView.minimumHeight: 240
                SplitView.preferredHeight: 240
                zoomValue: page.activeLabelCanvas ? page.activeLabelCanvas.imageView.image.scale : 1

                onFitToWindow: {
                    if (page.activeLabelCanvas) {
                        page.activeLabelCanvas.imageView.fitInView()
                    }
                }

                onZoomChanged: function(zoom) {
                    if (page.activeLabelCanvas) {
                        page.activeLabelCanvas.imageView.scaleInCenter(zoom)
                    }
                }
            }

            LabelsTableView {
                SplitView.fillWidth: true
                SplitView.fillHeight: true
                SplitView.minimumHeight: 240
                dataManager: page.dataManager
                featureManager: page.featureManager
            }

            LabelInstanceEditor {
                SplitView.fillWidth: true
                SplitView.minimumHeight: 200
                SplitView.preferredHeight: visible ? parent.height / 4 - 20 : 0
                onEditMaskRequested: label => page.activeLabelCanvas?.maskEditor?.openLabel(label)
                visible: page.labelInstanceEditorVisible && hasSelection
                dataManager: page.dataManager
            }

            FileListView {
                leaveDraft: page.leaveDraft
                SplitView.fillWidth: true
                SplitView.minimumHeight: 200
                SplitView.preferredHeight: parent.height / 4 - 20
                dataManager: page.dataManager
            }
        }
    }

    function leaveDraft(next){if(activeLabelCanvas?.maskEditor?.session.active)return activeLabelCanvas.leaveDraft(next);next();return true}
    function currentShowBoundingBoxes() {
        if (!annotationToolbarVisible || !activeLabelCanvas) {
            return false
        }

        let value = activeLabelCanvas.showBoundingBoxes
        return value === undefined ? false : value
    }

    function sidebarStateText(toolMode, promptMode) {
        if(toolMode===LabelCanvasEnums.MaskTool)return "编辑 Mask"
        if (toolMode === LabelCanvasEnums.RectangleTool) {
            return "绘制矩形"
        }
        if (toolMode === LabelCanvasEnums.PolygonTool) {
            return "绘制多边形"
        }
        if (toolMode === LabelCanvasEnums.SmartTool) {
            return promptMode === LabelCanvasEnums.BoxPrompt ? "智能标注（框提示）" : "智能标注（点提示）"
        }
        return "选中"
    }

    function deleteSelectedLabels() {
        if (!annotationToolbarVisible || !activeLabelCanvas || !activeLabelCanvas.selection
                || !activeLabelCanvas.selection.hasSelection) {
            return
        }

        deleteConfirmDialog.open()
    }

    function toggleBoundingBoxes() {
        if (!annotationToolbarVisible || !activeLabelCanvas) {
            return
        }

        let value = activeLabelCanvas.showBoundingBoxes
        if (value === undefined) {
            return
        }
        activeLabelCanvas.showBoundingBoxes = !value
    }

    function labelCanvasComponent() {
        if (classificationMode) {
            return classificationLabelCanvasComponent
        }
        if (anomalyMode) {
            return anomalyLabelCanvasComponent
        }
        if (segmentationMode) {
            return segmentationLabelCanvasComponent
        }
        return detectionLabelCanvasComponent
    }

    function anomalyImageLevelClassEditing() {
        if (!anomalyMode || !activeLabelCanvas) {
            return true
        }
        return activeLabelCanvas.toolMode !== LabelCanvasEnums.PolygonTool && activeLabelCanvas.toolMode !== LabelCanvasEnums.MaskTool
    }

    function handleLabelClassShortcut(event) {
        if (!event || event.accepted) {
            return false
        }

        if ((classificationMode || anomalyMode)
                && activeLabelCanvas && activeLabelCanvas.handleLabelClassShortcut
                && !(labelClassesLoader.item && labelClassesLoader.item.shortcutEditorOpen
                     && labelClassesLoader.item.shortcutEditorOpen())) {
            if (activeLabelCanvas.handleLabelClassShortcut(event)) {
                return true
            }
        }

        if (!labelClassesLoader.item || !labelClassesLoader.item.handleShortcutEvent) {
            return false
        }
        return labelClassesLoader.item.handleShortcutEvent(event)
    }

    function handleProjectShortcut(event) {
        if (imageTagView.handleShortcutEvent(event)) {
            return true
        }
        return handleLabelClassShortcut(event)
    }
}
