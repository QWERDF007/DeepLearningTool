import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import dltool.data
import dltool.ui
import quickui

Rectangle {
    id: sidebar
    color: QuiColor.Primary
    border.color: QuiColor.Border

    property var canvas
    readonly property var maskEditor: canvas?.maskEditor ?? null
    readonly property LabelShapeActions shapeActions: canvas?.actions?.shapeActions ?? null
    component ShapeButton: QuiTextIconButton {
        Layout.preferredWidth: 32
        Layout.preferredHeight: 32
    }
    property bool hasSelection: false
    property bool showBoundingBoxes: false

    signal deleteSelected
    signal toggleBoundingBoxes
    signal copySelected

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        spacing: 6

        QuiTextIconButton {
            Layout.preferredWidth: 32
            Layout.preferredHeight: 32
            iconSource: QuiFontIcon.Delete
            text: "删除选中标签实例"
            enabled: sidebar.hasSelection
            onClicked: sidebar.deleteSelected()
        }

        QuiTextIconButton {
            Layout.preferredWidth: 32
            Layout.preferredHeight: 32
            normalColor: sidebar.showBoundingBoxes ? QuiColor.Highlight : QuiColor.Button
            iconSource: QuiFontIcon.View
            text: "显示外接矩形"
            onClicked: sidebar.toggleBoundingBoxes()
        }

        QuiTextIconButton {
            Layout.preferredWidth: 32
            Layout.preferredHeight: 32
            iconSource: QuiFontIcon.Copy
            text: "复制选中标签实例"
            enabled: sidebar.hasSelection
            onClicked: sidebar.copySelected()
        }

        Loader {
            active: !!sidebar.maskEditor?.enabledTool
            visible: active
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: Component {
                Flickable {
                    clip: true
                    contentWidth: maskTools.implicitWidth
                    contentHeight: height
                    flickableDirection: Flickable.HorizontalFlick
                    MaskToolbar {
                        id: maskTools
                        anchors.verticalCenter: parent.verticalCenter
                        session: sidebar.maskEditor.session
                        onConfirmRequested: sidebar.maskEditor.confirm()
                        onCancelRequested: sidebar.maskEditor.cancel()
                    }
                }
            }
        }
        Item {
            visible: !sidebar.maskEditor?.enabledTool
            Layout.fillWidth: true
        }
        RowLayout {
            visible: !sidebar.maskEditor?.enabledTool && !!sidebar.shapeActions?.available
            spacing: 4
            ShapeButton {
                objectName: "toMaskButton"
                iconSource: QuiFontIcon.Switch
                action: sidebar.shapeActions?.toMask ?? null
            }
            ShapeButton {
                objectName: "toPolygonButton"
                iconSource: QuiFontIcon.Draw
                action: sidebar.shapeActions?.toPolygon ?? null
            }
            ShapeButton {
                objectName: "mergeButton"
                iconSource: QuiFontIcon.Group
                action: sidebar.shapeActions?.merge ?? null
            }
            ShapeButton {
                objectName: "splitButton"
                iconSource: QuiFontIcon.Split20
                action: sidebar.shapeActions?.split ?? null
            }
        }
    }
}
