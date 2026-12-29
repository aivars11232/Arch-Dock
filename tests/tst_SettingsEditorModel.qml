import QtQuick 2.15
import QtTest 1.3
import "../qml/runtime/SettingsEditorModel.js" as EditorModel

TestCase {
    name: "SettingsEditorModel"

    function test_platformOffRestoresTheDraftFlatLookAfterReload() {
        const source = snapshot("free-1", 4)
        source.panelValues = Object.assign(source.panelValues, {
            rendererTier: "procedural2d", panelThemeId: "obsidian-glass",
            completeThemeId: "", appearance: "glass", color: "#334455",
            layout: "circular", layoutRadius: 137, layoutAngle: 23,
            previousFlatLook: {}, scene3DColor: "", scene3DMaterial: "theme", scene3DTexture: "theme"
        })
        source.flatLookValues = Object.assign({}, source.panelValues)
        delete source.flatLookValues.visible
        delete source.flatLookValues.previousFlatLook
        let flat = EditorModel.setPanelValue(EditorModel.load(source), "opacity", 0.43)
        const platform = EditorModel.stageThemeLook(flat, {values: {
            rendererTier: "baked2.5d", panelThemeId: "arc-platform-orange",
            layout: "arc", layoutRadius: 300, color: "#ff8f47" }})
        const remembered = EditorModel.panelValue(platform, "previousFlatLook", {})
        compare(remembered.opacity, 0.43)
        compare(remembered.color, "#334455")
        compare(remembered.layoutRadius, 137)
        verify(!remembered.visible)
        compare(remembered.iconStyle, source.panelValues.iconStyle)

        const reopened = snapshot("free-1", 5)
        reopened.panelValues = EditorModel.panelCandidate(platform)
        // The platform's current controls no longer expose these flat fields.
        delete reopened.panelValues.appearance
        reopened.flatLookValues = Object.assign({}, source.flatLookValues,
            { rendererTier: "baked2.5d", panelThemeId: "arc-platform-orange", color: "#ff8f47" })
        const off = EditorModel.platformOff(EditorModel.load(reopened))
        const restored = EditorModel.panelCandidate(off)
        for (const key of Object.keys(remembered)) compare(restored[key], remembered[key], key)
        compare(restored.previousFlatLook, {})
        compare(restored.iconStyle, source.panelValues.iconStyle)
        const cancelled = EditorModel.cancel(off)
        compare(EditorModel.panelCandidate(cancelled).rendererTier, "baked2.5d")
        compare(EditorModel.panelCandidate(cancelled).previousFlatLook, remembered)
    }

    // The flat look an edge panel remembers holds the icons it had; made
    // thinner meanwhile, saved or in the draft, the panel gets them back only
    // as large as it holds.
    function test_platformOffKeepsIconsWithinAThinnerEdgePanel() {
        const source = snapshot("bottom", 3)
        const flat = { rendererTier: "procedural2d", iconSize: 96 }
        source.panelValues = Object.assign(source.panelValues, {
            edge: "bottom", width: 700, height: 60, iconSize: 48, rendererTier: "true3d", previousFlatLook: flat })
        source.flatLookValues = { rendererTier: "true3d", iconSize: 48 }
        const iconSizeAfter = function(session) {
            return EditorModel.panelCandidate(EditorModel.platformOff(session)).iconSize
        }
        const loaded = EditorModel.load(source)
        compare(iconSizeAfter(loaded), 52)
        compare(iconSizeAfter(EditorModel.setPanelValue(loaded, "height", 80)), 72)
        compare(iconSizeAfter(EditorModel.setPanelValue(loaded, "height", 20)), 24)
        compare(iconSizeAfter(EditorModel.setPanelValue(loaded, "height", 120)), 96)
        // A side edge's thickness is its width; a free panel has none.
        source.panelValues.edge = "left"
        compare(iconSizeAfter(EditorModel.load(source)), 96)
        source.panelValues.width = 64
        compare(iconSizeAfter(EditorModel.load(source)), 56)
        source.panelValues.edge = "free"
        compare(iconSizeAfter(EditorModel.load(source)), 96)
    }

    function test_lookStagingCannotIntroduceProtectedKeys() {
        const source = snapshot("free-1", 1)
        source.flatLookValues = { opacity: 0.9, rendererTier: "procedural2d" }
        const staged = EditorModel.stageLookValues(EditorModel.load(source), {
            opacity: 0.5, rendererTier: "true3d", id: "other-panel", host: "native", command: "unsafe" })
        const values = EditorModel.panelCandidate(staged)
        compare(values.opacity, 0.5)
        compare(values.rendererTier, "true3d")
        verify(!("id" in values) && !("host" in values) && !("command" in values))
    }

    function test_runtimeFeedbackPreservesDraftAndHidesUnavailableSource() {
        const source = snapshot("free-1", 9);
        source.panelValues.showBadges = true;
        source.panelFields.push({key: "showBadges", scope: "panel", control: "switch"});
        source.panelFields.push({key: "segments", segmentCapabilities: {available: true},
            availableEntries: [{appId: "one", badgeText: "7"}],
            segmentEntries: [{appId: "one", segmentId: "custom", badgeText: "7"}]});
        const draft = EditorModel.setPanelValue(EditorModel.load(source), "showBadges", false);
        const gone = EditorModel.copyValue(source);
        gone.panelFields = gone.panelFields.filter(function(field) { return field.key !== "showBadges"; });
        gone.panelFields.find(function(field) { return field.key === "segments"; }).availableEntries = [{appId: "one"}];
        const refreshed = EditorModel.withContentFeedback(draft, gone);
        verify(EditorModel.dirty(refreshed));
        compare(EditorModel.panelCandidate(refreshed).showBadges, false);
        verify(!refreshed.panelFields.some(function(field) { return field.key === "showBadges"; }));
        const entry = EditorModel.rendererCandidate(refreshed).segmentEntries[0];
        compare(entry.segmentId, "custom");
        compare(entry.badgeText, "");
        compare(entry.progress, -1);
        compare(EditorModel.panelCandidate(EditorModel.cancel(refreshed)).showBadges, true);
    }

    // Settings changed outside the editor while it had changes: its changes
    // stay on the new settings, except one the outside change made too.
    function test_rebaseKeepsTheEditorsChangesOnNewSettings() {
        let draft = EditorModel.load(snapshot("free-1", 4));
        draft = EditorModel.setPanelValue(draft, "opacity", 0.4);
        draft = EditorModel.setPanelValue(draft, "layout", "ring");
        draft = EditorModel.setGlobalValue(draft, "showTooltips", false);
        const outside = snapshot("free-1", 5);
        outside.panelValues.layout = "mobius";
        outside.panelValues.visible = false;
        const rebased = EditorModel.rebase(draft, outside);
        compare(rebased.revision, 5);
        verify(EditorModel.dirty(rebased));
        const values = EditorModel.panelCandidate(rebased);
        compare(values.opacity, 0.4);
        compare(values.layout, "mobius");
        compare(values.visible, false);
        compare(EditorModel.globalCandidate(rebased).showTooltips, false);
        verify(!("layout" in rebased.panelChanges));
        // Cancel goes back to the new settings, not the old ones.
        compare(EditorModel.panelCandidate(EditorModel.cancel(rebased)).opacity, 0.9);
        compare(EditorModel.panelCandidate(EditorModel.cancel(rebased)).layout, "mobius");
        // Another panel's settings never replace this one's draft.
        const other = EditorModel.rebase(draft, snapshot("free-2", 1));
        compare(other.panelId, "free-1");
        compare(other.revision, 4);
        compare(EditorModel.panelCandidate(other).opacity, 0.4);
    }

    // Names are measured as the profile and preset stores measure them: 256
    // bytes of UTF-8, spaces around them left out.
    function test_nameLengthIsCountedInBytes_data() {
        return [
            { tag: "none", name: undefined, tooLong: false },
            { tag: "English, 256 letters", name: "a".repeat(256), tooLong: false },
            { tag: "English, 257 letters", name: "a".repeat(257), tooLong: true },
            { tag: "spaces around", name: "  " + "a".repeat(256) + "  ", tooLong: false },
            { tag: "Cyrillic, 128 letters", name: "\u0436".repeat(128), tooLong: false },
            { tag: "Cyrillic, 129 letters", name: "\u0436".repeat(129), tooLong: true },
            { tag: "Chinese, 85 characters", name: "\u6f22".repeat(85), tooLong: false },
            { tag: "Chinese, 86 characters", name: "\u6f22".repeat(86), tooLong: true },
            { tag: "emoji, 64", name: "\ud83d\ude80".repeat(64), tooLong: false },
            { tag: "emoji, 65", name: "\ud83d\ude80".repeat(65), tooLong: true },
            { tag: "half of a pair", name: "\ud83d", tooLong: false }
        ]
    }

    function test_nameLengthIsCountedInBytes(data) {
        compare(EditorModel.nameTooLong(data.name), data.tooLong)
    }

    function test_segmentDraftsAreIndependentAndReversible() {
        const source = snapshot("free-1", 9)
        source.panelValues.segments = [{ id: "main", order: 0, source: "inherited", entryIds: [] }]
        source.panelFields.push({ key: "segments", segmentCapabilities: { available: true },
            segmentEntries: [{ appId: "one", segmentId: "main" }] })
        const baseline = EditorModel.load(source)
        const segments = EditorModel.copyValue(baseline.panelBaseline.segments)
        segments.push({ id: "files", order: 1, source: "custom", entryIds: ["one"] })
        const changed = EditorModel.setPanelValue(baseline, "segments", segments)
        verify(EditorModel.dirty(changed))
        compare(baseline.panelBaseline.segments.length, 1)
        compare(EditorModel.panelCandidate(changed).segments.length, 2)
        const cancelled = EditorModel.cancel(changed)
        verify(!EditorModel.dirty(cancelled))
        compare(EditorModel.panelCandidate(cancelled).segments.length, 1)
        const reverted = EditorModel.setPanelValue(changed, "segments",
            EditorModel.copyValue(baseline.panelBaseline.segments))
        verify(!EditorModel.dirty(reverted))
        const preview = EditorModel.rendererCandidate(changed)
        compare(preview.segmentEntries[0].segmentId, "main")
        verify(EditorModel.panelCandidate(changed).segmentEntries === undefined)
        preview.segmentEntries[0].segmentId = "tampered"
        compare(EditorModel.rendererCandidate(changed).segmentEntries[0].segmentId, "main")
    }

    // The Length field carries the size of the panel's screen, which the
    // preview draws a panel filling its edge as long as (and one longer
    // than its side as long as the side); a panel without one carries none.
    function test_previewKnowsThePanelsScreen() {
        const source = snapshot("bottom", 2)
        source.panelValues.lengthMode = "fill"
        source.panelFields.push({ key: "lengthMode", scope: "panel", control: "combo",
            screenWidth: 1600, screenHeight: 900 })
        const candidate = EditorModel.rendererCandidate(EditorModel.load(source))
        compare(candidate.lengthMode, "fill")
        compare(candidate.screenWidth, 1600)
        compare(candidate.screenHeight, 900)
        const free = EditorModel.rendererCandidate(EditorModel.load(snapshot("free-1", 1)))
        verify(free.screenWidth === undefined)
        verify(free.screenHeight === undefined)
    }

    // What stands on a bar comes with its settings, for its picture to grow for;
    // it is no setting, and Apply never sends it.
    function test_aBarsWidgetsReachItsPicture() {
        const source = snapshot("top-2", 3), widgets = ["w1:org.kde.plasma.kickoff", "dock", "w2:org.kde.plasma.digitalclock"]
        source.barWidgets = widgets
        const loaded = EditorModel.load(source)
        compare(EditorModel.rendererCandidate(loaded).barWidgets, widgets)
        verify(EditorModel.transactionPanelCandidate(loaded).barWidgets === undefined)
        const projected = EditorModel.withProjection(loaded, { success: true, status: "resolved",
            panelFields: source.panelFields, panelValues: source.panelValues, barWidgets: ["dock"] })
        compare(EditorModel.rendererCandidate(projected).barWidgets, ["dock"])
        compare(EditorModel.rendererCandidate(EditorModel.load(snapshot("bottom", 3))).barWidgets, [])
    }

    // An Empty edge panel or bar in 3D or with a skin has no Segments page,
    // so its snapshot carries the items it holds on their own, for the
    // preview to draw. They follow the panel's projections and content.
    function test_previewEntriesWhereSegmentsAreNotOffered() {
        const source = snapshot("top-2", 3)
        source.previewEntries = [{ appId: "free-url:a", segmentId: "main", badgeText: "4" }]
        const loaded = EditorModel.load(source)
        const candidate = EditorModel.rendererCandidate(loaded)
        verify(candidate.segmentEntries !== undefined)
        compare(candidate.segmentEntries.length, 1)
        compare(candidate.segmentEntries[0].appId, "free-url:a")
        candidate.segmentEntries[0].appId = "tampered"
        compare(EditorModel.rendererCandidate(loaded).segmentEntries[0].appId, "free-url:a")

        // A projection brings the items the drafted panel holds; one without
        // them (the Segments page back, or nothing held) leaves none.
        const projected = EditorModel.withProjection(loaded, { success: true, status: "resolved",
            panelFields: source.panelFields, panelValues: source.panelValues,
            previewEntries: [{ appId: "free-url:b", segmentId: "main" }] })
        compare(EditorModel.rendererCandidate(projected).segmentEntries[0].appId, "free-url:b")
        const without = EditorModel.withProjection(projected, { success: true, status: "resolved",
            panelFields: source.panelFields, panelValues: source.panelValues })
        verify(EditorModel.rendererCandidate(without).segmentEntries === undefined)

        // Items added or taken off while the Studio is open are drawn.
        const before = EditorModel.drawnEntriesKey(loaded)
        const live = EditorModel.withLiveEntries(loaded, { success: true, panelFields: [],
            previewEntries: [{ appId: "free-url:a", segmentId: "main" },
                             { appId: "free-url:c", segmentId: "main" }] })
        compare(EditorModel.rendererCandidate(live).segmentEntries.length, 2)
        verify(EditorModel.drawnEntriesKey(live) !== before)

        // So are applications started while Segments is offered; the session
        // they are compared with keeps the ones it had.
        const offered = snapshot("bottom", 3)
        offered.panelFields.push({ key: "segments", scope: "panel", control: "segments", label: "Segments",
            availableEntries: [{ appId: "one" }], segmentEntries: [{ appId: "one", segmentId: "main" }] })
        const open = EditorModel.load(offered)
        const openKey = EditorModel.drawnEntriesKey(open)
        const started = EditorModel.withLiveEntries(open, { success: true, panelFields: [{ key: "segments",
            availableEntries: [{ appId: "one" }, { appId: "two", running: true }],
            segmentEntries: [{ appId: "one", segmentId: "main" }, { appId: "two", segmentId: "main", running: true }] }] })
        compare(EditorModel.drawnEntriesKey(open), openKey)
        verify(EditorModel.drawnEntriesKey(started) !== openKey)
        compare(EditorModel.rendererCandidate(started).segmentEntries.length, 2)
        const field = started.panelFields.find(function(field) { return field.key === "segments" })
        compare(field.availableEntries.length, 2)
        compare(field.label, "Segments")
        compare(started.panelFields.length, open.panelFields.length)

        // What an item reports (a count) follows the panel's content, and a
        // change being made stays.
        const waiting = EditorModel.setPanelValue(loaded, "opacity", 0.5)
        const reported = EditorModel.withContentFeedback(waiting, { success: true,
            panelFields: source.panelFields, panelValues: source.panelValues,
            previewEntries: [{ appId: "free-url:a", badgeText: "" }] })
        compare(EditorModel.rendererCandidate(reported).segmentEntries[0].badgeText, "")
        verify(EditorModel.dirty(reported))
        // A count the draft switched off stays off when the applications
        // report again.
        const counted = snapshot("top-2", 5)
        counted.panelValues.showBadges = true
        counted.panelFields.push({ key: "showBadges", scope: "panel", control: "switch" })
        counted.previewEntries = [{ appId: "free-url:a", segmentId: "main", badgeText: "4" }]
        const quiet = EditorModel.setPanelValue(EditorModel.load(counted), "showBadges", false)
        const again = EditorModel.copyValue(counted)
        again.previewEntries = [{ appId: "free-url:a", badgeText: "5" }]
        const recounted = EditorModel.withContentFeedback(quiet, again)
        compare(EditorModel.rendererCandidate(recounted).segmentEntries[0].badgeText, "")
        compare(EditorModel.panelCandidate(recounted).showBadges, false)

        // Where the Segments page is offered, its entries are drawn.
        const segmented = snapshot("top-2", 4)
        segmented.previewEntries = [{ appId: "free-url:a", segmentId: "main" }]
        segmented.panelFields.push({ key: "segments", segmentCapabilities: { available: true },
            segmentEntries: [{ appId: "one", segmentId: "main" }] })
        compare(EditorModel.rendererCandidate(EditorModel.load(segmented)).segmentEntries[0].appId, "one")
        // Every other panel's preview is as before.
        verify(EditorModel.rendererCandidate(EditorModel.load(snapshot("free-1", 1))).segmentEntries === undefined)
    }

    QtObject {
        id: nativeSequences
        property list<string> tiers: ["true3d", "procedural2d"]
        property list<real> position: [1, 2, 3]
    }

    function test_nativeThemeSequencesRemainArrays() {
        const source = snapshot("free-1", 1)
        source.themeDefinition.capabilities = { rendererTiers: nativeSequences.tiers }
        source.themeDefinition.scene3DResources = { mesh: { positions: [nativeSequences.position] } }
        const copied = EditorModel.load(source).themeDefinition
        verify(Array.isArray(copied.capabilities.rendererTiers))
        compare(copied.capabilities.rendererTiers, ["true3d", "procedural2d"])
        verify(Array.isArray(copied.scene3DResources.mesh.positions[0]))
        compare(copied.scene3DResources.mesh.positions[0], [1, 2, 3])
    }

    function test_previewRetainsCatalogWithoutPersistingIt() {
        const source = snapshot("free-1", 1)
        source.animationProfiles = [{id: "slow-y-turn", tracks: [{property: "rotate-y", to: 360}]}]
        const session = EditorModel.load(source)
        source.animationProfiles[0].tracks[0].to = 0
        const candidate = EditorModel.rendererCandidate(session)
        compare(candidate.animationProfiles[0].tracks[0].to, 360)
        candidate.animationProfiles[0].tracks[0].to = 90
        compare(session.animationProfiles[0].tracks[0].to, 360)
        compare(EditorModel.panelCandidate(session).animationProfiles, undefined)
        verify(!EditorModel.dirty(session))
    }

    function snapshot(panelId, revision) {
        return {
            success: true,
            status: "loaded",
            panelId: panelId,
            revision: revision,
            consumer: "studio",
            panelValues: {
                visible: true,
                opacity: 0.9,
                layout: "adaptive",
                iconStyle: "plain-original"
            },
            globalValues: {
                showTooltips: true
            },
            panelFields: [
                {
                    key: "visible",
                    scope: "panel",
                    control: "switch"
                },
                {
                    key: "opacity",
                    scope: "panel",
                    control: "slider"
                },
                {
                    key: "layout",
                    scope: "panel",
                    control: "combo"
                },
                {
                    key: "iconStyle",
                    scope: "panel",
                    control: "combo"
                }
            ],
            globalFields: [
                {
                    key: "showTooltips",
                    scope: "global",
                    control: "switch"
                }
            ],
            themes: [
                {
                    id: "obsidian-glass"
                }
            ],
            themeDefinition: {
                id: "fixture-split-skin",
                valid: true,
                assetPaths: { surface: "/managed/surface.svg" }
            },
            themeProjectionStatus: "ready",
            themeProjectionError: "",
            iconStyles: [
                {
                    id: "plain-original",
                    name: "Plain Original"
                }
            ],
            iconStyleDefinition: {
                id: "plain-original",
                valid: true,
                glyphPolicy: { mode: "original" }
            },
            iconStyleProjectionStatus: "ready",
            iconStyleProjectionError: "",
            capabilityResolution: {
                available: true
            }
        };
    }

    function test_loadCopiesOnlyTheServerEditorSnapshot() {
        const source = snapshot("bottom", 4);
        const session = EditorModel.load(source);

        verify(session.loaded);
        compare(session.panelId, "bottom");
        compare(session.revision, 4);
        compare(EditorModel.panelValue(session, "opacity", 0), 0.9);
        compare(EditorModel.globalValue(session, "showTooltips", false), true);
        compare(session.themeDefinition.id, "fixture-split-skin");
        compare(session.themeProjectionStatus, "ready");
        compare(session.themeProjectionError, "");
        compare(session.iconStyleDefinition.id, "plain-original");
        compare(session.iconStyleProjectionStatus, "ready");
        compare(session.iconStyles.length, 1);
        verify(!EditorModel.dirty(session));

        source.panelValues.opacity = 0.1;
        source.themeDefinition.assetPaths.surface = "/forged/surface.svg";
        source.iconStyleDefinition.glyphPolicy.mode = "mapped-replacement";
        compare(EditorModel.panelValue(session, "opacity", 0), 0.9);
        compare(session.themeDefinition.assetPaths.surface,
                "/managed/surface.svg");
        compare(session.iconStyleDefinition.glyphPolicy.mode, "original");
        verify(!Object.prototype.hasOwnProperty.call(EditorModel.panelCandidate(session), "id"));
    }

    // A field's page is the server's. Opening and closing and
    // rotation live on Animations, the icon style on Icons > Appearance, and
    // the model neither moves a field to another page nor lists it twice.
    function test_fieldPagesComeFromTheServer() {
        const source = snapshot("bottom", 3);
        const placed = {
            presentationMode: "panels-animations",
            collapseMechanism: "panels-animations",
            panelRotationMode: "panels-animations",
            iconStyle: "icons-appearance"
        };
        source.panelFields = source.panelFields.filter(function(field) {
            return field.key !== "iconStyle";
        });
        for (const key in placed)
            source.panelFields.push({ key: key, scope: "panel", control: "combo", section: placed[key] });
        source.panelValues.presentationMode = "open";
        source.panelValues.collapseMechanism = "open";
        source.panelValues.panelRotationMode = "none";
        const session = EditorModel.setPanelValue(EditorModel.load(source),
                                                  "collapseMechanism", "collapse-horizontal");
        const seen = {};
        for (let index = 0; index < session.panelFields.length; ++index) {
            const field = session.panelFields[index];
            verify(!seen[field.key], field.key + " is listed twice");
            seen[field.key] = true;
            if (placed[field.key] !== undefined)
                compare(field.section, placed[field.key]);
        }
        for (const key in placed)
            verify(seen[key], key);
    }

    function test_editProducesOneCompleteCandidateWithoutMutatingBaseline() {
        const original = EditorModel.load(snapshot("bottom", 7));
        let edited = EditorModel.setPanelValue(original, "opacity", 0.55);
        edited = EditorModel.setGlobalValue(edited, "showTooltips", false);

        verify(EditorModel.dirty(edited));
        compare(EditorModel.panelValue(edited, "opacity", 0), 0.55);
        compare(EditorModel.panelValue(original, "opacity", 0), 0.9);
        compare(EditorModel.panelCandidate(edited).visible, true);
        compare(EditorModel.panelCandidate(edited).layout, "adaptive");
        compare(EditorModel.panelCandidate(edited).opacity, 0.55);
        compare(EditorModel.globalCandidate(edited).showTooltips, false);
        // Only what was changed here: another window may have changed another.
        compare(Object.keys(EditorModel.globalCandidate(edited)).length, 1);
        compare(Object.keys(EditorModel.globalCandidate(original)).length, 0);
        compare(original.panelChanges.opacity, undefined);
    }

    function test_rendererCandidateMergesDraftGlobalsAndResolvedCapabilities() {
        const source = snapshot("bottom", 7);
        source.panelValues.rendererTier = "skinned2d";
        source.capabilityResolution = {
            available: true,
            renderer: {
                requestedTier: "skinned2d",
                effectiveTier: "procedural2d",
                fallbackApplied: true,
                reasonCode: "renderer-unavailable"
            }
        };
        let edited = EditorModel.load(source);
        edited = EditorModel.setPanelValue(edited, "opacity", 0.55);
        edited = EditorModel.setGlobalValue(edited, "showTooltips", false);

        const candidate = EditorModel.rendererCandidate(edited);
        compare(candidate.opacity, 0.55);
        compare(candidate.layout, "adaptive");
        compare(candidate.showTooltips, false);
        compare(candidate.effectiveRendererTier, "procedural2d");
        compare(candidate.capabilityResolution.renderer.requestedTier,
                "skinned2d");
        compare(candidate.capabilityResolution.renderer.fallbackApplied,
                true);
        compare(candidate.iconStyleDefinition.id, "plain-original");

        candidate.opacity = 0.1;
        candidate.capabilityResolution.renderer.effectiveTier = "true3d";
        candidate.iconStyleDefinition.id = "forged";
        compare(EditorModel.panelValue(edited, "opacity", 0), 0.55);
        compare(edited.capabilityResolution.renderer.effectiveTier,
                "procedural2d");
        compare(edited.iconStyleDefinition.id, "plain-original");
    }

    function test_rendererThemeCandidateIsAnIsolatedResolvedCardDraft() {
        let session = EditorModel.load(snapshot("bottom", 7));
        session = EditorModel.setPanelValue(session, "opacity", 0.55);
        const theme = {
            id: "holographic-ring",
            panelStyle: {
                appearance: "futuristic",
                opacity: 0.9
            },
            iconStyle: {
                iconShape: "circle",
                iconSize: 48
            },
            layoutStyle: {
                layout: "ring",
                layoutRadius: 96
            },
            iconStyleRef: {
                id: "dark-orb"
            },
            capabilityResolution: {
                available: true,
                renderer: {
                    requestedTier: "procedural2d",
                    effectiveTier: "procedural2d",
                    fallbackApplied: false,
                    reasonCode: ""
                }
            }
        };

        const candidate = EditorModel.rendererThemeCandidate(session, theme);
        compare(candidate.appearance, "futuristic");
        compare(candidate.opacity, 0.9);
        compare(candidate.iconShape, "circle");
        compare(candidate.iconSize, 48);
        compare(candidate.layout, "ring");
        compare(candidate.layoutRadius, 96);
        compare(candidate.completeThemeId, "holographic-ring");
        compare(candidate.recommendedIconStyleId, "dark-orb");
        compare(candidate.iconStyle, "plain-original");
        compare(candidate.iconStyleDefinition.id, "plain-original");
        compare(candidate.iconThemeId, undefined);
        compare(candidate.capabilityResolution.renderer.effectiveTier,
                "procedural2d");

        candidate.layout = "horizontal";
        candidate.capabilityResolution.renderer.effectiveTier = "true3d";
        compare(EditorModel.panelValue(session, "layout", ""), "adaptive");
        compare(theme.layoutStyle.layout, "ring");
        compare(theme.capabilityResolution.renderer.effectiveTier,
                "procedural2d");
    }

    // A theme card is drawn in a fixed context: the theme's own renderer and
    // look, at card scale, without the selected panel's angle, rotation, tilt,
    // collapse or radius. The panel a ring platform was last drawn at must not
    // decide how an unrelated theme's card looks.
    function test_themeCardIsDrawnInAFixedContext() {
        const source = snapshot("free-8", 13);
        Object.assign(source.panelValues, {
            layout: "ring", layoutRadius: 300, layoutAngle: 30, layoutScale: 1.5,
            panelRotationMode: "clockwise", presentationMode: "collapsed",
            collapseMechanism: "collapse-radial", bakedTilt: 9,
            scene3DCameraPitch: -35, scene3DCameraYaw: 40,
            scene3DThickness: 2, scene3DIconElevation: 1,
            scene3DKeyLight: 3, scene3DFillLight: 2,
            rendererTier: "baked2.5d", iconSize: 52, spacing: 10
        });
        const session = EditorModel.load(source);
        const resolved = {
            available: true,
            renderer: { requestedTier: "skinned2d", effectiveTier: "skinned2d",
                        fallbackApplied: false, reasonCode: "available" }
        };

        // A horizontal skin: its own tier, none of the ring's state.
        const energy = EditorModel.rendererThemeCandidate(session, {
            id: "energy-frame-cyan",
            panelStyle: { rendererTier: "skinned2d", color: "#44ddea" },
            layoutStyle: { layout: "horizontal", layoutScale: 1.0 },
            capabilityResolution: resolved
        });
        compare(energy.rendererTier, "skinned2d");
        compare(energy.effectiveRendererTier, "skinned2d");
        compare(energy.layout, "horizontal");
        compare(energy.layoutAngle, 0);
        compare(energy.layoutScale, 1);
        compare(energy.panelRotationMode, "none");
        compare(energy.presentationMode, "open");
        compare(energy.collapseMechanism, "open");
        for (const key of ["bakedTilt", "scene3DCameraPitch", "scene3DCameraYaw",
                           "scene3DThickness", "scene3DIconElevation"])
            compare(energy[key], undefined, key + " is the theme's own default");

        // A theme that names no tier in its style takes the tier it resolved
        // with, not the selected panel's, and a ring is drawn at card scale.
        const ring = EditorModel.rendererThemeCandidate(session, {
            id: "holographic-ring",
            panelStyle: { appearance: "futuristic" },
            layoutStyle: { layout: "ring", layoutScale: 1.0 },
            capabilityResolution: {
                available: true,
                renderer: { requestedTier: "procedural2d",
                            effectiveTier: "procedural2d",
                            fallbackApplied: false, reasonCode: "available" }
            }
        });
        compare(ring.rendererTier, "procedural2d");
        compare(ring.effectiveRendererTier, "procedural2d");
        compare(ring.layoutRadius, 110, "the selected panel's radius is not inherited");

        // A platform's own radius is drawn at card scale too; a smaller one
        // is kept.
        const platform = EditorModel.rendererThemeCandidate(session, {
            id: "ring-platform-blue",
            panelStyle: { rendererTier: "baked2.5d" },
            layoutStyle: { layout: "ring", layoutRadius: 300 }
        });
        compare(platform.layoutRadius, 110);
        const small = EditorModel.rendererThemeCandidate(session, {
            id: "small-ring", layoutStyle: { layout: "ring", layoutRadius: 96 }
        });
        compare(small.layoutRadius, 96);

        // Lit as a panel on the desktop is, whatever the panel's own lights
        // and the look's file say, unless the theme's style sets them.
        compare(energy.scene3DKeyLight, 1);
        compare(energy.scene3DFillLight, 0.4);
        compare(EditorModel.rendererThemeCandidate(session, { id: "bright", panelStyle: { scene3DKeyLight: 2 } })
                .scene3DKeyLight, 2);

        // The panel's own draft and the session are untouched.
        compare(EditorModel.panelValue(session, "layoutAngle", 0), 30);
        compare(EditorModel.rendererCandidate(session).layoutRadius, 300);
        compare(EditorModel.rendererCandidate(session).panelRotationMode, "clockwise");
    }

    // An edge panel in 3D is not offered its two lights: the preview lights it
    // as the desktop does all the same, and a panel that has them set by them.
    function test_previewIsLitAsTheDesktop() {
        const plain = EditorModel.rendererCandidate(EditorModel.load(snapshot("bottom", 3)));
        compare(plain.scene3DKeyLight, 1);
        compare(plain.scene3DFillLight, 0.4);
        const source = snapshot("free-8", 4);
        Object.assign(source.panelValues, { scene3DKeyLight: 0, scene3DFillLight: 1.5 });
        const lit = EditorModel.rendererCandidate(EditorModel.load(source));
        compare(lit.scene3DKeyLight, 0);
        compare(lit.scene3DFillLight, 1.5);
    }

    function test_unknownClientKeysCannotEnterTheCandidate() {
        const session = EditorModel.load(snapshot("bottom", 1));
        const protectedAttempt = EditorModel.setPanelValue(session, "screenId", "forged");
        const hiddenAttempt = EditorModel.setPanelValue(session, "surface3D", {
            depth: 12
        });

        verify(protectedAttempt === session);
        verify(hiddenAttempt === session);
        verify(!Object.prototype.hasOwnProperty.call(EditorModel.panelCandidate(session), "screenId"));
        verify(!Object.prototype.hasOwnProperty.call(EditorModel.panelCandidate(session), "surface3D"));
    }

    function test_cancelDiscardsOnlyLocalChanges() {
        let session = EditorModel.load(snapshot("bottom", 2));
        session = EditorModel.setPanelValue(session, "opacity", 0.4);
        session = EditorModel.setGlobalValue(session, "showTooltips", false);
        const cancelled = EditorModel.cancel(session);

        verify(!EditorModel.dirty(cancelled));
        compare(EditorModel.panelValue(cancelled, "opacity", 0), 0.9);
        compare(EditorModel.globalValue(cancelled, "showTooltips", false), true);
        compare(cancelled.revision, 2);
        compare(cancelled.status, "cancelled");
    }

    function test_dirtyPanelSwitchingIsExplicitlyBlocked() {
        let session = EditorModel.load(snapshot("bottom", 3));
        verify(EditorModel.canSwitchPanel(session, "side"));
        session = EditorModel.setPanelValue(session, "visible", false);
        verify(EditorModel.canSwitchPanel(session, "bottom"));
        verify(!EditorModel.canSwitchPanel(session, "side"));
        verify(EditorModel.canSwitchPanel(EditorModel.cancel(session), "side"));
    }

    function test_projectionRefreshesVisibilityWithoutPersistence() {
        let session = EditorModel.load(snapshot("bottom", 5));
        session = EditorModel.setPanelValue(session, "layout", "horizontal");
        const projected = EditorModel.withProjection(session, {
            success: true,
            status: "resolved",
            panelFields: [
                {
                    key: "layout",
                    scope: "panel",
                    control: "combo"
                },
                {
                    key: "layoutRadius",
                    scope: "panel",
                    control: "spin"
                }
            ],
            globalFields: session.globalFields,
            panelValues: {
                layout: "horizontal",
                layoutRadius: 150
            },
            globalValues: session.globalBaseline,
            themes: [],
            themeDefinition: {
                id: "fixture-projected-skin",
                valid: true
            },
            themeProjectionStatus: "ready",
            themeProjectionError: "",
            iconStyles: [
                {
                    id: "metallic-blue",
                    name: "Metallic Blue"
                }
            ],
            iconStyleDefinition: {
                id: "metallic-blue",
                valid: true
            },
            iconStyleProjectionStatus: "ready",
            iconStyleProjectionError: "",
            capabilityResolution: {
                available: true,
                themeId: "procedural"
            }
        });

        verify(EditorModel.dirty(projected));
        compare(projected.panelFields.length, 2);
        compare(projected.panelFields[0].key, "layout");
        compare(EditorModel.panelValue(projected, "layoutRadius", 0), 150);
        verify(!Object.prototype.hasOwnProperty.call(
            EditorModel.transactionPanelCandidate(projected), "layoutRadius"));
        compare(EditorModel.panelCandidate(projected).layout, "horizontal");
        compare(projected.revision, 5);
        compare(projected.themeDefinition.id, "fixture-projected-skin");
        compare(projected.themeProjectionStatus, "ready");
        compare(projected.iconStyleDefinition.id, "metallic-blue");
        compare(projected.iconStyles.length, 1);

        const radiusDraft = EditorModel.setPanelValue(projected, "layoutRadius", 230);
        compare(EditorModel.transactionPanelCandidate(radiusDraft).layoutRadius, 230);
        const hiddenAgain = EditorModel.withProjection(radiusDraft, {
            success: true,
            status: "resolved",
            panelFields: [
                {
                    key: "layout",
                    scope: "panel",
                    control: "combo"
                }
            ],
            globalFields: session.globalFields,
            panelValues: {
                layout: "horizontal"
            },
            globalValues: session.globalBaseline,
            themes: [],
            capabilityResolution: {
                available: true
            }
        });
        verify(!Object.prototype.hasOwnProperty.call(EditorModel.panelCandidate(hiddenAgain), "layoutRadius"));
    }

    // What the backend settles otherwise than the draft has it is shown, not
    // sent, and goes back to the draft's own by itself.
    function test_settledValuesAreShownAndNeverSent() {
        const saved = snapshot("bottom", 5)
        saved.panelValues = Object.assign({}, saved.panelValues, { presentationMode: "open",
            collapseMechanism: "collapse-horizontal", visibilityMode: "auto-hide" })
        const field = function(key) { return { key: key, scope: "panel", control: "combo" } }
        saved.panelFields = [field("presentationMode"), field("collapseMechanism"), field("visibilityMode")]
        const projected = function(session, values) {
            return EditorModel.withProjection(session, { success: true, status: "resolved", panelFields: saved.panelFields,
                globalFields: session.globalFields, panelValues: values, globalValues: session.globalBaseline, themes: [],
                capabilityResolution: { available: true } })
        }
        let session = EditorModel.setPanelValue(EditorModel.load(saved), "presentationMode", "collapsed")
        session = projected(session, { presentationMode: "collapsed", collapseMechanism: "collapse-horizontal",
                                       visibilityMode: "dodge" })
        compare(EditorModel.panelValue(session, "visibilityMode", ""), "dodge")
        compare(EditorModel.panelCandidate(session).visibilityMode, "dodge")
        compare(EditorModel.transactionPanelCandidate(session).visibilityMode, "auto-hide")
        // Open again, the panel hides as it did.
        session = EditorModel.setPanelValue(session, "presentationMode", "open")
        session = projected(session, { presentationMode: "open", collapseMechanism: "collapse-horizontal",
                                       visibilityMode: "auto-hide" })
        compare(EditorModel.panelValue(session, "visibilityMode", ""), "auto-hide")
        verify(!EditorModel.dirty(session))
        // One set by hand is the draft's.
        session = projected(EditorModel.setPanelValue(session, "presentationMode", "collapsed"),
                            { presentationMode: "collapsed", collapseMechanism: "collapse-horizontal", visibilityMode: "dodge" })
        session = EditorModel.setPanelValue(session, "visibilityMode", "always")
        compare(EditorModel.panelValue(session, "visibilityMode", ""), "always")
        // A way of resting the panel is not offered any more is the open one.
        session = projected(session, { visibilityMode: "always" })
        compare(EditorModel.panelValue(session, "presentationMode", ""), "open")
        compare(EditorModel.panelValue(session, "collapseMechanism", ""), "open")
        compare(EditorModel.panelValue(EditorModel.cancel(session), "visibilityMode", ""), "auto-hide")
    }

    function test_failedAndConflictingTransactionsRetainTheDraft() {
        let session = EditorModel.load(snapshot("bottom", 8));
        session = EditorModel.setPanelValue(session, "opacity", 0.61);

        const failed = EditorModel.adoptResult(session, {
            success: false,
            status: "validation-failed",
            errorCode: "capability-unavailable",
            errorMessage: "host-layout-unsupported"
        }, null);
        verify(EditorModel.dirty(failed));
        compare(EditorModel.panelValue(failed, "opacity", 0), 0.61);
        compare(failed.status, "failed");
        compare(failed.errorCode, "capability-unavailable");

        const conflict = EditorModel.adoptResult(session, {
            success: false,
            status: "revision-conflict",
            errorCode: "stale-revision"
        }, null);
        verify(EditorModel.dirty(conflict));
        compare(conflict.status, "conflict");
        compare(conflict.revision, 8);
    }

    function test_successReloadsTheActualServerRevision() {
        let session = EditorModel.load(snapshot("bottom", 9));
        session = EditorModel.setPanelValue(session, "opacity", 0.37);
        const refreshed = snapshot("bottom", 10);
        refreshed.panelValues.opacity = 0.37;

        const adopted = EditorModel.adoptResult(session, {
            success: true,
            status: "succeeded",
            revision: 10
        }, refreshed);
        verify(adopted.loaded);
        verify(!EditorModel.dirty(adopted));
        compare(adopted.revision, 10);
        compare(EditorModel.panelValue(adopted, "opacity", 0), 0.37);
        compare(adopted.status, "loaded");
    }

    function test_serverThemeValuesStageOnlyExistingEditorKeys() {
        let session = EditorModel.load(snapshot("bottom", 6));
        session = EditorModel.stagePanelValues(session, {
            opacity: 0.72,
            layout: "horizontal",
            builtIn: false,
            surface3D: {
                depth: 10
            }
        });

        verify(EditorModel.dirty(session));
        compare(EditorModel.panelCandidate(session).opacity, 0.72);
        compare(EditorModel.panelCandidate(session).layout, "horizontal");
        verify(!Object.prototype.hasOwnProperty.call(EditorModel.panelCandidate(session), "builtIn"));
        verify(!Object.prototype.hasOwnProperty.call(EditorModel.panelCandidate(session), "surface3D"));
    }

    function test_dynamicGlowFieldFollowsServerCapabilityProjection() {
        let source = snapshot("bottom", 11)
        source.panelValues.glowIntensity = 1
        source.panelFields.push({
            key: "glowIntensity",
            scope: "panel",
            control: "slider",
            capability: "dynamic-glow"
        })
        let session = EditorModel.load(source)
        session = EditorModel.setPanelValue(session, "glowIntensity", 1.6)
        compare(EditorModel.panelCandidate(session).glowIntensity, 1.6)

        const projected = EditorModel.withProjection(session, {
            success: true,
            status: "resolved",
            panelFields: source.panelFields.filter(function(field) {
                return field.key !== "glowIntensity"
            }),
            globalFields: session.globalFields,
            panelValues: {
                visible: true,
                opacity: 0.9,
                layout: "adaptive"
            },
            globalValues: session.globalBaseline,
            themes: [],
            capabilityResolution: { available: true }
        })
        verify(!Object.prototype.hasOwnProperty.call(
            EditorModel.panelCandidate(projected), "glowIntensity"))
    }

    function presetCard(compatibility, definition) {
        const card = { id: "fixture", compatibility: compatibility };
        if (definition !== undefined)
            card.preview = { panelDefinition: definition, previewMode: "horizontal" };
        return card;
    }

    function test_presetCardStateSeparatesReadyFallbackAndIncompatible() {
        const definition = { layout: "ring", iconAnimation: "glow" };
        compare(EditorModel.presetState(presetCard(
            { available: true, fallbackApplied: false }, definition)), "ready");
        compare(EditorModel.presetState(presetCard(
            { available: true, fallbackApplied: true }, definition)), "fallback");
        compare(EditorModel.presetState(presetCard(
            { available: false, fallbackApplied: false }, definition)), "incompatible");
        // A preset that is declared usable but has nothing to draw is never
        // offered as usable.
        compare(EditorModel.presetState(presetCard(
            { available: true, fallbackApplied: false })), "incompatible");
        compare(EditorModel.presetState(presetCard(
            { available: true, fallbackApplied: false }, {})), "incompatible");
        // Only an explicit true counts; a missing or malformed answer is not
        // read as compatible.
        compare(EditorModel.presetState(presetCard({ available: "yes" }, definition)),
            "incompatible");
        compare(EditorModel.presetState(presetCard(undefined, definition)), "incompatible");
        compare(EditorModel.presetState(null), "incompatible");
        compare(EditorModel.presetState({}), "incompatible");
    }

    function test_presetRendererCandidateKeepsTheLookAndCanStopMotion() {
        const definition = {
            layout: "ring",
            iconAnimation: "slow-y-turn",
            animationTrigger: "idle",
            reducedMotion: false,
            iconStyleDefinition: { resolvedStyleId: "dark-orb" },
            animationProfiles: [{ id: "slow-y-turn" }]
        };
        const card = presetCard({ available: true }, definition);

        // The live record is the preset's own, untouched.
        const live = EditorModel.presetRendererCandidate(card, false);
        compare(JSON.stringify(live), JSON.stringify(definition));

        // A still record changes one thing only, and never the card's data.
        const still = EditorModel.presetRendererCandidate(card, true);
        compare(still.reducedMotion, true);
        compare(still.layout, "ring");
        compare(still.iconAnimation, "slow-y-turn");
        compare(still.animationTrigger, "idle");
        compare(still.iconStyleDefinition.resolvedStyleId, "dark-orb");
        compare(still.animationProfiles.length, 1);
        compare(Object.keys(still).length, Object.keys(definition).length);
        compare(card.preview.panelDefinition.reducedMotion, false);
        compare(definition.reducedMotion, false);

        // Nothing to draw is an empty record, not an error.
        compare(JSON.stringify(EditorModel.presetRendererCandidate(
            presetCard({ available: false }), true)), "{}");
        compare(JSON.stringify(EditorModel.presetRendererCandidate(null, false)), "{}");
        compare(JSON.stringify(EditorModel.presetRendererCandidate(
            { preview: { panelDefinition: "not-a-record" } }, false)), "{}");
    }

    // A preset record from the backend carries native lists, which are not
    // JavaScript arrays. The shared preview copies only real arrays as lists,
    // so the model must hand it arrays or a list becomes a keyed object.
    // Panel Studio lays live status readings over its preview's status
    // pills: only status entries change, and what it is given is not.
    function test_statusReadingsLieOverStatusEntriesOnly() {
        const readings = EditorModel.statusReadings([
            { appId: "status:cpu", isStatus: true, statusText: "12%", statusAvailable: true,
              displayName: "CPU: 12%" },
            { appId: "org.kde.dolphin.desktop", displayName: "Dolphin" }
        ])
        compare(Object.keys(readings), ["status:cpu"])
        compare(readings["status:cpu"].displayName, "CPU: 12%")
        const entries = [
            { appId: "status:cpu", isStatus: true, statusText: "", statusAvailable: true, displayName: "CPU" },
            { appId: "status:gpu", isStatus: true, statusText: "", statusAvailable: false, displayName: "GPU" },
            { appId: "org.kde.dolphin.desktop", displayName: "Dolphin" }
        ]
        const before = JSON.stringify(entries)
        const shown = EditorModel.withStatusReadings(entries, readings)
        compare(shown[0].statusText, "12%")
        compare(shown[0].statusAvailable, true)
        compare(shown[0].displayName, "CPU", "the name stays the entry's")
        verify(shown[1] === entries[1], "a status entry without a reading as it was")
        verify(shown[2] === entries[2], "other entries as they were")
        compare(JSON.stringify(entries), before, "what it was given is not changed")
        compare(EditorModel.withStatusReadings(undefined, readings).length, 0)
    }

    function test_presetRecordsReachTheRendererAsPlainArrays() {
        verify(!Array.isArray(nativeSequences.tiers));
        const card = presetCard({ available: true }, {
            layout: "horizontal",
            segments: nativeSequences.tiers,
            capabilityResolution: { renderer: { tiers: nativeSequences.tiers } }
        });
        card.preview.themeDefinition = {
            id: "fixture-theme",
            capabilities: { rendererTiers: nativeSequences.tiers },
            scene3DResources: { mesh: { positions: [nativeSequences.position] } }
        };

        const still = EditorModel.presetRendererCandidate(card, true);
        verify(Array.isArray(still.segments));
        compare(still.segments, ["true3d", "procedural2d"]);
        verify(Array.isArray(still.capabilityResolution.renderer.tiers));
        const live = EditorModel.presetRendererCandidate(card, false);
        verify(Array.isArray(live.segments));
        compare(live.segments.some(function(tier) { return tier === "true3d"; }), true);

        const theme = EditorModel.presetPreviewTheme(card);
        compare(theme.id, "fixture-theme");
        verify(Array.isArray(theme.capabilities.rendererTiers));
        verify(Array.isArray(theme.scene3DResources.mesh.positions[0]));
        compare(theme.scene3DResources.mesh.positions[0], [1, 2, 3]);

        // A preset with no theme is drawn on the procedural surface.
        compare(JSON.stringify(EditorModel.presetPreviewTheme(
            presetCard({ available: true }, {}))), "{}");
        compare(JSON.stringify(EditorModel.presetPreviewTheme(null)), "{}");
        compare(JSON.stringify(EditorModel.presetPreviewTheme(
            { preview: { themeDefinition: "not-a-record" } })), "{}");
    }

    // An Edge chosen between a top or bottom edge and a side edge turns the
    // draft's width and height at once, so a thickness set before the move
    // stays the thickness and the Size page shows the sizes Apply saves.
    function test_edgeMovedAcrossTurnsWidthAndHeight() {
        const source = snapshot("top", 3)
        source.panelValues = Object.assign(source.panelValues,
                                           { edge: "top", width: 720, height: 76, dynamic: true })
        const session = EditorModel.load(source)
        const left = EditorModel.setPanelEdge(session, "left")
        compare(EditorModel.panelValue(left, "edge", ""), "left")
        compare(EditorModel.panelValue(left, "width", 0), 76)
        compare(EditorModel.panelValue(left, "height", 0), 720)
        compare(EditorModel.transactionPanelCandidate(left).width, 76)
        const right = EditorModel.setPanelEdge(left, "right")
        compare(EditorModel.panelValue(right, "width", 0), 76)
        compare(EditorModel.panelValue(right, "height", 0), 720)
        verify(!EditorModel.dirty(EditorModel.setPanelEdge(right, "top")), "back where it was: nothing to apply")
        const thicker = EditorModel.setPanelEdge(EditorModel.setPanelValue(session, "height", 96), "left")
        compare(EditorModel.panelValue(thicker, "width", 0), 96)
        compare(EditorModel.panelValue(thicker, "height", 0), 720)
        // Without both sizes in the draft, the backend turns them as it saves.
        const partial = snapshot("top", 1)
        partial.panelValues = Object.assign(partial.panelValues, { edge: "top", width: 720 })
        const noHeight = EditorModel.setPanelEdge(EditorModel.load(partial), "left")
        compare(EditorModel.panelValue(noHeight, "edge", ""), "left")
        compare(EditorModel.panelValue(noHeight, "width", 0), 720)
        compare(EditorModel.panelValue(noHeight, "height", -1), -1)
        // A side panel saved thicker than it is long (moved before sizes
        // turned) keeps its sizes when moved back: they fit the top edge.
        const broken = snapshot("top", 4)
        broken.panelValues = Object.assign(broken.panelValues, { edge: "left", width: 720, height: 76 })
        const healed = EditorModel.setPanelEdge(EditorModel.load(broken), "top")
        compare(EditorModel.panelValue(healed, "edge", ""), "top")
        compare(EditorModel.panelValue(healed, "width", 0), 720)
        compare(EditorModel.panelValue(healed, "height", 0), 76)
        verify(EditorModel.sizesNeverTurned("left", 720, 76))
        verify(EditorModel.sizesNeverTurned("top", 76, 420))
        verify(!EditorModel.sizesNeverTurned("left", 76, 720))
        verify(!EditorModel.sizesNeverTurned("left", 240, 60))
        // An Edge change a newer saved one replaced takes its turned sizes
        // along: the sizes fit the edge the panel is on.
        const newer = snapshot("top", 5)
        newer.panelValues = Object.assign(newer.panelValues, { edge: "bottom", width: 720, height: 76, dynamic: true })
        const rebased = EditorModel.rebase(left, newer)
        compare(EditorModel.panelValue(rebased, "edge", ""), "bottom")
        compare(EditorModel.panelValue(rebased, "width", 0), 720)
        compare(EditorModel.panelValue(rebased, "height", 0), 76)
        verify(!EditorModel.dirty(rebased))
        // A size changed outside while the Edge change waits is turned too;
        // the size it left alone stays as drafted, typed here or not.
        const outside = function(draft, width, height) {
            const source = snapshot("top", 5)
            source.panelValues = Object.assign(source.panelValues,
                                               { edge: "top", width: width, height: height, dynamic: true })
            const kept = EditorModel.rebase(draft, source)
            compare(EditorModel.panelValue(kept, "edge", ""), "left")
            return [EditorModel.panelValue(kept, "width", 0), EditorModel.panelValue(kept, "height", 0)].join("x")
        }
        compare(outside(left, 720, 90), "90x720")
        compare(outside(left, 900, 76), "76x900")
        compare(outside(left, 900, 90), "90x900")
        compare(outside(left, 720, 76), "76x720")
        compare(outside(EditorModel.setPanelValue(left, "height", 640), 720, 90), "90x640")
        compare(outside(EditorModel.setPanelValue(left, "width", 60), 900, 76), "60x900")
        verify(EditorModel.edgeTurnsAcross("bottom", "right"))
        verify(!EditorModel.edgeTurnsAcross("free", "left"))
        verify(!EditorModel.edgeTurnsAcross("top", "bottom"))
    }

    // The angles a panel is seen from are its look's: the draft sends none the
    // user did not set, and shows those of the look tried on.
    function test_viewFollowsTheLookUntilItIsSet() {
        const angles = { scene3DCameraPitch: 40, scene3DCameraYaw: 12, scene3DFieldOfView: 30, bakedTilt: 6 }
        const source = snapshot("free-1", 3)
        source.panelValues = Object.assign(source.panelValues, angles, { panelThemeId: "own-look" })
        for (const key of Object.keys(angles))
            source.panelFields.push({ key: key, scope: "panel", control: "slider" })
        const seen = { scene3DCameraPitch: 25, scene3DCameraYaw: 0, scene3DFieldOfView: 40, bakedTilt: 0 }
        const answered = session => EditorModel.withProjection(session, {
            success: true, status: "resolved", panelFields: session.panelFields, globalFields: session.globalFields,
            panelValues: Object.assign(EditorModel.panelCandidate(session), seen, session.panelChanges),
            globalValues: session.globalBaseline })
        const sent = session => EditorModel.transactionPanelCandidate(session)
        const other = answered(EditorModel.setPanelValue(EditorModel.load(source), "opacity", 0.4))
        compare(sent(other).opacity, 0.4)
        for (const key of Object.keys(angles)) {
            verify(!(key in sent(other)), key)
            compare(EditorModel.panelValue(other, key, -1), seen[key], key)
            compare(EditorModel.panelValue(EditorModel.cancel(other), key, -1), angles[key], key)
        }
        const turned = answered(EditorModel.setPanelValue(other, "scene3DCameraYaw", 90))
        compare(sent(turned).scene3DCameraYaw, 90)
        compare(EditorModel.panelValue(turned, "scene3DCameraYaw", -1), 90)
        verify(!("scene3DCameraPitch" in sent(turned)))
        // Beside another look the angle the panel had can be chosen as any
        // other, also passed on the way there; with the saved look again there
        // is nothing to set.
        const look = answered(EditorModel.setPanelValue(EditorModel.load(source), "panelThemeId", "other-look"))
        compare(EditorModel.panelValue(look, "scene3DCameraPitch", -1), 25)
        const near = answered(EditorModel.setPanelValue(look, "scene3DCameraPitch", 39))
        for (const from of [look, near]) {
            const chosen = answered(EditorModel.setPanelValue(from, "scene3DCameraPitch", 40))
            compare(EditorModel.panelValue(chosen, "scene3DCameraPitch", -1), 40)
            compare(sent(chosen).scene3DCameraPitch, 40)
            verify(!("scene3DCameraYaw" in sent(chosen)))
            const again = EditorModel.rebase(chosen, Object.assign({}, source, { revision: 4 }))
            compare(sent(again).scene3DCameraPitch, 40)
            verify(!("scene3DCameraPitch" in sent(EditorModel.dropPanelChange(chosen, "scene3DCameraPitch"))))
            verify(!EditorModel.dirty(EditorModel.setPanelValue(chosen, "panelThemeId", "own-look")))
        }
        // One the new look has too is no choice.
        const same = Object.assign({}, look, { panelFields: look.panelFields.map(field =>
            field.key === "bakedTilt" ? Object.assign({}, field, { defaultValue: 6 }) : field) })
        verify(!("bakedTilt" in sent(EditorModel.setPanelValue(EditorModel.setPanelValue(same, "bakedTilt", 9), "bakedTilt", 6))))
    }

    // An edge panel's icons follow its thickness: the draft sends no icon
    // size the user did not set, and shows the one the backend answers with.
    function test_iconsFollowTheThicknessUntilTheirSizeIsSet() {
        const source = snapshot("bottom", 3)
        source.panelValues = Object.assign(source.panelValues, { edge: "bottom", width: 720, height: 76, iconSize: 52 })
        source.panelFields.push({ key: "height", scope: "panel", control: "spin" },
                                { key: "iconSize", scope: "panel", control: "slider" })
        const answered = (session, iconSize) => EditorModel.withProjection(session, {
            success: true, status: "resolved", panelFields: session.panelFields, globalFields: session.globalFields,
            panelValues: Object.assign(EditorModel.panelCandidate(session), { iconSize: iconSize }),
            globalValues: session.globalBaseline
        })
        const sent = session => EditorModel.transactionPanelCandidate(session).iconSize
        const saved = EditorModel.load(source)
        compare(sent(saved), undefined)
        const thick = answered(EditorModel.setPanelValue(saved, "height", 120), 96)
        compare(EditorModel.panelValue(thick, "iconSize", 0), 96)
        compare(EditorModel.rendererCandidate(thick).iconSize, 96)
        compare(sent(thick), undefined)
        compare(EditorModel.transactionPanelCandidate(thick).height, 120)

        // Dropped, or the thickness set back: the saved size again.
        compare(EditorModel.panelValue(EditorModel.cancel(thick), "iconSize", 0), 52)
        const back = answered(EditorModel.setPanelValue(thick, "height", 76), 52)
        compare(EditorModel.panelValue(back, "iconSize", 0), 52)
        verify(!EditorModel.dirty(back))

        // A size the user sets is sent and stays, the saved one too.
        const own = answered(EditorModel.setPanelValue(thick, "iconSize", 60), 60)
        compare(sent(own), 60)
        compare(EditorModel.panelValue(own, "iconSize", 0), 60)
        const kept = answered(EditorModel.setPanelValue(thick, "iconSize", 52), 52)
        compare(sent(kept), 52)
        compare(EditorModel.panelValue(kept, "iconSize", 0), 52)
        verify(!EditorModel.dirty(EditorModel.setPanelValue(kept, "height", 76)))

        // Also when the panel's settings change outside meanwhile, whichever
        // of the two was changed first.
        const newer = Object.assign({}, source, { revision: 4,
            panelValues: Object.assign({}, source.panelValues, { opacity: 0.4 }) })
        let draft = EditorModel.setPanelValue(saved, "iconSize", 60)
        draft = EditorModel.setPanelValue(draft, "height", 100)
        draft = EditorModel.setPanelValue(draft, "iconSize", 52)
        for (const session of [draft, kept]) {
            const rebased = EditorModel.rebase(session, newer)
            compare(EditorModel.panelValue(rebased, "opacity", 0), 0.4)
            compare(EditorModel.panelValue(rebased, "height", 0), session === draft ? 100 : 120)
            compare(sent(rebased), 52)
        }
        // An outside change of the thickness leaves nothing to keep it for.
        const thinner = Object.assign({}, source, { revision: 4,
            panelValues: Object.assign({}, source.panelValues, { height: 60 }) })
        verify(!EditorModel.dirty(EditorModel.rebase(draft, thinner)))
        // Nor does an outside change of the edge that takes the turned sizes
        // along; an icon size of its own stays.
        const moved = Object.assign({}, source, { revision: 4,
            panelValues: Object.assign({}, source.panelValues, { edge: "top" }) })
        const turned = EditorModel.setPanelEdge(saved, "left")
        verify(!EditorModel.dirty(EditorModel.rebase(EditorModel.setPanelValue(turned, "iconSize", 52), moved)))
        compare(sent(EditorModel.rebase(EditorModel.setPanelValue(turned, "iconSize", 60), moved)), 60)
    }
}
