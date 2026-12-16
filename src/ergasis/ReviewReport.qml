import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    id: report
    required property var round
    required property var controller
    required property string family
    required property string monoFamily
    required property Flickable scroll
    property bool history: false
    property bool stale: false
    readonly property bool illustrated: !!round?.blocks.some(block => block.kind === "image")
    readonly property string roundKey: round ? round.number + "/" + round.version : ""
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    spacing: 4

    Repeater {
        model: report.round?.blocks ?? []
        delegate: Loader {
            id: block
            required property var modelData
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.topMargin: modelData.kind === "heading" ? 10 : 0
            sourceComponent: modelData.kind === "image" ? illustration : paragraph

            Component {
                id: paragraph
                Text {
                    readonly property string kind: block.modelData.kind
                    objectName: "report-" + kind
                    text: block.modelData.text
                    textFormat: kind === "styled" ? Text.StyledText : Text.PlainText
                    font.family: kind === "code" ? report.monoFamily : report.family
                    font.pixelSize: kind === "title" ? 18 : kind === "heading" ? 15 : 13
                    font.weight: kind === "title" || kind === "heading" ? Font.DemiBold : Font.Normal
                    color: kind === "error" ? "#ffc2c7" : "#f2f2f2"
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    lineHeightMode: Text.FixedHeight
                    lineHeight: font.pixelSize + 6
                }
            }
            Component {
                id: illustration
                ReviewGallery {
                    round: report.round
                    inlineFrame: block.modelData
                    controller: report.controller
                    family: report.family
                    scroll: report.scroll
                    history: report.history
                    stale: report.stale
                }
            }
        }
    }
    ReviewGallery {
        round: report.round
        controller: report.controller
        family: report.family
        scroll: report.scroll
        history: report.history
        stale: report.stale
    }
    Button {
        id: historyFiles
        visible: report.history && !!report.round?.checksums
        checkable: true
        text: "Files (" + (report.round?.files.length ?? 0) + ")"
        flat: true
        palette.buttonText: "#ffffff"
        onClicked: forceActiveFocus()
    }
    Text {
        visible: historyFiles.visible && historyFiles.checked
        text: visible ? report.round.checksums : ""
        textFormat: Text.PlainText
        color: "#b7b7b7"
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        wrapMode: Text.WrapAnywhere
        font.pixelSize: 12
    }
}
