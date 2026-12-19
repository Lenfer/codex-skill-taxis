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
    readonly property string shownId: activeId || drawerId
    readonly property Item shownCard: shownId ? cardViews.itemAt(indexOf(shownId)) : null
    readonly property bool modalDrawer: !!shownId
    // D050: the underlying workspace always has the closed-card geometry.
    readonly property bool boardSplit: false
    readonly property bool viewSplit: false
    property int modalGeneration: 0
    onShownIdChanged: ++modalGeneration
    function focusBelongsToCard() {
        let item = activeFocusItem
        while (item) {
            if (item === shownCard) return true
            item = item.parent
        }
        return false
    }
    readonly property bool modalShortcutAvailable: modalDrawer && !!shownCard && !confirm.visible
        && !shownCard.blockingOverlay && focusBelongsToCard()
    function dismissModal() {
        if (!modalDrawer || !shownCard || confirm.visible || shownCard.blockingOverlay) return
        if (activeId) hideCard(activeId)
        else if (drawerId) closeCard(drawerId)
    }
    property var pinnedRows: []
    readonly property int pinnedCount: pinnedRows.length
    function refreshPinned() {
        const rows = []
        for (let i = 0; i < cards.count; ++i)
            if (cards.get(i).pinned) rows.push({taskId: cards.get(i).taskId})
        pinnedRows = rows
    }
    property var returnFocus: null
    property int dueFilter: 0
    property bool dueAscending: true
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
    readonly property var tableRows: visibleTasks.filter(row => dueFilter === 0 ||
        (dueFilter === 1 ? !!row.due : !row.due)).sort((a, b) => {
            if (!a.due) return b.due ? 1 : 0
            if (!b.due) return -1
            return dueAscending ? a.due.localeCompare(b.due) : b.due.localeCompare(a.due)
        })
    function toggleDueSort() { dueAscending = !dueAscending }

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
        const currentProject = String(workspace.current)
        const generation = modalGeneration
        const sourceId = shownId
        const retry = () => {
            if (String(workspace.current) === currentProject && modalGeneration === generation && shownId === sourceId)
                resume()
        }
        for (let i = 0; i < cards.count; ++i) {
            const view = cardViews.itemAt(i)
            if (!view) continue
            if (view.deferComposition(retry)) return false
            if (!view.ready || view.saving || !view.flush()) {
                if (cards.get(i).pinned) activeId = cards.get(i).taskId
                else activeId = ""
                Qt.callLater(() => { if (view.visible) view.focusSaveError() })
                return false
            }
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
        if (confirm.visible) return
        const project = String(workspace.current)
        const generation = modalGeneration
        confirmTitle = title
        afterConfirm = () => {
            if (String(workspace.current) === project && modalGeneration === generation) action()
        }
        confirm.open()
    }
    function restoreFocus() {
        Qt.callLater(() => {
            if (returnFocus && returnFocus.visible && returnFocus.enabled) returnFocus.forceActiveFocus()
            else if (workspaceTabs.itemAt(viewIndex)) workspaceTabs.itemAt(viewIndex).forceActiveFocus()
        })
    }
    function leavePanel(title, action) {
        if (!flushCards(() => leavePanel(title, action))) return
        const ordinary = drawerId
        const previous = ordinary ? cardViews.itemAt(indexOf(ordinary)) : null
        const leave = () => {
            if (ordinary) removeCard(ordinary)
            activeId = ""
            action()
        }
        if (previous && previous.dirty) confirmDiscard(title, leave)
        else leave()
    }
    function selectView(index) {
        leavePanel("Switch view", () => {
            viewIndex = index
            restoreFocus()
        })
    }
    function beginSearch() {
        leavePanel("Search project", () => Qt.callLater(() => { search.forceActiveFocus(); search.selectAll() }))
    }
    function showTask(id) { openTask(id, false) }
    function focusBoard() {
        if (!modalDrawer && viewIndex === 0 && boardLoader.item)
            boardLoader.item.focusHeading()
    }

    BoardPlanningDrag {
        id: planning
        anchors.fill: parent
        workspaceModel: workspace
        hostWindow: window
        plannedLane: boardLoader.item && window.viewIndex === 0 ? boardLoader.item.plannedLane : null
        viewport: boardLoader.item && window.viewIndex === 0 ? boardLoader.item.planningViewport : null
    }
    function openTask(id, disclose) {
        if (!flushCards(() => openTask(id, disclose))) return
        const projectPath = String(workspace.current)
        if (shownId === id) {
            if (disclose && shownCard && shownCard.waitingChanges.length) shownCard.showChanges()
            return
        }
        const previous = drawerId ? cardViews.itemAt(indexOf(drawerId)) : null
        const open = () => {
            if (String(workspace.current) !== projectPath) return
            const existing = indexOf(id)
            const card = existing < 0 ? workspace.openCard(id) : null
            if (existing < 0 && !card) return
            if (!shownId) {
                returnFocus = activeFocusItem
            }
            if (drawerId && drawerId !== id) removeCard(drawerId)
            const current = indexOf(id)
            if (current >= 0 && cards.get(current).pinned) {
                activeId = id
                drawerId = ""
            } else {
                activeId = ""
                if (current < 0) cards.append({taskId: id, handle: card, pinned: false, projectPath: projectPath})
                drawerId = id
            }
            if (disclose) Qt.callLater(() => {
                if (workspace.current !== projectPath || shownId !== id) return
                const view = cardViews.itemAt(indexOf(id))
                if (view && view.projectPath === projectPath && view.visible && view.waitingChanges.length) view.showChanges()
            })
            Qt.callLater(() => {
                if (workspace.current === projectPath && shownId === id && shownCard && shownCard.projectPath === projectPath)
                    shownCard.focusPanel()
            })
        }
        if (previous && previous.dirty) confirmDiscard("Open another task", open)
        else open()
    }
    function pin(id) {
        if (!flushCards(() => pin(id))) return
        const index = indexOf(id)
        if (index < 0 || shownId !== id) return
        cards.setProperty(index, "pinned", true)
        refreshPinned()
        drawerId = ""
        activeId = id
    }
    function selectTab(id) {
        if (id) openTask(id, false)
        else leavePanel("Hide task", restoreFocus)
    }
    function hideCard(id) {
        if (!flushCards(() => hideCard(id))) return
        if (activeId === id) { activeId = ""; restoreFocus() }
    }
    function removeCard(id) {
        const index = indexOf(id)
        if (index < 0) return
        const handle = cards.get(index).handle
        if (drawerId === id) drawerId = ""
        if (activeId === id) activeId = ""
        cards.remove(index)
        refreshPinned()
        workspace.closeCard(handle)
    }
    function closeCard(id) {
        if (!flushCards(() => closeCard(id))) return
        const index = indexOf(id)
        const view = index < 0 ? null : cardViews.itemAt(index)
        const close = () => {
            const wasShown = shownId === id
            removeCard(id)
            if (wasShown) restoreFocus()
        }
        if (view && view.dirty) confirmDiscard("Close task", close)
        else close()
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
            refreshPinned()
            search.clear()
            dueFilter = 0
            dueAscending = true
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
                dueFilter = 0
                dueAscending = true
                viewIndex = 0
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
        objectName: "searchShortcut"
        sequence: "Ctrl+K"
        context: Qt.WindowShortcut
        enabled: !confirm.visible && (!window.modalDrawer || window.modalShortcutAvailable)
        onActivated: window.beginSearch()
    }
    Shortcut {
        sequence: StandardKey.Find
        context: Qt.WindowShortcut
        enabled: !confirm.visible && (!window.modalDrawer || window.modalShortcutAvailable)
        onActivated: window.beginSearch()
    }
    Shortcut {
        sequence: "Escape"
        context: Qt.WindowShortcut
        enabled: window.modalShortcutAvailable
        onActivated: window.dismissModal()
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
        objectName: "discardConfirmation"
        anchors.centerIn: parent
        modal: true
        title: window.confirmTitle
        footer: RowLayout {
            Item { Layout.fillWidth: true }
            Button { objectName: "discardCancel"; text: "Cancel"; onClicked: confirm.reject() }
            Button { objectName: "discardAccept"; text: "Discard changes"; onClicked: confirm.accept() }
        }
        onAccepted: {
            const action = window.afterConfirm
            window.afterConfirm = null
            if (action) action()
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
    component WorkspaceSummary: Row {
        required property string viewName
        required property int resultCount
        readonly property alias heading: summaryTitle
        height: 28; spacing: 9
        Heading {
            id: summaryTitle
            objectName: parent.viewName.toLowerCase() + "Heading"
            text: window.searching ? "Search" : parent.viewName
            font.pixelSize: 20
            anchors.verticalCenter: parent.verticalCenter
            Accessible.name: text
            Accessible.role: Accessible.Heading
            activeFocusOnTab: parent.viewName === "Board"
            Rectangle {
                anchors.fill: parent
                anchors.margins: -2
                z: -1
                color: "transparent"
                radius: 3
                border.color: summaryTitle.activeFocus ? window.mint : "transparent"
            }
        }
        Label {
            objectName: parent.viewName.toLowerCase() + "SummaryCount"
            text: window.searching ? "Results: " + parent.resultCount : window.activeCount + " active"
            color: window.muted; font.pixelSize: 12
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    component MarkAllRead: ToolButton {
        id: readAll
        property Item focusTarget: null
        property string scopeHint: ""
        width: 116; height: 28
        visible: !window.searching && workspace.current !== ""
        enabled: window.taskRows.some(task => task.status !== "completed" && task.unread)
        text: "Mark all as read"
        Accessible.name: text
        Accessible.description: scopeHint || "Mark changes in all columns of this project as read"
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
        onClicked: {
            const restoreFocus = activeFocus && !!focusTarget
            const project = String(workspace.current)
            workspace.markBoardChangesRead()
            if (restoreFocus && !enabled && window.viewIndex === 1 && !window.modalDrawer
                    && String(workspace.current) === project && focusTarget.visible && focusTarget.enabled)
                focusTarget.forceActiveFocus(Qt.TabFocusReason)
        }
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
    function tableMetrics(width) {
        const anchors = [
            [476, 65, 84, 112, 84],
            [574, 82, 80, 115, 98],
            [788, 100, 96, 158, 134],
            [1080, 100, 112, 216, 184]
        ]
        const upper = width <= 574 ? 1 : width <= 788 ? 2 : 3
        const low = anchors[upper - 1], high = anchors[upper]
        const fraction = Math.max(0, Math.min(1, (width - low[0]) / (high[0] - low[0])))
        const [id, changes, status, due] = high.slice(1).map((value, index) =>
            Math.round(low[index + 1] + (value - low[index + 1]) * fraction))
        return {id: id, task: width - id - changes - status - due, changes: changes, status: status, due: due}
    }
    component TaskRow: ItemDelegate {
        id: row
        required property var task
        readonly property var columns: window.tableMetrics(width)
        readonly property int inset: width >= 640 ? 12 : 6
        height: 46; padding: 0
        onClicked: window.showTask(task.id)
        Keys.onReturnPressed: window.showTask(task.id)
        Keys.onEnterPressed: window.showTask(task.id)
        Accessible.name: task.id + " " + task.caption
        Accessible.description: task.changeCount + " unread changes"
        background: Rectangle {
            color: row.hovered || row.activeFocus || window.shownId === row.task.id ? "#283344" : window.panel
            Rectangle { color: window.edge; anchors.bottom: parent.bottom; width: parent.width; height: 1 }
        }
        contentItem: Row {
            spacing: 0
            Label { text: row.task.id; color: window.muted; width: row.columns.id; height: parent.height
                leftPadding: row.inset; rightPadding: 4; elide: Text.ElideRight }
            Label {
                objectName: "tableCaption-" + row.task.id
                width: row.columns.task; height: parent.height
                leftPadding: row.inset; rightPadding: 6; text: row.task.caption
                font.weight: Font.Medium; wrapMode: Text.Wrap; maximumLineCount: 2
                elide: Text.ElideRight
            }
            Item {
                width: row.columns.changes; height: parent.height
                Rectangle {
                    id: changesBadge
                    objectName: "tableChanges-" + row.task.id
                    property int count: row.task.changeCount
                    anchors.centerIn: parent
                    visible: count > 0; height: 18; radius: height / 2
                    width: Math.max(height, Math.ceil(changesNumber.implicitWidth) + 10)
                    color: window.accent
                    Accessible.ignored: true
                    Label {
                        id: changesNumber
                        objectName: "tableChangesNumber-" + row.task.id
                        anchors.centerIn: parent
                        text: changesBadge.count > 0 ? String(changesBadge.count).replace(/\B(?=(\d{3})+(?!\d))/g, " ") : ""
                        color: "#101010"; font.family: window.monoFontFamily
                        font.pixelSize: 11; font.weight: Font.DemiBold
                        Accessible.ignored: true
                    }
                }
            }
            Label { text: row.task.statusLabel; color: window.tones[row.task.status] || window.muted
                width: row.columns.status; height: parent.height; leftPadding: row.inset; rightPadding: 4; elide: Text.ElideRight }
            Label { text: window.dateLabel(row.task.due); color: window.muted; width: row.columns.due; height: parent.height
                leftPadding: row.inset; rightPadding: 4; elide: Text.ElideRight }
        }
    }

    Rectangle {
        id: workspaceBar
        objectName: "workspaceBar"
        anchors { left: sidebar.right; right: parent.right; top: parent.top }
        height: 32; color: window.panel; z: 3
        enabled: !window.modalDrawer
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: window.edge }
        Row {
            x: 14; spacing: 4
            Repeater {
                id: workspaceTabs
                model: ["Board", "Table"]
                ToolButton {
                    id: viewTab
                    required property int index
                    required property string modelData
                    objectName: index === 0 ? "boardButton" : "tableButton"
                    text: modelData; Accessible.name: text
                    readonly property bool selected: index === window.viewIndex
                    width: 108; height: 32; padding: 0
                    focusPolicy: Qt.StrongFocus
                    contentItem: Item {
                        Row {
                            anchors.centerIn: parent; spacing: 8
                            Image { width: 16; height: 16; anchors.verticalCenter: parent.verticalCenter
                                source: "qrc:/ergasis/tab-" + (viewTab.index === 0 ? "board" : "table") + (viewTab.selected ? "-active" : "") + ".svg" }
                            Label { text: viewTab.text; color: viewTab.selected ? window.textColor : window.muted }
                        }
                    }
                    background: Rectangle {
                        color: viewTab.selected ? window.color : viewTab.hovered ? window.surface : window.panel
                        Rectangle { anchors.fill: parent; anchors.margins: 3; color: "transparent"; border.width: 2
                            border.color: viewTab.visualFocus ? window.mint : "transparent" }
                    }
                    onClicked: window.selectView(index)
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()
                }
            }
        }
    }
    component OpenTasks: Action {
        id: openTasksButton
        objectName: "openTasks"
        text: "Open tasks " + window.pinnedCount
        contentItem: Row {
            anchors.centerIn: parent; spacing: 8
            Label { text: openTasksButton.text; color: openTasksButton.enabled ? window.textColor : window.muted }
            Label { text: "⌄"; color: window.muted }
        }
        background: Rectangle { radius: 5; color: window.surface; border.color: openTasksButton.visualFocus ? window.mint : window.edge }
        enabled: window.pinnedCount > 0
        implicitWidth: 120; implicitHeight: 28
        onClicked: openTasksMenu.popup(openTasksButton, 0, height)
        Menu {
            id: openTasksMenu
            popupType: Popup.Item
            objectName: "openTasksMenu"
            Instantiator {
                model: window.pinnedRows
                onObjectAdded: (index, object) => openTasksMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => openTasksMenu.removeItem(object)
                delegate: MenuItem {
                    required property var modelData
                    readonly property string taskId: modelData.taskId
                    height: 40
                    objectName: "openPinned-" + taskId
                    width: 260; text: taskId
                    Accessible.name: "Open " + taskId
                    Accessible.description: "Press Delete to close task"
                    onTriggered: { openTasksMenu.close(); window.openTask(taskId, false) }
                    Keys.onDeletePressed: { openTasksMenu.close(); window.closeCard(taskId) }
                    contentItem: RowLayout {
                        Action { Layout.fillWidth: true; text: taskId; Accessible.name: "Open " + taskId
                            onClicked: { openTasksMenu.close(); window.openTask(taskId, false) } }
                        ToolButton { objectName: "closePinned-" + taskId; text: "×"; Accessible.name: "Close " + taskId
                            onClicked: { openTasksMenu.close(); window.closeCard(taskId) } }
                    }
                }
            }
        }
    }

    Rectangle {
        id: sidebar
        objectName: "sidebar"
        width: window.width >= 1200 ? 248 : 204
        enabled: !window.modalDrawer
        anchors.top: parent.top; anchors.bottom: parent.bottom
        color: window.panel
        Rectangle { anchors.right: parent.right; height: parent.height; width: 1; color: window.edge }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 10; anchors.topMargin: 6; spacing: 9
            ToolButton {
                id: brand
                objectName: "brandButton"
                Layout.alignment: Qt.AlignHCenter; Layout.preferredWidth: 150; Layout.preferredHeight: 50
                padding: 6; Accessible.name: "Ergasis"
                contentItem: Image { objectName: "brandImage"; source: Screen.devicePixelRatio === 1 ? "qrc:/ergasis/brand-1x.png" : "qrc:/ergasis/brand.png"
                    fillMode: Image.PreserveAspectFit }
                background: Rectangle { color: brand.hovered || brand.visualFocus ? window.surface : "transparent"; radius: 6 }
                onClicked: window.selectView(0)
            }
            TextField {
                id: search; objectName: "search"
                Layout.fillWidth: true; Layout.leftMargin: 4; Layout.rightMargin: 4; Layout.topMargin: -1
                Layout.preferredHeight: 36; font.pixelSize: 12
                placeholderText: "Search project"; Accessible.name: "Search project, including completed tasks"
                leftPadding: 34; rightPadding: 36; color: window.textColor; placeholderTextColor: window.muted
                Image { source: "qrc:/ergasis/review-search.svg"; x: 11; anchors.verticalCenter: parent.verticalCenter }
                Label { anchors.right: parent.right; anchors.rightMargin: 8; anchors.verticalCenter: parent.verticalCenter
                    visible: !search.text; text: Qt.platform.os === "osx" ? "⌘ K" : "Ctrl K"; color: window.muted; font.pixelSize: 11 }
                Keys.onEscapePressed: clear(); selectByMouse: true
                background: Rectangle { color: window.color; radius: 6; border.color: search.activeFocus ? window.mint : window.edge }
            }
            Heading { text: "Projects"; Layout.leftMargin: 8; Layout.topMargin: 6; font.pixelSize: 13 }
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
        anchors { left: sidebar.right; right: parent.right; top: workspaceBar.bottom; bottom: parent.bottom }
        enabled: !window.modalDrawer
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            anchors.topMargin: 14
            anchors.bottomMargin: window.boardSplit ? 23 : 14
            spacing: 10
            Label {
                visible: text !== ""
                Layout.fillWidth: true; color: "#f0cc9a"
                text: [sidebar.visible ? workspace.sourceMessage : workspace.message,
                       workspace.planningMessage].filter(Boolean).join("\n")
                wrapMode: Text.Wrap
            }
            StackLayout {
                id: surfaceView
                objectName: "surfaceView"
                Layout.fillHeight: true; Layout.fillWidth: true
                currentIndex: window.viewIndex
                Loader { id: boardLoader; sourceComponent: boardView }
                Loader { sourceComponent: tableView }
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
            function focusHeading() { boardTitleGroup.heading.forceActiveFocus() }
            Component.onDestruction: planning.cancel(false)
            readonly property bool wideSplit: window.boardSplit && window.splitLaneCount === 2
            readonly property bool narrowSplit: window.boardSplit && !wideSplit
            spacing: 12
            Flow {
                id: boardToolbar
                Layout.fillWidth: true
                Layout.preferredHeight: implicitHeight
                Layout.bottomMargin: 2
                spacing: 8
                WorkspaceSummary {
                    id: boardTitleGroup
                    viewName: "Board"
                    resultCount: window.visibleTasks.length
                }
                Item {
                    readonly property real availableSpace: boardToolbar.width - boardTitleGroup.width - 120 - (readAll.visible ? 116 : 0) - (readAll.visible ? 24 : 16)
                    visible: availableSpace >= 0; width: Math.max(0, availableSpace); height: 28
                }
                MarkAllRead { id: readAll; objectName: "markAllAsRead" }
                OpenTasks { objectName: "boardOpenTasks"; width: 120; height: 28 }
            }
            Flow {
                visible: window.boardSplit && !window.searching && window.activeCount > 0
                Layout.fillWidth: true
                Layout.preferredHeight: implicitHeight
                Layout.leftMargin: board.wideSplit ? 2 : 0
                Layout.bottomMargin: 0
                spacing: 2
                Repeater {
                    model: window.lanes
                    ToolButton {
                        id: laneCount
                        required property var modelData
                        background: Rectangle { radius: 4; color: laneCount.hovered ? window.surface : "transparent"; border.color: laneCount.activeFocus ? window.mint : "transparent" }
                        readonly property int count: window.taskRows.filter(row => row.status === modelData.id).length
                        text: modelData.name + " " + count
                        enabled: count > 0
                        font.pixelSize: 11
                        palette.buttonText: window.boardLaneId === modelData.id ? window.textColor : window.muted
                        topPadding: 2; bottomPadding: 2
                        padding: 2
                        onClicked: window.boardLaneId = modelData.id
                    }
                }
                Repeater {
                    model: window.boardSplit && !window.searching ? [-1, 1] : []
                    ToolButton {
                        id: laneArrow
                        required property int modelData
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
                        height: 22
                        Accessible.name: modelData < 0 ? "Previous column" : "Next column"
                        width: 20
                        enabled: modelData < 0 ? window.firstSplitLane > 0
                                               : window.firstSplitLane + window.splitLaneCount < window.splitLanes.length
                        onClicked: window.boardLaneId = window.splitLanes[window.firstSplitLane + modelData].id
                    }
                }
            }
            Rectangle { objectName: "boardHeaderDivider"; Layout.fillWidth: true; height: 1; color: window.edge }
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
                objectName: "boardColumns"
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
                    width: columns.contentWidth; height: columns.height; spacing: 12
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
                            Layout.fillHeight: true; Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredWidth: 170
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
                                explicitVerticalWheel: columns.contentWidth > columns.width
                                projectPath: workspace.current
                                laneId: lane.modelData.id
                                anchorStore: window.boardScrollAnchors
                                Layout.topMargin: board.wideSplit ? 16 : window.boardSplit ? 14 : 0
                                objectName: "boardLane-" + lane.modelData.id
                                Layout.fillWidth: true; Layout.fillHeight: true
                                model: lane.rows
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
                                        enabled: !window.modalDrawer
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
                                        ? Math.max(tileBody.implicitHeight + 24, window.shownId === tile.modelData.id ? 192 : 154)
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
                                        radius: window.boardSplit ? 10 : 8; color: window.shownId === tile.modelData.id ? "#211d1c" : tile.hovered ? "#242424" : window.panel
                                        border.color: tile.activeFocus ? window.mint : window.shownId === tile.modelData.id ? "#b44e4d" : window.edge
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
                                            color: window.shownId === tile.modelData.id ? "#eab658" : window.muted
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
            id: table
            objectName: "table"
            spacing: 12
            readonly property bool compact: width < 476
            Flow {
                id: tableToolbar
                Layout.fillWidth: true
                // Flow width is assigned by its parent; its spacer must not set the layout size hint.
                Layout.preferredWidth: 0
                Layout.preferredHeight: implicitHeight
                Layout.bottomMargin: 2
                spacing: 8
                WorkspaceSummary {
                    id: tableTitleGroup
                    viewName: "Table"
                    resultCount: window.tableRows.length
                }
                Item {
                    readonly property real availableSpace: tableToolbar.width - tableTitleGroup.width
                        - dueControl.width - tableOpenTasks.width - (table.compact ? 34 + 32 : 24)
                        - (tableReadAll.visible ? tableReadAll.width + tableToolbar.spacing : 0)
                    visible: availableSpace >= 0; width: Math.max(0, availableSpace); height: 28
                }
                ComboBox {
                    id: dueControl
                    objectName: "dueFilter"; width: 116; height: 28
                    model: ["All", "With due", "No due"]; currentIndex: window.dueFilter
                    displayText: "Due: " + currentText
                    Accessible.name: "Filter by due date"
                    contentItem: Label { text: dueControl.displayText; leftPadding: 10; rightPadding: 20 }
                    indicator: Image { source: "qrc:/ergasis/review-down.svg"; x: dueControl.width - 18; anchors.verticalCenter: parent.verticalCenter }
                    background: Rectangle { radius: 5; color: window.surface; border.color: dueControl.visualFocus ? window.mint : window.edge }
                    onActivated: index => window.dueFilter = index
                }
                Action {
                    visible: table.compact; objectName: "sortDueCompact"
                    implicitWidth: 34; implicitHeight: 28
                    text: window.dueAscending ? "↑" : "↓"; Accessible.name: "Sort by due date"
                    labelColor: window.mint
                    background: Rectangle { radius: 5; color: window.surface; border.color: parent.visualFocus ? window.mint : window.edge }
                    onClicked: window.toggleDueSort()
                }
                MarkAllRead {
                    id: tableReadAll
                    objectName: "tableMarkAllAsRead"
                    focusTarget: dueControl
                    scopeHint: "Applies to all active tasks in this project, including tasks hidden by the Due filter."
                    ToolTip {
                        id: readScopeTooltip
                        parent: tableReadAll
                        text: tableReadAll.scopeHint
                        visible: tableReadAll.visible && tableReadAll.enabled && (tableReadAll.hovered || tableReadAll.visualFocus)
                        delay: 450
                        margins: 8; padding: 12; height: 32
                        x: tableReadAll.width + 128 - width; y: -height - 6
                        contentItem: Label { text: readScopeTooltip.text; font.pixelSize: 12 }
                        background: Rectangle { radius: 6; color: "#272727"; border.color: "#484848" }
                    }
                }
                OpenTasks { id: tableOpenTasks; objectName: "tableOpenTasks"; width: 120; height: 28 }
            }
            Rectangle { objectName: "tableHeaderDivider"; Layout.fillWidth: true; height: 1; color: window.edge }
            Flickable {
                id: tableScroll
                objectName: "tableScroll"
                Layout.fillWidth: true; Layout.fillHeight: true
                contentWidth: Math.max(width, 476); contentHeight: height
                clip: true; flickableDirection: Flickable.HorizontalFlick
                ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                ColumnLayout {
                    width: tableScroll.contentWidth; height: tableScroll.height; spacing: 0
                    Row {
                        id: tableHeader
                        readonly property var columns: window.tableMetrics(width)
                        readonly property int inset: width >= 640 ? 12 : 6
                        Layout.fillWidth: true; Layout.preferredHeight: 34
                        Label { text: "ID"; width: tableHeader.columns.id; height: parent.height; leftPadding: tableHeader.inset; color: window.muted }
                        Label { text: "Task"; width: tableHeader.columns.task; height: parent.height; leftPadding: tableHeader.inset; color: window.muted }
                        Label {
                            objectName: "tableChangesHeader"
                            text: "Changes"; width: tableHeader.columns.changes; height: parent.height
                            horizontalAlignment: Text.AlignHCenter; color: window.muted
                        }
                        Label { text: "Status"; width: tableHeader.columns.status; height: parent.height; leftPadding: tableHeader.inset; color: window.muted }
                        Action {
                            id: dueHeading
                            objectName: "sortDue"; width: tableHeader.columns.due; height: parent.height
                            text: "Due " + (window.dueAscending ? "↑" : "↓")
                            Accessible.name: "Sort by due date"; enabled: !table.compact
                            contentItem: Label { text: dueHeading.text; leftPadding: tableHeader.inset; color: window.muted }
                            onClicked: window.toggleDueSort()
                        }
                    }
                    ListView {
                        id: rowsView
                        objectName: "tableRows"
                        Layout.fillWidth: true; Layout.fillHeight: true
                        clip: true; model: []
                        property string modelContext: ""
                        function refreshRows() {
                            const next = window.tableRows
                            const context = JSON.stringify([String(workspace.current), search.text.trim().toLocaleLowerCase(),
                                window.dueFilter, window.dueAscending])
                            const preserve = modelContext === context && model.length === next.length
                                && model.every((task, index) => task.id === next[index].id)
                            const previousIndex = currentIndex, previousY = contentY
                            modelContext = context
                            model = next
                            if (preserve) {
                                currentIndex = previousIndex
                                forceLayout()
                                contentY = Math.max(originY, Math.min(previousY, originY + Math.max(0, contentHeight - height)))
                            }
                        }
                        Component.onCompleted: refreshRows()
                        Connections {
                            target: window
                            function onTableRowsChanged() { rowsView.refreshRows() }
                        }
                        ScrollBar.vertical: ScrollBar {}
                        delegate: TaskRow {
                            required property var modelData
                            objectName: "tableTask-" + modelData.id
                            width: ListView.view.width; task: modelData
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: modalBackdrop
        objectName: "modalBackdrop"
        anchors.fill: parent
        visible: window.modalDrawer
        color: Qt.rgba(16 / 255, 16 / 255, 16 / 255, 0.54)
        z: 4
        MouseArea {
            objectName: "modalDismissArea"
            width: window.shownCard ? window.shownCard.x : 0
            height: parent.height
            acceptedButtons: Qt.LeftButton
            preventStealing: true
            property point pressPoint: Qt.point(0, 0)
            property int pressGeneration: -1
            property string pressProject: ""
            property bool moved: false
            onPressed: mouse => {
                pressPoint = Qt.point(mouse.x, mouse.y)
                pressGeneration = window.modalGeneration
                pressProject = String(workspace.current)
                moved = false
            }
            onPositionChanged: mouse => {
                if (pressed && (Math.abs(mouse.x - pressPoint.x) > Qt.styleHints.startDragDistance
                                || Math.abs(mouse.y - pressPoint.y) > Qt.styleHints.startDragDistance)) moved = true
            }
            onClicked: mouse => {
                if (!moved && containsMouse && pressGeneration === window.modalGeneration
                    && pressProject === String(workspace.current)) window.dismissModal()
            }
            onWheel: wheel => { wheel.accepted = true }
        }
    }

    Rectangle {
        id: removalNotice
        objectName: "splitProjectRemoveError"
        readonly property var entry: workspace.projects.find(item => item.selected && (!!item.removeError
            || !!window.removalErrors[String(item.path)])) || null
        readonly property var errorState: entry ? (window.removalErrors[String(entry.path)] || ({})) : ({})
        visible: !!entry && window.modalDrawer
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
            visible: window.shownId === taskId
            z: 5
            embedded: false
            docked: true
            width: full ? (window.width >= 1200 ? window.width - sidebar.width : window.width)
                        : (window.width >= 1200 ? Math.round(window.width * 0.49) : window.width - sidebar.width)
            x: window.width - width
            y: 0
            height: window.contentItem.height
            onHideRequested: if (workspace.current === projectPath) window.hideCard(taskId)
            onPinRequested: if (workspace.current === projectPath) window.pin(taskId)
            onCloseRequested: if (workspace.current === projectPath) window.closeCard(taskId)
            onTaskRemoved: if (workspace.current === projectPath) window.removeCard(taskId)
            onTaskRequested: id => { if (workspace.current === projectPath) window.showTask(id) }
        }
    }
}
