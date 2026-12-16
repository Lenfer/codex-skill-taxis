import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Dialogs

ApplicationWindow {
    id: window
    objectName: "ergasis"
    width: 1440
    height: 900
    minimumWidth: 810
    minimumHeight: 550
    visible: true
    title: "Ergasis"
    FontLoader { id: bodyTypeface; source: "qrc:/ergasis/GolosText.ttf" }
    FontLoader { id: monoTypeface; source: "qrc:/ergasis/JetBrainsMono.ttf" }
    font.family: bodyTypeface.status === FontLoader.Ready ? bodyTypeface.name : Qt.application.font.family
    readonly property string monoFontFamily: monoTypeface.status === FontLoader.Ready ? monoTypeface.name : font.family
    color: "#101010"
    property color panel: "#191919"
    property color surface: "#1e1e1e"
    property color edge: "#2b2b2b"
    property color textColor: "#fefefe"
    property color muted: "#b7b7b7"
    property color mint: "#7dd9d0"
    property color accent: "#ff6363"
    readonly property var tagPalette: [
        {fill: "#30291d", ink: "#eab658"}, {fill: "#1e282f", ink: "#97c9f1"},
        {fill: "#332943", ink: "#e2d5f4"}, {fill: "#311f2c", ink: "#f189bb"},
        {fill: "#1b2c24", ink: "#59d499"}
    ]
    function tagStyle(name) {
        // A tag retains the same color across columns and sorting changes.
        let hash = 0
        for (let i = 0; i < name.length; ++i)
            hash = (31 * hash + name.charCodeAt(i)) >>> 0
        return tagPalette[hash % tagPalette.length]
    }
    palette.window: panel
    palette.windowText: textColor
    palette.base: color
    palette.text: textColor
    palette.button: surface
    palette.buttonText: textColor
    palette.highlight: "#40302f"
    palette.highlightedText: textColor
    property var tones: ({backlog:"#9ba7bb", planned:"#9dc6ff", in_progress:"#f2c882",
        blocked:"#ed9698", in_review:"#c3a9fa", completed:"#a9e9cf"})
    property int viewIndex: 0
    property string activeId: ""
    property string drawerId: ""
    readonly property bool boardSplit: viewIndex === 0 && activeId === "" && drawerId !== ""
    readonly property int boardPaneWidth: width >= 1200 ? 412 : 228
    property string boardLaneId: "backlog"
    readonly property var lanes: [
        {id:"backlog",name:"Backlog"}, {id:"planned",name:"Planned"},
        {id:"in_progress",name:"In Progress"}, {id:"blocked",name:"Blocked"},
        {id:"in_review",name:"In Review"}
    ]
    onDrawerIdChanged: {
        const selected = workspace.tasks.find(task => task.id === drawerId)
        if (selected && selected.status !== "completed")
            boardLaneId = selected.status
    }
    property var afterConfirm: null
    property string confirmTitle: ""
    property bool quitConfirmed: false
    readonly property var visibleTasks: {
        const query = search.text.trim().toLocaleLowerCase()
        return workspace.tasks.filter(row => !query || [row.id, row.caption, ...row.tags, row.description]
            .some(field => field.toLocaleLowerCase().includes(query)))
    }
    readonly property int finished: workspace.tasks.filter(row => row.status === "completed").length
    readonly property int activeCount: workspace.tasks.length - finished
    readonly property bool searching: search.text.trim().length > 0
    readonly property var activeLanes: lanes.filter(lane => workspace.tasks.some(task => task.status === lane.id))
    readonly property int splitLaneCount: boardPaneWidth === 412 ? 2 : 1
    readonly property var splitLanes: {
        if (activeLanes.length !== 1 || splitLaneCount === 1)
            return activeLanes
        const index = lanes.findIndex(lane => lane.id === activeLanes[0].id)
        const first = Math.min(index, lanes.length - 2)
        return lanes.slice(first, first + 2)
    }
    readonly property int firstSplitLane: Math.max(0, Math.min(
        splitLanes.findIndex(lane => lane.id === boardLaneId), splitLanes.length - splitLaneCount))
    readonly property var timeline: {
        const groups = new Map()
        for (const row of visibleTasks) {
            const key = row.due || ""
            if (!groups.has(key))
                groups.set(key, [])
            groups.get(key).push(row)
        }
        const days = Array.from(groups.keys()).sort((a, b) => a === "" ? 1 : b === "" ? -1 : a.localeCompare(b))
        const result = []
        for (const day of days) {
            result.push({group: true, label: day ? window.dateLabel(day) : "No due date"})
            for (const row of groups.get(day))
                result.push({group: false, task: row})
        }
        return result
    }

    function dateLabel(date, compact = false) {
        return date ? Qt.locale("en_GB").toString(new Date(date + "T12:00:00"), compact ? "d MMM" : "d MMMM yyyy") : "—"
    }
    function indexOf(id) {
        for (let i = 0; i < cards.count; ++i)
            if (cards.get(i).taskId === id)
                return i
        return -1
    }
    function hasDrafts() {
        for (let i = 0; i < cards.count; ++i) {
            const item = cardViews.itemAt(i)
            if (item && item.dirty)
                return true
        }
        return false
    }
    function confirmDiscard(title, action) {
        confirmTitle = title
        afterConfirm = action
        confirm.open()
    }
    function selectView(index) {
        viewIndex = index
        activeId = ""
    }
    function showTask(id) {
        const existing = indexOf(id)
        if (existing >= 0) {
            if (cards.get(existing).pinned)
                selectTab(id)
            else if (activeId)
                pin(id)
            else {
                drawerId = id
            }
            return
        }
        const inTab = activeId !== ""
        const index = indexOf(drawerId)
        const previous = index < 0 ? null : cardViews.itemAt(index)
        const open = () => {
            const card = workspace.openCard(id)
            if (!card)
                return
            if (!inTab && drawerId)
                removeCard(drawerId)
            cards.append({taskId: id, handle: card, pinned: inTab})
            if (inTab)
                activeId = id
            else
                drawerId = id
        }
        if (!inTab && previous && previous.dirty)
            confirmDiscard("Open another task", open)
        else
            open()
    }
    function pin(id) {
        const index = indexOf(id)
        if (index < 0)
            return
        cards.setProperty(index, "pinned", true)
        if (drawerId === id)
            drawerId = ""
        activeId = id
    }
    function selectTab(id) {
        activeId = id
    }
    function removeCard(id) {
        const index = indexOf(id)
        if (index < 0)
            return
        const handle = cards.get(index).handle
        cards.remove(index)
        workspace.closeCard(handle)
        if (drawerId === id)
            drawerId = ""
        if (activeId === id)
            selectTab("")
    }
    function closeCard(id) {
        const index = indexOf(id)
        const view = index < 0 ? null : cardViews.itemAt(index)
        if (view && view.dirty)
            confirmDiscard("Close task", () => removeCard(id))
        else
            removeCard(id)
    }
    function openProject(path) {
        if (workspace.projects.some(project => project.selected && String(project.path) === String(path)))
            return
        const open = () => {
            const before = workspace.current
            if (workspace.openProject(path) && workspace.current !== before) {
                projectMenu.close()
                while (cards.count)
                    removeCard(cards.get(0).taskId)
                search.clear()
                selectView(0)
            }
        }
        if (hasDrafts())
            confirmDiscard("Switch project", open)
        else
            open()
    }
    onClosing: event => {
        if (!quitConfirmed && hasDrafts()) {
            event.accepted = false
            confirmDiscard("Quit Ergasis", () => { quitConfirmed = true; window.close() })
        }
    }

    Shortcut {
        sequences: [StandardKey.Find, "Ctrl+K"]
        onActivated: { window.selectTab(""); search.forceActiveFocus(); search.selectAll() }
    }
    Dialog {
        id: creationGuide
        anchors.centerIn: parent
        modal: true
        title: "New task"
        standardButtons: Dialog.Ok
        contentItem: Label {
            padding: 12
            text: "Ask AI in the project chat to create a task. It will appear in the backlog."
            wrapMode: Text.WordWrap
        }
        width: Math.min(390, window.width - 48)
        background: Rectangle { color: window.panel; border.color: window.edge; radius: 8 }
    }
    ListModel { id: cards }
    LinkMenu {
        id: linkMenu
        host: window
        onTaskRequested: id => window.showTask(id)
    }

    component LinkButton: ToolButton {
        id: trigger
        required property var task
        required property Item tileItem
        property bool leftSide: false
        readonly property int linkCount: leftSide ? task.parents.length + task.blocks.length
                                                  : task.children.length + task.dependsOn.length
        objectName: (leftSide ? "linksLeft-" : "linksRight-") + task.id
        visible: linkCount > 0
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Layout.preferredWidth: 14
        Layout.preferredHeight: 13
        padding: 3
        Accessible.name: (leftSide ? "Parent and tasks depending on " : "Children and dependencies of ") + task.id
        Accessible.description: linkCount + " links"
        contentItem: Image {
            source: trigger.leftSide ? "qrc:/ergasis/links-left.svg" : "qrc:/ergasis/links-right.svg"
            sourceSize: Qt.size(8, 7)
        }
        background: Rectangle {
            radius: 3
            readonly property bool highlighted: linkMenu.visible ? linkMenu.isTrigger(trigger.task.id, trigger.leftSide)
                                                                 : trigger.hovered || trigger.down || trigger.visualFocus
            color: highlighted ? "#30251b" : "transparent"
            border.color: trigger.visualFocus && !linkMenu.visible ? window.mint : "transparent"
        }
        onClicked: linkMenu.showLinks(trigger, tileItem, task, leftSide)
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
    }
    FolderDialog {
        id: projectPicker
        objectName: "projectPicker"
        title: "Open project folder"
        acceptLabel: "Open"
        rejectLabel: "Cancel"
        onAccepted: window.openProject(selectedFolder)
    }
    Dialog {
        id: confirm
        anchors.centerIn: parent
        modal: true
        title: window.confirmTitle
        footer: RowLayout {
            Item { Layout.fillWidth: true }
            Button { text: "Cancel"; onClicked: confirm.reject() }
            Button { text: "Discard changes"; onClicked: confirm.accept() }
        }
        onAccepted: {
            if (window.afterConfirm)
                window.afterConfirm()
            window.afterConfirm = null
        }
        onRejected: window.afterConfirm = null
        contentItem: Label { text: "Discard unsaved changes?"; color: window.textColor; padding: 12 }
        background: Rectangle { color: window.panel; radius: 8; border.color: window.edge }
    }

    component Label: Text {
        color: window.textColor
        font.pixelSize: 13
        font.family: window.font.family
        font.weight: Font.Normal
        verticalAlignment: Text.AlignVCenter
    }
    component Heading: Label {
        font.family: window.monoFontFamily
        font.weight: Font.DemiBold
    }
    component Action: Button {
        id: control
        property bool selected: false
        property color labelColor: selected ? window.textColor : window.muted
        implicitWidth: label.implicitWidth + 22
        implicitHeight: 35
        hoverEnabled: true
        contentItem: Label {
            id: label
            text: control.text
            horizontalAlignment: Text.AlignHCenter
            font.weight: control.selected ? Font.DemiBold : Font.Medium
            color: control.labelColor
        }
        background: Rectangle {
            radius: 6
            color: control.hovered || control.selected ? window.surface : "transparent"
            border.color: control.activeFocus ? window.mint : "transparent"
            Rectangle {
                width: parent.width; height: 2; anchors.bottom: parent.bottom
                color: control.selected ? window.mint : "transparent"
            }
        }
    }
    component NewTask: Button {
        id: newTask
        property bool primary: false
        text: primary ? "+  Create first task" : "New task"
        implicitWidth: label.implicitWidth + 24
        implicitHeight: 36
        Accessible.name: "How to create a task with AI in the project chat"
        onClicked: creationGuide.open()
        contentItem: Label {
            id: label
            text: newTask.text
            horizontalAlignment: window.boardSplit && !newTask.primary ? Text.AlignLeft : Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            leftPadding: newTask.primary ? 0 : window.boardSplit ? 22 : 20
            Image {
                visible: !newTask.primary
                source: "qrc:/ergasis/review-plus.svg"
                x: window.boardSplit ? 2 : Math.round((parent.width - parent.contentWidth) / 2) - 10
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: 1
            }
            color: newTask.primary ? "#171717" : window.textColor
            font.weight: newTask.primary ? Font.DemiBold : Font.Medium
        }
        background: Rectangle {
            radius: 7
            color: newTask.primary ? window.accent : newTask.hovered ? "#292929" : window.surface
            border.color: newTask.activeFocus ? window.mint : newTask.primary ? window.accent : window.edge
        }
    }
    component Unread: Rectangle {
        id: unreadDot
        property bool unread: false
        width: 8; height: 8; radius: 4
        visible: unread
        color: "#83e6a9"
        SequentialAnimation on opacity {
            loops: Animation.Infinite
            running: unread && visible && !workspace.reducedMotion
            NumberAnimation { from: 1; to: 0.55; duration: 950; easing.type: Easing.InOutSine }
            NumberAnimation { from: 0.55; to: 1; duration: 950; easing.type: Easing.InOutSine }
            onStopped: unreadDot.opacity = 1
        }
    }
    component TaskRow: ItemDelegate {
        id: row
        required property var task
        property bool showDate: true
        height: 46
        onClicked: window.showTask(task.id)
        background: Rectangle {
            color: row.hovered || row.activeFocus ? "#283344" : window.panel
            Rectangle { color: window.edge; anchors.bottom: parent.bottom; width: parent.width; height: 1 }
        }
        contentItem: RowLayout {
            spacing: 12
            Label { text: row.task.id; color: window.muted; Layout.preferredWidth: 78 }
            Label { text: row.task.caption; Layout.fillWidth: true; elide: Text.ElideRight }
            Unread { unread: row.task.unread }
            Label {
                text: row.task.statusLabel
                color: window.tones[row.task.status] || window.muted
                Layout.preferredWidth: 125
            }
            Label {
                visible: row.showDate; text: window.dateLabel(row.task.due)
                color: window.muted; Layout.preferredWidth: 150
            }
        }
    }

    header: Rectangle {
        height: 64; color: window.panel
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: window.edge }
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 15; anchors.rightMargin: 23; spacing: 10
            ToolButton {
                id: brand
                objectName: "brandButton"
                text: "Ergasis"
                Accessible.name: text
                leftPadding: 4; rightPadding: 8
                implicitWidth: 138 + leftPadding + rightPadding
                implicitHeight: 38 + topPadding + bottomPadding
                contentItem: Image {
                    objectName: "brandImage"
                    source: Screen.devicePixelRatio === 1 ? "qrc:/ergasis/brand-1x.png" : "qrc:/ergasis/brand.png"
                    sourceSize: Qt.size(138 * Screen.devicePixelRatio, 38 * Screen.devicePixelRatio)
                    fillMode: Image.PreserveAspectFit
                }
                background: Rectangle {
                    radius: 6
                    color: brand.hovered || brand.activeFocus ? window.surface : "transparent"
                }
                Rectangle {
                    x: parent.width + 1
                    anchors.verticalCenter: parent.verticalCenter
                    width: 1; height: 26
                    color: window.edge
                }
                onClicked: window.selectTab("")
            }

            Action {
                id: projectButton
                labelColor: window.textColor
                Layout.topMargin: 2
                objectName: "projectMenuButton"
                text: workspace.projects.find(project => project.selected)?.name || "Projects"
                leftPadding: 11
                rightPadding: 6
                implicitWidth: Math.ceil(projectName.implicitWidth) + leftPadding + rightPadding
                Layout.maximumWidth: Math.max(120, window.width / 4)
                contentItem: Label {
                    id: projectName
                    text: projectButton.text
                    font.weight: Font.Medium
                    rightPadding: 18
                    elide: Text.ElideRight
                    Image {
                        source: "qrc:/ergasis/review-down.svg"
                        anchors.verticalCenterOffset: -1
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                Accessible.name: "Connected projects"
                onClicked: if (projectMenu.opened) projectMenu.close(); else projectMenu.open()
                Popup {
                    id: projectMenu
                    x: 0; y: projectButton.height + 8
                    width: Math.min(510, window.width - projectButton.x - 30)
                    padding: 14
                    background: Rectangle { color: window.panel; border.color: window.edge; radius: 8 }
                    contentItem: ColumnLayout {
                        spacing: 8
                        Heading { objectName: "projectsHeading"; text: "Projects"; font.pixelSize: 17 }
                        ListView {
                            id: projectFolders
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(contentHeight, 400)
                            clip: true
                            spacing: 4
                            model: workspace.projects
                            ScrollBar.vertical: ScrollBar {}
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: folderRow.implicitHeight + 12
                                radius: 6
                                color: modelData.selected ? "#232323" : "transparent"
                                RowLayout {
                                    id: folderRow
                                    anchors.left: parent.left; anchors.right: parent.right
                                    anchors.top: parent.top; anchors.margins: 6
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        spacing: 0
                                        Action {
                                            text: modelData.name + (modelData.selected ? "  ✓" : "")
                                            Layout.fillWidth: true
                                            onClicked: window.openProject(modelData.path)
                                        }
                                        Label {
                                            text: decodeURI(String(modelData.path)).replace(/^file:\/\//, "")
                                            Layout.fillWidth: true
                                            elide: Text.ElideMiddle
                                            color: window.muted
                                            textFormat: Text.PlainText
                                        }
                                        Label {
                                            visible: !!modelData.error
                                            text: modelData.error || ""
                                            Layout.fillWidth: true
                                            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                            textFormat: Text.PlainText
                                            color: "#eab658"
                                        }
                                    }
                                    Action {
                                        visible: !modelData.selected
                                        text: "Disconnect"
                                        onClicked: workspace.disconnectProject(modelData.path)
                                    }
                                }
                            }
                        }
                        Action {
                            text: "Connect folder…"
                            onClicked: projectPicker.open()
                        }
                    }
                }
            }
            Action {
                text: "Project board"
                Layout.topMargin: 2
                Accessible.name: "Back to project board"
                onClicked: window.selectView(0)
            }
            ListView {
                Layout.fillHeight: true; Layout.fillWidth: true
                orientation: ListView.Horizontal
                model: cards
                clip: true; spacing: 4
                delegate: Rectangle {
                    id: tab
                    required property string taskId
                    required property var handle
                    required property bool pinned
                    width: pinned ? 120 : 0
                    visible: pinned
                    height: 42
                    color: window.activeId === taskId ? window.surface : "transparent"
                    radius: 5
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 8
                        Action {
                            Layout.fillWidth: true
                            text: tab.taskId
                            selected: window.activeId === tab.taskId
                            onClicked: window.selectTab(tab.taskId)
                            ToolTip.visible: hovered
                            ToolTip.text: tab.handle ? tab.handle.card.caption : ""
                        }
                        ToolButton {
                            id: closeTab
                            Layout.preferredWidth: 27
                            Layout.preferredHeight: 27
                            icon.source: "qrc:/ergasis/close-tab.svg"; icon.color: window.muted
                            background: Rectangle {
                                radius: 5
                                color: closeTab.hovered || closeTab.activeFocus ? "#354055" : "transparent"
                            }
                            Accessible.name: "Close tab " + tab.taskId
                            onClicked: window.closeCard(tab.taskId)
                        }
                    }
                }
            }
            TextField {
                id: search
                objectName: "search"
                Layout.preferredWidth: Math.min(314, window.width * 0.31)
                font.pixelSize: 12
                placeholderText: "Search project"
                topPadding: 7; bottomPadding: 5
                Accessible.name: "Search project, including completed tasks"
                leftPadding: 34
                rightPadding: 45
                implicitHeight: 36
                Image {
                    source: "qrc:/ergasis/review-search.svg"
                    x: 11
                    anchors.verticalCenter: parent.verticalCenter
                }
                Label { anchors.right: parent.right; anchors.rightMargin: 9; anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: 1; visible: !search.text; text: Qt.platform.os === "osx" ? "⌘ K" : "Ctrl K"; color: window.muted; font.pixelSize: 11 }
                onTextEdited: if (window.activeId) window.selectTab("")
                Keys.onEscapePressed: clear()
                color: window.textColor
                placeholderTextColor: window.muted
                selectByMouse: true
                background: Rectangle { color: window.color; radius: 6; border.color: search.activeFocus ? window.mint : window.edge }
            }
        }
    }

    Rectangle {
        id: sidebar
        objectName: "sidebar"
        width: window.boardSplit ? 0 : 184
        visible: !window.boardSplit
        anchors.top: parent.top; anchors.bottom: parent.bottom
        color: window.panel
        Rectangle { anchors.right: parent.right; height: parent.height; width: 1; color: window.edge }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 10; spacing: 9
            ListView {
                Layout.fillWidth: true; Layout.fillHeight: true
                model: workspace.projects; spacing: 5; clip: true
                delegate: ItemDelegate {
                    id: projectEntry
                    required property var modelData
                    width: ListView.view.width; height: 43
                    onClicked: window.openProject(modelData.path)
                    background: Rectangle {
                        radius: 7
                        color: projectEntry.hovered || projectEntry.modelData.selected
                            ? "#293746" : "transparent"
                    }
                    contentItem: RowLayout {
                        spacing: 8
                        Rectangle {
                            width: 25; height: 25; radius: 13
                            color: String(projectEntry.modelData.icon) ? "#bcd5d1" : "#32495c"
                            Image {
                                anchors.fill: parent; anchors.margins: 4
                                source: projectEntry.modelData.icon
                                fillMode: Image.PreserveAspectFit
                            }
                            Label {
                                anchors.centerIn: parent
                                visible: !String(projectEntry.modelData.icon)
                                text: projectEntry.modelData.avatar
                                font.pixelSize: 10; font.bold: true
                            }
                        }
                        Label { text: projectEntry.modelData.name; Layout.fillWidth: true; elide: Text.ElideRight }
                    }
                }
            }
            Action { text: "+ Add project"; Layout.fillWidth: true; onClicked: projectPicker.open() }
            Label { text: "Completed  " + window.finished + "/" + workspace.tasks.length; color: window.muted; leftPadding: 7 }
        }
    }

    Item {
        id: surface
        objectName: "surface"
        anchors { left: sidebar.right; right: parent.right; top: parent.top; bottom: parent.bottom }
        anchors.rightMargin: window.boardSplit ? window.contentItem.width - window.boardPaneWidth : 0
        visible: window.activeId === ""
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            anchors.leftMargin: window.boardSplit ? window.splitLaneCount === 2 ? 16 : 21 : 14
            anchors.rightMargin: window.boardSplit ? window.splitLaneCount === 2 ? 15 : 23 : 14
            anchors.topMargin: window.boardSplit ? 21 : 14
            anchors.bottomMargin: window.boardSplit ? 23 : 14
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                visible: !window.boardSplit
                Repeater {
                    model: ["Board", "Table", "Timeline"]
                    Action {
                        required property int index
                        required property string modelData
                        objectName: ["boardButton","tableButton","timelineButton"][index]
                        text: modelData; selected: index === window.viewIndex
                        onClicked: window.selectView(index)
                    }
                }
                Item { Layout.fillWidth: true }
            }
            Label {
                visible: workspace.message !== ""
                Layout.fillWidth: true; color: "#f0cc9a"
                text: workspace.message; wrapMode: Text.Wrap
            }
            Loader {
                id: surfaceView
                objectName: "surfaceView"
                Layout.fillHeight: true; Layout.fillWidth: true
                sourceComponent: window.viewIndex === 0 ? boardView : window.viewIndex === 1 ? tableView : timelineView
            }
        }
    }

    Component {
        id: boardView
        ColumnLayout {
            id: board
            objectName: "board"
            readonly property bool wideSplit: window.boardSplit && window.splitLaneCount === 2
            readonly property bool narrowSplit: window.boardSplit && !wideSplit
            spacing: 10
            GridLayout {
                columns: 6
                rowSpacing: 10
                Layout.fillWidth: true
                Heading { Layout.leftMargin: board.wideSplit ? 2 : 0; objectName: "boardHeading"; text: window.searching ? "Search" : "Board"; font.pixelSize: 20 }
                Label {
                    Layout.topMargin: window.boardSplit ? 2 : 0
                    Layout.minimumWidth: 0
                    elide: Text.ElideRight
                    text: window.searching ? "Results: " + window.visibleTasks.length : window.activeCount + " active"
                    color: window.muted; font.pixelSize: 11
                }
                Item { Layout.fillWidth: true }
                ToolButton {
                    id: readAll
                    objectName: "markAllAsRead"
                    Layout.row: board.narrowSplit ? 1 : 0
                    Layout.column: board.narrowSplit ? 0 : 3
                    Layout.columnSpan: board.narrowSplit ? 6 : 1
                    Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter
                    Layout.preferredWidth: 116
                    Layout.preferredHeight: 28
                    Layout.leftMargin: board.narrowSplit ? -1 : 0
                    Layout.topMargin: board.wideSplit ? 1 : 0
                    Layout.rightMargin: board.wideSplit ? 8 : 0
                    visible: !window.searching && workspace.current !== ""
                    enabled: workspace.tasks.some(task => task.status !== "completed" && task.unread)
                    text: "Mark all as read"
                    Accessible.name: text
                    Accessible.description: "Mark changes in all columns of this project as read"
                    focusPolicy: Qt.StrongFocus
                    activeFocusOnTab: true
                    hoverEnabled: true
                    padding: 0
                    contentItem: Label {
                        text: readAll.text
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        color: !readAll.enabled ? "#858585" : readAll.hovered && !readAll.down ? "#a9e9df" : window.mint
                    }
                    background: Rectangle {
                        radius: 5
                        color: !readAll.enabled ? window.panel : readAll.down ? "#16302e" : readAll.hovered ? "#233937" : window.surface
                        border.color: readAll.visualFocus ? window.mint : "transparent"
                    }
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                    onClicked: workspace.markBoardChangesRead()
                }
                Repeater {
                    model: window.boardSplit && !window.searching ? [-1, 1] : []
                    ToolButton {
                        id: laneArrow
                        required property int modelData
                        Layout.row: 0
                        Layout.column: modelData < 0 ? 4 : 5
                        background: Rectangle { radius: 4; color: laneArrow.hovered ? window.surface : "transparent"; border.color: laneArrow.activeFocus ? window.mint : "transparent" }
                        objectName: modelData < 0 ? "previousBoardLane" : "nextBoardLane"
                        contentItem: Item {
                            implicitWidth: 16; implicitHeight: 16
                            Image {
                                anchors.centerIn: parent
                                anchors.verticalCenterOffset: 1
                                source: laneArrow.modelData < 0 ? "qrc:/ergasis/review-left.svg" : "qrc:/ergasis/review-right.svg"
                            }
                        }
                        Layout.preferredHeight: 27
                        Layout.rightMargin: modelData < 0 ? -4 : board.wideSplit ? -3 : -11
                        Accessible.name: modelData < 0 ? "Previous column" : "Next column"
                        Layout.preferredWidth: 24
                        enabled: modelData < 0 ? window.firstSplitLane > 0
                                               : window.firstSplitLane + window.splitLaneCount < window.splitLanes.length
                        onClicked: window.boardLaneId = window.splitLanes[window.firstSplitLane + modelData].id
                    }
                }
            }
            Flow {
                visible: window.boardSplit && !window.searching && window.activeCount > 0
                Layout.fillWidth: true
                Layout.preferredHeight: implicitHeight
                Layout.leftMargin: board.wideSplit ? 2 : 0
                Layout.bottomMargin: board.wideSplit ? 11 : 5
                spacing: 6
                Repeater {
                    model: window.activeLanes
                    ToolButton {
                        id: laneCount
                        required property var modelData
                        background: Rectangle { radius: 4; color: laneCount.hovered ? window.surface : "transparent"; border.color: laneCount.activeFocus ? window.mint : "transparent" }
                        text: modelData.name + "  " + workspace.tasks.filter(row => row.status === modelData.id).length
                        font.pixelSize: 11
                        palette.buttonText: window.muted
                        topPadding: 4; bottomPadding: 2
                        padding: 3
                        onClicked: window.boardLaneId = modelData.id
                    }
                }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: window.edge }
            ListView {
                id: matches
                visible: window.searching
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                model: window.searching ? window.visibleTasks : []
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    id: hit
                    required property var modelData
                    objectName: "boardSearchTask-" + modelData.id
                    width: matches.width
                    height: hitText.implicitHeight + 18
                    onClicked: window.showTask(modelData.id)
                    contentItem: ColumnLayout {
                        id: hitText
                        Label { text: hit.modelData.id + " · " + hit.modelData.statusLabel; color: window.muted; font.pixelSize: 11 }
                        Label { text: hit.modelData.caption; Layout.fillWidth: true; wrapMode: Text.WrapAtWordBoundaryOrAnywhere }
                    }
                }
                Label { anchors.centerIn: parent; visible: !matches.count; text: "No tasks found"; color: window.muted }
            }
            Item {
                Layout.fillWidth: true; Layout.fillHeight: true
                visible: !window.searching && !window.activeCount
                ColumnLayout {
                    anchors.centerIn: parent; width: Math.min(parent.width, 390); spacing: 12
                    Label {
                        Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap; font.bold: true; font.pixelSize: 19
                        text: !workspace.current ? "Connect a project" : window.finished ? "All tasks completed" : "No tasks in this project yet"
                    }
                    Label {
                        visible: !!workspace.current; Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap; color: window.muted
                        text: window.finished ? "You can find completed tasks using Search." : "The first task will appear in the project backlog."
                    }
                    NewTask { objectName: "firstTaskGuide"; visible: !!workspace.current; primary: true; Layout.alignment: Qt.AlignHCenter; text: window.finished ? "+  New task" : "+  Create first task" }
                    Action { visible: !workspace.current; Layout.alignment: Qt.AlignHCenter; text: "Connect folder…"; onClicked: projectPicker.open() }
                }
            }
            Flickable {
                id: columns
                visible: !window.searching && window.activeCount > 0
                Layout.fillWidth: true; Layout.fillHeight: true
                Layout.topMargin: board.wideSplit ? -1 : 0
                contentWidth: window.boardSplit ? width : Math.max(width, 905)
                contentHeight: height
                clip: true; flickableDirection: Flickable.HorizontalFlick
                ScrollBar.horizontal: ScrollBar { policy: window.boardSplit ? ScrollBar.AlwaysOff : ScrollBar.AsNeeded }
                onContentWidthChanged: if (window.boardSplit) contentX = 0
                RowLayout {
                    width: columns.contentWidth; height: columns.height; spacing: window.boardSplit ? 13 : 12
                    Repeater {
                        model: window.boardSplit
                            ? window.splitLanes.slice(window.firstSplitLane, window.firstSplitLane + window.splitLaneCount)
                            : window.lanes
                        ColumnLayout {
                            id: lane
                            required property var modelData
                            required property int index
                            readonly property bool insetFirstLane: board.wideSplit && index === 0
                            readonly property var rows: window.visibleTasks.filter(task => task.status === modelData.id)
                            Layout.fillHeight: true; Layout.fillWidth: true; Layout.preferredWidth: 170
                            spacing: window.boardSplit ? 14 : 7
                            RowLayout {
                                Layout.fillWidth: true
                                Label { Layout.leftMargin: lane.insetFirstLane ? 2 : 0; text: lane.modelData.name; font.weight: Font.Medium; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                Label {
                                    text: lane.rows.length
                                    color: window.muted; font.pixelSize: 11
                                    transform: Translate {
                                        x: lane.insetFirstLane ? 2 : 0
                                        y: window.boardSplit ? 1 : 0
                                    }
                                }
                            }
                            ListView {
                                id: cardsInLane
                                Layout.topMargin: board.wideSplit ? 16 : window.boardSplit ? 14 : 0
                                objectName: "boardLane-" + lane.modelData.id
                                Layout.fillWidth: true; Layout.fillHeight: true
                                clip: true; spacing: window.boardSplit ? 12 : 8; model: lane.rows
                                ScrollBar.vertical: ScrollBar {}
                                delegate: ItemDelegate {
                                    id: tile
                                    required property int index
                                    required property var modelData
                                    objectName: "boardTask-" + modelData.id
                                    width: cardsInLane.width
                                    height: window.boardSplit
                                        ? Math.max(tileBody.implicitHeight + 24, window.drawerId === tile.modelData.id ? 192 : 154)
                                        : tileBody.implicitHeight + 24
                                    padding: 12
                                    leftPadding: lane.insetFirstLane ? 14 : 12
                                    topPadding: board.wideSplit ? 10 : 12
                                    Accessible.name: modelData.id + " " + modelData.caption
                                    ToolTip.visible: hovered && !linkMenu.visible && (caption.truncated || tileId.truncated)
                                    ToolTip.delay: 600
                                    ToolTip.text: [tileId.truncated ? modelData.id : "", modelData.caption, modelData.tags.join(" · ")].filter(Boolean).join("\n")
                                    onClicked: window.showTask(modelData.id)
                                    Keys.onReturnPressed: window.showTask(modelData.id)
                                    Keys.onEnterPressed: window.showTask(modelData.id)
                                    function focusRow(target) {
                                        cardsInLane.currentIndex = Math.max(0, Math.min(cardsInLane.count - 1, target))
                                        cardsInLane.positionViewAtIndex(cardsInLane.currentIndex, ListView.Contain)
                                        if (cardsInLane.currentItem)
                                            cardsInLane.currentItem.forceActiveFocus()
                                    }
                                    Keys.onUpPressed: focusRow(index - 1)
                                    Keys.onDownPressed: focusRow(index + 1)
                                    background: Rectangle {
                                        radius: window.boardSplit ? 10 : 8; color: window.drawerId === tile.modelData.id ? "#211d1c" : tile.hovered ? "#242424" : window.panel
                                        border.color: tile.activeFocus ? window.mint : window.drawerId === tile.modelData.id ? "#b44e4d" : window.edge
                                    }
                                    contentItem: ColumnLayout {
                                        id: tileBody
                                        spacing: window.boardSplit ? 8 : 7
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Layout.minimumWidth: (leftLinks.visible ? 16 : 0) + (rightLinks.visible ? 16 : 0)
                                                                 + Math.min(46, tileId.implicitWidth)
                                            Layout.leftMargin: leftLinks.visible ? 22 - tile.leftPadding : 0
                                            spacing: 2
                                            LinkButton { id: leftLinks; task: tile.modelData; tileItem: tile; leftSide: true }
                                            Label {
                                                id: tileId
                                                objectName: "tileId-" + tile.modelData.id
                                                text: tile.modelData.id
                                                color: window.muted
                                                font.family: window.monoFontFamily
                                                font.pixelSize: 11
                                                elide: Text.ElideMiddle
                                                Layout.minimumWidth: Math.min(46, implicitWidth)
                                                Layout.fillWidth: true
                                                Layout.maximumWidth: implicitWidth
                                            }
                                            LinkButton { id: rightLinks; task: tile.modelData; tileItem: tile }
                                            Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
                                        }
                                        Label {
                                            id: caption
                                            Layout.topMargin: window.boardSplit ? 5 : 0
                                            Layout.rightMargin: window.boardSplit ? 24 : 0
                                            lineHeight: window.boardSplit ? 1.12 : 1
                                            Layout.fillWidth: true; text: tile.modelData.caption; wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                            maximumLineCount: 3; elide: Text.ElideRight; font.weight: Font.Medium
                                        }
                                        Label {
                                            Layout.fillWidth: true; visible: text.length > 0
                                            Layout.topMargin: window.boardSplit ? 0 : 5
                                            color: window.drawerId === tile.modelData.id ? "#eab658" : window.muted
                                            font.pixelSize: 11
                                            text: [tile.modelData.due ? window.dateLabel(tile.modelData.due, window.boardSplit) : "",
                                                   ({normal:"Normal", high:"High", low:"Low"})[tile.modelData.level] || tile.modelData.level].filter(Boolean).join(" · ")
                                            elide: Text.ElideRight
                                        }
                                        Label {
                                            visible: !!tile.modelData.blockReason; text: tile.modelData.blockReason || ""
                                            Layout.fillWidth: true; wrapMode: Text.WrapAtWordBoundaryOrAnywhere; color: "#efbc72"; font.pixelSize: 11
                                        }
                                        Flow {
                                            id: tileTags
                                            objectName: "tileTags-" + tile.modelData.id
                                            visible: tile.modelData.tags.length > 0
                                            Layout.fillWidth: true
                                            Layout.topMargin: 5
                                            Layout.minimumWidth: 0
                                            Layout.preferredWidth: 0
                                            spacing: 6
                                            Repeater {
                                                model: tile.modelData.tags
                                                delegate: Label {
                                                    required property string modelData
                                                    required property int index
                                                    readonly property var colors: window.tagStyle(modelData)
                                                    objectName: "tileTag-" + tile.modelData.id + "-" + index
                                                    width: Math.min(implicitWidth, tileTags.width)
                                                    text: modelData
                                                    textFormat: Text.PlainText
                                                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                                    horizontalAlignment: Text.AlignHCenter
                                                    verticalAlignment: Text.AlignVCenter
                                                    font.pixelSize: 10
                                                    font.weight: Font.DemiBold
                                                    leftPadding: 8
                                                    rightPadding: 8
                                                    topPadding: 6
                                                    bottomPadding: 6
                                                    color: colors.ink
                                                    Rectangle {
                                                        anchors.fill: parent
                                                        z: -1
                                                        color: parent.colors.fill
                                                        radius: 6
                                                    }
                                                }
                                            }
                                        }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Layout.topMargin: tileTags.visible ? 10 : 4
                                            spacing: 5
                                            Image {
                                                objectName: "tileFileIcon-" + tile.modelData.id
                                                source: "qrc:/ergasis/review-file.svg"
                                                Accessible.ignored: true
                                            }
                                            Label {
                                                objectName: "tileFiles-" + tile.modelData.id
                                                text: tile.modelData.attachments
                                                Accessible.name: "Files " + text
                                                color: window.muted; font.pixelSize: 11
                                            }
                                            Image {
                                                objectName: "tileCommentIcon-" + tile.modelData.id
                                                source: "qrc:/ergasis/review-comments.svg"
                                                Layout.leftMargin: 12
                                                Accessible.ignored: true
                                            }
                                            Label {
                                                objectName: "tileComments-" + tile.modelData.id
                                                text: tile.modelData.comments
                                                Accessible.name: "Comments " + text
                                                color: window.muted; font.pixelSize: 11
                                            }
                                            Item { Layout.fillWidth: true }
                                        }
                                        Item { visible: window.boardSplit; Layout.fillHeight: true }
                                        Rectangle {
                                            visible: window.boardSplit && window.drawerId === tile.modelData.id
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: 1
                                            Layout.bottomMargin: board.wideSplit ? -1 : 1
                                            color: window.edge
                                        }
                                        RowLayout {
                                            visible: tile.modelData.unread || window.drawerId === tile.modelData.id
                                            Layout.bottomMargin: board.wideSplit ? 8 : window.boardSplit ? 6 : 0
                                            spacing: window.boardSplit ? 4 : 5
                                            Image {
                                                visible: window.boardSplit && tile.modelData.unread
                                                source: "qrc:/ergasis/review-clock.svg"
                                                transform: Translate { x: 1; y: -1 }
                                            }
                                            Unread { unread: !window.boardSplit && tile.modelData.unread }
                                            Label {
                                                text: tile.modelData.unread ? (tile.modelData.changeCount ? "New events: " + tile.modelData.changeCount : "Unseen changes") : "✓  Up to date"
                                                color: window.boardSplit && tile.modelData.unread ? window.accent : window.mint
                                                font.pixelSize: 11
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            NewTask {
                objectName: "newTaskGuide"
                visible: !window.searching && window.activeCount > 0
                Layout.alignment: Qt.AlignRight
                Layout.preferredWidth: Math.min(board.width, 184)
            }
        }
    }
    Component {
        id: tableView
        ColumnLayout {
            objectName: "table"
            spacing: 0
            RowLayout {
                Layout.fillWidth: true; Layout.preferredHeight: 32; spacing: 12
                Label { text: "ID"; Layout.preferredWidth: 78; leftPadding: 10; color: window.muted }
                Label { text: "Task"; Layout.fillWidth: true; color: window.muted }
                Label { text: "Status"; Layout.preferredWidth: 125; color: window.muted }
                Label { text: "Due date"; Layout.preferredWidth: 163; color: window.muted }
            }
            ListView {
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true; model: window.visibleTasks
                ScrollBar.vertical: ScrollBar {}
                delegate: TaskRow {
                    required property var modelData
                    objectName: "tableTask-" + modelData.id
                    width: ListView.view.width; task: modelData
                }
            }
        }
    }
    Component {
        id: timelineView
        ListView {
            objectName: "timeline"
            model: window.timeline; spacing: 3; clip: true
            ScrollBar.vertical: ScrollBar {}
            delegate: Loader {
                id: entry
                required property var modelData
                width: ListView.view.width
                sourceComponent: modelData.group ? dateHeading : timelineTask
                Component {
                    id: dateHeading
                    Label {
                        height: 36; text: "●   " + entry.modelData.label
                        leftPadding: 10; color: window.mint; font.bold: true
                    }
                }
                Component {
                    id: timelineTask
                    TaskRow {
                        objectName: "timelineTask-" + entry.modelData.task.id
                        task: entry.modelData.task; showDate: false
                    }
                }
            }
        }
    }

    Repeater {
        id: cardViews
        model: cards
        delegate: Card {
            id: cardView
            required property string taskId
            required property var handle
            required pinned
            objectName: "card-" + taskId
            controller: handle
            bodyFontFamily: window.font.family
            monoFontFamily: window.monoFontFamily
            onChangesRequested: eventIds => workspace.markChangesRead(taskId, eventIds)
            Component.onCompleted: waitingChanges = workspace.taskChanges(taskId)
            Connections {
                target: workspace
                function onChanged() { cardView.waitingChanges = workspace.taskChanges(cardView.taskId) }
            }
            visible: pinned ? window.activeId === taskId : window.activeId === "" && window.drawerId === taskId
            readonly property bool split: window.boardSplit && !pinned && !full
            embedded: split
            x: split ? window.boardPaneWidth : pinned || full ? (window.contentItem.width - width) / 2 : window.contentItem.width - width - 12
            y: split ? 0 : pinned || full ? 13 : 53
            width: split ? window.contentItem.width - window.boardPaneWidth
                         : Math.min(window.contentItem.width - 24, full ? 1130 : pinned ? 864 : 620)
            height: window.contentItem.height - y - (split ? 0 : 12)
            onPinRequested: window.pin(taskId)
            onCloseRequested: window.closeCard(taskId)
            onTaskRemoved: window.removeCard(taskId)
            onTaskRequested: id => window.showTask(id)
        }
    }
}
