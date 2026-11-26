import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Qt.labs.qmlmodels

import dltool.ui
import dltool.data
import quickui

QuiPopup {
    id: control
    width: 960
    height: 680
    modal: true

    property DataManager dataManager: null
    property var statisticsModel: dataManager ? dataManager.categoryStatisticsModel : null
    property bool applyFilter: false
    property int currentDimension: 0  // 0: instance dimension, 1: image dimension

    readonly property bool hasInstanceGeometry: statisticsModel ? statisticsModel.hasInstanceGeometry : false
    readonly property var tabSpecs: {
        var specs = [
            { key: "category", title: qsTr("类别统计") },
            { key: "imageDimensions", title: qsTr("图像宽高分布") }
        ]
        if (control.hasInstanceGeometry) {
            specs.push({ key: "boxDimensions", title: qsTr("实例外接矩形宽高分布") })
            specs.push({ key: "boxCenters", title: qsTr("实例中心位置分布") })
        }
        return specs
    }
    readonly property string currentTabKey: {
        var idx = tabBar.currentIndex
        return idx >= 0 && idx < tabSpecs.length ? tabSpecs[idx].key : "category"
    }

    property real rowHeight: 45

    function open() {
        if (tabBar.currentIndex >= tabSpecs.length)
            tabBar.currentIndex = 0
        visible = true
        if (statisticsModel) {
            statisticsModel.applyFilter = control.applyFilter
            statisticsModel.active = true
        }
    }

    function close() {
        visible = false
    }

    onVisibleChanged: {
        if (statisticsModel)
            statisticsModel.active = control.visible
    }

    onHasInstanceGeometryChanged: {
        if (!control.hasInstanceGeometry && tabBar.currentIndex >= tabSpecs.length)
            tabBar.currentIndex = 0
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12

        // 标题与 Tab 切换栏
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            QuiText {
                text: qsTr("数据统计")
                font: QuiFont.Title
            }

            TabBar {
                id: tabBar
                Layout.fillWidth: true
                background: Rectangle {
                    color: "transparent"
                }

                Repeater {
                    model: control.tabSpecs
                    delegate: QuiTabButton {
                        required property var modelData
                        text: modelData.title
                        implicitHeight: 34
                        showIndicator: true
                        normalColor: "transparent"
                        checkedColor: "transparent"
                    }
                }
            }
        }

        // 内容区
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Tab 0: 原类别统计表
            Rectangle {
                anchors.fill: parent
                visible: control.currentTabKey === "category"
                color: QuiColor.Background
                border.color: QuiColor.Black
                border.width: 1
                radius: 4

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 0
                    spacing: 0

                    CategoryStatisticsHeader {
                        id: horizontalHeader
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        syncView: tableView
                        currentDimension: control.currentDimension
                        onDimensionChanged: function(dimension) {
                            control.currentDimension = dimension
                        }
                    }

                    TableView {
                        id: tableView
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        model: control.statisticsModel

                        columnWidthProvider: function(column) {
                            if (column === 1)
                                return tableView.width / 2
                            return tableView.width / 4
                        }

                        rowHeightProvider: function(row) {
                            return control.rowHeight
                        }

                        ScrollBar.vertical: QuiScrollBar {}

                        delegate: DelegateChooser {
                            // 第一列：类别名称
                            DelegateChoice {
                                column: 0
                                Rectangle {
                                    implicitHeight: rowHeight
                                    color: row % 2 === 0 ? QuiColor.Background : QuiColor.Primary
                                    border.color: QuiColor.Black
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 15
                                        anchors.rightMargin: 10
                                        spacing: 8

                                        Rectangle {
                                            Layout.preferredWidth: 30
                                            Layout.preferredHeight: 30
                                            radius: 3
                                            color: model.categoryColor ? model.categoryColor : "#808080"
                                            border.width: 1
                                            border.color: QuiColor.Border
                                        }

                                        QuiText {
                                            text: model.categoryName ? model.categoryName : ""
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                            color: QuiColor.FontPrimary
                                        }
                                    }
                                }
                            }

                            // 第二列：分布比例（柱状图）
                            DelegateChoice {
                                column: 1
                                Rectangle {
                                    implicitHeight: rowHeight
                                    color: row % 2 === 0 ? QuiColor.Background : QuiColor.Primary
                                    border.color: QuiColor.Black
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 10
                                        spacing: 0

                                        Rectangle {
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: 24
                                            color: "transparent"

                                            Rectangle {
                                                height: 24
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: {
                                                    var percentage = control.currentDimension === 0
                                                        ? (model.instancePercentage || 0)
                                                        : (model.imagePercentage || 0)
                                                    return parent.width * percentage
                                                }
                                                color: model.categoryColor ? model.categoryColor : "#808080"
                                                radius: 3
                                            }
                                        }

                                        QuiText {
                                            Layout.preferredWidth: 60
                                            text: {
                                                var percentage = control.currentDimension === 0
                                                    ? (model.instancePercentage || 0)
                                                    : (model.imagePercentage || 0)
                                                return (percentage * 100).toFixed(1) + "%"
                                            }
                                            horizontalAlignment: Text.AlignRight
                                        }
                                    }
                                }
                            }

                            // 第三列：数量
                            DelegateChoice {
                                column: 2
                                Rectangle {
                                    implicitHeight: rowHeight
                                    color: row % 2 === 0 ? QuiColor.Background : QuiColor.Primary
                                    border.color: QuiColor.Black
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 15
                                        anchors.rightMargin: 15
                                        spacing: 0

                                        Item {
                                            Layout.fillHeight: true
                                            Layout.fillWidth: true
                                            QuiText {
                                                anchors.fill: parent
                                                text: model.instanceCount || 0
                                                horizontalAlignment: Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                        }
                                        Item {
                                            Layout.fillHeight: true
                                            Layout.fillWidth: true
                                            QuiText {
                                                anchors.fill: parent
                                                text: model.imageCount || 0
                                                horizontalAlignment: Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Tab 1: 图像宽高分布
            Rectangle {
                anchors.fill: parent
                visible: control.currentTabKey === "imageDimensions"
                color: QuiColor.Background
                radius: 4

                HeatmapChart {
                    anchors.fill: parent
                    anchors.margins: 12
                    heatmapData: control.statisticsModel ? control.statisticsModel.imageDimensionsHeatmap : ({})
                    xLabel: qsTr("图像宽（像素）")
                    yLabel: qsTr("图像高（像素）")
                    reverseY: false
                    showPercent: true
                    valueFormat: "decimal"
                }
            }

            // Tab 2: 实例外接矩形宽高分布
            Rectangle {
                anchors.fill: parent
                visible: control.currentTabKey === "boxDimensions"
                color: QuiColor.Background
                radius: 4

                HeatmapChart {
                    anchors.fill: parent
                    anchors.margins: 12
                    heatmapData: control.statisticsModel ? control.statisticsModel.boxDimensionsHeatmap : ({})
                    xLabel: qsTr("外接矩形宽（像素）")
                    yLabel: qsTr("外接矩形高（像素）")
                    reverseY: false
                    showPercent: true
                    valueFormat: "decimal"
                }
            }

            // Tab 3: 实例中心位置分布
            Rectangle {
                anchors.fill: parent
                visible: control.currentTabKey === "boxCenters"
                color: QuiColor.Background
                radius: 4

                HeatmapChart {
                    anchors.fill: parent
                    anchors.margins: 12
                    heatmapData: control.statisticsModel ? control.statisticsModel.boxCentersHeatmap : ({})
                    xLabel: qsTr("水平位置")
                    yLabel: qsTr("垂直位置")
                    reverseY: true
                    showPercent: true
                    valueFormat: "decimal"
                }
            }
        }

        // 底部按钮栏
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            QuiCheckBox {
                id: filterCheckBox
                text: qsTr("应用筛选条件")
                checked: control.applyFilter
                onCheckedChanged: {
                    control.applyFilter = checked
                    if (control.statisticsModel) {
                        control.statisticsModel.applyFilter = checked
                    }
                }
            }

            QuiText {
                visible: control.statisticsModel !== null && control.statisticsModel.imageSizesLoading
                color: QuiColor.FontDark
                text: qsTr("正在读取图像尺寸...")
            }

            Item {
                Layout.fillWidth: true
            }

            QuiButton {
                text: qsTr("关闭")
                onClicked: {
                    control.close()
                }
            }
        }
    }
}
