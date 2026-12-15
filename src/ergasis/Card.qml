import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Dialogs

Item {
    id: shell
    required property var controller
    required property string bodyFontFamily
    required property string monoFontFamily
    signal pinRequested()
    signal closeRequested()
    signal taskRequested(string id)
    signal changesRequested(var eventIds)
    signal taskRemoved()
    property var waitingChanges: []
    property var disclosedChanges: []
    property bool changesExpanded: false
    property int changeBlock: 0
    property bool embedded: false
    readonly property bool embeddedReview: embedded && section === 4 && pending
    property int section: 0
    property bool full: false
    property bool pinned: false
    property bool ready: false
    property string due: ""
    property string commentReference: ""
    property bool editingComment: false
    property var item: controller.card
    readonly property bool cardDirty: ready && (titleField.text !== item.caption || due !== item.due
        || description.input.textDocument.modified)
    readonly property bool dirty: cardDirty || (ready && (composer.input.length > 0 || note.text.trim() !== ""))
    onDirtyChanged: controller.editing = dirty
    onVisibleChanged: controller.displayed = visible
    Component.onCompleted: {
        controller.displayed = visible
        if (pending)
            section = 4
    }

    function loadCard() {
        ready = false
        titleField.text = item.caption
        due = item.due
        controller.load(description.input.textDocument)
        ready = true
    }

    Connections {
        target: shell.controller
        function onReloadRequested() { shell.loadCard() }
        function onRemoved() { shell.taskRemoved() }
    }
    property color panel: "#191919"
    property color surface: "#1e1e1e"
    property color edge: "#2b2b2b"
    property color mainText: "#fefefe"
    property color muted: "#b7b7b7"
    property color mint: "#7dd9d0"
    readonly property var currentRound: item.rounds.length ? item.rounds[0] : null
    readonly property bool pending: !item.missing && item.savedStatus === "in_review" && !!currentRound && currentRound.state === "pending"
    property string noteRound: ""
    readonly property bool reviewStale: item.staleReview || (noteRound !== "" && !!currentRound && noteRound !== currentRound.number)
    property var activeEditor
    function showReview() {
        section = 4
        shell.controller.verifyVersion()
    }
    function typeLabelFor(type) {
        return type ? type[0].toUpperCase() + type.slice(1) : ""
    }

    component Caption: Text {
        color: shell.mainText
        font.pixelSize: 13
        font.family: shell.bodyFontFamily
        font.weight: Font.Normal
        wrapMode: Text.Wrap
    }

    component Action: Button {
        id: control
        property bool primary: false
        property bool quiet: false
        property int labelSize: 13
        property int labelWeight: primary ? Font.DemiBold : Font.Medium
        implicitHeight: quiet ? 30 : 34
        implicitWidth: Math.max(quiet ? 28 : 52, textLabel.implicitWidth + (quiet ? 16 : 25))
        hoverEnabled: true
        contentItem: Caption {
            id: textLabel
            text: control.text
            font.pixelSize: control.labelSize
            font.weight: control.labelWeight
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: control.enabled ? (control.primary ? "#101010" : shell.mainText) : shell.muted
            wrapMode: Text.NoWrap
            elide: Text.ElideMiddle
        }
        background: Rectangle {
            radius: 6
            color: !control.enabled ? "#282828" : control.primary
                  ? (control.hovered ? "#ff7777" : "#ff6363")
                  : control.hovered ? "#282828" : control.quiet ? "transparent" : shell.surface
            border.color: control.activeFocus ? shell.mint : control.quiet && !control.hovered ? "transparent" : shell.edge
        }
    }

    component Line: Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: shell.edge
    }

    component CardMenuItem: MenuItem {
        id: menuEntry
        implicitHeight: 34
        leftPadding: 12
        rightPadding: 12
        contentItem: Caption {
            text: menuEntry.text
            verticalAlignment: Text.AlignVCenter
            color: menuEntry.enabled ? shell.mainText : "#777777"
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: 5
            color: menuEntry.highlighted ? "#353142" : "transparent"
        }
    }

    component Chip: Rectangle {
        property string text
        property int labelSize: 12
        property color ink: "#d9c9f4"
        property color fill: "#352e4a"
        implicitWidth: chipLabel.implicitWidth + 16
        implicitHeight: 22
        radius: 5
        color: fill
        Caption {
            id: chipLabel
            anchors.centerIn: parent
            text: parent.text
            color: parent.ink
            font.pixelSize: parent.labelSize
            font.weight: Font.Medium
        }
    }

    component ChangeFeed: Rectangle {
        id: feed
        Layout.fillWidth: true
        implicitHeight: shell.changesExpanded && paged ? 356 : changeBody.implicitHeight + 16
        radius: 8
        color: shell.surface
        visible: showing && (shell.waitingChanges.length > 0 || shell.disclosedChanges.length > 0)
        property bool showing: true
        readonly property var blocks: {
            const result = []
            for (let i = 0; i < shell.disclosedChanges.length; ++i) {
                const event = shell.disclosedChanges[i]
                if (event.hunks && event.hunks.length) {
                    for (const hunk of event.hunks)
                        result.push(hunk)
                    i += event.coveredEvents - 1
                } else {
                    const rows = []
                    const append = (value, kind) => {
                        if (value)
                            for (const line of value.split("\n"))
                                rows.push({kind: kind, content: line})
                    }
                    append(event.before, "removed")
                    append(event.detail, "added")
                    result.push({label: event.label, rows: rows})
                }
            }
            return result
        }
        readonly property int columnsPerLine: Math.max(20, Math.floor((width - 136) / 7))
        readonly property bool paged: blocks.length > 3
            || blocks.reduce((sum, block) => sum + changedLineCount(block), 0) > 13
        readonly property string path: blocks.length && blocks[0].path
            && blocks.every(block => block.path === blocks[0].path) ? blocks[0].path : ""
        function changedLineCount(block) {
            if (block.section === "comments")
                return 1
            return block.rows.filter(row => row.kind !== "context")
                .reduce((sum, row) => sum + Math.max(1, Math.ceil(row.content.length / columnsPerLine)), 0)
        }
        function disclose() {
            if (shell.waitingChanges.length > 0) {
                const disclosed = shell.waitingChanges.slice()
                shell.disclosedChanges = disclosed
                shell.changeBlock = 0
                shell.changesRequested(disclosed.map(event => event.id))
            }
            shell.changesExpanded = true
        }

        ColumnLayout {
            id: changeBody
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            anchors.topMargin: 8
            spacing: 6
            RowLayout {
                id: feedHeader
                Layout.fillWidth: true
                Rectangle {
                    parent: feed
                    visible: shell.changesExpanded
                    y: 43
                    width: feed.width
                    height: 1
                    color: shell.edge
                }
                Caption {
                    text: shell.changesExpanded || !shell.waitingChanges.length
                        ? "Seen changes · " + shell.disclosedChanges.length
                        : "New changes · " + shell.waitingChanges.length
                    font.weight: Font.DemiBold
                    Layout.fillWidth: true
                }
                Action {
                    objectName: shell.section === 4 ? "showReviewChanges" : "showChanges"
                    text: shell.changesExpanded ? "Hide" : "Show"
                    labelSize: 12
                    labelWeight: Font.DemiBold
                    quiet: true
                    onClicked: {
                        if (shell.changesExpanded)
                            shell.changesExpanded = false
                        else
                            feed.disclose()
                    }
                }
            }
            Rectangle {
                id: newChangesNotice
                Layout.fillWidth: true
                implicitHeight: 34
                Layout.topMargin: 6
                radius: 5
                color: "#352b1e"
                visible: shell.changesExpanded && shell.waitingChanges.length > 0
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 9
                    anchors.rightMargin: 3
                    Caption {
                        text: "New changes · " + shell.waitingChanges.length
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: "#e8bb74"
                        Layout.fillWidth: true
                    }
                    Action {
                        objectName: feed.visible ? "showNewDiff" : ""
                        text: "Show new"
                        quiet: true
                        labelSize: 12
                        labelWeight: Font.DemiBold
                        onClicked: feed.disclose()
                    }
                }
            }
            RowLayout {
                id: diffNavigation
                Layout.fillWidth: true
                visible: shell.changesExpanded && feed.paged
                Layout.topMargin: newChangesNotice.visible ? 12 : 4
                spacing: 4
                Caption { text: "Diff block"; font.pixelSize: 12; font.weight: Font.DemiBold }
                TextField {
                    objectName: feed.visible ? "changeBlockNumber" : ""
                    Layout.preferredWidth: Math.max(52, implicitWidth > 82 ? 82 : implicitWidth)
                    implicitHeight: 28
                    text: String(shell.changeBlock + 1)
                    font.family: shell.monoFontFamily
                    font.pixelSize: 12
                    horizontalAlignment: TextInput.AlignHCenter
                    Accessible.name: "Go to diff block"
                    validator: IntValidator { bottom: 1; top: Math.max(1, feed.blocks.length) }
                    color: shell.mainText
                    background: Rectangle {
                        radius: 4; color: "#282828"
                        border.color: parent.activeFocus ? shell.mint : "transparent"
                    }
                    onAccepted: shell.changeBlock = Number(text) - 1
                    onEditingFinished: text = Qt.binding(() => String(shell.changeBlock + 1))
                }
                Caption { text: "/ " + feed.blocks.length; font.family: shell.monoFontFamily; font.pixelSize: 12; color: shell.muted }
                Item { Layout.fillWidth: true }
                Repeater {
                    model: [
                        {text:"«", name:"First diff block", id:"firstDiffBlock", index:0},
                        {text:"‹", name:"Previous diff block", id:"previousDiffBlock", index:shell.changeBlock - 1},
                        {text:"›", name:"Next diff block", id:"nextDiffBlock", index:shell.changeBlock + 1},
                        {text:"»", name:"Last diff block", id:"lastDiffBlock", index:feed.blocks.length - 1}
                    ]
                    Action {
                        required property var modelData
                        objectName: feed.visible ? modelData.id : ""
                        text: modelData.text
                        Accessible.name: modelData.name
                        ToolTip.text: modelData.name
                        ToolTip.visible: hovered
                        quiet: true
                        implicitWidth: 28
                        enabled: modelData.index >= 0 && modelData.index < feed.blocks.length
                            && modelData.index !== shell.changeBlock
                        onClicked: shell.changeBlock = modelData.index
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: shell.changesExpanded && !feed.paged && feed.path !== ""
                Layout.leftMargin: 4
                Layout.rightMargin: 8
                Caption {
                    text: feed.path
                    textFormat: Text.PlainText
                    font.family: shell.monoFontFamily
                    font.pixelSize: 11
                    color: shell.muted
                    Layout.fillWidth: true
                    elide: Text.ElideMiddle
                    wrapMode: Text.NoWrap
                }
                Caption {
                    text: "−" + feed.blocks.reduce((total, block) => total + block.removed, 0)
                    color: "#ffc2c7"
                }
                Caption {
                    text: "+" + feed.blocks.reduce((total, block) => total + block.added, 0)
                    color: "#b0edc3"
                }
            }
            Flickable {
                id: diffScroll
                Layout.fillWidth: true
                Layout.preferredHeight: feed.paged
                    ? 356 - 16 - feedHeader.implicitHeight - diffNavigation.implicitHeight
                        - diffNavigation.Layout.topMargin - diffFooter.implicitHeight - 18
                        - (newChangesNotice.visible ? newChangesNotice.implicitHeight + 12 : 0)
                    : diffBlocks.implicitHeight
                visible: shell.changesExpanded && feed.blocks.length > 0
                contentHeight: diffBlocks.implicitHeight
                clip: true
                flickableDirection: Flickable.VerticalFlick
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { id: diffBar }
                Connections {
                    target: shell
                    function onChangeBlockChanged() { diffScroll.contentY = 0 }
                    function onDisclosedChangesChanged() { diffScroll.contentY = 0 }
                }
                ColumnLayout {
                    id: diffBlocks
                    width: diffScroll.width - (diffBar.visible && diffScroll.contentHeight > diffScroll.height ? 8 : 0)
                    spacing: 6
                    Repeater {
                        model: !feed.visible || !shell.changesExpanded ? []
                            : feed.paged ? feed.blocks.slice(shell.changeBlock, shell.changeBlock + 1) : feed.blocks
                        delegate: DiffBlock {
                            required property var modelData
                            required property int index
                            block: modelData
                            showPath: feed.paged || !feed.path
                            showColumns: feed.paged || index === 0
                            showContext: feed.paged
                            compactContext: !feed.paged && index > 0
                            collapsed: !feed.paged && modelData.section === "comments"
                        }
                    }
                }
            }
            Caption {
                id: diffFooter
                Layout.fillWidth: true
                visible: shell.changesExpanded && feed.paged
                opacity: shell.changeBlock === feed.blocks.length - 1 ? 1 : 0
                text: "Last change in this view"
                color: shell.muted
                font.pixelSize: 11
            }
        }
    }

    component DiffBlock: Rectangle {
        id: patchBlock
        required property var block
        property bool showPath: true
        property bool showColumns: true
        property bool showContext: false
        property bool compactContext: false
        property bool collapsed: false
        readonly property bool numbered: !!block.path
        readonly property int contextCount: block.rows.filter(row => row.kind === "context").length
        readonly property font codeFont: Qt.font({family: shell.monoFontFamily, pixelSize: 11})
        readonly property string title: block.label || ({
            caption: "Title", description: "Description", tags: "Tags", due_date: "Due date",
            status: "Status", attachments: "Attachments", comments: "Comments", reviews: "Review",
            links: "Task links", meta: "History"
        })[block.section] || block.section || "YAML"
        color: "#171717"
        radius: 5
        clip: true
        Layout.fillWidth: true
        implicitHeight: patchBody.implicitHeight
        ColumnLayout {
            id: patchBody
            width: parent.width
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 7
                Caption {
                    text: patchBlock.title
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    wrapMode: Text.NoWrap
                    font.weight: Font.DemiBold
                    font.pixelSize: 12
                    Layout.fillWidth: true
                }
                Caption {
                    text: patchBlock.block.path || ""
                    visible: patchBlock.numbered && patchBlock.showPath
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    wrapMode: Text.NoWrap
                    font: patchBlock.codeFont
                    color: shell.muted
                    Layout.fillWidth: true
                }
                Caption {
                    visible: (patchBlock.showPath || patchBlock.collapsed) && patchBlock.numbered && patchBlock.block.removed > 0
                    text: "−" + (patchBlock.block.removed || 0)
                    color: "#ffc2c7"
                    font: patchBlock.codeFont
                }
                Caption {
                    visible: (patchBlock.showPath || patchBlock.collapsed) && patchBlock.numbered && patchBlock.block.added > 0
                    text: "+" + (patchBlock.block.added || 0)
                    color: "#b0edc3"
                    font: patchBlock.codeFont
                }
                Action {
                    visible: patchBlock.collapsed || (patchBlock.compactContext && patchBlock.contextCount > 0)
                    text: patchBlock.collapsed ? "Show" : patchBlock.showContext ? "Hide context" : "Context"
                    quiet: true
                    onClicked: {
                        if (patchBlock.collapsed)
                            patchBlock.collapsed = false
                        else
                            patchBlock.showContext = !patchBlock.showContext
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 20
                spacing: 0
                visible: patchBlock.numbered && patchBlock.showColumns && !patchBlock.collapsed
                Repeater {
                    model: ["Old", "New"]
                    Caption {
                        required property string modelData
                        text: modelData
                        font.pixelSize: 10
                        color: shell.muted
                        horizontalAlignment: Text.AlignHCenter
                        Layout.preferredWidth: 44
                    }
                }
                Caption { text: "YAML"; color: shell.muted; font.pixelSize: 10; Layout.leftMargin: 18 }
                Item { Layout.fillWidth: true }
            }
            Repeater {
                model: patchBlock.collapsed ? [] : patchBlock.showContext ? patchBlock.block.rows
                    : patchBlock.block.rows.filter(row => row.kind !== "context")
                delegate: Rectangle {
                    id: diffRow
                    required property var modelData
                    readonly property bool removed: modelData.kind === "removed"
                    readonly property bool added: modelData.kind === "added"
                    readonly property color ink: removed ? "#ffc2c7" : added ? "#b0edc3" : shell.muted
                    color: removed ? "#362327" : added ? "#202f25" : "#171717"
                    Layout.fillWidth: true
                    implicitHeight: Math.max(20, payload.implicitHeight + 4)
                    RowLayout {
                        anchors.fill: parent
                        spacing: 0
                        Rectangle {
                            Layout.preferredWidth: 88
                            Layout.fillHeight: true
                            visible: patchBlock.numbered
                            color: diffRow.removed ? "#4b2c32" : diffRow.added ? "#263b2e" : "#1d1d1d"
                            Row {
                                Repeater {
                                    model: [diffRow.modelData.oldLine, diffRow.modelData.newLine]
                                    Caption {
                                        required property var modelData
                                        text: modelData ? String(modelData) : ""
                                        width: 44
                                        topPadding: 2
                                        horizontalAlignment: Text.AlignHCenter
                                        color: diffRow.ink
                                        font: patchBlock.codeFont
                                    }
                                }
                            }
                        }
                        Caption {
                            text: diffRow.removed ? "−" : diffRow.added ? "+" : ""
                            color: diffRow.ink
                            font: patchBlock.codeFont
                            horizontalAlignment: Text.AlignHCenter
                            Layout.preferredWidth: 20
                            Layout.alignment: Qt.AlignTop
                            Layout.topMargin: 2
                        }
                        Caption {
                            id: payload
                            text: diffRow.modelData.content
                            textFormat: Text.PlainText
                            font: patchBlock.codeFont
                            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                            color: diffRow.ink
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.topMargin: 2
                            Layout.bottomMargin: 2
                            Layout.rightMargin: 6
                            Layout.alignment: Qt.AlignTop
                        }
                    }
                }
            }
            Action {
                visible: !patchBlock.collapsed && !patchBlock.compactContext && patchBlock.contextCount > 0
                objectName: "toggleDiffContext"
                Layout.fillWidth: true
                quiet: true
                text: patchBlock.showContext ? "Hide context" : "Show context · " + patchBlock.contextCount
                onClicked: patchBlock.showContext = !patchBlock.showContext
                background: Rectangle { color: "#262331"; radius: 4 }
            }
        }
    }

    component Editor: Rectangle {
        id: editorFrame
        property alias input: edit
        property string placeholder: ""
        property bool toolbar: true
        property bool readOnly: false
        property bool checklists: false
        property bool documentStyle: false
        property string submitText: ""
        property int editorMinimum: 38
        signal submit()
        signal ready()
        Layout.fillWidth: true
        implicitHeight: body.implicitHeight + (documentStyle ? 22 : 14)
        radius: 7
        color: documentStyle && !edit.activeFocus ? shell.panel : "#171717"
        border.color: edit.activeFocus ? "#54786e" : documentStyle ? "#353535" : shell.edge
        ColumnLayout {
            id: body
            anchors.fill: parent
            anchors.margins: editorFrame.documentStyle ? 11 : 7
            spacing: 5
            RowLayout {
                visible: editorFrame.toolbar && !editorFrame.readOnly
                Repeater {
                    model: {
                        const formats = [["B","bold"],["I","italic"],["U","underline"],["S","strike"],["List","list"],["Table","table"]]
                        if (editorFrame.checklists)
                            formats.push(["☑", "checklist"])
                        return formats
                    }
                    Action {
                        required property var modelData
                        quiet: true
                        text: modelData[0]
                        focusPolicy: Qt.NoFocus
                        onClicked: {
                            shell.controller.format(edit.textDocument, edit.selectionStart, edit.selectionEnd, modelData[1])
                            edit.forceActiveFocus()
                        }
                    }
                }
                Item { Layout.fillWidth: true }
                Action {
                    id: imageButton
                    quiet: true
                    text: "Image"
                    focusPolicy: Qt.NoFocus
                    onClicked: imageTools.open()
                    Menu {
                        id: imageTools
                        MenuItem {
                            text: "Insert file…"
                            onTriggered: {
                                shell.activeEditor = edit
                                picker.open()
                            }
                        }
                        MenuItem { text: "Width 120 px"; onTriggered: shell.controller.transformImage(edit.textDocument, edit.cursorPosition, 120, 0) }
                        MenuItem { text: "Width 240 px"; onTriggered: shell.controller.transformImage(edit.textDocument, edit.cursorPosition, 240, 0) }
                        MenuItem { text: "Move left"; onTriggered: shell.controller.transformImage(edit.textDocument, edit.cursorPosition, 0, -1) }
                        MenuItem { text: "Move right"; onTriggered: shell.controller.transformImage(edit.textDocument, edit.cursorPosition, 0, 1) }
                    }
                }
            }
            Flickable {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(editorFrame.editorMinimum,
                    editorFrame.documentStyle && !edit.activeFocus ? edit.contentHeight + 10 : Math.min(edit.contentHeight + 10, 230))
                contentHeight: edit.contentHeight + 10
                clip: true
                ScrollBar.vertical: ScrollBar {}
                TextEdit {
                    id: edit
                    Component.onCompleted: editorFrame.ready()
                    width: parent.width
                    height: Math.max(editorFrame.editorMinimum, contentHeight + 10)
                    leftPadding: 5; rightPadding: 5; topPadding: 3
                    color: shell.mainText
                    font.pixelSize: 14
                    font.family: shell.bodyFontFamily
                    textFormat: TextEdit.RichText
                    wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
                    selectByMouse: true
                    readOnly: editorFrame.readOnly
                    selectionColor: "#405b57"
                    Keys.priority: Keys.BeforeItem
                    Keys.onPressed: event => {
                        if (!readOnly && event.matches(StandardKey.Paste)) {
                            event.accepted = true
                            shell.controller.paste(textDocument, cursorPosition)
                        }
                    }
                    Caption {
                        x: 5; y: 4
                        text: editorFrame.placeholder
                        color: shell.muted
                        visible: edit.length === 0 && !edit.activeFocus
                    }
                    DropArea {
                        anchors.fill: parent
                        onDropped: drop => {
                            if (edit.readOnly || !drop.hasUrls)
                                return
                            if (shell.controller.addImage(edit.textDocument, edit.cursorPosition, drop.urls[0]))
                                drop.acceptProposedAction()
                        }
                    }
                }
            }
            Action {
                Layout.alignment: Qt.AlignRight
                visible: editorFrame.submitText !== ""
                text: editorFrame.submitText
                primary: true
                onClicked: editorFrame.submit()
            }
        }
    }

    FileDialog {
        id: picker
        title: "Insert image"
        acceptLabel: "Insert"
        rejectLabel: "Cancel"
        nameFilters: ["Images (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: if (shell.activeEditor)
            shell.controller.addImage(shell.activeEditor.textDocument, shell.activeEditor.cursorPosition, selectedFile)
    }

    Dialog {
        id: metadataDialog
        property string selectedType
        property var tags: []
        property string expectedRevision
        property string saveError
        readonly property var pendingTags: tagsInput.text.split(",").map(tag => tag.trim()).filter(tag => tag !== "")

        function combinedTags() {
            return Array.from(new Set(tags.concat(pendingTags)))
        }
        function addTags() {
            tags = combinedTags()
            tagsInput.clear()
            tagsInput.forceActiveFocus()
            Qt.callLater(() => {
                tagScroll.contentY = Math.max(0, tagsInput.y + tagsInput.height - tagScroll.height)
            })
        }

        anchors.centerIn: parent
        title: "Task properties"
        implicitWidth: 456
        width: Math.min(parent.width - 30, implicitWidth)
        padding: 24
        modal: true
        background: Rectangle { radius: 12; color: shell.panel; border.color: shell.edge }
        header: Caption {
            text: metadataDialog.title
            font.pixelSize: 20
            font.bold: true
            topPadding: 22
            leftPadding: 24
            bottomPadding: 2
        }
        onAboutToShow: {
            expectedRevision = shell.item.revision
            saveError = ""
            selectedType = shell.item.taskTypes.indexOf(shell.item.type) >= 0 ? shell.item.type : ""
            tags = Array.from(shell.item.tags)
            tagsInput.clear()
            tagScroll.contentY = 0
            levelInput.text = shell.item.level
        }
        contentItem: ColumnLayout {
            spacing: 9
            Caption { text: "Type"; font.weight: Font.DemiBold }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 40
                color: "#141414"
                border.color: "#3b3b3b"
                radius: 7
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2
                    Repeater {
                        model: shell.item.taskTypes
                        Button {
                            id: typeChoice
                            required property string modelData
                            readonly property bool selected: metadataDialog.selectedType === modelData
                            objectName: "metadataType-" + modelData
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredWidth: 1
                            Layout.minimumWidth: 0
                            text: shell.typeLabelFor(modelData)
                            Accessible.role: Accessible.RadioButton
                            Accessible.checked: selected
                            onClicked: metadataDialog.selectedType = modelData
                            contentItem: Caption {
                                text: typeChoice.text
                                color: typeChoice.selected ? shell.mint : shell.mainText
                                font.weight: Font.DemiBold
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            background: Rectangle {
                                radius: 5
                                color: typeChoice.selected ? "#213332" : typeChoice.hovered ? shell.surface : "transparent"
                                border.color: typeChoice.selected || typeChoice.activeFocus ? shell.mint : "transparent"
                            }
                        }
                    }
                }
            }
            Caption { text: "Tags"; font.weight: Font.DemiBold; Layout.topMargin: 6 }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: tagArea.implicitHeight + 14
                color: "#141414"
                border.color: tagsInput.activeFocus ? shell.mint : "#3b3b3b"
                radius: 7
                RowLayout {
                    id: tagArea
                    anchors.fill: parent
                    anchors.margins: 7
                    spacing: 7
                    Flickable {
                        id: tagScroll
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(tagFlow.implicitHeight, 102)
                        contentHeight: tagFlow.implicitHeight
                        clip: true
                        flickableDirection: Flickable.VerticalFlick
                        ScrollBar.vertical: ScrollBar {}
                        Flow {
                            id: tagFlow
                            width: tagScroll.width - 6
                            spacing: 5
                            Repeater {
                                model: metadataDialog.tags
                                Action {
                                    id: tagChip
                                    required property string modelData
                                    required property int index
                                    objectName: "removeMetadataTag-" + index
                                    width: Math.min(implicitWidth, tagFlow.width)
                                    height: 29
                                    text: modelData + "  ×"
                                    Accessible.name: "Remove tag " + modelData
                                    ToolTip.visible: hovered
                                    ToolTip.text: Accessible.name
                                    onClicked: metadataDialog.tags = metadataDialog.tags.filter((tag, i) => i !== index)
                                    background: Rectangle {
                                        radius: 5
                                        color: tagChip.index % 2 ? "#293e57" : "#3b3050"
                                        border.color: tagChip.activeFocus ? shell.mint : "transparent"
                                    }
                                }
                            }
                            TextField {
                                id: tagsInput
                                objectName: "metadataTags"
                                width: Math.min(tagFlow.width, 133)
                                height: 32
                                placeholderText: "Add a tag…"
                                placeholderTextColor: shell.muted
                                color: shell.mainText
                                Accessible.name: "Tag to add"
                                padding: 4
                                background: Item {}
                                onAccepted: metadataDialog.addTags()
                            }
                        }
                    }
                    Action {
                        objectName: "addMetadataTag"
                        text: "+"
                        Accessible.name: "Add tag"
                        implicitWidth: 32
                        implicitHeight: 32
                        enabled: metadataDialog.pendingTags.length > 0
                        onClicked: metadataDialog.addTags()
                    }
                }
            }
            RowLayout {
                Layout.topMargin: 6
                Caption { text: "Priority"; font.weight: Font.DemiBold }
                Caption { text: "Optional"; color: shell.muted; font.pixelSize: 12 }
            }
            TextField {
                id: levelInput
                Layout.fillWidth: true
                implicitHeight: 40
                color: shell.mainText
                Accessible.name: "Priority"
                background: Rectangle {
                    color: "#141414"
                    border.color: levelInput.activeFocus ? shell.mint : "#3b3b3b"
                    radius: 7
                }
            }
            Caption {
                Layout.fillWidth: true
                text: metadataDialog.saveError
                color: "#eab658"
                visible: text !== ""
            }
        }
        footer: ColumnLayout {
            spacing: 9
            Line {}
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 24
                Layout.rightMargin: 24
                Layout.bottomMargin: 12
                Item { Layout.fillWidth: true }
                Action { text: "Cancel"; quiet: true; onClicked: metadataDialog.reject() }
                Action {
                    objectName: "saveMetadata"
                    text: "Save"
                    primary: true
                    Layout.preferredWidth: 97
                    enabled: metadataDialog.selectedType !== ""
                    onClicked: {
                        if (shell.controller.editMetadata(metadataDialog.selectedType, metadataDialog.combinedTags(),
                                                           levelInput.text, metadataDialog.expectedRevision))
                            metadataDialog.close()
                        else
                            metadataDialog.saveError = shell.controller.message
                    }
                }
            }
        }
    }

    Dialog {
        id: blockerDialog
        anchors.centerIn: parent
        title: "Blocker"
        width: Math.min(parent.width - 30, 420)
        modal: true
        standardButtons: Dialog.Cancel
        onAboutToShow: blockerInput.text = shell.item.blockedReason
        contentItem: ColumnLayout {
            TextField {
                id: blockerInput
                Layout.fillWidth: true
                placeholderText: "What's blocking this task?"
            }
            Action {
                text: "Save"
                primary: true
                enabled: blockerInput.text.trim() !== ""
                onClicked: if (shell.controller.setBlockedReason(blockerInput.text)) blockerDialog.close()
            }
        }
    }

    FileDialog {
        id: attachmentPicker
        objectName: "attachmentPicker"
        title: "Add attachment"
        acceptLabel: "Add"
        rejectLabel: "Cancel"
        currentFolder: shell.item.root
        onAccepted: shell.controller.attachFile(selectedFile)
    }

    Dialog {
        id: deletionDialog
        objectName: "deletionDialog"
        property var plan: ({})
        x: 24
        y: 92
        width: shell.width - 48
        modal: true
        dim: false
        title: plan.token ? "Delete " + shell.item.id + "?" : shell.item.id + " cannot be deleted yet"
        header: Caption {
            text: deletionDialog.title
            font.bold: true
            font.pixelSize: 23
            padding: 12
        }
        background: Rectangle { color: shell.panel }
        contentItem: ColumnLayout {
            spacing: 12
            Caption {
                text: deletionDialog.plan.error || deletionDialog.plan.caption || ""
                textFormat: Text.PlainText
                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                color: deletionDialog.plan.error ? "#eab658" : shell.mainText
                Layout.fillWidth: true
            }
            Caption {
                visible: !!deletionDialog.plan.token
                text: "Git backup verified · " + (deletionDialog.plan.commit || "").slice(0, 12)
                color: shell.mint
                Layout.fillWidth: true
            }
            ScrollView {
                visible: !!deletionDialog.plan.token
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(filesList.implicitHeight + 10, 160)
                clip: true
                ColumnLayout {
                    id: filesList
                    width: deletionDialog.width - 30
                    Repeater {
                        model: deletionDialog.plan.files || []
                        Caption {
                            required property string modelData
                            text: modelData
                            textFormat: Text.PlainText
                            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                            Layout.fillWidth: true
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Action {
                    text: deletionDialog.plan.token ? "Cancel" : "Back to task"
                    onClicked: deletionDialog.close()
                }
                Item { Layout.fillWidth: true }
                Action {
                    visible: !!deletionDialog.plan.blockingTask
                    text: "Open " + (deletionDialog.plan.blockingTask || "")
                    onClicked: {
                        deletionDialog.close()
                        shell.taskRequested(deletionDialog.plan.blockingTask)
                    }
                }
                Action {
                    objectName: "confirmDeleteTask"
                    visible: !!deletionDialog.plan.token
                    text: "Delete " + shell.item.id
                    primary: true
                    onClicked: {
                        const token = deletionDialog.plan.token
                        deletionDialog.close()
                        if (!shell.controller.confirmDeletion(token)) {
                            deletionDialog.plan = {error: shell.controller.message}
                            deletionDialog.open()
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        anchors.fill: parent
            color: shell.panel
            radius: shell.embedded ? 0 : 10
            border.width: shell.embedded ? 0 : 1
            border.color: shell.edge
            Rectangle {
                visible: shell.embedded
                anchors.left: parent.left
                height: parent.height
                width: 1
                color: shell.edge
            }
            ColumnLayout {
                anchors.fill: parent; spacing: 0
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: shell.embedded ? 24 : 13; Layout.rightMargin: shell.embedded ? 24 : 13
                    Layout.preferredHeight: shell.embeddedReview ? 46 : 53
                    Caption {
                        visible: shell.embeddedReview
                        text: shell.item.id
                        color: shell.muted
                        font.family: shell.monoFontFamily
                        font.pixelSize: 12
                        Layout.rightMargin: 16
                    }
                    Caption {
                        visible: shell.embeddedReview
                        text: shell.item.status
                        color: "#e8bb74"
                        font.pixelSize: 12
                    }
                    Item { visible: shell.embeddedReview; Layout.fillWidth: true }
                    Action {
                        visible: shell.embeddedReview
                        quiet: true
                        text: "Details"
                        onClicked: shell.section = 0
                    }
                    Action { quiet: true; text: shell.full ? "Collapse" : "⛶"; Accessible.name: "Expand task"; onClicked: shell.full = !shell.full }
                    ToolButton {
                        id: pinButton
                        visible: !shell.pinned
                        background: Rectangle {
                            radius: 6
                            color: pinButton.hovered || pinButton.activeFocus ? shell.surface : "transparent"
                        }
                        icon.source: "qrc:/ergasis/open-task-tab.svg"
                        icon.color: shell.muted
                        Accessible.name: "Open task in a new tab"
                        ToolTip.visible: hovered
                        ToolTip.text: Accessible.name
                        onClicked: shell.pinRequested()
                    }
                    Caption { visible: !shell.embeddedReview; text: shell.item.project + "   ›   " + shell.item.id; color: shell.muted }
                    Chip {
                        visible: !shell.embeddedReview
                        text: shell.item.status
                        ink: shell.item.statusId === "in_review" ? "#dbc8f8" : "#c3ecdb"
                        fill: shell.item.statusId === "in_review" ? "#332c48" : "#283f39"
                    }
                    Item { visible: !shell.embeddedReview; Layout.fillWidth: true }
                    Caption { text: shell.controller.message; color: shell.muted; elide: Text.ElideRight; Layout.maximumWidth: 250; wrapMode: Text.NoWrap }
                    Action {
                        objectName: "saveCard"
                        text: "Save"
                        visible: !shell.embeddedReview || shell.cardDirty
                        enabled: shell.cardDirty && !shell.item.missing
                        onClicked: {
                            if (shell.controller.save(description.input.textDocument, titleField.text, shell.due))
                                titleField.text = shell.item.caption
                        }
                    }
                    Action {
                        objectName: "taskActions"
                        text: "⋯"; quiet: true
                        Accessible.name: "Task actions"
                        onClicked: taskActions.open()
                        Menu {
                            id: taskActions
                            MenuItem {
                                objectName: "requestDeleteTask"
                                text: "Delete task"
                                enabled: !shell.dirty && !shell.item.missing
                                onTriggered: {
                                    deletionDialog.plan = shell.controller.prepareDeletion()
                                    deletionDialog.open()
                                }
                            }
                        }
                    }
                    Action { quiet: true; text: "×"; Accessible.name: "Close task"; onClicked: shell.closeRequested() }
                }
                Line { visible: !shell.embeddedReview }
                Flickable {
                    id: cardScroll
                    visible: !deletionDialog.visible
                    Layout.fillWidth: true; Layout.fillHeight: true
                    contentHeight: cardBody.implicitHeight + 42
                    clip: true
                    ScrollBar.vertical: ScrollBar {}
                    ColumnLayout {
                        id: cardBody
                        width: parent.width - 48
                        x: 24; y: shell.embeddedReview ? 8 : 19
                        spacing: 12
                        TextEdit {
                            id: titleField
                            objectName: "caption"
                            Layout.fillWidth: true
                            color: shell.mainText
                            font.pixelSize: shell.embeddedReview ? 22 : Math.min(27, Math.max(20, width / 28))
                            font.family: shell.bodyFontFamily
                            font.weight: Font.DemiBold
                            selectByMouse: true
                            wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
                            textFormat: TextEdit.PlainText
                            Keys.onReturnPressed: event => { event.accepted = true; description.input.forceActiveFocus() }
                            clip: true
                        }
                        Line {
                            visible: shell.embeddedReview
                            Layout.topMargin: 8
                            Layout.bottomMargin: 6
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: !!shell.item.captionConflict.field
                            Caption {
                                text: (shell.item.captionConflict.label || "") + " · edit conflict"
                                font.bold: true
                                font.pixelSize: 16
                            }
                            GridLayout {
                                Layout.fillWidth: true
                                columns: width >= 570 ? 2 : 1
                                Repeater {
                                    model: [
                                        {label:"Current value", value:shell.item.captionConflict.saved, button:"Keep saved version", choice:"disk"},
                                        {label:"Your draft", value:shell.item.captionConflict.field === "caption" ? titleField.text : shell.item.captionConflict.draft,
                                         button:"Keep my draft", choice:"draft"}
                                    ]
                                    delegate: ColumnLayout {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        Caption { text: modelData.label; font.bold: true }
                                        Caption {
                                            text: modelData.value || ""
                                            textFormat: Text.PlainText
                                            Layout.fillWidth: true
                                        }
                                        Action {
                                            objectName: modelData.choice === "draft" ? "resolveCaptionDraft" : "resolveCaptionDisk"
                                            text: modelData.button
                                            primary: modelData.choice === "draft"
                                            onClicked: shell.controller.save(description.input.textDocument, titleField.text, shell.due,
                                                                             modelData.choice, shell.item.captionConflict.saved || "",
                                                                             shell.item.captionConflict.field || "")
                                        }
                                    }
                                }
                            }
                        }
                        ChangeFeed { showing: shell.section === 0 }
                        GridLayout {
                            visible: shell.section === 0
                            columns: 2; rowSpacing: 6; columnSpacing: 12
                            Caption { text: "◉  Status"; color: shell.muted; Layout.preferredWidth: 122 }
                            Action {
                                text: shell.item.status
                                quiet: true
                                enabled: !shell.dirty && !shell.item.missing && shell.item.savedStatus !== "completed"
                                onClicked: statusActions.open()
                                Menu {
                                    id: statusActions
                                    width: 220
                                    padding: 4
                                    background: Rectangle {
                                        radius: 8
                                        color: shell.surface
                                        border.color: "#3b3b3b"
                                    }
                                    readonly property bool planning: shell.item.savedStatus === "backlog" || shell.item.savedStatus === "planned"
                                    CardMenuItem { text: "Plan task"; enabled: shell.item.savedStatus === "backlog"; onTriggered: shell.controller.changeStatus("planned") }
                                    CardMenuItem { text: "Move to backlog"; enabled: shell.item.savedStatus === "planned"; onTriggered: shell.controller.changeStatus("backlog") }
                                    CardMenuItem {
                                        text: "Start work"
                                        enabled: statusActions.planning && shell.item.blockingReasons.length === 0
                                        onTriggered: shell.controller.changeStatus("in_progress")
                                    }
                                    CardMenuItem {
                                        text: "Complete my work"
                                        enabled: shell.item.savedStatus === "in_progress" && shell.item.blockingReasons.length === 0
                                        onTriggered: shell.controller.changeStatus("completed")
                                    }
                                    CardMenuItem { text: "Add blocker…"; onTriggered: blockerDialog.open() }
                                    CardMenuItem {
                                        text: "Clear manual blocker"
                                        enabled: !!shell.item.blockedReason || shell.item.savedStatus === "blocked"
                                        onTriggered: shell.controller.setBlockedReason("")
                                    }
                                }
                            }
                            Caption { text: "▦  Due date"; color: shell.muted }
                            Action {
                                id: dateButton
                                objectName: "dueDateButton"
                                quiet: true
                                text: shell.due ? Qt.locale("en_GB").toString(new Date(shell.due + "T12:00:00"), "d MMMM yyyy") : "Choose date"
                                onClicked: {
                                    const current = shell.due ? new Date(shell.due + "T12:00:00") : new Date()
                                    dateGrid.year = current.getFullYear()
                                    dateGrid.month = current.getMonth()
                                    datePopup.open()
                                }
                                Popup {
                                    id: datePopup
                                    objectName: "datePopup"
                                    focus: true
                                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
                                    onOpened: calendarBody.forceActiveFocus(Qt.PopupFocusReason)
                                    y: dateButton.height + 4; padding: 10
                                    background: Rectangle { color: shell.surface; border.color: shell.edge; radius: 8 }
                                    contentItem: ColumnLayout {
                                        id: calendarBody
                                        objectName: "calendarBody"
                                        Keys.onEscapePressed: datePopup.close()
                                        RowLayout {
                                            Action { quiet: true; text: "‹"; onClicked: if (dateGrid.month === 0) { dateGrid.year--; dateGrid.month = 11 } else dateGrid.month-- }
                                            Caption { objectName: "calendarMonth"; text: Qt.locale("en_GB").standaloneMonthName(dateGrid.month) + " " + dateGrid.year; Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter }
                                            Action { quiet: true; text: "›"; onClicked: if (dateGrid.month === 11) { dateGrid.year++; dateGrid.month = 0 } else dateGrid.month++ }
                                        }
                                        DayOfWeekRow {
                                            locale: Qt.locale("en_GB")
                                            Layout.fillWidth: true
                                            delegate: Text {
                                                required property string shortName
                                                text: shortName
                                                color: shell.muted
                                                font.bold: true
                                                horizontalAlignment: Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                        }
                                        MonthGrid {
                                            id: dateGrid
                                            Layout.preferredWidth: 274; Layout.preferredHeight: 204
                                            locale: Qt.locale("en_GB")
                                            delegate: Text {
                                                required property var model
                                                text: model.day
                                                color: shell.mainText
                                                opacity: model.month === dateGrid.month ? 1 : 0
                                                horizontalAlignment: Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            onClicked: date => {
                                                shell.due = Qt.formatDate(date, "yyyy-MM-dd")
                                                datePopup.close()
                                            }
                                        }
                                        RowLayout {
                                            Action {
                                                text: "Today"; quiet: true
                                                onClicked: { shell.due = Qt.formatDate(new Date(), "yyyy-MM-dd"); datePopup.close() }
                                            }
                                            Item { Layout.fillWidth: true }
                                            Action { text: "No due date"; quiet: true; onClicked: { shell.due = ""; datePopup.close() } }
                                        }
                                    }
                                }
                            }
                            Caption { text: "Type"; color: shell.muted; visible: typeLabel.visible }
                            Caption {
                                id: typeLabel
                                objectName: "taskType"
                                visible: !!shell.item.type
                                text: shell.typeLabelFor(shell.item.type)
                            }
                            Caption { text: "◇  Tags"; color: shell.muted }
                            RowLayout {
                                Repeater {
                                    model: shell.item.tags
                                    Chip {
                                        required property string modelData
                                        required property int index
                                        text: modelData
                                        fill: index % 2 ? "#293e57" : "#3b3050"
                                        ink: index % 2 ? "#c6ddff" : "#e2d1fb"
                                    }
                                }
                                Action {
                                    objectName: "editMetadata"
                                    text: shell.item.level ? "Edit · " + shell.item.level : "Edit"
                                    Accessible.name: "Edit task properties"
                                    quiet: true
                                    enabled: !shell.dirty && !shell.item.missing
                                    onClicked: metadataDialog.open()
                                }
                            }
                        }
                        Line { visible: !shell.embeddedReview }
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: shell.section === 0
                            spacing: 7
                            Caption { text: "Description"; font.weight: Font.Medium }
                            Editor {
                                id: description
                                checklists: true
                                toolbar: input.activeFocus
                                documentStyle: true
                                editorMinimum: 58
                                placeholder: "Add a description…"
                                objectName: "descriptionBox"
                                input.objectName: "description"
                                onReady: Qt.callLater(shell.loadCard)
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Caption { text: "♧  Attachments"; font.weight: Font.Medium; Layout.fillWidth: true }
                                Action { quiet: true; text: "+"; Accessible.name: "Add attachment"; onClicked: attachmentPicker.open() }
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 10
                                Repeater {
                                    model: shell.item.attachments
                                    delegate: Rectangle {
                                        id: attachment
                                        required property var modelData
                                        width: 148; height: 86; radius: 7
                                        color: shell.surface; border.color: shell.edge
                                        Rectangle {
                                            x: 1; y: 1; width: parent.width - 2; height: 53
                                            color: "#2b364b"; radius: 6
                                            Image {
                                                anchors.fill: parent; anchors.margins: 4
                                                source: attachment.modelData.preview
                                                fillMode: Image.PreserveAspectFit
                                                sourceSize.width: 270
                                            }
                                            Caption { anchors.centerIn: parent; text: "▤"; font.pixelSize: 22; visible: String(attachment.modelData.preview) === "" }
                                        }
                                        Caption { x: 8; y: 56; width: parent.width - 16; text: attachment.modelData.label; font.pixelSize: 11; elide: Text.ElideRight; wrapMode: Text.NoWrap }
                                        Caption { x: 8; y: 70; text: attachment.modelData.meta; color: shell.muted; font.pixelSize: 10 }
                                        MouseArea { anchors.fill: parent; onClicked: shell.controller.openFile(attachment.modelData.path) }
                                    }
                                }
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: !shell.embeddedReview
                            spacing: 2
                            RowLayout {
                                Repeater {
                                    model: ["Comments", "Subtasks", "Dependencies", "Activity", shell.pending ? "Review " + shell.currentRound.number : "Review"]
                                    delegate: Item {
                                        id: sectionTab
                                        required property int index
                                        required property string modelData
                                        implicitWidth: label.implicitWidth + 16
                                        implicitHeight: 34
                                        activeFocusOnTab: true
                                        Accessible.role: Accessible.PageTab
                                        Accessible.name: modelData
                                        function activate() {
                                            shell.section = index
                                            if (index === 4)
                                                shell.controller.verifyVersion()
                                        }
                                        Keys.onReturnPressed: activate()
                                        Keys.onSpacePressed: activate()
                                        Caption {
                                            id: label
                                            anchors.centerIn: parent
                                            text: sectionTab.modelData
                                            color: shell.section === sectionTab.index ? shell.mainText : shell.muted
                                            font.weight: Font.DemiBold
                                        }
                                        Rectangle {
                                            anchors.bottom: parent.bottom; width: parent.width; height: 2
                                            color: sectionTab.activeFocus ? shell.mint : shell.section === sectionTab.index ? "#ff6363" : "transparent"
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: sectionTab.activate()
                                        }
                                    }
                                }
                            }
                            Line {}
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; visible: shell.section === 0
                            Repeater {
                                model: shell.item.comments
                                delegate: Rectangle {
                                    id: messageBox
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Layout.leftMargin: modelData.ai ? 18 : 0
                                    implicitHeight: commentBody.implicitHeight + 18
                                    color: modelData.ai ? "#262d3b" : shell.surface
                                    radius: 7; border.color: shell.edge
                                    RowLayout {
                                        id: commentBody
                                        width: parent.width - 20; x: 10; y: 8
                                        spacing: 9
                                        Rectangle {
                                            width: 26; height: 26; radius: 13
                                            Layout.alignment: Qt.AlignTop
                                            color: messageBox.modelData.ai ? "#2b4b45" : "#303e59"
                                            Caption { anchors.centerIn: parent; text: messageBox.modelData.ai ? "AI" : "O"; font.pixelSize: 10; font.bold: true }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 4
                                            RowLayout {
                                                Caption { text: messageBox.modelData.actor; font.bold: true }
                                                Caption { text: messageBox.modelData.time; color: shell.muted; font.pixelSize: 11 }
                                                Item { Layout.fillWidth: true }
                                                Action {
                                                    quiet: true
                                                    text: "Reply"
                                                    enabled: !shell.cardDirty && composer.input.length === 0
                                                    onClicked: {
                                                        shell.commentReference = messageBox.modelData.reference
                                                        shell.editingComment = false
                                                        composer.input.forceActiveFocus()
                                                    }
                                                }
                                                Action {
                                                    quiet: true
                                                    visible: !messageBox.modelData.ai
                                                    text: "Edit"
                                                    enabled: !shell.cardDirty && composer.input.length === 0
                                                    onClicked: {
                                                        if (!shell.controller.loadComment(composer.input.textDocument, messageBox.modelData.reference))
                                                            return
                                                        shell.commentReference = messageBox.modelData.reference
                                                        shell.editingComment = true
                                                        composer.input.forceActiveFocus()
                                                    }
                                                }
                                            }
                                            Caption {
                                                visible: !!messageBox.modelData.replyTo
                                                text: {
                                                    const original = shell.item.comments.find(comment => comment.id === messageBox.modelData.replyTo)
                                                    return original ? "Reply to · " + original.actor : "Reply to a comment"
                                                }
                                                color: shell.muted
                                            }
                                            Caption {
                                                Layout.fillWidth: true
                                                text: messageBox.modelData.html || messageBox.modelData.body
                                                textFormat: messageBox.modelData.html ? Text.RichText : Text.MarkdownText
                                                baseUrl: shell.item.root
                                            }
                                        }
                                    }
                                }
                            }
                            Editor {
                                id: composer
                                input.objectName: "commentEditor"
                                placeholder: shell.commentReference ? "Write a reply…" : "Write a comment…"
                                submitText: shell.editingComment ? "Save" : "Post"
                                onSubmit: {
                                    if (!shell.cardDirty && shell.controller.post(input.textDocument, shell.commentReference, shell.editingComment)) {
                                        shell.commentReference = ""
                                        shell.editingComment = false
                                    }
                                }
                            }
                            Action {
                                visible: shell.commentReference !== ""
                                text: "Cancel"
                                onClicked: {
                                    composer.input.clear()
                                    shell.commentReference = ""
                                    shell.editingComment = false
                                }
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: shell.section === 1 || shell.section === 2
                            Caption {
                                text: shell.item.blockingReasons.join("\n")
                                visible: shell.section === 2 && text !== ""
                                color: "#eab658"
                                Layout.fillWidth: true
                            }
                            GridLayout {
                                Layout.fillWidth: true
                                columns: shell.section === 2 && width >= 650 ? 2 : 1
                                columnSpacing: 20
                                rowSpacing: 16
                                Repeater {
                                    model: shell.section === 1 ? [
                                        {name:"Subtasks", rows:shell.item.subtasks, add:"add_child", remove:"remove_child", label:"Add subtask"}
                                    ] : [
                                        {name:"Parent task", rows:shell.item.parents, add:"parent", remove:"parent", label:"Change parent"},
                                        {name:"Depends on", rows:shell.item.depends, add:"add_dependency", remove:"remove_dependency", label:"Add dependency"},
                                        {name:"Subtasks", rows:shell.item.subtasks, add:"add_child", remove:"remove_child", label:"Add subtask"},
                                        {name:"Blocks", rows:shell.item.blocked, add:"add_block", remove:"remove_block", label:"Add task"}
                                    ]
                                    ColumnLayout {
                                        id: relationGroup
                                        required property var modelData
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        Layout.alignment: Qt.AlignTop
                                        property bool selecting: false
                                        Caption {
                                            text: modelData.name + (shell.section === 1 && modelData.rows.length
                                                ? "   " + modelData.rows.filter(row => row.stateId === "completed").length
                                                    + "/" + modelData.rows.length : "")
                                            font.bold: true
                                        }
                                        Caption { text: "—"; visible: modelData.rows.length === 0; color: shell.muted }
                                        Repeater {
                                            model: modelData.rows
                                            delegate: RowLayout {
                                                required property var modelData
                                                Layout.fillWidth: true
                                                Action { text: modelData.id; quiet: true; enabled: !modelData.missing; onClicked: shell.taskRequested(modelData.id) }
                                                ColumnLayout {
                                                    Layout.fillWidth: true
                                                    Caption { text: modelData.caption; Layout.fillWidth: true }
                                                    Caption { visible: !!modelData.executor; text: modelData.executor || ""; color: shell.muted }
                                                    Caption { visible: !!modelData.result; text: modelData.result || ""; Layout.fillWidth: true }
                                                }
                                                Chip { text: modelData.state || ""; visible: !!modelData.state }
                                                Action {
                                                    text: "Remove"
                                                    quiet: true
                                                    enabled: !shell.dirty
                                                    Accessible.name: "Remove link to " + modelData.id
                                                    onClicked: shell.controller.editRelation(relationGroup.modelData.remove,
                                                        relationGroup.modelData.remove === "parent" ? "" : modelData.id)
                                                }
                                            }
                                        }
                                        Action {
                                            objectName: relationGroup.modelData.add
                                            text: relationGroup.modelData.label + "…"
                                            visible: !relationGroup.selecting
                                            enabled: !shell.dirty && shell.item.relationChoices.length > 0
                                            onClicked: relationGroup.selecting = true
                                        }
                                        RowLayout {
                                            visible: relationGroup.selecting
                                            Layout.fillWidth: true
                                            ComboBox {
                                                id: relationTarget
                                                objectName: relationGroup.modelData.add + "Target"
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 0
                                                model: shell.item.relationChoices
                                                textRole: "label"
                                                valueRole: "id"
                                                Accessible.name: "Linked task"
                                                implicitHeight: 36
                                                leftPadding: 10
                                                rightPadding: 28
                                                contentItem: Caption {
                                                    text: relationTarget.displayText || "Choose a task…"
                                                    textFormat: Text.PlainText
                                                    verticalAlignment: Text.AlignVCenter
                                                    wrapMode: Text.NoWrap
                                                    elide: Text.ElideRight
                                                }
                                                indicator: Caption {
                                                    x: parent.width - 20
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: relationTarget.popup.opened ? "⌃" : "⌄"
                                                    color: shell.muted
                                                }
                                                background: Rectangle {
                                                    radius: 6
                                                    color: "#171717"
                                                    border.color: relationTarget.activeFocus ? shell.mint : "#3b3b3b"
                                                }
                                                delegate: ItemDelegate {
                                                    required property int index
                                                    required property var modelData
                                                    highlighted: index === relationTarget.highlightedIndex
                                                    width: ListView.view.width
                                                    height: 34
                                                    ToolTip.text: modelData.label
                                                    ToolTip.visible: hovered
                                                    contentItem: Caption {
                                                        text: modelData.label
                                                        wrapMode: Text.NoWrap
                                                        elide: Text.ElideRight
                                                        verticalAlignment: Text.AlignVCenter
                                                        textFormat: Text.PlainText
                                                    }
                                                    background: Rectangle {
                                                        color: parent.highlighted || parent.hovered ? "#353142" : "transparent"
                                                        radius: 4
                                                    }
                                                }
                                                popup: Popup {
                                                    y: relationTarget.height + 4
                                                    width: relationTarget.width
                                                    padding: 4
                                                    implicitHeight: Math.min(248, popupList.contentHeight + 8)
                                                    background: Rectangle {
                                                        radius: 8
                                                        color: shell.surface
                                                        border.color: "#3b3b3b"
                                                    }
                                                    contentItem: ListView {
                                                        id: popupList
                                                        clip: true
                                                        model: relationTarget.delegateModel
                                                        currentIndex: relationTarget.highlightedIndex
                                                        ScrollBar.vertical: ScrollBar {}
                                                    }
                                                }
                                            }
                                            Action {
                                                objectName: relationGroup.modelData.add + "Save"
                                                text: "Save"
                                                enabled: !shell.dirty && relationTarget.currentIndex >= 0
                                                onClicked: {
                                                    if (shell.controller.editRelation(relationGroup.modelData.add, relationTarget.currentValue))
                                                        relationGroup.selecting = false
                                                }
                                            }
                                            Action { text: "Cancel"; onClicked: relationGroup.selecting = false }
                                        }
                                    }
                                }
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; visible: shell.section === 3
                            Repeater {
                                model: shell.item.history
                                delegate: RowLayout {
                                    required property var modelData
                                    Caption { text: "●"; color: shell.mint }
                                    Caption { text: modelData.time; color: shell.muted }
                                    Caption { text: modelData.event + " · " + modelData.actor }
                                }
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; visible: shell.section === 4
                            spacing: shell.embeddedReview ? 10 : 13
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 30
                                Layout.topMargin: 5
                                Layout.bottomMargin: 10
                                spacing: 12
                                visible: shell.embeddedReview
                                Caption {
                                    text: shell.currentRound ? "Round " + shell.currentRound.number : ""
                                    font.pixelSize: 16
                                    font.weight: Font.DemiBold
                                }
                                Chip {
                                    text: shell.reviewStale ? "Round changed" : "◷  Awaiting decision"
                                    fill: "#30291d"
                                    ink: "#e8bb74"
                                    labelSize: 10
                                    implicitHeight: 24
                                    Layout.leftMargin: 12
                                }
                                Item { Layout.fillWidth: true }
                                Caption {
                                    text: shell.currentRound ? shell.currentRound.version.slice(0, 7) : ""
                                    font.family: shell.monoFontFamily
                                    font.pixelSize: 12
                                    color: shell.muted
                                }
                                Caption {
                                    visible: text !== ""
                                    text: [shell.currentRound?.requestAuthor, shell.currentRound?.requestTime].filter(Boolean).join("  ·  ")
                                    font.pixelSize: 12
                                    color: shell.muted
                                    Layout.leftMargin: 18
                                }
                            }
                            GridLayout {
                                id: decisionGrid
                                Layout.fillWidth: true
                                columns: width >= 690 ? 2 : 1
                                columnSpacing: width >= 900 ? 27 : 49
                                rowSpacing: 16
                                visible: shell.pending || note.text !== ""
                                ColumnLayout {
                                    Layout.fillWidth: decisionGrid.columns === 1
                                    Layout.preferredWidth: decisionGrid.width >= 900 ? 469 : 403
                                    Layout.maximumWidth: decisionGrid.columns === 1 ? Infinity : Layout.preferredWidth
                                    Layout.minimumWidth: 0
                                    Layout.alignment: Qt.AlignTop
                                    visible: shell.pending
                                    spacing: 8
                                    Caption {
                                        visible: !shell.embeddedReview
                                        text: shell.currentRound ? "Round " + shell.currentRound.number : ""
                                        font.pixelSize: 17
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    ChangeFeed { objectName: "reviewDiffFeed" }
                                    Caption {
                                        text: "Work summary"
                                        color: shell.muted
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        Layout.topMargin: 8
                                    }
                                    Caption {
                                        text: shell.currentRound ? shell.currentRound.summary : ""
                                        textFormat: Text.PlainText
                                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                        Layout.fillWidth: true
                                        Layout.bottomMargin: 16
                                    }
                                    Repeater {
                                        model: shell.pending ? shell.currentRound.files : []
                                        Action {
                                            required property var modelData
                                            Layout.fillWidth: true
                                            Layout.minimumWidth: 0
                                            Layout.preferredHeight: 53
                                            text: modelData.name
                                            contentItem: RowLayout {
                                                spacing: 9
                                                Caption {
                                                    Layout.preferredWidth: 22
                                                    text: "▤"
                                                    font.pixelSize: 16
                                                    horizontalAlignment: Text.AlignHCenter
                                                    color: /\.pdf$/i.test(modelData.name) ? "#ff6363" : "#58cda0"
                                                }
                                                ColumnLayout {
                                                    spacing: 3
                                                    Layout.fillWidth: true
                                                    Caption {
                                                        Layout.fillWidth: true
                                                        text: modelData.name
                                                        wrapMode: Text.NoWrap
                                                        elide: Text.ElideMiddle
                                                        textFormat: Text.PlainText
                                                        font.weight: Font.Medium
                                                        font.pixelSize: 10
                                                    }
                                                    Caption {
                                                        text: [modelData.size, "Round " + shell.currentRound.number].filter(Boolean).join(" · ")
                                                        color: shell.muted
                                                        font.pixelSize: 9
                                                    }
                                                }
                                                Caption {
                                                    text: "✓  Verified"
                                                    visible: !shell.reviewStale && !shell.item.invalidVersion
                                                    color: shell.mint
                                                    font.pixelSize: 10
                                                }
                                            }
                                            background: Rectangle { color: "#1e1e1e"; border.color: shell.edge; radius: 6 }
                                            enabled: !shell.reviewStale
                                            Accessible.name: "Open " + modelData.name
                                            ToolTip.visible: hovered || activeFocus
                                            ToolTip.text: modelData.path
                                            onClicked: shell.controller.openReviewFile(shell.currentRound.number, modelData.path)
                                        }
                                    }
                                    Action {
                                        text: "All comments (" + shell.item.comments.length + ")"
                                        labelSize: 12
                                        quiet: true
                                        onClicked: shell.section = 0
                                    }
                                }
                                ColumnLayout {
                                    id: decisionPanel
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 296
                                    Layout.minimumWidth: 0
                                    Layout.alignment: Qt.AlignTop
                                    spacing: 8
                                    Caption {
                                        text: shell.pending ? "Decision for round " + shell.currentRound.number : "Saved draft"
                                        font.pixelSize: 15
                                        font.weight: Font.DemiBold
                                        Layout.fillWidth: true
                                        Rectangle {
                                            visible: decisionGrid.columns === 2
                                            x: -Math.floor(decisionGrid.columnSpacing / 2)
                                            width: 1
                                            height: decisionPanel.height + 10
                                            color: shell.edge
                                        }
                                    }
                                    RowLayout {
                                        visible: shell.pending && !!shell.currentRound?.version
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 20
                                        Caption {
                                            text: shell.currentRound ? shell.currentRound.version.slice(0, 7) : ""
                                            font.family: shell.monoFontFamily
                                            font.pixelSize: 11
                                            color: shell.muted
                                            Layout.fillWidth: true
                                            HoverHandler { id: versionHover }
                                            ToolTip.visible: versionHover.hovered
                                            ToolTip.text: shell.currentRound?.version || ""
                                        }
                                        Caption { text: "Current version"; font.pixelSize: 11; color: shell.muted }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.topMargin: 11
                                        Layout.bottomMargin: 17
                                        visible: shell.pending
                                        implicitHeight: Math.max(65, verification.implicitHeight + 24)
                                        radius: 6
                                        color: shell.item.invalidVersion || shell.reviewStale ? "#30291d" : "#191f1c"
                                        border.color: shell.edge
                                        ColumnLayout {
                                            id: verification
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            anchors.margins: 12
                                            spacing: 5
                                            Caption {
                                                Layout.fillWidth: true
                                                text: shell.reviewStale ? "This round changed. Your note has been saved."
                                                    : shell.item.invalidVersion || "✓  Files verified"
                                                font.pixelSize: 10
                                                font.weight: Font.Medium
                                                color: shell.item.invalidVersion || shell.reviewStale ? "#eab658" : shell.mint
                                                textFormat: Text.PlainText
                                                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                            }
                                            Caption {
                                                visible: !shell.reviewStale && !shell.item.invalidVersion
                                                text: "Files match this version."
                                                color: shell.muted
                                                font.pixelSize: 10
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                    Caption { text: "Review note"; font.pixelSize: 10 }
                                    TextArea {
                                        id: note
                                        objectName: "reviewNote"
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 76
                                        padding: 12
                                        font.family: shell.bodyFontFamily
                                        font.pixelSize: 11
                                        placeholderText: "What needs to change?"
                                        placeholderTextColor: shell.muted
                                        color: shell.mainText
                                        wrapMode: TextEdit.Wrap
                                        onTextChanged: {
                                            if (text.trim() === "")
                                                shell.noteRound = ""
                                            else if (shell.noteRound === "" && shell.currentRound)
                                                shell.noteRound = shell.currentRound.number
                                        }
                                        background: Rectangle { radius: 6; color: shell.panel; border.color: note.activeFocus ? shell.mint : shell.edge }
                                    }
                                    Caption { visible: shell.pending; text: "Required to request changes"; color: shell.muted; font.pixelSize: 10; Layout.bottomMargin: 13 }
                                    Action {
                                        objectName: "reloadReview"
                                        Layout.fillWidth: true
                                        visible: shell.reviewStale
                                        text: "Reload task"
                                        enabled: !shell.cardDirty && composer.input.length === 0
                                        onClicked: {
                                            if (shell.controller.reloadReview() && shell.currentRound && note.text.trim() !== "")
                                                shell.noteRound = shell.currentRound.number
                                        }
                                    }
                                    Action {
                                        objectName: "approveReview"
                                        Layout.fillWidth: true
                                        visible: shell.pending
                                        text: shell.currentRound ? "Approve round " + shell.currentRound.number : "Approve"
                                        primary: true
                                        labelSize: 10
                                        enabled: shell.pending && !shell.reviewStale && !shell.item.invalidVersion && !shell.cardDirty && composer.input.length === 0
                                        onClicked: { if (shell.controller.decide(shell.noteRound || shell.currentRound.number, true, note.text)) note.clear() }
                                    }
                                    Action {
                                        objectName: "returnReview"
                                        Layout.fillWidth: true
                                        visible: shell.pending
                                        text: "Request changes"
                                        labelSize: 10
                                        labelWeight: Font.DemiBold
                                        enabled: shell.pending && !shell.reviewStale && !shell.cardDirty && composer.input.length === 0 && note.text.trim() !== ""
                                        onClicked: { if (shell.controller.decide(shell.noteRound || shell.currentRound.number, false, note.text)) note.clear() }
                                    }
                                    Caption {
                                        Layout.fillWidth: true
                                        visible: shell.pending
                                        Layout.topMargin: 3
                                        text: "The files and round are checked again on approval."
                                        color: shell.muted
                                        font.pixelSize: 10
                                    }
                                }
                            }
                            Line {}
                            Caption { text: "Previous rounds"; font.bold: true; font.pixelSize: 15 }
                            Repeater {
                                model: shell.pending ? shell.item.rounds.slice(1) : shell.item.rounds
                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Caption { text: "●"; color: modelData.state === "accepted" ? shell.mint : "#e0be88"; Layout.alignment: Qt.AlignTop }
                                    ColumnLayout {
                                        Layout.fillWidth: true; spacing: 4
                                        Caption { text: "Round " + modelData.number + (modelData.time ? " · " + modelData.time : ""); font.bold: true }
                                        Caption {
                                            text: [modelData.version, modelData.author].filter(value => value !== "").join(" · ")
                                            visible: text !== ""
                                            color: shell.muted
                                        }
                                        Caption { text: modelData.note; color: shell.muted; Layout.fillWidth: true; visible: modelData.note !== "" }
                                        Caption {
                                            text: modelData.summary
                                            textFormat: Text.PlainText
                                            visible: text !== ""
                                            Layout.fillWidth: true
                                        }
                                    }
                                    Caption { text: modelData.decision; color: shell.muted }
                                }
                            }

                        }
                    }
                }
            }
        }
}
