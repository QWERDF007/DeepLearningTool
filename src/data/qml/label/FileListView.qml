import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQml.Models

import dltool.ui
import dltool.data
import quickui
import "../component"

SidebarPanelBase {
    id: fileListView
    title: "文件列表:"
    headerRightMargin: 10

    property var leaveDraft: function(next){next()}
    property DataManager dataManager
    property ImageInstancesModel model: dataManager ? dataManager.imageInstances : null
    property ItemSelectionModel selection: model ? model.selection : null
    property int total: model ? model.count : 0
    property int current: selection ? selection.currentIndex.row : -1
    property string contextFileName: ""
    property string contextFilePath: ""

    headerRightItem: QuiText {
        anchors.verticalCenter: parent.verticalCenter
        text: fileListView.current >= 0 ? (fileListView.current + 1) + " / " + fileListView.total : ""
        font: QuiFont.Subtitle
    }

    QuiMenu {
        id: fileContextMenu
        width: 200

        QuiMenuItem {
            text: "复制图像文件名"
            iconSource: QuiFontIcon.Copy
            enabled: fileListView.contextFileName.length > 0
            onTriggered: fileListView.copyText(fileListView.contextFileName)
        }

        QuiMenuItem {
            text: "复制图像文件路径"
            iconSource: QuiFontIcon.Copy
            enabled: fileListView.contextFilePath.length > 0
            onTriggered: fileListView.copyText(fileListView.contextFilePath)
        }

        DatasetSubMenu {
            id: copyToDatasetMenu
            title: "复制到"
            dataManager: fileListView.dataManager
            itemEnabled: fileListView.dataManager && fileListView.selection && fileListView.selection.hasSelection
            onDatasetTriggered: function(datasetId) {
                if (fileListView.dataManager && fileListView.model) {
                    fileListView.dataManager.copyToDataset(fileListView.model.getSelectedImagesId(), datasetId)
                }
            }
        }

        DatasetSubMenu {
            id: moveToDatasetMenu
            title: "移动到"
            dataManager: fileListView.dataManager
            itemEnabled: fileListView.dataManager && fileListView.selection && fileListView.selection.hasSelection
            onDatasetTriggered: function(datasetId) {
                if (fileListView.dataManager && fileListView.model) {
                    fileListView.dataManager.moveToDataset(fileListView.model.getSelectedImagesId(), datasetId)
                }
            }
        }

        QuiMenuItem {
            text: "删除图像"
            iconSource: QuiFontIcon.Delete
            enabled: fileListView.dataManager !== null && fileListView.current >= 0
            onTriggered: deleteConfirmDialog.open()
        }
    }

    TextEdit {
        id: clipboard
        visible: false
    }

    QuiContentDialog {
        id: deleteConfirmDialog
        title: "删除图像"
        message: fileListView.contextFileName.length > 0
                 ? "确定删除图像 “" + fileListView.contextFileName + "” 吗?"
                 : "确定删除当前图像吗?"
        onPositiveClicked: function() {
            if (fileListView.dataManager) {
                fileListView.leaveDraft(function(){fileListView.dataManager.deleteSelectedImages()})
            }
        }
    }

    ListView {
        id: listView
        anchors.fill: parent
        clip: true
        spacing: 2
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: QuiScrollBar {}
        model: fileListView.model

        delegate: FileListDelegate {
            width: listView.width - 8
            height: 24
            filePath: model.path ? model.path : ""
            selected: model.selected ? model.selected : false
            hasLabels: model.hasLabels ? model.hasLabels : false
            onClicked: fileListView.switchToImage(index)
            onRightClicked: {
                fileListView.switchToImage(index,function(){
                fileListView.contextFileName = model.name ? model.name : ""
                fileListView.contextFilePath = model.path ? model.path : ""
                fileContextMenu.popup()})
            }
        }

        // 当前项改变时自动滚动
        Connections {
            target: fileListView.selection
            function onCurrentChanged(current, previous) {
                if (current.valid) {
                    listView.positionViewAtIndex(current.row, ListView.Contain)
                }
            }
        }
    }

    function switchToImage(index, then) {
        if(index===current){if(then)then();return}
        leaveDraft(function(){
        if (selection && fileListView.model) {
            let newIndex = fileListView.model.index(index, 0)
            selection.select(newIndex, ItemSelectionModel.ClearAndSelect)
            selection.setCurrentIndex(newIndex, ItemSelectionModel.Select)
            fileListView.model.lastIndex = index
            if(then)then()
        }
        })
    }

    function copyText(text) {
        clipboard.text = text
        clipboard.selectAll()
        clipboard.copy()
    }

    Shortcut {
        enabled: fileListView.visible
        sequences: ["Up", "Left"]
        onActivated: {
            if (selection && total > 0) {
                let row = Math.max(0, current - 1)
                fileListView.switchToImage(row)
            }
        }
    }

    Shortcut {
        enabled: fileListView.visible
        sequences: ["Down", "Right"]
        onActivated: {
            if (selection && total > 0) {
                let row = Math.min(total - 1, current + 1)
                fileListView.switchToImage(row)
            }
        }
    }
}
