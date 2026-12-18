import QtQuick
import QtQuick.Controls.Basic

Rectangle {
    required property var hostWindow
    required property point hotspot
    required property string taskId
    required property string caption
    objectName: "boardDragPreview"
    x: hotspot.x + 28 + width <= parent.width - 8 ? hotspot.x + 28 : hotspot.x - 28 - width
    y: hotspot.y + 16 + height <= parent.height - 8 ? hotspot.y + 16 : hotspot.y - 16 - height
    width: 184; height: 62; radius: 8
    color: "#242424"; border.color: "#515151"
    Label {
        x: 12; y: 10; width: parent.width - 24
        text: parent.taskId; font.family: hostWindow.monoFontFamily; font.pixelSize: 11
        color: hostWindow.muted; elide: Text.ElideMiddle
    }
    Label {
        x: 12; y: 32; width: parent.width - 24
        text: parent.caption; font.pixelSize: 13; font.weight: Font.Medium
        color: hostWindow.textColor; elide: Text.ElideRight
    }
}
