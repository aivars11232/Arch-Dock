import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Window
import org.kde.kirigami as Kirigami

// Shared content only. The host supplies positioning, optional pictures of
// the windows, and the action callback; this component never talks to the
// desktop. With pictures it is laid out as Plasma's own task manager lists
// windows: a tile for each, its title over its picture, side by side or one
// below another. Without them it is a list of titles.
QQC2.Pane {
    id: root

    property var windows: []
    property string applicationTitle: ""
    property string selectedWindowId: ""
    property Component thumbnailDelegate: null
    // Whether the windows' pictures can be shown: tiles leave room for them
    // before the first one arrives.
    property bool pictures: thumbnailDelegate !== null
    property bool sideBySide: true
    // The arrow keys' window is lit; a list opened by the pointer lights only
    // what the pointer is on.
    property bool selectionShown: true
    // The size of the screen it opens on.
    property size screenSize: Qt.size(Screen.width, Screen.height)
    readonly property int windowCount: windows ? windows.length : 0
    signal activateRequested(string windowId)
    signal actionRequested(string windowId, string action)
    signal dismissRequested()

    objectName: "windowPreviewPopup"
    implicitWidth: pictures ? listWidth : 340
    implicitHeight: pictures ? listHeight : heading.implicitHeight + listHeight + 24
    padding: pictures ? 0 : 8
    // The popup it stands in is its background.
    background: null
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
    readonly property int rowHeight: pictures
        ? inset + Math.max(buttonHeight, heading.implicitHeight + titleLines * titleLineHeight) + pictureHeight
        : 52
    // As large as Plasma's.
    readonly property int tileWidth: Kirigami.Units.gridUnit * 16
    readonly property int pictureHeight: Kirigami.Units.gridUnit * 8
    readonly property int inset: Kirigami.Units.smallSpacing * 2
    readonly property int buttonWidth: pictures ? 32 : 36
    readonly property int buttonHeight: pictures ? 32 : 40
    readonly property int tileGap: pictures ? Kirigami.Units.gridUnit : 0
    readonly property bool alongWidth: pictures && sideBySide
    readonly property real allTiles: windowRows.count * (alongWidth ? tileWidth : rowHeight)
        + Math.max(0, windowRows.count - 1) * tileGap
    readonly property real longest: !pictures ? 320
        : (alongWidth ? screenSize.width : screenSize.height) - 2 * Kirigami.Units.gridUnit
    // A list that does not fit has its scroll bar beside its tiles, or below
    // them, never over their buttons.
    readonly property real barWidth: !alongWidth && allTiles > longest ? downBar.width : 0
    readonly property real listWidth: alongWidth ? Math.min(allTiles, longest) : tileWidth + barWidth
    readonly property real listHeight: !alongWidth ? Math.min(allTiles, longest)
        : rowHeight + (allTiles > longest ? acrossBar.height : 0)
    // Every tile keeps room for as many lines as the longest title takes, up
    // to two, so that the pictures stand level. Letters the font lacks come from
    // another one, whose lines may be taller: all the titles set in one line
    // tell how tall.
    readonly property int titleLineHeight: Math.ceil(Math.max(titleMetrics.lineSpacing, titleLine.implicitHeight))
    Text {
        id: titleLine
        visible: false
        font: Kirigami.Theme.defaultFont
        textFormat: Text.PlainText
        text: root.pictures ? (root.windows || []).map(window => root.tileTitle(window).replace(/\s+/g, " ")).join(" ") : ""
    }
    readonly property int titleLines: {
        const room = tileWidth - 2 * inset - 2 * buttonWidth
        const lengths = (windows || []).map(window => titleMetrics.advanceWidth(tileTitle(window)))
        return Math.max(0, ...lengths) === 0 ? 0 : lengths.some(length => length > room) ? 2 : 1
    }
    FontMetrics { id: titleMetrics; font: Kirigami.Theme.defaultFont }
    // A tile's title: the application's name stands over the first tile, so
    // the title goes without it (" — Dolphin"). The number that tells two
    // equal titles apart ("<2>") stays.
    function tileTitle(window) {
        const title = String(window.title || qsTr("Untitled window"))
        const name = applicationTitle.toLowerCase()
        if (!name.length)
            return title
        if (title.toLowerCase() === name)
            return ""
        const parts = title.match(/^(.*\S)\s+[—–-]\s+(.*?)\s*(<\d+>)?$/)
        return parts && parts[2].toLowerCase().includes(name)
            ? parts[1] + (parts[3] ? " " + parts[3] : "") : title
    }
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
    Keys.onLeftPressed: event => {
        event.accepted = alongWidth
        if (alongWidth) moveSelection(-1)
    }
    Keys.onRightPressed: event => {
        event.accepted = alongWidth
        if (alongWidth) moveSelection(1)
    }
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
        Kirigami.Heading {
            id: heading
            level: 3
            width: parent.width
            visible: !root.pictures
            text: root.applicationTitle
            textFormat: Text.PlainText
            elide: Text.ElideRight
        }
        ListView {
            id: windowList
            objectName: "windowPreviewList"
            width: parent.width
            height: root.listHeight
            model: root.windowRows
            orientation: root.alongWidth ? ListView.Horizontal : ListView.Vertical
            spacing: root.tileGap
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            // The arrows choose among the windows above (moveSelection).
            keyNavigationEnabled: false
            QQC2.ScrollBar.vertical: QQC2.ScrollBar { id: downBar }
            QQC2.ScrollBar.horizontal: QQC2.ScrollBar { id: acrossBar }
            // A list that runs across scrolls by the ordinary wheel too.
            WheelHandler {
                enabled: root.alongWidth && root.allTiles > root.longest
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                onWheel: event => {
                    const furthest = windowList.originX + windowList.contentWidth - windowList.width
                    windowList.contentX = Math.max(windowList.originX, Math.min(furthest,
                        windowList.contentX - (event.angleDelta.x || event.angleDelta.y)))
                }
            }

            delegate: QQC2.ItemDelegate {
                id: row
                required property string windowId
                required property int index
                readonly property var shownWindow: {
                    const index = root.indexForId(windowId)
                    return index < 0 ? ({}) : root.windows[index]
                }
                readonly property color textColor: highlighted || down
                    ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                width: root.pictures ? root.tileWidth : windowList.width - root.barWidth
                height: root.rowHeight
                horizontalPadding: root.inset
                topPadding: root.pictures ? root.inset : 6
                bottomPadding: root.pictures ? root.inset : 6
                objectName: "window-preview-" + row.windowId
                text: String(shownWindow.title || qsTr("Untitled window"))
                    + (shownWindow.minimized ? qsTr(" — Minimized")
                       : shownWindow.active ? qsTr(" — Active") : "")
                enabled: shownWindow.canActivate === true || shownWindow.canMinimize === true
                    || shownWindow.canClose === true
                highlighted: root.selectionShown && row.windowId === root.selectedWindowId
                Accessible.name: text
                onClicked: root.activateWindow(row.windowId)
                // Reached with Tab it is the one Enter goes to.
                onActiveFocusChanged: if (activeFocus) root.selectedWindowId = row.windowId

                contentItem: Item {
                    Column {
                        id: labels
                        anchors { left: parent.left; right: actionButtons.left }
                        y: root.pictures ? 0 : (parent.height - height) / 2
                        Kirigami.Heading {
                            objectName: "window-application-" + row.windowId
                            level: 3
                            width: parent.width
                            visible: root.pictures
                            opacity: row.index === 0 ? 1 : 0
                            text: root.applicationTitle
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: row.textColor
                        }
                        QQC2.Label {
                            objectName: "window-title-" + row.windowId
                            width: parent.width
                            height: root.pictures ? root.titleLines * root.titleLineHeight : implicitHeight
                            text: root.pictures ? root.tileTitle(row.shownWindow) : row.text
                            textFormat: Text.PlainText
                            wrapMode: root.pictures ? Text.Wrap : Text.NoWrap
                            maximumLineCount: root.pictures ? 2 : 1
                            elide: Text.ElideRight
                            verticalAlignment: Text.AlignVCenter
                            color: row.textColor
                            opacity: root.pictures ? 0.75 : 1
                            font.bold: root.pictures && root.windowCount > 1 && row.shownWindow.active === true
                        }
                    }
                    Row {
                        id: actionButtons
                        anchors.right: parent.right
                        y: root.pictures ? 0 : (parent.height - height) / 2
                        spacing: root.pictures ? 0 : 2
                        QQC2.ToolButton {
                            id: stateAction
                            objectName: "window-state-" + row.windowId
                            width: root.buttonWidth; height: root.buttonHeight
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
                            width: root.buttonWidth; height: root.buttonHeight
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
                    Loader {
                        id: thumbnail
                        readonly property string thumbnailWindowId: row.windowId
                        // It is shown from the start: PipeWire pauses an
                        // invisible item, whose first frame would never come.
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                        height: root.pictureHeight - 2 * root.inset
                        active: root.visible && root.thumbnailDelegate !== null
                        sourceComponent: root.thumbnailDelegate
                        onLoaded: {
                            if (item && item.windowId !== undefined)
                                item.windowId = Qt.binding(function() { return thumbnail.thumbnailWindowId })
                        }
                    }
                }
            }
        }
    }
}
