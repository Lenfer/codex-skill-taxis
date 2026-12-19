import QtQuick
import QtQuick.Controls.Basic

// The lane exists throughout the board session, even when its column is hidden.
ListView {
    id: laneList
    required property string projectPath
    required property string laneId
    required property var anchorStore
    readonly property string anchorKey: JSON.stringify([projectPath, laneId])
    readonly property alias scrollbar: verticalBar
    property bool explicitVerticalWheel: false
    property bool ready: false
    property bool restoring: false
    property bool manualScroll: false
    property bool snapshotting: false
    property int revision: 0

    clip: true
    spacing: 0
    ScrollBar.vertical: ScrollBar {
        id: verticalBar
        width: 4
        objectName: laneList.objectName + "-scrollbar"
        onPressedChanged: {
            if (pressed)
                laneList.beginManualScroll()
        }
    }
    Timer {
        id: correction
        interval: 16
        property int ticket: 0
        property int row: 0
        property real offset: 0
        property int attempt: 0
        onTriggered: laneList.adjust(ticket, row, offset, attempt)
    }
    WheelHandler {
        target: null
        orientation: Qt.Vertical
        blocking: laneList.explicitVerticalWheel
        onWheel: event => {
            laneList.beginManualScroll()
            if (!laneList.explicitVerticalWheel) return
            // A horizontally clipped board must still dispatch pure vertical
            // wheel input to its lane after a modal disable/enable cycle.
            // The default native lane moves 72 px per notch with three wheel
            // scroll lines. Preserve that line step, use exact trackpad pixels.
            const delta = event.pixelDelta.y || event.angleDelta.y / 120 * Qt.styleHints.wheelScrollLines * 24
            const maximum = laneList.originY + Math.max(0, laneList.contentHeight - laneList.height)
            laneList.contentY = Math.max(laneList.originY, Math.min(maximum, laneList.contentY - delta))
        }
    }

    function rememberPosition() {
        if (!ready || restoring || !visible || width <= 0 || height <= 0 || !model || count === 0)
            return
        let first = null
        for (const item of contentItem.children) {
            if (item.boardRow !== true || item.height <= 0 || item.y + item.height <= contentY
                    || item.y >= contentY + height)
                continue
            if (!first || item.y < first.y)
                first = item
        }
        if (first) {
            anchorStore[anchorKey] = {
                id: first.modelData.id,
                offset: first.y - contentY,
                index: first.index,
                order: model.map(row => row.id)
            }
        }
    }

    function rememberManualPosition() {
        if (snapshotting || restoring || !visible)
            return
        snapshotting = true
        forceLayout()
        rememberPosition()
        snapshotting = false
    }

    function rememberLater() {
        const ticket = revision
        Qt.callLater(() => {
            if (ticket !== revision)
                return
            rememberPosition()
            if (!moving && !verticalBar.pressed)
                manualScroll = false
        })
    }

    function beginManualScroll() {
        ++revision
        correction.stop()
        restoring = false
        manualScroll = true
        rememberLater()
    }

    function anchorIndex(saved) {
        if (!saved)
            return 0
        const ids = model.map(row => row.id)
        const index = ids.indexOf(saved.id)
        if (index >= 0)
            return index
        for (let i = saved.index + 1; i < saved.order.length; ++i) {
            const next = ids.indexOf(saved.order[i])
            if (next >= 0)
                return next
        }
        for (let i = saved.index - 1; i >= 0; --i) {
            const previous = ids.indexOf(saved.order[i])
            if (previous >= 0)
                return previous
        }
        return Math.min(saved.index, count - 1)
    }

    function requestRestore() {
        if (!ready)
            return
        const ticket = ++revision
        correction.stop()
        restoring = true
        manualScroll = false
        if (!model || model.length === 0) {
            delete anchorStore[anchorKey]
            restoring = false
            return
        }
        if (!visible || width <= 0 || height <= 0)
            return
        Qt.callLater(() => restore(ticket))
    }

    function restore(ticket) {
        if (ticket !== revision || !restoring || !visible)
            return
        if (!count) {
            delete anchorStore[anchorKey]
            restoring = false
            return
        }
        forceLayout()
        const saved = anchorStore[anchorKey]
        const index = anchorIndex(saved)
        positionViewAtIndex(index, ListView.Beginning)
        forceLayout()
        adjust(ticket, index, saved ? saved.offset : 0, 0)
    }

    function adjust(ticket, index, offset, attempt) {
        if (ticket !== revision || !restoring || !visible)
            return
        forceLayout()
        const item = itemAtIndex(index)
        if (item) {
            const limitedOffset = Math.max(offset, -Math.max(0, item.height - Math.min(1, item.height)))
            const maximum = originY + Math.max(0, contentHeight - height)
            contentY = Math.max(originY, Math.min(maximum, item.y - limitedOffset))
            forceLayout()
        }
        // Delegate wrapping and ListView's content-height estimates can settle on later passes.
        if (attempt < 4) {
            correction.ticket = ticket
            correction.row = index
            correction.offset = offset
            correction.attempt = attempt + 1
            correction.restart()
        } else {
            restoring = false
            rememberPosition()
        }
    }

    onContentYChanged: {
        if (!restoring && !snapshotting) {
            if (manualScroll || moving || verticalBar.pressed)
                rememberManualPosition()
            rememberLater()
        }
    }
    onMovementStarted: beginManualScroll()
    onMovementEnded: {
        rememberManualPosition()
        rememberLater()
    }
    onModelChanged: requestRestore()
    onWidthChanged: requestRestore()
    onHeightChanged: requestRestore()
    onVisibleChanged: requestRestore()
    onAnchorKeyChanged: requestRestore()
    Component.onCompleted: {
        ready = true
        requestRestore()
    }
}
