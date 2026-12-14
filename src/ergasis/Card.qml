import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Dialogs

Item {
    id: shell
    required property var controller
    signal pinRequested()
    signal closeRequested()
    signal taskRequested(string id)
    signal changesRequested(var eventIds)
    signal taskRemoved()
    property var waitingChanges: []
    property var disclosedChanges: []
    property bool changesExpanded: false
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

    component Caption: Text {
        color: shell.mainText
        font.pixelSize: 13
        wrapMode: Text.Wrap
    }

    component Action: Button {
        id: control
        property bool primary: false
        property bool quiet: false
        implicitHeight: quiet ? 30 : 34
        implicitWidth: Math.max(quiet ? 28 : 52, textLabel.implicitWidth + (quiet ? 16 : 25))
        hoverEnabled: true
        contentItem: Caption {
            id: textLabel
            text: control.text
            font.weight: Font.DemiBold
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

    component Chip: Rectangle {
        property string text
        property color ink: "#d9c9f4"
        property color fill: "#352e4a"
        implicitWidth: chipLabel.implicitWidth + 16
        implicitHeight: 22
        radius: 5
        color: fill
        Caption { id: chipLabel; anchors.centerIn: parent; text: parent.text; color: parent.ink; font.pixelSize: 12; font.weight: Font.DemiBold }
    }

    component ChangeFeed: Rectangle {
        Layout.fillWidth: true
        implicitHeight: changeBody.implicitHeight + 16
        radius: 6
        color: shell.surface
        border.color: shell.edge
        property bool showing: true
        visible: showing && (shell.waitingChanges.length > 0 || shell.disclosedChanges.length > 0)
        ColumnLayout {
            id: changeBody
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 8
            RowLayout {
                Layout.fillWidth: true
                Caption {
                    text: shell.waitingChanges.length
                        ? "New changes · " + shell.waitingChanges.length
                        : "Seen changes · " + shell.disclosedChanges.length
                    font.bold: true
                    Layout.fillWidth: true
                }
                Action {
                    objectName: shell.section === 4 ? "showReviewChanges" : "showChanges"
                    text: shell.changesExpanded
                        ? shell.waitingChanges.length ? "Show new changes" : "Hide"
                        : "Show"
                    onClicked: {
                        if (shell.changesExpanded && shell.waitingChanges.length === 0) {
                            shell.changesExpanded = false
                            return
                        }
                        if (shell.waitingChanges.length > 0) {
                            const disclosed = shell.waitingChanges.slice()
                            shell.disclosedChanges = disclosed
                            shell.changesRequested(disclosed.map(event => event.id))
                        }
                        shell.changesExpanded = true
                    }
                }
            }
            Repeater {
                model: shell.changesExpanded ? shell.disclosedChanges : []
                delegate: ColumnLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    Caption { text: modelData.label; font.bold: true; Layout.fillWidth: true }
                    Caption {
                        visible: !!modelData.before
                        text: "Before · " + modelData.before
                        textFormat: Text.PlainText
                        color: shell.muted
                        Layout.fillWidth: true
                    }
                    Caption {
                        visible: !!modelData.detail
                        text: modelData.before ? "After · " + modelData.detail : modelData.detail
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                    }
                }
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
        property string submitText: ""
        property int editorMinimum: 38
        signal submit()
        signal ready()
        Layout.fillWidth: true
        implicitHeight: body.implicitHeight + 14
        radius: 7
        color: "#151920"
        border.color: edit.activeFocus ? "#54786e" : shell.edge
        ColumnLayout {
            id: body
            anchors.fill: parent
            anchors.margins: 7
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
                Layout.preferredHeight: Math.max(editorFrame.editorMinimum, Math.min(edit.contentHeight + 10, 230))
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
        anchors.centerIn: parent
        title: "Tags and priority"
        width: Math.min(parent.width - 30, 420)
        modal: true
        standardButtons: Dialog.Cancel
        onAboutToShow: {
            tagsInput.text = shell.item.tags.join(", ")
            levelInput.text = shell.item.level
        }
        contentItem: ColumnLayout {
            Caption { text: "Comma-separated tags" }
            TextField { id: tagsInput; Layout.fillWidth: true }
            Caption { text: "Priority" }
            TextField { id: levelInput; Layout.fillWidth: true }
            Action {
                text: "Save"
                primary: true
                onClicked: if (shell.controller.editMetadata(tagsInput.text, levelInput.text)) metadataDialog.close()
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
        title: "Add attachment"
        acceptLabel: "Add"
        rejectLabel: "Cancel"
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
            color: shell.panel; radius: 10; border.color: shell.edge
            ColumnLayout {
                anchors.fill: parent; spacing: 0
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 13; Layout.rightMargin: 13
                    Layout.preferredHeight: 53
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
                    Caption { text: shell.item.project + "   ›   " + shell.item.id; color: shell.muted; font.weight: Font.DemiBold }
                    Chip {
                        text: shell.item.status
                        ink: shell.item.statusId === "in_review" ? "#dbc8f8" : "#c3ecdb"
                        fill: shell.item.statusId === "in_review" ? "#332c48" : "#283f39"
                    }
                    Item { Layout.fillWidth: true }
                    Caption { text: shell.controller.message; color: shell.muted; elide: Text.ElideRight; Layout.maximumWidth: 250; wrapMode: Text.NoWrap }
                    Action {
                        objectName: "saveCard"
                        text: "Save"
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
                Line {}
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
                        x: 24; y: 19
                        spacing: 12
                        TextEdit {
                            id: titleField
                            objectName: "caption"
                            Layout.fillWidth: true
                            color: shell.mainText
                            font.pixelSize: Math.min(27, Math.max(20, width / 28))
                            font.weight: Font.Bold
                            selectByMouse: true
                            wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
                            textFormat: TextEdit.PlainText
                            Keys.onReturnPressed: event => { event.accepted = true; description.input.forceActiveFocus() }
                            clip: true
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
                        ChangeFeed { showing: shell.section !== 4 }
                        GridLayout {
                            visible: shell.section !== 4
                            columns: 2; rowSpacing: 6; columnSpacing: 12
                            Caption { text: "◉  Status"; color: shell.muted; Layout.preferredWidth: 122 }
                            Action {
                                text: shell.item.status
                                quiet: true
                                enabled: !shell.dirty && !shell.item.missing && shell.item.savedStatus !== "completed"
                                onClicked: statusActions.open()
                                Menu {
                                    id: statusActions
                                    readonly property bool planning: shell.item.savedStatus === "backlog" || shell.item.savedStatus === "planned"
                                    MenuItem { text: "Plan task"; enabled: shell.item.savedStatus === "backlog"; onTriggered: shell.controller.changeStatus("planned") }
                                    MenuItem { text: "Move to backlog"; enabled: shell.item.savedStatus === "planned"; onTriggered: shell.controller.changeStatus("backlog") }
                                    MenuItem {
                                        text: "Start work"
                                        enabled: statusActions.planning && shell.item.blockingReasons.length === 0
                                        onTriggered: shell.controller.changeStatus("in_progress")
                                    }
                                    MenuItem {
                                        text: "Complete my work"
                                        enabled: shell.item.savedStatus === "in_progress" && shell.item.blockingReasons.length === 0
                                        onTriggered: shell.controller.changeStatus("completed")
                                    }
                                    MenuItem { text: "Add blocker…"; onTriggered: blockerDialog.open() }
                                    MenuItem {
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
                                    y: dateButton.height + 4; padding: 10
                                    background: Rectangle { color: shell.surface; border.color: shell.edge; radius: 8 }
                                    contentItem: ColumnLayout {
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
                                    text: shell.item.level ? "Edit · " + shell.item.level : "Edit"
                                    quiet: true
                                    enabled: !shell.dirty && !shell.item.missing
                                    onClicked: metadataDialog.open()
                                }
                            }
                        }
                        Line {}
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: shell.section !== 4
                            spacing: 7
                            Caption { text: "▤  Description"; color: shell.muted }
                            Editor {
                                id: description
                                checklists: true
                                toolbar: input.activeFocus
                                objectName: "descriptionBox"
                                input.objectName: "description"
                                onReady: Qt.callLater(shell.loadCard)
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Caption { text: "♧  Attachments"; font.bold: true; Layout.fillWidth: true }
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
                                        Caption { x: 8; y: 56; width: parent.width - 16; text: attachment.modelData.label; font.pixelSize: 11; font.bold: true; elide: Text.ElideRight; wrapMode: Text.NoWrap }
                                        Caption { x: 8; y: 70; text: attachment.modelData.meta; color: shell.muted; font.pixelSize: 10 }
                                        MouseArea { anchors.fill: parent; onClicked: shell.controller.openFile(attachment.modelData.path) }
                                    }
                                }
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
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
                            spacing: 13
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
                                    Layout.minimumWidth: 0
                                    Layout.alignment: Qt.AlignTop
                                    visible: shell.pending
                                    spacing: 8
                                    Caption {
                                        text: shell.currentRound ? "Round " + shell.currentRound.number : ""
                                        font.pixelSize: 17
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    ChangeFeed {}
                                    Caption { text: "Work summary"; color: shell.muted }
                                    Caption {
                                        text: shell.currentRound ? shell.currentRound.summary : ""
                                        textFormat: Text.PlainText
                                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                        Layout.fillWidth: true
                                    }
                                    Repeater {
                                        model: shell.pending ? shell.currentRound.files : []
                                        Action {
                                            required property var modelData
                                            Layout.fillWidth: true
                                            Layout.minimumWidth: 0
                                            text: modelData.name
                                            contentItem: Caption {
                                                text: "↗  " + parent.text
                                                wrapMode: Text.NoWrap
                                                elide: Text.ElideMiddle
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            enabled: !shell.reviewStale
                                            Accessible.name: "Open " + modelData.name
                                            ToolTip.visible: hovered || activeFocus
                                            ToolTip.text: modelData.path
                                            onClicked: shell.controller.openReviewFile(shell.currentRound.number, modelData.path)
                                        }
                                    }
                                    Action {
                                        text: "All comments (" + shell.item.comments.length + ")"
                                        quiet: true
                                        onClicked: shell.section = 0
                                    }
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 296
                                    Layout.minimumWidth: 0
                                    Layout.alignment: Qt.AlignTop
                                    spacing: 8
                                    Caption {
                                        text: shell.pending ? "Decision for round " + shell.currentRound.number : "Saved draft"
                                        font.pixelSize: 16
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    Caption {
                                        visible: shell.pending
                                        text: shell.currentRound ? "Current version · " + shell.currentRound.version : ""
                                        color: shell.muted
                                        Layout.fillWidth: true
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        visible: shell.pending
                                        implicitHeight: verification.implicitHeight + 20
                                        radius: 6
                                        color: shell.item.invalidVersion || shell.reviewStale ? "#30291d" : "#191f1c"
                                        border.color: shell.edge
                                        Caption {
                                            id: verification
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.top: parent.top
                                            anchors.margins: 10
                                            text: shell.reviewStale ? "This round changed. Your note has been saved."
                                                : shell.item.invalidVersion || "Files verified"
                                            color: shell.item.invalidVersion || shell.reviewStale ? "#eab658" : shell.mint
                                            textFormat: Text.PlainText
                                            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                        }
                                    }
                                    Caption { text: "Review note"; font.bold: true }
                                    TextArea {
                                        id: note
                                        objectName: "reviewNote"
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 74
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
                                        background: Rectangle { radius: 6; color: "#101010"; border.color: shell.edge }
                                    }
                                    Caption { visible: shell.pending; text: "Required to request changes"; color: shell.muted }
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
                                        enabled: shell.pending && !shell.reviewStale && !shell.item.invalidVersion && !shell.cardDirty && composer.input.length === 0
                                        onClicked: { if (shell.controller.decide(shell.noteRound || shell.currentRound.number, true, note.text)) note.clear() }
                                    }
                                    Action {
                                        objectName: "returnReview"
                                        Layout.fillWidth: true
                                        visible: shell.pending
                                        text: "Request changes"
                                        enabled: shell.pending && !shell.reviewStale && !shell.cardDirty && composer.input.length === 0 && note.text.trim() !== ""
                                        onClicked: { if (shell.controller.decide(shell.noteRound || shell.currentRound.number, false, note.text)) note.clear() }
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
