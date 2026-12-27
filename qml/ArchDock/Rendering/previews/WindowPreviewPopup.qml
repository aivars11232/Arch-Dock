import QtQuick
import QtQuick.Controls as QQC2

// Shared content only. The host supplies positioning, optional thumbnails,
// and the action callback; this component never talks to the desktop.
QQC2.Pane {
    id: root

    property var windows: []
    property string applicationTitle: ""
    property string selectedWindowId: ""
    property Component thumbnailDelegate: null
    readonly property int windowCount: windows ? windows.length : 0
    signal activateRequested(string windowId)
    signal actionRequested(string windowId, string action)
    signal dismissRequested()

    objectName: "windowPreviewPopup"
    implicitWidth: 340
    implicitHeight: heading.implicitHeight + listHeight + 24
    padding: 8
    focus: true
    activeFocusOnTab: true

    // The list's rows, by window. A window that changes, comes or goes leaves
    // every other row where it is, with its thumbnail and a press on its
    // buttons, and the list where it was scrolled to: a plain array as the
    // model would make all rows anew, from the top. Each row reads its window
    // from `windows`.
    readonly property ListModel windowRows: ListModel {}
    // The list's height comes from its rows' number: the list itself learns
    // of new rows only with the next frame, and the popup is sized before it
    // is shown.
    readonly property int rowHeight: 52
    readonly property real listHeight: Math.min(windowRows.count * rowHeight, 320)
    function synchronizeRows() {
        const wanted = (windows || []).map(window => String(window.windowId))
        for (let row = windowRows.count - 1; row >= 0; --row) {
            if (!wanted.includes(windowRows.get(row).windowId))
                windowRows.remove(row)
        }
        const otherList = windowRows.count === 0 && wanted.length > 0
        for (let place = 0; place < wanted.length; ++place) {
            let row = place
            while (row < windowRows.count && windowRows.get(row).windowId !== wanted[place])
                ++row
            if (row === windowRows.count)
                windowRows.insert(place, { windowId: wanted[place] })
            else if (row !== place)
                windowRows.move(row, place, 1)
        }
        while (windowRows.count > wanted.length)
            windowRows.remove(windowRows.count - 1)
        // Another application's windows start at the top. The list takes in
        // its new rows first, which it does by itself only with a frame.
        if (otherList && windowList) {
            windowList.forceLayout()
            windowList.positionViewAtBeginning()
        }
    }
    Component.onCompleted: synchronizeRows()

    function indexForId(windowId) {
        const current = windows || []
        for (let index = 0; index < current.length; ++index) {
            if (String(current[index].windowId) === windowId)
                return index
        }
        return -1
    }

    function activateWindow(windowId) {
        const index = indexForId(windowId)
        if (index < 0 || windows[index].canActivate !== true)
            return false
        selectedWindowId = windowId
        activateRequested(windowId)
        return true
    }

    function moveSelection(delta) {
        if (windowCount === 0)
            return
        const previous = indexForId(selectedWindowId)
        const next = Math.max(0, Math.min(windowCount - 1, previous + delta))
        selectedWindowId = String(windows[next].windowId)
        windowList.positionViewAtIndex(next, ListView.Contain)
        // Enter goes to this window now, no more to a button Tab was on.
        windowList.focus = false
    }

    // The keys come to the list itself, not to the button or row in it that
    // had them last (a Pane hands them back to that one).
    function takeKeys() {
        windowList.focus = false
        forceActiveFocus()
    }

    function requestWindowAction(windowId, action) {
        if (action === "activate")
            return activateWindow(windowId)
        const index = indexForId(windowId)
        if (index < 0)
            return false
        const window = windows[index]
        const allowed = action === "close" ? window.canClose === true
            : action === "minimize" ? window.canMinimize === true && !window.minimized
            : action === "restore" && window.canMinimize === true && window.minimized
        if (!allowed)
            return false
        actionRequested(windowId, action)
        return true
    }

    onWindowsChanged: {
        synchronizeRows()
        if (!windows || windows.length === 0) {
            selectedWindowId = ""
            dismissRequested()
        } else if (indexForId(selectedWindowId) < 0) {
            selectedWindowId = String(windows[0].windowId)
        }
    }
    Keys.onEscapePressed: event => {
        dismissRequested()
        event.accepted = true
    }
    Keys.onUpPressed: event => { moveSelection(-1); event.accepted = true }
    Keys.onDownPressed: event => { moveSelection(1); event.accepted = true }
    // Tab from the list itself goes to the lit window's buttons, not to the
    // first window's. (From a button on, Tab never comes up to here.)
    Keys.onTabPressed: event => {
        const row = windowList.itemAtIndex(indexForId(selectedWindowId))
        const next = row ? row.nextItemInFocusChain(true) : null
        if (next)
            next.forceActiveFocus(Qt.TabFocusReason)
        else
            event.accepted = false
    }
    Keys.onReturnPressed: event => { activateWindow(selectedWindowId); event.accepted = true }
    Keys.onEnterPressed: event => { activateWindow(selectedWindowId); event.accepted = true }

    contentItem: Column {
        spacing: 8
        QQC2.Label {
            id: heading
            width: parent.width
            text: root.applicationTitle
            textFormat: Text.PlainText
            font.bold: true
            elide: Text.ElideRight
        }
        ListView {
            id: windowList
            objectName: "windowPreviewList"
            width: parent.width
            height: root.listHeight
            model: root.windowRows
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            // The arrows choose among the windows above (moveSelection).
            keyNavigationEnabled: false
            QQC2.ScrollBar.vertical: QQC2.ScrollBar {}

            delegate: QQC2.ItemDelegate {
                id: row
                required property string windowId
                readonly property var shownWindow: {
                    const index = root.indexForId(windowId)
                    return index < 0 ? ({}) : root.windows[index]
                }
                width: windowList.width
                height: root.rowHeight
                objectName: "window-preview-" + row.windowId
                text: String(shownWindow.title || qsTr("Untitled window"))
                    + (shownWindow.minimized ? qsTr(" — Minimized")
                       : shownWindow.active ? qsTr(" — Active") : "")
                enabled: shownWindow.canActivate === true || shownWindow.canMinimize === true
                    || shownWindow.canClose === true
                highlighted: row.windowId === root.selectedWindowId
                Accessible.name: text
                onClicked: root.activateWindow(row.windowId)
                // Reached with Tab it is the one Enter goes to.
                onActiveFocusChanged: if (activeFocus) root.selectedWindowId = row.windowId

                contentItem: Row {
                    spacing: 8
                    Loader {
                        id: thumbnail
                        readonly property string thumbnailWindowId: row.windowId
                        // PipeWire pauses an invisible item. Allow its first
                        // frame to arrive before reserving thumbnail space.
                        width: item && item.ready === true ? 72 : 0
                        height: 40
                        active: root.visible && root.thumbnailDelegate !== null
                        sourceComponent: root.thumbnailDelegate
                        onLoaded: {
                            if (item && item.windowId !== undefined)
                                item.windowId = Qt.binding(function() { return thumbnail.thumbnailWindowId })
                        }
                        visible: status === Loader.Ready && item !== null
                    }
                    QQC2.Label {
                        width: Math.max(0, parent.width
                            - (thumbnail.width > 0 ? thumbnail.width + 8 : 0)
                            - (actionButtons.visible ? actionButtons.width + 8 : 0))
                        height: parent.height
                        text: row.text
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        verticalAlignment: Text.AlignVCenter
                    }
                    Row {
                        id: actionButtons
                        height: parent.height
                        spacing: 2
                        visible: stateAction.visible || closeAction.visible
                        QQC2.ToolButton {
                            id: stateAction
                            objectName: "window-state-" + row.windowId
                            width: 36; height: 40
                            visible: row.shownWindow.canMinimize === true
                            icon.name: row.shownWindow.minimized ? "window-restore" : "window-minimize"
                            text: row.shownWindow.minimized ? qsTr("Restore") : qsTr("Minimize")
                            display: QQC2.AbstractButton.IconOnly
                            Accessible.name: text + " " + String(row.shownWindow.title || "")
                            QQC2.ToolTip.visible: hovered
                            QQC2.ToolTip.text: text
                            onClicked: root.requestWindowAction(row.windowId,
                                row.shownWindow.minimized ? "restore" : "minimize")
                            onActiveFocusChanged: if (activeFocus) root.selectedWindowId = row.windowId
                            // (By itself a button takes the space bar only.)
                            Keys.onReturnPressed: clicked()
                            Keys.onEnterPressed: clicked()
                        }
                        QQC2.ToolButton {
                            id: closeAction
                            objectName: "window-close-" + row.windowId
                            width: 36; height: 40
                            visible: row.shownWindow.canClose === true
                            icon.name: "window-close"
                            text: qsTr("Close")
                            display: QQC2.AbstractButton.IconOnly
                            Accessible.name: text + " " + String(row.shownWindow.title || "")
                            QQC2.ToolTip.visible: hovered
                            QQC2.ToolTip.text: text
                            onClicked: root.requestWindowAction(row.windowId, "close")
                            onActiveFocusChanged: if (activeFocus) root.selectedWindowId = row.windowId
                            Keys.onReturnPressed: clicked()
                            Keys.onEnterPressed: clicked()
                        }
                    }
                }
            }
        }
    }
}
