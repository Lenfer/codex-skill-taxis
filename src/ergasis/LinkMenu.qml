import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Popup {
    id: menu
    required property ApplicationWindow host
    signal taskRequested(string id)
    property Item trigger
    property string projectPath
    property string originId
    property var entries: []
    property bool leftSide: false
    property var tasksById: new Map()
    property bool stacked: false
    property string fixedHeading: ""
    property real anchorLeft
    property real anchorTop
    property real anchorBottom
    property var unavailable: []
    readonly property int lineHeight: stacked ? 64 : 42
    readonly property int maxHeight: 338
    readonly property int headerHeight: fixedHeading ? (stacked ? 46 : 42) : 0
    readonly property int headings: entries.filter(entry => entry.heading).length
    readonly property int desiredHeight: headerHeight + entries.length * lineHeight + headings * 42 + (stacked ? 36 : 18)
    readonly property real below: parent.height - anchorBottom - 12
    readonly property real above: anchorTop - 12
    readonly property bool upwards: below < Math.min(desiredHeight, maxHeight) && above > below
    parent: Overlay.overlay
    objectName: "boardLinks"
    focus: true
    modal: true
    dim: false
    padding: 0
    margins: 8
    width: Math.min(388, parent.width - 16)
    height: Math.min(desiredHeight, maxHeight, Math.max(1, upwards ? above : below))
    x: Math.max(8, Math.min(anchorLeft, parent.width - width - 8))
    y: upwards ? anchorTop - height - 4 : anchorBottom + 4
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Rectangle { color: host.surface; radius: 11; border.color: "#393e3e" }

    // Keep the list of IDs stable while the project watcher rebuilds the board.
    // The lookup is live so a removed target cannot open a different card.
    function refreshLookup() {
        const tasks = new Map()
        for (const task of workspace.tasks)
            tasks.set(task.id, task.caption)
        tasksById = tasks
    }
    function showLinks(button, tile, task, left) {
        projectPath = workspace.current
        originId = task.id
        leftSide = left
        trigger = button
        anchorLeft = tile.mapToItem(parent, 0, 0).x
        anchorTop = button.mapToItem(parent, 0, 0).y
        anchorBottom = anchorTop + button.height
        refreshLookup()
        const groups = left ? [["Parent", task.parents], ["Tasks depending on " + task.id, task.blocks]]
                            : [["Children · " + task.children.length, task.children], ["Dependencies of " + task.id, task.dependsOn]]
        const present = groups.filter(group => group[1].length)
        if (!present.length)
            return
        const rows = []
        fixedHeading = present.length === 1 ? present[0][0] : ""
        for (const [title, ids] of present) {
            for (const id of ids) {
                rows.push({key: id, heading: !fixedHeading && id === ids[0] ? title : "",
                           known: tasksById.has(id)})
            }
        }
        unavailable = []
        stacked = rows.length > 4 || rows.some(row => row.key.length > 7 || (tasksById.get(row.key) || "").length > 36)
        entries = rows
        open()
        list.currentIndex = rows.findIndex(row => tasksById.has(row.key))
        list.positionViewAtBeginning()
        list.forceActiveFocus()
    }
    function isTrigger(taskId, left) {
        return visible && originId === taskId && leftSide === left
    }
    function enabledAt(i) {
        return i >= 0 && i < entries.length && !unavailable.includes(entries[i].key) && tasksById.has(entries[i].key)
    }
    function step(delta) {
        for (let i = list.currentIndex + delta; i >= 0 && i < entries.length; i += delta) {
            if (enabledAt(i)) {
                list.currentIndex = i
                list.positionViewAtIndex(i, ListView.Contain)
                break
            }
        }
    }
    function choose(i) {
        if (!enabledAt(i))
            return
        const id = entries[i].key
        if (!workspace.taskAvailable(id)) {
            unavailable = unavailable.concat([id])
            return
        }
        close()
        taskRequested(id)
    }
    onClosed: {
        if (trigger && trigger.visible && trigger.task.id === originId)
            trigger.forceActiveFocus()
        trigger = null
        entries = []
        tasksById = new Map()
    }
    Connections {
        target: workspace
        enabled: menu.visible
        function onChanged() {
            menu.refreshLookup()
            if (workspace.current !== menu.projectPath || !menu.tasksById.has(menu.originId))
                menu.close()
        }
    }
    Connections {
        target: menu.host
        enabled: menu.visible
        function onWidthChanged() { menu.close() }
        function onHeightChanged() { menu.close() }
    }
    contentItem: Item {
        objectName: "linkMenuBody"
        RowLayout {
            visible: !!menu.fixedHeading
            x: 16
            width: parent.width - 32
            height: menu.headerHeight
            Label {
                text: menu.fixedHeading
                color: host.mint
                font.pixelSize: 13
                font.weight: Font.DemiBold
                elide: Text.ElideMiddle
                Layout.fillWidth: true
            }
            Label {
                visible: list.contentHeight > list.height
                readonly property int first: Math.max(0, Math.floor((list.contentY - list.originY) / menu.lineHeight))
                text: (first + 1) + "–" + Math.min(list.count, first + Math.ceil(list.height / menu.lineHeight)) + " of " + list.count
                color: host.muted
                font.pixelSize: 12
            }
        }
        ListView {
            id: list
            objectName: "linkMenuList"
            x: 8
            width: parent.width - 16
            y: menu.headerHeight
            height: Math.max(0, parent.height - y - (menu.stacked && menu.fixedHeading ? 36 : 12))
            snapMode: menu.fixedHeading ? ListView.SnapToItem : ListView.NoSnap
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: menu.entries
            keyNavigationEnabled: false
            Keys.onDownPressed: menu.step(1)
            Keys.onUpPressed: menu.step(-1)
            Keys.onReturnPressed: menu.choose(currentIndex)
            Keys.onEnterPressed: menu.choose(currentIndex)
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: Column {
                id: row
                required property var modelData
                required property int index
                readonly property bool available: menu.enabledAt(index)
                readonly property string caption: available ? menu.tasksById.get(modelData.key)
                    : modelData.known && !menu.tasksById.has(modelData.key) ? "Task deleted" : "Task unavailable"
                width: list.width - (list.contentHeight > list.height ? 10 : 0)
                Item {
                    width: parent.width
                    visible: !!row.modelData.heading
                    height: 42
                    Rectangle { visible: row.index > 0; x: 8; width: parent.width - 16; height: 1; color: "#363939" }
                    Label {
                        x: 9; width: parent.width - 18; anchors.verticalCenter: parent.verticalCenter
                        text: row.modelData.heading; color: host.mint; elide: Text.ElideMiddle
                        font.pixelSize: 13; font.weight: Font.DemiBold
                    }
                }
                ItemDelegate {
                    id: entry
                    objectName: "linkTarget-" + row.modelData.key
                    width: parent.width
                    height: menu.lineHeight
                    enabled: row.available
                    focusPolicy: Qt.NoFocus
                    hoverEnabled: true
                    onHoveredChanged: if (hovered) list.currentIndex = row.index
                    onClicked: menu.choose(row.index)
                    readonly property bool selected: row.index === list.currentIndex
                    Accessible.name: row.modelData.key + " " + row.caption
                    ToolTip.visible: hovered && (title.truncated || keyLabel.truncated)
                    ToolTip.text: Accessible.name
                    ToolTip.delay: 400
                    background: Rectangle {
                        y: 2
                        height: entry.height - 4
                        radius: 6
                        color: !row.available ? "#30291d" : entry.selected ? "#243635" : "transparent"
                    }
                    padding: 0
                    contentItem: Item {
                        Label {
                            id: keyLabel
                            x: 9; y: menu.stacked ? 7 : Math.round((parent.height - height) / 2)
                            width: menu.stacked ? parent.width - 40 : 57
                            text: row.modelData.key; elide: Text.ElideMiddle
                            font.family: host.monoFontFamily; font.pixelSize: menu.stacked ? 11 : 12
                            color: !row.available ? "#eab658" : entry.selected ? host.mint : host.muted
                        }
                        Label {
                            id: title
                            x: menu.stacked ? 9 : 69
                            y: menu.stacked ? 24 : Math.round((parent.height - height) / 2)
                            width: parent.width - x - 29
                            text: row.caption; textFormat: Text.PlainText
                            font.pixelSize: menu.stacked ? 13 : 14
                            color: row.available ? host.textColor : "#eab658"
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                        Label {
                            anchors.right: parent.right; anchors.rightMargin: 10; anchors.verticalCenter: parent.verticalCenter
                            visible: row.available
                            text: "›"; font.pixelSize: 18; color: entry.selected ? host.mint : host.muted
                        }
                    }
                }
            }
        }
    }
}
