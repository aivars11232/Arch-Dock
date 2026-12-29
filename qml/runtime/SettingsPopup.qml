pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window
import ArchDock.Input 1.0
import ArchDock.Rendering 1.0
import org.kde.kirigami as Kirigami
import "CapabilityModel.js" as CapabilityModel
import "PlacementStatus.js" as PlacementStatus
import "SettingsEditorModel.js" as EditorModel
import "StudioNavigation.js" as StudioNavigation
import "StudioThemes.js" as StudioThemes
import "VisibilityStatus.js" as VisibilityStatus

// Panel Studio: Arch Dock's settings window. It edits one panel at a time
// through a draft (SettingsEditorModel) that the backend validates on every
// change and saves on Apply as one transaction, with a live preview drawn by
// the shared renderer. Its pages cover the panel, its icons, themes, presets,
// profiles and 3D; only settings the panel's capabilities allow are shown.
Window {
    id: root

    // Panel Studio's own look (UI Themes); its controls take the theme's
    // colours from the window's palette.
    readonly property string studioThemeId: typeof dockSettings !== "undefined" && dockSettings
        ? String(dockSettings.studioTheme || "") : ""
    readonly property var studioTheme: StudioThemes.theme(studioThemeId)
    function chooseStudioTheme(themeId) {
        if (typeof dockSettings !== "undefined" && dockSettings)
            dockSettings.studioTheme = String(themeId);
    }
    readonly property bool currentThemesPage: mainTabIndex === 6
    readonly property bool currentUpdatesPage: mainTabIndex === 7
    // The Update button's updater (or a test's stand-in) and its hold:
    // while an update runs, only the Updates page is open.
    readonly property var updatesService: typeof archDockUpdates !== "undefined" ? archDockUpdates : null
    readonly property bool updateHold: updatesService !== null && updatesService.holdsSettings === true
    onUpdateHoldChanged: if (updateHold) setMainTab(7)
    // A bar's Plasma widgets are on its own Panels page, Widgets.
    readonly property bool currentWidgetsPage: mainTabIndex === 1 && subTabIndex === 12
    // The words of working controls are set for the active and inactive
    // window only: a colour set for every state would also cover switched-off
    // controls, which then looked like working ones. Switched-off words take
    // the theme's faint colour (palette.disabled, below).
    palette.window: studioTheme.windowBottom
    palette.active.windowText: studioTheme.text
    palette.inactive.windowText: studioTheme.text
    palette.base: studioTheme.controlBase
    palette.alternateBase: studioTheme.row
    palette.active.text: studioTheme.controlText
    palette.inactive.text: studioTheme.controlText
    palette.button: studioTheme.controlButton
    palette.active.buttonText: studioTheme.controlText
    palette.inactive.buttonText: studioTheme.controlText
    palette.brightText: studioTheme.accentText
    palette.highlight: studioTheme.accent
    palette.highlightedText: studioTheme.accentText
    palette.placeholderText: studioTheme.controlPlaceholder
    palette.mid: studioTheme.controlBorder
    palette.midlight: studioTheme.rowBorderHover
    palette.dark: studioTheme.accent
    palette.light: studioTheme.textSecondary
    palette.shadow: "#000000"
    palette.toolTipBase: studioTheme.card
    palette.toolTipText: studioTheme.text
    palette.link: studioTheme.accent
    palette.disabled.windowText: studioTheme.textMuted
    palette.disabled.text: studioTheme.textMuted
    palette.disabled.buttonText: studioTheme.textMuted

    readonly property bool renderingModuleReady: RenderingModuleProbe.ready
    property string selectedPanelId: panelRegistry.activePanelId
    property bool showPanels: false
    property int mainTabIndex: 0
    property int subTabIndex: 0
    property var subTabMemory: [0, 0, 0, 0, 0, 0, 0, 0]
    // The settings being edited, as the window shows them: setting this works
    // out again everything the window shows.
    property var editorSession: EditorModel.emptySession("", "")
    // One change goes through several steps: the setting, what goes with it,
    // Arch Dock's answer. They are made on the session in hand, and the
    // window shows them once, when the change is whole.
    readonly property var hand: ({ session: null, changes: 0 })
    function currentSession() {
        const shown = editorSession;
        return hand.changes > 0 ? hand.session : shown;
    }
    function stageSession(next) {
        if (hand.changes > 0)
            hand.session = next;
        else
            editorSession = next;
    }
    function changeWhole(change) {
        if (hand.changes === 0)
            hand.session = editorSession;
        ++hand.changes;
        try {
            return change();
        } finally {
            if (--hand.changes === 0) {
                const made = hand.session;
                hand.session = null;
                if (made !== editorSession)
                    editorSession = made;
            }
        }
    }
    property var artifactDraft: ({})
    property string themeTargetPanelId: ""
    property var colorField: null
    property string studioError: ""
    property string studioWarning: ""
    // Why no panel is shown while the saved panels could not be read or first
    // saved, and what to do; "" while they are.
    readonly property string savedPanelsProblem: panelRegistry.persistenceBlocked
        ? CapabilityModel.savedPanelsProblem(panelRegistry.migrationDiagnostic) : ""
    property bool internalPanelSelection: false
    // The preview follows the draft's Edge, so a panel moved to another kind
    // of edge in Panel Studio is drawn turned at once.
    readonly property string previewMode: rendererPreviewMode(selectedRendererCandidate)
    property string previewPresentationState: "open"
    property int previewStateEntry: 1
    property string previewIconState: "normal"
    // Icons > Behavior with an animation the pointer starts, on every panel:
    // the preview takes no pointer, so one icon is shown as under it.
    readonly property bool previewShowsHoverAnimation: mainTabIndex === 2 && subTabIndex === 1
        && String(panelValue("iconAnimation", "none")) !== "none"
        && String(panelValue("animationTrigger", "hover")) === "hover"
    readonly property bool compactStudio: width < 820 || height < 600
    property bool expandedCompactPreview: false

    function revealFocus(item) {
        let ancestor = item
        while (ancestor && ancestor !== studioScroll) ancestor = ancestor.parent
        const flick = studioScroll.contentItem
        if (ancestor !== studioScroll || !flick || !flick.contentItem) return
        const position = item.mapToItem(flick.contentItem, 0, 0)
        if (position.y < flick.contentY) flick.contentY = Math.max(0, position.y)
        else if (position.y + item.height > flick.contentY + flick.height)
            flick.contentY = Math.max(0, Math.min(flick.contentHeight - flick.height,
                position.y + item.height - flick.height))
    }
    onActiveFocusItemChanged: revealFocus(activeFocusItem)
    // Selection drives the embedded preview; explicit actions start desktop audition.
    property string selectedPresetId: ""
    property string presetNoticeText: ""
    property bool presetNoticeIsError: false
    property string profileNotice: ""
    property bool profileNoticeIsError: false
    // Said before a profile or preset is given a name its store would refuse.
    readonly property string longNameText: qsTr("This name is too long. Use a shorter one.")
    readonly property var profilesService: typeof profileManager === "undefined" ? null : profileManager
    readonly property var profiles: {
        const revision = profilesService ? profilesService.revision : 0;
        // Read again when the page opens: what an apply would make depends on
        // the panels there are by then.
        const opened = currentProfilePage;
        return profilesService ? profilesService.listProfiles() : [];
    }
    // Why no panel can be changed while a profile is being applied, or an
    // interrupted change waits to be recovered; "" while neither is so.
    readonly property string profileRefusal: {
        const revision = profilesService ? profilesService.revision : 0;
        return typeof panelController.profileRefusal === "function" ? String(panelController.profileRefusal() || "") : "";
    }
    // The settings pages are switched off until Recover Interrupted Apply.
    readonly property bool profileRecoveryWaits: profilesService !== null
        && (profilesService.status || {}).recoveryRequired === true
    readonly property bool currentProfilePage: mainTabIndex === 5 && subTabIndex < 3
    // Panel Studio edits a panel of a saved profile, not the desktop, while
    // this names the profile: the same pages, on the profile's own copy of
    // the panel. Apply saves the profile; the desktop changes when the
    // profile is applied.
    property string profileId: ""
    readonly property bool profileMode: profileId.length > 0
    // The desktop panel to come back to from a profile.
    property string profileReturnPanelId: ""
    // Where the profile's panel is: "free", or its edge. A free panel's
    // editor values do not name it.
    property string profilePanelEdge: ""
    // Whether the profile's panel is one of Arch Dock's bars, by its own
    // record: the desktop may hold another panel of that number, or none.
    property bool profilePanelBar: false
    // Whether the panel being edited is one of Arch Dock's bars: a profile's
    // copy by its own record, a new panel a preset is tried on where it is
    // along an edge.
    readonly property bool editedPanelIsBar: profileMode ? profilePanelBar
        : auditionActive && auditionStatus.temporary === true ? auditionEdge !== "free" : barSelected
    // Where the panel a preset is tried on is: "free", or its edge.
    readonly property string auditionEdge: String((auditionStatus.draftValues || ({})).edge || "bottom")
    // Who shows it along its edge, for the preview to draw it so.
    readonly property string editedPanelHost: editedPanelIsBar ? "bar" : "plasma"
    // A saved profile's copy keeps no shared settings; once applied, the dock
    // draws it with the desktop's (Magnification, Reflections, Indicators, all
    // animations turned off), so its preview does too.
    readonly property var desktopDrawnGlobals: {
        if (!profileMode || !panelController)
            return ({});
        const drawn = panelController.dockConfiguration(profileReturnPanelId || "bottom") || ({});
        return ({ magnificationEnabled: drawn.magnificationEnabled, magnification: drawn.magnification,
                  showReflections: drawn.showReflections, showIndicators: drawn.showIndicators,
                  reducedMotion: drawn.reducedMotion });
    }
    readonly property var editedProfile: {
        for (const profile of profiles)
            if (profile.id === profileId) return profile;
        return null;
    }
    // The edited panel's name as it is drafted. The chosen panel is read
    // before the draft: worked out here for the first time, as the window
    // opens, it loads the draft the name comes from.
    readonly property string editedPanelName: {
        const panel = selectedPanelId;
        const drafted = String(panelValue("name", ""));
        return profileMode || drafted.length > 0 ? drafted : panelRegistry.panelName(panel);
    }

    readonly property var auditionService: typeof presetAudition === "undefined" ? null : presetAudition
    readonly property var auditionStatus: {
        const revision = auditionService ? auditionService.revision : 0;
        return auditionService ? auditionService.status : ({ state: "IDLE" });
    }
    readonly property bool auditionActive: auditionStatus.state === "ACTIVE"
    readonly property bool auditionBusy: auditionStatus.state !== "IDLE"
    property var auditionCustomizations: ({})
    property string auditionOriginalPanelId: ""
    // Whether the editor holds a trial's draft (a preset, or a 3D edit, on
    // the desktop) and not the saved settings of the panel.
    property bool auditionDraftLoaded: false
    property bool auditionNewPanel: false
    property bool auditionRecommendIcons: !String((panelRegistry.panelValue(selectedPanelId, "presetOrigin") || {}).iconPresetId || "").length
    readonly property var auditionDefaults: {
        const revision = auditionService ? auditionService.revision : 0;
        return auditionService ? auditionService.defaultSelection() : ({});
    }
    readonly property string auditionPresetId: auditionBusy
        ? String(auditionStatus.presetId || "") : selectedPresetId
    readonly property string auditionKind: auditionBusy
        ? String(auditionStatus.kind || "panel") : String(currentPresetPage && currentPresetPage.kind || "panel")
    readonly property bool auditionSelectedDefault: auditionPresetId.length > 0
        && String(auditionDefaults[auditionKind === "panel" ? "panelPresetId" : "iconPresetId"] || "") === auditionPresetId
    readonly property string auditionGuardError: {
        const revision = panelController.visibilityRevision;
        const guards = panelController.panelInteractionGuards(auditionBusy
            ? String(auditionStatus.panelId || selectedPanelId) : selectedPanelId);
        return guards.editMode ? "edit-mode-active" : guards.popupOpen ? "popup-open"
            : guards.dragActive ? "drag-active" : "";
    }
    readonly property bool showingAuditionDraft: auditionActive && currentPresetPage !== null
        && currentPresetPage.kind === auditionKind && selectedPresetId === auditionPresetId

    // The catalog the current page lists, or null on every other page.
    readonly property var currentPresetPage:
        StudioNavigation.presetPage(mainTabIndex, subTabIndex)
    readonly property var presetCards: {
        const revision = presetLibrary.revision;
        const auditionRevision = auditionService ? auditionService.revision : 0;
        const page = currentPresetPage;
        if (!page || profileMode)
            return [];
        return presetsForSelectedPanel(page.kind, page.scope);
    }

    // The presets made for the selected panel. A free panel lists free-panel
    // presets and an edge panel the edge presets of its orientation: a free
    // panel has no use for horizontal or vertical panel presets. Icon
    // presets set only icon
    // values, which act on every panel.
    function presetsForSelectedPanel(kind, scope) {
        const revision = presetLibrary.revision;
        if (kind !== "panel")
            return presetLibrary.iconPresets(scope);
        const free = !isNativePanel();
        const edge = String(panelValue("edge", "bottom"));
        const orientation = free ? "free"
            : edge === "left" || edge === "right" ? "vertical" : "horizontal";
        const cards = scope === "all"
            ? Array.from(presetLibrary.panelPresets("builtin")).concat(Array.from(presetLibrary.panelPresets("user")))
            : presetLibrary.panelPresets(scope);
        return cards.filter(function(card) {
            const freePreset = String(card.hostKind || "") === "free-desktop";
            return free ? freePreset
                : !freePreset && (card.orientations || []).includes(orientation);
        });
    }
    readonly property var selectedPresetCard: {
        const cards = presetCards;
        for (let index = 0; index < cards.length; ++index) {
            if (String(cards[index].id || "") === selectedPresetId)
                return cards[index];
        }
        return null;
    }
    // The selected preset plays its motion here unless reduced motion is on.
    readonly property var selectedPresetCandidate:
        showingAuditionDraft ? selectedRendererCandidate : EditorModel.presetRendererCandidate(selectedPresetCard,
            Boolean(globalValue("reducedMotion", false)))
    readonly property var selectedPresetTheme:
        showingAuditionDraft ? selectedPreviewTheme : EditorModel.presetPreviewTheme(selectedPresetCard)
    readonly property string selectedPresetPreviewMode:
        showingAuditionDraft ? rendererPreviewMode(selectedRendererCandidate) : String(selectedPresetCard && selectedPresetCard.preview
            && selectedPresetCard.preview.previewMode || "horizontal")
    readonly property bool presetPreviewActive:
        EditorModel.presetState(selectedPresetCard) !== "incompatible"

    readonly property int panelRevision: panelRegistry.revision
    readonly property bool barSelected: {
        const revision = panelRevision;
        return String(panelRegistry.panelValue(selectedPanelId, "edgeHost") || "") === "bar";
    }
    // What Plasma cuts of the panel in the draft: on a Plasma-held edge
    // panel that hides at times, its icons over their stands or its
    // holographic icons (VisibilityStatus.plasmaCut). Not for a profile's
    // copy or a preview, whose host cannot be told.
    readonly property string plasmaCut: profileMode || auditionBusy ? "" : VisibilityStatus.plasmaCut({
        plasmaHeld: isNativePanel() && !barSelected,
        visible: panelValue("visible", true),
        visibilityMode: panelValue("visibilityMode", "always"),
        pedestalShape: panelValue("pedestalShape", "none"),
        hologramIcons: panelValue("hologramIcons", false) === true,
        hologramBeam: panelValue("hologramBeam", true) })
    // Whether the panel menu's "Make it an Arch Dock bar" can act on the panel
    // shown here: a panel Plasma holds and shows, as it is saved. Bars that
    // cannot hide would end its hiding.
    readonly property bool canBecomeBar: isNativePanel() && !editedPanelIsBar
        && !profileMode && !auditionBusy && !hasPendingChanges && panelValue("visible", true) !== false
        && (panelController.barsCanHide !== false
            || !VisibilityStatus.hidesAtTimes(panelValue("visibilityMode", "always")))
    // The bar's widgets in their order along it, read while its page is shown.
    readonly property var selectedBarWidgets: {
        const revision = panelRevision;
        return currentWidgetsPage && barSelected && !profileMode
            ? Array.from(panelController.barWidgetList(selectedPanelId) || []) : [];
    }
    // Plasma's installed widgets, read again each time the list to add from opens.
    property var installedBarWidgets: []
    property string barWidgetsNotice: ""
    function changeBarWidgets(done) {
        barWidgetsNotice = done ? "" : qsTr("The bar's widgets could not be changed just now. Try again in a moment.");
    }
    readonly property int placementRevision: panelController.nativePlacementRevision
    readonly property int nativeVisibilityRevision: panelController.nativeVisibilityRevision
    readonly property bool hasSettingsChanges: EditorModel.dirty(editorSession)
    readonly property bool hasArtifactChanges: String(artifactDraft.action || "").length > 0
    readonly property bool hasPendingChanges: hasSettingsChanges || hasArtifactChanges
    readonly property var selectedCapabilityResolution: editorSession.capabilityResolution || ({})
    // Every theme the edited panel can wear, as it would, and the settings their
    // sample cards are drawn over. Both are asked for when the page showing
    // the cards opens, and kept while the panel is edited there: a change is
    // seen on the desktop, and drawing every card again for each one held the
    // window for a second. Another place or layout, which decides what themes
    // fit the panel, makes them again.
    readonly property var themeCards: ({ made: 0, madeFor: "", session: null, themes: [] })
    function resolvedThemes() {
        const session = editorSession;
        const madeFor = JSON.stringify([session.loaded, profileId, session.panelId].concat(
            ["edge", "type", "layout", "rendererTier"].map(function(key) { return root.panelValue(key, ""); })));
        if (themeCards.madeFor !== madeFor) {
            themeCards.themes = CapabilityModel.availableItems(session.themesOnRequest !== true ? session.themes
                : JSON.parse(panelController.resolvedThemeDefinitionsText(session.panelId,
                                                                          EditorModel.transactionPanelCandidate(session))));
            themeCards.session = session;
            themeCards.madeFor = madeFor;
            ++themeCards.made;
        }
        return themeCards.themes;
    }
    function themeCard(themeId) {
        return themeCards.themes.find(function(theme) { return String(theme.id || "") === themeId; }) || ({});
    }
    readonly property var selectedRendererCandidate:
        EditorModel.rendererCandidate(editorSession)
    // The picture of the panel in the window: the parts it is drawn from, of
    // which only those that changed are drawn again. A change is shown on the
    // desktop panel first and in the picture a moment later, so that drawing
    // the picture does not keep the desktop panel waiting for its settings.
    readonly property SettingsRecord picture: SettingsRecord {
        source: ({ panel: {}, entries: [], entriesGiven: false, bare: false, capabilities: {}, theme: {},
                   iconStyle: {}, indicator: {}, mode: "horizontal" })
    }
    onEditorSessionChanged: {
        Qt.callLater(root.ensureOfferedSubtab);
        if (!livePreviewShown)
            drawPicture();
        else if (!pictureTimer.running)
            pictureTimer.start();
    }
    readonly property Timer pictureTimer: Timer {
        interval: 40
        onTriggered: root.drawPicture()
    }
    // Worked out from the session itself: drawn at once, what is bound to the
    // session may not have been worked out again yet.
    function drawPicture() {
        pictureTimer.stop();
        const panel = EditorModel.rendererCandidate(editorSession);
        const theme = rendererPreviewTheme(panel);
        const mode = rendererPreviewMode(panel);
        const entries = panel.segmentEntries;
        picture.source = { panel: panel, entries: entries || [], entriesGiven: entries !== undefined,
            bare: mode !== "free" && entries !== undefined && entries.length === 0,
            capabilities: editorSession.capabilityResolution || {}, theme: theme,
            iconStyle: panel.iconStyleDefinition || {}, indicator: theme.indicatorStyle || {}, mode: mode };
    }
    // The Studio edits one panel: the one whose "Configure Arch Dock…" opened
    // it, as Plasma's own panel settings do. Its "Add panel…" opens the new
    // panel page instead: a free panel, or one on any screen edge, as many on
    // an edge as wanted; the preview shows the bare panel, a free one in the
    // default panel preset's look when one for free panels is set. Once
    // added, the window edits the new panel.
    readonly property var newPanelKinds: ["free", "top", "bottom", "left", "right"]
    // The new panel's place: "free", "top", "bottom", "left" or "right", or
    // "" while the window edits a panel.
    property string newPanelEdge: ""
    readonly property bool newPanelPicked: newPanelEdge.length > 0
    // The screen edges where a panel already stands (Arch Dock's, Plasma's
    // own or another dock's), read when the new panel page opens: there is
    // one panel to an edge, so those cannot take a new one.
    property var occupiedEdges: []
    // Panels removed earlier whose settings Arch Dock kept, newest first,
    // read when the new panel page opens: each can be brought back from
    // there as it was.
    property var removedPanelList: []
    function newPanelPlaceFree(edge) {
        return edge === "free" || !occupiedEdges.includes(edge);
    }
    // The place of the panel the window edits, as the new panel page names it.
    readonly property string selectedPanelKind: {
        const revision = panelRevision;
        const edge = String((profileMode ? panelValue("edge", profilePanelEdge) : panelRegistry.panelValue(selectedPanelId, "edge")) || "");
        return newPanelKinds.includes(edge) ? edge : "";
    }
    function newPanelKindName(edge) {
        return edge === "free" ? qsTr("Free panel")
            : edge === "top" ? qsTr("Top edge")
            : edge === "bottom" ? qsTr("Bottom edge")
            : edge === "left" ? qsTr("Left edge")
            : edge === "right" ? qsTr("Right edge") : "";
    }
    function newPanelDescription(edge) {
        return edge === "free" ? qsTr("Add a new, empty free panel to the desktop")
            : qsTr("Add a new, empty panel on the screen's %1 edge").arg(edge);
    }
    function newPanelName(edge) {
        return edge === "free" ? qsTr("New free panel")
            : edge === "top" ? qsTr("New top panel")
            : edge === "bottom" ? qsTr("New bottom panel")
            : edge === "left" ? qsTr("New left panel")
            : edge === "right" ? qsTr("New right panel") : "";
    }
    // The panel list and its button belong to Panels; the preview to the
    // pages that show the panel: Overview, Icons,
    // Icon Tiles and Pedestals. In Panels it shows only the new panel being
    // added or a preset being previewed.
    readonly property bool previewSection: mainTabIndex === 0 || mainTabIndex === 2
        || mainTabIndex === 3 || mainTabIndex === 4
        || (mainTabIndex === 1 && (newPanelPicked || presetPreviewActive))
    readonly property var newFreePanelCard: {
        const revision = presetLibrary.revision;
        const presetId = String(auditionDefaults.panelPresetId || "");
        if (presetId.length === 0)
            return null;
        const cards = Array.from(presetLibrary.panelPresets("builtin"))
            .concat(Array.from(presetLibrary.panelPresets("user")));
        return cards.find(function(card) {
            return String(card.id) === presetId
                && String((EditorModel.presetRendererCandidate(card, true) || {}).edge || "") === "free";
        }) || null;
    }
    readonly property var newFreePanelDefinition: newFreePanelCard
        ? EditorModel.presetRendererCandidate(newFreePanelCard, true)
        : ({ edge: "free", type: "empty", layout: "circular", layoutRadius: 145,
             width: 420, height: 420, rendererTier: "procedural2d" })
    readonly property var newFreePanelTheme: newFreePanelCard
        ? EditorModel.presetPreviewTheme(newFreePanelCard) : ({})
    // The picked new panel as the preview draws it: a new edge panel is
    // empty, and drawn bare along its edge.
    readonly property var newPanelDefinition: newPanelEdge === "free" ? newFreePanelDefinition
        : ({ edge: newPanelEdge, type: "empty", rendererTier: "procedural2d" })
    // A panel along an edge takes its length from what is on it: with no
    // applications yet it had nothing to draw, and the preview of a hidden
    // Bottom panel stayed empty. It is shown bare.
    // The picture of the panel shown in the preview card, where one is.
    readonly property var shownPanelPreview: newPanelPicked ? null
        : presetPreviewActive ? (showingAuditionDraft ? presetPreviewLoader.item : null)
        : embeddedRendererPreview
    // The card's height: as it was (210), or a side panel's picture's own
    // length with the card's title and status, at most half the window.
    readonly property real previewCardHeight: {
        const natural = shownPanelPreview ? Number(shownPanelPreview.naturalHeight || 0) : 0
        if (!(natural > 0))
            return 210
        const chrome = 2 * 8 + 2 * 6 + previewCardTitle.implicitHeight + previewCardStatus.implicitHeight
        return Math.round(Math.max(210, Math.min(height / 2, chrome + natural)))
    }
    // The desktop panel being edited, which stays shown while the Studio edits
    // it if it hides (not a saved profile's copy, a new panel's page, or while
    // an update holds the settings).
    readonly property string desktopEditedPanelId: visible && !profileMode && !newPanelPicked && !updateHold
        ? selectedPanelId : ""
    onDesktopEditedPanelIdChanged: if (typeof panelController.setStudioEditedPanel === "function")
        panelController.setStudioEditedPanel(desktopEditedPanelId)
    readonly property bool previewShowsBarePanel: !presetPreviewActive && previewMode !== "free"
        && selectedRendererCandidate.segmentEntries !== undefined
        && selectedRendererCandidate.segmentEntries.length === 0
    readonly property var selectedPreviewTheme:
        rendererPreviewTheme(selectedRendererCandidate)
    readonly property string scene3DOffTier:
        CapabilityModel.scene3DOffTier(selectedCapabilityResolution, selectedPreviewTheme)
    readonly property bool scene3DControlsAvailable: Boolean(
        CapabilityModel.scene3DControlsAvailable(selectedCapabilityResolution,
            selectedPreviewTheme, embeddedRendererPreview.panelSceneItem.true3DCapability))
        && scene3DOffTier.length > 0
    readonly property bool scene3DQualityVisible: scene3DControlsAvailable
        && embeddedRendererPreview.panelSceneItem.effectiveRendererTier === "true3d"
    readonly property var scenePresentationMechanisms:
        CapabilityModel.scenePresentationMechanisms(selectedCapabilityResolution,
            selectedPreviewTheme, embeddedRendererPreview.panelSceneItem.effectiveRendererTier)
    // Plasma's own state of the panel: a profile's copy has none.
    readonly property var selectedPlacementResult: {
        const revision = placementRevision;
        return profileMode ? ({}) : panelController.nativePanelPlacementStatus(selectedPanelId);
    }
    readonly property var selectedVisibilityResult: {
        const revision = nativeVisibilityRevision;
        return profileMode ? ({}) : panelController.nativePanelVisibilityStatus(selectedPanelId);
    }
    readonly property var currentSubtabs: StudioNavigation.subtabsFor(mainTabIndex)
    readonly property var mainTabLabels: StudioNavigation.mainLabels()
    // One icon per section of StudioNavigation.sections, in order.
    // UI Themes wears Arch Dock's own logo.
    readonly property var mainTabIcons: ["view-dashboard", "preferences-desktop-display", "preferences-desktop-icons", "draw-rectangle", "draw-ellipse", "document-save", "org.archdock.ArchDock", "system-software-update"]

    function titleCase(value) {
        const text = String(value || "").replace(/-/g, " ");
        return text.length === 0 ? text : text.charAt(0).toUpperCase() + text.slice(1);
    }

    function optionIndex(options, value) {
        const source = options || [];
        for (let index = 0; index < source.length; ++index) {
            if (source[index].value === value)
                return index;
        }
        return 0;
    }

    function rendererPreviewMode(candidate) {
        const edge = String(candidate && candidate.edge
            || (profileMode ? panelValue("edge", profilePanelEdge) : panelRegistry.panelValue(selectedPanelId, "edge"))
            || "bottom");
        if (edge === "free")
            return "free";
        return edge === "left" || edge === "right"
            ? "vertical" : "horizontal";
    }

    function rendererPreviewTheme(candidate) {
        const themeId = String(candidate && (candidate.panelThemeId
            || candidate.completeThemeId) || "");
        const activeTheme = editorSession.themeDefinition || {};
        if (themeId.length === 0 || String(activeTheme.id || "") === themeId)
            return activeTheme;
        const themes = editorSession.themes || [];
        for (let index = 0; index < themes.length; ++index) {
            if (String(themes[index].id || "") === themeId)
                return CapabilityModel.normalized(themes[index]);
        }
        if (String(activeTheme.id || "") === themeId)
            return activeTheme;
        return {};
    }

    function themeRendererCandidate(theme) {
        return EditorModel.rendererThemeCandidate(themeCards.session || editorSession, theme);
    }

    function resetRendererPreview(candidate) {
        previewPresentationState = String(candidate.presentationMode
            || (candidate.presentation || {}).mode || "open");
        previewStateEntry = 1;
        previewIconState = "normal";
    }

    // The snapshot the editor was last built from. Rebuilding the form and
    // its live preview is costly, so a revision that leaves this panel's
    // snapshot as it was does not rebuild anything.
    property string loadedSnapshotText: ""
    // The snapshot the applications shown were last taken from.
    property string shownEntriesText: ""
    property bool editorReloadQueued: false

    // Every registry or content revision asks for one reload; they are
    // coalesced into one per event-loop turn.
    function queueEditorReload() {
        if (editorReloadQueued) return;
        editorReloadQueued = true;
        Qt.callLater(function() {
            root.editorReloadQueued = false;
            // A hidden Studio reloads when it is shown; an audition owns the
            // draft, and loads the panel itself when it is over.
            if (root.auditionBusy || root.auditionDraftLoaded || !root.visible) return;
            if (!root.profileMode && !root.panelExists(root.selectedPanelId)) {
                root.dropRemovedPanelDraft();
                root.showSavedPanel(root.selectedPanelId);
                return;
            }
            const text = root.editorSnapshotText(root.selectedPanelId);
            if (text === root.loadedSnapshotText && root.editorSession.loaded) return;
            const snapshot = JSON.parse(text);
            if (!root.hasPendingChanges) root.loadEditor(root.selectedPanelId, text);
            else if (snapshot && snapshot.success === true && root.editorSession.loaded
                     && Number(snapshot.revision) !== Number(root.editorSession.revision)) {
                // The panel's settings changed outside Panel Studio while
                // its changes were not applied: they are kept on the new
                // settings, and the desktop shows them so.
                root.loadedSnapshotText = text;
                root.changeWhole(function() {
                    root.stageSession(EditorModel.rebase(root.currentSession(), snapshot));
                    root.refreshProjection();
                });
            } else {
                root.loadedSnapshotText = text;
                root.editorSession = EditorModel.withContentFeedback(root.editorSession, snapshot);
            }
        });
    }

    function panelExists(panelId) {
        return Array.from(panelRegistry.panelIds).includes(String(panelId));
    }
    // The panel being edited was removed: its changes cannot be applied any
    // more, so they go with it, and so does an open question about them.
    function dropRemovedPanelDraft() {
        if (hasPendingChanges || studioForm.holdsTypedText)
            discardStudioChanges();
        if (pendingSwitch.length > 0) {
            pendingSwitch = "";
            unappliedChangesDialog.close();
        }
    }

    function loadEditor(panelId, prefetchedText) {
        auditionDraftLoaded = false;
        const normalizedPanelId = String(panelId || "");
        if (normalizedPanelId.length === 0) {
            stageSession(EditorModel.emptySession("panel-not-found", qsTr("No panel is selected.")));
            loadedSnapshotText = "";
            return false;
        }
        projectionTimer.stop();
        livePreviewShown = false;
        loadedSnapshotText = prefetchedText || editorSnapshotText(normalizedPanelId);
        shownEntriesText = loadedSnapshotText;
        const loaded = EditorModel.load(JSON.parse(loadedSnapshotText));
        stageSession(loaded);
        if (!loaded.loaded) {
            // With no saved panel read, the window's warning says it all.
            studioError = savedPanelsProblem.length > 0 ? ""
                : qsTr("Panel settings could not be loaded (%1).").arg(loaded.errorCode);
            return false;
        }
        resetRendererPreview(EditorModel.rendererCandidate(loaded));
        studioError = "";
        studioWarning = "";
        return true;
    }

    // The new panel page (a panel's "Add panel…"). The panel being edited
    // keeps its changes until they are applied or dropped: while some are
    // not, the user is asked first.
    function openNewPanelPage(edge) {
        // While an update holds the settings only the Updates page is open.
        if (updateHold) {
            openUpdatesPage();
            return false;
        }
        occupiedEdges = Array.from(panelController.occupiedScreenEdges() || []);
        removedPanelList = Array.from(panelController.removedPanels() || []);
        const wanted = newPanelKinds.includes(String(edge)) ? String(edge) : "free";
        const place = newPanelPlaceFree(wanted) ? wanted : "free";
        if (auditionBusy) {
            studioError = qsTr("Apply or cancel desktop audition before adding a panel.");
            return false;
        }
        if (hasPendingChanges) {
            askBeforeLeaving("new:" + place);
            return false;
        }
        if (!leaveProfileMode())
            return false;
        // A look being tried on the panel left behind is not one of the new panel's.
        selectedPresetId = "";
        newPanelEdge = place;
        studioError = "";
        setMainTab(1);
        return true;
    }
    // The Updates page, from an update's notice or after the restart.
    function openUpdatesPage() {
        if (!sectionOffered(7))
            return false;
        if (profileMode && !leaveProfileMode())
            return false;
        newPanelEdge = "";
        setMainTab(7);
        return true;
    }
    // Update Now: changes not applied yet are applied or discarded first,
    // because updating closes Panel Studio.
    function requestUpdate() {
        if (!updatesService)
            return;
        if (hasPendingChanges) {
            askBeforeLeaving("update");
            return;
        }
        updatesService.update();
    }
    // Restart Arch Dock closes Panel Studio too: the same question first, so
    // a draft never makes the restart wait.
    function requestRestart() {
        if (!updatesService)
            return;
        if (hasPendingChanges) {
            askBeforeLeaving("restart");
            return;
        }
        updatesService.restartArchDock();
    }
    // Leaving a panel with changes that are not applied: Apply, Discard or
    // Keep editing. `target` is a panel id, "new:<place>", "update" or
    // "restart".
    property string pendingSwitch: ""
    function askBeforeLeaving(target) {
        pendingSwitch = String(target);
        unappliedChangesDialog.open();
    }
    // "Configure Arch Dock…" on a panel: the window edits that panel, from
    // its first page; one with changes not applied yet asks first.
    function editPanel(panelId) {
        const id = String(panelId || "");
        if (id.length === 0)
            return false;
        if (updateHold) {
            openUpdatesPage();
            return false;
        }
        if (id !== selectedPanelId && auditionBusy) {
            studioError = qsTr("Apply or cancel desktop audition before editing another panel.");
            return false;
        }
        if ((id !== selectedPanelId || profileMode) && hasPendingChanges) {
            askBeforeLeaving(id);
            return false;
        }
        newPanelEdge = "";
        continueSwitch(id);
        return true;
    }
    function continueSwitch(target) {
        const place = String(target);
        if (place === "update") {
            if (updatesService)
                updatesService.update();
            return;
        }
        if (place === "restart") {
            if (updatesService)
                updatesService.restartArchDock();
            return;
        }
        if (updateHold) {
            openUpdatesPage();
            return;
        }
        if (place === "profiles") {
            leaveProfileMode();
        } else if (place.startsWith("profile:")) {
            const parts = place.slice(8).split("/");
            editProfilePanel(parts[0], parts.slice(1).join("/"));
        } else if (place.startsWith("new:")) {
            leaveProfileMode();
            openNewPanelPage(place.slice(4));
        } else {
            leaveProfileMode();
            // Removed while the question was open: the window stays here.
            if (!panelExists(target))
                return;
            if (selectPanel(target)) {
                setMainTab(1);
                setSubTab(0);
            }
        }
    }

    // A panel of a saved profile, edited on the profile's own copy; its
    // changes not applied yet are asked about first.
    function editProfilePanel(profile, panelId) {
        const id = String(panelId || "");
        if (!profilesService || String(profile || "").length === 0 || id.length === 0)
            return false;
        if (auditionBusy) {
            studioError = qsTr("Apply or cancel desktop audition before editing a profile.");
            return false;
        }
        if (hasPendingChanges) {
            askBeforeLeaving("profile:" + profile + "/" + id);
            return false;
        }
        dropChoosers();
        clearLivePreview();
        if (!profileMode)
            profileReturnPanelId = selectedPanelId;
        const listed = Array.from(profilesService.profilePanels(profile) || [])
            .find(function(panel) { return String(panel.id) === id; });
        profilePanelEdge = listed ? String(listed.edge || "") : "";
        profilePanelBar = listed ? String(listed.edgeHost || "") === "bar" : false;
        newPanelEdge = "";
        artifactDraft = {};
        internalPanelSelection = true;
        profileId = String(profile);
        selectedPanelId = id;
        internalPanelSelection = false;
        if (!loadEditor(id)) {
            leaveProfileMode();
            return false;
        }
        setMainTab(1);
        setSubTab(0);
        return true;
    }
    // Back to the desktop's panels, on the Profiles page.
    function leaveProfileMode() {
        if (!profileMode)
            return true;
        if (hasPendingChanges) {
            askBeforeLeaving("profiles");
            return false;
        }
        dropChoosers();
        const back = profileReturnPanelId.length > 0 && panelExists(profileReturnPanelId)
            ? profileReturnPanelId : panelRegistry.activePanelId;
        profileId = "";
        profileReturnPanelId = "";
        profilePanelEdge = "";
        profilePanelBar = false;
        internalPanelSelection = true;
        selectedPanelId = back;
        internalPanelSelection = false;
        loadEditor(back);
        setMainTab(5);
        setSubTab(0);
        return true;
    }
    // The sidebar: Profiles, while a profile's panel is edited, goes back to
    // the desktop's panels.
    function chooseMainTab(index) {
        if (!sectionOffered(index))
            return;
        if (profileMode && Number(index) === 5) {
            leaveProfileMode();
            return;
        }
        setMainTab(index);
    }

    function selectPanel(panelId) {
        const normalizedPanelId = String(panelId || "");
        if (normalizedPanelId.length === 0 || normalizedPanelId === selectedPanelId)
            return true;
        if (auditionBusy || hasPendingChanges) {
            studioError = qsTr("Apply or cancel the current draft before switching panels.");
            return false;
        }
        dropChoosers();
        barWidgetsNotice = "";
        newPanelEdge = "";
        internalPanelSelection = true;
        selectedPanelId = normalizedPanelId;
        internalPanelSelection = false;
        panelRegistry.setActivePanelId(normalizedPanelId);
        artifactDraft = {};
        return loadEditor(normalizedPanelId);
    }

    function openPanelEditor(panelId) {
        if (selectPanel(panelId)) {
            // (The panel selected before may be the one that is back.)
            newPanelEdge = "";
            setMainTab(1);
            setSubTab(0);
        }
    }

    // Whether a section is offered: Updates only by an installed release
    // build, and while an update runs only Updates.
    function sectionOffered(sectionIndex) {
        const index = Number(sectionIndex);
        if (index === 7)
            return updatesService !== null && updatesService.offered === true;
        return !updateHold;
    }

    // Whether a tab has anything to change on the selected panel. A tab with
    // nothing to change is not shown; tabs keep their
    // indices.
    function subtabAvailable(sectionIndex, subtabIndex) {
        const sectionNumber = Number(sectionIndex);
        const subtabNumber = Number(subtabIndex);
        const presetPage = StudioNavigation.presetPage(sectionNumber, subtabNumber);
        if (sectionNumber === 0 && subtabNumber === 2)
            return tilesApplied;
        if (sectionNumber === 0 && subtabNumber === 3)
            return standsApplied;
        if (presetPage) {
            // Presets are tried on the desktop, so a profile's panel has no
            // Presets page; its decorations are on Appearance.
            if (profileMode)
                return false;
            // Your own catalog appears once it holds a preset for this panel.
            return presetPage.scope !== "user"
                || presetsForSelectedPanel(presetPage.kind, "user").length > 0;
        }
        if (sectionNumber === 1) {
            // Their presets are on Presets.
            if (subtabNumber === 7 || subtabNumber === 8)
                return false;
            if (subtabNumber === 1)
                return fieldsForSection("panels-size").length > 0;
            // Behavior's first row is its heading.
            if (subtabNumber === 3)
                return panelBehaviorRows().length > 1;
            if (subtabNumber === 4)
                return fieldsForSection("panels-layout").length > 0;
            if (subtabNumber === 5)
                return fieldDescriptor("segments", "panel") !== null;
            if (subtabNumber === 9)
                return panelAnimationRows().length > 0;
            if (subtabNumber === 11)
                return fieldsForSection("panels-hologram").length > 0;
            // A bar's own Plasma widgets, and what they stand on; a profile's
            // copy of a bar keeps the widgets it was saved with.
            if (subtabNumber === 12)
                return profileMode ? fieldsForSection("panels-widgets").length > 0 : barSelected;
            if (subtabNumber === 10)
                return editedPanelIsBar ? barDepthRows().length > 0 : scene3DControlsAvailable || (!isNativePanel()
                    && EditorModel.platformTier(panelValue("rendererTier", "")
                        || (selectedCapabilityResolution.renderer || {}).requestedTier));
        }
        if (sectionNumber === 2) {
            if (subtabNumber === 2)
                return fieldsForSection("icons-indicators").length > 0;
            if (subtabNumber === 3)
                return fieldsForSection("icons-notifications").length > 0;
            if (subtabNumber === 6)
                return fieldsForSection("icons-hologram").length > 0;
            // The icons' own 3D, on a panel drawn in 3D.
            if (subtabNumber === 7)
                return fieldsForSection("icons-3d").length > 0;
        }
        // The stands' hologram where stands are drawn.
        if (sectionNumber === 4 && subtabNumber === 1)
            return fieldsForSection("pedestals-hologram").length > 0;
        // The stands' own 3D, on every panel: its shape is always there.
        if (sectionNumber === 4 && subtabNumber === 2)
            return pedestal3DRows().length > 1;
        return true;
    }

    // The page shown is always one that is offered for the selected panel.
    function ensureOfferedSubtab() {
        if (subtabAvailable(mainTabIndex, subTabIndex))
            return;
        for (let index = 0; index < currentSubtabs.length; ++index) {
            if (subtabAvailable(mainTabIndex, index)) {
                setSubTab(index);
                return;
            }
        }
    }
    onMainTabIndexChanged: {
        // A new panel is picked in Panels and left there.
        if (mainTabIndex !== 1)
            newPanelEdge = "";
        Qt.callLater(root.ensureOfferedSubtab);
    }
    onSubTabIndexChanged: Qt.callLater(root.ensureOfferedSubtab)

    function setMainTab(index) {
        const next = StudioNavigation.clampSectionIndex(index);
        if (!sectionOffered(next))
            return;
        mainTabIndex = next;
        subTabIndex = StudioNavigation.clampSubtabIndex(next, subTabMemory[next] || 0);
    }

    function setSubTab(index) {
        const next = StudioNavigation.clampSubtabIndex(mainTabIndex, index);
        subTabIndex = next;
        const memory = subTabMemory.slice();
        memory[mainTabIndex] = next;
        subTabMemory = memory;
    }

    function panelValue(key, fallback) {
        return EditorModel.panelValue(currentSession(), key, fallback);
    }

    function globalValue(key, fallback) {
        return EditorModel.globalValue(currentSession(), key, fallback);
    }

    function isNativePanel() {
        if (profileMode)
            return String(panelValue("edge", profilePanelEdge || "bottom")) !== "free";
        return String(auditionActive ? auditionEdge : panelRegistry.panelValue(selectedPanelId, "edge")
            || panelValue("edge", "bottom")) !== "free";
    }
    // A panel Plasma holds along an edge: not a free panel, not one of Arch
    // Dock's bars.
    function plasmaHeldPanel() {
        return isNativePanel() && !editedPanelIsBar;
    }

    // A slider sends a value for every step of a drag. The draft takes each
    // value at once and the preview follows it; the backend's check of the
    // draft runs when the drag pauses. Each check takes about a tenth of a
    // second, and run on every step it stalled the window. Apply runs a pending check first.
    Timer {
        id: projectionTimer
        interval: 150
        onTriggered: root.refreshProjection()
    }

    function flushProjection() {
        if (projectionTimer.running)
            refreshProjection();
    }

    // The changes a refusal is about: the field it names, or a way to close
    // the look does not have (`reason`).
    function refusedChanges(refusal, reason) {
        if (refusal && refusal.errorCode === "unavailable-panel-field")
            return [String(refusal.errorField || "")];
        return reason === "presentation-mechanism-unavailable" ? ["presentationMode", "collapseMechanism"] : [];
    }

    function refreshProjection() {
        projectionTimer.stop();
        const draft = currentSession();
        if (!draft.loaded)
            return false;
        if (auditionBusy) {
            if (!auditionActive || Object.keys(draft.globalChanges || {}).length > 0) {
                studioError = auditionStatus.state === "BLOCKED"
                    ? qsTr("A preset tried on the desktop could not be taken back yet. Cancel tries again; settings can be changed after that.")
                    : qsTr("Global settings are unavailable during desktop audition.");
                return false;
            }
            const changes = EditorModel.copyValue(auditionCustomizations);
            const edits = EditorModel.copyValue(draft.panelChanges || {});
            for (const key of Object.keys(edits)) changes[key] = edits[key];
            const result = auditionService.updateDraft(changes);
            // As below: a change to a setting another choice has just taken
            // away goes, the rest are shown. Each try drops at least one.
            const refused = refusedChanges(result, result && result.errorCode)
                .filter(function(key) { return changes[key] !== undefined; });
            if (refused.length > 0) {
                const taken = EditorModel.copyValue(auditionCustomizations);
                let kept = draft;
                for (const key of refused) {
                    delete taken[key];
                    kept = EditorModel.dropPanelChange(kept, key);
                }
                auditionCustomizations = taken;
                stageSession(kept);
                return refreshProjection();
            }
            if (!auditionSucceeded(result)) return false;
            auditionCustomizations = changes;
            return loadAuditionEditor();
        }
        // Each change is shown on the desktop panel as it is made; Apply or
        // OK keeps it and Cancel drops it.
        const panelValues = EditorModel.transactionPanelCandidate(draft);
        const globalValues = EditorModel.globalCandidate(draft);
        const projected = profileMode
            ? panelController.resolveProfilePanelEditorDraft(profileId, draft.panelId, draft.revision,
                panelValues, "studio")
            : livePreviewAvailable
            ? JSON.parse(panelController.previewPanelSettingsEditorDraftText(draft.panelId, draft.revision,
                panelValues, globalValues, "studio"))
            : panelController.resolvePanelSettingsEditorDraft(draft.panelId, draft.revision,
                panelValues, globalValues, "studio");
        if (!projected || projected.success !== true) {
            // A change to a setting the panel does not offer any more (a flat
            // panel's colour once 3D is on, a way to close that only the
            // decoration just taken off had, or a setting an outside change
            // took away) cannot be applied: it is dropped, as one to a row
            // that disappears is, and the rest are shown. Each try drops a
            // change, so the tries end.
            const error = projected || ({});
            const refused = refusedChanges(error, error.errorMessage);
            let kept = draft;
            for (const key of refused)
                kept = EditorModel.dropPanelChange(kept, key);
            if (refused.some(function(key) { return draft.panelChanges[key] !== undefined && kept.panelChanges[key] === undefined; })) {
                stageSession(kept);
                return refreshProjection();
            }
            stageSession(EditorModel.retainFailure(draft, projected));
            studioError = qsTr("Draft validation failed: %1 (%2)").arg(String(projected && projected.status ? projected.status : "failed")).arg(String(projected && (projected.errorMessage || projected.errorCode) ? (projected.errorMessage || projected.errorCode) : qsTr("No details were returned.")));
            return false;
        }
        const shown = EditorModel.withProjection(draft, projected);
        studioError = "";
        livePreviewShown = projected.previewShown === true;
        desktopSession = livePreviewShown ? shown : null;
        stageSession(shown);
        // As the panel rests now, open where no way of resting is offered.
        previewPresentationState = String(EditorModel.panelValue(shown, "presentationMode", "open"));
        // Apply would refuse this change, so the desktop keeps the last one
        // it can show.
        studioWarning = String(projected.previewRefusal || "").length > 0
            ? qsTr("Not shown on the desktop, and Apply refuses it: %1.").arg(projected.previewRefusal) : "";
        return true;
    }
    readonly property bool livePreviewAvailable: !profileMode
        && typeof panelController.previewPanelSettingsEditorDraftText === "function"
    // A panel's settings, their choices and what they may be now, written out
    // as text: read much faster than nested maps, and two of them compared
    // without being read.
    function editorSnapshotText(panelId) {
        return profileMode ? JSON.stringify(panelController.profilePanelEditorSnapshot(profileId, panelId, "studio"))
            : panelController.panelSettingsEditorSnapshotText(panelId, "studio");
    }
    // Whether the desktop shows the draft now, and which it shows.
    property bool livePreviewShown: false
    property var desktopSession: null
    function clearLivePreview() {
        livePreviewShown = false;
        desktopSession = null;
        if (livePreviewAvailable)
            panelController.clearPanelSettingsPreview();
    }

    // A palette's colours: as chosen (its colours in order, separated by
    // commas), or as designed.
    function paletteColours(field) {
        const text = String(field.scope === "settings" ? globalValue(field.key, "") : panelValue(field.key, "") || "").trim();
        const colours = text.length > 0 ? text.split(",") : (field.designed || []);
        return colours.map(function(colour) { return String(colour).trim(); });
    }

    function fieldValue(field) {
        if (field.paletteIndex !== undefined)
            return paletteColours(field)[field.paletteIndex] || "";
        if (field.segmentIndex !== undefined) {
            const segment = (panelValue("segments", []) || [])[field.segmentIndex] || {};
            return field.entryId !== undefined ? (segment.entryIds || []).includes(field.entryId)
                : segment[field.segmentKey] === undefined ? field.fallback : segment[field.segmentKey];
        }
        if (field.rendererToggle === true)
            return String(panelValue("rendererTier", "")
                || (selectedCapabilityResolution.renderer || {}).requestedTier) === "true3d";
        if (field.platformToggle === true)
            return EditorModel.platformTier(panelValue("rendererTier", "")
                || (selectedCapabilityResolution.renderer || {}).requestedTier);
        return field.scope === "settings" ? globalValue(field.key, field.fallback) : panelValue(field.key, field.fallback);
    }

    function setFieldValue(field, value) {
        changeWhole(function() { root.changeField(field, value); });
    }
    function changeField(field, value) {
        // Holographic stands asked for while the stands have no shape: they
        // get the projector, the stand a hologram rises from.
        if (String(field.key) === "hologramPedestals" && value === true
                && String(panelValue("pedestalShape", "none")) === "none") {
            const shape = fieldDescriptor("pedestalShape", "panel");
            if (shape)
                changeField(shape, "projector");
        }
        if (field.paletteIndex !== undefined) {
            // One colour of a palette: the palette with it changed.
            const colours = paletteColours(field);
            colours[field.paletteIndex] = String(value);
            const whole = Object.assign({}, field);
            delete whole.paletteIndex;
            changeField(whole, colours.join(","));
            return;
        }
        if (field.segmentIndex !== undefined) {
            const segments = EditorModel.copyValue(panelValue("segments", []));
            const segment = segments[field.segmentIndex];
            if (!segment) return;
            if (field.entryId !== undefined) {
                for (const item of segments)
                    item.entryIds = (item.entryIds || []).filter(function(id) { return id !== field.entryId; });
                if (value) segment.entryIds.push(field.entryId);
            } else {
                // A segment has no theme to take a colour from: cleared, it
                // has the colour a new one starts with.
                segment[field.segmentKey] = field.kind === "color" && String(value).length === 0 ? field.fallback : value;
                if (field.segmentKey === "source") segment.entryIds = [];
                if (field.segmentKey === "background" && value !== "solid") segment.corners = "inherited";
            }
            stageSession(EditorModel.setPanelValue(currentSession(), "segments", segments));
            refreshProjection();
            return;
        }
        if (field.platformToggle === true) {
            if (!value) {
                stageSession(EditorModel.platformOff(currentSession()));
                refreshProjection();
                return;
            }
            stageSession(EditorModel.rememberFlatLook(currentSession()));
            value = "true3d";
        }
        if (field.rendererToggle === true) {
            value = value ? "true3d" : scene3DOffTier;
            if (!EditorModel.platformTier(value)) {
                stageSession(EditorModel.platformOff(currentSession()));
                refreshProjection();
                return;
            }
            if (value.length === 0)
                return;
            // A volumetric ring needs a closed path. Keep this change in the
            // draft so Cancel still restores the saved artwork and layout.
            if (value === "true3d" && ["arc", "semicircle"].includes(panelValue("layout", "")))
                stageSession(EditorModel.setPanelValue(currentSession(), "layout", "circular"));
            else if (value === "baked2.5d" && panelValue("layout", "") === "circular"
                && (selectedPreviewTheme.tracks || []).some(track => track.shape === "arc"))
                stageSession(EditorModel.setPanelValue(currentSession(), "layout", "arc"));
        }
        if (field.scope === "settings") {
            stageSession(EditorModel.setGlobalValue(currentSession(), field.key, value));
        } else {
            const previous = String(panelValue(field.key, ""));
            // The Look worn before the picture comes back with its removal.
            if (value === "picture" && pictureFor[field.key] !== undefined && previous !== "picture")
                lookBeforePicture[lookBeforeKey(field.key)] = previous;
            // Moved across (a top or bottom edge to a side edge, or back),
            // the panel keeps its thickness: the draft turns its sizes.
            stageSession(String(field.key) === "edge" ? EditorModel.setPanelEdge(currentSession(), value)
                : EditorModel.setPanelValue(currentSession(), field.key, value));
            const pair = lookPairs[field.key];
            if (pair !== undefined)
                stageSession(EditorModel.setPanelValue(currentSession(), pair.key, pair.value(value)));
            // The length choice and the Fit content switch say one thing.
            if (field.key === "lengthMode")
                stageSession(EditorModel.setPanelValue(currentSession(), "dynamic", value === "fit"));
            // Imported picture chosen with no picture imported yet: the
            // chooser opens at once; cancelled, the previous choice comes back.
            if (value === "picture" && pictureFor[field.key] !== undefined
                    && !String(panelValue(pictureFor[field.key], "")).length) {
                pictureFallback = { key: field.key, value: previous };
                importPicture({ key: pictureFor[field.key] });
            }
            if (field.key === "presentationMode") {
                if (value === "collapsed" && panelValue("collapseMechanism", "open") === "open") {
                    const preferred = previewMode === "vertical" ? "collapse-vertical" : "collapse-horizontal";
                    const mechanism = scenePresentationMechanisms.includes(preferred) ? preferred
                        : scenePresentationMechanisms.find(function(id) { return id !== "open"; });
                    if (mechanism) {
                        stageSession(EditorModel.setPanelValue(currentSession(), "collapseMechanism", mechanism));
                        if (["collapse-horizontal", "collapse-vertical"].includes(mechanism))
                            stageSession(EditorModel.setPanelValue(currentSession(), "collapseAxis",
                                mechanism === "collapse-vertical" ? "vertical" : "horizontal"));
                    }
                }
                // (Hiding on its own, it now hides from windows instead: the
                // draft's answer says so, SettingsEditorModel.settledBy.)
                previewPresentationState = value;
            } else if (field.key === "collapseMechanism") {
                if (value === "open") {
                    stageSession(EditorModel.setPanelValue(currentSession(), "presentationMode", "open"));
                    previewPresentationState = "open";
                } else if (["collapse-horizontal", "collapse-vertical"].includes(value)) {
                    stageSession(EditorModel.setPanelValue(currentSession(), "collapseAxis",
                        value === "collapse-vertical" ? "vertical" : "horizontal"));
                }
            }
        }
        if (field.kind === "slider")
            projectionTimer.restart();
        else
            refreshProjection();
    }

    function fieldOptionIndex(field) {
        return optionIndex(field.options || [], fieldValue(field));
    }

    function formatFieldValue(field, value) {
        if (field.specialValueText && Number(value) === Number(field.from))
            return field.specialValueText;
        const decimals = field.decimals === undefined ? 0 : field.decimals;
        const numeric = Number(value) * (field.displayScale === undefined ? 1 : field.displayScale);
        const text = decimals > 0 ? numeric.toFixed(decimals) : Math.round(numeric);
        return (field.prefix || "") + text + (field.suffix || "");
    }

    function parseFieldValue(field, text, fallback) {
        let value = String(text).trim();
        if (field.specialValueText && value === field.specialValueText)
            return Number(field.from);
        if (field.prefix && value.startsWith(field.prefix))
            value = value.slice(field.prefix.length);
        // The unit is understood with its space or without: "60 px", "60px".
        const unit = String(field.suffix || "").trim();
        if (unit.length > 0 && value.endsWith(unit))
            value = value.slice(0, -unit.length);
        const numeric = Number(value.trim());
        return isFinite(numeric) && value.trim().length > 0 ? numeric : fallback;
    }

    function displayFieldValue(field) {
        return field.value !== undefined ? String(field.value) : String(fieldValue(field));
    }

    function colorDisplayValue(field) {
        const value = String(fieldValue(field) || "").trim();
        return value.length > 0 ? value : field.emptyText || qsTr("Default");
    }

    // A colour as chosen; one not chosen shows what it is as designed.
    function colorPreviewValue(field) {
        const value = String(fieldValue(field) || "").trim() || String(field.designed || "");
        return /^#(?:[0-9a-f]{3,4}|[0-9a-f]{6}|[0-9a-f]{8})$/i.test(value) ? value : "transparent";
    }

    function openColorEditor(field) {
        colorField = field;
        // Opens on the colour the row shows: the one chosen, or as designed.
        const shown = String(fieldValue(field) || "").trim() || colorPreviewValue(field);
        colorDialog.selectedColor = shown !== "transparent" ? shown : "#334455";
        colorDialog.open();
    }

    // Whether the selected panel offers a field now (Apply refuses others).
    function fieldOffered(key) {
        const descriptor = fieldDescriptor(key, "panel");
        return descriptor !== null && descriptor.inactive !== true;
    }

    function fieldDescriptor(key, scope) {
        const session = currentSession();
        const fields = scope === "settings" ? session.globalFields : session.panelFields;
        for (let index = 0; index < fields.length; ++index) {
            if (String(fields[index].key) === key)
                return fields[index];
        }
        return null;
    }

    function optionLabel(key, value, scope) {
        const descriptor = fieldDescriptor(key, scope || "panel");
        const options = descriptor ? descriptor.options || [] : [];
        const index = optionIndex(options, value);
        return options.length > 0 && options[index].value === value ? options[index].label : titleCase(value);
    }

    function readOnlyRow(label, value, description) {
        return {
            kind: "readonly",
            label: label,
            value: value,
            description: description || ""
        };
    }

    function section(label, description, first) {
        return {
            kind: "section",
            label: label,
            description: description || "",
            first: first === true
        };
    }

    function notice(text, warning) {
        return {
            kind: "notice",
            text: text,
            warning: warning === true
        };
    }

    // One orange line saying what Plasma cuts of a Plasma-held edge panel
    // that hides, and the panel menu's own offer under it: as an Arch Dock
    // bar it hides the same way and shows them whole. On Panels > Behavior,
    // Pedestals (while the icons have stands) and Icons > Hologram (while
    // they float in their light).
    function plasmaCutRows(page) {
        if (plasmaCut.length === 0
                || (page === "stands" && String(panelValue("pedestalShape", "none")) === "none")
                || (page === "holograms" && plasmaCut !== "holograms"))
            return [];
        const barHides = panelController.barsCanHide !== false;
        const cut = plasmaCut === "holograms"
            ? qsTr("This panel hides at times, so Plasma cuts off whatever reaches past its edge: holographic icons, which float out of the panel, show only in part or not at all.")
            : qsTr("This panel hides at times, so Plasma cuts off whatever reaches past its edge: icons over their stands show only the part inside the panel.");
        const rows = [notice(barHides ? cut + " " + qsTr("As an Arch Dock bar it hides the same way and shows them whole.") : cut, true)];
        if (canBecomeBar)
            rows.push({kind: "action", action: "move-into-bar", label: qsTr("Arch Dock bar"),
                description: qsTr("The Plasma panel is replaced by a bar of Arch Dock's own; its Plasma widgets move with it, with their settings, except the system tray, which starts afresh."),
                buttonText: qsTr("Make it an Arch Dock bar"), icon: "transform-move"});
        return rows;
    }
    // Puts the rows right after the row of `key`, or at the end.
    function insertAfterKey(rows, key, extra) {
        if (extra.length === 0)
            return rows;
        const at = rows.findIndex(function(row) { return row.key === key; });
        rows.splice.apply(rows, [at >= 0 ? at + 1 : rows.length, 0].concat(extra));
        return rows;
    }

    // One Look for each surface. The first key is shown
    // as Look; setting it sets its pair, which is not shown.
    readonly property var lookPairs: ({
        scene3DMaterial: { key: "scene3DTexture", value: function(look) { return look; } },
        pedestalMaterial: { key: "pedestalTexture", value: function(look) { return "material"; } },
        folderPedestalMaterial: { key: "folderPedestalTexture", value: function(look) { return "material"; } },
        iconTileTexture: { key: "iconTileMaterial", value: function(look) { return look === "none" ? "minimal" : look; } }
    })
    readonly property var lookPairedKeys: ["scene3DTexture", "pedestalTexture", "folderPedestalTexture", "iconTileMaterial"]
    // A look list's entries: Default is the surface a panel's own design
    // gives it, Imported picture the picture the user imported.
    function lookLabel(value) {
        const names = { theme: qsTr("Default"), picture: qsTr("Imported picture"), panel: qsTr("Same as the panel"),
                        none: qsTr("None"), "floating-glass": qsTr("Floating glass") };
        return names[value] !== undefined ? names[value] : titleCase(value);
    }

    function choicesToOptions(choices) {
        const result = [];
        const source = choices || [];
        for (let index = 0; index < source.length; ++index) {
            result.push({
                label: titleCase(source[index]),
                value: source[index]
            });
        }
        return result;
    }

    function editorRow(descriptor) {
        const control = String(descriptor.control || "");
        const row = {
            kind: control === "screen" ? "combo" : control,
            key: descriptor.key,
            label: descriptor.label,
            scope: descriptor.scope === "global" ? "settings" : "panel",
            fallback: descriptor.defaultValue,
            options: descriptor.options && descriptor.options.length > 0 ? descriptor.options : choicesToOptions(descriptor.choices),
            description: descriptor.scope === "global" ? qsTr("Applies to all Arch Dock panels") : ""
        };
        // The row for importing a picture shows only while the imported
        // picture is the part's chosen panelpaper or look.
        if (control === "picture")
            row.available = pictureChosen(descriptor.key);
        if (lookPairs[descriptor.key] !== undefined) {
            // A panel's surface is its panelpaper; a stand's or tile's its look.
            row.label = ["appearance", "scene3DMaterial"].includes(descriptor.key) ? qsTr("Panelpaper") : qsTr("Look");
            row.options = (row.options || []).map(function(option) {
                return { label: lookLabel(option.value), value: option.value };
            });
        }
        if (descriptor.minimumValue !== undefined && descriptor.minimumValue !== null)
            row.from = Number(descriptor.minimumValue);
        if (descriptor.maximumValue !== undefined && descriptor.maximumValue !== null)
            row.to = Number(descriptor.maximumValue);
        if (descriptor.step !== undefined)
            row.step = Number(descriptor.step);
        if (descriptor.decimals !== undefined)
            row.decimals = Number(descriptor.decimals);
        // A wide range (a scale from 0.05 to 20) is slid in equal steps of
        // its ratio: each doubling takes the same distance.
        if (descriptor.logarithmic === true)
            row.logarithmic = true;
        if (descriptor.suffix !== undefined)
            row.suffix = descriptor.suffix;
        // Which of a bar's launcher and power button it is about (buttonRows).
        if (descriptor.barButtons !== undefined)
            row.barButtons = descriptor.barButtons;
        if (descriptor.specialValueText !== undefined)
            row.specialValueText = descriptor.specialValueText;
        return row;
    }

    // All animations are turned off (Panels > Animations), and the settings
    // that only say how something moves.
    readonly property bool movementsOff: Boolean(profileMode ? desktopDrawnGlobals.reducedMotion
                                                             : globalValue("reducedMotion", false))
    readonly property var movementKeys: ["animationDuration", "animationSpeed", "folderSpeed", "folderEasing",
        "hologramIconFlicker", "hologramIconFloat", "hologramIconSpeed", "hologramIconTurning",
        "hologramPanelFlicker", "hologramPanelSpeed", "hologramPedestalFlicker", "hologramPedestalSpeed", "lookMotionSpeed",
        "panelDecorationAnimation", "panelDecorationSpeed", "panelDecorationSlide", "panelRotationMode",
        "panelRotationSpeed", "panelRotationTrigger", "panelTravelSpeed", "pedestalAnimation", "pedestalAnimationSpeed",
        "folderPedestalAnimation", "folderPedestalAnimationSpeed", "scene3DFloat", "scene3DTransitions"]

    function fieldsForSection(sectionId) {
        const result = [];
        const sources = [editorSession.panelFields, editorSession.globalFields];
        for (let sourceIndex = 0; sourceIndex < sources.length; ++sourceIndex) {
            const source = sources[sourceIndex] || [];
            for (let index = 0; index < source.length; ++index) {
                if (String(source[index].section) !== sectionId)
                    continue;
                // A setting that draws nothing in the panel's present state
                // is kept by the backend but not shown.
                if (source[index].inactive === true)
                    continue;
                if (lookPairedKeys.includes(String(source[index].key)))
                    continue;
                // With all animations turned off how something would move
                // changes nothing. Stands set to glow stay lit, though.
                if (movementsOff && movementKeys.includes(String(source[index].key))
                        && !(["pedestalAnimation", "folderPedestalAnimation"].includes(String(source[index].key))
                             && String(panelValue(source[index].key, "none")) === "glow"))
                    continue;
                // The panel's own 3D settings show while it is drawn in 3D;
                // the icons' 3D is their own, on every panel.
                if (String(source[index].key).indexOf("scene3D") === 0 && !scene3DQualityVisible
                        && String(source[index].section) !== "icons-3d")
                    continue;
                if (String(source[index].key) === "bakedTilt"
                        && embeddedRendererPreview.panelSceneItem.effectiveRendererTier !== "baked2.5d")
                    continue;
                const row = editorRow(source[index]);
                // On a curved path the control has two ranges, and a slider
                // that seems to stop working above 8 needs saying so.
                if (String(source[index].key) === "spacing"
                        && ["circular", "ring", "ellipse", "radial", "polygon", "triangle",
                            "square", "pentagon", "hexagon", "octagon", "arc", "semicircle",
                            "fan"].includes(String(panelValue("layout", ""))))
                    row.description = qsTr("On a curved path, values below 8 draw the icons together and 0 makes them touch. From 8 up they are spread evenly, unless there are more icons than fit: then the value is the gap between the ones shown.");
                // An edge panel's or a bar's icons stop at what its thickness
                // holds; the way to larger ones is a thicker panel.
                // A free panel grows with the room its icons take.
                if (String(source[index].key) === "iconSize")
                    row.description = isNativePanel()
                        ? qsTr("The room each icon has: as large as the panel's thickness holds. A thicker panel (Panels > Size) holds larger icons.")
                        : qsTr("The room each icon has. The panel grows with it.");
                // One plain sentence for what each of these changes on the
                // dock.
                const sentences = {
                    layoutPadding: qsTr("The space between the icons and the edge of the theme's artwork."),
                    iconLogoSize: qsTr("Makes the icons themselves larger or smaller. The panel stays as it is."),
                    showBadges: qsTr("A round number in the top-right corner of an application's icon, such as unread messages, when the application reports one."),
                    showProgress: qsTr("A thin bar along the bottom of an application's icon while the application reports progress, such as a download."),
                    showTemporaryStatus: qsTr("For 5 seconds after you start an application, a small “!” on its icon, and a line in its tooltip, say whether it started.")
                };
                if (sentences[row.key] !== undefined)
                    row.description = sentences[row.key];
                if (source[index].capability === "presentation-mechanism") {
                    if (!scenePresentationMechanisms.some(function(id) { return id !== "open"; }))
                        continue;
                    if (row.key === "collapseMechanism")
                        row.options = row.options.filter(function(option) {
                            return root.scenePresentationMechanisms.includes(option.value);
                        });
                }
                result.push(row);
            }
        }
        return result;
    }

    // A section's glow settings under their own heading, or nothing where
    // its glow cannot show.
    function glowRows(sectionId, description) {
        const fields = fieldsForSection(sectionId);
        return fields.length === 0 ? [] : [section(qsTr("Glow"), description)].concat(fields);
    }

    function schemaSectionRows(sectionId, label, description) {
        const rows = [section(label, description, true)];
        const fields = fieldsForSection(sectionId);
        for (let index = 0; index < fields.length; ++index)
            rows.push(fields[index]);
        return rows;
    }

    // Whether the selected panel's icons stand bare on its decoration: tiles
    // are on, and none is picked for them (the panel decides).
    readonly property bool iconsBareOnDecoration: (fieldDescriptor("iconTileMode", "panel") || ({})).bareOnDecoration === true
    // Whether the selected panel draws icon tiles, or stands under its icons
    // (its own, its folder items' or the icon style's).
    readonly property bool tilesApplied: Boolean(panelValue("iconTilesEnabled", false)) && !iconsBareOnDecoration
    readonly property bool folderStandsApplied: fieldOffered("folderPedestalShape")
        && !["same", "none"].includes(String(panelValue("folderPedestalShape", "same")))
    readonly property bool standsApplied: String(panelValue("pedestalShape", "none")) !== "none"
        || folderStandsApplied
        || Boolean(panelValue("iconPedestalEnabled", false))

    // A setting offered on this panel as one Overview line: its label and its
    // value as the setting shows it; nothing for a setting that does not act.
    function summaryRow(key, scope) {
        const descriptor = fieldDescriptor(key, scope || "panel");
        if (!descriptor || descriptor.inactive === true)
            return null;
        const row = editorRow(descriptor);
        const value = row.scope === "settings" ? globalValue(key, row.fallback) : panelValue(key, row.fallback);
        let text = String(value);
        if (row.kind === "switch")
            text = Boolean(value) ? qsTr("On") : qsTr("Off");
        else if (row.kind === "combo") {
            // A choice without a label of its own reads as its words.
            text = optionLabel(key, value, scope || "panel");
            if (text === String(value))
                text = titleCase(String(value));
        }
        else if (row.kind === "color")
            text = String(value || "").trim().length > 0 ? String(value) : qsTr("Default");
        else if (row.kind === "spin" || row.kind === "slider")
            text = formatFieldValue(row, value);
        return readOnlyRow(row.label, text);
    }

    function summaryRows(keys, scope) {
        return keys.map(function(key) { return root.summaryRow(key, scope); })
            .filter(function(row) { return row !== null; });
    }

    function overviewPanelRows() {
        // Drawn in 3D the panel wears its 3D Panelpaper and colour, where
        // Appearance offers them; its flat ones, which are not offered then,
        // only as that Panelpaper's Default.
        const flat = editorSession.flatLookValues || ({});
        const material = scene3DQualityVisible && fieldOffered("scene3DMaterial")
            ? String(panelValue("scene3DMaterial", "theme")) : "theme";
        const color = String(scene3DQualityVisible && fieldOffered("scene3DColor")
            ? panelValue("scene3DColor", "") || (material === "theme" ? flat.color || "" : "")
            : panelValue("color", "")).trim();
        const free = !isNativePanel();
        const themeId = String(panelValue("completeThemeId", "") || panelValue("panelThemeId", ""));
        // A decoration is drawn in the panelpaper's place, in its own colours,
        // and a picture in its own.
        const decoration = fieldOffered("panelDecorationAnimation")
            ? DecorationCatalogue.decoration(String(panelValue("panelDecoration", ""))) : null;
        const look = decoration ? decoration.name : material !== "theme" ? lookLabel(material)
            : themeId.length > 0 && String((selectedPreviewTheme || {}).id || "") === themeId
            && String(selectedPreviewTheme.name || "").length > 0
            ? String(selectedPreviewTheme.name) : optionLabel("appearance", panelValue("appearance", flat.appearance || "glass"));
        return [section(qsTr("Panel"), qsTr("Settings currently applied to the selected panel."), true),
            readOnlyRow(qsTr("Name"), profileMode ? editedPanelName : panelRegistry.panelName(selectedPanelId)),
            readOnlyRow(qsTr("Type"), optionLabel("type", panelValue("type", "empty"))),
            readOnlyRow(qsTr("Position"), free
                ? qsTr("Free, at %1, %2").arg(Math.round(Number(panelValue("x", 0)))).arg(Math.round(Number(panelValue("y", 0))))
                : optionLabel("edge", panelValue("edge", "bottom"))),
            readOnlyRow(qsTr("Layout"), optionLabel("layout", panelValue("layout", "adaptive"))),
            readOnlyRow(decoration ? qsTr("Decoration") : qsTr("Panelpaper"), look)]
            .concat(fieldOffered("color") || fieldOffered("scene3DColor")
                ? [readOnlyRow(qsTr("Color"), color.length > 0 ? color : qsTr("Default"))] : [])
            .concat([readOnlyRow(qsTr("Opacity"), Math.round(Number(panelValue("opacity", 0.9)) * 100) + "%")])
            .concat(Number(panelValue("panelGlow", 0)) > 0 && panelGlowApplies()
                ? summaryRows(["panelGlow", "panelGlowReach", "panelGlowColor"]) : [])
            .concat(Boolean(panelValue("hologramPanel", false))
                ? summaryRows(["hologramPanel", "hologramPanelColours"]) : []);
    }

    function overviewIconRows() {
        const shared = function(key, fallback) {
            return desktopDrawnGlobals[key] !== undefined ? desktopDrawnGlobals[key] : globalValue(key, fallback);
        };
        return [section(qsTr("Icons"), qsTr("Settings currently applied to icons in the selected panel."), true),
            readOnlyRow(qsTr("Style"), optionLabel("iconStyle", panelValue("iconStyle", "plain-original"))),
            readOnlyRow(qsTr("Size"), panelValue("iconSize", 52) + qsTr(" px")),
            readOnlyRow(qsTr("Icon size in its place"), panelValue("iconLogoSize", 95) + qsTr("%")),
            readOnlyRow(qsTr("Spacing"), Math.round(Number(panelValue("spacing", 8))) + qsTr(" px")),
            readOnlyRow(qsTr("Animation"), optionLabel("iconAnimation", panelValue("iconAnimation", "scale"))),
            readOnlyRow(qsTr("Magnification"), shared("magnificationEnabled", true) ? Number(shared("magnification", 1.65)).toFixed(2) + "×" : qsTr("Off"))]
            .concat(Number(panelValue("iconGlow", 0)) > 0
                ? summaryRows(["iconGlow", "iconGlowReach", "iconGlowColor"]) : [])
            .concat(Boolean(panelValue("hologramIcons", false))
                ? summaryRows(["hologramIcons", "hologramIconColours", "hologramBeam"]) : []);
    }

    function overviewTileRows() {
        const custom = String(panelValue("iconTileMode", "style")) === "custom";
        const rows = [section(qsTr("Icon Tiles"), qsTr("Tiles currently applied to icons in the selected panel."), true),
            readOnlyRow(qsTr("Tile appearance"), custom ? qsTr("Custom tile") : qsTr("From icon style"))];
        // Each is listed where the panel offers it.
        const keys = ["iconShape", "iconTileColor", "iconTileOpacity", "iconTileBorderColor",
            "iconTileBorderWidth", "iconTileTexture", "iconTileThickness", "iconTileIconOffsetX",
            "iconTileIconOffsetY", "iconTileIconScale", "iconTileElevation"]
            .concat(Number(panelValue("iconTileGlow", 0)) > 0
                ? ["iconTileGlow", "iconTileGlowReach", "iconTileGlowColor"] : []);
        return rows.concat(summaryRows(keys));
    }

    function overviewPedestalRows() {
        let rows = [section(qsTr("Pedestals"), qsTr("Stands currently applied to icons in the selected panel."), true)];
        if (String(panelValue("pedestalShape", "none")) !== "none")
            rows = rows.concat(summaryRows(["pedestalShape", "pedestalSize", "pedestalThickness", "pedestalLift",
                "pedestalFacing", "pedestalViewAngle", "pedestalMaterial", "pedestalTexture", "pedestalColor",
                "pedestalOpacity", "pedestalLookBackground", "pedestalLookColour",
                "pedestalGlow", "pedestalGlowReach", "pedestalGlowColor", "pedestalAnimation",
                "pedestalAnimationSpeed"]));
        if (folderStandsApplied) {
            rows.push(section(qsTr("Folder item stands"), ""));
            rows = rows.concat(summaryRows(["folderPedestalShape", "folderPedestalOwnStyle", "folderPedestalSize",
                "folderPedestalThickness", "folderPedestalLift", "folderPedestalMaterial", "folderPedestalTexture",
                "folderPedestalColor", "folderPedestalOpacity", "folderPedestalGlow", "folderPedestalGlowReach",
                "folderPedestalAnimation"]));
        }
        if (Boolean(panelValue("iconPedestalEnabled", false))) {
            rows.push(section(qsTr("Icon style pedestal"), ""));
            rows = rows.concat(summaryRows(["iconPedestalHeight", "iconPedestalColor"]));
        }
        rows = rows.concat(summaryRows(["hologramPedestals"]).filter(function() {
            return Boolean(root.panelValue("hologramPedestals", false));
        }));
        return rows;
    }

    function panelGeneralRows() {
        const rows = schemaSectionRows("panels-general", qsTr("General"), qsTr("Identity and placement of the selected panel."));
        // General has no buttons: a panel is added
        // with the button beside the panel list and removed with its own
        // right-click menu, an edge panel is hidden with Behavior > Visible,
        // and applications are added by dropping them on the panel from the
        // application menu, as on Plasma's own panels.
        // Whether a free panel is on the desktop. Arch Dock puts one that is
        // not back by itself.
        if (!isNativePanel() && !auditionActive && !profileMode) {
            const hostState = String(panelRegistry.panelValue(selectedPanelId, "freeHostState") || "");
            rows.push(readOnlyRow(qsTr("Desktop widget"),
                hostState === "detached" ? qsTr("Not on the desktop")
                    : hostState === "hosted-owned" ? qsTr("On the desktop")
                    : hostState === "hosted-stale" ? qsTr("Being created or checked")
                    : qsTr("Not on the desktop yet")));
        }
        // Only a placement Plasma refused is reported here; the notes and the
        // raw placement result went. A profile's copy has no placement of
        // Plasma's to report.
        if (isNativePanel() && !profileMode && PlacementStatus.isProblem(selectedPlacementResult))
            rows.push(notice(qsTr("Placement detail: %1").arg(PlacementStatus.problemText(selectedPlacementResult)), true));
        // Plasma's widgets added beside the dock (a clock, the application
        // launcher) stand on no panel, as the dock draws its own look: in a
        // bar of Arch Dock's own they stand inside its look.
        if (canBecomeBar)
            rows.push({kind: "action", action: "move-into-bar", label: qsTr("Arch Dock bar"),
                description: qsTr("Plasma widgets added beside the dock, such as a clock, stand on no panel here, since the dock draws its own look. In a bar of Arch Dock's own they stand inside its look. The Plasma panel is replaced by the bar; its Plasma widgets move with it, with their settings, except the system tray, which starts afresh."),
                buttonText: qsTr("Make it an Arch Dock bar"), icon: "transform-move"});
        return rows;
    }

    // A size control is offered only where it changes what is drawn. A free
    // panel is drawn from its layout, so it has no Size page: Radius and
    // Layout scale on its Layout page set its size.
    function panelLayoutRows() {
        const rows = schemaSectionRows("panels-layout", qsTr("Layout"),
            qsTr("Shape geometry and content placement."));
        const angleIndex = rows.findIndex(function(row) { return row.key === "layoutAngle"; });
        const direction = angleIndex >= 0 ? directionRow(rows[angleIndex]) : null;
        if (direction)
            rows.splice(angleIndex, 0, direction);
        return rows;
    }

    // A 3D platform's look - its material and texture (neon, lightning,
    // aurora...), colour, and the look's own background and colours - on
    // Appearance with the rest of the panel's look. The 3D page keeps where
    // and how the platform stands.
    function scene3DLookRows() {
        if (!scene3DQualityVisible)
            return [];
        const fields = fieldsForSection("panels-3d");
        const picked = ["scene3DMaterial", "scene3DColor", "panelLookBackground",
                        "panelLookColour"].map(function(key) {
            return fields.find(function(row) { return row.key === key; });
        }).filter(function(row) { return row !== undefined; });
        if (picked.length === 0)
            return [];
        return [section(qsTr("Panelpaper"), qsTr("The surface the panel wears: a built-in panelpaper, or a picture of your own in relief. Colour tints a panelpaper's texture; Default is the surface the panel's own design gives it."))]
            .concat(picked, [{kind: "actions", label: qsTr("Surface"), actions: [{label: qsTr("Reset material"),
                icon: "edit-reset", action: "reset-3d-material", available: true}]}]);
    }

    // The colour settings each decoration has, flat or in 3D, and whether it
    // is plasma (DecorationScene.colourControls), worked out once for each.
    property var decorationControlsCache: ({})
    function decorationControls(id) {
        const key = id + (scene3DQualityVisible ? "/3d" : "");
        if (decorationControlsCache[key] === undefined) {
            const decoration = DecorationCatalogue.decoration(id);
            decorationControlsCache[key] = decoration ? DecorationScene.colourControls(decoration, scene3DQualityVisible) : ({});
        }
        return decorationControlsCache[key];
    }

    // Whether its animation shows on the panel as it is drawn, with the
    // body's material the viewer chose (DecorationScene.animationShows),
    // worked out once for each.
    property var decorationMotionCache: ({})
    function decorationAnimationShows(decoration) {
        const material = String(panelValue("panelDecorationMaterial", ""));
        const key = JSON.stringify([decoration.id, material, scene3DQualityVisible]);
        if (decorationMotionCache[key] === undefined)
            decorationMotionCache[key] = DecorationScene.animationShows(decoration, { material: material },
                                                                        scene3DQualityVisible);
        return decorationMotionCache[key];
    }

    // Whether Panels > Glow draws anything on the panel as it is: on one
    // wearing a decoration (its colour settings are offered then) only where
    // that is a blade of plasma, which the glow makes brighter.
    function panelGlowApplies() {
        return !fieldOffered("panelDecorationLight")
            || decorationControls(String(panelValue("panelDecoration", ""))).plasma === true;
    }

    // The panel's two ends by where they are on the screen, the one its icons
    // start at first.
    function handleSideOptions() {
        const line = DecorationScene.lineEnds(String(panelValue("layout", "adaptive")),
            ["left", "right"].includes(String(panelValue("edge", "bottom"))), Number(panelValue("layoutAngle", 0)) || 0);
        const names = line.down ? [qsTr("Top"), qsTr("Bottom")] : [qsTr("Left"), qsTr("Right")];
        if (line.back)
            names.reverse();
        return [{ value: "start", label: names[0] }, { value: "end", label: names[1] }];
    }

    // How they look on their way: three ways of the look's own.
    // (Under a complete theme's skin no decoration is worn, one may still be
    // chosen for afterwards.)
    function slideRows(byKey) {
        const id = byKey.panelDecoration ? String(panelValue("panelDecoration", "")) : "";
        const skin = id.length === 0 ? DecorationCatalogue.skin(String(panelValue("panelThemeId", ""))) : null;
        return !byKey.panelDecorationSlide ? [] : [Object.assign({}, byKey.panelDecorationSlide, { label: qsTr("Slides like"),
            options: ButtonSlides.slidesOf(id, skin).map(function(way) { return { value: way.place, label: way.name }; }),
            description: qsTr("How it looks when you slide them along the panel. Choose one and the panel shows it once.") })];
    }

    // How a bar's application launcher and power button stand on its look
    // (`buttons`, DecorationScene.buttonsOn), and at which end.
    function buttonRows(byKey, buttons) {
        const rows = [], sides = handleSideOptions();
        const slide = qsTr("You can also take hold of them on the panel and slide them.");
        const menu = qsTr("Right-click one of them on the panel for its icon, its colours, their order and how they move.");
        const add = function(key, extra) {
            if (byKey[key])
                rows.push(Object.assign({}, byKey[key], extra));
        };
        if (buttons.conjures) {
            // Nobody has to guess where they went.
            if (byKey.panelDecorationButtons)
                rows.push(readOnlyRow(qsTr("Launcher and power button"), qsTr("In the wand's light"),
                    qsTr("They are not gone: click the light at the wand's tip and it makes them, then click the one you want. Click the light again and they go back.") + " " + menu));
            else if (byKey.panelDecorationHandleSide)
                rows.push(readOnlyRow(qsTr("Launcher or power button"), qsTr("The wand's light"),
                    qsTr("It is not gone: the light at the wand's tip is the button. Click the light to use it; where it makes more than one button, click the one you want.")));
            add("panelDecorationHandleSide", { label: qsTr("Light at"),
                options: [{ value: "start", label: sides[1].label }, { value: "end", label: sides[0].label }],
                description: qsTr("The end the wand's light is at. You can also take hold of it on the panel and slide it to the other end.") });
            return rows;
        }
        add("panelDecorationButtons", {
            options: [{ value: "designed", label: qsTr("As designed") }, { value: "together", label: qsTr("Side by side") },
                      { value: "both", label: qsTr("One at each end") }],
            description: qsTr("How the application launcher and the power button stand on the panel, as parts of its decoration.") + " " + menu });
        // One at each end: the setting is the launcher's end, and a power
        // button alone is at the other.
        const apart = buttons.at === "both" && !buttons.far;
        const only = apart && byKey.panelDecorationHandleSide ? String(byKey.panelDecorationHandleSide.barButtons || "") : "";
        add("panelDecorationHandleSide", { label: only === "power" ? qsTr("Power button at") : apart ? qsTr("Launcher at") : qsTr("Buttons at"),
            options: buttons.far || only === "power"
                ? [{ value: "start", label: sides[1].label }, { value: "end", label: sides[0].label }] : sides,
            description: (only === "power" ? qsTr("The end the power button is at.")
                          : only === "launcher" ? qsTr("The end the application launcher is at.")
                          : apart ? qsTr("The end the application launcher is at; the power button is at the other.")
                          : qsTr("The end the application launcher and the power button are at.")) + " " + slide });
        return rows;
    }

    // The panel's decoration: chosen from its tree, then only the settings
    // the chosen one has, since a setting that cannot apply is not shown:
    // its lights' and body's colours and finishes, its palette, its trims'
    // metal, its picture's colours and its body's material. How it moves is
    // on Animations (lookMotionRows).
    function decorationRows(fields) {
        const byKey = ({});
        for (const field of fields)
            byKey[field.key] = field;
        // A skin along a bar has them on its end pieces, and a bar without a
        // decoration on its round ends.
        const onEnds = function() {
            return buttonRows(byKey, { at: String(panelValue("panelDecorationButtons", "")) === "together" ? "start" : "both" });
        };
        if (!byKey.panelDecoration)
            return onEnds();
        const rows = [Object.assign({}, byKey.panelDecoration, {
            label: qsTr("Decoration"),
            description: qsTr("Remakes the panel's outline: a starship's hull, a nebula, a branch, a wand. None wears the panelpaper again.")
        })];
        const id = String(panelValue("panelDecoration", ""));
        const decoration = id.length > 0 ? DecorationCatalogue.decoration(id) : null;
        if (!decoration)
            return rows.concat(onEnds());
        const controls = decorationControls(id);
        const add = function(key, extra) {
            if (byKey[key])
                rows.push(Object.assign({}, byKey[key], extra || ({})));
        };
        add("panelDecorationShape", { description: qsTr("Flat lies on the panel and tilts with it. Round is as round as the real thing and has no tilt.") });
        // On a bar whose look is no blade they are where its launcher and its
        // power button stand.
        const holds = String(panelValue("panelDecorationButtons", "designed"));
        const buttons = DecorationScene.buttonsOn(decoration, holds === "designed" ? "" : holds);
        rows.push.apply(rows, buttons ? buttonRows(byKey, buttons) : []);
        if (!buttons) add("panelDecorationHandleSide", { options: handleSideOptions(),
            description: qsTr("The end the handle is at. The panel starts there, with its first icon next to the handle. You can also take hold of the handle on the panel and slide it to the other end.")
                + (editedPanelIsBar ? " " + qsTr("Right-click the application launcher or the power button on it for its icon, its colours, their order and how they move.") : "") });
        if (!buttons) add("panelDecorationHandlePlace", { label: qsTr("Handle place"),
            description: qsTr("How far along the panel its handle is, which makes one blade longer and the other shorter; 0.5 is the middle. You can also take hold of the handle on the panel and slide it.") });
        const finishes = { solid: qsTr("Solid"), chameleon: qsTr("Chameleon"), iridescent: qsTr("Iridescent"),
                           rainbow: qsTr("Rainbow"), "metallic-rainbow": qsTr("Metallic rainbow") };
        const finishOptions = function(field) {
            return ((field || {}).options || []).map(function(option) {
                return { label: finishes[option.value] || option.label, value: option.value };
            });
        };
        if (controls.light) {
            add("panelDecorationLight", { designed: controls.light.colour, emptyText: qsTr("As designed"),
                description: qsTr("The colour of its lights; white-hot ones stay white.") });
            add("panelDecorationLightFinish", { options: finishOptions(byKey.panelDecorationLightFinish) });
        }
        if (controls.main) {
            add("panelDecorationMain", { designed: controls.main.colour, emptyText: qsTr("As designed"),
                description: qsTr("The colour of its body; its material's grain and shine stay.") });
            // Its body's colour can be a whole material, shown as it looks.
            if (controls.material)
                add("panelDecorationMaterial", { label: qsTr("Or made of"),
                    description: qsTr("A material for its body, as it looks lit: stone, wood, gems, metal and more.") });
            add("panelDecorationFinish", { options: finishOptions(byKey.panelDecorationFinish) });
        } else if (controls.material) {
            add("panelDecorationMaterial", { label: qsTr("Made of"),
                description: qsTr("A material for its body, as it looks lit: stone, wood, gems, metal and more.") });
        }
        if (controls.palette)
            add("panelDecorationPalette", { designed: controls.palette.colours,
                description: qsTr("Its colours in order. Click one to change it.") });
        if (controls.metal)
            add("panelDecorationMetal", { description: qsTr("The metal of its trims."),
                options: ((byKey.panelDecorationMetal || {}).options || []).map(function(option) {
                    const material = DecorationCatalogue.material(option.value);
                    return { label: option.value === "designed" ? qsTr("As designed") : material ? material.name : option.label,
                             value: option.value };
                }) });
        if (controls.picture) {
            add("panelDecorationHue", { description: qsTr("Turns the picture's colours round the colour wheel.") });
            add("panelDecorationStrength", { description: qsTr("How strong the picture's colours are.") });
            add("panelDecorationBrightness");
        }
        return rows;
    }

    // How what the panel wears moves: a decoration's lights and motion where
    // those show, how the handle or the buttons on it slide, and how fast a
    // panelpaper's plasma, water or lava flows.
    function lookMotionRows() {
        const byKey = ({}), rows = [];
        for (const field of fieldsForSection("panels-appearance").concat(scene3DQualityVisible ? fieldsForSection("panels-3d") : []))
            byKey[field.key] = field;
        const add = function(key, extra) {
            if (byKey[key])
                rows.push(Object.assign({}, byKey[key], extra || ({})));
        };
        const decoration = byKey.panelDecoration ? DecorationCatalogue.decoration(String(panelValue("panelDecoration", ""))) : null;
        if (decoration && decorationAnimationShows(decoration)) {
            add("panelDecorationAnimation", { description: qsTr("Its lights and motion, as it was made to move.") });
            add("panelDecorationSpeed");
        }
        rows.push.apply(rows, slideRows(byKey));
        add("lookMotionSpeed");
        return rows;
    }

    // What a bar's clock, tray and other widgets stand on.
    function barWidgetRows() {
        const names = {
            barGlass: { off: qsTr("None"), one: qsTr("All in one"), together: qsTr("Together, the tray apart"), each: qsTr("One for each") },
            barGlassKind: { clear: qsTr("Clear"), frosted: qsTr("Frosted"), tinted: qsTr("Tinted"), dark: qsTr("Dark"), light: qsTr("Light"), panel: qsTr("Like the panel") },
            barGlassShape: { round: qsTr("Round ends"), rounded: qsTr("Rounded corners"), square: qsTr("Square"), cut: qsTr("Cut corners"), panel: qsTr("Like the panel") },
            barGlassText: { auto: qsTr("Automatic"), light: qsTr("Light"), dark: qsTr("Dark") },
            barSymbolFinish: { own: qsTr("As the style is made"), panel: qsTr("Like the panel"), porcelain: qsTr("Porcelain"), colours: qsTr("Many colours"),
                               glass: qsTr("Clear glass"), chrome: qsTr("Chrome"), gold: qsTr("Gold"), candy: qsTr("Candy"), ember: qsTr("Glowing embers"),
                               custom: qsTr("Your own colour") }
        };
        const says = {
            barGlass: qsTr("A bubble of glass under the clock, the tray and the other widgets, so that they can be read on any panel."),
            barGlassColour: qsTr("The colour of the tint; the panel's own when empty."),
            barGlassClearness: qsTr("How much of the panel shows through; 0.5 is as much as leaves the text easy to read."),
            barGrows: qsTr("Where the panel's look has too little room across for its widgets, or for icons that hang from it, the bar is made deeper than its thickness is set, until they fit inside."),
            barGlassText: qsTr("Automatic is light or dark, whichever is read better there."),
            barSymbolStyle: qsTr("The letters of the clock and the other widgets, and their symbols: Wi-Fi, Bluetooth, sound, battery and so on. An app's own coloured icon stays as it is."),
            barSymbolFinish: qsTr("On a light bubble they turn as dark as it takes to read them."),
            barSymbolStrength: qsTr("How far they stand out: 0 is all but flat, 0.5 as the style is made.")
        };
        const fields = fieldsForSection("panels-widgets").map(function(row) {
            if (names[row.key])
                row.options = row.options.map(function(option) { return { value: option.value, label: names[row.key][option.value] || option.label }; });
            if (says[row.key])
                row.description = says[row.key];
            if (row.key === "barSymbolColour")
                row.designed = "#4da3ff";
            if (row.kind === "symbols") {
                row.finish = String(panelValue("barSymbolFinish", "own"));
                row.ownColour = String(panelValue("barSymbolColour", "") || "#4da3ff");
                row.strength = Number(panelValue("barSymbolStrength", 0.5));
                // (As PanelScene's barGlassWorn has it.)
                const skinned = String(panelValue("rendererTier", "")) === "skinned2d";
                const own = skinned ? null : DecorationCatalogue.decoration(String(panelValue("panelDecoration", "") || ""));
                const colours = own && own.contour ? own.contour.colours || ({}) : ({});
                row.panel = { worn: skinned ? { family: "sci-fi" } : own ? { family: own.family, own: own } : null, material: own || skinned ? "" : String(panelValue("appearance", "glass")),
                              lamp: own ? WidgetGlassRules.lampOf(own, String(panelValue("panelDecorationLight", "") || "")) : null,
                              tone: SymbolStyles.parsed(colours.body || colours.edge) };
            }
            return row;
        });
        // A panel no widgets stand on has only its thickness here.
        const heading = fields.length === 1 && fields[0].key === "barGrows"
            ? section(qsTr("Thickness"), qsTr("How the bar makes room for what is on it."))
            : section(qsTr("Clock, tray and other widgets"),
                      qsTr("What the widgets on this bar stand on, and how their letters and symbols are drawn."));
        return fields.length === 0 ? [] : [heading].concat(fields);
    }

    function panelAppearanceRows() {
        const rows = schemaSectionRows("panels-appearance", qsTr("Appearance"), qsTr("Surface styling for the selected panel."));
        // How it moves is on Animations (lookMotionRows).
        const flow = rows.findIndex(function(row) { return row.key === "lookMotionSpeed"; });
        if (flow >= 0)
            rows.splice(flow, 1);
        // The decoration's settings go under its own heading.
        const decorationFields = rows.filter(function(row) { return String(row.key || "").indexOf("panelDecoration") === 0; });
        for (let index = rows.length - 1; index >= 0; --index)
            if (String(rows[index].key || "").indexOf("panelDecoration") === 0)
                rows.splice(index, 1);
        // The look first, then how much of it shows and its own glow, then
        // the light round it.
        const look = scene3DLookRows();
        if (look.length > 0) {
            const heading = rows.shift();
            const reset = look.pop();
            rows.unshift.apply(rows, [heading].concat(look));
            rows.push(reset);
        } else if (!DecorationCatalogue.decoration(String(panelValue("panelDecoration", "")))
                   || fieldOffered("appearance")) {
            // A flat panel's panelpaper rows come from the schema; they get
            // their heading here (none while a decoration is worn in their
            // place, which a free panel split into segments does not wear).
            rows.splice(1, 0, section(qsTr("Panelpaper"),
                qsTr("The surface the panel wears: a built-in panelpaper, or a picture of your own in relief.")));
        }
        // What remakes the panel's outlines, contours and parts: a built-in
        // decoration, or an imported decoration package.
        const decorations = decorationRows(decorationFields).concat(panelThemeRows());
        if (decorations.length > 0)
            rows.push.apply(rows, [section(qsTr("Panel decorations"),
                qsTr("Outlines, contours and parts the panel's design gives it: a built-in decoration, or an imported decoration package."))]
                .concat(decorations));
        if (panelGlowApplies())
            rows.push.apply(rows, glowRows("panels-glow", fieldOffered("panelDecorationLight")
                ? qsTr("How bright the plasma shines, from clear threads to one bright light, and how far that light reaches out of the panel.")
                : qsTr("Light round the panel's shape: how strong, how far it reaches out of the panel, and its colour (the look's own when empty).")));
        if (subtabAvailable(1, 10))
            rows.push({ kind: "actions", label: qsTr("3D"),
                description: editedPanelIsBar ? qsTr("How far the panel stands out is on the 3D page.")
                    : qsTr("Drawing this panel in 3D, and every 3D setting, is on the 3D page."),
                actions: [{ label: qsTr("Open the 3D page"), icon: "view-preview", action: "open-3d-page",
                            available: true }] });
        return rows;
    }

    // A bar is drawn from straight in front, where a tilted scene would look
    // the same: its 3D page has how deep, thick and wide its decoration is, or
    // how deep and thick its panelpaper, of those what is seen on it
    // (DecorationScene.depthControls, LayoutEngine.depthOfLook).
    function barDepthRows() {
        const decoration = DecorationCatalogue.decoration(String(panelValue("panelDecoration", "")));
        const seen = decoration ? DecorationScene.depthControls(decoration, String(panelValue("panelDecorationMaterial", "")))
            : LayoutEngine.depthOfLook(panelValue("appearance", "glass"));
        const says = {
            barPaperRelief: qsTr("How far its pattern stands out: 0 is flat."),
            barPaperThickness: qsTr("How round its body is towards its edges: 0 is a flat strip, 1 round all the way across."),
            barRelief: qsTr("How deep its material's pattern and what is carved into it are: 0 is smooth, 1 as designed."),
            barBodyThickness: qsTr("How far its body stands out: a thin flat plate below 1, thick with broad edges above it."),
            barBodyWidth: qsTr("How many times as wide its body is. The bar grows for it as far as it can; the icons and widgets keep their size.")
        };
        const rows = fieldsForSection("panels-3d").filter(function(row) {
            return says[row.key] !== undefined && (row.key.indexOf("Relief") < 0 || seen.relief) && (row.key.indexOf("Thickness") < 0 || seen.thickness);
        }).map(function(row) { return Object.assign({}, row, { description: says[row.key] }); });
        return rows.length === 0 ? [] : [section(qsTr("3D"), decoration ? qsTr("How far the panel's decoration stands out.")
            : qsTr("How far the panel's look stands out."), true)].concat(rows);
    }

    // The one home of 3D editing. A compatible free panel draws its own look
    // as a 3D platform; nothing here asks for a different theme.
    function panel3DRows() {
        if (editedPanelIsBar)
            return barDepthRows();
        const rows = [section(qsTr("3D"), qsTr("Choose the platform's presentation and edit its surface."), true)];
        const platform = EditorModel.platformTier(panelValue("rendererTier", "")
            || (selectedCapabilityResolution.renderer || {}).requestedTier);
        if (platform || scene3DControlsAvailable)
            rows.push({kind: "switch", key: "rendererTier", scope: "panel", platformToggle: true,
                label: qsTr("Platform presentation"),
                description: qsTr("Off restores the exact flat look you used before this platform, including its colour, opacity and layout.")});
        if (!scene3DControlsAvailable || !platform)
            return rows;
        if (scene3DOffTier === "baked2.5d")
            rows.push({ kind: "switch", key: "rendererTier", scope: "panel", rendererToggle: true,
                label: qsTr("Use true 3D"),
                description: qsTr("Off uses this platform's perspective artwork. Platform presentation off restores the previous flat look.") });
        if (!scene3DQualityVisible)
            return rows;
        const fields = fieldsForSection("panels-3d");
        const pick = function(keys) {
            return keys.map(function(key) {
                return fields.find(function(row) { return row.key === key; });
            }).filter(function(row) { return row !== undefined; });
        };
        // An edge panel's 3D settings: how far it tilts from the screen's edge
        // toward the middle, and the quality it is drawn at, as a free panel's.
        if (isNativePanel()) {
            rows.push.apply(rows, pick(["scene3DCameraPitch", "scene3DQuality"]));
            return rows;
        }
        // Moving and scaling are done by hand, on the desktop; the exact turn stays here.
        rows.push(section(qsTr("Orientation"),
            qsTr("Pitch, yaw and roll turn the platform. Edit on desktop moves, turns and scales it by hand.")));
        rows.push.apply(rows, pick(["scene3DCameraPitch", "scene3DCameraYaw", "scene3DRoll"]));
        const sceneEditing = auditionActive && auditionKind === "scene3d";
        const transformActions = [{
            label: qsTr("Reset 3D transform"), icon: "edit-reset", action: "reset-3d-transform",
            available: true }];
        if (!profileMode)
            transformActions.push({
                label: qsTr("Edit on desktop"), icon: "transform-move", action: "edit-3d-on-desktop",
                available: !sceneEditing && !auditionBusy && !hasPendingChanges });
        rows.push({ kind: "actions", label: qsTr("Transform"), actions: transformActions });
        // The platform's shape. A look without a 3D platform of its own stands
        // on one generated along the panel's layout, chosen on the Layout page
        // (one place per setting); its width and bend are set
        // here. A theme's own 3D platform keeps the shape it brings.
        const generatedScene = Boolean(((selectedPreviewTheme || {}).scene3D || {}).generated);
        rows.push(section(qsTr("Shape"), generatedScene
            ? qsTr("The platform follows the Dock layout on the Layout page, so every icon stands on it. Arcs, semicircles and fans stay flat.")
            : qsTr("This theme keeps its own outline. Bend folds its rear half.")));
        if (generatedScene) {
            rows.push.apply(rows, pick(["scene3DBand", "scene3DBend"]));
        }
        rows.push.apply(rows, pick(["scene3DFold"]));
        rows.push(section(qsTr("View and surface"), qsTr("Icon spacing is set on Icons > Appearance.")));
        rows.push.apply(rows, pick(["scene3DFieldOfView", "scene3DThickness", "scene3DQuality"]));
        rows.push(section(qsTr("Lighting"), ""));
        rows.push.apply(rows, pick(["scene3DKeyLight", "scene3DFillLight"]));
        const motion = pick(["scene3DTransitions", "scene3DFloat"]);
        if (motion.length > 0)
            rows.push.apply(rows, [section(qsTr("Motion"), "")].concat(motion));
        return rows;
    }

    // The neutral transform: no roll, centred, full size, and the look's own
    // viewing angle.
    function reset3DTransform() {
        resetSettings(["scene3DCameraPitch", "scene3DCameraYaw", "scene3DRoll",
                       "scene3DPositionX", "scene3DPositionY", "scene3DPositionZ", "scene3DScale",
                       "scene3DScaleX", "scene3DScaleY"]);
    }
    // Those of these settings that the panel is offered, as they were made.
    function resetSettings(keys) {
        changeWhole(function() {
            for (const key of keys) {
                const descriptor = root.fieldDescriptor(key, "panel");
                if (descriptor)
                    root.stageSession(EditorModel.setPanelValue(root.currentSession(), key, descriptor.defaultValue));
            }
            root.refreshProjection();
        });
    }

    // Panel themes and skins are their own resource type, separate from
    // Panel Presets: a theme restyles this panel, it is not a whole panel.
    // A free panel lists the looks made for free docks and an edge panel the
    // looks of its own orientation.
    // A look that names no orientation, a built-in flat look, fits any panel.
    // A free panel laid out as a bar takes the bar looks too.
    function themeFitsSelectedPanel(theme) {
        const edge = String(panelValue("edge", "bottom"));
        const layout = String(panelValue("layout", ""));
        const wanted = !isNativePanel()
            ? ["free"].concat(layout === "horizontal" || layout === "vertical" ? [layout] : [])
            : [edge === "left" || edge === "right" ? "vertical" : "horizontal"];
        const orientations = (theme.capabilities || {}).orientations;
        return !Array.isArray(orientations) || orientations.length === 0
            || orientations.some(function(orientation) { return wanted.includes(orientation); });
    }
    function panelThemeRows() {
        // An icon preset or a 3D placement being tried takes no decoration.
        const available = auditionBusy && auditionKind !== "panel" ? [] : resolvedThemes().filter(themeFitsSelectedPanel);
        const platform = function(theme) {
            return EditorModel.platformTier((theme.panelStyle || {}).rendererTier
                || (theme.capabilities || {}).preferredRendererTier);
        };
        // Whether anything was imported for the panel: a package, or in
        // earlier versions a picture.
        const imported = ["themeSource", "themePackageManifest"].some(function(key) {
            return String(panelRegistry.panelValue(root.selectedPanelId, key) || "").length > 0;
        });
        return [
            {
                kind: "themeSamples",
                label: qsTr("Flat decorations"),
                description: qsTr("Flat skins and procedural materials."),
                cardsMade: themeCards.made,
                themes: available.filter(theme => !platform(theme))
            },
            {
                kind: "themeSamples",
                label: qsTr("Platform decorations"),
                description: qsTr("Perspective and true 3D platforms. Load turns Platform presentation on and remembers your flat panelpaper."),
                cardsMade: themeCards.made,
                themes: available.filter(platform)
            },
            {
                // An imported package belongs to a panel on the desktop.
                kind: profileMode ? "none" : "actions",
                label: qsTr("Decoration package"),
                description: artifactDescription(),
                actions: [
                    {
                        label: qsTr("Import…"),
                        icon: "document-import",
                        action: "import-theme"
                    },
                    {
                        label: qsTr("Clear"),
                        icon: "edit-clear",
                        available: imported,
                        action: "clear-theme"
                    }
                ]
            }
        ].filter(function(row) { return row.kind !== "none" && (row.kind !== "themeSamples" || row.themes.length > 0); });
    }

    // Size: Plasma's three length choices under Plasma's own names, the
    // length (the width along a top or bottom panel, the height along a side
    // one) under Custom, and the thickness. A panel that fills its edge or
    // fits what it holds would take no length.
    function panelSizeRows() {
        const rows = schemaSectionRows("panels-size", qsTr("Size"), qsTr("Panel dimensions."));
        const edge = String(panelValue("edge", "bottom"));
        const lengthKey = edge === "left" || edge === "right" ? "height" : "width";
        const custom = String(panelValue("lengthMode", "fixed")) === "fixed";
        const skinned = lengthKey === "width" && String(panelValue("rendererTier", "")) === "skinned2d";
        const grows = plasmaHeldPanel() && (skinned || String(panelValue("panelDecoration", "")).length > 0);
        return rows.filter(function(row) {
            if (row.key === "lengthMode")
                row.description = qsTr("Fill runs the whole edge, Fit content is as long as what the panel holds, Custom is at least as long as set here, and longer when its icons need more room.");
            else if (grows && row.key !== lengthKey && (row.key === "width" || row.key === "height"))
                row.description = skinned
                    ? qsTr("How thick the panel is. A theme drawn as a frame round the icons makes it thicker where they need more room inside it.")
                    : qsTr("How thick the panel is. A decoration that rises past its band, such as one with a launcher seat or spires, makes it thicker.");
            return custom || row.key !== lengthKey;
        });
    }

    function panelBehaviorRows() {
        // While this Qt lacks the window part Arch Dock's bars hide with, a
        // bar's hiding choice would do nothing: one orange line stands in its
        // place. A profile's copy is a bar by its own record; a new panel a
        // preset is tried on is always one of Arch Dock's bars.
        const barsStayShown = editedPanelIsBar && panelController.barsCanHide === false;
        const rows = schemaSectionRows("panels-behavior", qsTr("Behavior"), qsTr("Visibility and interaction rules."))
            .filter(function(row) { return row.key !== "showTooltips"; })
            .map(function(row) {
                return barsStayShown && row.key === "visibilityMode"
                    ? notice(qsTr("Arch Dock's bars cannot hide with this Qt version, so they stay shown. Ask for a rebuilt Arch Dock; once it is published, Panel Studio > Updates installs it."), true)
                    : row;
            });
        insertAfterKey(rows, "visibilityMode", plasmaCutRows("behavior"));
        // Only a visibility Plasma refused is reported, not the raw result; a
        // profile's copy has no state of Plasma's to report.
        if (isNativePanel() && !profileMode && VisibilityStatus.isProblem(selectedVisibilityResult))
            rows.push(notice(qsTr("Visibility detail: %1").arg(VisibilityStatus.problemText(selectedVisibilityResult)), true));
        return rows;
    }

    function unavailablePage(label, description) {
        return [section(label, description, true)];
    }

    // The panel's own motion. What it wears moves its own way; opening and
    // closing belong to edge panels whose host and look can draw a mechanism,
    // motion along the path to free panels; a group with nothing to offer is
    // not shown. Motion is listed
    // in the order it is decided: whether it runs, what it moves, how fast,
    // when, and how far the wheel moves it.
    function panelAnimationRows() {
        const presentationKeys = ["presentationMode", "presentationTrigger", "collapseMechanism",
            "collapseAxis", "revealHandle", "openDelay", "closeDelay"];
        const motionKeys = ["panelRotationMode", "panelMotionTarget", "panelTravelSpeed",
            "panelRotationSpeed", "panelRotationTrigger", "scrollSensitivity"];
        const fields = fieldsForSection("panels-animations");
        const opening = fields.filter(function(row) { return presentationKeys.includes(row.key); });
        const rotation = motionKeys.map(function(key) {
            return fields.find(function(row) { return row.key === key; });
        }).filter(function(row) { return row !== undefined; });
        const rows = [], look = lookMotionRows();
        const all = fields.find(function(row) { return row.key === "reducedMotion"; });
        if (all)
            rows.push(section(qsTr("All animations"), qsTr("One switch for everything Arch Dock moves."), true),
                Object.assign({}, all, { description: qsTr("Looks, icons, stands, holograms, buttons and folders stand still and change at once, on every panel. Plasma's own animation speed changes nothing on Arch Dock's panels.") }));
        if (look.length)
            rows.push.apply(rows, [section(qsTr("The look's movement"), qsTr("How what this panel wears moves."), rows.length === 0)].concat(look));
        if (opening.length) {
            rows.push(section(qsTr("Opening and closing"),
                qsTr("Choose the resting state, reveal trigger and motion. Preview is a draft until Apply."), rows.length === 0));
            rows.push.apply(rows, opening);
            // The panel on the desktop, opened or closed as saved: not a
            // profile's copy.
            if (!hasPendingChanges && !auditionBusy && !profileMode && Boolean(panelValue("visible", false))
                    && panelValue("presentationMode", "open") === "collapsed") {
                rows.push({kind: "actions", label: qsTr("Saved panel"), actions: [
                    {action: "open-panel", label: qsTr("Open panel")},
                    {action: "close-panel", label: qsTr("Close panel")}
                ]});
            }
        }
        if (rotation.length) {
            rows.push(section(qsTr("Free panel motion"),
                qsTr("Choose what the wheel, dragging and continuous motion move, how fast, and when it runs."),
                rows.length === 0));
            rows.push.apply(rows, rotation);
        }
        return rows;
    }

    // Direction for the open paths: Up, Down, Left
    // and Right are layout angles at which the middle of the path faces that
    // side. The fan, arc and semicircle face up at angle 0, the radial path
    // faces right. The fine Layout angle stays below it.
    function directionRow(angleRow) {
        const up = {fan: 0, arc: 0, semicircle: 0, radial: -90}[String(panelValue("layout", ""))];
        if (up === undefined || !angleRow)
            return null;
        const facing = function(turn) {
            const angle = ((up + turn) % 360 + 540) % 360 - 180;
            return angle === -180 ? 180 : angle;
        };
        const sides = [
            {value: facing(0), label: qsTr("Up")},
            {value: facing(90), label: qsTr("Right")},
            {value: facing(180), label: qsTr("Down")},
            {value: facing(-90), label: qsTr("Left")}
        ];
        // As far as the panel may turn, which a look can limit; one side
        // alone is no choice.
        const from = angleRow.from === undefined ? -180 : Number(angleRow.from);
        const to = angleRow.to === undefined ? 180 : Number(angleRow.to);
        const options = sides.filter(function(option) { return option.value >= from && option.value <= to; });
        if (options.length < 2)
            return null;
        const current = Number(panelValue("layoutAngle", 0));
        if (!options.some(function(option) { return option.value === current; }))
            options.push({value: current, label: qsTr("Custom (%1°)").arg(Math.round(current))});
        return {
            kind: "combo",
            key: "layoutAngle",
            label: qsTr("Direction"),
            scope: "panel",
            fallback: 0,
            options: options,
            description: qsTr("The side the middle of the path faces. Layout angle below fine-tunes it.")
        };
    }

    function iconAppearanceRows() {
        // One place per setting: the shape under the
        // icon is on Icon Tiles, the style's own pedestal on Pedestals.
        const rows = schemaSectionRows("icons-appearance", qsTr("Appearance"),
            qsTr("Style, size and logo options for the selected panel.")).filter(function(row) {
                return !["iconShape", "iconPedestalEnabled", "iconPedestalHeight", "iconPedestalColor"].includes(row.key);
            });
        rows.push.apply(rows, glowRows("icons-glow",
            qsTr("Light round each icon's picture: how strong, how far it reaches, and its colour.")));
        rows.push({kind: "actions", label: qsTr("Style options"), actions: [
            {label: qsTr("Reset style options"), icon: "edit-reset", action: "reset-icon-style-options"}]});
        return rows;
    }

    // The stands' 3D, on every panel (Pedestals > 3D): their shape, then,
    // once one is chosen, how thick each stand is, how high its icon
    // floats above it and how far from above it is seen, and on a panel
    // drawn in 3D how high its Auto column stands.
    readonly property var pedestal3DKeys: ["pedestalThickness", "pedestalLift", "pedestalViewAngle"]
    function pedestal3DRows() {
        const rows = [section(qsTr("3D stands"),
            qsTr("Each stand's depth: how thick it is, how high its icon floats above it and how far from above it is seen; on a panel drawn in 3D, how high its Auto column stands."), true)];
        const fields = fieldsForSection("pedestals");
        for (const key of ["pedestalShape"].concat(pedestal3DKeys)) {
            const row = fields.find(function(field) { return field.key === key; });
            if (row)
                rows.push(row);
        }
        for (const row of fieldsForSection("pedestals-3d"))
            rows.push(row);
        return rows;
    }

    function pedestalRows() {
        const rows = schemaSectionRows("pedestals", qsTr("Icon stands"),
            qsTr("A stand under each icon, on flat and 3D panels: a horizontal stand seen a little from above, the icon centred over it and floating its float height above it. Its shape, size, material, texture, colour, opacity, motion, and its glow (its depth is on the 3D tab): light round the stand, how strong and how far it reaches."));
        // Their depth is on the 3D tab.
        for (let index = rows.length - 1; index >= 0; --index) {
            if (pedestal3DKeys.includes(rows[index].key))
                rows.splice(index, 1);
        }
        insertAfterKey(rows, "pedestalShape", plasmaCutRows("stands"));
        rows.push.apply(rows, glowRows("pedestals-glow",
            qsTr("Light round each stand: how strong, how far it reaches, and its colour (the stand's when empty).")));
        // Only on content that holds folders.
        const fields = fieldsForSection("pedestals-folder");
        if (fields.length > 0)
            rows.push(section(qsTr("Folder item stands"),
                qsTr("The stands under the items of an opened folder: the icons' own (Same), none, or a shape of their own. With Own settings on, they take their own size, thickness, float height, material, texture, colour, opacity, glow and motion.")));
        for (let index = 0; index < fields.length; ++index)
            rows.push(fields[index]);
        // The pedestal an icon style draws under its icons, such as Dark Orb's.
        const styleRows = ["iconPedestalEnabled", "iconPedestalHeight", "iconPedestalColor"].map(function(key) {
            return root.fieldDescriptor(key, "panel");
        }).filter(function(descriptor) {
            return descriptor && descriptor.inactive !== true;
        }).map(editorRow);
        if (styleRows.length > 0) {
            rows.push(section(qsTr("Icon style pedestal"),
                qsTr("The pedestal the chosen icon style draws under each icon.")));
            for (const row of styleRows)
                rows.push(row);
        }
        return rows;
    }

    // A part's Hologram tab (Panels, Icons, Pedestals): whether it is drawn
    // as light, then its colour set and each part's own colour (the set's,
    // or its own colours, shown while none is chosen), its glow, flicker
    // and speed; the icons' tab also their float and turning, and the
    // projector light they float in with its colours, strength, height and
    // motion. A setting that cannot apply is not shown.
    readonly property var hologramSetLabels: ({
        original: qsTr("Original colours"), cyan: qsTr("Cyan"), ice: qsTr("Ice"), emerald: qsTr("Emerald"),
        amber: qsTr("Amber"), ruby: qsTr("Ruby"), violet: qsTr("Violet"), rose: qsTr("Rose")
    })
    function hologramRows(sectionId) {
        const part = sectionId === "icons-hologram" ? "Icon" : sectionId === "panels-hologram" ? "Panel" : "Pedestal";
        const prefix = "hologram" + part;
        const byKey = ({});
        for (const field of fieldsForSection(sectionId))
            byKey[field.key] = field;
        const rows = [];
        const add = function(key, extra) {
            if (byKey[key])
                rows.push(Object.assign({}, byKey[key], extra || ({})));
        };
        const titles = { Icon: qsTr("Holographic icons"), Panel: qsTr("Holographic panel"),
                         Pedestal: qsTr("Holographic pedestals") };
        const descriptions = {
            Icon: qsTr("Each icon drawn as light: see-through, its edges brighter, crossed by drifting lines, flickering now and then as a weak signal does. With the projector light it floats in a light rising from the middle of its stand, or from the panel where it has none."),
            Panel: qsTr("The panel drawn as light: see-through, its edges brighter, crossed by drifting lines, flickering now and then as a weak signal does."),
            Pedestal: qsTr("The stands under the icons drawn as light: see-through, their edges brighter, crossed by drifting lines, flickering now and then as a weak signal does.")
        };
        rows.push(section(titles[part], descriptions[part], true));
        add(part === "Icon" ? "hologramIcons" : part === "Panel" ? "hologramPanel" : "hologramPedestals");
        if (part === "Icon")
            rows.push.apply(rows, plasmaCutRows("holograms"));
        if (!byKey[prefix + "Colours"])
            return rows;
        const setName = String(panelValue(prefix + "Colours", "original"));
        const set = HologramLook.colourSets[setName] || null;
        rows.push(section(qsTr("Colours"),
            qsTr("Original colours keeps its own colours, made light; a colour set gives every part its colour. A part's own colour, when chosen, replaces the set's.")));
        add(prefix + "Colours", { options: HologramLook.setNames.map(function(name) {
            return { label: root.hologramSetLabels[name] || root.titleCase(name), value: name };
        }) });
        const partColour = function(key, role, description, ownText) {
            add(key, { designed: set ? set[role] : "", description: description,
                       emptyText: set ? qsTr("From the set") : ownText || qsTr("Its own colours") });
        };
        partColour(prefix + "OutlineColor", "outline", qsTr("Its edges, where it ends."));
        partColour(prefix + "InlineColor", "inline", qsTr("Its inner lines, where its colours change."));
        partColour(prefix + "VolumeColor", "volume", qsTr("Its body, between the lines."));
        partColour(prefix + "GlowColor", "glow", qsTr("The light round it."));
        rows.push(section(movementsOff ? qsTr("Glow") : qsTr("Glow and flicker")));
        add(prefix + "Glow", { description: qsTr("How strong the light round it is.") });
        add(prefix + "GlowReach", { description: qsTr("How far the light round it reaches.") });
        add(prefix + "Flicker", { description: qsTr("How often it blinks, as a weak signal does. None never blinks.") });
        if (part === "Icon") {
            if (!movementsOff)
                rows.push(section(qsTr("Motion")));
            add("hologramIconFloat", { description: qsTr("A gentle rise and fall.") });
            add("hologramIconTurning", { description: qsTr("How the icons turn as they float on a 3D panel."),
                options: [{ label: qsTr("Turning"), value: "turn" }, { label: qsTr("Swaying"), value: "sway" },
                          { label: qsTr("Still"), value: "still" }] });
            add("hologramIconSpeed", { description: qsTr("How fast the lines drift, the icons float and turn, and the light moves.") });
            rows.push(section(qsTr("Projector light"),
                qsTr("The light each icon floats in, rising from the middle of its stand's top, or from the panel where it has none. On a top panel it comes down from the stands; on a side panel it wraps the icon from the side.")));
            add("hologramBeam");
            partColour("hologramLightColor", "light", qsTr("The light's colour."), qsTr("The icon's own colour"));
            partColour("hologramOpeningColor", "opening", qsTr("The lens it leaves."), qsTr("The icon's own colour"));
            add("hologramBeamStrength");
            add("hologramBeamGlow", { description: qsTr("How much the light and its lens glow where they are brightest. None keeps the light, with nothing round it lit.") });
            add("hologramBeamGlowReach", { description: qsTr("How far the light's glow reaches.") });
            add("hologramBeamHeight", { description: qsTr("How high the icons float in it.") });
            add("hologramBeamMotion", { description: qsTr("How the light moves: its streaks rising, its rays drifting sideways, rings of light rising through it, or a bright band sweeping across it."),
                options: [{ label: qsTr("Rising and drifting"), value: "rise-drift" }, { label: qsTr("Rising"), value: "rise" },
                          { label: qsTr("Pulsing"), value: "pulse" }, { label: qsTr("Sweeping"), value: "sweep" },
                          { label: qsTr("Still"), value: "still" }] });
        } else {
            add(prefix + "Speed", { description: qsTr("How fast its lines drift.") });
        }
        return rows;
    }

    // The icons' own 3D on a 3D panel: each icon's picture as a solid, or a
    // flat picture as on a flat panel; with it on, how deep the solid is, how
    // far it turns to show its depth, how its parts are shaped and lit.
    function icon3DRows() {
        const rows = [section(qsTr("3D icons"),
            qsTr("Each icon's own picture as a solid, on every panel, flat or 3D. Off, the icons stay flat pictures facing you."), true)];
        const byKey = ({});
        for (const field of fieldsForSection("icons-3d"))
            byKey[field.key] = field;
        if (byKey["scene3DIconSolid"])
            rows.push(Object.assign({}, byKey["scene3DIconSolid"]));
        if (Boolean(panelValue("scene3DIconSolid", false)))
            for (const key of ["scene3DIconDepth", "scene3DIconTurn", "scene3DIconRelief", "scene3DIconLighting"])
                if (byKey[key])
                    rows.push(Object.assign({}, byKey[key]));
        return rows;
    }

    function iconTileRows() {
        const rows = schemaSectionRows("icon-tiles", qsTr("Icon Tiles"),
            qsTr("Tile backgrounds for this panel. Preview changes here, then Apply to save."));
        const custom = String(panelValue("iconTileMode", "style")) === "custom";
        // The fill colour, opacity and border are offered wherever they
        // colour the tile (the panel decides). The shape is offered whenever
        // a tile is drawn with it, after the tile appearance.
        const shapeDescriptor = fieldDescriptor("iconShape", "panel");
        const shape = shapeDescriptor && shapeDescriptor.inactive !== true ? [editorRow(shapeDescriptor)] : [];
        const filtered = rows.filter(function(row) { return row.key !== "iconShape"; });
        for (let index = 0; index < filtered.length; ++index) {
            if (filtered[index].key === "iconTileMode") {
                filtered[index].options = [{value: "style", label: qsTr("From icon style")},
                    {value: "custom", label: qsTr("Custom tile")}];
                // On a decoration the icons stand bare until one is picked.
                if (iconsBareOnDecoration)
                    filtered[index].description = fieldOffered("iconTileTexture")
                        ? qsTr("The icons stand bare on the panel's decoration. A custom tile, a texture or a thickness gives them tiles.")
                        : qsTr("The icons stand bare on the panel's decoration. A custom tile gives them tiles.");
                filtered.splice.apply(filtered, [index + 1, 0].concat(shape));
                break;
            }
        }
        // The icon style is chosen in one place, Icons > Appearance.
        if (!custom)
            filtered.push(readOnlyRow(qsTr("Icon style"),
                optionLabel("iconStyle", panelValue("iconStyle", "plain-original")),
                qsTr("Tiles from the icon style follow the style chosen on Icons > Appearance.")));
        filtered.push.apply(filtered, glowRows("icon-tiles-glow",
            qsTr("Light round each tile: how strong, how far it reaches, and its colour (the border's when empty).")));
        filtered.push({kind: "actions", label: qsTr("Tile options"), actions: [
            {label: qsTr("Reset tile options"), icon: "edit-reset", action: "reset-icon-tile-options"}]});
        return filtered;
    }

    function panelSegmentRows() {
        const descriptor = fieldDescriptor("segments", "panel");
        const rows = [section(qsTr("Segments"), qsTr("Independent content groups. Changes apply together when you press Apply."), true)];
        if (!descriptor)
            return rows;
        const capabilities = descriptor.segmentCapabilities || {};
        const segments = panelValue("segments", []);
        const entries = descriptor.availableEntries || [];
        for (let index = 0; index < segments.length; ++index) {
            const segment = segments[index];
            rows.push(section(qsTr("%1. %2").arg(index + 1).arg(segment.id), "", false));
            function row(key, label, kind, fallback, choices) {
                const result = { segmentIndex: index, segmentKey: key, key: "segments",
                    scope: "panel", label: label, kind: kind, fallback: fallback };
                if (choices) result.options = root.choicesToOptions(choices);
                return result;
            }
            const sources = (capabilities.sources || []).filter(function(source) {
                return source === "custom" || source === segment.source || !segments.some(function(other, at) {
                    return at !== index && other.source === source && !(other.entryIds || []).length;
                });
            });
            rows.push(row("source", qsTr("Content source"), "combo", "inherited", sources));
            rows.push(row("background", qsTr("Background"), "combo", "inherited", capabilities.backgrounds));
            if (segment.background === "solid") {
                rows.push(row("color", qsTr("Color"), "color", "#202b36"));
                rows.push(row("corners", qsTr("Corners"), "combo", "inherited", capabilities.corners));
            }
            for (const key of ["padding", "spacing"]) {
                const item = row(key, key === "padding" ? qsTr("Padding") : qsTr("Spacing"), "spin", -1);
                item.from = -1; item.to = 64;
                item.description = qsTr("Use -1 to inherit the panel setting.");
                rows.push(item);
            }
            // Under a bar's look a segment with no background of its own has
            // nothing to close to, and always stays open.
            if (!editedPanelIsBar || !["", "inherited"].includes(String(segment.background || "")))
                rows.push(row("presentation", qsTr("Resting state"), "combo", "open", ["open", "closed"]));
            // Along a Plasma-held edge panel the panel's band runs under the
            // segment, which moves only a Solid background of its own.
            if (!plasmaHeldPanel() || segment.background === "solid") {
                const motion = row("motionProfile", qsTr("Surface motion on hover"), "combo", "", capabilities.motionProfiles);
                motion.options = motion.options.map(function(option) {
                    return { value: option.value, label: option.value ? option.label : qsTr("None") };
                });
                rows.push(motion);
            }
            if (segment.source === "custom" || segment.source === "status") {
                const selectable = entries.filter(function(entry) {
                    return (entry.isStatus === true) === (segment.source === "status");
                });
                for (const entry of selectable) {
                    const choice = { kind: "switch", scope: "panel", key: "segments", segmentIndex: index,
                        entryId: String(entry.appId), label: String(entry.displayName || entry.appId),
                        description: qsTr("Assign exclusively to this segment."), fallback: false };
                    // A status source's switch shows its reading
                    // (statusReadingLabel), not kept in the rows, so a
                    // reading does not rebuild the page.
                    if (entry.isStatus === true)
                        choice.statusEntryId = String(entry.appId);
                    rows.push(choice);
                }
            }
            rows.push({ kind: "actions", label: qsTr("Order"), actions: [
                { action: "segment-up", segmentIndex: index, label: qsTr("Move up"), available: index > 0 },
                { action: "segment-down", segmentIndex: index, label: qsTr("Move down"), available: index + 1 < segments.length },
                { action: "segment-remove", segmentIndex: index, label: qsTr("Remove"), available: segments.length > 1 }
            ] });
        }
        rows.push({ kind: "action", action: "segment-add", label: qsTr("Add segment"),
            available: segments.length < Number(capabilities.maximumCount || 16) });
        return rows;
    }

    function rowsForCurrentPage() {
        if (mainTabIndex !== 1 || subTabIndex !== 2)
            themeCards.madeFor = "";
        // A preset page is a browser, and UI Themes a page of its own, not
        // settings forms.
        if (currentPresetPage || currentThemesPage || currentUpdatesPage)
            return [];
        // Under the list of the bar's widgets.
        if (currentWidgetsPage)
            return barWidgetRows();
        if (mainTabIndex === 0)
            return subTabIndex === 0 ? overviewPanelRows() : subTabIndex === 1 ? overviewIconRows()
                : subTabIndex === 2 ? overviewTileRows() : overviewPedestalRows();
        if (mainTabIndex === 1) {
            if (subTabIndex === 0)
                return panelGeneralRows();
            if (subTabIndex === 1)
                return panelSizeRows();
            if (subTabIndex === 2)
                return panelAppearanceRows();
            if (subTabIndex === 3)
                return panelBehaviorRows();
            if (subTabIndex === 4)
                return panelLayoutRows();
            if (subTabIndex === 5)
                return panelSegmentRows();
            if (subTabIndex === 9)
                return panelAnimationRows();
            if (subTabIndex === 10)
                return panel3DRows();
            if (subTabIndex === 11)
                return hologramRows("panels-hologram");
            return [];
        }
        if (mainTabIndex === 2) {
            if (subTabIndex === 0)
                return iconAppearanceRows();
            if (subTabIndex === 1) {
                const rows = schemaSectionRows("icons-behavior", qsTr("Behavior"), qsTr("Icon motion and magnification."));
                // How large, how far and how it falls off show nothing while
                // Magnification is off. The falloff shapes how the neighbours
                // join a hover; with a reach of one icon or less no neighbour
                // does, so it is not offered then either.
                const magnified = Boolean(profileMode ? (desktopDrawnGlobals.magnificationEnabled ?? true)
                                                      : globalValue("magnificationEnabled", true));
                const idle = !magnified ? ["magnification", "magnificationRadius", "magnificationFalloff"]
                    : Number(panelValue("magnificationRadius", 1)) <= 1 ? ["magnificationFalloff"] : [];
                for (let index = rows.length - 1; index >= 0; --index)
                    if (rows[index] && idle.includes(rows[index].key))
                        rows.splice(index, 1);
                // A label on hovering an icon (and the window previews of an
                // application with windows): an icon's behaviour, so here.
                const tooltips = fieldDescriptor("showTooltips", "settings");
                if (tooltips && tooltips.inactive !== true) {
                    const row = editorRow(tooltips);
                    row.label = qsTr("Show names on hover");
                    row.description = qsTr("Resting the pointer on an icon shows the application's name, and the previews of its windows when it has any. Applies to all Arch Dock panels.");
                    rows.push(row);
                }
                return rows;
            }
            if (subTabIndex === 2)
                return schemaSectionRows("icons-indicators", qsTr("Indicators"), qsTr("Running and attention markers."));
            if (subTabIndex === 3) {
                const rows = schemaSectionRows("icons-notifications", qsTr("Notifications"),
                    qsTr("What applications can show on their icons in this panel."));
                return rows;
            }
            if (subTabIndex === 6)
                return hologramRows("icons-hologram");
            if (subTabIndex === 7)
                return icon3DRows();
            return [];
        }
        if (mainTabIndex === 3)
            return iconTileRows();
        if (mainTabIndex === 4)
            return subTabIndex === 1 ? hologramRows("pedestals-hologram")
                : subTabIndex === 2 ? pedestal3DRows()
                : pedestalRows();
        return unavailablePage(currentSubtabs.length > 0 ? currentSubtabs[subTabIndex] : qsTr("Profiles"), qsTr("Reusable profiles are outside the current settings contract."));
    }

    // Pictures the user imports (Panels > Appearance, Icon Tiles,
    // Pedestals): the row the picture dialog is open for.
    property var pictureRow: null
    // The picture each Look or texture choice wears as "picture".
    readonly property var pictureFor: ({
        appearance: "panelPicture", scene3DMaterial: "panelPicture", scene3DTexture: "panelPicture",
        pedestalMaterial: "pedestalPicture", pedestalTexture: "pedestalPicture",
        folderPedestalMaterial: "folderPedestalPicture", folderPedestalTexture: "folderPedestalPicture"
    })
    // The Looks each picture is worn as (a flat panel's Look and a 3D
    // panel's Look, a stand's), with the plain one left when the picture is
    // removed.
    readonly property var pictureLooks: ({
        panelPicture: [{ key: "appearance", off: "glass" }, { key: "scene3DMaterial", off: "theme" }],
        pedestalPicture: [{ key: "pedestalMaterial", off: "panel" }],
        folderPedestalPicture: [{ key: "folderPedestalMaterial", off: "panel" }]
    })
    // The Look a part had before it wore a picture, by panel and setting:
    // removing the picture while this window is open puts it back (a Neon
    // panel is Neon again), otherwise the plain one above. A saved profile's
    // copy of a panel has the panel's own id, so the profile counts too.
    property var lookBeforePicture: ({})
    function lookBeforeKey(key) {
        return profileId + "/" + selectedPanelId + "/" + key;
    }
    // A Look and the setting paired with it, as choosing it in its list sets them.
    function setLook(key, value) {
        stageSession(EditorModel.setPanelValue(currentSession(), key, value));
        const pair = lookPairs[key];
        if (pair !== undefined)
            stageSession(EditorModel.setPanelValue(currentSession(), pair.key, pair.value(value)));
    }
    function putOnPicture(key) {
        const before = String(panelValue(key, ""));
        if (before !== "picture")
            lookBeforePicture[lookBeforeKey(key)] = before;
        setLook(key, "picture");
    }
    function takeOffPicture(key, plain) {
        if (String(panelValue(key, "")) !== "picture")
            return;
        const before = String(lookBeforePicture[lookBeforeKey(key)] || "");
        setLook(key, before.length ? before : plain);
    }
    // An open colour or picture chooser answers for the panel it was opened
    // on: it closes when the draft is dropped or another panel is edited.
    // What it was opened for goes first, since a chooser that closes may say
    // it was cancelled, and that puts the look before the picture back.
    function dropChoosers() {
        colorField = null;
        pictureRow = null;
        pictureFallback = null;
        colorDialog.close();
        pictureDialog.close();
    }
    function importPicture(row) {
        pictureRow = row;
        pictureDialog.open();
    }
    // Whether a part's chosen panelpaper or look is its imported picture.
    function pictureChosen(pictureKey) {
        return Object.keys(pictureFor).some(function(key) {
            return pictureFor[key] === pictureKey && String(panelValue(key, "")) === "picture";
        });
    }
    // The choice a part had before "Imported picture" was picked with no
    // picture to import yet: put back when the chooser is cancelled or the
    // picture is refused, unless something else was chosen meanwhile.
    property var pictureFallback: null
    function dropPictureFallback() {
        const fallback = pictureFallback;
        pictureFallback = null;
        if (!fallback || String(panelValue(pictureFor[fallback.key] || "", "")).length
                || String(panelValue(fallback.key, "")) !== "picture")
            return;
        changeWhole(function() {
            root.setLook(fallback.key, fallback.value);
            root.refreshProjection();
        });
    }
    // Arch Dock copies the chosen picture and the draft wears the copy; the
    // part it is for shows at once: a stand gets a shape, tiles turn on.
    function usePicture(url) {
        const row = pictureRow;
        pictureRow = null;
        if (!row)
            return;
        const imported = panelRegistry.importPicture(url);
        if (!imported || imported.success !== true) {
            // First, for a look put back clears the message.
            dropPictureFallback();
            studioError = String(imported && imported.message ? imported.message
                : qsTr("The picture could not be imported."));
            return;
        }
        studioError = "";
        pictureFallback = null;
        changeWhole(function() { root.wearPicture(row, String(imported.url)); });
    }
    function wearPicture(row, url) {
        stageSession(EditorModel.setPanelValue(currentSession(), row.key, url));
        // The part is shown first, so that its Look is offered: a stand
        // gets a shape, folder item stands their own settings. Then it wears
        // the picture.
        if (row.key === "pedestalPicture" && String(panelValue("pedestalShape", "none")) === "none")
            stageSession(EditorModel.setPanelValue(currentSession(), "pedestalShape", "disc"));
        if (row.key === "folderPedestalPicture")
            stageSession(EditorModel.setPanelValue(currentSession(), "folderPedestalOwnStyle", true));
        const trying = auditionBusy;
        refreshProjection();
        // A trial that ended here took the picture with it.
        if (trying && !auditionBusy)
            return;
        for (const look of pictureLooks[row.key] || [])
            if (fieldOffered(look.key))
                putOnPicture(look.key);
        refreshProjection();
    }
    function removePicture(row) {
        changeWhole(function() {
            root.stageSession(EditorModel.setPanelValue(root.currentSession(), row.key, ""));
            for (const look of root.pictureLooks[row.key] || [])
                if (root.fieldOffered(look.key))
                    root.takeOffPicture(look.key, look.off);
            root.refreshProjection();
        });
    }

    // What Decoration package > Import was given. A package's file is taken in
    // on Apply; a picture is worn at once as the panel's panelpaper, the one
    // way a panel draws a picture of the user's own, in place of the
    // decoration or theme it wears.
    function importDecoration(url) {
        if (/\.json$/i.test(String(url))) {
            stageArtifact("import", url);
            return;
        }
        artifactDraft = {};
        const before = currentSession();
        let shown = true;
        if (!fieldOffered("panelPicture"))
            changeWhole(function() {
                // A decoration goes by itself where nothing else is in the
                // picture's way: a panel in 3D stays one.
                root.stageSession(EditorModel.setPanelValue(root.currentSession(), "panelDecoration", ""));
                root.refreshProjection();
                if (root.fieldOffered("panelPicture"))
                    return;
                root.stageSession(EditorModel.withoutLook(root.currentSession()));
                shown = root.refreshProjection();
            });
        if (fieldOffered("panelPicture")) {
            pictureRow = { key: "panelPicture" };
            usePicture(url);
            if (studioError.length === 0)
                return;
        } else if (shown) {
            studioError = qsTr("This panel is drawn in segments, each with a background of its own, so a picture would not show on it.");
        }
        // The look it had stays.
        const reason = studioError;
        changeWhole(function() {
            root.stageSession(before);
            root.refreshProjection();
        });
        studioError = reason;
    }

    function stageArtifact(action, sourceUrl) {
        if (auditionBusy) {
            studioError = qsTr("Apply or cancel desktop audition before changing artwork.");
            return;
        }
        artifactDraft = {
            action: String(action || ""),
            sourceUrl: sourceUrl || ""
        };
        studioError = "";
    }

    function artifactDescription() {
        const action = String(artifactDraft.action || "");
        if (action === "import")
            return qsTr("Artwork import pending");
        if (action === "clear")
            return qsTr("Artwork removal pending");
        return String(panelRegistry.panelValue(selectedPanelId, "themeStatus") || qsTr("Preset surface active."));
    }

    function applyArtifact() {
        const action = String(artifactDraft.action || "");
        if (action.length === 0)
            return true;
        if (action === "clear") {
            return panelRegistry.clearTheme(selectedPanelId);
        }
        if (action === "import")
            return panelRegistry.importTheme(selectedPanelId, artifactDraft.sourceUrl);
        return false;
    }

    function discardStudioChanges() {
        studioForm.dropTypedText();
        profilePage.dropTypedText();
        projectionTimer.stop();
        clearLivePreview();
        newPanelEdge = "";
        editorSession = EditorModel.cancel(editorSession);
        resetRendererPreview(EditorModel.rendererCandidate(editorSession));
        artifactDraft = {};
        themeTargetPanelId = "";
        dropChoosers();
        studioError = "";
        studioWarning = "";
    }

    function applyStudioChanges() {
        return changeWhole(applyChanges);
    }
    function applyChanges() {
        // The draft the desktop shows is exactly the one Apply saves.
        if (livePreviewAvailable && EditorModel.dirty(currentSession()) && !auditionBusy) {
            if (projectionTimer.running || desktopSession !== currentSession())
                refreshProjection();
        } else {
            flushProjection();
        }
        if (auditionBusy) {
            studioError = qsTr("Use Apply as Active or Cancel for the desktop preview.");
            return false;
        }
        studioError = "";
        studioWarning = "";
        const draft = currentSession();
        if (!draft.loaded)
            return false;

        const settingsCommitted = EditorModel.dirty(draft);
        if (settingsCommitted) {
            const panelValues = EditorModel.transactionPanelCandidate(draft);
            const result = profileMode
                ? panelController.applyProfilePanelSettings(profileId, draft.panelId, draft.revision, panelValues)
                : panelController.applyPanelSettingsTransaction(draft.panelId, draft.revision, panelValues,
                                                                EditorModel.globalCandidate(draft));
            if (!EditorModel.transactionSucceeded(result)) {
                stageSession(EditorModel.retainFailure(draft, result));
                studioError = EditorModel.transactionConflict(result) ? qsTr("This panel changed outside Panel Studio. Cancel and reopen it before applying.") : qsTr("Settings transaction failed: %1 (%2)").arg(String(result && result.status ? result.status : "failed")).arg(String(result && (result.errorMessage || result.errorCode) ? (result.errorMessage || result.errorCode) : qsTr("No details were returned.")));
                return false;
            }
        }

        const artwork = String(artifactDraft.action || "").length > 0;
        if (!applyArtifact()) {
            // A package that was refused would hold up every later Apply; one
            // that only could not be saved stays for another try. The refusal
            // is written into the panel, which is read again before the
            // message is set: reading it later would take the message away.
            const refusedImport = artifactDraft.action === "import"
                && panelRegistry.migrationDiagnostic.length === 0;
            if (refusedImport)
                artifactDraft = {};
            const detail = String(panelRegistry.panelValue(selectedPanelId, "themeStatus") || qsTr("No details were returned."));
            if (settingsCommitted || refusedImport)
                loadEditor(draft.panelId);
            studioError = settingsCommitted
                ? qsTr("The settings transaction completed, but the separate artwork operation failed: %1").arg(detail)
                : qsTr("Artwork operation failed: %1").arg(detail);
            return false;
        }
        artifactDraft = {};
        if (!settingsCommitted && !artwork)
            return true;
        // The saved settings, read once.
        if (!loadEditor(draft.panelId)) {
            if (settingsCommitted) {
                stageSession(EditorModel.retainFailure(draft, { errorCode: "refresh-failed" }));
                studioError = qsTr("The transaction succeeded, but its saved revision could not be reloaded.");
            }
            return false;
        }
        return true;
    }

    function acceptStudioChanges() {
        if (!auditionBusy && (!hasPendingChanges || applyStudioChanges()))
            close();
    }

    // Whether the window may go. A trial is taken back first; one that could
    // not be taken back keeps waiting for its screen, and the window does not
    // wait with it.
    function leavesTrial() {
        const waiting = auditionStatus.state === "BLOCKED";
        return !auditionBusy || performAuditionAction("cancel", "") || waiting;
    }

    function cancelStudioChanges() {
        if (!leavesTrial()) return;
        discardStudioChanges();
        close();
    }

    function performStudioAction(action, data) {
        if (action === "move-into-bar") {
            if (!canBecomeBar)
                return;
            const moved = panelController.moveEdgePanelIntoBar(selectedPanelId);
            if (!moved || moved.success !== true)
                studioError = [qsTr("%1 could not be made an Arch Dock bar.").arg(panelRegistry.panelName(selectedPanelId)),
                               String(moved && moved.message || "")].filter(Boolean).join(" ");
            return;
        }
        if (action === "reset-icon-tile-options") {
            resetSettings(["iconTileTexture", "iconTileThickness", "iconTileIconOffsetX",
                           "iconTileIconOffsetY", "iconTileIconScale", "iconTileBevel",
                           "iconTileMaterial", "iconTileElevation"]);
            return;
        }
        if (action === "reset-icon-style-options") {
            resetSettings(["iconDiameter", "iconLogoSize", "iconOutlineWidth", "iconBodyColor",
                           "iconOutlineColor", "iconGlowColor", "iconPedestalEnabled",
                           "iconPedestalHeight", "iconPedestalColor"]);
            return;
        }
        if (action === "open-3d-page") {
            setSubTab(10);
            return;
        }
        if (action === "reset-3d-transform") {
            reset3DTransform();
            return;
        }
        if (action === "reset-3d-material") {
            // An edge panel's 3D plate is offered none of these.
            resetSettings(["scene3DColor", "scene3DMaterial", "scene3DTexture"]);
            return;
        }
        if (action === "edit-3d-on-desktop") {
            startSceneEdit();
            return;
        }
        if (action === "open-panel" || action === "close-panel") {
            if (hasPendingChanges || auditionBusy || !Boolean(panelValue("visible", false))
                || panelValue("presentationMode", "open") !== "collapsed"
                || !scenePresentationMechanisms.some(function(id) {return id !== "open";})) return;
            if (!panelController.requestPanelPresentation(selectedPanelId, action === "open-panel" ? "open" : "collapse"))
                studioError = qsTr("The panel could not accept the presentation request.");
            return;
        }
        if (auditionBusy && ["create-free", "import-theme", "clear-theme"].includes(action)) {
            studioError = qsTr("Apply or cancel desktop audition before changing panels or artwork.");
            return;
        }
        if (String(action).indexOf("segment-") === 0) {
            if (!fieldDescriptor("segments", "panel")) return;
            const segments = EditorModel.copyValue(panelValue("segments", []));
            const index = Number(data.segmentIndex);
            if (action === "segment-add" && segments.length < 16) {
                let number = 1;
                while (segments.some(function(segment) { return segment.id === "segment-" + number; })) ++number;
                segments.push({ id: "segment-" + number, source: "custom", order: segments.length,
                    entryIds: [], background: "solid", color: "#202b36", padding: -1,
                    spacing: -1, corners: "rounded", presentation: "open", motionProfile: "" });
            } else if (action === "segment-remove" && segments.length > 1 && index >= 0 && index < segments.length) {
                segments.splice(index, 1);
            } else if (["segment-up", "segment-down"].includes(action)) {
                const target = index + (action === "segment-up" ? -1 : 1);
                if (index < 0 || index >= segments.length || target < 0 || target >= segments.length) return;
                const moved = segments.splice(index, 1)[0];
                segments.splice(target, 0, moved);
            } else return;
            segments.forEach(function(segment, at) { segment.order = at; });
            changeWhole(function() {
                root.stageSession(EditorModel.setPanelValue(root.currentSession(), "segments", segments));
                root.refreshProjection();
            });
            return;
        }
        if (action === "bring-back-panel") {
            if (hasPendingChanges || auditionBusy)
                return;
            const result = panelController.bringBackRemovedPanel(String(data.key || ""));
            removedPanelList = Array.from(panelController.removedPanels() || []);
            if (result && result.success === true && String(result.panelId || "").length > 0) {
                openPanelEditor(String(result.panelId));
                if (String(result.message || "").length > 0)
                    studioWarning = String(result.message);
            } else {
                studioError = savedPanelsProblem || String(result && result.message ? result.message
                    : qsTr("The panel could not be brought back."));
            }
        } else if (action === "create-free") {
            if (hasPendingChanges)
                return;
            const result = panelController.createFreePanel();
            if (result && result.success === true && String(result.panelId || "").length > 0) {
                openPanelEditor(String(result.panelId));
            } else {
                studioError = savedPanelsProblem ? savedPanelsProblem
                    : result && result.message ? String(result.message)
                    : qsTr("Could not create the free panel (%1).").arg(String(result && result.errorCode ? result.errorCode : "unknown-error"));
            }
        } else if (action === "create-edge") {
            const edge = String(data.edge || "");
            if (hasPendingChanges || !["top", "bottom", "left", "right"].includes(edge))
                return;
            occupiedEdges = Array.from(panelController.occupiedScreenEdges() || []);
            if (!newPanelPlaceFree(edge)) {
                studioError = qsTr("Another panel (Plasma's or another dock's) already stands on the screen's %1 edge.").arg(edge);
                return;
            }
            // An edge panel is a bar of Arch Dock's own, which can stand
            // beside others on its edge, with nothing on it yet.
            const panelId = String(panelController.createBar(edge, "empty") || "");
            if (panelId.length > 0)
                openPanelEditor(panelId);
            else
                studioError = savedPanelsProblem || profileRefusal || qsTr("Could not add a panel on the screen's %1 edge.").arg(edge);
        } else if (action === "add-new-panel") {
            if (!newPanelPicked || hasPendingChanges || auditionBusy)
                return;
            performStudioAction(newPanelEdge === "free" ? "create-free" : "create-edge", { edge: newPanelEdge });
        } else if (action === "load-built-in-theme") {
            // Judged, as the theme cards are, with what is changed here and
            // not applied yet.
            const draft = EditorModel.transactionPanelCandidate(currentSession());
            const candidate = auditionActive
                ? (auditionStatus.editorProjection.themeCandidates || {})[String(data.themeId || "")]
                : profileMode ? panelController.profilePanelThemeCandidate(profileId, selectedPanelId, String(data.themeId || ""), draft)
                : panelController.panelThemeCandidate(selectedPanelId, String(data.themeId || ""), draft);
            if (!candidate || candidate.success !== true) {
                studioError = qsTr("This theme cannot be loaded here: %1.")
                    .arg(CapabilityModel.reasonLabel(candidate ? candidate.errorCode : ""));
                return;
            }
            // Chosen last, the theme is what the panel wears.
            if (artifactDraft.action === "import")
                artifactDraft = {};
            changeWhole(function() {
                root.stageSession(EditorModel.stageThemeLook(root.currentSession(), candidate));
                root.refreshProjection();
            });
        } else if (action === "import-theme") {
            themeTargetPanelId = selectedPanelId;
            themeDialog.open();
        } else if (action === "clear-theme") {
            stageArtifact("clear", "");
        }
    }

    function auditionSucceeded(result) {
        if (result && result.success === true) {
            studioError = "";
            return true;
        }
        // A refusal can end the trial (its preset could not be kept, or not
        // be shown). The reason is said after the panel is loaded again.
        endAudition();
        studioError = result && result.errorCode === "plasma-panel-on-edge"
            ? qsTr("Plasma's own panel stands on that edge. Pick another edge, or move or remove Plasma's panel first.")
            : result && result.errorCode === "panel-switched-off"
            ? qsTr("This panel is switched off. Switch it on first, then try the preset.")
            : result && result.errorCode === "profile-recovery-or-apply-active" && profileRefusal.length > 0
            ? profileRefusal
            : qsTr("Desktop preview action refused (%1).")
                .arg(String(result && result.errorCode || "unavailable"));
        return false;
    }

    function loadAuditionEditor() {
        if (!auditionActive) return false;
        const loaded = EditorModel.load(EditorModel.copyValue(auditionStatus.editorProjection || {}));
        if (!loaded.loaded) {
            studioError = qsTr("The desktop preview draft could not be loaded.");
            return false;
        }
        auditionDraftLoaded = true;
        stageSession(loaded);
        resetRendererPreview(EditorModel.rendererCandidate(loaded));
        return true;
    }

    // After a trial the pages show a panel's saved settings: this one, or the
    // active one where it is gone.
    function showSavedPanel(panelId) {
        const shown = profileMode || panelExists(panelId)
            ? String(panelId) : panelRegistry.activePanelId;
        if (shown !== selectedPanelId) {
            dropChoosers();
            barWidgetsNotice = "";
        }
        auditionCustomizations = {};
        auditionOriginalPanelId = "";
        internalPanelSelection = true;
        selectedPanelId = shown;
        internalPanelSelection = false;
        loadEditor(shown);
    }
    // A trial also ends by itself: its panel is removed, its screen is
    // unplugged, Plasma restarts, or its preset cannot be kept. A chooser
    // opened on its draft goes with it: cancelled later, a picture chooser
    // would put the draft's look on the saved panel.
    function endAudition() {
        if (auditionBusy || !auditionDraftLoaded)
            return;
        dropChoosers();
        showSavedPanel(selectedPanelId);
    }

    // A desktop 3D edit is an audition of this panel itself: the panel shows
    // the draft and its handles, and the audition bar applies or cancels it.
    function startSceneEdit() {
        if (!auditionService) return false;
        if (auditionBusy || hasPendingChanges) {
            studioError = qsTr("Apply or cancel the current changes before editing on the desktop.");
            return false;
        }
        const result = auditionService.beginPreview({ kind: "scene3d", panelId: selectedPanelId });
        if (!auditionSucceeded(result)) return false;
        auditionOriginalPanelId = selectedPanelId;
        auditionCustomizations = {};
        return loadAuditionEditor();
    }

    function startPresetAudition(presetId, applyImmediately) {
        if (!auditionService || !currentPresetPage) return false;
        if (auditionActive && auditionKind === currentPresetPage.kind && auditionPresetId === presetId)
            return applyImmediately ? performAuditionAction("apply", "") : true;
        if ((!auditionBusy && hasPendingChanges) || hasArtifactChanges) {
            studioError = qsTr("Apply or cancel the current draft before previewing a preset.");
            return false;
        }
        const originalPanelId = auditionOriginalPanelId || selectedPanelId;
        const result = auditionService.beginPreview({ kind: currentPresetPage.kind,
            presetId: presetId, panelId: originalPanelId,
            newPanel: currentPresetPage.kind === "panel" && auditionNewPanel,
            useRecommendedIcons: auditionNewPanel || auditionRecommendIcons });
        if (!auditionSucceeded(result)) return false;
        auditionOriginalPanelId = originalPanelId;
        auditionCustomizations = {};
        selectedPresetId = presetId;
        if (!loadAuditionEditor()) return false;
        return applyImmediately ? performAuditionAction("apply", "") : true;
    }

    function performAuditionAction(action, name) {
        if (!auditionService) return false;
        if (action === "save-custom" && EditorModel.nameTooLong(name)) {
            studioError = longNameText;
            return false;
        }
        const originalPanelId = auditionOriginalPanelId || selectedPanelId;
        let result = null;
        if (action === "apply") result = auditionService.applyAsActive();
        else if (action === "save-custom") result = auditionService.saveAsCustomPreset(name);
        else if (action === "set-default" || action === "remove-default")
            result = auditionService.setAsDefault(auditionKind, auditionPresetId, action === "remove-default");
        else if (action === "cancel") result = auditionService.cancel();
        else if (action === "revert") result = auditionService.revert();
        else if (action === "restore-built-in") result = auditionService.restoreBuiltInDefaults();
        else return false;
        if (!auditionSucceeded(result)) return false;
        if (action === "apply" || action === "cancel" || action === "revert") {
            showSavedPanel(action === "apply" ? String(result.panelId || originalPanelId) : originalPanelId);
        } else if (action === "restore-built-in") {
            auditionCustomizations = {};
            selectedPresetId = auditionPresetId;
            loadAuditionEditor();
        } else if (action === "save-custom") {
            presetNoticeText = auditionKind === "panel"
                ? qsTr("Saved: size, layout, base look, icons and motion. A decoration, an imported picture and the bar, glow and 3D settings are not part of a preset; Apply keeps them on this panel. The desktop preview is still active.")
                : qsTr("Saved a reusable custom preset. The desktop preview is still active.");
            presetNoticeIsError = false;
        }
        return true;
    }

    // Duplicate, rename and delete act on the user's preset store only. They
    // never touch an installed preset, a panel or the desktop.
    function performProfileAction(action, profileId, revision, value) {
        if (!profilesService || hasPendingChanges || auditionBusy) return;
        if (["create", "rename", "duplicate"].includes(action) && EditorModel.nameTooLong(value)) {
            profileNotice = longNameText;
            profileNoticeIsError = true;
            return;
        }
        let result;
        if (action === "create") result = profilesService.createProfile(value);
        else if (action === "save") result = profilesService.saveProfile(profileId, revision);
        else if (action === "rename") result = profilesService.renameProfile(profileId, revision, value);
        else if (action === "duplicate") result = profilesService.duplicateProfile(profileId, revision, value);
        else if (action === "delete") result = profilesService.deleteProfile(profileId, revision);
        else if (action === "import") result = profilesService.importProfile(value);
        else if (action === "export") result = profilesService.exportProfile(profileId, revision, value);
        else if (action === "apply") result = profilesService.applyProfile(profileId, revision);
        else if (action === "recover") result = profilesService.recoverInterruptedApply();
        else if (action === "shortcuts-enabled") result = profilesService.setShortcutsEnabled(value === "true");
        else if (action === "shortcut-set") result = profilesService.setProfileShortcut(profileId, value);
        else if (action === "shortcut-clear") result = profilesService.clearProfileShortcut(profileId);
        else return;
        profileNoticeIsError = !(result && result.success === true);
        // The profile just made, or just renamed, is the one the page then
        // shows and acts on: a new name may take another place in the list.
        if (!profileNoticeIsError && ["create", "duplicate", "import", "rename"].includes(action))
            profilePage.selectedId = String(result.profileId || "");
        if (profileNoticeIsError && result && result.errorCode === "profile-creates-too-many-free-panels")
            profileNotice = qsTr("Not applied: this profile would create %1 free panels on the desktop, and Apply Profile creates at most %2 at once. Put only the panels you want on the desktop, then use Save Current to Profile: the profile then holds those panels only.")
                .arg(Number(result.freePanelsToCreate)).arg(Number(result.freePanelLimit));
        else if (profileNoticeIsError && result && result.errorCode === "plasma-panel-on-edge") {
            // "plasma-panel-on-edge:<edge>:<the panel's name>"
            const place = Array.from(result.diagnostics || []).map(String)
                .find(function(entry) { return entry.startsWith(result.errorCode + ":"); }) || "";
            const parts = place.split(":");
            profileNotice = qsTr("Not applied: this profile puts %1 on the screen's %2 edge, where Plasma's own panel stands. Move or remove Plasma's panel, or give the panel another edge in the profile.")
                .arg(parts.slice(2).join(":")).arg(parts[1] || "");
        } else if (profileNoticeIsError && result && result.errorCode === "profile-assets-limit-exceeded")
            profileNotice = action === "import"
                ? qsTr("Not imported: this profile's pictures are too large together, or too many. Together they may be at most 256 MiB, in at most 256 files.")
                : qsTr("Not exported: this profile's pictures are too large together, or too many. Together they may be at most 256 MiB, in at most 256 files.");
        else if (profileNoticeIsError && result && String(result.errorCode).startsWith("profile-artwork-packed:"))
            // "profile-artwork-packed:<the panel's name>"
            profileNotice = qsTr("Not exported: the artwork of %1 is an .svgz, a packed drawing, which cannot be checked. Save the drawing as .svg, import that on the panel, save the panels to this profile again, then export it.")
                .arg(String(result.errorCode).split(":").slice(1).join(":"));
        else profileNotice = profileNoticeIsError
            ? qsTr("Profile action failed (%1).%2").arg(String(result && result.errorCode || "unknown-error"))
                .arg(result && result.rollbackStatus === "complete" ? qsTr(" The previous arrangement was restored.") : "")
            : action === "apply" ? qsTr("The profile arrangement was applied.")
                : action === "recover" ? qsTr("Profile recovery completed.") : qsTr("Profile action completed.");
        if (!profileNoticeIsError && (action === "apply" || action === "recover")) {
            internalPanelSelection = true;
            selectedPanelId = panelRegistry.activePanelId;
            internalPanelSelection = false;
            loadEditor(selectedPanelId);
        }
    }

    // A panel of a saved profile: renamed or removed in the profile, or
    // edited there with Panel Studio's pages. The desktop does not change.
    function performProfilePanelAction(action, profileId, revision, panelId, value) {
        if (!profilesService || hasPendingChanges || auditionBusy) return;
        if (action === "edit") {
            editProfilePanel(profileId, panelId);
            return;
        }
        let result;
        if (action === "rename") result = profilesService.renameProfilePanel(profileId, revision, panelId, value);
        else if (action === "remove") result = profilesService.removeProfilePanel(profileId, revision, panelId);
        else return;
        profileNoticeIsError = !(result && result.success === true);
        profileNotice = profileNoticeIsError
            ? qsTr("The profile was not changed (%1).").arg(String(result && result.errorCode || "unknown-error"))
            : action === "rename" ? qsTr("Renamed in the profile. The desktop does not change until you apply it.")
            : qsTr("Removed from the profile. The desktop does not change until you apply it.");
    }

    function performPresetAction(action, presetId, name) {
        const page = currentPresetPage;
        if (!page)
            return;
        if (["duplicate", "rename"].includes(action) && EditorModel.nameTooLong(name)) {
            presetNoticeText = longNameText;
            presetNoticeIsError = true;
            return;
        }
        let result = null;
        if (action === "duplicate")
            result = presetLibrary.duplicatePreset(page.kind, presetId, name);
        else if (action === "rename")
            result = presetLibrary.renamePreset(page.kind, presetId, name);
        else if (action === "remove")
            result = presetLibrary.removePreset(page.kind, presetId);
        else
            return;

        presetNoticeIsError = !(result && result.success === true);
        if (presetNoticeIsError) {
            presetNoticeText = qsTr("The preset store was not changed (%1).").arg(String(result && result.errorCode ? result.errorCode : "unknown-error"));
        } else if (action === "duplicate") {
            presetNoticeText = qsTr("Saved to %1 as “%2”.").arg(page.kind === "panel" ? qsTr("My presets") : qsTr("My Icon Presets")).arg(name);
        } else if (action === "rename") {
            presetNoticeText = qsTr("Renamed to “%1”.").arg(name);
        } else {
            presetNoticeText = qsTr("The preset was deleted.");
            if (selectedPresetId === presetId)
                selectedPresetId = "";
        }
    }

    // What a widget change or a profile action said is over with the panel,
    // profile or page it was said on.
    function clearProfileNotice() {
        profileNotice = "";
        profileNoticeIsError = false;
    }
    onCurrentWidgetsPageChanged: barWidgetsNotice = ""
    onCurrentProfilePageChanged: clearProfileNotice()

    // What was said while a preview ran ("the desktop preview is still
    // active") is over with it, however it ended. The next trial starts from
    // the panel shown then. The panel is loaded again a moment later: one
    // preset can take another's place, and a removed panel goes only after
    // its trial.
    onAuditionBusyChanged: if (!auditionBusy) {
        presetNoticeText = "";
        presetNoticeIsError = false;
        auditionCustomizations = {};
        auditionOriginalPanelId = "";
        Qt.callLater(root.endAudition);
    }

    onCurrentPresetPageChanged: {
        selectedPresetId = "";
        presetNoticeText = "";
        presetNoticeIsError = false;
    }

    onSelectedPanelIdChanged: {
        if (internalPanelSelection)
            return;
        if (!auditionBusy && !profileMode && editorSession.loaded && !panelExists(editorSession.panelId))
            dropRemovedPanelDraft();
        if (auditionBusy || (editorSession.loaded && editorSession.panelId !== selectedPanelId && hasPendingChanges)) {
            // Configure on another panel: this panel stays until its
            // changes are applied or dropped.
            const requested = selectedPanelId;
            const previousPanelId = auditionOriginalPanelId || editorSession.panelId;
            internalPanelSelection = true;
            selectedPanelId = previousPanelId;
            internalPanelSelection = false;
            if (auditionBusy)
                studioError = qsTr("Apply or cancel desktop audition before editing another panel.");
            else
                askBeforeLeaving(requested);
            return;
        }
        dropChoosers();
        barWidgetsNotice = "";
        newPanelEdge = "";
        artifactDraft = {};
        loadEditor(selectedPanelId);
    }

    onShowPanelsChanged: {
        if (showPanels)
            setMainTab(1);
    }

    Component.onCompleted: {
        loadEditor(selectedPanelId);
        // Opened while an update holds the settings: the Updates page.
        if (updateHold)
            openUpdatesPage();
    }

    Connections {
        target: root.auditionService
        function onChanged() {
            if (!root.auditionActive) return;
            // Desktop handles change the draft too; Studio edits build on it.
            const status = root.auditionService.status;
            if (String(status.kind || "") === "scene3d")
                root.auditionCustomizations = EditorModel.copyValue(status.customizations || {});
            root.loadAuditionEditor();
        }
    }

    // What the panels show changes all the time (a window's badge, a status
    // reading every 2 s). The settings are read again for it on entering the
    // pages that list it (Panels > Segments, Icons > Notifications), and on
    // Icons > Notifications when what applications report changes; a status
    // reading never reads them again.
    readonly property bool segmentsPageShown: mainTabIndex === 1 && subTabIndex === 5 && !newPanelPicked
    readonly property bool overlayPageShown: mainTabIndex === 2 && subTabIndex === 3
    onSegmentsPageShownChanged: if (segmentsPageShown) queueEditorReload()
    onOverlayPageShownChanged: if (overlayPageShown) queueEditorReload()
    Connections {
        target: panelController
        function onOverlayRevisionChanged() { if (root.overlayPageShown) root.queueEditorReload(); }
        // Applications started, closed or pinned: the preview and the
        // Segments page follow, at most about three times a second.
        function onDockEntriesRevisionChanged() {
            if ((embeddedRendererPreview.visible || root.segmentsPageShown) && !liveEntriesTimer.running)
                liveEntriesTimer.start()
        }
        // The handle or the buttons slid on the desktop: a change to that
        // place not applied here is older than the hand, and goes. Slid back
        // to the saved place it would come back otherwise, as nothing saved
        // has changed then. The reload this commit asks for does the rest.
        function onPanelDecorationHandleSet(panelId, key) {
            if (String(panelId) !== root.selectedPanelId || root.profileMode || root.auditionBusy
                    || (root.editorSession.panelChanges || {})[key] === undefined)
                return;
            root.stageSession(EditorModel.setPanelValue(root.currentSession(), key,
                root.editorSession.panelBaseline[key]));
            if (!root.hasPendingChanges)
                root.clearLivePreview();
        }
    }
    Timer {
        id: liveEntriesTimer
        interval: 300
        // Compared with what the entries shown were last taken from: with one
        // more application and then without it again, the panel reads as it
        // was loaded.
        onTriggered: {
            if (root.auditionBusy || !root.visible || !root.editorSession.loaded || root.hasPendingChanges)
                return
            const text = root.editorSnapshotText(root.selectedPanelId)
            if (text === root.shownEntriesText)
                return
            root.shownEntriesText = text
            const next = EditorModel.withLiveEntries(root.editorSession, JSON.parse(text))
            if (EditorModel.drawnEntriesKey(next) !== EditorModel.drawnEntriesKey(root.editorSession))
                root.editorSession = next
        }
    }

    // The preview stands above the page's top edge: nothing in it moves then.
    readonly property bool previewScrolledAway: Boolean(studioScroll.contentItem)
        && studioScroll.contentItem.contentY >= rendererPreviewCard.y + rendererPreviewCard.height
    // Status readings are sampled for the Studio only while one of its views
    // shows them: a status source's switch on Panels > Segments, or a status
    // pill in the preview while the preview is in view.
    readonly property bool statusChooserShown: segmentsPageShown && fieldDescriptor("segments", "panel") !== null
        && (panelValue("segments", []) || []).some(function(segment) {
            return segment && segment.source === "status"
        })
    readonly property bool statusPreviewShown: embeddedRendererPreview.visible && rendererPreviewCard.visible
        && !previewScrolledAway
        && (selectedRendererCandidate.segmentEntries || []).some(function(entry) {
            return entry && entry.isStatus === true
        })
    readonly property bool statusReadingsShown: visible && (statusChooserShown || statusPreviewShown)
    onStatusReadingsShownChanged: {
        if (typeof panelController.setStudioStatusShown === "function")
            panelController.setStudioStatusShown(statusReadingsShown)
    }
    // Kept as text, so that a sample with no reading changed changes nothing.
    readonly property string statusReadingsText: statusReadingsShown && typeof systemStatus !== "undefined"
        && systemStatus ? JSON.stringify(EditorModel.statusReadings(systemStatus.entries)) : ""
    readonly property var statusReadings: statusReadingsText.length > 0 ? JSON.parse(statusReadingsText) : ({})
    // A status source's switch names its reading while the Studio shows it.
    function statusReadingLabel(row) {
        const reading = row && row.statusEntryId !== undefined ? statusReadings[row.statusEntryId] : undefined
        return reading && reading.displayName.length > 0 ? reading.displayName : String(row && row.label || "")
    }

    Connections {
        target: panelRegistry
        function onRevisionChanged() { root.queueEditorReload(); }
    }

    // A profile's panel follows changes to the profile made elsewhere.
    Connections {
        target: root.profilesService
        ignoreUnknownSignals: true
        function onChanged() {
            if (root.profileMode)
                root.queueEditorReload();
        }
    }

    // Removing the last preset of your own also removes its tab.
    Connections {
        target: presetLibrary
        function onRevisionChanged() { Qt.callLater(root.ensureOfferedSubtab); }
    }

    width: 980
    height: 820
    minimumWidth: 820
    minimumHeight: 640
    x: 260
    y: 120
    visible: false
    color: "transparent"
    flags: Qt.Tool | Qt.FramelessWindowHint
    title: qsTr("Arch Dock Panel Studio")

    onVisibleChanged: {
        if (visible) {
            if (!auditionBusy && !hasPendingChanges)
                loadEditor(selectedPanelId);
            requestActivate();
        } else {
            themeCards.madeFor = "";
        }
    }
    onClosing: function(event) {
        if (!leavesTrial()) {
            event.accepted = false;
            return;
        }
        discardStudioChanges();
    }

    Shortcut {
        sequences: [StandardKey.Cancel]
        onActivated: root.cancelStudioChanges()
    }

    StudioFrame {
        anchors.fill: parent
        radius: root.studioTheme.radius
        chamfer: root.studioTheme.chamfer
        color: root.studioTheme.windowTop
        colorBottom: root.studioTheme.windowBottom
        borderColor: root.studioTheme.windowBorder
        glowColor: root.studioTheme.glow
        glowSize: root.studioTheme.edgeGlow
    }

    // The alien themes' honeycomb vents, behind everything else.
    StudioHoneycomb {
        objectName: "studio-honeycomb"
        anchors.fill: parent
        anchors.margins: Math.max(2, root.studioTheme.chamfer / 2)
        color: root.studioTheme.honeycomb
    }

    StudioFrame {
        id: titleStrip

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 1
        height: 38
        radius: Math.max(0, root.studioTheme.radius - 1)
        chamfer: Math.max(0, root.studioTheme.chamfer - 1)
        bottomCorners: false
        color: root.studioTheme.titleStrip

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: root.studioTheme.titleBorder
        }

        // The alien themes' light strip along the title's lower edge.
        StudioLightStrip {
            objectName: "studio-title-light"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.verticalCenter: parent.bottom
            width: parent.width * 0.62
            color: root.studioTheme.glow
        }

        Row {
            id: titleLead

            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            // Arch Dock's own logo; the generic icon only where it is not installed.
            Kirigami.Icon {
                width: 18
                height: 18
                source: "org.archdock.ArchDock"
                fallback: "preferences-desktop-theme-global"
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: StudioThemes.label(root.studioTheme, qsTr("Arch Dock"))
                color: root.studioTheme.titleName
                font.letterSpacing: root.studioTheme.letterSpacing
                font.pixelSize: 13
                font.weight: Font.DemiBold
            }

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 1
                height: 17
                color: root.studioTheme.titleDivider
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: StudioThemes.label(root.studioTheme, qsTr("Panel Studio"))
                color: root.studioTheme.titleMuted
                font.letterSpacing: root.studioTheme.letterSpacing
                font.pixelSize: 11
            }
        }

        Label {
            anchors.centerIn: parent
            // Centred, so it may only be as wide as the narrower side allows:
            // a long panel name is elided instead of running under the
            // product name or the close button.
            width: Math.min(implicitWidth, Math.max(0, parent.width - 2 * (12
                + Math.max(titleLead.x + titleLead.width,
                           parent.width - closeButton.x))))
            // The name as edited: the panel is shown with its draft.
            textFormat: Text.PlainText
            text: root.newPanelPicked ? root.newPanelName(root.newPanelEdge)
                : root.profileMode ? qsTr("%1 · profile “%2”").arg(root.editedPanelName)
                    .arg(root.editedProfile ? root.editedProfile.name : "")
                : root.editedPanelName || qsTr("Panel Editor")
            color: root.studioTheme.titleText
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
        }

        DragHandler {
            target: null
            onActiveChanged: {
                if (active)
                    root.startSystemMove();
            }
        }

        ToolButton {
            id: closeButton

            anchors.right: parent.right
            anchors.rightMargin: 4
            anchors.verticalCenter: parent.verticalCenter
            width: 30
            height: 30
            icon.name: "window-close"
            // As Cancel below: a click does not leave the box typed in.
            focusPolicy: Qt.TabFocus
            Accessible.name: qsTr("Close Panel Studio")
            ToolTip.text: Accessible.name
            ToolTip.visible: hovered
            ToolTip.delay: 600
            onClicked: root.cancelStudioChanges()

            background: Rectangle {
                radius: 4
                color: closeButton.hovered ? root.studioTheme.closeHover : "transparent"
            }
        }
    }

    RowLayout {
        anchors.top: titleStrip.bottom
        anchors.bottom: footer.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 10
        anchors.leftMargin: 10
        anchors.rightMargin: 14
        anchors.bottomMargin: 10
        spacing: 12

        StudioFrame {
            Layout.fillHeight: true
            Layout.preferredWidth: root.compactStudio ? 112 : 164
            radius: root.studioTheme.cardRadius
            chamfer: root.studioTheme.chamfer
            color: root.studioTheme.sidebar
            borderColor: root.studioTheme.sidebarBorder

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 4

                Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: 8
                    Layout.topMargin: 4
                    Layout.bottomMargin: 6
                    text: qsTr("STUDIO")
                    color: root.studioTheme.sidebarHeading
                    font.pixelSize: 10
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.2
                }

                Repeater {
                    model: root.mainTabLabels

                    delegate: ItemDelegate {
                        id: mainTabDelegate

                        required property string modelData
                        required property int index

                        Layout.fillWidth: true
                        Layout.preferredHeight: root.height < 600 ? 32 : 48
                        text: modelData
                        icon.name: root.mainTabIcons[index]
                        checkable: true
                        checked: root.mainTabIndex === index
                        visible: index !== 7 || root.sectionOffered(7)
                        enabled: !root.updateHold || index === 7
                        // A click switches a checkable button over by itself:
                        // it is put back on the section shown, which a click
                        // on that section, or one answered with Keep editing,
                        // does not change.
                        onClicked: {
                            root.chooseMainTab(index);
                            checked = Qt.binding(function() { return root.mainTabIndex === index; });
                        }

                        contentItem: RowLayout {
                            spacing: 10

                            Kirigami.Icon {
                                objectName: "studio-section-icon-" + mainTabDelegate.index
                                Layout.preferredWidth: 20
                                Layout.preferredHeight: 20
                                source: mainTabDelegate.icon.name
                                // UI Themes shows the plain theme icon where
                                // Arch Dock's logo is not installed.
                                fallback: mainTabDelegate.index === 6 ? "preferences-desktop-theme-global"
                                    : mainTabDelegate.index === 7 ? "update-none" : "unknown"
                                color: mainTabDelegate.checked ? root.studioTheme.sidebarIconActive : root.studioTheme.sidebarIcon
                            }

                            Label {
                                objectName: "studio-section-name-" + mainTabDelegate.index
                                Layout.fillWidth: true
                                text: StudioThemes.label(root.studioTheme, mainTabDelegate.text)
                                color: !mainTabDelegate.enabled ? root.studioTheme.textMuted
                                    : mainTabDelegate.checked ? root.studioTheme.sidebarTextActive : root.studioTheme.sidebarText
                                font.letterSpacing: root.studioTheme.letterSpacing / 2
                                font.weight: mainTabDelegate.checked ? Font.DemiBold : Font.Normal
                                elide: Text.ElideRight
                            }

                            // Updates: an update is ready, or a restart is needed.
                            Rectangle {
                                objectName: "studio-updates-dot"
                                visible: mainTabDelegate.index === 7 && root.updatesService !== null
                                    && root.updatesService.attention === true
                                Layout.preferredWidth: 8
                                Layout.preferredHeight: 8
                                radius: 4
                                color: root.studioTheme.accent
                                Accessible.role: Accessible.Indicator
                                Accessible.name: root.updatesService && root.updatesService.state === "found" ? qsTr("An update is ready") : qsTr("Arch Dock needs a restart")
                            }
                        }

                        background: StudioFrame {
                            radius: root.studioTheme.controlRadius
                            chamfer: root.studioTheme.chamfer / 2
                            color: mainTabDelegate.checked ? root.studioTheme.sidebarActive
                                : (mainTabDelegate.hovered ? root.studioTheme.sidebarHover : "transparent")
                            borderColor: mainTabDelegate.checked ? root.studioTheme.sidebarActiveBorder : "transparent"

                            // The alien themes light the chosen section's
                            // left edge.
                            StudioLightStrip {
                                lit: mainTabDelegate.checked
                                vertical: true
                                thickness: 3
                                anchors.left: parent.left
                                anchors.leftMargin: 2
                                anchors.verticalCenter: parent.verticalCenter
                                height: parent.height * 0.8
                                color: root.studioTheme.glow
                            }
                        }
                    }
                }

                Item {
                    Layout.fillHeight: true
                }

                Label {
                    Layout.fillWidth: true
                    Layout.margins: 7
                    text: root.livePreviewAvailable
                        ? qsTr("Changes show on the desktop at once; Apply or OK keeps them, Cancel drops them")
                        : qsTr("Changes are held until Apply or OK")
                    visible: !root.compactStudio
                    color: root.studioTheme.footerText
                    font.pixelSize: 9
                    wrapMode: Text.Wrap
                }
            }
        }

        ScrollView {
            id: studioScroll
            objectName: "studio-page-scroll"
            // Scrolls by the wheel as KDE's own scroll views do.
            readonly property Kirigami.WheelHandler wheelHandler: Kirigami.WheelHandler { target: studioScroll.contentItem }
            implicitWidth: 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth

        ColumnLayout {
            width: studioScroll.availableWidth
            height: Math.max(implicitHeight, studioScroll.availableHeight)
            spacing: 8

            // Editing a panel of a saved profile: where the changes go, and
            // the way back.
            RowLayout {
                objectName: "studio-profile-edit"
                visible: root.profileMode
                Layout.fillWidth: true
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: qsTr("Editing “%1” in the profile “%2”. Apply saves the profile; the panels on your desktop change only when you apply the profile.")
                        .arg(root.editedPanelName).arg(root.editedProfile ? root.editedProfile.name : "")
                    color: root.studioTheme.text
                    wrapMode: Text.Wrap
                }
                Button {
                    objectName: "studio-profile-edit-back"
                    text: qsTr("Back to Profiles")
                    icon.name: "go-previous"
                    onClicked: root.leaveProfileMode()
                }
            }

            RowLayout {
                visible: root.mainTabIndex === 1 || (root.compactStudio && root.previewSection)
                Layout.fillWidth: true
                spacing: 6

                // Where the panel is: picked when a new panel is added (its
                // bare preview is below, and the button adds it); for the
                // panel the window edits, only its own place is shown, since
                // another cannot be picked there.
                Repeater {
                    model: root.mainTabIndex !== 1 ? []
                        : root.newPanelPicked ? root.newPanelKinds : [root.selectedPanelKind]
                    delegate: Button {
                        required property string modelData

                        objectName: "studio-new-panel-" + modelData
                        text: root.newPanelKindName(modelData)
                        // In a narrow window the buttons shrink, their words
                        // cut short, rather than pushing the page wider than
                        // the window and the tab arrows out of reach.
                        Layout.fillWidth: true
                        Layout.maximumWidth: implicitWidth
                        Layout.minimumWidth: Math.min(implicitWidth, 48)
                        checkable: true
                        enabled: root.newPanelPicked && root.newPanelPlaceFree(modelData)
                        checked: root.newPanelPicked ? root.newPanelEdge === modelData
                            : root.selectedPanelKind === modelData
                        // Put back on the place chosen, as the sections are.
                        onClicked: {
                            root.newPanelEdge = modelData;
                            checked = Qt.binding(function() {
                                return root.newPanelPicked ? root.newPanelEdge === modelData
                                    : root.selectedPanelKind === modelData;
                            });
                        }
                        // Disabled items show no tooltip; this one is for the
                        // new panel page, where an edge may be taken.
                        HoverHandler { id: placeHover }
                        ToolTip.visible: placeHover.hovered && root.newPanelPicked && !root.newPanelPlaceFree(modelData)
                        ToolTip.text: qsTr("Another panel (Plasma's or another dock's) already stands on this edge")
                        ToolTip.delay: 400
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                Button {
                    id: addNewPanelButton
                    objectName: "studio-add-new-panel"
                    visible: root.newPanelPicked
                    icon.name: "list-add"
                    text: qsTr("Add to desktop")
                    enabled: !root.hasPendingChanges && !root.auditionBusy
                        && root.newPanelPlaceFree(root.newPanelEdge)
                    Accessible.name: root.newPanelDescription(root.newPanelEdge)
                    ToolTip.visible: hovered
                    ToolTip.text: Accessible.name
                    ToolTip.delay: 600
                    onClicked: root.performStudioAction("add-new-panel", {})
                }

                ToolButton {
                    visible: root.compactStudio && root.previewSection
                    text: qsTr("Preview")
                    checkable: true
                    checked: root.expandedCompactPreview
                    onToggled: root.expandedCompactPreview = checked
                }
            }

            // Panels removed earlier, kept with their settings: on the new
            // panel page, each with a button that adds it again as it was.
            // Shown only while there is one.
            ColumnLayout {
                objectName: "studio-removed-panels"
                visible: root.mainTabIndex === 1 && root.newPanelPicked && root.removedPanelList.length > 0
                Layout.fillWidth: true
                spacing: 4

                Label {
                    text: qsTr("Removed panels")
                    color: root.studioTheme.text
                    font.weight: Font.DemiBold
                }
                Repeater {
                    model: root.newPanelPicked ? root.removedPanelList : []
                    delegate: RowLayout {
                        required property var modelData

                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            Layout.fillWidth: true
                            readonly property string kindText: modelData.kind === "free" ? qsTr("free panel")
                                : modelData.kind === "bar" ? qsTr("bar on the %1 edge").arg(String(modelData.edge || ""))
                                : qsTr("panel on the %1 edge").arg(String(modelData.edge || ""))
                            textFormat: Text.PlainText
                            readonly property string panelText: qsTr("%1 (%2)")
                                .arg(String(modelData.name || qsTr("Panel"))).arg(kindText)
                            text: modelData.removedAt
                                ? qsTr("%1, removed %2").arg(panelText)
                                    .arg(Qt.formatDateTime(modelData.removedAt, "d MMM yyyy, HH:mm"))
                                : panelText
                            color: root.studioTheme.text
                            elide: Text.ElideRight
                        }
                        Button {
                            objectName: "studio-bring-back-panel"
                            text: qsTr("Bring back")
                            icon.name: "edit-undo"
                            enabled: !root.hasPendingChanges && !root.auditionBusy
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Add this panel again with the settings it had")
                            ToolTip.delay: 600
                            onClicked: root.performStudioAction("bring-back-panel", { key: String(modelData.key) })
                        }
                    }
                }
            }

            StudioFrame {
                visible: (!root.compactStudio || root.expandedCompactPreview) && root.previewSection
                id: rendererPreviewCard
                objectName: "panel-studio-preview-card"

                Layout.fillWidth: true
                // A side panel's picture asks for its length (a taller card,
                // at most half the window); every other picture is fitted to
                // the card as it was.
                Layout.preferredHeight: root.previewCardHeight
                radius: root.studioTheme.cardRadius
                chamfer: root.studioTheme.chamfer
                color: root.studioTheme.preview
                borderColor: root.studioTheme.previewBorder

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 6

                    // The picked panel and nothing else: the preview's own
                    // orientation, icon state and open/collapsed controls
                    // changed only this picture and were taken out.
                    // The picture follows the panel.
                    Label {
                        id: previewCardTitle
                        objectName: "panel-studio-preview-title"
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: root.auditionActive ? qsTr("Desktop preview active — saved settings unchanged") : root.presetPreviewActive
                            ? qsTr("Preset preview — %1").arg(String(root.selectedPresetCard.name || ""))
                            : qsTr("Live renderer preview")
                        color: root.studioTheme.previewTitle
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }

                    // The bare new panel, as the button beside the list adds
                    // it: no icons yet.
                    Loader {
                        id: newPanelPreviewLoader

                        objectName: "panel-studio-new-panel-preview"
                        visible: active
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        active: root.newPanelPicked && !root.presetPreviewActive
                        sourceComponent: LivePanelPreview {
                            panelDefinition: root.newPanelDefinition
                            themeDefinition: root.newPanelEdge === "free" ? root.newFreePanelTheme : ({})
                            orderedEntries: []
                            useProvidedEntries: true
                            showBarePanel: root.newPanelEdge !== "free"
                            previewMode: root.newPanelEdge === "free" ? "free"
                                : root.newPanelEdge === "left" || root.newPanelEdge === "right"
                                    ? "vertical" : "horizontal"
                            animationProfiles: ({ reducedMotion: true })
                            contentMargin: 6
                        }
                    }

                    LivePanelPreview {
                        id: embeddedRendererPreview

                        objectName: "panel-studio-live-renderer-preview"
                        visible: !root.presetPreviewActive && !root.newPanelPicked
                        resting: root.previewScrolledAway
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        panelDefinition: root.picture.values.panel
                        // Status pills with their readings while the Studio
                        // shows them.
                        orderedEntries: EditorModel.withStatusReadings(root.picture.values.entries,
                                                                       root.statusReadings)
                        useProvidedEntries: root.picture.values.entriesGiven
                        showBarePanel: root.picture.values.bare
                        hostCapabilities: root.picture.values.capabilities
                        themeDefinition: root.picture.values.theme
                        iconStyleDefinition: root.picture.values.iconStyle
                        indicatorStyleDefinition: root.picture.values.indicator
                        animationProfiles: root.picture.values.panel
                        previewMode: root.picture.values.mode
                        // A panel along an edge, drawn as its host draws it.
                        edgeHost: root.picture.values.mode === "free" ? "" : root.editedPanelHost
                        drawnGlobals: root.desktopDrawnGlobals
                        presentationState:
                            root.previewPresentationState
                        animateRotation: root.mainTabIndex === 1 && root.subTabIndex === 9
                        stateEntry: root.previewStateEntry
                        // The preview takes no pointer, so on Icons > Behavior
                        // an animation the pointer starts plays on one icon
                        // shown as under the pointer.
                        iconState: root.previewIconState === "normal" && root.previewShowsHoverAnimation
                            ? "hover" : root.previewIconState
                        contentMargin: 6
                    }

                    // The selected preset, drawn from its own record. It takes
                    // the place of the panel's preview and is never applied.
                    Loader {
                        id: presetPreviewLoader

                        visible: active
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        active: root.presetPreviewActive
                        sourceComponent: LivePanelPreview {
                            objectName: "panel-studio-preset-preview"
                            resting: root.previewScrolledAway
                            panelDefinition: root.selectedPresetCandidate
                            hostCapabilities:
                                root.selectedPresetCandidate
                                    .capabilityResolution || ({})
                            themeDefinition: root.selectedPresetTheme
                            iconStyleDefinition:
                                root.selectedPresetCandidate
                                    .iconStyleDefinition || ({})
                            indicatorStyleDefinition:
                                root.selectedPresetTheme.indicatorStyle || ({})
                            animationProfiles: root.selectedPresetCandidate
                            previewMode: root.selectedPresetPreviewMode
                            // The edited panel's draft with a preset tried on
                            // it, along its edge; a preset's own card as before.
                            edgeHost: root.showingAuditionDraft && root.selectedPresetPreviewMode !== "free"
                                ? root.editedPanelHost : ""
                            presentationState:
                                root.previewPresentationState
                            stateEntry: root.previewStateEntry
                            iconState: root.previewIconState
                            contentMargin: 6
                        }
                    }

                    RowLayout {
                        id: previewCardStatus
                        Layout.fillWidth: true

                        Item {
                            Layout.fillWidth: true
                        }

                        Label {
                            objectName: "panel-studio-preview-status"
                            // A preview on the desktop shows the tried draft,
                            // which the editor holds as if it were saved.
                            text: root.presetPreviewActive && !root.showingAuditionDraft
                                ? qsTr("Preset preview only — no panel is changed")
                                : root.auditionActive
                                ? qsTr("On the desktop. Not saved until Apply as Active")
                                : root.newPanelPicked
                                ? qsTr("New panel, not on the desktop yet")
                                : root.hasSettingsChanges
                                    ? (root.livePreviewShown ? qsTr("On the desktop — not saved until Apply")
                                                             : qsTr("Draft only — desktop unchanged"))
                                    : qsTr("Saved settings")
                            color: root.hasSettingsChanges || root.presetPreviewActive
                                    || root.auditionActive || root.newPanelPicked
                                ? root.studioTheme.ready : root.studioTheme.hint
                            font.pixelSize: 10
                        }
                    }
                }
            }

            RowLayout {
                id: studioTabNavigation
                objectName: "studio-tabs-navigation"
                visible: root.currentSubtabs.length > 0 && !root.newPanelPicked
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                // KDE reserves this space in its padding; overlay styles
                // otherwise put the scrollbar over the navigation button.
                Layout.leftMargin: studioScroll.mirrored
                    ? Math.max(0, studioScroll.effectiveScrollBarWidth - studioScroll.leftPadding) : 0
                Layout.rightMargin: !studioScroll.mirrored
                    ? Math.max(0, studioScroll.effectiveScrollBarWidth - studioScroll.rightPadding) : 0
                spacing: 0
                readonly property bool overflowing: studioTabs.contentWidth
                    > width - studioTabs.leftPadding - studioTabs.rightPadding + 1

                function scrollTabs(direction) {
                    const view = studioTabs.contentItem
                    view.cancelFlick()
                    const start = view.originX
                    const end = start + Math.max(0, view.contentWidth - view.width)
                    view.contentX = Math.max(start, Math.min(end,
                        view.contentX + direction * Math.max(104, view.width * 0.8)))
                }

                ToolButton {
                    objectName: "studio-tabs-previous"
                    visible: studioTabNavigation.overflowing
                    enabled: studioTabs.contentItem.contentX > studioTabs.contentItem.originX + 0.5
                    text: qsTr("Scroll tabs left")
                    display: AbstractButton.IconOnly
                    icon.name: "go-previous"
                    ToolTip.text: text
                    ToolTip.visible: hovered
                    ToolTip.delay: Kirigami.Units.toolTipDelay
                    onClicked: studioTabNavigation.scrollTabs(-1)
                }

                TabBar {
                    id: studioTabs
                    objectName: "studio-page-tabs"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    currentIndex: root.subTabIndex
                    contentItem.clip: true
                    contentItem.implicitHeight: count > 0 && itemAt(0) ? itemAt(0).height : 0
                    // Each tab draws its own frame; the row behind them stays clear.
                    background: Item {}

                    ScrollInput {
                        parent: studioTabs
                        flickables: [studioTabs.contentItem,
                            studioForm.visible ? studioForm.contentItem
                                : presetBrowser.visible ? presetBrowser.scrollFlickable : null,
                            studioScroll.contentItem]
                    }

                    Repeater {
                        model: root.currentSubtabs
                        // Another section's tabs replace these one by one,
                        // which leaves the bar on the first of them.
                        onModelChanged: studioTabs.currentIndex = Qt.binding(function() { return root.subTabIndex; })

                        delegate: TabButton {
                            id: tabButton
                            required property string modelData
                            required property int index
                            readonly property bool offered: root.subtabAvailable(root.mainTabIndex, index)

                            text: modelData
                            visible: offered
                            width: offered ? Math.max(104, implicitWidth) : 0
                            onClicked: root.setSubTab(index)
                            contentItem: Label {
                                text: StudioThemes.label(root.studioTheme, tabButton.text)
                                color: tabButton.checked ? root.studioTheme.sidebarTextActive : root.studioTheme.textSecondary
                                font.weight: tabButton.checked ? Font.DemiBold : Font.Normal
                                font.letterSpacing: root.studioTheme.letterSpacing / 2
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                            }
                            background: StudioFrame {
                                implicitHeight: 34
                                color: tabButton.checked ? root.studioTheme.sidebarActive
                                    : tabButton.hovered ? root.studioTheme.rowHover : root.studioTheme.row
                                borderColor: tabButton.checked ? root.studioTheme.sidebarActiveBorder
                                    : root.studioTheme.rowBorder
                                radius: root.studioTheme.controlRadius
                                chamfer: root.studioTheme.chamfer / 2
                                bottomCorners: false

                                // The alien themes light the chosen tab's
                                // lower edge.
                                StudioLightStrip {
                                    lit: tabButton.checked
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    anchors.bottom: parent.bottom
                                    anchors.bottomMargin: 1
                                    width: parent.width * 0.9
                                    color: root.studioTheme.glow
                                }
                            }
                        }
                    }
                }

                ToolButton {
                    objectName: "studio-tabs-next"
                    visible: studioTabNavigation.overflowing
                    enabled: studioTabs.contentItem.contentX + studioTabs.contentItem.width
                        < studioTabs.contentItem.originX + studioTabs.contentItem.contentWidth - 0.5
                    text: qsTr("Scroll tabs right")
                    display: AbstractButton.IconOnly
                    icon.name: "go-next"
                    ToolTip.text: text
                    ToolTip.visible: hovered
                    ToolTip.delay: Kirigami.Units.toolTipDelay
                    onClicked: studioTabNavigation.scrollTabs(1)
                }
            }

            PresetAuditionBar {
                objectName: "panel-studio-audition-bar"
                theme: root.studioTheme
                visible: root.auditionBusy
                Layout.fillWidth: true
                auditionStatus: root.auditionStatus
                presetId: root.auditionPresetId
                resourceAvailable: root.auditionActive
                selectedDefault: root.auditionSelectedDefault
                guardError: root.auditionGuardError
                onActionRequested: function(action, name) { root.performAuditionAction(action, name); }
            }

            // The preview bar is on every page: saved from a page without
            // the preset list, which shows the notice itself, it says so here.
            Kirigami.InlineMessage {
                objectName: "studio-preset-notice"
                visible: root.presetNoticeText.length > 0 && !presetBrowser.visible
                Layout.fillWidth: true
                type: root.presetNoticeIsError ? Kirigami.MessageType.Warning : Kirigami.MessageType.Positive
                text: root.presetNoticeText
            }

            RowLayout {
                visible: root.currentPresetPage !== null && root.currentPresetPage.kind === "panel" && !root.newPanelPicked
                && !root.profileMode
                Layout.fillWidth: true
                CheckBox {
                    objectName: "preset-audition-new-panel"
                    text: qsTr("Preview on a new panel")
                    checked: root.auditionNewPanel
                    enabled: !root.auditionBusy
                    onToggled: root.auditionNewPanel = checked
                }
                CheckBox {
                    objectName: "preset-audition-recommended-icons"
                    text: qsTr("Use recommended icons")
                    checked: root.auditionNewPanel || root.auditionRecommendIcons
                    enabled: !root.auditionBusy && !root.auditionNewPanel
                    onToggled: root.auditionRecommendIcons = checked
                }
            }

            // The pages are hidden while a new panel is picked; this
            // keeps the list and the preview at the top.
            Item {
                visible: root.newPanelPicked
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            // An interrupted profile change switches the settings pages off:
            // why, and the way to the button that ends it.
            Kirigami.InlineMessage {
                objectName: "studio-profile-recovery"
                visible: root.profileRecoveryWaits && !root.newPanelPicked
                    && (studioForm.visible || root.currentWidgetsPage || root.currentUpdatesPage)
                Layout.fillWidth: true
                type: Kirigami.MessageType.Warning
                text: root.profileRefusal
                actions: Kirigami.Action {
                    text: qsTr("Open Profiles")
                    icon.name: "document-save"
                    onTriggered: {
                        root.chooseMainTab(5);
                        root.setSubTab(0);
                    }
                }
            }

            // A bar's widgets, and under them what they stand on (the form).
            StudioWidgetsPage {
                objectName: "panel-studio-widgets-page"
                visible: root.currentWidgetsPage && !root.newPanelPicked && !root.profileMode
                Layout.fillWidth: true
                Layout.fillHeight: !studioForm.visible
                theme: root.studioTheme
                widgets: root.selectedBarWidgets
                installed: root.installedBarWidgets
                upright: ["left", "right"].includes(String(root.panelRevision >= 0
                    ? panelRegistry.panelValue(root.selectedPanelId, "edge") || "" : ""))
                actionsEnabled: !root.auditionBusy && (!root.profilesService || !root.profilesService.active)
                notice: root.barWidgetsNotice
                onInstalledListOpened: root.installedBarWidgets = Array.from(panelController.availableBarWidgets() || [])
                onAddRequested: function(plugin) {
                    root.changeBarWidgets(String(panelController.addBarWidget(root.selectedPanelId, plugin) || "").length > 0);
                }
                onRemoveRequested: function(key) {
                    root.changeBarWidgets(panelController.removeBarWidget(root.selectedPanelId, key));
                }
                onMoveRequested: function(key, index) {
                    root.changeBarWidgets(panelController.moveBarWidget(root.selectedPanelId, key, index));
                }
            }

            StudioForm {
                id: studioForm
                objectName: "studio-page-form"
                visible: root.currentPresetPage === null && !root.currentProfilePage && !root.currentThemesPage
                    && !root.currentUpdatesPage && !root.newPanelPicked && (!root.currentWidgetsPage || rows.length > 0)
                enabled: (!root.profilesService || !root.profilesService.active) && !root.updateHold
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 240
                studio: root
                rows: root.rowsForCurrentPage()
                pageKey: root.mainTabIndex + "/" + root.subTabIndex + "/" + root.selectedPanelId
            }

            StudioThemesPage {
                objectName: "panel-studio-themes-page"
                visible: root.currentThemesPage && !root.newPanelPicked
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentThemeId: root.studioTheme.id
                onThemeChosen: function(themeId) { root.chooseStudioTheme(themeId); }
            }

            // Loaded only while shown: opened with nothing known yet, it asks
            // GitHub.
            Loader {
                objectName: "panel-studio-updates-page"
                active: root.currentUpdatesPage && (root.updateHold || !root.newPanelPicked)
                visible: active
                Layout.fillWidth: true
                Layout.fillHeight: true
                sourceComponent: StudioUpdatesPage {
                    updates: root.updatesService
                    theme: root.studioTheme
                    barsCanHide: panelController.barsCanHide !== false
                    blocked: root.auditionBusy || (root.profilesService !== null && root.profilesService.active === true)
                    onUpdateRequested: root.requestUpdate()
                    onRestartRequested: root.requestRestart()
                }
                onLoaded: if (root.updatesService) root.updatesService.pageOpened()
            }

            ProfilePage {
                id: profilePage
                objectName: "panel-studio-profile-page"
                visible: root.currentProfilePage && !root.newPanelPicked
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 320
                profiles: root.profiles
                theme: root.studioTheme
                shortcutsOnly: root.subTabIndex === 2
                shortcutStatus: root.profilesService ? root.profilesService.shortcutStatus : ({enabled: false, bindings: []})
                applyStatus: root.profilesService ? root.profilesService.status : ({state: "IDLE"})
                actionsBlocked: !root.profilesService || root.hasPendingChanges || root.auditionBusy
                notice: root.profileNotice
                noticeIsError: root.profileNoticeIsError
                onSelectedIdChanged: root.clearProfileNotice()
                onActionRequested: function(action, profileId, revision, value) {
                    root.performProfileAction(action, profileId, revision, value);
                }
                service: root.profilesService
                onPanelActionRequested: function(action, profileId, revision, panelId, value) {
                    root.performProfilePanelAction(action, profileId, revision, panelId, value);
                }
            }

            PresetBrowser {
                id: presetBrowser
                objectName: "panel-studio-preset-browser"
                visible: root.currentPresetPage !== null && !root.newPanelPicked
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 360
                kind: root.currentPresetPage ? root.currentPresetPage.kind : "panel"
                scope: root.currentPresetPage ? root.currentPresetPage.scope : "builtin"
                presets: root.presetCards
                // The decorations are on Appearance; Presets holds presets.
                themeRows: []
                studio: root
                catalogStatus: root.currentPresetPage
                    ? presetLibrary.catalogStatus() : ({ valid: true })
                selectedPresetId: root.selectedPresetId
                noticeText: root.presetNoticeText
                noticeIsError: root.presetNoticeIsError
                auditionStatus: root.auditionStatus
                actionsEnabled: (!root.auditionBusy || root.auditionActive) && root.auditionGuardError.length === 0
                showAuditionBar: !root.auditionBusy && !root.profileMode
                selectedDefault: root.auditionSelectedDefault
                auditionGuardError: root.auditionGuardError
                onPreviewRequested: function(presetId) { root.startPresetAudition(presetId, false); }
                onApplyRequested: function(presetId) { root.startPresetAudition(presetId, true); }
                onAuditionActionRequested: function(action, name) { root.performAuditionAction(action, name); }
                onPresetSelected: function(presetId) {
                    root.selectedPresetId = presetId;
                }
                onDuplicateRequested: function(presetId, name) {
                    root.performPresetAction("duplicate", presetId, name);
                }
                onRenameRequested: function(presetId, name) {
                    root.performPresetAction("rename", presetId, name);
                }
                onRemoveRequested: function(presetId) {
                    root.performPresetAction("remove", presetId, "");
                }
                onStudioActionRequested: function(action) {
                    root.performStudioAction(action, {});
                }
            }
        }
            ScrollInput {
                parent: studioScroll
                excludedItems: [studioTabs]
                flickables: [studioForm.visible ? studioForm.contentItem
                    : presetBrowser.visible ? presetBrowser.scrollFlickable : null,
                    studioScroll.contentItem]
            }
        }
    }

    RowLayout {
        id: footer

        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 12
        anchors.rightMargin: 14
        anchors.bottomMargin: 10
        height: 38

        Label {
            text: root.mainTabLabels[root.mainTabIndex] + (root.currentSubtabs.length > 0 ? "  /  " + root.currentSubtabs[root.subTabIndex] : "")
            visible: !root.compactStudio
            color: root.studioTheme.footerText
            font.pixelSize: 10
        }

        // The message takes the room the footer has, on up to two lines. What
        // still does not fit is one hover away, and the whole text can be
        // copied for a report.
        Label {
            id: studioMessage

            objectName: "studio-message"
            visible: text.length > 0
            Layout.fillWidth: true
            Layout.maximumHeight: footer.height
            textFormat: Text.PlainText
            text: [root.studioError, root.studioWarning, root.savedPanelsProblem].filter(function(message, index, all) {
                return message.length > 0 && all.indexOf(message) === index;
            }).join("  ·  ")
            color: root.studioError.length > 0 ? root.studioTheme.error : root.studioTheme.warning
            font.pixelSize: 11
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text

            HoverHandler {
                id: studioMessageHover
            }
            ToolTip.visible: studioMessageHover.hovered && studioMessage.truncated
            ToolTip.text: text
            ToolTip.delay: Kirigami.Units.toolTipDelay
        }

        ToolButton {
            objectName: "studio-message-copy"
            visible: studioMessage.visible
            icon.name: "edit-copy"
            Accessible.name: qsTr("Copy this message")
            ToolTip.text: Accessible.name
            ToolTip.visible: hovered
            ToolTip.delay: 600
            onClicked: {
                messageClipboard.text = studioMessage.text;
                messageClipboard.selectAll();
                messageClipboard.copy();
                messageClipboard.text = "";
            }
        }

        TextEdit {
            id: messageClipboard

            visible: false
        }

        Label {
            visible: (root.hasPendingChanges || studioForm.holdsTypedText) && root.studioError.length === 0 && root.studioWarning.length === 0
            text: qsTr("Pending changes")
            color: root.studioTheme.ready
            font.pixelSize: 10
        }

        Item {
            visible: !studioMessage.visible
            Layout.fillWidth: true
        }

        Button {
            text: qsTr("OK")
            enabled: !root.auditionBusy && !root.updateHold
            icon.name: "dialog-ok"
            onClicked: root.acceptStudioChanges()
        }

        Button {
            text: qsTr("Apply")
            objectName: "studio-apply"
            icon.name: "dialog-ok-apply"
            // Also with text typed in a box and not entered: pressing the
            // button leaves the box, and the text counts before it is applied.
            enabled: !root.auditionBusy && (root.hasPendingChanges || studioForm.holdsTypedText) && !root.updateHold
            onClicked: root.applyStudioChanges()
        }

        Button {
            text: qsTr("Cancel")
            objectName: "studio-cancel"
            icon.name: "dialog-cancel"
            // A click does not take the keyboard from a box being typed in:
            // left that way, the box would save its text before it is dropped.
            focusPolicy: Qt.TabFocus
            onClicked: root.cancelStudioChanges()
        }
    }

    FileDialog {
        id: pictureDialog
        objectName: "studio-picture-dialog"

        title: qsTr("Import picture")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Pictures (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.svg *.tif *.tiff *.avif *.jxl)"),
            qsTr("All files (*)")]
        onAccepted: root.usePicture(selectedFile)
        onRejected: {
            root.pictureRow = null;
            root.dropPictureFallback();
        }
    }

    FileDialog {
        id: themeDialog

        title: qsTr("Import decoration package or picture")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Theme packages (archdock-theme.json *.archdock-theme.json *.json)")].concat(pictureDialog.nameFilters)
        onAccepted: {
            if (root.themeTargetPanelId === root.selectedPanelId)
                root.importDecoration(selectedFile);
            root.themeTargetPanelId = "";
        }
        onRejected: root.themeTargetPanelId = ""
    }

    MessageDialog {
        id: unappliedChangesDialog
        objectName: "unappliedChangesDialog"

        title: qsTr("Changes not applied")
        text: qsTr("%1 has changes that are not applied yet.").arg(root.editedPanelName)
        informativeText: root.pendingSwitch === "update"
            ? qsTr("Apply them or discard them first: updating closes Panel Studio.")
            : root.pendingSwitch === "restart"
                ? qsTr("Apply them or discard them first: restarting Arch Dock closes Panel Studio.")
                : qsTr("Apply them, discard them, or keep editing this panel.")
        buttons: MessageDialog.Apply | MessageDialog.Discard | MessageDialog.Cancel
        onButtonClicked: function(button, role) {
            const target = root.pendingSwitch;
            root.pendingSwitch = "";
            if (button === MessageDialog.Apply) {
                if (!root.applyStudioChanges())
                    return;
            } else if (button === MessageDialog.Discard) {
                root.discardStudioChanges();
                // Where the window stays on this panel, its pages and preview
                // show the saved panel again, not what the draft offered.
                root.loadEditor(root.selectedPanelId);
            } else {
                return;
            }
            root.continueSwitch(target);
        }
    }

    ColorDialog {
        id: colorDialog
        objectName: "studio-color-dialog"

        // Named by the setting whose colour it chooses.
        title: root.colorField && root.colorField.label ? root.colorField.label : qsTr("Choose a colour")
        parentWindow: root
        modality: Qt.WindowModal
        // Qt's own colour picker, as it always was: in a widgets application
        // Plasma's platform theme would give it KDE's.
        options: ColorDialog.ShowAlphaChannel | ColorDialog.DontUseNativeDialog
        onAccepted: {
            if (root.colorField !== null) {
                // A decoration's colours are plain colours, as it is drawn
                // opaque: #rrggbb.
                const hex = function(channel) {
                    const text = Math.round(channel * 255).toString(16);
                    return text.length < 2 ? "0" + text : text;
                };
                const plain = "#" + hex(selectedColor.r) + hex(selectedColor.g) + hex(selectedColor.b);
                root.setFieldValue(root.colorField, String(root.colorField.key || "").indexOf("panelDecoration") === 0
                    ? plain : selectedColor.toString());
            }
            root.colorField = null;
        }
        onRejected: root.colorField = null
    }
}
