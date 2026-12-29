import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "IconPropertiesDraft.js" as IconPropertiesDraft
import "StudioThemes.js" as StudioThemes

// The Icon Properties editor for one dock entry: its own glyph, label, tile
// and icon style. Changes stay a draft until Apply, which saves them for this
// entry alone as a revision-checked transaction; Reset removes them.
Item {
    id: root

    property var editorSnapshot: ({})
    property var transactionController: null
    // Panel Studio's look.
    property var theme: StudioThemes.theme("classic")
    property string customGlyph: ""
    property string customLabel: ""
    property string tileMode: "panel-default"
    property string styleReference: ""
    property bool applyInFlight: false
    property string draftStatus: "unavailable"
    property string draftErrorCode: ""
    property string draftErrorMessage: ""
    property var lastTransaction: ({})
    property int transactionRequestCount: 0

    readonly property bool snapshotLoaded: editorSnapshot
        && editorSnapshot.success === true
        && String(editorSnapshot.status || "") === "loaded"
        && String(editorSnapshot.panelId || "").length > 0
        && String(editorSnapshot.entryIdentity || "").length > 0
    readonly property var styleChoices: IconPropertiesDraft.styleChoices(
        editorSnapshot && editorSnapshot.iconStyles
            ? editorSnapshot.iconStyles : [])
    readonly property var currentOverride: IconPropertiesDraft.overrideFromEditor(
        editorSnapshot, {
            customGlyph: customGlyph,
            customLabel: customLabel,
            tileMode: tileMode,
            styleReference: styleReference
        })
    readonly property bool draftDirty: snapshotLoaded
        && IconPropertiesDraft.isDirty(editorSnapshot, {
            customGlyph: customGlyph,
            customLabel: customLabel,
            tileMode: tileMode,
            styleReference: styleReference
        })
    // What Reset leaves the icon: how it opens as a folder, say, is set in its
    // menu, not here.
    readonly property var keptOverride: IconPropertiesDraft.overrideFromEditor(editorSnapshot, {})
    readonly property bool hasStoredOverride: snapshotLoaded
        && IconPropertiesDraft.isDirty(editorSnapshot, {})
    readonly property bool canApply: snapshotLoaded && draftDirty
        && !applyInFlight && transactionController !== null
    readonly property bool canReset: snapshotLoaded && hasStoredOverride
        && !applyInFlight && transactionController !== null
    readonly property string previewGlyph: customGlyph.length > 0
        ? customGlyph : String(editorSnapshot.baseGlyph || "application-x-executable")
    readonly property string previewLabel: customLabel.length > 0
        ? customLabel : String(editorSnapshot.baseLabel || "")

    signal closeRequested(string reason)

    function acceptSnapshot(snapshot) {
        // An open image chooser answers for the icon it was opened on.
        imageDialog.close()
        const values = IconPropertiesDraft.editorValues(snapshot)
        customGlyph = values.customGlyph
        customLabel = values.customLabel
        tileMode = values.tileMode
        styleReference = values.styleReference
        applyInFlight = false
        lastTransaction = ({})
        draftErrorCode = ""
        draftErrorMessage = ""
        draftStatus = snapshotLoaded ? "loaded" : "unavailable"
    }

    function setCustomGlyph(value) {
        if (!snapshotLoaded || applyInFlight)
            return false
        customGlyph = String(value === undefined || value === null ? "" : value)
        return true
    }

    function setCustomLabel(value) {
        if (!snapshotLoaded || applyInFlight)
            return false
        customLabel = String(value === undefined || value === null ? "" : value)
        return true
    }

    function setTileMode(value) {
        const normalized = String(value || "")
        if (!snapshotLoaded || applyInFlight
                || !["panel-default", "enabled", "disabled"].includes(normalized))
            return false
        tileMode = normalized
        return true
    }

    function setStyleReference(value) {
        const normalized = String(value === undefined || value === null
                                  ? "" : value).trim()
        let available = normalized.length === 0
        for (let index = 0; index < styleChoices.length && !available; ++index)
            available = String(styleChoices[index].id || "") === normalized
        if (!snapshotLoaded || applyInFlight || !available)
            return false
        styleReference = normalized
        return true
    }

    function finishTransaction(result, closeReason) {
        applyInFlight = false
        lastTransaction = result || ({})
        if (IconPropertiesDraft.transactionSucceeded(result)) {
            draftStatus = "succeeded"
            draftErrorCode = ""
            draftErrorMessage = ""
            closeRequested(closeReason)
            return
        }
        draftStatus = IconPropertiesDraft.transactionConflict(result)
            ? "conflict" : "failed"
        draftErrorCode = String(result && result.errorCode
                                ? result.errorCode : "transaction-failed")
        draftErrorMessage = String(result && (result.errorMessage || result.message)
                                   || qsTr("The icon override could not be saved."))
    }

    // Sends the change (`send`, given the panel's revision), and once more
    // where only other things on the panel changed since the editor opened: what
    // was entered here still fits the icon then. The icon's own settings
    // changed elsewhere stay a conflict.
    function transact(send) {
        const attempt = function(revision) {
            try {
                return send(revision)
            } catch (error) {
                return {
                    success: false,
                    status: "persistence-failed",
                    errorCode: "transaction-exception",
                    errorMessage: String(error)
                }
            }
        }
        const result = attempt(Number(editorSnapshot.revision))
        if (!IconPropertiesDraft.transactionConflict(result))
            return result
        const now = transactionController.iconOverrideSnapshotForIdentity(
            String(editorSnapshot.panelId), String(editorSnapshot.entryIdentity))
        return now && now.success === true && IconPropertiesDraft.sameOverride(editorSnapshot, now)
            ? attempt(Number(now.revision)) : result
    }

    function applyDraft() {
        if (!canApply)
            return false
        applyInFlight = true
        draftStatus = "applying"
        draftErrorCode = ""
        draftErrorMessage = ""
        saveOverride(currentOverride, "apply")
        return true
    }

    // An icon with nothing of its own has no override.
    function saveOverride(values, action) {
        transactionRequestCount += 1
        const panelId = String(editorSnapshot.panelId), identity = String(editorSnapshot.entryIdentity)
        finishTransaction(transact(revision => IconPropertiesDraft.isEmpty(values)
            ? transactionController.resetIconOverrideTransaction(panelId, revision, identity)
            : transactionController.applyIconOverrideTransaction(panelId, revision, identity, values)), action)
    }

    function resetOverride() {
        if (!canReset)
            return false
        applyInFlight = true
        draftStatus = "resetting"
        draftErrorCode = ""
        draftErrorMessage = ""
        saveOverride(keptOverride, "reset")
        return true
    }

    function discardDraft() {
        if (applyInFlight)
            return false
        acceptSnapshot(editorSnapshot)
        draftStatus = "cancelled"
        return true
    }

    function cancelDraft() {
        if (!discardDraft())
            return false
        closeRequested("cancel")
        return true
    }

    onEditorSnapshotChanged: acceptSnapshot(editorSnapshot)
    Component.onCompleted: acceptSnapshot(editorSnapshot)

    function revealFocus(item) {
        let ancestor = item
        while (ancestor && ancestor !== root) ancestor = ancestor.parent
        const flick = editorScroll.contentItem
        if (ancestor !== root || !flick || !flick.contentItem) return
        const position = item.mapToItem(flick.contentItem, 0, 0)
        if (position.y < flick.contentY) flick.contentY = Math.max(0, position.y)
        else if (position.y + item.height > flick.contentY + flick.height)
            flick.contentY = Math.max(0, Math.min(flick.contentHeight - flick.height,
                position.y + item.height - flick.height))
    }

    Connections {
        target: root.Window.window
        function onActiveFocusItemChanged() { root.revealFocus(root.Window.window.activeFocusItem) }
    }

    ScrollView {
        id: editorScroll
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        // Scrolls by the wheel as KDE's own scroll views do.
        readonly property Kirigami.WheelHandler wheelHandler: Kirigami.WheelHandler { target: editorScroll.contentItem }

    ColumnLayout {
        width: editorScroll.availableWidth
        height: Math.max(implicitHeight, editorScroll.availableHeight)
        spacing: Kirigami.Units.largeSpacing

        Label {
            text: StudioThemes.label(root.theme, qsTr("Icon Properties"))
            color: root.theme.heading
            font.letterSpacing: root.theme.letterSpacing
            font.pixelSize: 20
            font.weight: Font.DemiBold
        }

        Label {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            text: root.previewLabel
            color: root.theme.textSecondary
            elide: Text.ElideRight
            font.pixelSize: 13
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 84
            spacing: Kirigami.Units.largeSpacing

            Rectangle {
                Layout.preferredWidth: 76
                Layout.preferredHeight: 76
                radius: root.theme.cardRadius
                color: root.theme.preview
                border.width: 1
                border.color: root.theme.previewBorder

                Kirigami.Icon {
                    anchors.centerIn: parent
                    width: 56
                    height: 56
                    source: root.previewGlyph
                }
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("The original application glyph remains the safe fallback if a custom file is unavailable.")
                wrapMode: Text.WordWrap
                color: root.theme.text
            }
        }

        Label {
            text: qsTr("Custom glyph")
            color: root.theme.text
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            TextField {
                id: glyphField
                objectName: "customGlyphField"
                Accessible.name: qsTr("Custom glyph")

                Layout.fillWidth: true
                text: root.customGlyph
                enabled: root.snapshotLoaded && !root.applyInFlight
                placeholderText: qsTr("Panel default glyph")
                selectByMouse: true
                maximumLength: 4096
                onTextEdited: root.customGlyph = text
            }

            Button {
                objectName: "chooseGlyphButton"
                icon.name: "document-open"
                text: qsTr("Choose image")
                enabled: root.snapshotLoaded && !root.applyInFlight
                onClicked: imageDialog.open()
            }
        }

        Label {
            text: qsTr("Custom label")
            color: root.theme.text
        }

        TextField {
            id: labelField
            objectName: "customLabelField"
            Accessible.name: qsTr("Custom label")

            Layout.fillWidth: true
            text: root.customLabel
            enabled: root.snapshotLoaded && !root.applyInFlight
            placeholderText: qsTr("Panel default label")
            selectByMouse: true
            maximumLength: 1024
            onTextEdited: root.customLabel = text
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing

            ColumnLayout {
                Layout.fillWidth: true

                Label {
                    text: qsTr("Tile")
                    color: root.theme.text
                }

                ComboBox {
                    id: tileModeCombo
                    objectName: "tileModeCombo"
                    Accessible.name: qsTr("Icon tile")

                    Layout.fillWidth: true
                    enabled: root.snapshotLoaded && !root.applyInFlight
                    model: [
                        { label: qsTr("Use panel setting"), value: "panel-default" },
                        { label: qsTr("Enabled"), value: "enabled" },
                        { label: qsTr("Disabled"), value: "disabled" }
                    ]
                    textRole: "label"
                    valueRole: "value"
                    currentIndex: root.tileMode === "enabled" ? 1
                        : root.tileMode === "disabled" ? 2 : 0
                    onActivated: root.tileMode = String(currentValue)
                }
            }

            ColumnLayout {
                Layout.fillWidth: true

                Label {
                    text: qsTr("Icon style")
                    color: root.theme.text
                }

                ComboBox {
                    id: styleCombo
                    objectName: "styleCombo"
                    Accessible.name: qsTr("Icon style")

                    Layout.fillWidth: true
                    enabled: root.snapshotLoaded && !root.applyInFlight
                    model: root.styleChoices
                    textRole: "name"
                    valueRole: "id"
                    currentIndex: IconPropertiesDraft.styleIndex(
                        root.styleChoices, root.styleReference)
                    onActivated: root.styleReference = String(currentValue)
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: root.draftErrorMessage.length > 0
            textFormat: Text.PlainText
            text: root.draftErrorMessage
            color: root.theme.error
            wrapMode: Text.WordWrap
        }

        Item {
            Layout.fillHeight: true
        }

        RowLayout {
            Layout.fillWidth: true

            Button {
                objectName: "resetButton"
                text: qsTr("Reset")
                enabled: root.canReset
                onClicked: root.resetOverride()
            }

            Item {
                Layout.fillWidth: true
            }

            Button {
                objectName: "cancelButton"
                text: qsTr("Cancel")
                enabled: !root.applyInFlight
                onClicked: root.cancelDraft()
            }

            Button {
                objectName: "applyButton"
                text: qsTr("Apply")
                enabled: root.canApply
                onClicked: root.applyDraft()
            }
        }
    }
    }

    FileDialog {
        id: imageDialog
        objectName: "iconImageDialog"

        title: qsTr("Choose custom icon")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Image files (*.png *.svg *.svgz *.jpg *.jpeg *.webp)")]
        onAccepted: root.customGlyph = selectedFile.toString()
    }
}
