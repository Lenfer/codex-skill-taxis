import QtQuick
import QtQuick.Controls.Basic

Item {
    id: drag
    objectName: "boardPlanningDrag"
    required property var workspaceModel
    required property var hostWindow
    property Item sourceLane
    property Item sourceTile
    property Item plannedLane
    property Item viewport
    property string projectPath: ""
    property string taskId: ""
    property string revision: ""
    property string caption: ""
    property point hotspot: Qt.point(0, 0)
    property int geometryRevision: 0
    readonly property bool dragging: taskId !== ""
    readonly property bool narrow: dragging && hostWindow.boardSplit && hostWindow.splitLaneCount === 1
    readonly property bool eligible: dragging && hit(hotspot, geometryRevision)
    readonly property bool sourceHovered: dragging && sourceTile && sourceLane && viewport && sourceHit(hotspot, geometryRevision, sourceLane.taskViewport.contentY)
    readonly property alias narrowHost: narrowHost
    readonly property int cursor: eligible || sourceHovered ? Qt.ClosedHandCursor : Qt.ForbiddenCursor
    onSourceTileChanged: if (dragging && !sourceTile) cancel()

    visible: dragging
    z: 100
    function inside(item, p) {
        const local = item.mapFromItem(drag, p.x, p.y)
        return local.x >= 0 && local.x < item.width && local.y >= 0 && local.y < item.height
    }
    function sourceHit(p, geometry, vertical) {
        return inside(viewport, p) && inside(sourceLane.taskViewport, p) && inside(sourceTile, p)
    }
    function hit(p, geometry) {
        const lane = plannedLane
        if (hostWindow.modalDrawer || !lane || !lane.visible || !viewport)
            return false
        const at = lane.mapFromItem(drag, p.x, p.y)
        if (at.x < -6 || at.x >= lane.width + 6 || at.y < lane.targetTop || at.y >= lane.targetBottom)
            return false
        if (!inside(targetClip, p))
            return false
        const bar = lane.targetScrollbar
        return !bar || !bar.visible || !inside(bar, p)
    }
    function begin(tile, lane, position) {
        if (dragging || hostWindow.modalDrawer || tile.modelData.status !== "backlog")
            return
        sourceTile = tile
        sourceLane = lane
        projectPath = workspaceModel.current
        revision = tile.modelData.revision
        caption = tile.modelData.caption
        hotspot = mapFromItem(null, position.x, position.y)
        taskId = tile.modelData.id
        geometryRevision++
    }
    function move(position) {
        if (dragging)
            hotspot = mapFromItem(null, position.x, position.y)
    }
    function release(position) {
        if (!dragging)
            return
        move(position)
        const accepted = hit(hotspot, geometryRevision)
        const path = projectPath
        const id = taskId
        const version = revision
        const source = sourceTile
        const lane = sourceLane
        const index = source ? source.index : -1
        cancel(false)
        if (!accepted) {
            restoreFocus(source, id, path)
            return
        }
        const saved = workspaceModel.planBacklog(path, id, version)
        Qt.callLater(() => {
            if (!canRestoreFocus(path))
                return
            if (saved && lane && lane.visible)
                lane.focusVisibleNeighbor(index)
            else
                restoreFocus(source, id, path)
        })
    }
    function canRestoreFocus(path) {
        return hostWindow.active && !hostWindow.modalDrawer && hostWindow.viewIndex === 0 && !hostWindow.searching &&
                workspaceModel.current === path
    }
    function restoreFocus(source, id, path) {
        if (!canRestoreFocus(path))
            return
        if (source && source.visible && source.modelData.id === id)
            source.forceActiveFocus()
        else
            hostWindow.focusBoard()
    }
    function cancel(restore) {
        const source = sourceTile
        const id = taskId
        const path = projectPath
        taskId = ""
        sourceLane = null
        sourceTile = null
        if (id !== "" && restore !== false)
            restoreFocus(source, id, path)
    }

    Shortcut {
        sequence: "Escape"
        enabled: drag.dragging
        context: Qt.ApplicationShortcut
        onActivated: drag.cancel()
    }
    Connections {
        target: drag.sourceTile
        function onModelDataChanged() {
            if (drag.dragging && drag.sourceTile.modelData.id !== drag.taskId) drag.cancel()
        }
    }
    Connections {
        target: hostWindow
        function onActiveChanged() { if (!hostWindow.active) drag.cancel(false) }
        function onViewIndexChanged() { drag.cancel(false) }
        function onDrawerIdChanged() { drag.cancel(false) }
        function onActiveIdChanged() { drag.cancel(false) }
        function onSearchingChanged() { drag.cancel(false) }
    }
    Timer {
        id: successNotice
        interval: 3000
        onTriggered: {
            if (drag.dragging) restart()
            else workspaceModel.clearPlanningMessage()
        }
    }
    Connections {
        target: workspaceModel
        function onPlanningMessageChanged() {
            if (workspaceModel.planningMessage.endsWith(" moved to Planned"))
                successNotice.restart()
            else successNotice.stop()
        }
        function onChanged() {
            if (drag.dragging && drag.projectPath !== workspaceModel.current) drag.cancel(false)
        }
    }

    Rectangle {
        visible: drag.narrow
        x: hostWindow.boardPaneWidth
        y: 54
        width: parent.width - x
        height: parent.height - y
        color: "#101010"
        opacity: 0.57
    }
    Item {
        id: narrowHost
        visible: drag.narrow
        x: { const geometry = drag.geometryRevision; return drag.sourceLane ? drag.sourceLane.mapToItem(drag, drag.sourceLane.width + 13, 0).x - 12 : 0 }
        y: { const geometry = drag.geometryRevision; return drag.sourceLane ? drag.sourceLane.mapToItem(drag, 0, 0).y - 12 : 0 }
        width: drag.sourceLane ? drag.sourceLane.width + 28 : 0
        height: parent.height - y
        Rectangle { anchors.fill: parent; color: "#101010" }
        Rectangle { anchors.right: parent.right; height: parent.height; width: 1; color: "#2b2b2b" }
    }
    Item {
        id: targetClip
        visible: drag.dragging && drag.plannedLane && drag.plannedLane.visible
        readonly property int sidePadding: hostWindow.boardSplit && !drag.narrow ? 6 : 0
        x: { const geometry = drag.geometryRevision; return drag.narrow ? narrowHost.x : drag.viewport ? drag.viewport.mapToItem(drag, 0, 0).x - sidePadding : 0 }
        y: { const geometry = drag.geometryRevision; return drag.narrow ? narrowHost.y : drag.viewport ? drag.viewport.mapToItem(drag, 0, 0).y : 0 }
        width: drag.narrow ? narrowHost.width : drag.viewport ? drag.viewport.width + 2 * sidePadding : 0
        height: drag.narrow ? narrowHost.height : drag.viewport ? drag.viewport.height + 4 : 0
        clip: true
        Rectangle {
            objectName: "plannedDropOutline"
            x: { const geometry = drag.geometryRevision; return drag.plannedLane ? drag.plannedLane.mapToItem(drag, -6, 0).x - targetClip.x : 0 }
            y: { const geometry = drag.geometryRevision; return drag.plannedLane ? drag.plannedLane.mapToItem(drag, 0, drag.plannedLane.titleBaseline + 8).y - targetClip.y : 0 }
            width: drag.plannedLane ? drag.plannedLane.width + 12 : 0
            height: drag.plannedLane ? Math.max(0, drag.plannedLane.targetBottom - drag.plannedLane.titleBaseline - 8) : 0
            radius: 10
            color: "transparent"
            border.width: drag.eligible ? 2 : 1
            border.color: drag.eligible ? hostWindow.mint : "#4f847e"
        }
    }
    BoardDraggingPreview {
        id: preview
        hostWindow: drag.hostWindow
        hotspot: drag.hotspot
        taskId: drag.taskId
        caption: drag.caption
    }
}
