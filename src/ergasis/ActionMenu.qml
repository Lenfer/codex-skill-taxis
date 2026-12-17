import QtQuick
import QtQuick.Controls.Basic

Menu {
    id: actions
    required property string actionName
    required property string accessibleLabel
    property string disabledHint: ""
    property string description: ""
    property bool available: true
    signal invoked()
    property string label: "Delete"
    width: Math.max(98, deleteProject.contentItem.implicitWidth + 34); padding: 3
    background: Rectangle { radius: 7; color: "#282828"; border.color: "#484848" }
    MenuItem {
        id: deleteProject
        objectName: actions.actionName
        ToolTip.visible: actions.visible && !enabled
        ToolTip.text: actions.disabledHint
        enabled: actions.available
        text: actions.label
        Accessible.name: actions.accessibleLabel
        Accessible.description: enabled ? actions.description : actions.disabledHint
        implicitHeight: 30
        background: Rectangle { radius: 5; color: deleteProject.highlighted ? "#40302f" : "transparent" }
        contentItem: Row {
            spacing: 9
            opacity: deleteProject.enabled ? 1 : 0.45
            Image { anchors.verticalCenter: parent.verticalCenter; width: 13; height: 13; source: "qrc:/ergasis/delete-project.svg" }
            Label { anchors.verticalCenter: parent.verticalCenter; text: deleteProject.text; color: "#ff8888" }
        }
        onTriggered: actions.invoked()
    }
}
