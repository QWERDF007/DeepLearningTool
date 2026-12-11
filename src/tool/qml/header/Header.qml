import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

import dltool.ui
import dltool.project
import dltool.data
import dltool.feature
import dltool.settings
import dltool.tool
import quickui

Rectangle {
    id: header
    width: 600
    height: 80
    color: QuiColor.Primary

    property int currentIndex: 0
    property var leaveDraft: function(next){next();return true}
    onCurrentIndexChanged: if(mainTabBar.currentIndex!==currentIndex)mainTabBar.currentIndex=currentIndex
    property var globalFilter: ProjectManager.currentProject ? ProjectManager.currentProject.dataManager.globalFilter : null
    property FeatureManager featureManager: ProjectManager.currentProject ? ProjectManager.currentProject.featureManager : null
    property var imageSearch: featureManager ? featureManager.imageSearch : null
    property var smartAnnotation: featureManager ? featureManager.smartAnnotation : null
    property bool syncingFileNameFilter: false

    onGlobalFilterChanged: syncFileNameFilterField()

    function syncFileNameFilterField() {
        const nextText = globalFilter ? globalFilter.fileNameFilterText : ""
        syncingFileNameFilter = true
        fileNameFilterTimer.stop()
        if (fileNameFilterField.text !== nextText) {
            fileNameFilterField.text = nextText
        }
        syncingFileNameFilter = false
    }

    Timer {
        id: fileNameFilterTimer
        interval: 180
        repeat: false
        onTriggered: {
            if (header.globalFilter && !header.syncingFileNameFilter
                    && fileNameFilterField.text !== header.globalFilter.fileNameFilterText) {
                header.globalFilter.fileNameFilterText = fileNameFilterField.text
            }
        }
    }

    Connections {
        target: SignalHelper
        function onChangeTabBarIndex(index) {
            mainTabBar.currentIndex = index
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 5
        anchors.rightMargin: 5
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            MenuTabBar {
                id: mainTabBar
                onCurrentIndexChanged:{const target=currentIndex;if(target<0||target===header.currentIndex)return;if(header.currentIndex===2){header.leaveDraft(function(){header.currentIndex=target});if(header.currentIndex!==target)currentIndex=header.currentIndex}else header.currentIndex=target}
                Layout.fillWidth: true
                Layout.fillHeight: true
                Repeater {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: ["项目", "图库", "标注", "检查", "训练", "评估", "导出"]
                    delegate: QuiTabButton {
                        id: tbtn
                        width: 100
                        height: parent ? parent.height : 36
                        text: modelData
                        focusPolicy: Qt.NoFocus
                        enabled: modelData === "项目" || (ProjectManager.currentProject ? true : false)
                    }
                }
            }
            ToolBar {
                Layout.fillHeight: true
                background: Rectangle {
                    color: QuiColor.Primary
                }

                RowLayout {
                    anchors.verticalCenter: parent.verticalCenter
                    QuiTextIconButton {
                        iconSource: QuiFontIcon.AreaChart
                        text: "统计"
                        enabled: ProjectManager.currentProject !== null
                        onClicked: {
                            categoryStatisticsDialog.open()
                        }
                    }
                    QuiTextIconButton {
                        iconSource: QuiFontIcon.AllApps
                        text: "任务"
                        enabled: ProjectManager.currentProject !== null
                        onClicked: {
                            taskCenterWindow.open()
                        }
                    }
                }
            }
            Rectangle { // splitter
                color: QuiColor.Background
                width: 5
                Layout.fillHeight: true
            }
            ToolBar {
                Layout.fillHeight: true
                background: Rectangle {
                    color: QuiColor.Primary
                }

                RowLayout {
                    anchors.verticalCenter: parent.verticalCenter
                    QuiTextIconButton {
                        id: helpButton
                        objectName: "helpButton"
                        iconSource: QuiFontIcon.Help
                        text: "帮助"
                        focusPolicy: Qt.StrongFocus
                        onClicked: helpMenu.open()

                        QuiMenu {
                            id: helpMenu
                            objectName: "helpMenu"
                            y: helpButton.height + 4
                            focus: true
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent | Popup.CloseOnPressOutside
                            onClosed: helpButton.forceActiveFocus()

                            QuiMenuItem {
                                objectName: "helpDocMenuItem"
                                text: "文档"
                                iconSource: QuiFontIcon.Document
                                onTriggered: {
                                    HelpController.openDocumentation()
                                }
                            }
                        }
                    }
                    QuiTextIconButton {
                        iconSource: QuiFontIcon.Settings
                        text: "设置"
                        onClicked: settingsDialog.open()
                    }
                }
            }
        }
        RowLayout { // TODO: 过滤栏
            id: filterBar
            Layout.fillWidth: true
            Layout.fillHeight: true
            ToolBar {
                Layout.fillHeight: true
                background: Rectangle {
                    color: QuiColor.Primary
                }
                RowLayout {
                    QuiTextIconButton {
                        iconSource: QuiFontIcon.Filter
                        text: globalFilter && globalFilter.isActive 
                              ? "过滤: " + globalFilter.activeFilterCount + " 个条件"
                              : "过滤"
                    }
                    
                    QuiTextIconButton {
                        iconSource: QuiFontIcon.Clear
                        text: "清除所有"
                        visible: globalFilter && globalFilter.isActive
                        onClicked: {
                            if (globalFilter) {
                                globalFilter.clearAllFilters()
                                // Reset UI state
                                datasetDropDown.checked = false
                                datasetDropDown.selectAll(false)
                                imageTagDropDown.checked = false
                                imageTagDropDown.selectAll(false)
                                labelTagDropDown.checked = false
                                labelTagDropDown.selectAll(false)
                                labelClassImageDropDown.checked = false
                                labelClassImageDropDown.selectAll(false)
                                customFilterDropDown.checked = false
                                customFilterDropDown.deselectAll(false)
                                fileNameFilterField.text = ""
                            }
                        }
                    }

                    

                    DropDownMenuButton {
                        id: datasetDropDown
                        Layout.fillHeight: true
                        Layout.preferredWidth: 210
                        text: "按数据集:"
                        filterType: GlobalFilter.FilterType.Dataset
                        globalFilter: header.globalFilter
                        model: ProjectManager.currentProject ? ProjectManager.currentProject.dataManager.datasetFilterItems : null
                    }
                    DropDownMenuButton {
                        id: imageTagDropDown
                        Layout.fillHeight: true
                        Layout.preferredWidth: 210
                        text: "按图像Tag:"
                        filterType: GlobalFilter.FilterType.ImageTag
                        globalFilter: header.globalFilter
                        model: ProjectManager.currentProject ? ProjectManager.currentProject.dataManager.imageTagFilterItems : null
                    }
                    DropDownMenuButton {
                        id: labelTagDropDown
                        Layout.fillHeight: true
                        Layout.preferredWidth: 210
                        text: "按标注Tag:"
                        filterType: GlobalFilter.FilterType.LabelTag
                        globalFilter: header.globalFilter
                        model: ProjectManager.currentProject ? ProjectManager.currentProject.dataManager.labelTagFilterItems : null
                    }
                    DropDownMenuButton {
                        id: labelClassImageDropDown
                        Layout.fillHeight: true
                        Layout.preferredWidth: 210
                        text: "按标签类别:"
                        filterType: GlobalFilter.FilterType.ImageLabelClass
                        globalFilter: header.globalFilter
                        model: ProjectManager.currentProject ? ProjectManager.currentProject.dataManager.labelClassFilterItems : null
                    }

                    DropDownMenuButton {
                        id: customFilterDropDown
                        Layout.fillHeight: true
                        Layout.preferredWidth: 210
                        text: "自定义过滤"
                        filterType: GlobalFilter.FilterType.Custom
                        globalFilter: header.globalFilter
                        model: ProjectManager.currentProject ? ProjectManager.currentProject.dataManager.customFilterItems : null
                        selectAllByDefault: false
                    }

                    QuiTextField {
                        id: fileNameFilterField
                        Layout.fillHeight: true
                        Layout.preferredWidth: 160
                        placeholderText: "按文件名过滤"
                        enabled: globalFilter !== null
                        selectByMouse: true
                        onTextChanged: {
                            if (!header.syncingFileNameFilter && globalFilter && text !== globalFilter.fileNameFilterText) {
                                fileNameFilterTimer.restart()
                            }
                        }
                    }
                }
            }
        }
    }
    
    // Clear filter UI state when project changes
    Connections {
        target: ProjectManager
        function onCurrentProjectChanged() {
            // Reset dropdown UI state
            datasetDropDown.checked = false
            imageTagDropDown.checked = false
            labelTagDropDown.checked = false
            labelClassImageDropDown.checked = false
            customFilterDropDown.checked = false
            header.syncFileNameFilterField()
        }
    }

    Connections {
        target: header.globalFilter
        ignoreUnknownSignals: true
        function onFilterStateChanged() {
            header.syncFileNameFilterField()
        }
    }
    
    CategoryStatisticsDialog {
        id: categoryStatisticsDialog
        dataManager: ProjectManager.currentProject ? ProjectManager.currentProject.dataManager : null
    }

    TaskCenterWindow {
        id: taskCenterWindow
        transientParent: header.Window.window
        taskManager: ProjectManager.currentProject ? ProjectManager.currentProject.taskManager : null
    }

    SettingsDialog {
        id: settingsDialog
        transientParent: header.Window.window
        imageSearch: header.imageSearch
        smartAnnotation: header.smartAnnotation
    }
}
