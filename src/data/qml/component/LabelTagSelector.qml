import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import dltool.data
import quickui

QuiComboBox {
    id: control

    normalColor: QuiColor.Button

    property ImageTagsModel imageTagsModel: null
    property int currentTagId: -1
    property string fallbackText: ""
    property bool showMultipleDifferent: false
    property string multipleDifferentText: "不同Tag"

    signal tagChanged(int newTagId)

    property bool _updating: false

    implicitWidth: 200
    implicitHeight: 32

    enabled: imageTagsModel !== null && count > 0
    model: imageTagsModel
    textRole: "name"

    displayText: {
        if (showMultipleDifferent) {
            return multipleDifferentText
        }
        if (currentIndex >= 0 && imageTagsModel) {
            let modelIndex = imageTagsModel.index(currentIndex, 0)
            return imageTagsModel.data(modelIndex, ImageTagsModel.NameRole)
        }
        return fallbackText
    }

    Component.onCompleted: {
        syncCurrentIndex()
    }

    onCurrentTagIdChanged: {
        syncCurrentIndex()
    }

    onImageTagsModelChanged: {
        syncCurrentIndex()
    }

    Connections {
        target: control.imageTagsModel
        function onRowsInserted() {
            control.syncCurrentIndex()
        }
        function onRowsRemoved() {
            control.syncCurrentIndex()
        }
        function onModelReset() {
            control.syncCurrentIndex()
        }
    }

    function syncCurrentIndex() {
        if (_updating || !imageTagsModel) {
            if (!imageTagsModel) {
                currentIndex = -1
            }
            return
        }
        _updating = true

        var rowCount = imageTagsModel.rowCount()
        for (var i = 0; i < rowCount; i++) {
            var modelIndex = imageTagsModel.index(i, 0)
            var tagId = imageTagsModel.data(modelIndex, ImageTagsModel.TagIdRole)
            if (tagId === currentTagId) {
                currentIndex = i
                _updating = false
                return
            }
        }

        currentIndex = -1
        _updating = false
    }

    onActivated: function(index) {
        if (_updating || !imageTagsModel || index < 0) return

        var modelIndex = imageTagsModel.index(index, 0)
        var newTagId = imageTagsModel.data(modelIndex, ImageTagsModel.TagIdRole)

        if (newTagId !== currentTagId || showMultipleDifferent) {
            tagChanged(newTagId)
            syncCurrentIndex()
        }
    }

    delegate: ItemDelegate {
        id: delegateItem
        width: ListView.view ? ListView.view.width : control.width
        height: 32
        highlighted: control.highlightedIndex === index
        hoverEnabled: control.hoverEnabled

        contentItem: RowLayout {
            spacing: 8
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 8

            QuiText {
                text: model.name !== undefined ? model.name : ""
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
        }

        background: Rectangle {
            color: delegateItem.highlighted ? QuiColor.Hovered : QuiColor.Transparent
        }
    }

    contentItem: Item {
        implicitHeight: 32

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: control.indicator ? control.indicator.width + 8 : 8
            spacing: 8

            QuiText {
                text: control.displayText
                textColor: control.enabled ? QuiColor.FontPrimary : QuiColor.FontDark
                Layout.fillWidth: true
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
        }
    }
}
