import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Window
import QtTest
import ArchDock.Rendering 1.0
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import "../plasma-dock-widget/contents/ui" as DockUi

TestCase {
    id: testCase
    name: "WindowPreviewPopup"
    when: windowShown
    visible: true
    width: 400
    height: 400

    Component { id: popupComponent; WindowPreviewPopup {} }
    // The titles alone, more than fit: their buttons stand beside the bar.
    function test_titlesLeaveRoomForTheirScrollBar() {
        const item = popup()
        const windows = []
        for (let index = 0; index < 9; ++index)
            windows.push({ windowId: "w" + index, title: "Window " + index, active: false,
                minimized: false, canActivate: true, canMinimize: true, canClose: true })
        item.windows = windows
        item.width = Qt.binding(function() { return item.implicitWidth })
        item.height = Qt.binding(function() { return item.implicitHeight })
        verify(waitForRendering(item))
        const list = findChild(item, "windowPreviewList"), bar = list.QQC2.ScrollBar.vertical
        const close = findChild(item, "window-close-w1")
        verify(bar.size < 1)
        verify(close.mapToItem(list, close.width, 0).x <= bar.x, "the button beside the bar")
        item.windows = windows.slice(0, 2)
        tryVerify(function() { return findChild(item, "window-preview-w1").width === list.width }, 2000, "all of it without one")
    }

    Component { id: hostComponent; DockUi.WindowPreviewHost { thumbnailsEnabled: false } }
    Component { id: nameTipComponent; DockUi.NameTipHost {} }
    Component {
        id: anchorWindowComponent
        Window {
            width: 1000; height: 600
            flags: Qt.Tool | Qt.FramelessWindowHint
            visible: true
            Item { objectName: "previewAnchor"; x: 468; y: 268; width: 64; height: 64 }
        }
    }
    // Shaped like the dock's own point for a window list: one pixel on the
    // icon's outward side.
    Component {
        id: pointWindowComponent
        Window {
            width: 1000; height: 600
            flags: Qt.Tool | Qt.FramelessWindowHint
            visible: true
            Item { objectName: "previewPoint"; x: 500; y: 300; width: 1; height: 1 }
        }
    }
    Component {
        id: thumbnailAdapter
        Item {
            id: adapter
            objectName: "thumbnail-" + windowId
            property string windowId: ""
            property bool ready: false
            // Match the platform boundary: a hidden stream cannot deliver
            // the first frame. No image or compositor success is simulated.
            Timer {
                interval: 1
                running: adapter.visible && !adapter.ready && adapter.windowId.length > 0
                onTriggered: adapter.ready = true
            }
        }
    }
    Component {
        id: controllerComponent
        PanelPresentationController { restingState: "open"; transitionDuration: 0 }
    }
    SignalSpy { id: activation; signalName: "activateRequested" }
    SignalSpy { id: windowAction; signalName: "actionRequested" }
    SignalSpy { id: dismissal; signalName: "dismissRequested" }

    function rows() {
        return [
            { windowId: "one", title: "First document", active: true, minimized: false,
                canActivate: true, canMinimize: true, canClose: true },
            { windowId: "two", title: "Second document", active: false, minimized: true,
                canActivate: true, canMinimize: true, canClose: true }
        ]
    }

    function popup() {
        const item = createTemporaryObject(popupComponent, testCase, {
            width: 340, applicationTitle: "Editor", windows: rows()
        })
        verify(item !== null)
        verify(waitForRendering(item))
        activation.target = item
        windowAction.target = item
        dismissal.target = item
        activation.clear()
        windowAction.clear()
        dismissal.clear()
        return item
    }

    function cleanup() {
        activation.target = null
        windowAction.target = null
        dismissal.target = null
    }

    function test_titleFallbackIsUsableWithoutThumbnails() {
        const item = popup()
        compare(item.thumbnailDelegate, null)
        compare(item.windowCount, 2)
        tryVerify(function() { return findChild(item, "window-preview-two") !== null })
        const second = findChild(item, "window-preview-two")
        verify(second.text.indexOf("Second document") >= 0)
        verify(second.text.indexOf("Minimized") >= 0)
        mouseClick(second, second.width / 2, second.height / 2)
        compare(activation.count, 1)
        compare(activation.signalArguments[0][0], "two")
    }

    function test_selectionSurvivesUpdatesAndRejectsRemovedIds() {
        const item = popup()
        verify(item.activateWindow("two"))
        activation.clear()
        const changed = rows()
        changed[1].title = "Renamed document"
        item.windows = [changed[1], changed[0]]
        compare(item.selectedWindowId, "two")
        tryVerify(function() {
            const row = findChild(item, "window-preview-two")
            return row !== null && row.text.indexOf("Renamed document") >= 0
        })
        item.windows = [changed[0]]
        compare(item.selectedWindowId, "one")
        verify(!item.activateWindow("two"))
        compare(activation.count, 0)
        item.windows = []
        compare(item.windowCount, 0)
        compare(dismissal.count, 1)
        verify(!item.activateWindow("one"))
        compare(activation.count, 0)
    }

    // A window that changes, comes or goes leaves the others' rows, and how
    // far the list is scrolled, as they are.
    function test_changedWindowsKeepTheListAndItsRows() {
        const item = popup()
        const list = findChild(item, "windowPreviewList")
        const many = function(count) {
            const result = []
            for (let index = 0; index < count; ++index)
                result.push({ windowId: "w" + index, title: "Window " + index, active: index === 0,
                    minimized: false, canActivate: true, canMinimize: true, canClose: true })
            return result
        }
        item.windows = many(10)
        item.height = item.implicitHeight
        compare(list.height, 320, "as high as the list may be")
        verify(waitForRendering(item))
        tryCompare(list, "contentHeight", 520)
        list.contentY = 150
        tryVerify(function() { return findChild(item, "window-preview-w8") !== null })
        const row = findChild(item, "window-preview-w5")
        verify(row !== null)

        // One changes its title, another is minimized.
        const changed = many(10)
        changed[5].title = "Another page"
        changed[4].minimized = true
        item.windows = changed
        verify(row.text.indexOf("Another page") >= 0)
        wait(50)
        compare(list.contentY, 150)
        verify(findChild(item, "window-preview-w5") === row, "the same row")
        verify(findChild(item, "window-preview-w4").text.indexOf("Minimized") >= 0)

        // One closes below, one opens at the end, two change places.
        changed.splice(7, 1)
        changed.push(many(11)[10])
        const moved = changed[5]
        changed[5] = changed[6]
        changed[6] = moved
        item.windows = changed.slice()
        tryVerify(function() { return findChild(item, "window-preview-w7") === null })
        compare(list.contentY, 150)
        verify(findChild(item, "window-preview-w5") === row, "the same row")
        tryCompare(row, "y", 6 * 52)

        item.windows = many(2)
        compare(list.height, 104, "the list is as high as its rows")
        tryCompare(list, "contentY", 0)
    }

    // The list opened for another application starts at its first window,
    // however far the last one was scrolled.
    function test_anotherApplicationsWindowsStartAtTheTop() {
        const item = popup()
        const list = findChild(item, "windowPreviewList")
        const windowsOf = function(application) {
            const result = []
            for (let index = 0; index < 10; ++index)
                result.push({ windowId: application + index, title: "Window " + index, active: false,
                    minimized: false, canActivate: true, canMinimize: true, canClose: true })
            return result
        }
        item.windows = windowsOf("one-")
        item.height = item.implicitHeight
        verify(waitForRendering(item))
        tryCompare(list, "contentHeight", 520)
        list.contentY = 150
        item.windows = windowsOf("two-")
        compare(list.contentY, list.originY)
        wait(50)
        compare(list.contentY, list.originY)
        verify(findChild(item, "window-preview-two-0") !== null)
    }

    function test_rapidReplacementRejectsStaleActions() {
        const item = popup()
        let removedId = "two"
        for (let index = 0; index < 16; ++index) {
            const next = rows()[1]
            next.windowId = "replacement-" + index
            next.title = ""
            item.windows = [rows()[0], next]
            verify(!item.activateWindow(removedId))
            verify(!item.requestWindowAction(removedId, "close"))
            verify(item.activateWindow(next.windowId))
            compare(item.selectedWindowId, next.windowId)
            removedId = next.windowId
        }
        compare(activation.count, 16)
        compare(windowAction.count, 0)
        verify(waitForRendering(item))
        const last = findChild(item, "window-preview-" + removedId)
        verify(last !== null && last.text.indexOf("Untitled window") >= 0)
        item.windows = []
        compare(dismissal.count, 1)
        verify(!item.requestWindowAction(removedId, "close"))
    }

    function test_actionButtonsTargetExactIdsWithoutActivatingTheRow() {
        const item = popup()
        const firstState = findChild(item, "window-state-one")
        verify(firstState !== null && firstState.visible)
        mouseClick(firstState, firstState.width / 2, firstState.height / 2)
        compare(windowAction.count, 1)
        compare(windowAction.signalArguments[0].length, 2)
        compare(windowAction.signalArguments[0][0], "one")
        compare(windowAction.signalArguments[0][1], "minimize")
        compare(activation.count, 0)
        const secondState = findChild(item, "window-state-two")
        verify(secondState !== null && secondState.visible)
        mouseClick(secondState, secondState.width / 2, secondState.height / 2)
        compare(windowAction.signalArguments[1].length, 2)
        compare(windowAction.signalArguments[1][0], "two")
        compare(windowAction.signalArguments[1][1], "restore")
        const secondClose = findChild(item, "window-close-two")
        verify(secondClose !== null && secondClose.visible)
        mouseClick(secondClose, secondClose.width / 2, secondClose.height / 2)
        compare(windowAction.count, 3)
        compare(windowAction.signalArguments[2].length, 2)
        compare(windowAction.signalArguments[2][0], "two")
        compare(windowAction.signalArguments[2][1], "close")
        compare(activation.count, 0)
        item.windows = [rows()[0]]
        verify(!item.requestWindowAction("two", "close"))
        verify(!item.requestWindowAction("one", "restore"))
        verify(!item.requestWindowAction("one", "unknown"))
        const unavailable = rows()[0]
        unavailable.canMinimize = false
        unavailable.canClose = false
        item.windows = [unavailable]
        verify(waitForRendering(item))
        verify(!findChild(item, "window-state-one").visible)
        verify(!findChild(item, "window-close-one").visible)
        verify(!item.requestWindowAction("one", "minimize"))
        verify(!item.requestWindowAction("one", "close"))
        compare(windowAction.count, 3)
    }

    function test_thumbnailCanReceiveItsFirstFrameBeforeReady() {
        const item = popup()
        verify(!item.pictures)
        item.thumbnailDelegate = thumbnailAdapter
        verify(item.pictures)
        const adapter = findChild(item, "thumbnail-two")
        verify(adapter !== null && adapter.visible)
        compare(adapter.windowId, "two")
        const room = Qt.size(adapter.width, adapter.height)
        tryVerify(function() { return adapter.ready })
        verify(adapter.visible)
        compare(Qt.size(adapter.width, adapter.height), room, "its room was there before it")
        item.thumbnailDelegate = null
        tryVerify(function() { return findChild(item, "thumbnail-two") === null })
        verify(item.activateWindow("two"))
    }

    // With pictures the list looks as Plasma's own task manager shows an
    // application's windows: tiles 16 by 8 grid units and their titles, side
    // by side, or one below another beside a side edge.
    function test_picturesStandAsInPlasma_data() {
        return [{ tag: "side by side", sideBySide: true }, { tag: "one below another", sideBySide: false }]
    }
    function test_picturesStandAsInPlasma(data) {
        const item = popup()
        item.applicationTitle = "Editor"
        const windows = rows()
        windows[0].title = "First document — Editor"
        item.windows = windows
        item.sideBySide = data.sideBySide
        item.selectionShown = false
        item.thumbnailDelegate = thumbnailAdapter
        item.width = Qt.binding(function() { return item.implicitWidth })
        item.height = Qt.binding(function() { return item.implicitHeight })
        verify(waitForRendering(item))
        const unit = Kirigami.Units.gridUnit
        const one = findChild(item, "window-preview-one")
        const two = findChild(item, "window-preview-two")
        compare(one.width, 16 * unit)
        compare(data.sideBySide ? two.x - one.x - one.width : two.y - one.y - one.height, unit)
        compare(data.sideBySide ? two.y - one.y : two.x - one.x, 0)
        compare(item.implicitWidth, data.sideBySide ? 33 * unit : 16 * unit)
        compare(item.implicitHeight, data.sideBySide ? one.height : 2 * one.height + unit)

        for (const id of ["one", "two"]) {
            const tile = findChild(item, "window-preview-" + id)
            const picture = findChild(item, "thumbnail-" + id)
            const place = picture.mapToItem(tile, 0, 0)
            verify(picture.width > 15 * unit - 1 && picture.width < tile.width, "as wide as its tile")
            verify(picture.height > 7 * unit - 1, "large enough to see the window, " + picture.height)
            fuzzyCompare(place.x, tile.width - place.x - picture.width, 0.01)
            const title = findChild(item, "window-title-" + id)
            verify(title.mapToItem(tile, 0, title.height).y <= place.y, "the title stands over the picture")
            const close = findChild(item, "window-close-" + id)
            verify(close.mapToItem(tile, 0, close.height).y <= place.y, "so do the buttons")
            verify(close.mapToItem(tile, close.width, 0).x > tile.width - unit, "in the corner")
            verify(!tile.highlighted, "opened by the pointer it lights no window")
        }
        const name = findChild(item, "window-application-one")
        compare(name.text, "Editor")
        verify(name.visible && name.opacity === 1)
        compare(findChild(item, "window-application-two").opacity, 0, "the name stands there once")
        compare(findChild(item, "window-title-one").text, "First document")
        verify(findChild(item, "window-title-one").font.bold, "the active one")
        verify(!findChild(item, "window-title-two").font.bold)

        const picture = findChild(item, "thumbnail-two")
        mouseClick(picture, picture.width / 2, picture.height / 2)
        compare(activation.count, 1)
        compare(activation.signalArguments[0][0], "two")
        item.selectionShown = true
        verify(two.highlighted && !one.highlighted)
    }

    // More pictures than the screen holds: the list ends within it and
    // scrolls, by the wheel and with the arrow keys.
    function test_picturesStayOnTheScreen_data() { return test_picturesStandAsInPlasma_data() }
    function test_picturesStayOnTheScreen(data) {
        const item = popup()
        item.thumbnailDelegate = thumbnailAdapter
        item.sideBySide = data.sideBySide
        item.screenSize = Qt.size(800, 600)
        const windows = []
        for (let index = 0; index < 9; ++index)
            windows.push({ windowId: "w" + index, title: "Window " + index, active: false,
                minimized: false, canActivate: true, canMinimize: true, canClose: true })
        item.windows = windows
        item.width = Qt.binding(function() { return item.implicitWidth })
        item.height = Qt.binding(function() { return item.implicitHeight })
        verify(waitForRendering(item))
        const list = findChild(item, "windowPreviewList")
        const along = data.sideBySide ? "contentX" : "contentY"
        verify(item.width <= 800 && item.height <= 600, item.width + " x " + item.height)
        verify((data.sideBySide ? item.width : item.height) > 500, "as long as the screen allows")
        compare(list[along], 0)
        // Nothing of a tile lies under the scroll bar.
        const bar = data.sideBySide ? list.QQC2.ScrollBar.horizontal : list.QQC2.ScrollBar.vertical
        verify(bar.size < 1 && bar.width > 0 && bar.height > 0)
        for (const name of ["window-close-w1", "thumbnail-w1"]) {
            const part = findChild(item, name)
            const end = part.mapToItem(list, part.width, part.height)
            verify(data.sideBySide ? end.y <= bar.y : end.x <= bar.x, name + " beside the bar: " + end + ", " + bar.x + "," + bar.y)
        }
        mouseWheel(list, 60, 60, 0, -240)
        tryVerify(function() { return list[along] > 0 })
        if (data.sideBySide) {
            for (let index = 0; index < 60; ++index)
                mouseWheel(list, 60, 60, 0, -240)
            compare(list.contentX, list.contentWidth - list.width, "to its end, and no further")
        }

        item.forceActiveFocus()
        tryCompare(item, "activeFocus", true)
        item.selectedWindowId = "w8"
        keyClick(data.sideBySide ? Qt.Key_Left : Qt.Key_Up)
        compare(item.selectedWindowId, "w7")
        for (let index = 0; index < 7; ++index)
            keyClick(data.sideBySide ? Qt.Key_Left : Qt.Key_Up)
        compare(item.selectedWindowId, "w0")
        tryCompare(list, along, 0)
        keyClick(data.sideBySide ? Qt.Key_Right : Qt.Key_Down)
        compare(item.selectedWindowId, "w1")
    }

    // The application's name stands over the tiles, so its titles go without.
    function test_tileTitles_data() {
        return [
            { tag: "name at the end", name: "Dolphin", title: "Home — Dolphin", shown: "Home" },
            { tag: "longer name", name: "Firefox", title: "News - today — Mozilla Firefox", shown: "News - today" },
            { tag: "numbered", name: "Dolphin", title: "Home — Dolphin <2>", shown: "Home <2>" },
            { tag: "name alone", name: "Kate", title: "Kate", shown: "" },
            { tag: "another ending", name: "Kate", title: "Letter - March.txt", shown: "Letter - March.txt" },
            { tag: "no name", name: "", title: "Home — Dolphin", shown: "Home — Dolphin" },
            { tag: "no title", name: "Kate", title: "", shown: "Untitled window" }
        ]
    }
    function test_tileTitles(data) {
        const item = popup()
        item.applicationTitle = data.name
        compare(item.tileTitle({ title: data.title }), data.shown)
        // Room for the titles there are: none, one line, or two.
        const window = rows()[0]
        window.title = data.title
        item.windows = [window]
        compare(item.titleLines, data.shown === "" ? 0 : 1)
        window.title = "A title that is much too long for one line of a tile and goes on over the next"
        item.windows = [window]
        compare(item.titleLines, 2)
    }

    // Letters the desktop's font lacks come from one with taller lines.
    function test_longTitlesKeepTwoLinesInEveryScript_data() {
        return [
            { tag: "Latin", title: "A title that is much too long for one line of a tile and goes on over the next" },
            { tag: "Chinese", title: "第三季度北方分公司的会计报表和附件，以及去年同一时期的比较和下一年度的计划" },
            { tag: "Thai", title: "รายงานบัญชีไตรมาสที่สามของสาขาภาคเหนือ ฉบับที่ปรับปรุงแล้ว พร้อมเอกสารแนบทั้งหมดของปีที่แล้ว" }
        ]
    }
    function test_longTitlesKeepTwoLinesInEveryScript(data) {
        const item = popup(), window = rows()[0]
        window.title = data.title
        item.applicationTitle = "Kate"
        item.pictures = true
        item.windows = [window]
        compare(item.titleLines, 2)
        const title = findChild(item, "window-title-" + window.windowId)
        verify(title !== null)
        tryCompare(title, "text", data.title)
        tryCompare(title, "lineCount", 2)
    }

    // Opened by the pointer it is a tooltip, as Plasma's list is: the window
    // being typed in keeps the keyboard. Opened from the keyboard it takes it.
    function test_listOpenedByThePointerLeavesTheKeyboard() {
        const host = createTemporaryObject(hostComponent, testCase, {
            visualParent: testCase, windowEntries: rows(), anchorHovered: true
        })
        verify(host !== null)
        verify(host.openPreview(false))
        tryCompare(host, "visible", true)
        compare(host.type, PlasmaCore.Dialog.Tooltip)
        verify(!host.mainItem.selectionShown)
        verify(host.openPreview(true))
        compare(host.type, PlasmaCore.Dialog.AppletPopup)
        verify(host.mainItem.selectionShown)
        host.closePreview()
        tryCompare(host, "visible", false)
    }

    // Beside a side edge the pictures stand one below another.
    function test_hostArrangesThePictures_data() { return test_hostLocations_data() }
    function test_hostArrangesThePictures(data) {
        const host = createTemporaryObject(hostComponent, testCase, {
            visualParent: testCase, panelEdge: data.edge, outwardNormal: data.normal,
            windowEntries: rows(), anchorHovered: true
        })
        verify(host !== null)
        verify(!host.mainItem.pictures, "none where they cannot be shown")
        host.thumbnailComponent = thumbnailAdapter
        host.thumbnailsEnabled = true
        verify(host.mainItem.pictures, "their room is there before the list shows")
        compare(host.mainItem.thumbnailDelegate, null, "no picture is asked for until then")
        compare(host.mainItem.sideBySide, data.normal.x === 0)
        compare(host.mainItem.screenSize, Qt.size(testCase.Screen.width, testCase.Screen.height))
        verify(host.openPreview(false))
        tryCompare(host, "visible", true)
        verify(host.mainItem.thumbnailDelegate !== null)
        host.closePreview()
        tryCompare(host, "visible", false)
        compare(host.mainItem.thumbnailDelegate, null)
    }

    function test_unavailableActivationAndKeyboardDismissal() {
        const item = popup()
        const changed = rows()
        changed[0].canActivate = false
        item.windows = changed
        verify(!item.activateWindow("one"))
        item.forceActiveFocus()
        tryCompare(item, "activeFocus", true)
        keyClick(Qt.Key_Down)
        compare(item.selectedWindowId, "two")
        keyClick(Qt.Key_Return)
        compare(activation.count, 1)
        compare(activation.signalArguments[0][0], "two")
        keyClick(Qt.Key_Escape)
        compare(dismissal.count, 1)
    }

    // Tab goes to a window's own row and buttons; Enter does what has the focus.
    function test_enterPressesTheFocusedButton() {
        const item = popup()
        item.windows = rows()
        item.forceActiveFocus()
        tryCompare(item, "activeFocus", true)
        compare(item.selectedWindowId, "one")
        for (const key of [Qt.Key_Return, Qt.Key_Enter]) {
            const before = windowAction.count
            const close = findChild(item, "window-close-two")
            close.forceActiveFocus(Qt.TabFocusReason)
            keyClick(key)
            compare(activation.count, 0)
            compare(windowAction.count, before + 1)
            compare(windowAction.signalArguments[before][0], "two")
            compare(windowAction.signalArguments[before][1], "close")
        }
        findChild(item, "window-preview-two").forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Return)
        compare(activation.count, 1)
        compare(activation.signalArguments[0][0], "two")
    }

    // An arrow key goes to another window and takes the keys with it: Enter
    // then raises the window that is lit, never the button left behind. So
    // does a list opened anew from the keyboard.
    function test_arrowsLeaveTheFocusedButton() {
        const item = popup()
        item.forceActiveFocus()
        tryCompare(item, "activeFocus", true)
        const close = findChild(item, "window-close-two")
        close.forceActiveFocus(Qt.TabFocusReason)
        compare(item.selectedWindowId, "two", "a button's window is the lit one")
        keyClick(Qt.Key_Up)
        compare(item.selectedWindowId, "one")
        verify(!close.activeFocus)
        keyClick(Qt.Key_Return)
        compare(windowAction.count, 0)
        compare(activation.count, 1)
        compare(activation.signalArguments[0][0], "one")

        findChild(item, "window-state-one").forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Down)
        compare(item.selectedWindowId, "two")
        keyClick(Qt.Key_Enter)
        compare(windowAction.count, 0)
        compare(activation.count, 2)
        compare(activation.signalArguments[1][0], "two")

        close.forceActiveFocus(Qt.TabFocusReason)
        item.takeKeys()
        verify(item.activeFocus && !close.activeFocus)
        keyClick(Qt.Key_Return)
        compare(windowAction.count, 0)
        compare(activation.count, 3)

        // Tab goes on from the window the arrow chose, to its buttons.
        item.takeKeys()
        compare(item.selectedWindowId, "two")
        for (const reached of ["window-state-two", "window-close-two"]) {
            keyClick(Qt.Key_Tab)
            verify(findChild(item, reached).activeFocus, reached)
        }
        keyClick(Qt.Key_Return)
        compare(windowAction.count, 1)
        compare(windowAction.signalArguments[0][0], "two")
        compare(windowAction.signalArguments[0][1], "close")
        keyClick(Qt.Key_Escape)
        compare(dismissal.count, 1)
    }

    function test_hostLocations_data() {
        return [
            { tag: "top", edge: "top", normal: { x: 0, y: 1 }, location: PlasmaCore.Types.TopEdge },
            { tag: "bottom", edge: "bottom", normal: { x: 0, y: -1 }, location: PlasmaCore.Types.BottomEdge },
            { tag: "left", edge: "left", normal: { x: 1, y: 0 }, location: PlasmaCore.Types.LeftEdge },
            { tag: "right", edge: "right", normal: { x: -1, y: 0 }, location: PlasmaCore.Types.RightEdge },
            { tag: "free-ring-right", edge: "free", normal: { x: 1, y: 0 }, location: PlasmaCore.Types.LeftEdge },
            { tag: "free-arc-up", edge: "free", normal: { x: 0, y: -1 }, location: PlasmaCore.Types.BottomEdge }
        ]
    }

    function test_hostLocations(data) {
        const host = createTemporaryObject(hostComponent, testCase, {
            visualParent: testCase, panelEdge: data.edge, outwardNormal: data.normal
        })
        verify(host !== null)
        compare(host.location, data.location)
    }

    // An icon's name beside an edge panel: on the panel's edge, attached to
    // the same line along it as the window list (EdgeAttachLine), so it stays
    // on its icon; a tooltip that takes no input.
    function test_nameTipStandsOnItsEdge_data() {
        return test_hostLocations_data().filter(function(row) { return row.edge !== "free" })
    }
    function test_nameTipStandsOnItsEdge(data) {
        const window = createTemporaryObject(pointWindowComponent, testCase)
        verify(window !== null)
        const point = findChild(window, "previewPoint")
        verify(waitForRendering(point))
        const tip = createTemporaryObject(nameTipComponent, testCase,
                                          { anchorItem: point, panelEdge: data.edge, text: "Example" })
        verify(tip !== null)
        compare(tip.location, data.location)
        compare(tip.type, PlasmaCore.Dialog.Tooltip)
        verify((tip.flags & Qt.WindowTransparentForInput) !== 0, "it takes no input")
        verify(tip.visible, "it shows")
        const line = tip.visualParent
        verify(line !== null && line !== point && line.parent === point, "a line through the point")
        const alongWidth = data.edge === "top" || data.edge === "bottom"
        compare(alongWidth ? line.height : line.width, 1, "across the edge the line is the point")
        verify((alongWidth ? line.width : line.height) >= 2 * Math.max(point.Screen.width, point.Screen.height),
               "a screen's length either way")
        compare(tip.mainItem.objectName, "nameTipText")
        compare(tip.mainItem.text, "Example")
    }

    // A name keeps one line; a sentence goes on over several, in a window no
    // wider than is easy to read.
    function test_aSentenceBesideThePanelWraps() {
        const window = createTemporaryObject(pointWindowComponent, testCase)
        verify(window !== null)
        const point = findChild(window, "previewPoint")
        verify(waitForRendering(point))
        const tip = createTemporaryObject(nameTipComponent, testCase, { anchorItem: point, panelEdge: "left", text: "Example" })
        verify(tip !== null)
        const label = tip.mainItem
        const line = label.height
        compare(label.width, label.implicitWidth)
        tip.text = "Arch Dock is stopped, so the panel stays. Start it, then remove the panel, or remove it in Plasma's edit mode."
        const widest = Kirigami.Units.gridUnit * 20
        verify(label.implicitWidth > widest, "longer than one line")
        compare(label.width, widest)
        tryVerify(function() { return label.height > line * 1.5 }, 2000, "on several lines")
        verify(!label.truncated)
        // A file's name without a space in it as well.
        tip.text = "The_Big_Project_Final_Version_2026.12.27.1080p.With.All.Its.Extras.And.More.mkv"
        verify(label.implicitWidth > widest)
        tryVerify(function() { return label.contentWidth > 0 && label.contentWidth <= label.width }, 2000, "none of it past the window")
        verify(label.height > line * 1.5)
    }

    function test_liveHostPlacement_data() { return test_hostLocations_data() }

    function test_liveHostPlacement(data) {
        if (Qt.platform.pluginName !== "wayland")
            skip("requires the disposable Wayland rendering-import-smoke session")
        const window = createTemporaryObject(anchorWindowComponent, testCase)
        verify(window !== null)
        const anchor = findChild(window, "previewAnchor")
        verify(waitForRendering(anchor))
        const host = createTemporaryObject(hostComponent, testCase, {
            visualParent: anchor, panelEdge: data.edge, outwardNormal: data.normal,
            windowEntries: rows(), anchorHovered: true
        })
        verify(host !== null)
        verify(host.openPreview(true))
        tryCompare(host, "visible", true)
        verify(waitForRendering(host.mainItem))
        // Native Dialog owns placement. Observe its rendered window geometry,
        // not merely the edge enum supplied to it.
        tryVerify(function() {
            const center = anchor.mapToGlobal(anchor.width / 2, anchor.height / 2)
            const screen = host.mainItem.Screen
            const dx = host.x + host.width / 2 - center.x
            const dy = host.y + host.height / 2 - center.y
            return dx * data.normal.x + dy * data.normal.y > 0
                && host.width > 0 && host.height > 0
                && screen.width > 0 && screen.height > 0
                && host.x >= screen.virtualX
                && host.y >= screen.virtualY
                && host.x + host.width <= screen.virtualX + screen.width
                && host.y + host.height <= screen.virtualY + screen.height
        })
        host.closePreview()
        tryCompare(host, "visible", false)
        window.close()
    }

    // A free panel's list opens the way its icon faces, and on the icon's
    // other side where the screen ends too soon for it, never over the icon.
    function test_aFreePanelsListLeavesItsIconFree_data() {
        const size = 48, rows = []
        for (const [tag, x, y] of [["up", 0, -1], ["down", 0, 1], ["left", -1, 0], ["right", 1, 0], ["slanting", 0.6, -0.8]])
            for (const short of [false, true]) rows.push({ tag: tag + (short ? "-no-room" : ""), normal: { x: x, y: y }, short: short, size: size })
        return rows
    }
    function test_aFreePanelsListLeavesItsIconFree(data) {
        const window = createTemporaryObject(pointWindowComponent, testCase)
        verify(window !== null)
        const icon = findChild(window, "previewPoint")
        icon.width = data.size; icon.height = data.size
        verify(waitForRendering(icon))
        const screen = icon.Screen, origin = window.contentItem.mapToGlobal(0, 0)
        const near = 30, far = length => length - data.size - near
        const middle = Qt.point(screen.virtualX + screen.width / 2, screen.virtualY + screen.height / 2)
        const across = Math.abs(data.normal.x) > Math.abs(data.normal.y)
        const ahead = (across ? data.normal.x : data.normal.y) > 0
        const at = Qt.point(middle.x, middle.y)
        if (data.short && across) at.x = screen.virtualX + (ahead ? far(screen.width) : near)
        if (data.short && !across) at.y = screen.virtualY + (ahead ? far(screen.height) : near)
        icon.x = at.x - origin.x; icon.y = at.y - origin.y
        const host = createTemporaryObject(hostComponent, testCase, {
            anchorItem: icon, panelEdge: "free", outwardNormal: data.normal, windowEntries: rows(), anchorHovered: true
        })
        verify(host !== null)
        verify(host.openPreview(false))
        const opens = across ? (ahead !== data.short ? PlasmaCore.Types.LeftEdge : PlasmaCore.Types.RightEdge)
                             : (ahead !== data.short ? PlasmaCore.Types.TopEdge : PlasmaCore.Types.BottomEdge)
        compare(host.location, opens)
        compare(host.visualParent, icon)
        if (Qt.platform.pluginName === "wayland") {
            verify(waitForRendering(host.mainItem))
            tryVerify(function() {
                const place = icon.mapToGlobal(0, 0)
                return host.width > 0 && (host.x + host.width <= place.x + 1 || host.x >= place.x + icon.width - 1
                    || host.y + host.height <= place.y + 1 || host.y >= place.y + icon.height - 1)
            }, 3000, data.tag + ": beside the icon, " + JSON.stringify([host.x, host.y, host.width, host.height, icon.mapToGlobal(0, 0)]))
        }
        host.closePreview()
        tryCompare(host, "visible", false)
        window.close()
    }

    // On an edge panel or a bar the list is attached to a line through the
    // icon's point along the edge, a screen's length past it either way, and
    // the point itself across the edge: Plasma's rule that moves a popup to
    // the screen's middle cannot apply. A free panel's list keeps to its icon,
    // here with room on every side of it.
    function test_listIsAttachedAlongItsEdge_data() { return test_hostLocations_data() }
    function test_listIsAttachedAlongItsEdge(data) {
        const window = createTemporaryObject(pointWindowComponent, testCase)
        verify(window !== null)
        const point = findChild(window, "previewPoint")
        verify(waitForRendering(point))
        const origin = window.contentItem.mapToGlobal(0, 0)
        point.x = point.Screen.virtualX + point.Screen.width / 2 - origin.x
        point.y = point.Screen.virtualY + point.Screen.height / 2 - origin.y
        const host = createTemporaryObject(hostComponent, testCase, {
            anchorItem: point, panelEdge: data.edge, outwardNormal: data.normal,
            windowEntries: rows(), anchorHovered: true
        })
        verify(host !== null)
        verify(host.openPreview(false), "the list opens against the icon's point")
        tryCompare(host, "visible", true)
        compare(host.location, data.location)
        if (data.edge === "free") {
            compare(host.visualParent, point, "a free panel's list keeps to its icon")
            host.closePreview()
            return
        }
        function checkLine(tag) {
            const line = host.visualParent
            verify(line !== null && line !== point && line.parent === point, tag + ": a line through the point")
            const middle = line.mapToItem(point, line.width / 2, line.height / 2)
            fuzzyCompare(middle.x, 0.5, 0.001)
            fuzzyCompare(middle.y, 0.5, 0.001)
            const alongWidth = host.location === PlasmaCore.Types.TopEdge
                || host.location === PlasmaCore.Types.BottomEdge
            compare(alongWidth ? line.height : line.width, 1, tag + ": across the edge the line is the point")
            const length = alongWidth ? line.width : line.height
            const longest = Math.max(point.Screen.width, point.Screen.height)
            verify(length >= 2 * longest, tag + ": a screen's length either way, " + length)
            return length
        }
        const length = checkLine(data.tag)
        const alongWidth = data.edge === "top" || data.edge === "bottom"
        verify(length >= 1.5 * (alongWidth ? host.width : host.height), "Plasma's centring rule cannot apply")
        host.closePreview()
        tryCompare(host, "visible", false)
        // Moved to an edge of the other kind, the line turns with it.
        host.panelEdge = alongWidth ? "left" : "bottom"
        host.outwardNormal = alongWidth ? ({ x: 1, y: 0 }) : ({ x: 0, y: -1 })
        checkLine(data.tag + " turned")
    }
    // A list still open for one icon when another icon's list is asked for:
    // its point has moved, and it is attached to it anew, without hiding.
    function test_openListIsAttachedAnewForAnotherIcon_data() { return test_hostLocations_data() }
    function test_openListIsAttachedAnewForAnotherIcon(data) {
        const window = createTemporaryObject(pointWindowComponent, testCase)
        verify(window !== null)
        const point = findChild(window, "previewPoint")
        verify(waitForRendering(point))
        const host = createTemporaryObject(hostComponent, testCase, {
            anchorItem: point, panelEdge: data.edge, outwardNormal: data.normal,
            windowEntries: rows(), anchorHovered: true
        })
        verify(host !== null)
        verify(host.openPreview(true))
        tryCompare(host, "visible", true)
        const attached = host.visualParent
        let changes = 0
        let hidden = 0
        host.visualParentChanged.connect(function() { ++changes })
        host.visibleChanged.connect(function() { ++hidden })
        point.x = 650
        verify(host.openPreview(false))
        verify(changes > 0, "the list is attached anew")
        verify(host.visualParent === attached, "to the same point")
        compare(hidden, 0, "it stays open")
        verify(host.visible && host.requested)
        // The attachment still follows the panel's edge.
        host.panelEdge = data.edge === "free" ? "bottom" : "free"
        verify(host.visualParent !== attached && host.visualParent !== null)
        host.closePreview()
        tryCompare(host, "visible", false)
    }
    // The real list, on the disposable Wayland session: an icon 60 pixels past
    // the screen's middle keeps its list on itself, where Plasma moved the
    // list to the middle before.
    function test_liveListStaysOnItsIconOffTheMiddle_data() { return test_hostLocations_data().slice(0, 4) }
    function test_liveListStaysOnItsIconOffTheMiddle(data) {
        if (Qt.platform.pluginName !== "wayland")
            skip("requires the disposable Wayland rendering-import-smoke session")
        const window = createTemporaryObject(pointWindowComponent, testCase)
        verify(window !== null)
        const point = findChild(window, "previewPoint")
        verify(waitForRendering(point))
        const screen = point.Screen
        const origin = window.contentItem.mapToGlobal(0, 0)
        const alongWidth = data.edge === "top" || data.edge === "bottom"
        if (alongWidth) {
            point.x = screen.virtualX + screen.width / 2 + 60 - origin.x
            point.y = data.edge === "bottom" ? window.height - 40 : 40
        } else {
            point.y = screen.virtualY + screen.height / 2 + 60 - origin.y
            point.x = data.edge === "right" ? window.width - 40 : 40
        }
        verify(point.x >= 0 && point.x < window.width && point.y >= 0 && point.y < window.height,
               "the point lies in its window")
        const host = createTemporaryObject(hostComponent, testCase, {
            anchorItem: point, panelEdge: data.edge, outwardNormal: data.normal,
            windowEntries: rows(), anchorHovered: true
        })
        verify(host !== null)
        verify(host.openPreview(true))
        tryCompare(host, "visible", true)
        verify(waitForRendering(host.mainItem))
        verify((alongWidth ? host.width : host.height) / 2 > 75, "Plasma's old rule would have moved this list")
        tryVerify(function() {
            const centre = point.mapToGlobal(0.5, 0.5)
            const middle = alongWidth ? host.x + host.width / 2 : host.y + host.height / 2
            const dx = host.x + host.width / 2 - centre.x
            const dy = host.y + host.height / 2 - centre.y
            return Math.abs(middle - (alongWidth ? centre.x : centre.y)) <= 1
                && dx * data.normal.x + dy * data.normal.y > 0
        }, 3000, data.tag + ": the list stays on its icon, " + JSON.stringify([host.x, host.y, host.width,
                 host.height, point.mapToGlobal(0.5, 0.5).x, point.mapToGlobal(0.5, 0.5).y]))
        host.closePreview()
        tryCompare(host, "visible", false)
        window.close()
    }

    function test_visibleHostHoldsGuardAndLastWindowReleasesIt() {
        const host = createTemporaryObject(hostComponent, testCase, {
            visualParent: testCase, windowEntries: rows(), anchorHovered: true
        })
        verify(host !== null)
        const controller = createTemporaryObject(controllerComponent, testCase)
        verify(controller !== null)
        controller.windowPreviewOpen = Qt.binding(function() { return host.visible })
        verify(host.openPreview(false))
        tryCompare(host, "visible", true)
        tryCompare(controller, "windowPreviewOpen", true)
        controller.requestCollapse()
        compare(controller.phase, "open")
        compare(controller.deferredRequest, "collapse")
        host.windowEntries = []
        tryCompare(host, "visible", false)
        tryCompare(controller, "phase", "collapsed")
        compare(host.requested, false)
        host.windowEntries = rows()
        verify(!host.visible)
        host.interactionAllowed = false
        verify(!host.openPreview(true))
    }
}
