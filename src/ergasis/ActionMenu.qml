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
    property bool showReadAction: false
    property bool readAvailable: false
    property string readActionName: ""
    property string readAccessibleLabel: "Mark as read"
    signal readInvoked()
    width: showReadAction ? 150 : Math.max(98, deleteProject.contentItem.implicitWidth + 34)
    padding: 3
    background: Rectangle {
        radius: 7; color: "#282828"; border.color: "#484848"
        MouseArea {
            id: disabledDeleteHover
            x: actions.padding; y: actions.padding + 30
            width: actions.availableWidth; height: 30
            enabled: actions.showReadAction && !deleteProject.enabled
            acceptedButtons: Qt.NoButton
            hoverEnabled: true
        }
    }
    MenuItem {
        id: readProject
        objectName: actions.readActionName
        visible: actions.showReadAction
        enabled: visible && actions.readAvailable
        text: "Mark as read"
        Accessible.name: actions.readAccessibleLabel
        Accessible.description: enabled ? "Mark known changes in all active tasks as read" : "No unread events"
        implicitHeight: visible ? 30 : 0
        leftPadding: 0
        background: Rectangle {
            radius: 5
            color: readProject.enabled && readProject.highlighted ? "#29413e" : "transparent"
            border.color: readProject.visualFocus || (readProject.activeFocus && !readProject.hovered) ? "#7dd9d0" : "transparent"
        }
        contentItem: Row {
            leftPadding: 9; spacing: 9
            opacity: readProject.enabled ? 1 : 0.45
            Image { anchors.verticalCenter: parent.verticalCenter; width: 13; height: 13; source: "qrc:/ergasis/mark-as-read.svg" }
            Label { anchors.verticalCenter: parent.verticalCenter; text: readProject.text; color: "#7dd9d0"; font.pixelSize: 12 }
        }
        onTriggered: actions.readInvoked()
    }
    MenuItem {
        id: deleteProject
        objectName: actions.actionName
        readonly property bool disabledHintVisible: actions.visible && !enabled && (!actions.showReadAction
            || activeFocus || hovered || disabledDeleteHover.containsMouse)
        ToolTip.visible: disabledHintVisible
        ToolTip.delay: actions.showReadAction ? 450 : 0
        ToolTip.text: actions.disabledHint
        enabled: actions.available
        text: actions.label
        Accessible.name: actions.accessibleLabel
        Accessible.description: enabled ? actions.description : actions.disabledHint
        implicitHeight: 30
        leftPadding: actions.showReadAction ? 0 : 6
        background: Rectangle {
            radius: 5
            color: deleteProject.enabled && deleteProject.highlighted ? "#40302f" : "transparent"
            border.color: actions.showReadAction && (deleteProject.visualFocus || (deleteProject.activeFocus && !deleteProject.hovered))
                ? "#7dd9d0" : "transparent"
        }
        contentItem: Row {
            leftPadding: actions.showReadAction ? 9 : 0; spacing: 9
            opacity: deleteProject.enabled ? 1 : 0.45
            Image { anchors.verticalCenter: parent.verticalCenter; width: 13; height: 13; source: "qrc:/ergasis/delete-project.svg" }
            Label { anchors.verticalCenter: parent.verticalCenter; text: deleteProject.text; color: "#ff8888"; font.pixelSize: actions.showReadAction ? 12 : actions.font.pixelSize }
        }
        onTriggered: actions.invoked()
    }
}
