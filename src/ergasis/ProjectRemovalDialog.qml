import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

Dialog {
    id: removal
    objectName: "projectRemovalDialog"
    property url path
    property string projectName
    property string fullPath
    property string expectedCurrent
    property bool second: false
    property var drafts: []
    signal confirmed()
    anchors.centerIn: parent
    width: Math.min(472, parent.width - 24)
    modal: true
    padding: 24
    closePolicy: Popup.CloseOnEscape
    focus: true
    onOpened: cancel.forceActiveFocus()
    onAccepted: confirmed()
    background: Rectangle { color: "#191919"; border.color: "#484848"; radius: 8 }
    contentItem: ColumnLayout {
        Accessible.role: Accessible.Dialog
        Accessible.name: heading.text
        spacing: 12
        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(112, identityColumn.implicitHeight)
            clip: true
            contentWidth: availableWidth
            ColumnLayout {
                id: identityColumn
                width: parent.width
                spacing: 8
                Label {
                    id: heading
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: removal.second
                        ? (removal.drafts.length === 1 ? "Discard the unsent draft for “" : "Discard unsent drafts for “") + removal.projectName + "”?"
                        : "Remove “" + removal.projectName + "” from list?"
                    font.pixelSize: 19; font.weight: Font.DemiBold
                    color: "#fefefe"
                }
                Label {
                    Layout.fillWidth: true
                    visible: removal.fullPath !== ""
                    text: removal.fullPath; wrapMode: Text.WrapAnywhere
                    color: "#b7b7b7"; font.pixelSize: 12
                }
            }
        }
        Label {
            Layout.fillWidth: true; wrapMode: Text.Wrap
            text: removal.second ? (removal.drafts.length === 1 ? "This draft will be discarded only if removal succeeds."
                : "These drafts will be discarded only if removal succeeds.")
                : "Project files will remain on disk. Local unread change history for this project will be cleared."
            color: "#b7b7b7"; font.pixelSize: 13
        }
        ScrollView {
            visible: removal.second
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? Math.min(160, draftsColumn.implicitHeight) : 0
            clip: true
            ColumnLayout {
                id: draftsColumn
                width: parent.width; spacing: 5
                Repeater {
                    model: removal.drafts
                    RowLayout {
                        required property var modelData
                        Label { text: modelData.id; Layout.preferredWidth: 64; color: "#b7b7b7"; font.pixelSize: 12 }
                        Label { text: modelData.type; color: "#fefefe"; font.pixelSize: 13; Layout.fillWidth: true }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Item { Layout.fillWidth: true }
            Button {
                id: cancel
                objectName: "cancelProjectRemoval"
                text: "Cancel"
                Layout.preferredWidth: 90; Layout.preferredHeight: 34
                onClicked: removal.reject()
                Keys.onReturnPressed: event => { event.accepted = true; removal.reject() }
                Keys.onEnterPressed: event => { event.accepted = true; removal.reject() }
                background: Rectangle { color: "#282828"; radius: 5; border.color: cancel.activeFocus ? "#7dd9d0" : "#484848"; border.width: cancel.activeFocus ? 2 : 1 }
            }
            Button {
                id: acceptButton
                objectName: "confirmProjectRemoval"
                text: removal.second ? "Remove and discard draft" + (removal.drafts.length > 1 ? "s" : "") : "Remove"
                Layout.preferredWidth: removal.second ? 200 : 90; Layout.preferredHeight: 34
                onClicked: removal.accept()
                Keys.onReturnPressed: removal.accept()
                Keys.onEnterPressed: removal.accept()
                background: Rectangle { color: "#40302f"; radius: 5; border.color: acceptButton.activeFocus ? "#7dd9d0" : "#ff8888" }
                contentItem: Label { text: acceptButton.text; color: "#ff8888"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }
        }
    }
}
