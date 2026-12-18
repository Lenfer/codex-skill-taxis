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
    property var openedProjectMenu: null
    readonly property bool projectMenuVisible: !!openedProjectMenu && openedProjectMenu.visible
    property string drawerId: ""
    readonly property bool boardSplit: viewIndex === 0 && activeId === "" && drawerId !== ""
    readonly property int boardPaneWidth: width >= 1200 ? 412 : 228
    property string boardLaneId: "backlog"
    // Read a detached task snapshot on Workspace.changed rather than recomputing
    // a QML reference sequence for every indexed row.
    readonly property var taskRows: workspace.tasksForProject(workspace.current)
    property var boardScrollAnchors: ({})
    Connections {
        target: workspace
        function onChanged() {
            const current = String(workspace.current)
            if (planning && planning.dragging && planning.projectPath !== current)
                planning.cancel(false)
            // This signal handler can run before taskRows reevaluates.
            const occupied = new Set(workspace.tasksForProject(workspace.current).map(task => task.status))
            for (const key in window.boardScrollAnchors) {
                const [project, status] = JSON.parse(key)
                if (project === current && !occupied.has(status))
                    delete window.boardScrollAnchors[key]
            }
        }
    }
    readonly property var lanes: [
        {id:"backlog",name:"Backlog"}, {id:"planned",name:"Planned"},
        {id:"in_progress",name:"In Progress"}, {id:"blocked",name:"Blocked"},
        {id:"in_review",name:"In Review"}
    ]
    onDrawerIdChanged: {
        const selected = window.taskRows.find(task => task.id === drawerId)
        if (selected && selected.status !== "completed")
            boardLaneId = selected.status
    }
    property var afterConfirm: null
    property string confirmTitle: ""
    property bool quitConfirmed: false
    readonly property var visibleTasks: {
        const query = search.text.trim().toLocaleLowerCase()
        return window.taskRows.filter(row => !query || [row.id, row.caption, ...row.tags, row.description]
            .some(field => field.toLocaleLowerCase().includes(query)))
    }
    readonly property int finished: window.taskRows.filter(row => row.status === "completed").length
    readonly property int activeCount: window.taskRows.length - finished
    readonly property bool searching: search.text.trim().length > 0
    readonly property var activeLanes: lanes.filter(lane => window.taskRows.some(task => task.status === lane.id))
    readonly property int splitLaneCount: boardPaneWidth === 412 ? 2 : 1
    readonly property var splitLanes: {
        if (planning.dragging && boardSplit && splitLaneCount === 2)
            return lanes.slice(0, 2)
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
        return date ? date.split("-").reverse().join(".") : "—"
    }
    function indexOf(id) {
        for (let i = 0; i < cards.count; ++i)
            if (cards.get(i).taskId === id)
                return i
        return -1
    }
    function flushCards(resume) {
        for (let i = 0; i < cards.count; ++i) {
            const view = cardViews.itemAt(i)
            if (view && (view.deferComposition(resume) || !view.flush())) return false
        }
        return true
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
        if (!flushCards(() => selectView(index))) return
        viewIndex = index
        activeId = ""
    }
    function showTask(id) { openTask(id, false) }
    function focusBoard() {
        if (viewIndex === 0 && surfaceView.item)
            surfaceView.item.focusHeading()
    }

    BoardPlanningDrag {
        id: planning
        anchors.fill: parent
        workspaceModel: workspace
        hostWindow: window
        plannedLane: surfaceView.item && window.viewIndex === 0 ? surfaceView.item.plannedLane : null
        viewport: surfaceView.item && window.viewIndex === 0 ? surfaceView.item.planningViewport : null
    }
    function openTask(id, disclose) {
        if (!flushCards(() => openTask(id, disclose))) return
        const projectPath = workspace.current
        const reveal = () => {
            if (workspace.current !== projectPath) return
            const view = cardViews.itemAt(indexOf(id))
            if (view && view.visible && view.waitingChanges.length)
                view.showChanges()
        }
        const existing = indexOf(id)
        if (existing >= 0) {
            if (cards.get(existing).pinned)
                selectTab(id)
            else if (activeId)
                pin(id)
            else {
                drawerId = id
            }
            if (disclose) Qt.callLater(reveal)
            return
        }
        const inTab = activeId !== ""
        const index = indexOf(drawerId)
        const previous = index < 0 ? null : cardViews.itemAt(index)
        const open = () => {
            if (workspace.current !== projectPath) return
            const card = workspace.openCard(id)
            if (!card)
                return
            if (!inTab && drawerId)
                removeCard(drawerId)
            cards.append({taskId: id, handle: card, pinned: inTab, projectPath: workspace.current})
            if (inTab)
                activeId = id
            else
                drawerId = id
            if (disclose) Qt.callLater(reveal)
        }
        if (!inTab && previous && previous.dirty)
            confirmDiscard("Open another task", open)
        else
            open()
    }
    function pin(id) {
        if (!flushCards(() => pin(id))) return
        const index = indexOf(id)
        if (index < 0)
            return
        cards.setProperty(index, "pinned", true)
        if (drawerId === id)
            drawerId = ""
        activeId = id
    }
    function selectTab(id) {
        if (!flushCards(() => selectTab(id))) return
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
        if (!flushCards(() => closeCard(id))) return
        const index = indexOf(id)
        const view = index < 0 ? null : cardViews.itemAt(index)
        if (view && view.dirty)
            confirmDiscard("Close task", () => removeCard(id))
        else
            removeCard(id)
    }
    property var removalErrors: ({})
    function clearRemovalError(path) {
        const updated = Object.assign({}, removalErrors)
        delete updated[String(path)]
        removalErrors = updated
    }
    property var pendingRemoveComposition: null
    Timer {
        id: removalCompositionTimer
        interval: 50; repeat: true
        onTriggered: {
            const attempt = window.pendingRemoveComposition
            if (!attempt || !window.targetStillValid() || attempt.path !== String(removal.path)) {
                stop(); window.pendingRemoveComposition = null
                return
            }
            const view = cardViews.itemAt(window.indexOf(attempt.taskId))
            if (!view || view.projectPath !== workspace.current) {
                stop(); window.pendingRemoveComposition = null
                window.failRemove(null, "Editing context changed. Confirm removal again.")
                return
            }
            if (!view.composing) {
                stop(); window.pendingRemoveComposition = null
                window.continueRemove()
            } else if (Date.now() >= attempt.deadline) {
                stop(); window.pendingRemoveComposition = null
                window.failRemove(view, "Finish input and confirm removal again.")
            } else Qt.inputMethod.commit()
        }
    }
    function requestRemove(entry) {
        removalCompositionTimer.stop()
        pendingRemoveComposition = null
        removal.path = entry.path
        removal.projectName = entry.name
        removal.fullPath = workspace.projects.filter(item => item.name === entry.name).length > 1 ? decodeURI(String(entry.path)).replace(/^file:\/\//, "") : ""
        removal.expectedCurrent = workspace.current
        removal.drafts = []
        removal.second = false
        removal.open()
    }
    function targetStillValid() {
        return workspace.current === removal.expectedCurrent
            && workspace.projects.some(entry => String(entry.path) === String(removal.path))
    }
    function collectRemovalDrafts() {
        const result = []
        for (let i = 0; i < cards.count; ++i) {
            const view = cardViews.itemAt(i)
            if (view && view.projectPath === workspace.current)
                for (const draft of view.unsentDrafts)
                    result.push({id: view.taskId, type: draft.type, text: draft.text})
        }
        return result
    }
    function revealFailedRemoval(path, task) {
        const entry = workspace.projects.find(project => String(project.path) === String(path))
        const index = indexOf(task)
        const view = index >= 0 ? cardViews.itemAt(index) : null
        if (!entry || !entry.selected || !view || view.projectPath !== workspace.current) return
        if (view.pinned) activeId = task
        else { activeId = ""; drawerId = task }
        view.forceActiveFocus()
    }
    function failRemove(view, reason) {
        const updated = Object.assign({}, removalErrors)
        updated[String(removal.path)] = {task: view ? view.taskId : "", message: reason}
        removalErrors = updated
        if (view) {
            if (view.pinned) activeId = view.taskId
            else { activeId = ""; drawerId = view.taskId }
        }
    }
    function continueRemove() {
        if (!targetStillValid()) return
        const entry = workspace.projects.find(item => String(item.path) === String(removal.path))
        const active = entry.selected
        if (active) {
            for (let i = 0; i < cards.count; ++i) {
                const view = cardViews.itemAt(i)
                if (!view) { failRemove(null, "Could not save task. Try again."); return }
                if (view.composing) {
                    pendingRemoveComposition = {path: String(removal.path), taskId: view.taskId, deadline: Date.now() + 1250}
                    Qt.inputMethod.commit()
                    removalCompositionTimer.start()
                    return
                }
                if (!view.ready || view.saving || view.composing || !view.flush() || view.saving || view.cardDirty || view.commentDirty) {
                    failRemove(view, "Could not save " + view.taskId + ". " + (view.controller.message || "Resolve editing or saving and try again."))
                    return
                }
            }
            const drafts = collectRemovalDrafts()
            if (drafts.length && (!removal.second || JSON.stringify(drafts) !== JSON.stringify(removal.drafts))) {
                removal.second = true
                removal.drafts = drafts
                Qt.callLater(() => { if (targetStillValid()) removal.open() })
                return
            }
        }
        if (!workspace.disconnectProject(removal.path)) return
        clearRemovalError(removal.path)
        if (active) {
            workspace.clearPlanningMessage()
            activeId = ""; drawerId = ""
            while (cards.count) {
                const handle = cards.get(0).handle
                cards.remove(0)
                workspace.closeCard(handle)
            }
            search.clear()
            viewIndex = 0
        }
    }
    ProjectRemovalDialog {
        id: removal
        onConfirmed: window.continueRemove()
    }
    function openProject(path) {
        if (!flushCards(() => openProject(path))) return
        if (workspace.projects.some(project => project.selected && String(project.path) === String(path))) {
            workspace.openProject(path)
            return
        }
        const open = () => {
            const before = workspace.current
            if (workspace.openProject(path) && workspace.current !== before) {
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
        if (!quitConfirmed && !flushCards(() => window.close())) { event.accepted = false; return }
        if (!quitConfirmed && hasDrafts()) {
            event.accepted = false
            confirmDiscard("Quit Ergasis", () => { quitConfirmed = true; window.close() })
        }
    }

    Shortcut {
        sequences: [StandardKey.Find, "Ctrl+K"]
        onActivated: { window.selectTab(""); search.forceActiveFocus(); search.selectAll() }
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
    component ProjectCount: Row {
        required property bool review
        required property var entry
        objectName: review ? "projectReviewCount" : "projectProgressCount"
        readonly property string title: review ? "In Review" : "In Progress"
        readonly property string value: entry.error || count === 0 ? "–" : String(count)
        readonly property int count: review ? entry.review : entry.progress
        spacing: 3
        Accessible.role: Accessible.StaticText
        Accessible.name: title + ": " + (entry.error || String(count))
        Image {
            objectName: "projectCountIcon"
            anchors.verticalCenter: parent.verticalCenter
            width: 12; height: 12
            sourceSize: Qt.size(12 * Screen.devicePixelRatio, 12 * Screen.devicePixelRatio)
            source: parent.review ? "qrc:/ergasis/project-review.svg" : "qrc:/ergasis/project-progress.svg"
        }
        Label {
            objectName: "projectCountValue"
            // JetBrains Mono at 11 px sits one device pixel high at 2×.
            transform: Translate { y: Screen.devicePixelRatio === 2 ? 0.5 : 0 }
            height: 14
            text: parent.value
            color: parent.review ? window.tones.in_review : window.tones.in_progress
            font.family: window.monoFontFamily
            font.pixelSize: 11
            anchors.verticalCenter: parent.verticalCenter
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
                onClicked: {
                    if (window.drawerId)
                        window.pin(window.drawerId)
                    window.selectView(0)
                }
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
        width: window.boardSplit ? 0 : Math.min(248, Math.max(204, window.width / 5))
        visible: !window.boardSplit
        anchors.top: parent.top; anchors.bottom: parent.bottom
        color: window.panel
        Rectangle { anchors.right: parent.right; height: parent.height; width: 1; color: window.edge }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 10; spacing: 9
            ListView {
                Layout.fillWidth: true; Layout.fillHeight: true
                model: workspace.projects; spacing: 5; clip: true
                delegate: Item {
                    id: projectRow
                    required property var modelData
                    width: ListView.view.width
                    height: projectEntry.height + (readError.visible ? readError.height + 5 : 0) + (removeError.visible ? removeError.height + 5 : 0)
                    ItemDelegate {
                        id: projectEntry
                        readonly property var modelData: projectRow.modelData
                        width: parent.width; height: 43
                        verticalPadding: 8
                        objectName: "project-" + modelData.name
                        readonly property string details: modelData.name + " · " + decodeURI(String(modelData.path))
                            + (modelData.error ? "\n" + modelData.error : "")
                        Accessible.name: details + ", " + progress.title + " " + progress.count
                            + ", " + reviewCount.title + " " + reviewCount.count
                            + ", Unread events " + (modelData.unreadCount || 0)
                        ToolTip.visible: hovered && !window.projectMenuVisible
                        ToolTip.text: details
                        ToolTip.delay: 450
                        onClicked: window.openProject(modelData.path)
                        Keys.onPressed: event => {
                            if (event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier))) {
                                projectActions.popup(12, height)
                                event.accepted = true
                            }
                        }
                        TapHandler {
                            acceptedButtons: Qt.RightButton
                            onTapped: point => {
                                projectEntry.forceActiveFocus()
                                projectActions.popup(point.position.x, point.position.y)
                            }
                        }
                        ActionMenu {
                            id: projectActions
                            onAboutToShow: window.openedProjectMenu = projectActions
                            onClosed: if (window.openedProjectMenu === projectActions) window.openedProjectMenu = null
                            showReadAction: true
                            readAvailable: projectEntry.modelData.unreadCount > 0
                            readActionName: "markProjectRead-" + projectEntry.modelData.name
                            readAccessibleLabel: "Mark " + projectEntry.modelData.name + " as read · " + decodeURI(String(projectEntry.modelData.path))
                            onReadInvoked: workspace.markProjectChangesRead(projectEntry.modelData.path)
                            actionName: "deleteProject-" + projectEntry.modelData.name
                            label: "Remove from list"
                            accessibleLabel: "Remove " + projectEntry.details + " from list"
                            description: "Keep files on disk"
                            onInvoked: window.requestRemove(projectEntry.modelData)
                        }
                        background: Rectangle {
                            radius: 7
                            color: projectEntry.hovered || projectEntry.modelData.selected
                                ? "#293746" : "transparent"
                        }
                        contentItem: RowLayout {
                            spacing: 7
                            Rectangle {
                                width: 25; height: 25; radius: 13
                                Layout.leftMargin: projectUnread.visible
                                    ? Math.max(0, projectUnread.width / 2 - projectEntry.leftPadding) : 0
                                color: projectLogo.status === Image.Ready ? "#15242c" : "#32495c"
                                Image {
                                    id: projectLogo
                                    objectName: "projectLogo-" + projectEntry.modelData.name
                                    anchors.fill: parent; anchors.margins: 2
                                    source: projectEntry.modelData.icon
                                    fillMode: Image.PreserveAspectFit
                                }
                                Label {
                                    anchors.centerIn: parent
                                    objectName: "projectAvatar-" + projectEntry.modelData.name
                                    visible: projectLogo.status !== Image.Ready
                                    text: projectEntry.modelData.avatar
                                    font.pixelSize: 10; font.bold: true
                                }
                                Rectangle {
                                    id: projectUnread
                                    objectName: "projectUnread-" + projectEntry.modelData.name
                                    readonly property string count: String(projectEntry.modelData.unreadCount || 0)
                                    visible: projectEntry.modelData.unreadCount > 0
                                    x: -width / 2; y: -height / 2; z: 1
                                    width: count.length < 3 ? 16 : count.length === 3 ? 20
                                        : Math.ceil(unreadNumber.implicitWidth / 2) * 2 + 6
                                    height: 16; radius: 8
                                    color: window.accent
                                    Label {
                                        id: unreadNumber
                                        objectName: "projectUnreadNumber"
                                        anchors.centerIn: parent
                                        text: projectUnread.count
                                        color: "#101010"
                                        font.family: window.monoFontFamily
                                        font.weight: Font.DemiBold
                                        font.pixelSize: text.length === 1 ? 10 : 8
                                    }
                                }
                            }
                            Label { text: projectEntry.modelData.name; Layout.fillWidth: true; Layout.minimumWidth: 0; elide: Text.ElideRight }
                            ProjectCount { id: progress; review: false; entry: projectEntry.modelData; Layout.minimumWidth: Math.max(32, implicitWidth) }
                            ProjectCount { id: reviewCount; review: true; entry: projectEntry.modelData; Layout.minimumWidth: Math.max(32, implicitWidth) }
                        }
                    }
                    Rectangle {
                        id: removeError
                        objectName: "projectRemoveError-" + projectRow.modelData.name
                        readonly property var errorState: window.removalErrors[String(projectRow.modelData.path)] || ({})
                        visible: !!projectRow.modelData.removeError || !!errorState.message
                        anchors.top: readError.visible ? readError.bottom : projectEntry.bottom
                        anchors.topMargin: 5
                        width: parent.width; height: removalErrorText.implicitHeight + 16
                        color: "#30291d"; border.color: "#625238"; radius: 6
                        ColumnLayout {
                            id: removalErrorText
                            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                            anchors.margins: 8
                            Label {
                                Layout.fillWidth: true; wrapMode: Text.Wrap
                                text: projectRow.modelData.name + "\n" + (projectRow.modelData.removeError || removeError.errorState.message)
                                color: "#f0cc9a"
                                Accessible.description: decodeURI(String(projectRow.modelData.path))
                            }
                            Button {
                                text: "Dismiss"
                                onClicked: {
                                    window.clearRemovalError(projectRow.modelData.path)
                                    workspace.dismissRemoveError(projectRow.modelData.path)
                                }
                            }
                            Button {
                                visible: projectRow.modelData.selected && !!removeError.errorState.task
                                text: "Show " + removeError.errorState.task
                                onClicked: window.revealFailedRemoval(projectRow.modelData.path, removeError.errorState.task)
                            }
                        }
                    }
                    Rectangle {
                        id: readError
                        objectName: "projectReadError-" + projectRow.modelData.name
                        visible: !!projectRow.modelData.readError
                        anchors.top: projectEntry.bottom; anchors.topMargin: 5
                        width: parent.width; height: Math.max(88, errorText.implicitHeight + 16)
                        color: "#30291d"; border.color: "#625238"; radius: 6
                        Accessible.role: Accessible.StaticText
                        Accessible.name: projectRow.modelData.name + ", " + projectRow.modelData.readError
                        Accessible.description: decodeURI(String(projectRow.modelData.path)) + " — Mark as read in project menu"
                        activeFocusOnTab: visible
                        ToolTip.visible: !window.projectMenuVisible && (errorHover.hovered || activeFocus)
                        ToolTip.delay: 450
                        ToolTip.text: projectRow.modelData.name + " · " + decodeURI(String(projectRow.modelData.path))
                        HoverHandler { id: errorHover }
                        ColumnLayout {
                            id: errorText
                            anchors.left: parent.left; anchors.right: parent.right; anchors.margins: 8
                            anchors.top: parent.top; spacing: 4
                            RowLayout {
                                Layout.fillWidth: true; spacing: 6
                                Image {
                                    Layout.preferredWidth: 13; Layout.preferredHeight: 13
                                    source: "qrc:/ergasis/warning-read.svg"
                                }
                                Label {
                                    Layout.fillWidth: true; elide: Text.ElideRight
                                    text: projectRow.modelData.name
                                    color: "#f0cc9a"; font.pixelSize: 12; font.weight: Font.DemiBold
                                }
                            }
                            Label {
                                Layout.fillWidth: true; wrapMode: Text.Wrap
                                text: (projectRow.modelData.readError || "").replace(" Try again.", "\nTry again.")
                                color: "#f0cc9a"; font.pixelSize: 11
                            }
                            Label {
                                Layout.fillWidth: true; wrapMode: Text.Wrap
                                text: "Mark as read in project menu"
                                color: window.muted; font.pixelSize: 11
                            }
                        }
                    }
                }
            }
            Action {
                objectName: "addProject"
                text: "Add project"; Layout.fillWidth: true; onClicked: projectPicker.open()
                contentItem: Row {
                    spacing: 10
                    Image { anchors.verticalCenter: parent.verticalCenter; source: "qrc:/ergasis/add-project.svg" }
                    Label { anchors.verticalCenter: parent.verticalCenter; text: "Add project" }
                }
            }
            Label { text: "Completed  " + window.finished + "/" + window.taskRows.length; color: window.muted; leftPadding: 7 }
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
                visible: text !== ""
                Layout.fillWidth: true; color: "#f0cc9a"
                text: [sidebar.visible ? workspace.sourceMessage : workspace.message,
                       workspace.planningMessage].filter(Boolean).join("\n")
                wrapMode: Text.Wrap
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
            property Item plannedLane
            readonly property alias planningViewport: columns
            function focusHeading() { boardTitle.forceActiveFocus() }
            Component.onDestruction: planning.cancel(false)
            readonly property bool wideSplit: window.boardSplit && window.splitLaneCount === 2
            readonly property bool narrowSplit: window.boardSplit && !wideSplit
            spacing: 10
            GridLayout {
                columns: 6
                rowSpacing: 10
                Layout.fillWidth: true
                Heading {
                    id: boardTitle
                    Layout.leftMargin: board.wideSplit ? 2 : 0
                    objectName: "boardHeading"
                    text: window.searching ? "Search" : "Board"
                    font.pixelSize: 20
                    Accessible.name: text
                    Accessible.role: Accessible.Heading
                    activeFocusOnTab: true
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: -2
                        z: -1
                        color: "transparent"
                        radius: 3
                        border.color: boardTitle.activeFocus ? window.mint : "transparent"
                    }
                }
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
                    enabled: window.taskRows.some(task => task.status !== "completed" && task.unread)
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
                        color: !readAll.enabled ? window.panel : readAll.down ? "#16302e" : readAll.hovered ? "#29413e" : "#203230"
                        border.width: readAll.visualFocus ? 2 : 1
                        border.color: readAll.visualFocus ? window.mint : readAll.enabled ? "#41625e" : window.edge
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
                        text: modelData.name + "  " + window.taskRows.filter(row => row.status === modelData.id).length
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
                    Image {
                        visible: !!workspace.current && !window.finished
                        Layout.alignment: Qt.AlignHCenter
                        source: "qrc:/ergasis/empty-board.svg"
                    }
                    Label {
                        Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap; font.bold: true; font.pixelSize: 19
                        objectName: "emptyBoardTitle"
                        text: !workspace.current ? "Connect a project" : window.finished ? "All tasks completed" : "No tasks yet"
                    }
                    Label {
                        visible: !!workspace.current && window.finished > 0
                        Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap; color: window.muted
                        text: "You can find completed tasks using Search."
                    }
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
                onContentXChanged: planning.geometryRevision++
                onYChanged: planning.geometryRevision++
                onWidthChanged: planning.geometryRevision++
                onHeightChanged: planning.geometryRevision++
                RowLayout {
                    width: columns.contentWidth; height: columns.height; spacing: window.boardSplit ? 13 : 12
                    Repeater {
                        model: window.lanes
                        Item {
                            id: lane
                            required property var modelData
                            required property int index
                            readonly property int splitIndex: window.splitLanes.findIndex(status => status.id === modelData.id)
                            readonly property bool planned: modelData.id === "planned"
                            readonly property bool planningTarget: planning.dragging && planned
                            readonly property bool narrowTarget: planningTarget && planning.narrow
                            visible: narrowTarget || !window.boardSplit || (splitIndex >= window.firstSplitLane
                                && splitIndex < window.firstSplitLane + window.splitLaneCount)
                            readonly property real titleBaseline: titleRow.y + laneTitle.y + laneTitle.baselineOffset
                            readonly property real targetTop: titleBaseline - 12
                            readonly property real targetBottom: cardsInLane.y + cardsInLane.height + 4
                            readonly property Item targetScrollbar: cardsInLane.scrollbar
                            readonly property Item taskViewport: cardsInLane
                            Component.onCompleted: if (planned) board.plannedLane = lane
                            onVisibleChanged: planning.geometryRevision++
                            onWidthChanged: planning.geometryRevision++
                            onHeightChanged: planning.geometryRevision++
                            onXChanged: planning.geometryRevision++
                            onYChanged: planning.geometryRevision++
                            states: State {
                                name: "narrowPlanning"
                                when: lane.narrowTarget
                                ParentChange {
                                    target: lane
                                    parent: planning.narrowHost
                                    x: 12; y: 12
                                    width: planning.sourceLane ? planning.sourceLane.width : 184
                                    height: planning.sourceLane ? planning.sourceLane.height : 0
                                }
                            }
                            function focusVisibleNeighbor(index) {
                                const candidates = [cardsInLane.itemAtIndex(index), cardsInLane.itemAtIndex(index - 1)]
                                for (const item of candidates) {
                                    if (item && item.y + item.height > cardsInLane.contentY &&
                                            item.y < cardsInLane.contentY + cardsInLane.height) {
                                        item.forceActiveFocus()
                                        return
                                    }
                                }
                                window.focusBoard()
                            }
                            readonly property bool insetFirstLane: board.wideSplit && splitIndex === window.firstSplitLane
                            readonly property var rows: window.taskRows.filter(task => task.status === modelData.id)
                            Layout.fillHeight: true; Layout.fillWidth: true; Layout.preferredWidth: 170
                            Rectangle {
                                visible: lane.planningTarget
                                x: -6; y: lane.titleBaseline + 8
                                width: lane.width + 12
                                height: Math.max(0, lane.targetBottom - y)
                                radius: 10
                                color: planning.eligible ? "#161c1c" : "transparent"
                                border.width: 0
                            }
                            ColumnLayout {
                            anchors.fill: parent
                            spacing: window.boardSplit ? 14 : 7
                            RowLayout {
                                id: titleRow
                                Layout.fillWidth: true
                                Label { id: laneTitle; Layout.leftMargin: lane.insetFirstLane ? 2 : 0; text: lane.modelData.name; color: lane.planningTarget ? window.mint : window.textColor; font.weight: Font.Medium; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                Label {
                                    text: lane.rows.length
                                    color: lane.planningTarget ? window.mint : window.muted; font.pixelSize: 11
                                    transform: Translate {
                                        x: lane.insetFirstLane ? 2 : 0
                                        y: window.boardSplit ? 1 : 0
                                    }
                                }
                            }
                            BoardLaneList {
                                id: cardsInLane
                                projectPath: workspace.current
                                laneId: lane.modelData.id
                                anchorStore: window.boardScrollAnchors
                                Layout.topMargin: board.wideSplit ? 16 : window.boardSplit ? 14 : 0
                                objectName: "boardLane-" + lane.modelData.id
                                Layout.fillWidth: true; Layout.fillHeight: true
                                model: lane.rows
                                Connections {
                                    target: window
                                    function onDrawerIdChanged() { cardsInLane.requestRestore() }
                                    function onBoardSplitChanged() { cardsInLane.requestRestore() }
                                }
                                delegate: ItemDelegate {
                                    id: tile
                                    required property int index
                                    required property var modelData
                                    readonly property bool boardRow: true
                                    opacity: planning.dragging && planning.taskId === modelData.id ? 0.69 : 1
                                    objectName: "boardTask-" + modelData.id
                                    DragHandler {
                                        id: planner
                                        target: null
                                        acceptedDevices: PointerDevice.Mouse
                                        acceptedButtons: Qt.LeftButton
                                        grabPermissions: PointerHandler.CanTakeOverFromItems | PointerHandler.ApprovesCancellation
                                        cursorShape: active ? (planning.dragging ? planning.cursor : Qt.ForbiddenCursor) : Qt.ArrowCursor
                                        function beganOnControl(position) {
                                            for (const button of [badge, leftLinks, rightLinks]) {
                                                if (!button.visible) continue
                                                const point = button.mapFromItem(null, position.x, position.y)
                                                if (point.x >= 0 && point.x < button.width &&
                                                        point.y >= 0 && point.y < button.height) return true
                                            }
                                            return false
                                        }
                                        onGrabChanged: (transition, point) => {
                                            if (transition === PointerDevice.GrabExclusive && lane.modelData.id === "backlog" &&
                                                    !beganOnControl(point.scenePressPosition)) {
                                                planning.begin(tile, lane, point.scenePosition)
                                            } else if (transition === PointerDevice.UngrabExclusive &&
                                                    planning.sourceTile === tile) {
                                                // QEventPoint::Released is the only ordinary release state.
                                                if (point.state === 8)
                                                    planning.release(point.scenePosition)
                                                else
                                                    planning.cancel()
                                            } else if (transition === PointerDevice.CancelGrabExclusive &&
                                                    planning.sourceTile === tile) {
                                                planning.cancel()
                                            }
                                        }
                                        onTranslationChanged: if (planning.sourceTile === tile) planning.move(centroid.scenePosition)
                                    }
                                    width: cardsInLane.width
                                    topInset: badge.height / 2; rightInset: badge.width / 2
                                    rightPadding: padding + rightInset
                                    height: topInset + (window.boardSplit
                                        ? Math.max(tileBody.implicitHeight + 24, window.drawerId === tile.modelData.id ? 192 : 154)
                                        : tileBody.implicitHeight + 24)
                                    padding: 12
                                    leftPadding: lane.insetFirstLane ? 14 : 12
                                    topPadding: topInset + (board.wideSplit ? 10 : 12)
                                    Accessible.name: modelData.id + " " + modelData.caption
                                    ToolTip.visible: hovered && !linkMenu.visible && (caption.truncated || tileId.truncated)
                                    ToolTip.delay: 600
                                    ToolTip.text: [tileId.truncated ? modelData.id : "", modelData.caption, modelData.tags.join(" · ")].filter(Boolean).join("\n")
                                    onClicked: window.showTask(modelData.id)
                                    Keys.onReturnPressed: window.showTask(modelData.id)
                                    Keys.onEnterPressed: window.showTask(modelData.id)
                                    function focusRow(target) {
                                        cardsInLane.beginManualScroll()
                                        cardsInLane.currentIndex = Math.max(0, Math.min(cardsInLane.count - 1, target))
                                        cardsInLane.positionViewAtIndex(cardsInLane.currentIndex, ListView.Contain)
                                        if (cardsInLane.currentItem)
                                            cardsInLane.currentItem.forceActiveFocus()
                                        cardsInLane.rememberManualPosition()
                                    }
                                    Keys.onUpPressed: focusRow(index - 1)
                                    Keys.onDownPressed: focusRow(index + 1)
                                    background: Rectangle {
                                        radius: window.boardSplit ? 10 : 8; color: window.drawerId === tile.modelData.id ? "#211d1c" : tile.hovered ? "#242424" : window.panel
                                        border.color: tile.activeFocus ? window.mint : window.drawerId === tile.modelData.id ? "#b44e4d" : window.edge
                                    }
                                    ToolButton {
                                        id: badge
                                        objectName: "events-" + tile.modelData.id
                                        visible: tile.modelData.changeCount > 0
                                        text: String(tile.modelData.changeCount)
                                        Accessible.name: "Show changes for " + tile.modelData.id + ": " + text
                                        width: Math.max(24, Math.ceil(circle.width / 2) * 2 + 2)
                                        height: width; padding: 0
                                        x: tile.width - width; y: 0; z: 2
                                        focusPolicy: Qt.StrongFocus
                                        background: Rectangle {
                                            color: "transparent"; radius: width / 2
                                            border.color: badge.visualFocus ? window.mint : "transparent"
                                        }
                                        contentItem: Item {
                                            Rectangle {
                                                anchors.centerIn: parent
                                                id: circle
                                                objectName: "badgeCircle"
                                                width: badge.text.length < 3 ? 16 : badge.text.length === 3 ? 20
                                                    : Math.ceil(number.implicitWidth / 2) * 2 + 6
                                                height: width; radius: width / 2
                                                color: badge.hovered ? "#ff8888" : window.accent
                                                Label {
                                                    id: number
                                                    objectName: "badgeNumber"
                                                    anchors.centerIn: parent
                                                    text: badge.text
                                                    color: "#101010"
                                                    font.family: window.monoFontFamily
                                                    font.weight: Font.DemiBold
                                                    font.pixelSize: text.length === 1 ? 10 : 8
                                                }
                                            }
                                        }
                                        onClicked: window.openTask(tile.modelData.id, true)
                                        Keys.onReturnPressed: click()
                                        Keys.onEnterPressed: click()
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
                                    }
                                }
                            }
                            }
                        }
                    }
                }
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

    Rectangle {
        id: removalNotice
        objectName: "splitProjectRemoveError"
        readonly property var entry: workspace.projects.find(item => !!item.removeError
            || !!window.removalErrors[String(item.path)]) || null
        readonly property var errorState: entry ? (window.removalErrors[String(entry.path)] || ({})) : ({})
        visible: !!entry && !sidebar.visible
        z: 20
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.margins: 12
        width: Math.min(430, parent.width - 24)
        height: noticeLayout.implicitHeight + 16
        radius: 6; color: "#30291d"; border.color: "#625238"
        ColumnLayout {
            id: noticeLayout
            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
            anchors.margins: 8
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: removalNotice.entry ? removalNotice.entry.name + " · " + (removalNotice.entry.removeError || removalNotice.errorState.message || "") : ""
                color: "#f0cc9a"
                Accessible.description: removalNotice.entry ? decodeURI(String(removalNotice.entry.path)) : ""
            }
            RowLayout {
                Button {
                    visible: !!removalNotice.entry && removalNotice.entry.selected && !!removalNotice.errorState.task
                    text: "Show " + (removalNotice.errorState.task || "")
                    onClicked: window.revealFailedRemoval(removalNotice.entry.path, removalNotice.errorState.task)
                }
                Button {
                    text: "Dismiss"
                    onClicked: {
                        const path = removalNotice.entry.path
                        window.clearRemovalError(path)
                        workspace.dismissRemoveError(path)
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
            required property string projectPath
            required pinned
            objectName: "card-" + taskId
            controller: handle
            bodyFontFamily: window.font.family
            monoFontFamily: window.monoFontFamily
            onChangesRequested: eventIds => { if (workspace.current === projectPath) workspace.markChangesRead(taskId, eventIds) }
            Component.onCompleted: if (workspace.current === projectPath) waitingChanges = workspace.taskChanges(taskId)
            Connections {
                target: workspace
                function onChanged() { if (workspace.current === cardView.projectPath) cardView.waitingChanges = workspace.taskChanges(cardView.taskId) }
            }
            visible: pinned ? window.activeId === taskId : window.activeId === "" && window.drawerId === taskId
            readonly property bool split: window.boardSplit && !pinned && !full
            embedded: split
            readonly property real cardAreaWidth: pinned ? window.contentItem.width - sidebar.width : window.contentItem.width
            x: split ? window.boardPaneWidth : pinned ? sidebar.width + (cardAreaWidth - width) / 2
                : full ? (cardAreaWidth - width) / 2 : cardAreaWidth - width - 12
            y: split ? 0 : pinned || full ? 13 : 53
            width: split ? window.contentItem.width - window.boardPaneWidth
                         : Math.min(cardAreaWidth - 24, full ? 1130 : pinned ? 864 : 620)
            height: window.contentItem.height - y - (split ? 0 : 12)
            onPinRequested: if (workspace.current === projectPath) window.pin(taskId)
            onCloseRequested: if (workspace.current === projectPath) window.closeCard(taskId)
            onTaskRemoved: if (workspace.current === projectPath) window.removeCard(taskId)
            onTaskRequested: id => { if (workspace.current === projectPath) window.showTask(id) }
        }
    }
}
