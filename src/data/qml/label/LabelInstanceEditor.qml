import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import dltool.ui
import dltool.data
import quickui
import "../component"

SidebarPanelBase {
    id: control
    title: "编辑实例："

    // 公共属性
    property DataManager dataManager
    property ImageLabelsListModel imageLabelsList: dataManager ? dataManager.imageLabelsList : null
    property LabelClassesModel labelClasses: dataManager ? dataManager.labelClasses : null
    property ItemSelectionModel selection: imageLabelsList ? imageLabelsList.selection : null

    // 内部状态
    property var selectedLabelData: null
    property int selectedLabelId: -1
    property int selectedLabelClassId: -1
    property bool hasSelection: false
    property bool multiSelection: false
    property bool polygonSelection: selectedLabelData !== null
                                    && selectedLabelData !== undefined
                                    && selectedLabelData.points !== undefined
                                    && selectedLabelData.points !== null
                                    && selectedLabelData.points.length > 0
    readonly property bool maskSelection: selectedLabelData?.region_kind === "mask"
    readonly property bool canEditBounds: hasSelection && !multiSelection && !polygonSelection && !maskSelection
    signal editMaskRequested(var label)
    property bool _updating: false

    // 当选择改变时更新选中的标注数据
    Connections {
        target: selection
        function onSelectionChanged() {
            control.updateSelectedLabel()
        }
    }

    // 当 imageLabelsList 数据改变时也更新
    Connections {
        target: imageLabelsList
        function onDataChanged() {
            if (control.hasSelection && !control.multiSelection) {
                control.updateSelectedLabel()
            }
        }
        function onModelReset() {
            // 模型重置时（如删除标注），清空选择状态
            control.updateSelectedLabel()
        }
    }

    // 更新选中的标注数据
    function updateSelectedLabel() {
        if (!selection || !imageLabelsList) {
            hasSelection = false
            multiSelection = false
            selectedLabelData = null
            selectedLabelId = -1
            selectedLabelClassId = -1
            return
        }

        let selectedIndexes = selection.selectedIndexes
        if (selectedIndexes.length === 0) {
            hasSelection = false
            multiSelection = false
            selectedLabelData = null
            selectedLabelId = -1
            selectedLabelClassId = -1
        } else if (selectedIndexes.length === 1) {
            let index = selectedIndexes[0].row
            let data = imageLabelsList.getData(index)
            
            // 检查数据是否有效（标注可能已被删除）
            if (!data || Object.keys(data).length === 0 || data.label_id === undefined) {
                hasSelection = false
                multiSelection = false
                selectedLabelData = null
                selectedLabelId = -1
                selectedLabelClassId = -1
                return
            }
            
            hasSelection = true
            multiSelection = false
            selectedLabelData = data
            selectedLabelId = selectedLabelData.label_id
            selectedLabelClassId = selectedLabelData.label_class_id
        } else {
            hasSelection = true
            multiSelection = true
            selectedLabelData = null
            selectedLabelId = -1
            selectedLabelClassId = -1
        }
    }

    // 提交类别修改
    function commitClassChange(newClassId) {
        if (_updating || !dataManager || selectedLabelId === -1) return
        _updating = true
        dataManager.updateLabelsClass([selectedLabelId], [newClassId])
        // 不在这里手动更新 selectedLabelClassId
        // 当 dataChanged 信号发出时会自动更新
        _updating = false
    }

    // 提交几何属性修改
    function commitGeometryChange(x, y, w, h) {
        if (_updating || !dataManager || selectedLabelId === -1 || !canEditBounds) return
        _updating = true
        let data = {
            x: x,
            y: y,
            width: w,
            height: h
        }
        if (selectedLabelData.points) {
            data.points = selectedLabelData.points
        }
        dataManager.updateLabels([selectedLabelId], [data])
        _updating = false
    }

    // 内容区域（可滚动）
    Flickable {
        anchors.fill: parent
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: contentLoader.height

        ScrollBar.vertical: QuiScrollBar {}

        Loader {
            id: contentLoader
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.rightMargin: 8
            height: {
                if (!control.hasSelection) {
                    return 60
                } else if (control.multiSelection) {
                    return 60
                } else {
                    return item ? item.implicitHeight : 220
                }
            }
            sourceComponent: {
                if (!control.hasSelection) {
                    return emptyStateComponent
                } else if (control.multiSelection) {
                    return multiSelectStateComponent
                } else {
                    return editorComponent
                }
            }
        }
    }

    // 空状态组件
    Component {
        id: emptyStateComponent
        Item {
            QuiText {
                anchors.centerIn: parent
                text: "请选择一个标注实例"
                color: QuiColor.FontDark
            }
        }
    }

    // 多选状态组件
    Component {
        id: multiSelectStateComponent
        Item {
            QuiText {
                anchors.centerIn: parent
                text: "已选择多个实例，不支持批量编辑"
                color: QuiColor.FontDark
            }
        }
    }

    // 编辑器组件
    Component {
        id: editorComponent
        ColumnLayout {
            width: parent.width

            // 类别选择器行
            RowLayout {
                Layout.fillWidth: true

                QuiText {
                    text: "类别"
                    Layout.preferredWidth: 50
                    Layout.alignment: Qt.AlignVCenter
                }

                LabelClassSelector {
                    id: classSelector
                    Layout.fillWidth: true
                    labelClassesModel: control.labelClasses
                    currentClassId: control.selectedLabelClassId
                    enabled: control.hasSelection && !control.multiSelection

                    onClassChanged: function(newClassId) {
                        control.commitClassChange(newClassId)
                    }
                }
            }

            RowLayout {
                visible: control.maskSelection || control.polygonSelection
                QuiText { text: (control.selectedLabelData?.region_type_label ?? "") + " · " + (control.selectedLabelData?.area ?? 0) + " px" }
                ToolButton {
                    visible: control.maskSelection
                    text: "编辑 Mask"
                    onClicked: control.editMaskRequested(control.selectedLabelData)
                }
            }

            // X 行
            RowLayout {
                Layout.fillWidth: true

                QuiText {
                    text: "X"
                    Layout.preferredWidth: 50
                    Layout.alignment: Qt.AlignVCenter
                }

                QuiSpinEditor {
                    id: xEditor
                    Layout.fillWidth: true
                    label: ""
                    value: control.selectedLabelData ? control.selectedLabelData.x : 0
                    minValue: 0
                    maxValue: 10000
                    step: 1
                    decimals: 0
                    enabled: control.canEditBounds

                    onEditingFinished: {
                        control.commitGeometryChange(xEditor.value, yEditor.value, widthEditor.value, heightEditor.value)
                    }
                }
            }

            // Y 行
            RowLayout {
                Layout.fillWidth: true

                QuiText {
                    text: "Y"
                    Layout.preferredWidth: 50
                    Layout.alignment: Qt.AlignVCenter
                }

                QuiSpinEditor {
                    id: yEditor
                    Layout.fillWidth: true
                    label: ""
                    value: control.selectedLabelData ? control.selectedLabelData.y : 0
                    minValue: 0
                    maxValue: 10000
                    step: 1
                    decimals: 0
                    enabled: control.canEditBounds

                    onEditingFinished: {
                        control.commitGeometryChange(xEditor.value, yEditor.value, widthEditor.value, heightEditor.value)
                    }
                }
            }

            // 宽度行
            RowLayout {
                Layout.fillWidth: true

                QuiText {
                    text: "宽度"
                    Layout.preferredWidth: 50
                    Layout.alignment: Qt.AlignVCenter
                }

                QuiSpinEditor {
                    id: widthEditor
                    Layout.fillWidth: true
                    label: ""
                    value: control.selectedLabelData ? control.selectedLabelData.width : 0
                    minValue: 1
                    maxValue: 10000
                    step: 1
                    decimals: 0
                    enabled: control.canEditBounds

                    onEditingFinished: {
                        control.commitGeometryChange(xEditor.value, yEditor.value, widthEditor.value, heightEditor.value)
                    }
                }
            }

            // 高度行
            RowLayout {
                Layout.fillWidth: true

                QuiText {
                    text: "高度"
                    Layout.preferredWidth: 50
                    Layout.alignment: Qt.AlignVCenter
                }

                QuiSpinEditor {
                    id: heightEditor
                    Layout.fillWidth: true
                    label: ""
                    value: control.selectedLabelData ? control.selectedLabelData.height : 0
                    minValue: 1
                    maxValue: 10000
                    step: 1
                    decimals: 0
                    enabled: control.canEditBounds

                    onEditingFinished: {
                        control.commitGeometryChange(xEditor.value, yEditor.value, widthEditor.value, heightEditor.value)
                    }
                }
            }
        }
    }
}
