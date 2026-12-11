import QtQuick
import quickui

QuiMenu {
    id: menu
    required property LabelShapeActions shapeActions
    property bool allowEdit: false
    title: "区域形态"
    enabled: shapeActions.available !== 0 && shapeActions.editable

    QuiMenuItem {
        visible: menu.allowEdit
        action: menu.shapeActions.edit
    }
    QuiMenuItem {
        action: menu.shapeActions.toMask
    }
    QuiMenuItem {
        action: menu.shapeActions.toPolygon
    }
    QuiMenuItem {
        action: menu.shapeActions.merge
    }
    QuiMenuItem {
        action: menu.shapeActions.split
    }
}
