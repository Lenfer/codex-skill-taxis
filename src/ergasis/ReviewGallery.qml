import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    id: gallery
    required property var round
    required property var controller
    required property string family
    required property Flickable scroll
    property bool history: false
    property bool stale: false
    property var inlineFrame: null
    readonly property int count: inlineFrame ? 1 : (round?.screenshots.length ?? 0)
    readonly property string roundKey: round ? round.number + "/" + round.version : ""
    property int position: 0
    readonly property var frame: inlineFrame ?? round?.screenshots[position]
    property var capture: ({})
    readonly property bool valid: !!capture.source && preview.status !== Image.Error
    property real savedY: 0
    property var trigger

    objectName: (inlineFrame ? "illustration-" : "gallery-") + (round?.number ?? "")
    visible: count > 0
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    spacing: 0

    readonly property bool fileImage: !!inlineFrame && inlineFrame.shot === undefined
    // Reserve space while an off-screen PNG is unloaded so scrolling stays stable.
    property bool nearby: false
    property real aspect: 0.75
    function updateViewport() {
        if (!inlineFrame || !scroll || !visible) return
        const top = mapToItem(scroll, 0, 0).y
        nearby = top < scroll.height + 160 && top + height > -160
    }
    Connections {
        target: gallery.inlineFrame ? gallery.scroll : null
        function onContentYChanged() { gallery.updateViewport() }
        function onContentHeightChanged() { Qt.callLater(gallery.updateViewport) }
        function onHeightChanged() { Qt.callLater(gallery.updateViewport) }
    }
    onNearbyChanged: verify()
    function verify() {
        capture = !visible || !frame || (inlineFrame && !nearby && !viewer.visible) ? {} : frame.shot !== undefined
            ? controller.screenshot(round.number, frame.shot)
            : controller.illustration(round.number, frame.path)
    }
    function move(step) {
        if (count > 1)
            position = (position + step + count) % count
    }
    function enlarge(button) {
        verify()
        if (!valid || stale) return
        savedY = scroll.contentY
        trigger = button
        viewer.open()
    }
    onRoundKeyChanged: {
        viewer.close()
        position = 0
    }
    onStaleChanged: if (stale) viewer.close()
    onVisibleChanged: {
        if (!visible) viewer.close()
        else Qt.callLater(updateViewport)
        verify()
    }
    onFrameChanged: verify()
    Component.onCompleted: { verify(); Qt.callLater(updateViewport) }

    component LabelText: Text {
        font.family: gallery.family
        font.pixelSize: 14
        font.weight: Font.Medium
        textFormat: Text.PlainText
        color: "#f2f2f2"
        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
    }
    component ControlButton: Button {
        id: control
        property bool accent: false
        property string arrow: ""
        implicitHeight: 32
        implicitWidth: arrow ? 32 : 82
        padding: 0
        focusPolicy: Qt.StrongFocus
        opacity: enabled ? 1 : 0.5
        background: Rectangle {
            radius: 5
            color: control.down ? "#484848" : control.hovered ? "#393939"
                : control.accent ? "#302b42" : "#292929"
            border.width: control.visualFocus ? 2 : 0
            border.color: "#c8c0ff"
        }
        contentItem: Item {
            LabelText {
                anchors.centerIn: parent
                text: control.text
                font.pixelSize: 13
                font.weight: Font.DemiBold
                color: control.accent ? "#c8c0ff" : "#f2f2f2"
            }
            Image {
                anchors.centerIn: parent
                source: control.arrow ? "qrc:/ergasis/review-" + control.arrow + ".svg" : ""
            }
        }
        Keys.onReturnPressed: clicked()
        Keys.onLeftPressed: gallery.move(-1)
        Keys.onRightPressed: gallery.move(1)
    }
    component Navigation: RowLayout {
        visible: gallery.count > 1
        spacing: 8
        ControlButton {
            objectName: "previousScreenshot"
            arrow: "left"
            Accessible.name: "Previous screenshot"
            onClicked: gallery.move(-1)
        }
        LabelText {
            objectName: "screenshotCounter"
            text: (gallery.position + 1) + " / " + gallery.count
            font.pixelSize: 13
            color: "#b7b7b7"
            Layout.fillWidth: true
            Layout.minimumWidth: implicitWidth
            horizontalAlignment: Text.AlignHCenter
        }
        ControlButton {
            objectName: "nextScreenshot"
            arrow: "right"
            Accessible.name: "Next screenshot"
            onClicked: gallery.move(1)
        }
    }
    RowLayout {
        visible: !gallery.inlineFrame
        Layout.fillWidth: true
        LabelText {
            text: "App screenshots"
            font.pixelSize: 13
            color: "#b7b7b7"
            Layout.fillWidth: true
        }
        ControlButton {
            objectName: "enlargeScreenshot"
            text: "Enlarge"
            enabled: gallery.valid && !gallery.stale
            accent: true
            onClicked: gallery.enlarge(this)
        }
    }
    Button {
        id: picture
        objectName: "screenshotPreview"
        visible: gallery.valid || (gallery.inlineFrame && !gallery.nearby)
        enabled: gallery.valid && !gallery.stale
        Layout.topMargin: 10
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredHeight: gallery.fileImage ? 96 : Math.min(400, width * gallery.aspect)
        padding: 0
        focusPolicy: Qt.StrongFocus
        Accessible.name: "Enlarge " + (gallery.frame?.caption ?? "")
        topPadding: gallery.fileImage ? Math.max(8, (96 - preview.sourceSize.height) / 2) : 0
        bottomPadding: topPadding
        background: Rectangle { color: gallery.inlineFrame ? "#101010" : "transparent"; radius: 6 }
        contentItem: Image {
            id: preview
            onSourceSizeChanged: {
                if (sourceSize.width && sourceSize.height)
                    gallery.aspect = sourceSize.height / sourceSize.width
            }
            verticalAlignment: Image.AlignVCenter
            source: gallery.capture.source ?? ""
            fillMode: Image.PreserveAspectFit
            cache: false
            Rectangle {
                anchors.fill: parent
                color: "transparent"
                border.color: "#c8c0ff"
                border.width: picture.visualFocus ? 2 : 0
            }
        }
        onClicked: gallery.enlarge(this)
        Keys.onReturnPressed: clicked()
        Keys.onLeftPressed: gallery.move(-1)
        Keys.onRightPressed: gallery.move(1)
    }
    Rectangle {
        objectName: "screenshotError"
        visible: !gallery.valid && (!gallery.inlineFrame || gallery.nearby)
        Layout.fillWidth: true
        Layout.topMargin: 10
        implicitHeight: errorText.implicitHeight + 24
        radius: 6
        color: "#342325"
        LabelText {
            id: errorText
            anchors.centerIn: parent
            width: parent.width - 28
            text: (gallery.capture.error ?? "Screenshot unavailable")
                + (gallery.history ? "" : "\nRequest a new round to verify this screenshot.")
            color: "#ffc2c7"
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: gallery.inlineFrame ? 5 : 12
        LabelText {
            objectName: "screenshotCaption"
            text: gallery.frame?.caption ?? ""
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            font.pixelSize: gallery.inlineFrame ? 13 : 14
        }
        ControlButton {
            objectName: "enlargeIllustration"
            visible: !!gallery.inlineFrame
            text: "Enlarge"
            enabled: gallery.valid && !gallery.stale
            accent: true
            onClicked: gallery.enlarge(this)
        }
    }
    Navigation {
        Layout.topMargin: 15
        Layout.fillWidth: true
    }

    Popup {
        id: viewer
        parent: Overlay.overlay
        width: parent?.width ?? 0
        height: parent?.height ?? 0
        modal: true
        focus: true
        padding: 0
        closePolicy: Popup.CloseOnEscape
        background: Rectangle { color: "#101010" }
        onOpened: closeButton.forceActiveFocus()
        onClosed: {
            if (gallery.trigger && gallery.trigger.visible) {
                gallery.trigger.forceActiveFocus()
                gallery.scroll.contentY = Math.max(0, Math.min(gallery.savedY, gallery.scroll.contentHeight - gallery.scroll.height))
            }
        }
        contentItem: ColumnLayout {
            objectName: "screenshotViewer"
            Keys.onEscapePressed: viewer.close()
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 24
                Layout.rightMargin: 24
                Layout.preferredHeight: 56
                LabelText {
                    text: "Round " + (gallery.round?.number ?? "") + (gallery.inlineFrame ? "    /    Illustration" : "    /    App screenshots")
                    Layout.fillWidth: true
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }
                ControlButton {
                    id: closeButton
                    text: "Close  ×"
                    objectName: "closeScreenshot"
                    onClicked: viewer.close()
                }
            }
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 0
                Image {
                    anchors.fill: parent
                    source: viewer.visible ? gallery.capture.source ?? "" : ""
                    fillMode: Image.PreserveAspectFit
                    cache: false
                }
                LabelText {
                    anchors.centerIn: parent
                    visible: !gallery.valid
                    text: gallery.capture.error ?? "Screenshot unavailable"
                    color: "#ffc2c7"
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 24
                Layout.rightMargin: 24
                Layout.minimumHeight: 64
                spacing: 18
                Flickable {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.preferredWidth: 400
                    contentWidth: width
                    Layout.preferredHeight: Math.min(fullCaption.implicitHeight, viewer.height / 4)
                    contentHeight: fullCaption.implicitHeight
                    clip: true
                    ScrollBar.vertical: ScrollBar {}
                    LabelText {
                        id: fullCaption
                        objectName: "fullScreenshotCaption"
                        width: parent.width
                        text: gallery.frame?.caption ?? ""
                        font.pixelSize: 15
                    }
                    onContentHeightChanged: contentY = 0
                }
                Navigation { Layout.preferredWidth: 142; Layout.maximumWidth: 142; Layout.fillWidth: false }
            }
        }
    }
}
