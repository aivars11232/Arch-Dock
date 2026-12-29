pragma ComponentBehavior: Bound

import QtQuick
import QtTest
import "../qml/runtime" as Runtime

TestCase {
    id: testCase

    name: "IconProperties"
    when: windowShown
    width: 720
    height: 680

    property var closeReasons: []

    QtObject {
        id: transactionController

        property var calls: []
        // Answers before `nextResult`, and the icon as it is read again.
        property var results: []
        property var snapshotNow: ({ success: false, status: "unavailable" })

        function iconOverrideSnapshotForIdentity(panelId, entryIdentity) {
            return snapshotNow
        }
        property var nextResult: ({
            success: true,
            status: "succeeded",
            revision: 18
        })

        function applyIconOverrideTransaction(panelId, revision,
                                              entryIdentity, values) {
            calls.push({
                method: "apply",
                panelId: panelId,
                revision: revision,
                entryIdentity: entryIdentity,
                values: values
            })
            return results.length > 0 ? results.shift() : nextResult
        }

        function resetIconOverrideTransaction(panelId, revision,
                                              entryIdentity) {
            calls.push({
                method: "reset",
                panelId: panelId,
                revision: revision,
                entryIdentity: entryIdentity
            })
            return results.length > 0 ? results.shift() : nextResult
        }
    }

    Component {
        id: editorComponent

        Runtime.IconProperties {
            width: 620
            height: 590
            transactionController: transactionController
        }
    }

    function styles() {
        return [
            { id: "plain-original", name: "Plain Original" },
            { id: "metallic-blue", name: "Metallic Blue" },
            { id: "metallic-red", name: "Metallic Red" },
            { id: "neon-green", name: "Neon Green" },
            { id: "neon-orange", name: "Neon Orange" },
            { id: "dark-orb", name: "Dark Orb" }
        ]
    }

    function snapshot(overrideValues) {
        return {
            success: true,
            status: "loaded",
            panelId: "bottom",
            revision: 17,
            entryIdentity: "desktop.org.example.editor.desktop",
            baseGlyph: "applications-development",
            baseLabel: "Example Editor",
            override: overrideValues || ({}),
            resolution: {
                resolvedGlyph: "applications-development",
                resolvedLabel: "Example Editor"
            },
            iconStyles: styles()
        }
    }

    function createEditor(overrideValues) {
        const editor = createTemporaryObject(editorComponent, testCase, {
            editorSnapshot: snapshot(overrideValues)
        })
        verify(editor !== null)
        editor.closeRequested.connect(function(reason) {
            testCase.closeReasons.push(reason)
        })
        wait(0)
        return editor
    }

    function init() {
        closeReasons = []
        transactionController.calls = []
        transactionController.results = []
        transactionController.snapshotNow = { success: false, status: "unavailable" }
        transactionController.nextResult = {
            success: true,
            status: "succeeded",
            revision: 18
        }
    }

    function test_snapshotLoadsStableIdentityAndEveryStyleChoice() {
        const editor = createEditor({
            customGlyph: "utilities-terminal",
            customLabel: "Terminal override",
            tileEnabled: false,
            styleReference: "dark-orb"
        })

        verify(editor.snapshotLoaded)
        compare(editor.editorSnapshot.entryIdentity,
                "desktop.org.example.editor.desktop")
        compare(editor.customGlyph, "utilities-terminal")
        compare(editor.customLabel, "Terminal override")
        compare(editor.tileMode, "disabled")
        compare(editor.styleReference, "dark-orb")
        compare(editor.styleChoices.length, 7)
        compare(editor.styleChoices[0].id, "")
        verify(!editor.draftDirty)
        verify(editor.hasStoredOverride)
    }

    // The image chooser is for the icon it was opened on: it closes when the
    // window goes on to another icon, or the draft is dropped.
    function test_theImageChooserClosesWithItsIcon() {
        const editor = createEditor()
        const chooser = findChild(editor, "iconImageDialog")
        verify(chooser !== null)
        chooser.open()
        tryCompare(chooser, "visible", true)
        const other = snapshot()
        other.entryIdentity = "desktop.org.example.browser.desktop"
        editor.editorSnapshot = other
        tryCompare(chooser, "visible", false)
        compare(editor.customGlyph, "")
        verify(!editor.draftDirty)

        chooser.open()
        tryCompare(chooser, "visible", true)
        verify(editor.discardDraft())
        tryCompare(chooser, "visible", false)
    }

    function test_applySubmitsOneAtomicStableIdentityTransaction() {
        const editor = createEditor({
            customLabel: "Old label",
            animationProfileReference: "future-orbit",
            extensions: { futureFlag: true }
        })
        verify(editor.setCustomGlyph("file:///tmp/custom-icon.svg"))
        verify(editor.setCustomLabel("New label"))
        verify(editor.setTileMode("disabled"))
        verify(editor.setStyleReference("metallic-blue"))
        verify(editor.draftDirty)

        verify(editor.applyDraft())
        compare(editor.transactionRequestCount, 1)
        compare(transactionController.calls.length, 1)
        const call = transactionController.calls[0]
        compare(call.method, "apply")
        compare(call.panelId, "bottom")
        compare(call.revision, 17)
        compare(call.entryIdentity,
                "desktop.org.example.editor.desktop")
        compare(call.values.customGlyph, "file:///tmp/custom-icon.svg")
        compare(call.values.customLabel, "New label")
        compare(call.values.tileEnabled, false)
        compare(call.values.styleReference, "metallic-blue")
        compare(call.values.animationProfileReference, "future-orbit")
        compare(call.values.extensions.futureFlag, true)
        compare(closeReasons, ["apply"])
    }

    function test_cancelDiscardsDraftWithoutAnyBackendWrite() {
        const editor = createEditor({ customLabel: "Stored label" })
        verify(editor.setCustomLabel("Unsaved label"))
        verify(editor.draftDirty)

        verify(editor.cancelDraft())
        compare(transactionController.calls.length, 0)
        compare(editor.customLabel, "Stored label")
        verify(!editor.draftDirty)
        compare(editor.draftStatus, "cancelled")
        compare(closeReasons, ["cancel"])
    }

    function test_resetUsesOneDedicatedTransaction() {
        const editor = createEditor({
            customGlyph: "utilities-terminal",
            tileEnabled: true
        })
        verify(editor.canReset)

        verify(editor.resetOverride())
        compare(transactionController.calls.length, 1)
        compare(transactionController.calls[0].method, "reset")
        compare(transactionController.calls[0].panelId, "bottom")
        compare(transactionController.calls[0].revision, 17)
        compare(transactionController.calls[0].entryIdentity,
                "desktop.org.example.editor.desktop")
        compare(closeReasons, ["reset"])
    }

    // How a folder opens is set in its menu: Reset leaves it, and has nothing
    // to do where that is all the icon has of its own.
    function test_resetKeepsWhatTheDialogDoesNotShow() {
        const opens = { folderView: { iconSize: 64, previews: true, sort: "date" } }
        const editor = createEditor({ customGlyph: "utilities-terminal", extensions: opens })
        verify(editor.canReset)
        verify(editor.resetOverride())
        compare(transactionController.calls.length, 1)
        compare(transactionController.calls[0].method, "apply")
        compare(JSON.stringify(transactionController.calls[0].values), JSON.stringify({ extensions: opens }))
        compare(closeReasons, ["reset"])

        const folder = createEditor({ extensions: opens })
        verify(!folder.canReset)
        verify(!folder.resetOverride())
        compare(transactionController.calls.length, 1)
    }

    function test_failedApplyRetainsDraftAndReportsConflict() {
        transactionController.nextResult = {
            success: false,
            status: "revision-conflict",
            errorCode: "stale-revision",
            errorMessage: "The panel changed elsewhere."
        }
        const editor = createEditor({ customLabel: "Stored label" })
        verify(editor.setCustomLabel("Keep this draft"))

        verify(editor.applyDraft())
        compare(transactionController.calls.length, 1)
        compare(closeReasons.length, 0)
        compare(editor.customLabel, "Keep this draft")
        verify(editor.draftDirty)
        compare(editor.draftStatus, "conflict")
        compare(editor.draftErrorCode, "stale-revision")
        compare(editor.draftErrorMessage, "The panel changed elsewhere.")
    }

    // Something else on the panel changed while the editor was open: the icon
    // is as it was, so what was entered is saved. Changed itself, it is not.
    function test_aChangeElsewhereOnThePanelDoesNotRefuseTheIcon_data() {
        return [{ tag: "apply", method: "apply", own: false },
                { tag: "reset", method: "reset", own: false },
                { tag: "the icon itself changed", method: "apply", own: true }]
    }
    function test_aChangeElsewhereOnThePanelDoesNotRefuseTheIcon(row) {
        const stale = { success: false, status: "revision-conflict", errorCode: "stale-revision",
                        errorMessage: "The panel changed elsewhere." }
        transactionController.results = [stale]
        transactionController.snapshotNow = Object.assign(
            snapshot({ customLabel: row.own ? "Another label" : "Stored label" }), { revision: 21 })
        const editor = createEditor({ customLabel: "Stored label" })
        if (row.method === "apply") {
            verify(editor.setCustomLabel("My label"))
            verify(editor.applyDraft())
        } else {
            verify(editor.resetOverride())
        }
        const calls = transactionController.calls
        compare(calls.length, row.own ? 1 : 2)
        compare(calls[0].revision, 17)
        compare(editor.draftStatus, row.own ? "conflict" : "succeeded")
        compare(closeReasons, row.own ? [] : [row.method])
        if (row.own) {
            compare(editor.customLabel, "My label")
        } else {
            compare(calls[1].revision, 21)
            compare(calls[1].method, row.method)
        }
    }

    // The labels under `item` that show `text`.
    function labelsShowing(item, text) {
        let found = item.textFormat !== undefined && item.text === text ? [item] : []
        for (let index = 0; index < item.children.length; ++index)
            found = found.concat(labelsShowing(item.children[index], text))
        return found
    }

    // The name comes from the application's desktop file.
    function test_aNameWithMarkupIsShownAsTyped() {
        const name = "<h1>Tool</h1>"
        const shown = snapshot()
        shown.baseLabel = name
        const editor = createTemporaryObject(editorComponent, testCase, { editorSnapshot: shown })
        verify(editor !== null)
        const labels = labelsShowing(editor, name)
        verify(labels.length > 0)
        for (const label of labels)
            compare(label.textFormat, Text.PlainText)
    }

    function test_unknownStylesAndEmptyNoopCannotBeSubmitted() {
        const editor = createEditor({})
        verify(!editor.setStyleReference("not-shipped"))
        verify(!editor.draftDirty)
        verify(!editor.applyDraft())
        verify(!editor.resetOverride())
        compare(transactionController.calls.length, 0)
        compare(closeReasons.length, 0)
    }
}
