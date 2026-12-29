#!/usr/bin/env python3

import pathlib
import sys

def instrument_preset_stage(stage):
    """Capture only the disposable lifecycle session's actual applet scene."""
    import json, os
    stage = pathlib.Path(stage).resolve(strict=True)
    assert stage.name == "stage" and stage.parent.parent == pathlib.Path("/tmp")
    assert stage.parent.name.startswith("archdock-plasma-lifecycle.")
    assert stage.stat().st_uid == os.getuid()
    logs = stage.parent / "logs"
    path = stage / "share/plasma/plasmoids/org.archdock.dock/contents/ui/main.qml"
    source = path.read_text()
    anchor = "id: panelScene"
    assert source.count(anchor) == 1
    observer = r'''
                // ADREP-TASK-005: observer only; actions use public D-Bus.
                Timer {
                    interval: 100; running: true; repeat: true
                    property string pending: ""
                    property string captured: ""
                    property int stableTicks: 0
                    onTriggered: {
                        if (!representation.authoritativeHost) return;
                        const xhr = new XMLHttpRequest();
                        xhr.open("GET", "file://" + LOGS + "/preset-capture-request.json", false);
                        xhr.send();
                        if (xhr.status !== 0 && xhr.status !== 200) return;
                        let request;
                        try { request = JSON.parse(xhr.responseText); } catch (error) { return; }
                        if (request.panel !== root.panelId || request.label === captured) return;
                        if (root.configuration.iconStyle !== request.style
                            || Boolean(root.configuration.iconPedestalEnabled) !== request.pedestal
                            || Number(root.configuration.animationSpeed) !== request.speed
                            || presentationController.transitionState !== "idle") return;
                        if (pending !== request.label) { pending = request.label; stableTicks = 0; }
                        if (++stableTicks < 4) return;
                        captured = request.label;
                        const receipt = {saved: false, panel: root.panelId, label: request.label,
                            style: request.style, pedestal: request.pedestal, speed: request.speed,
                            entries: panelScene.entryCount, authoritative: representation.authoritativeHost,
                            width: panelScene.width, height: panelScene.height,
                            tier: panelScene.effectiveRendererTier, at: Date.now()};
                        panelScene.grabToImage(result => {
                            receipt.saved = result.saveToFile(LOGS + "/" + request.label + ".png");
                            console.warn("ArchDockPresetCapture " + JSON.stringify(receipt));
                        });
                    }
                }
'''.replace("LOGS", json.dumps(str(logs)))
    path.write_text(source.replace(anchor, anchor + observer))


def instrument_interaction_stage(stage):
    """Observe the disposable applet's actual geometry, without changing input.

    Production and the ordinary import smoke stay uninstrumented. These timers
    only report existing items; all actions enter through KWin's EIS devices.
    """
    import os

    stage = pathlib.Path(stage).resolve(strict=True)
    assert stage.name == "stage" and stage.parent.parent == pathlib.Path("/tmp")
    assert stage.parent.name.startswith("archdock-rendering-import.")
    assert stage.stat().st_uid == os.getuid()
    ui = stage / "share/plasma/plasmoids/org.archdock.dock/contents/ui"
    if os.environ.get("ARCHDOCK_SCROLL_TRACE") == "1":
        paths = list(stage.rglob("ScrollInput.qml"))
        assert len(paths) == 1, paths
        path = paths[0]
        source = path.read_text()
        anchor = "function dispatchWheel(event, discrete) {"
        assert source.count(anchor) == 1
        source = source.replace(anchor, anchor + '''
        console.warn("ArchDockScrollTrace " + JSON.stringify({angle: event.angleDelta,
            pixels: event.pixelDelta, phase: event.phase, discrete: discrete,
            device: event.device ? {type: event.device.type,
                pointerType: event.device.pointerType, name: event.device.name} : null,
            verticalPixelScale: verticalPixelScale, verticalNotch: verticalNotch,
            sensitivity: sensitivity, before: flickables.map(view => view.contentY)}))
''')
        path.write_text(source)

    def insert(file, anchor, addition):
        path = ui / file
        source = path.read_text()
        assert source.count(anchor) == 1, (file, anchor)
        path.write_text(source.replace(anchor, anchor + addition))

    insert("main.qml", "id: windowPreview", "\n                observedPanelId: root.panelId\n                observedActive: representation.authoritativeHost")
    insert("main.qml", "id: folderExpansion", "\n                observedPanelId: root.panelId\n                observedActive: representation.authoritativeHost")
    # Wheel events the scene did not take reach the representation: record
    # where, and what the scene said about that point at that moment.
    insert("main.qml", "id: representation", '''
            WheelHandler {
                target: null
                onWheel: function(event) {
                    const local = representation.mapToItem(panelScene, event.x, event.y)
                    const mask = panelScene.containmentMask
                    console.warn("ArchDockInteraction " + JSON.stringify({kind: "missedWheel", panel: root.panelId,
                        at: Date.now(), point: [local.x, local.y], available: panelScene.wheelRotationAvailable,
                        maskContains: mask ? mask.contains(local) : null,
                        sceneContains: panelScene.containsInputPoint(local),
                        popupOpen: Boolean(root.sceneRuntimeState.popupOpen)}))
                    event.accepted = false
                }
            }
''')
    insert("main.qml", "id: folderTrack", "\n                observedPanelId: root.panelId\n                observedActive: representation.authoritativeHost")
    insert("main.qml", "function publishPresentationState() {", '''
        console.warn("ArchDockInteraction " + JSON.stringify({kind: "presentation", panel: root.panelId,
            at: Date.now(), state: root.reportedPresentation, hostConcealed: root.hostConcealed}));
''')
    insert("main.qml", "const accepted = dropBackend.addUrls(panelId, ownsEntries, values);", '''
        console.warn("ArchDockInteraction " + JSON.stringify({kind: "drop-result", panel: root.panelId,
            accepted: accepted, error: dropBackend.lastError, urls: values, at: Date.now()}));
''')
    insert("main.qml", "function publishHostConcealed() {", '''
                console.warn("ArchDockInteraction " + JSON.stringify({kind: "host-change", panel: root.panelId,
                    at: Date.now(), authoritative: authoritativeHost, concealed: hostConcealed,
                    itemVisible: visible, itemOpacity: opacity, windowVisible: Window.window ? Window.window.visible : null,
                    windowVisibility: Window.visibility, state: root.reportedPresentation}));
''')
    import json
    # Where a free panel stands on the screen as it reports itself.
    insert("main.qml", "movingItself = false\n                root.commandedMove = false", '''
                console.warn("ArchDockInteraction " + JSON.stringify({kind: "areaReport", panel: root.panelId,
                    place: (() => { const p = root.mapToItem(null, 0, 0); return [p.x, p.y]; })()}));
''')
    insert("main.qml", "id: panelScene", '''
                QtObject {
                    id: rowFitWatch
                    // How much smaller than set the row is drawn to fit its
                    // panel, and each time frames showed it smaller for a
                    // while: when it ended, how long it lasted, how small.
                    readonly property real rowFit: Number(panelScene.edgeLengthFit)
                    property real rowFitSmallest: 1
                    property double rowFitSince: 0
                    property var rowFitDips: []
                    function frameDrawn() {
                        if (rowFit < 1) {
                            if (rowFitSince === 0) rowFitSince = Date.now()
                            rowFitSmallest = Math.min(rowFitSmallest, rowFit)
                        } else if (rowFitSince > 0) {
                            rowFitDips = rowFitDips.concat([[Date.now(), Date.now() - rowFitSince, rowFitSmallest]]).slice(-8)
                            rowFitSince = 0
                            rowFitSmallest = 1
                        }
                    }
                }
                Connections {
                    target: panelScene.Window.window
                    function onAfterAnimating() { rowFitWatch.frameDrawn() }
                }
                Timer {
                    interval: 150; running: true; repeat: true
                    property var lastConfiguration: null
                    property int configurationSerial: 0
                    // Every arrival at a state is drawn once, even when the
                    // configuration did not change on the way.
                    property string lastSurfaceState: ""
                    property int stateSerial: 0
                    property string captured: ""
                    // A state is drawn once it has held for a few ticks, so a
                    // threaded canvas or a 3D frame has painted it.
                    property string pending: ""
                    property int pendingTicks: 0
                    onTriggered: {
                        if (!representation.authoritativeHost) return;
                        if (configurationRecord.source !== lastConfiguration) {
                            lastConfiguration = configurationRecord.source;
                            ++configurationSerial;
                        }
                        if (presentationController.surfaceState !== lastSurfaceState) {
                            lastSurfaceState = presentationController.surfaceState;
                            ++stateSerial;
                        }
                        if (presentationController.transitionState !== "idle") return;
                        const key = [root.panelId, panelScene.effectiveRendererTier,
                            presentationController.surfaceState, configurationSerial, stateSerial].join("~");
                        if (key === captured) return;
                        if (key !== pending) {
                            pending = key;
                            pendingTicks = 0;
                            return;
                        }
                        if (++pendingTicks < 3) return;
                        captured = key;
                        const path = ''' + json.dumps(str(stage.parent / 'logs')) + ''' + "/panel-"
                            + key.replace(/[^A-Za-z0-9~.-]/g, "_") + ".png";
                        const state = presentationController.surfaceState;
                        const tier = panelScene.effectiveRendererTier;
                        panelScene.grabToImage(result => {
                            const saved = result.saveToFile(path);
                            console.warn("ArchDockInteraction " + JSON.stringify({kind: "panelCapture",
                                panel: root.panelId, key: key, state: state, tier: tier, path: path,
                                entries: panelScene.entryCount, saved: saved, at: Date.now()}));
                        });
                    }
                }
''')
    insert("main.qml", "id: panelScene", '''
                // How often the dock has left the see-through window for its
                // panel: a panel Plasma moves is put back at once, so the
                // moment it is drawn in itself may be shorter than a sample.
                property int observedInside: 0
                Connections {
                    target: overflowHost
                    function onHostingChanged() { if (!overflowHost.hosting) ++panelScene.observedInside; }
                }
                Timer {
                    interval: 100; running: true; repeat: true
                    property int sample: 0
                    onTriggered: {
                        if (!representation.authoritativeHost) return;
                        const host = panelScene.Window.window;
                        // A point on the drawn surface that is not over an icon, and
                        // the scene centre: where a wheel must and must not act.
                        const surfaceProbe = (() => {
                            const mesh = panelScene.effectiveRendererTier === "true3d"
                                ? panelScene.activeSurfaceRenderer : null;
                            const track = panelScene.activeTrackMetrics;
                            const middle = track && track.center ? Qt.point(track.center.x, track.center.y)
                                : Qt.point(panelScene.width / 2, panelScene.height / 2);
                            // A tilted platform's hole is shallow, so the hit margins of the icons
                            // above and below reach its centre. Look along the middle of the hole.
                            const reach = track ? Number(track.radiusX) : Number(panelScene.layoutGeometry.radius);
                            const result = {surface: null, interior: null};
                            for (let step = 0; step <= 6 && !result.interior; ++step) {
                                for (const side of step === 0 ? [0] : [1, -1]) {
                                    const p = Qt.point(middle.x + side * step * reach * 0.1, middle.y);
                                    if (panelScene.containsInputPoint(p)) continue;
                                    const mapped = panelScene.mapToItem(null, p.x, p.y);
                                    result.interior = [mapped.x, mapped.y];
                                    break;
                                }
                            }
                            if (!panelScene.wheelRotationAvailable) return result;
                            const rects = panelScene.entryRects;
                            const overEntry = p => rects.some(r => p.x >= r.x - 24 && p.x <= r.x + r.width + 24
                                && p.y >= r.y - 24 && p.y <= r.y + r.height + 24);
                            for (let degrees = 5; degrees < 360 && !result.surface; degrees += 10) {
                                const turn = degrees * Math.PI / 180;
                                let p;
                                if (mesh && mesh.projectScenePoint) {
                                    // In the panel's own coordinates: the view is drawn past the
                                    // panel's box by margins (PanelScene3D.drawnBounds).
                                    const radius = Number(mesh.entryTrackRadius || mesh.platformScale * 0.84);
                                    const v = mesh.projectScenePoint(Qt.vector3d(
                                        radius * Math.cos(turn), radius * Math.sin(turn), mesh.platformTop));
                                    p = Qt.point(v.x, v.y);
                                } else if (track) {
                                    p = Qt.point(track.center.x + track.radiusX * Math.cos(turn),
                                        track.center.y + track.radiusY * Math.sin(turn));
                                } else {
                                    p = Qt.point(middle.x + reach * Math.cos(turn), middle.y + reach * Math.sin(turn));
                                }
                                if (overEntry(p) || !panelScene.containsInputPoint(p)) continue;
                                const mapped = panelScene.mapToItem(null, p.x, p.y);
                                result.surface = [mapped.x, mapped.y];
                            }
                            return result;
                        })();
                        const sceneCentre = (() => {
                            const mesh = panelScene.effectiveRendererTier === "true3d"
                                ? panelScene.activeSurfaceRenderer : null;
                            const track = panelScene.activeTrackMetrics;
                            let p = track && track.center ? Qt.point(track.center.x, track.center.y)
                                : Qt.point(panelScene.width / 2, panelScene.height / 2);
                            if (mesh && mesh.projectScenePoint) {
                                const v = mesh.projectScenePoint(Qt.vector3d(0, 0, mesh.platformTop));
                                p = Qt.point(v.x, v.y);
                            }
                            const mapped = panelScene.mapToItem(null, p.x, p.y);
                            return [mapped.x, mapped.y];
                        })();
                        console.warn("ArchDockInteraction " + JSON.stringify({kind: "host", panel: root.panelId,
                            surfacePoint: surfaceProbe.surface, interiorPoint: surfaceProbe.interior,
                            sceneOrigin: (() => { const p = panelScene.mapToItem(null, 0, 0);
                                return [p.x, p.y]; })(),
                            center: sceneCentre,
                            inputRegion: panelScene.activeInputRegionKind,
                            widgetArea: [root.availableScreenRect.x, root.availableScreenRect.y],
                            profile: String((root.configuration.presentationProfile || {}).id || ""),
                            at: Date.now(), itemVisible: representation.visible, itemOpacity: representation.opacity,
                            windowVisible: host.visible, windowVisibility: panelScene.Window.visibility,
                            nativeState: root.nativeHostState,
                            nativeBounds: root.nativeHostBounds,
                            rect: [host.x, host.y, host.width, host.height], concealed: representation.hostConcealed,
                            overflowHosting: overflowHost.hosting,
                            overflowEdge: String(overflowHost.edge),
                            // Where the dock is drawn, stands and all, in its
                            // window: left, top, right, bottom, then the
                            // window's width and height.
                            drawnInWindow: (() => { const d = panelScene.drawnBounds;
                                const a = panelScene.mapToItem(null, d.x, d.y);
                                const b = panelScene.mapToItem(null, d.x + d.width, d.y + d.height);
                                const w = panelScene.Window.window;
                                return w ? [a.x, a.y, b.x, b.y, w.width, w.height] : null; })(),
                            insideCount: panelScene.observedInside,
                            panelThickness: root.panelCrossSize,
                            cell: root.baseCellSize, swell: root.motionScaleHeadroom, hop: root.motionHeadroom,
                            overflowReach: overflowHost.reach,
                            glowFade: panelScene.edgeGlowFade !== null && panelScene.edgeGlowFade !== undefined,
                            panelGlows: panelScene.panelGlows, segmented: panelScene.segmentedScene,
                            edgeBand: panelScene.edgePanelBand,
                            fillsPanel: root.fillsPlasmaPanel, panelLength: panelScene.panelLength,
                            // The length the dock takes from its place in the
                            // panel as that place is now (panelLength follows
                            // it on the next event).
                            settledAlong: Math.max(0, (root.vertical ? representation.height
                                                                     : representation.width)
                                                      - panelScene.madeDecorationAlong),
                            panelType: String(root.panelType || ""),
                            dropSwitchHeld: Boolean(root.heldDropSwitch
                                && root.heldDropSwitch.appletRequestsInhibitDnD === true),
                            panelDropsOff: (() => { const held = DockWindowPolicy.panelDropSwitch(root);
                                return held ? held.appletRequestsInhibitDnD === true : null; })(),
                            panelSettingsOpen: root.plasmaPanel !== null && root.plasmaPanel.userConfiguring === true,
                            plasmaEditMode: root.plasmaEditMode === true,
                            holdsShown: root.holdsPlasmaPanelShown === true,
                            sceneAlong: root.vertical ? panelScene.height : panelScene.width,
                            rowFit: rowFitWatch.rowFit, rowFitDips: rowFitWatch.rowFitDips,
                            // The dock's whole look at full size, and what
                            // it asks its panel for along the edge.
                            lookLength: panelScene.edgeLookLength, lengthAsked: representation.lengthAsked, growsNow: representation.growsNow, entryCount: panelScene.entryCount,
                            // Where the row's icons begin and end along the
                            // scene.
                            iconEnds: (() => {
                                let from = Infinity, to = -Infinity;
                                for (let i = 0; i < panelScene.entryCount; ++i) {
                                    const b = panelScene.entryGeometryAt(i).entryBounds;
                                    from = Math.min(from, root.vertical ? b.y : b.x);
                                    to = Math.max(to, root.vertical ? b.y + b.height : b.x + b.width);
                                }
                                return panelScene.entryCount > 0 ? [from, to] : null; })(),
                            lookShown: Boolean(panelScene.visualPanel && panelScene.visualPanel.visible),
                            lookName: String(panelScene.visualPanel ? panelScene.visualPanel.objectName || "" : ""),
                            hologramPanel: Boolean((panelScene.panelDefinition || {}).hologramPanel),
                            glowSetting: Number((panelScene.panelDefinition || {}).panelGlow || 0),
                            glowReach: Number((panelScene.panelDefinition || {}).panelGlowReach || 0),
                            magnifying: Boolean(root.configuration.magnificationEnabled),
                            magnification: Number(root.magnification),
                            mode: String(root.configuration.visibilityMode || ""),
                            animation: String(root.configuration.iconAnimation || ""),
                            tier: panelScene.resolvedRendererTier,
                            shownInside: (overflowHost.shownRects || []).every(function(r) {
                                return r.x >= -0.5 && r.y >= -0.5 && r.x + r.width <= representation.width + 0.5
                                    && r.y + r.height <= representation.height + 0.5; }),
                            dropPoint: (() => { const p = panelDropArea.mapToItem(null,
                                panelDropArea.width / 2, panelDropArea.height / 2); return [p.x, p.y]; })(),
                            dropEnabled: panelDropArea.enabled && panelDropArea.visible,
                            rotation: {angle: panelScene.sceneRotationAngle, active: panelScene.sceneRotationActive,
                                wheelAvailable: panelScene.wheelRotationAvailable,
                                travel: panelScene.entryTravel !== undefined ? panelScene.entryTravel : null,
                                travelAvailable: Boolean(panelScene.wheelTravelAvailable)},
                            collapseProgress: panelScene.collapseProgress,
                            revealPoint: (() => { const r = panelScene.revealHandle;
                                const p = panelScene.mapToItem(null, r.x + r.width / 2, r.y + r.height / 2);
                                return [p.x, p.y]; })(),
                            state: root.reportedPresentation}));
                        if (!panelScene.segmentedScene) return;
                        const segments = [];
                        for (let i = 0; i < panelScene.segmentSurfaces.count; ++i) {
                            const segment = panelScene.segmentSurfaces.itemAt(i);
                            const center = segment.mapToItem(null, segment.width / 2, segment.height / 2);
                            segments.push({id: segment.definition.id, expanded: segment.expanded,
                                color: segment.definition.color, corners: segment.definition.corners,
                                center: [center.x, center.y], width: segment.width, height: segment.height,
                                motion: segment.visualMotion, reducedMotion: segment.reducedMotion,
                                ownAcross: segment.ownAcross, drawnAcross: segment.drawnAcross,
                                acrossRoom: segment.acrossRoom});
                        }
                        const entries = [];
                        for (let i = 0; i < panelScene.entryCount; ++i) {
                            const item = panelScene.entryItemAt(i);
                            const visual = item.meshVisualItem;
                            entries.push({app: item.sceneEntry.appId, segment: item.sceneEntry.segmentId,
                                input: item.sceneInputEnabled, visible: item.visible,
                                badge: visual ? visual.badgeText : "",
                                badgeVisible: visual && visual.badgeItem.visible,
                                progress: visual ? visual.progress : -1,
                                progressVisible: visual && visual.progressItem.visible,
                                attention: visual && visual.attentionItem.visible,
                                temporary: visual && visual.temporaryStatusItem.visible,
                                status: visual ? visual.statusTextItem.text : "",
                                statusVisible: visual && visual.statusTextItem.visible});
                        }
                        const around = panelScene.hostWindowRect;
                        console.warn("ArchDockInteraction " + JSON.stringify({kind: "segments", panel: root.panelId,
                            sample: ++sample, segments: segments, entries: entries,
                            hostSize: [panelScene.Window.window.width, panelScene.Window.window.height],
                            windowRect: [around.x, around.y, around.width, around.height],
                            sceneOrigin: (() => { const p = panelScene.mapToItem(null, 0, 0);
                                return [p.x, p.y]; })(),
                            sceneSize: [panelScene.width, panelScene.height], vertical: root.vertical,
                            panelThickness: panelScene.panelThickness, hosting: overflowHost.hosting}));
                    }
                }
''')
    import json
    # One picture of every opening of a folder, whatever its layout, with
    # Where the contents stand in their window .
    folder_shot = lambda host: '''
            property int shotSerial: 0
            property bool shotVisible: false
            property int shotTaken: 0
            function takeShot() {
                if (root.visible !== shotVisible) {
                    shotVisible = root.visible;
                    if (root.visible) ++shotSerial;
                }
                if (!root.visible || content.openingInProgress || shotTaken === shotSerial) return;
                shotTaken = shotSerial;
                const serial = shotSerial;
                const path = root.observedCaptureDirectory + "/folder-shot-" + root.observedPanelId
                    + "-" + serial + ".png";
                const origin = content.mapToItem(null, 0, 0);
                content.grabToImage(result => {
                    console.warn("ArchDockInteraction " + JSON.stringify({kind: "folderShot",
                        panel: root.observedPanelId, app: "''' + host + '''", serial: serial, path: path,
                        saved: result.saveToFile(path), origin: [origin.x, origin.y],
                        windowSize: [root.width, root.height], at: Date.now()}));
                });
            }
'''
    capture_property = ('\n    property string observedCaptureDirectory: '
                        + json.dumps(str(stage.parent / 'logs')))
    insert("FolderTrackHost.qml", "id: root", '\n    property string observedPanelId: ""\n    property bool observedActive: false'
           + capture_property)
    insert("FolderTrackHost.qml", "id: content", '''
        onWheelTaken: (angle, pixels, steps) => console.warn("ArchDockInteraction " + JSON.stringify({
            kind: "folderWheel", panel: root.observedPanelId, layout: content.shape || "track",
            angle: angle, pixels: pixels, steps: steps, travel: content.travelTarget, at: Date.now()}))
        Timer {
            interval: 100; running: true; repeat: true
            property string captured: ""
            property var captureStatus: ({})''' + folder_shot("track") + '''
            onTriggered: {
                if (!root.observedActive) return;
                takeShot();
                const items = {};
                const icons = {};
                const names = {};
                const shown = [];
                for (let index = 0; index < content.entries.length; ++index) {
                    const child = content.children.find(item => item.objectName === "folder-child-" + index);
                    if (!child) continue;
                    // Where the child stands on its path: its stand's base on a drawn
                    // band, its icon's middle elsewhere.
                    const foot = content.standsOnPath ? content.standFoot : content.iconSize / 2;
                    const point = child.mapToItem(null, child.width / 2, foot * child.drawnScale);
                    items[child.objectName] = [point.x, point.y];
                    // The icon's middle, for a click.
                    const iconPoint = child.mapToItem(null, child.width / 2,
                        (content.standLayout.above + content.iconSize / 2) * child.drawnScale);
                    icons[child.objectName] = [iconPoint.x, iconPoint.y];
                    if (child.placed.onTrack && child.opacity > 0.99) shown.push(child.objectName);
                    const label = child.children.find(item => item.objectName === "folder-name-" + index);
                    if (label && label.visible) names[label.objectName] = label.text;
                }
                // The same picture of the open folder the popup keeps.
                const captureKey = root.observedPanelId + "-" + (content.shape || "track")
                    + "-" + content.entries.length + "-" + root.showNames;
                if (!root.visible) { captured = ""; captureStatus = {}; }
                if (root.visible && !content.openingInProgress && captured !== captureKey) {
                    captured = captureKey;
                    const path = root.observedCaptureDirectory + "/folder-" + captureKey + ".png";
                    const started = content.grabToImage(result => {
                        captureStatus = {path: path, saved: result.saveToFile(path)};
                    });
                    captureStatus = {path: path, started: started};
                }
                const outline = content.children.find(item => item.objectName === "folderOutline");
                console.warn("ArchDockInteraction " + JSON.stringify({kind: "folderTrack", panel: root.observedPanelId,
                    visible: root.visible, opening: content.openingInProgress, layout: content.shape || "track",
                    shapeInfo: content.shapeInfo || null, outlineDrawn: Boolean(outline && outline.visible),
                    active: root.active, focused: content.activeFocus,
                    reducedMotion: content.reducedMotion, progress: content.openingProgress,
                    phase: content.openingPhase !== undefined ? content.openingPhase : null,
                    travel: content.trackOffset, loop: content.track.loop !== undefined ? content.track.loop : null,
                    capture: captureStatus, background: root.backgroundHints, colorAlpha: root.color.a,
                    showNames: root.showNames, names: names,
                    origin: [content.expansionOrigin.x, content.expansionOrigin.y],
                    selected: content.selectedChildId, snapshot: root.snapshot, pitch: content.pitch,
                    capacity: content.track.capacity, items: items, icons: icons, shown: shown,
                    rect: [root.x, root.y, root.width, root.height]}));
            }
        }
''')
    insert("FolderExpansionHost.qml", "id: root", '\n    property string observedPanelId: ""\n    property bool observedActive: false'
           + '\n    property var observedFolderAtOpen: null' + capture_property)
    # Where the folder stood, on the screen and in its own window, when its
    # popup was attached to it.
    insert("FolderExpansionHost.qml", "        attach()\n", '''        observedFolderAtOpen = (function() {
            const corner = folderItem.mapToGlobal(0, 0);
            const inWindow = folderItem.mapToItem(null, 0, 0);
            const window = folderItem.Window.window;
            return {corner: [corner.x, corner.y], size: folderItem.width, inWindow: [inWindow.x, inWindow.y],
                    window: window ? [window.width, window.height] : null};
        })();
''')
    insert("FolderExpansionHost.qml", "id: content", '''
        Timer {
            interval: 100; running: true; repeat: true
            property string captured: ""
            property var captureStatus: ({})''' + folder_shot("popup") + '''
            onTriggered: {
                if (!root.observedActive) return;
                takeShot();
                const items = {};
                const names = {};
                const shown = [];
                // Children shown whole inside the popup's view.
                const inView = [];
                // Each child's stand (its outline, without the glow's margin),
                // icon and name, in the popup's own pixels.
                const stands = {};
                const viewport = content.contentItem.children.find(item => item.objectName === "folderViewport");
                function named(item, name) {
                    if (item.objectName === name) return item;
                    for (const child of item.children) {
                        const found = named(child, name);
                        if (found) return found;
                    }
                    return null;
                }
                function box(target, inset) {
                    const corner = target.mapToItem(content, inset, inset);
                    return [corner.x, corner.y, target.width - 2 * inset, target.height - 2 * inset];
                }
                function visit(item) {
                    if (!item.visible) return;
                    if (item.objectName.startsWith("folder-child-")) {
                        const point = item.mapToItem(null, item.width / 2, 28);
                        items[item.objectName] = [point.x, point.y];
                        const layer = named(item, "icon-layer-pedestal");
                        const visual = named(item, "icon-visual-layer");
                        const label = named(item, "folder-name-" + item.objectName.slice(13));
                        let scene = layer;
                        while (scene && scene.pedestalKind === undefined) scene = scene.parent;
                        if (layer && visual)
                            stands[item.objectName] = {drawn: layer.visible === true,
                                stand: box(layer, layer.margin !== undefined ? layer.margin : 0),
                                icon: box(visual, 0), name: label && label.visible ? box(label, 0) : null,
                                look: layer.look !== undefined ? layer.look : null,
                                tint: layer.tint !== undefined ? String(layer.tint) : null,
                                kind: scene ? scene.pedestalKind : null,
                                size: content.geometry.iconSize};
                        if (item.opacity > 0.999) {
                            shown.push(item.objectName);
                            const corner = viewport ? item.mapToItem(viewport, 0, 0) : null;
                            if (corner && corner.x >= -0.5 && corner.y >= -0.5
                                    && corner.x + item.width <= viewport.width + 0.5
                                    && corner.y + item.height <= viewport.height + 0.5)
                                inView.push(item.objectName);
                        }
                    }
                    if (item.objectName.startsWith("folder-name-"))
                        names[item.objectName] = item.text;
                    for (const child of item.children) visit(child);
                }
                if (root.visible) visit(content);
                const captureKey = root.observedPanelId + "-" + content.geometry.layout
                    + "-" + content.entries.length + "-" + root.showNames;
                if (!root.visible) { captured = ""; captureStatus = {}; }
                if (root.visible && !content.openingInProgress && captured !== captureKey) {
                    captured = captureKey;
                    const path = root.observedCaptureDirectory + "/folder-" + captureKey + ".png";
                    // Qt's QML overload requires a QML-owned item; the
                    // window's C++ contentItem has no QML engine. Capture
                    // the actual mainItem and check native background/color
                    // independently below, without changing its rendering.
                    const started = content.grabToImage(result => {
                        const saved = result.saveToFile(path);
                        captureStatus = {path: path, saved: saved};
                    });
                    captureStatus = {path: path, started: started,
                        width: content.width, height: content.height};
                }
                console.warn("ArchDockInteraction " + JSON.stringify({kind: "folder", panel: root.observedPanelId,
                    lean: root.expansionLean !== undefined ? root.expansionLean : null,
                    anchorAcross: content.anchorAcross !== undefined ? content.anchorAcross : null,
                    contentWidth: content.width,
                    active: root.active, focused: content.activeFocus,
                    visible: root.visible, snapshot: root.snapshot, layout: content.geometry.layout,
                    selected: content.selectedChildId, reducedMotion: content.reducedMotion,
                    opening: content.openingInProgress, progress: content.openingProgress,
                    origin: [content.expansionOrigin.x, content.expansionOrigin.y],
                    capture: captureStatus,
                    background: root.backgroundHints, colorAlpha: root.color.a,
                    placement: {anchorY: root.anchorScreenY,
                        screenHeight: root.anchorScreenHeight, maximumHeight: content.maximumHeight},
                    showNames: root.showNames, names: names,
                    viewport: viewport ? {x: viewport.x, y: viewport.y,
                        width: viewport.width, height: viewport.height,
                        contentX: viewport.contentX, contentY: viewport.contentY,
                        contentWidth: viewport.contentWidth, contentHeight: viewport.contentHeight,
                        dragging: viewport.dragging, moving: viewport.moving} : {},
                    rect: [root.x, root.y, root.width, root.height], items: items, shown: shown,
                    inView: inView,
                    folder: root.observedFolderAtOpen, side: root.expansionSide, gap: root.folderGap,
                    contentHeight: content.height,
                    stands: stands,
                    standAppearance: content.standAppearance !== undefined ? content.standAppearance : null,
                    fan: (function() {
                        const g = content.geometry;
                        if (!viewport || !g || !g.followsPath) return null;
                        const side = g.side;
                        const ax = side === "top" || side === "bottom" ? g.anchor.x : side === "right" ? 0 : g.width;
                        const ay = side === "top" ? Math.min(viewport.height, g.height)
                            : side === "bottom" ? 0 : g.anchor.y;
                        const apex = viewport.mapToItem(null, ax, ay);
                        const folder = content.mapToItem(null, content.expansionOrigin.x, content.expansionOrigin.y);
                        return {apex: [apex.x, apex.y], folder: [folder.x, folder.y],
                            folderSize: root.folderItem ? root.folderItem.width : 0,
                            cell: [g.cellWidth, g.cellHeight],
                            opening: content.fanOpening !== undefined ? content.fanOpening : null,
                            dockReach: root.dockReach !== undefined ? root.dockReach : null};
                    })(),
                    path: {radiusX: content.path.radiusX, radiusY: content.path.radiusY,
                        capacity: content.path.capacity, side: content.geometry.side}}));
            }
        }
''')
    insert("main.qml", "DockEntry {", "\n            observedPanelId: root.panelId\n            observedPresentation: root.reportedPresentation\n            observedProfile: root.configuration.presentationProfile || ({})")
    insert("DockEntry.qml", "import QtQuick\n", "import QtQuick.Window\n")
    insert("DockEntry.qml", "id: root", '''
    property string observedPanelId: ""
    property var observedPresentation: ({})
    property var observedProfile: ({})
    function observeEvent(event) {
        console.warn("ArchDockInteraction " + JSON.stringify({kind: "event", panel: observedPanelId,
            event: event, allowed: contextInteractionAllowed, presentation: observedPresentation,
            profile: observedProfile.id}));
    }
    Timer {
        interval: 100; running: true; repeat: true
        onTriggered: {
            if (!root.visible || !root.inputEnabled) return;
            const center = root.mapToItem(null, root.width / 2, root.height / 2);
            // A perspective platform can cover an icon's centre
            // while leaving its top exposed. Report an actual visible input
            // point; EIS must still produce a real MouseArea hover there.
            let inputPoint = null;
            const candidates = [[0.5, 0.5], [0.5, 0.2], [0.5, 0.8],
                               [0.2, 0.5], [0.8, 0.5], [0.2, 0.2],
                               [0.8, 0.2], [0.2, 0.8], [0.8, 0.8]];
            for (const y of [0.05, 0.2, 0.35, 0.5, 0.65, 0.8, 0.95])
                for (const x of [0.05, 0.2, 0.35, 0.5, 0.65, 0.8, 0.95])
                    candidates.push([x, y]);
            function accepts(local) {
                let accepted = hoverArea.contains(local);
                for (let ancestor = root.parent; accepted && ancestor; ancestor = ancestor.parent) {
                    if (ancestor.containmentMask)
                        accepted = ancestor.contains(ancestor.mapFromItem(root, local));
                }
                return accepted;
            }
            for (const unit of candidates) {
                const mapped = root.mapToItem(null, root.width * unit[0], root.height * unit[1]);
                if (accepts(root.mapFromItem(null, mapped))) {
                    inputPoint = [mapped.x, mapped.y];
                    break;
                }
            }
            const actions = {};
            if (contextMenu.visible) {
                for (let i = 0; i < contextMenu.count; ++i) {
                    const item = contextMenu.itemAt(i);
                    if (!item || !item.visible || !item.objectName) continue;
                    const point = item.mapToItem(null, item.width / 2, item.height / 2);
                    actions[item.objectName] = [point.x, point.y];
                }
            }
            const value = JSON.stringify({kind: "entry", panel: root.observedPanelId, sample: Date.now(),
                app: root.entry.appId, center: [center.x, center.y], inputPoint: inputPoint,
                pointerPoint: (() => { const p = hoverArea.mapToItem(null, hoverArea.mouseX, hoverArea.mouseY);
                    return [p.x, p.y]; })(),
                iconSource: root.meshVisualItem.resolvedIconSource,
                glyphSize: [root.meshVisualItem.glyphItem.width, root.meshVisualItem.glyphItem.height],
                glyphValid: root.meshVisualItem.glyphItem.valid, meshActive: root.meshVisualActive,
                dragging: root.dragging,
                hostSize: [root.Window.window.width, root.Window.window.height],
                menuSize: [contextMenu.width, contextMenu.height],
                windows: root.entry.windowPreviews || [], menu: contextMenu.visible,
                presentation: root.observedPresentation, profile: root.observedProfile.id,
                hovered: hoverArea.containsMouse,
                pointerAccepted: hoverArea.contains(Qt.point(hoverArea.mouseX, hoverArea.mouseY)),
                visualScale: root.visualScale, restReach: root.restReach, growthRoom: root.growthRoom,
                baseSize: root.baseSize,
                actions: actions});
            console.warn("ArchDockInteraction " + value);
        }
    }
''')
    insert("DockEntry.qml", "onInputEnabledChanged: {", '\n        observeEvent("input:" + inputEnabled);')
    insert("DockEntry.qml", "function openEntryContextMenu() {", '\n        observeEvent("menu-request");')
    insert("DockEntry.qml", "onPressed: mouse => {", '\n            root.observeEvent("press:" + mouse.button);')
    insert("DockEntry.qml", "onReleased: mouse => {", '\n            root.observeEvent("release:" + mouse.button);')
    insert("DockEntry.qml", "onCanceled: {", '\n            root.observeEvent("press-canceled");')
    insert("DockEntry.qml", "onClicked: mouse => {", '\n            root.observeEvent("click:" + mouse.button);')
    insert("DockEntry.qml", "id: contextMenu", '\n        onAboutToShow: root.observeEvent("menu-show")\n        onAboutToHide: root.observeEvent("menu-hide")')
    insert("WindowPreviewHost.qml", "id: root", '\n    property string observedPanelId: ""\n    property bool observedActive: false')
    insert("WindowPreviewHost.qml", "id: preview", '''
        Timer {
            interval: 100; running: true; repeat: true
            property string previous: ""
            // The list's rows get their places with its first frame, so what
            // it shows counts once two looks agree.
            property string last: ""
            onTriggered: {
                if (!root.observedActive) { previous = last = ""; return; }
                const items = {};
                function visit(item) {
                    if (!item.visible) return;
                    if (item.objectName) {
                        const point = item.mapToItem(null, item.width / 2, item.height / 2);
                        items[item.objectName] = [point.x, point.y];
                    }
                    for (const child of item.children) visit(child);
                }
                if (root.visible) visit(preview);
                const value = JSON.stringify({kind: "popup", panel: root.observedPanelId,
                    visible: root.visible, keyboard: root.keyboardOpened, windows: root.windowEntries, items: items,
                    rect: [root.x, root.y, root.width, root.height],
                    // The side it opens on and the way its icon faces.
                    location: root.location, edge: root.panelEdge,
                    normal: root.outwardNormal ? [root.outwardNormal.x, root.outwardNormal.y] : null});
                const settled = value === last;
                last = value;
                if (settled && value !== previous) { previous = value; console.warn("ArchDockInteraction " + value); }
            }
        }
''')
    # A stand-in for Plasma's own task manager, which can share a Plasma panel
    # with the dock: as one of its drags ends it lets go of the "take no
    # drops" switch of every item above it. Added to a panel, this widget does
    # that once and reports what the switch reads straight after.
    stand_in = stage / "share/plasma/plasmoids/org.archdock.test.dropswitch"
    (stand_in / "contents/ui").mkdir(parents=True, exist_ok=True)
    (stand_in / "metadata.json").write_text(json.dumps({
        "KPackageStructure": "Plasma/Applet",
        "KPlugin": {"Id": "org.archdock.test.dropswitch", "Name": "Drop switch stand-in (test)",
                    "Description": "Lets go of the panel's drop switch once, as Plasma's task manager does.",
                    "Version": "1.0.0", "License": "MIT", "ServiceTypes": ["Plasma/Applet"],
                    "Authors": [{"Name": "Arch Dock"}]},
        "X-Plasma-API-Minimum-Version": "6.0", "X-Plasma-API": "declarativeappletscript",
        "X-Plasma-MainScript": "ui/main.qml", "X-Plasma-RootPath": "contents"}, indent=4))
    (stand_in / "contents/ui/main.qml").write_text('''import QtQuick
import org.kde.plasma.plasmoid

PlasmoidItem {
    id: standIn
    Timer {
        interval: 600
        running: true
        onTriggered: {
            let item = standIn
            let found = 0
            let before = null
            while (item.parent) {
                item = item.parent
                if (item.appletRequestsInhibitDnD !== undefined) {
                    if (before === null) before = item.appletRequestsInhibitDnD
                    item.appletRequestsInhibitDnD = false
                    ++found
                }
            }
            let after = null
            item = standIn
            while (item.parent && after === null) {
                item = item.parent
                if (item.appletRequestsInhibitDnD !== undefined) after = item.appletRequestsInhibitDnD
            }
            console.warn("ArchDockInteraction " + JSON.stringify({kind: "dropSwitchLetGo", panel: "",
                found: found, before: before, after: after, at: Date.now()}))
        }
    }
}
''')
    if os.environ.get("ARCHDOCK_RENDERING_TRAVEL") != "1":
        return
    # Travel evidence: each frame that moves an entry or
    # turns the drawn surface, each wheel the scene took, each repaint of a
    # flat surface, the resting state, and one capture per resting state.
    # Written against what both the old and the new scene expose, so the
    # same matrix records the problem before the change and checks it after.
    capture_directory = json.dumps(str(stage.parent / 'logs'))
    insert("main.qml", "id: panelScene", '''
                // Frames the panel's window has prepared since the shell started.
                property int travelFrames: 0
                function travelSnapshot() {
                    const entries = [];
                    for (let i = 0; i < panelScene.entryCount; ++i) {
                        const item = panelScene.entryItemAt(i);
                        if (!item) continue;
                        const mapped = item.mapToItem(null, item.width / 2, item.height / 2);
                        const output = panelScene.entryGeometryAt(i);
                        entries.push({app: String(item.sceneEntry.appId || ""),
                            c: [Math.round(mapped.x * 10) / 10, Math.round(mapped.y * 10) / 10],
                            s: [Math.round((item.x + item.width / 2) * 10) / 10,
                                Math.round((item.y + item.height / 2) * 10) / 10],
                            v: item.visible, e: item.sceneInputEnabled, o: Math.round(item.opacity * 100) / 100,
                            p: Math.round(Number(output.pathProgress || 0) * 10000) / 10000,
                            t: output.onTrack !== false});
                    }
                    return {angle: Math.round(panelScene.sceneRotationAngle * 100) / 100,
                        travel: panelScene.entryTravel !== undefined
                            ? Math.round(panelScene.entryTravel * 1000) / 1000 : null,
                        entries: entries};
                }
                Connections {
                    target: panelScene.Window.window
                    property string previous: ""
                    function onAfterAnimating() {
                        panelScene.travelFrames += 1;
                        if (!representation.authoritativeHost) return;
                        const snapshot = panelScene.travelSnapshot();
                        const value = JSON.stringify(snapshot);
                        if (value === previous) return;
                        previous = value;
                        snapshot.kind = "motionFrame";
                        snapshot.panel = root.panelId;
                        snapshot.frame = panelScene.travelFrames;
                        snapshot.at = Date.now();
                        console.warn("ArchDockInteraction " + JSON.stringify(snapshot));
                    }
                }
                Connections {
                    target: panelScene
                    function onWheelUsed() {
                        if (!representation.authoritativeHost) return;
                        console.warn("ArchDockInteraction " + JSON.stringify({kind: "wheelUsed",
                            panel: root.panelId, at: Date.now(), frame: panelScene.travelFrames,
                            angle: panelScene.sceneRotationAngle,
                            travel: panelScene.entryTravel !== undefined ? panelScene.entryTravel : null,
                            input: panelScene.lastWheelInput !== undefined ? panelScene.lastWheelInput : null}));
                    }
                }
                Timer {
                    interval: 300; running: true; repeat: true
                    property var connected: null
                    onTriggered: {
                        const find = item => {
                            if (!item) return null;
                            if (item.objectName === "procedural-surface-canvas") return item;
                            for (const child of item.children) {
                                const found = find(child);
                                if (found) return found;
                            }
                            return null;
                        };
                        const canvas = find(panelScene);
                        if (!canvas || canvas === connected) return;
                        connected = canvas;
                        canvas.painted.connect(function() {
                            if (!representation.authoritativeHost) return;
                            console.warn("ArchDockInteraction " + JSON.stringify({kind: "surfacePainted",
                                panel: root.panelId, at: Date.now(), angle: panelScene.sceneRotationAngle}));
                        });
                    }
                }
                Timer {
                    interval: 100; running: true; repeat: true
                    property string pending: ""
                    property int stableTicks: 0
                    property string captured: ""
                    property int serial: 0
                    onTriggered: {
                        if (!representation.authoritativeHost) return;
                        const snapshot = panelScene.travelSnapshot();
                        snapshot.kind = "travelState";
                        snapshot.panel = root.panelId;
                        snapshot.at = Date.now();
                        snapshot.layout = panelScene.layoutPath;
                        snapshot.tier = panelScene.effectiveRendererTier;
                        snapshot.hostSize = [panelScene.Window.window.width, panelScene.Window.window.height];
                        snapshot.wheelAvailable = Boolean(panelScene.wheelRotationAvailable
                            || panelScene.wheelBrowseAvailable || panelScene.wheelTravelAvailable);
                        snapshot.motionTarget = panelScene.motionTarget !== undefined ? panelScene.motionTarget : null;
                        snapshot.rotationActive = panelScene.sceneRotationActive;
                        snapshot.pitch = panelScene.travelPitch !== undefined ? panelScene.travelPitch : null;
                        snapshot.sensitivity = panelScene.scrollSensitivity !== undefined
                            ? panelScene.scrollSensitivity : null;
                        snapshot.travelActive = panelScene.travelMotionActive !== undefined
                            ? panelScene.travelMotionActive : null;
                        snapshot.rects = panelScene.entryRects.map(r => [Math.round(r.x), Math.round(r.y),
                            Math.round(r.width), Math.round(r.height)]);
                        const centre = panelScene.mapToItem(null, panelScene.width / 2, panelScene.height / 2);
                        snapshot.centre = [Math.round(centre.x * 10) / 10, Math.round(centre.y * 10) / 10];
                        console.warn("ArchDockInteraction " + JSON.stringify(snapshot));
                        // One capture of every state the scene rests in.
                        const signature = JSON.stringify([snapshot.layout, snapshot.tier, snapshot.angle,
                            snapshot.travel, snapshot.entries.map(e => [e.s, e.v, e.o])]);
                        if (signature !== pending) { pending = signature; stableTicks = 0; return; }
                        if (++stableTicks < 3 || signature === captured) return;
                        captured = signature;
                        const path = ''' + capture_directory + ''' + "/travel-" + (++serial) + ".png";
                        const rested = snapshot;
                        panelScene.grabToImage(result => {
                            const saved = result.saveToFile(path);
                            console.warn("ArchDockInteraction " + JSON.stringify({kind: "travelCapture",
                                panel: root.panelId, path: path, saved: saved, at: Date.now(),
                                signature: signature, angle: rested.angle, travel: rested.travel}));
                        });
                    }
                }
''')


def run_interaction_matrix(free_panel):
    import ctypes as c
    import json
    import os
    import time
    import gi
    gi.require_version("Gtk", "4.0")
    from gi.repository import Gio, GLib, Gtk

    app_id = "org.archdock.visibilityfixture"
    root = pathlib.Path(os.environ["ARCHDOCK_RENDERING_SESSION_ROOT"]).resolve(strict=True)
    assert root.parent == pathlib.Path("/tmp") and root.name.startswith("archdock-rendering-import.")
    assert root.stat().st_uid == os.getuid()
    assert pathlib.Path(os.environ["XDG_RUNTIME_DIR"]).resolve() == root / "runtime"
    address = os.environ["DBUS_SESSION_BUS_ADDRESS"]
    assert address != os.environ.get("ARCHDOCK_RENDERING_PARENT_BUS")
    bus = Gio.bus_get_sync(Gio.BusType.SESSION, None)

    def call(destination, path, interface, method, signature="()", args=()):
        reply = bus.call_sync(destination, path, interface, method,
                              GLib.Variant(signature, args), None,
                              Gio.DBusCallFlags.NONE, 5000, None).unpack()
        return reply[0] if len(reply) == 1 else reply

    pid = call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
               "GetConnectionUnixProcessID", "(s)", ("org.kde.KWin",))
    assert pid == int(os.environ["ARCHDOCK_RENDERING_KWIN_PID"])
    proc = pathlib.Path("/proc") / str(pid)
    executable = (proc / "exe").resolve()
    assert executable.name == "kwin_wayland", str(executable)
    environment = dict(part.split(b"=", 1) for part in (proc / "environ").read_bytes().split(b"\0") if b"=" in part)
    for key in ("XDG_RUNTIME_DIR", "DBUS_SESSION_BUS_ADDRESS", "WAYLAND_DISPLAY"):
        assert environment[key.encode()] == os.environ[key].encode(), key

    app = Gtk.Application(application_id=app_id, flags=Gio.ApplicationFlags.NON_UNIQUE)
    assert app.register(None)

    # KWin 6's native EIS API: never open an ambient socket or a uinput device.
    eis_path, eis_interface = "/org/kde/KWin/EIS/RemoteDesktop", "org.kde.KWin.EIS.RemoteDesktop"
    reply, descriptors = bus.call_with_unix_fd_list_sync(
        "org.kde.KWin", eis_path, eis_interface, "connectToEIS",
        GLib.Variant("(i)", (3,)), None, Gio.DBusCallFlags.NONE, 5000, None, None)
    handle, cookie = reply.unpack()
    lib = c.CDLL("libei.so.1")
    pointer = c.c_void_p
    bindings = {
        "new_sender": (pointer, [pointer]), "configure_name": (None, [pointer, c.c_char_p]),
        "setup_backend_fd": (c.c_int, [pointer, c.c_int]), "dispatch": (None, [pointer]),
        "get_event": (pointer, [pointer]), "event_get_type": (c.c_int, [pointer]),
        "event_get_seat": (pointer, [pointer]), "event_get_device": (pointer, [pointer]),
        "event_unref": (pointer, [pointer]), "seat_bind_capabilities": (None, [pointer]),
        "device_has_capability": (c.c_bool, [pointer, c.c_int]),
        "device_ref": (pointer, [pointer]), "device_unref": (pointer, [pointer]),
        "device_start_emulating": (None, [pointer, c.c_uint32]),
        "device_pointer_motion_absolute": (None, [pointer, c.c_double, c.c_double]),
        "device_button_button": (None, [pointer, c.c_uint32, c.c_bool]),
        "device_keyboard_key": (None, [pointer, c.c_uint32, c.c_bool]),
        "device_scroll_delta": (None, [pointer, c.c_double, c.c_double]),
        "device_scroll_discrete": (None, [pointer, c.c_int32, c.c_int32]),
        "device_frame": (None, [pointer, c.c_uint64]), "now": (c.c_uint64, [pointer]),
        "new_ping": (pointer, [pointer]), "ping": (None, [pointer]),
        "ping_unref": (pointer, [pointer]), "unref": (pointer, [pointer]),
    }
    for name, (result, arguments) in bindings.items():
        function = getattr(lib, "ei_" + name)
        function.restype, function.argtypes = result, arguments
    context = lib.ei_new_sender(None)
    lib.ei_configure_name(context, b"Arch Dock private interaction test")
    assert lib.ei_setup_backend_fd(context, descriptors.get(handle)) == 0
    devices = {}
    observations = {}
    events = []
    # The private compositor's one output (run-rendering-import-smoke.sh).
    screen_width = int(os.environ.get("ARCHDOCK_RENDERING_SCREEN_WIDTH") or 1280)
    screen_height = int(os.environ.get("ARCHDOCK_RENDERING_SCREEN_HEIGHT") or 720)
    host_trace = []
    # Frame-by-frame motion records of the travel matrix.
    motion_trace = []
    log = (root / "logs/plasmashell.log").open()
    log_pending = ""
    pongs = 0

    def pump():
        nonlocal pongs, log_pending
        main_context = GLib.MainContext.default()
        while main_context.pending():
            main_context.iteration(False)
        lib.ei_dispatch(context)
        while event := lib.ei_get_event(context):
            kind = lib.ei_event_get_type(event)
            if kind == 2:
                raise AssertionError("private KWin disconnected the input fixture")
            if kind == 3:
                lib.ei_seat_bind_capabilities(lib.ei_event_get_seat(event), 2, 4, 16, 32, pointer())
            if kind == 8:
                device = lib.ei_event_get_device(event)
                for capability in (2, 4, 16):
                    if lib.ei_device_has_capability(device, capability):
                        assert capability not in devices, "unexpected replacement EIS device"
                        devices[capability] = lib.ei_device_ref(device)
                        lib.ei_device_start_emulating(device, 1)
            if kind == 90:
                pongs += 1
            lib.ei_event_unref(event)
        # A live file can reach EOF halfway through a logger write. Parse only
        # newline-terminated records, retaining the unfinished suffix verbatim.
        lines = (log_pending + log.read()).split("\n")
        log_pending = lines.pop()
        for line in lines:
            if "ArchDockInteraction " in line:
                value = json.loads(line.split("ArchDockInteraction ", 1)[1])
                if value["kind"] in ("host-change", "presentation"):
                    host_trace.append(value)
                    host_trace[:] = host_trace[-80:]
                if value["kind"] == "event":
                    events.append(value)
                    events[:] = events[-24:]
                    continue
                if value["kind"] in ("motionFrame", "wheelUsed", "surfacePainted", "folderWheel"):
                    motion_trace.append(value)
                    motion_trace[:] = motion_trace[-6000:]
                    continue
                observations[(value["kind"], value["panel"], value.get("app", ""))] = value

    def wait_for(predicate, description, seconds=8):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            pump()
            if result := predicate():
                return result
            time.sleep(0.02)
        print("Recent input and presentation events:", json.dumps(events), flush=True)
        raise AssertionError(description + ": " + json.dumps(list(observations.values())))

    def sync_input():
        target = pongs + 1
        ping = lib.ei_new_ping(context)
        lib.ei_ping(ping)
        lib.ei_ping_unref(ping)
        wait_for(lambda: pongs >= target, "KWin input acknowledgement")

    def click(point, button=272):
        assert 0 <= point[0] < screen_width and 0 <= point[1] < screen_height, point
        device = devices[2]
        lib.ei_device_pointer_motion_absolute(device, *point)
        lib.ei_device_frame(device, lib.ei_now(context))
        sync_input()
        for pressed in (True, False):
            lib.ei_device_button_button(device, button, pressed)
            lib.ei_device_frame(device, lib.ei_now(context))
        sync_input()

    def escape():
        key(1)

    def key(code):
        folders = [key for key, row in observations.items()
                   if key[0] in ("folder", "folderTrack") and row.get("visible")]
        if folders:
            # QWindow visibility precedes activation and content focus on
            # Wayland. A key sent during that interval targets the old focus.
            wait_for(lambda: all(observations[key].get("active") and observations[key].get("focused")
                                 for key in folders), "folder keyboard focus ready")
        for pressed in (True, False):
            lib.ei_device_keyboard_key(devices[4], code, pressed)
            lib.ei_device_frame(devices[4], lib.ei_now(context))
        sync_input()

    def panel_call(method, signature="()", args=()):
        return call("org.archdock.ArchDock", "/Control", "local.PanelWindow", method, signature, args)

    def motion(point):
        assert 0 <= point[0] < screen_width and 0 <= point[1] < screen_height, point
        lib.ei_device_pointer_motion_absolute(devices[2], *point)
        lib.ei_device_frame(devices[2], lib.ei_now(context))
        sync_input()

    def wheel(point, x, y, discrete=False, shift=False):
        motion(point)
        if shift:
            lib.ei_device_keyboard_key(devices[4], 42, True)
            lib.ei_device_frame(devices[4], lib.ei_now(context))
            sync_input()
        try:
            function = lib.ei_device_scroll_discrete if discrete else lib.ei_device_scroll_delta
            function(devices[16], x, y)
            lib.ei_device_frame(devices[16], lib.ei_now(context))
            sync_input()
        finally:
            if shift:
                lib.ei_device_keyboard_key(devices[4], 42, False)
                lib.ei_device_frame(devices[4], lib.ei_now(context))
                sync_input()

    def drag(start, end):
        motion(start)
        lib.ei_device_button_button(devices[2], 272, True)
        lib.ei_device_frame(devices[2], lib.ei_now(context))
        sync_input()
        try:
            for step in range(1, 21):
                motion([start[axis] + (end[axis] - start[axis]) * step / 20 for axis in (0, 1)])
                pump()
                time.sleep(0.015)
        finally:
            lib.ei_device_button_button(devices[2], 272, False)
            lib.ei_device_frame(devices[2], lib.ei_now(context))
            sync_input()

    geometry = {"sample": 0, "value": {}, "close": "", "registration": 0}
    geometry_plugin = "org.archdock.interaction-geometry"
    geometry_script = root / "geometry-probe.js"

    def kwin_geometry(close_studio_id="", activate_drag_source=False):
        if not geometry["registration"]:
            interface = Gio.DBusNodeInfo.new_for_xml('''<node><interface name="org.archdock.InteractionProbe">
                <method name="observe"><arg type="s" direction="in"/><arg type="s" direction="out"/></method>
                </interface></node>''').interfaces[0]

            def observed(_connection, _sender, _path, _interface, _method, parameters, invocation):
                geometry["value"] = json.loads(parameters.unpack()[0])
                geometry["sample"] += 1
                invocation.return_value(GLib.Variant("(s)", (geometry["close"],)))
                geometry["close"] = ""

            geometry["registration"] = bus.register_object("/InteractionProbe", interface, observed, None, None)
            # KWin allocates script IDs from its live count. Keep one observer
            # throughout the matrix rather than repeatedly recycling IDs.
            geometry_script.write_text('''function maximizeArea() {
                // The room KWin leaves maximized windows: the screen less
                // the room panels keep.
                try {
                    const a = workspace.clientArea(KWin.MaximizeArea, workspace.activeScreen, workspace.currentDesktop);
                    return [a.x, a.y, a.width, a.height];
                } catch (error) {
                    return String(error);
                }
            }
            function observe() {
                callDBus(''' + json.dumps(bus.get_unique_name()) + ''',
                "/InteractionProbe", "org.archdock.InteractionProbe", "observe",
                JSON.stringify({cursor: workspace.cursorPos, area: maximizeArea(),
                                windows: workspace.windowList().map(function(w) {
                    return {id: w.internalId.toString(), caption: w.caption, app: w.resourceClass, layer: w.layer,
                            popup: w.popupWindow, hidden: w.hidden, dock: w.dock, active: w.active,
                            x:w.frameGeometry.x, y:w.frameGeometry.y,
                            width:w.frameGeometry.width, height:w.frameGeometry.height,
                            buffer:[w.bufferGeometry.x,w.bufferGeometry.y,w.bufferGeometry.width,w.bufferGeometry.height]};
                })}), function(closeId) {
                    if (!closeId) return;
                    if (closeId === "focus-owned-drag-source") {
                        const source = workspace.windowList().find(function(w) {
                            return w.resourceClass === "org.archdock.visibilityfixture"
                                && w.caption === "Runtime drag source";
                        });
                        if (source) workspace.activeWindow = source;
                        return;
                    }
                    const studio = workspace.windowList().find(function(w) {
                        return w.internalId.toString() === closeId && w.resourceClass === "arch-dock"
                            && w.caption === "Arch Dock Panel Studio";
                    });
                    if (studio) studio.closeWindow();
                });
            }
            const timer = new QTimer();
            timer.interval = 50;
            timer.timeout.connect(observe);
            timer.start();
            observe();''')
            script_id = call("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting",
                             "loadScript", "(ss)", (str(geometry_script), geometry_plugin))
            assert script_id >= 0
            call("org.kde.KWin", "/Scripting/Script" + str(script_id), "org.kde.kwin.Script", "run")
        geometry["close"] = "focus-owned-drag-source" if activate_drag_source else close_studio_id
        previous = geometry["sample"]
        wait_for(lambda: geometry["sample"] > previous, "native geometry observation")
        return geometry["value"]

    def values(mapping):
        def variant(value):
            if isinstance(value, dict):
                return GLib.Variant("a{sv}", values(value))
            if isinstance(value, list):
                return GLib.Variant("av", [variant(item) for item in value])
            return GLib.Variant("b" if isinstance(value, bool) else "i" if isinstance(value, int)
                                else "d" if isinstance(value, float) else "s", value)
        return {key: variant(value) for key, value in mapping.items()}

    def native_point(size, point, is_menu=False, edge=None, current_target=None):
        def mapped_window():
            nonlocal size, point
            # Layout changes can resize a visible Dialog after its first QML
            # observation. Match current QML coordinates to current KWin bounds.
            if current_target:
                target = current_target()
                if not target:
                    return None
                size, point = target
            candidates = [window for window in kwin_geometry()["windows"]
                          if window["app"] in ("plasmashell", "org.kde.plasmashell")
                          and window["popup"] == is_menu
                          and abs(window["width"] - size[0]) < 2
                          and abs(window["height"] - size[1]) < 2]
            if edge:
                # Two windows of one size (see-through windows on the top and
                # bottom edges) are told apart by the edge they stand at.
                # A see-through window spans its edge's whole length, so it
                # touches the two edges beside it too: its long side says
                # which edge it lies along.
                def nearest_edge(window):
                    if window["width"] >= window["height"]:
                        return "top" if window["y"] <= screen_height - window["y"] - window["height"] else "bottom"
                    return "left" if window["x"] <= screen_width - window["x"] - window["width"] else "right"
                candidates = [window for window in candidates if nearest_edge(window) == edge]
            assert len(candidates) <= 1, (size, candidates)
            if not candidates:
                return None
            return candidates[0]

        try:
            window = wait_for(mapped_window, "matching compositor window mapped")
        except AssertionError:
            print("Native target mismatch:", json.dumps({"size": size, "point": point,
                  "menu": is_menu, "edge": edge, "actual": kwin_geometry()}), flush=True)
            raise
        assert 0 <= point[0] < size[0] and 0 <= point[1] < size[1], (size, point)
        return [window["x"] + point[0], window["y"] + point[1]]

    # When each panel's settings last changed (epoch milliseconds).
    changed_at = {}

    # The screen as shown, kept as evidence when ARCHDOCK_SCENE_EVIDENCE_DIR
    # asks for it; nothing is taken otherwise.
    def evidence_shot(name):
        evidence = os.environ.get("ARCHDOCK_SCENE_EVIDENCE_DIR")
        if not evidence:
            return
        import subprocess
        pathlib.Path(evidence).mkdir(parents=True, exist_ok=True)
        subprocess.run(["spectacle", "-b", "-n", "-o", str(pathlib.Path(evidence) / (name + ".png"))], timeout=20,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def configure(panel, mapping):
        current = panel_call("dockConfiguration", "(s)", (panel,))
        changes = {key: value for key, value in mapping.items() if current.get(key) != value}
        if changes:
            changed_at[panel] = time.time() * 1000
            revision = current["settingsRevision"]
            result = panel_call("applyPanelSettingsTransaction", "(sta{sv}a{sv})",
                                (panel, revision, values(changes), {}))
            assert result["success"], result
        # The backend transaction precedes the applet's asynchronous refresh.
        # An old "open" report cannot acknowledge the new presentation profile:
        # applying that profile resets the controller and can interrupt input.
        expected = panel_call("panelRendererConfiguration", "(s)", (panel,))["presentationProfile"]["id"]
        wait_for(lambda: observations.get(("host", panel, ""), {}).get("profile") == expected,
                 "applet applied the configured presentation profile")

    # Arch Dock puts no panel on an edge where a panel of Plasma's own stands.
    # The private desktop starts with one at the bottom, beside Arch Dock's:
    # moved to the top edge, no panel can be added or moved there. It is
    # removed afterwards, so that the steps after this one can move Arch
    # Dock's panel to every edge and switch it off and on.
    def no_panel_on_the_edge_of_plasmas_own():
        def plasmas_own():
            return json.loads(call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell",
                                   "evaluateScript", "(s)", (
                "print(JSON.stringify(panels().map(p => panelById(Number(p.id))).filter(p => {"
                " p.currentConfigGroup = ['ArchDock'];"
                " return !String(p.readConfig('panelId', '')) && !String(p.readConfig('ownerToken', '')); })"
                ".map(p => ({id: Number(p.id), edge: String(p.location)}))));",)).strip())

        def tell_each(change):
            for panel in plasmas_own():
                call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                     (f"var p = panelById({panel['id']}); {change} print('');",))

        assert plasmas_own(), "the private desktop has no panel of Plasma's own"
        tell_each("p.location = 'top';")
        wait_for(lambda: all(panel["edge"] == "top" for panel in plasmas_own()), "Plasma's own panel on the top edge")
        added = panel_call("createNativePanel", "(ss)", ("top", "launcher"))
        assert not added, f"panel {added} added on the edge of Plasma's own panel"
        current = panel_call("dockConfiguration", "(s)", ("bottom",))
        moved = panel_call("applyPanelSettingsTransaction", "(sta{sv}a{sv})",
                           ("bottom", current["settingsRevision"], values({"edge": "top"}), {}))
        assert not moved["success"] and moved["errorCode"] == "plasma-panel-on-edge", moved
        assert panel_call("dockConfiguration", "(s)", ("bottom",))["edge"] == current["edge"] != "top", current
        evidence_shot("plasmas-own-panel-on-the-top-edge")
        tell_each("p.remove();")
        wait_for(lambda: not plasmas_own(), "Plasma's own panel removed")
        print("PASS: on an edge where a panel of Plasma's own stands no panel is added, and none is moved there",
              flush=True)

    # Arch Dock's shared settings (Magnification is the whole dock's), sent
    # with the bottom panel's transaction.
    def configure_global(mapping):
        current = panel_call("dockConfiguration", "(s)", ("bottom",))
        result = panel_call("applyPanelSettingsTransaction", "(sta{sv}a{sv})",
                            ("bottom", current["settingsRevision"], {}, values(mapping)))
        assert result["success"], result

    # The bottom panel hidden by Plasma (Auto-hide, the pointer away from it):
    # KWin hides its window, and its dock says so once. Shown again with
    # bottom_shown_again().
    def visibility_discriminator():
        def evidence():
            configuration = panel_call("dockConfiguration", "(s)", ("bottom",))
            native_id = int(configuration["nativePanelId"])
            native = call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                (f"var p = panelById({native_id}); p.currentConfigGroup = ['ArchDock']; print(JSON.stringify({{hiding:p.hiding, "
                 "temporaryHidden:p.readConfig('temporaryHidden','0'), widgets:p.widgets().map(w => w.id).sort()}));",))
            return {"time": time.monotonic(), "savedVisible": configuration["visible"],
                    "native": native, "compositor": kwin_geometry(),
                    "host": observations.get(("host", "bottom", "")),
                    "report": panel_call("panelPresentationState", "(s)", ("bottom",)),
                    "visibility": panel_call("nativePanelVisibilityStatus", "(s)", ("bottom",)),
                    "content": panel_call("contentRuntimeSnapshot", "(s)", ("bottom",))}

        # The pointer away from every edge and from the free panel: an
        # auto-hiding Plasma panel stays revealed while the pointer rests
        # on it, and the hide below is proved by the panel going away.
        motion([320, 100])
        configure("bottom", {"visibilityMode": "always"})
        wait_for(lambda: opened("bottom"), "the panel shown before Plasma hides it")
        before = evidence()
        host_trace.clear()
        succeeded = False
        try:
            configure("bottom", {"visibilityMode": "auto-hide"})
            succeeded = True
            wait_for(lambda: not panel_call("contentRuntimeSnapshot", "(s)", ("bottom",))["visible"]
                     and panel_call("panelPresentationState", "(s)", ("bottom",)).get("hostPhase") == "concealed",
                     "last status consumer hidden by native host")
        finally:
            after = evidence()
            print("Visibility discriminator: " + json.dumps({"before": before, "setToHide": succeeded,
                  "after": after, "trace": host_trace}), flush=True)
        observed = after["host"]["nativeState"]
        assert observed["available"]
        actual = next(window for window in after["compositor"]["windows"] if window["id"] == observed["windowId"])
        assert actual["dock"] and actual["hidden"], "lifecycle reported concealment before KWin actually hid the dock"
        assert json.loads(before["native"])["widgets"] == json.loads(after["native"])["widgets"]
        concealed_reports = [row for row in host_trace if row["kind"] == "presentation"
                             and row["panel"] == "bottom" and row["state"]["hostPhase"] == "concealed"]
        assert len(concealed_reports) == 1, concealed_reports
        print(f"PASS: native hide -> KWin hidden -> one concealed report in {after['time'] - before['time']:.3f}s; widget IDs unchanged", flush=True)
        return observed["windowId"]

    # And shown again: the same window, not hidden.
    def bottom_shown_again(window_id):
        configure("bottom", {"visibilityMode": "always"})
        wait_for(lambda: opened("bottom") and any(window["id"] == window_id and not window["hidden"]
                 for window in kwin_geometry()["windows"]), "same native window revealed and reported")

    # A panel switched off or removed goes from Plasma, whatever it is drawn
    # in: nothing of it is left on the desktop, nothing slides in at its edge,
    # the edge can be picked for another panel and its room is the windows'
    # again. Switched on, it is made anew at once with its settings, here
    # with stands, which draw the dock in Arch Dock's see-through window over
    # the panel.
    def switched_off_panel_gives_its_edge_back():
        def drawn_over_panel():
            return observations.get(("host", "bottom", ""), {}).get("overflowHosting")

        def record():
            return panel_call("dockConfiguration", "(s)", ("bottom",))

        def in_plasma(native_id):
            return call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                        (f"print(panelById({native_id}) ? 1 : 0);",)).strip() == "1"

        # The panel's own window and the see-through one over it (Plasma's,
        # around the panel's frame, and not the desktop's own).
        def panel_windows():
            windows = kwin_geometry()["windows"]
            window_id = (observations.get(("host", "bottom", ""), {}).get("nativeState") or {}).get("windowId")
            panel = next((window for window in windows if window["id"] == window_id), None)
            if not panel or panel["hidden"]:
                return []
            return [window["id"] for window in windows
                    if window["app"] in ("plasmashell", "org.kde.plasmashell")
                    and (window["width"] < screen_width or window["height"] < screen_height)
                    and window["x"] <= panel["x"] and window["y"] <= panel["y"]
                    and window["x"] + window["width"] >= panel["x"] + panel["width"]
                    and window["y"] + window["height"] >= panel["y"] + panel["height"]]

        def docks_at_the_edge():
            return [window for window in kwin_geometry()["windows"] if window["dock"]
                    and window["width"] > window["height"] and window["y"] > screen_height / 2]

        def switched_on(native_id, what):
            again = record()
            assert again["visible"] and int(again["nativePanelId"]) not in (-1, native_id), (what, again)
            assert again.get("edgeHost", "plasma") == "plasma", (what, again)
            shown[:] = wait_for(lambda: panel_windows() if drawn_over_panel() is True and opened("bottom")
                                and len(panel_windows()) == 2 else None,
                                what + ": the panel shows again with its stands drawn past it")
            changed = {key: (before.get(key), again.get(key)) for key in kept if before.get(key) != again.get(key)}
            assert not changed, (what, changed)
            return int(again["nativePanelId"])

        def switched_off(native_id, what):
            gone = record()
            assert not gone["visible"] and int(gone["nativePanelId"]) == -1, (what, gone)
            assert not in_plasma(native_id), what + ": still in Plasma"
            wait_for(lambda: not docks_at_the_edge()
                     and not any(window["id"] in shown for window in kwin_geometry()["windows"]),
                     what + ": no window of the panel is left")
            wait_for(lambda: "bottom" not in panel_call("occupiedScreenEdges"), what + ": the edge is free")
            wait_for(lambda: kwin_geometry()["area"][3] > room[3], what + ": windows have the edge's room again")
            # The pointer on the edge brings nothing in.
            motion([screen_width // 2, screen_height - 1])
            until = time.monotonic() + 1.5
            while time.monotonic() < until:
                pump()
                time.sleep(0.02)
            assert not docks_at_the_edge(), (what, docks_at_the_edge())
            evidence_shot("switched-off-" + what.replace(" ", "-").replace("'", "") + "-pointer-on-the-edge")
            motion([320, 100])

        def placed_at(place):
            placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})", ("bottom", values(place)))
            assert placed["success"], placed

        motion([320, 100])
        # The bottom edge is looked at below, wherever the panel stood.
        stood = {key: value for key, value in record().items() if key in ("edge", "dynamic", "width", "height")}
        if stood["edge"] != "bottom":
            placed_at({"edge": "bottom", "dynamic": False, "width": 720, "height": 92})
        configure("bottom", {"visibilityMode": "always", "pedestalShape": "column"})
        wait_for(lambda: drawn_over_panel() is True and opened("bottom"), "stands drawn in the see-through window")
        kept = ("edge", "alignment", "width", "height", "dynamic", "iconSize", "type", "visibilityMode",
                "pedestalShape", "segments", "rendererTier")
        before = record()
        native_id = int(before["nativePanelId"])
        shown = wait_for(lambda: panel_windows() if len(panel_windows()) == 2 else None,
                         "the panel's own window and the see-through one over it")
        assert in_plasma(native_id) and docks_at_the_edge(), before
        assert "bottom" in panel_call("occupiedScreenEdges")
        room = kwin_geometry()["area"]
        evidence_shot("switched-off-before")

        # Panel Studio's Visible, off and on.
        for on in (False, True):
            current = record()
            result = panel_call("applyPanelSettingsTransaction", "(sta{sv}a{sv})",
                                ("bottom", current["settingsRevision"], values({"visible": on}), {}))
            assert result["success"] and int(result["revision"]) == int(record()["settingsRevision"]), result
            if on:
                native_id = switched_on(native_id, "Visible on")
            else:
                switched_off(native_id, "Visible off")
        # Remove Panel, and its edge picked again on the new-panel page.
        removed = panel_call("removePanel", "(s)", ("bottom",))
        assert removed["success"], removed
        switched_off(native_id, "Remove Panel")
        assert panel_call("showEdgePanelAsBar", "(s)", ("bottom",))
        switched_on(native_id, "its edge picked again")
        evidence_shot("switched-on-again")

        # Without stands, and with no icon growing past the panel, the dock
        # is drawn in its panel.
        growth = record().get("magnificationEnabled", True)
        configure_global({"magnificationEnabled": False})
        configure("bottom", {"pedestalShape": "none"})
        wait_for(lambda: drawn_over_panel() is False, "without stands the dock is drawn in its panel")
        configure_global({"magnificationEnabled": bool(growth)})
        if stood["edge"] != "bottom":
            placed_at(stood)
        print("PASS: a panel switched off or removed is gone from Plasma and its edge is free; switched on, "
              "it is made again with its settings", flush=True)

    # A glowing always-shown panel is drawn in the see-through window, as
    # deep as its glow reaches; one that hides fades its glow at its edge.
    def glowing_panel_reaches_past():
        def host():
            return observations.get(("host", "bottom", ""), {})

        keys = ("visibilityMode", "rendererTier", "panelThemeId", "completeThemeId", "appearance",
                "panelDecoration", "hologramPanel", "pedestalShape", "hologramIcons", "iconAnimation",
                "panelGlow", "panelGlowReach", "segments")
        before = panel_call("dockConfiguration", "(s)", ("bottom",))
        kept = {key: before.get(key) for key in keys if before.get(key) is not None}
        growth = bool(before.get("magnificationEnabled", True))
        configure_global({"magnificationEnabled": False})
        configure("bottom", {"visibilityMode": "always", "rendererTier": "procedural2d", "panelThemeId": "",
                             "completeThemeId": "", "appearance": "glass", "panelDecoration": "",
                             "hologramPanel": False, "pedestalShape": "none", "hologramIcons": False,
                             "iconAnimation": "none", "panelGlow": 1.0, "panelGlowReach": 1.0,
                             # One inherited segment: the panel's own surface, unsegmented.
                             "segments": [{"id": "main", "source": "inherited", "order": 0, "entryIds": [],
                                           "background": "inherited", "corners": "inherited",
                                           "padding": -1, "spacing": -1, "presentation": "open",
                                           "motionProfile": ""}]})
        wide = wait_for(lambda: host() if host().get("glowSetting") == 1 and host().get("glowReach") == 1
                        and host().get("panelGlows") is True and host().get("segmented") is False
                        and host().get("magnifying") is False and host().get("overflowHosting") is True
                        and host().get("overflowReach", 0) >= 50 and host().get("glowFade") is False else None,
                        "a glowing panel drawn past itself as far as its glow reaches")
        configure("bottom", {"panelGlowReach": 0.25})
        wait_for(lambda: abs(host().get("glowReach", 0) - 0.25) < 0.001 and host().get("overflowHosting") is True
                 and 0 < host().get("overflowReach", 0) < wide["overflowReach"], "the glow's reach sets how far")
        configure("bottom", {"visibilityMode": "dodge"})
        wait_for(lambda: host().get("mode") == "dodge" and host().get("overflowHosting") is False
                 and host().get("glowFade") is True, "a panel that hides fades its glow at its edge")
        configure("bottom", {"visibilityMode": "always", "panelGlow": 0.0})
        wait_for(lambda: host().get("mode") == "always" and host().get("glowSetting") == 0
                 and host().get("overflowHosting") is False and host().get("glowFade") is False,
                 "without a glow the dock is drawn in its panel")
        configure("bottom", kept)
        configure_global({"magnificationEnabled": growth})
        print("PASS: a glowing panel is drawn past itself as far as its glow reaches; one that hides fades it",
              flush=True)

    # The folder's Solid segment, deeper than the bottom panel (its Padding
    # of 20 from the segments check), is drawn as deep as the Plasma panel's
    # window holds it round the panel's middle, wherever the dock is drawn:
    # whole, cut neither at the window nor at the screen's edge.
    def deep_segment_drawn_whole(hosting):
        def state():
            current = observations.get(("segments", "bottom", ""), {})
            files = next((item for item in current.get("segments", []) if item["id"] == "files"), None)
            return (current, files) if files and current.get("hosting") is hosting \
                and (files.get("acrossRoom") or 0) > 0 else None

        # The window the dock measures must be, across the panel, Plasma's
        # panel window as the compositor has it, in the scene's coordinates:
        # where the window the scene is drawn in stands (Plasma's own, or the
        # clear window laid over it), plus where the scene stands in it.
        mismatch = {}

        def measured_window():
            seen = state()
            if not seen:
                return None
            current = seen[0]
            window_id = (observations.get(("host", "bottom", ""), {}).get("nativeState") or {}).get("windowId")
            windows = kwin_geometry()["windows"]
            panel = next((w for w in windows if w["id"] == window_id), None)
            size = current["hostSize"]
            if not panel:
                mismatch.update(reason="no Plasma panel window", windowId=window_id)
                return None
            if hosting:
                drawn_in = [w for w in windows if w["app"] in ("plasmashell", "org.kde.plasmashell")
                            and w["id"] != window_id and not w["popup"]
                            and abs(w["width"] - size[0]) < 2 and abs(w["height"] - size[1]) < 2
                            and w["x"] <= panel["x"] and w["y"] <= panel["y"]
                            and w["x"] + w["width"] >= panel["x"] + panel["width"]
                            and w["y"] + w["height"] >= panel["y"] + panel["height"]]
                if len(drawn_in) != 1:
                    mismatch.update(reason="no single clear window over the panel", size=size, panel=panel,
                                    candidates=drawn_in)
                    return None
                drawn_in = drawn_in[0]
            else:
                drawn_in = panel
            if abs(drawn_in["width"] - size[0]) >= 2 or abs(drawn_in["height"] - size[1]) >= 2:
                mismatch.update(reason="the scene's window is not the one expected", size=size, window=drawn_in)
                return None
            origin = current["sceneOrigin"]
            expected = [panel["x"] - drawn_in["x"] - origin[0], panel["y"] - drawn_in["y"] - origin[1],
                        panel["width"], panel["height"]]
            # The dock lies over Plasma's window as the compositor shows it,
            # across the panel and along it, in the clear window too.
            measured = current["windowRect"]
            if any(abs(value - wanted) >= 1.5 for value, wanted in zip(measured, expected)):
                mismatch.update(reason="the measured window is not where the compositor has the panel",
                                measured=measured, expected=expected, panel=panel, drawnIn=drawn_in,
                                sceneOrigin=origin)
                return None
            return seen

        try:
            current, files = wait_for(measured_window,
                                      f"the deep segment's room (dock in the clear window: {hosting})")
        except AssertionError:
            print("Deep segment window mismatch:", json.dumps(mismatch), flush=True)
            raise
        x, y, width, height = current["windowRect"]
        middle = (current["sceneSize"][0] if current["vertical"] else current["sceneSize"][1]) / 2
        start, depth = (x, width) if current["vertical"] else (y, height)
        thickness = current["panelThickness"]
        assert depth > 0 and files["ownAcross"] > thickness, (files, current)
        room = max(thickness, 2 * min(middle - start, start + depth - middle))
        assert abs(files["acrossRoom"] - room) < 0.5, (files, current)
        assert abs(files["drawnAcross"] - min(files["ownAcross"], room)) < 0.5, files
        return (f"{files['ownAcross']:.0f} deep, drawn {files['drawnAcross']:.0f} on a {thickness:.0f} panel"
                f" in a {depth:.0f} window")

    # A segmented always-shown edge panel draws its own look along the whole
    # panel, as a segmented bar does: its band with its glow past the panel,
    # its decoration, its holographic panel; a segment adds only a Solid
    # background of its own.
    def segmented_panel_draws_its_whole_look():
        def host():
            return observations.get(("host", "bottom", ""), {})

        keys = ("visibilityMode", "rendererTier", "panelThemeId", "completeThemeId", "appearance",
                "panelDecoration", "hologramPanel", "pedestalShape", "hologramIcons", "iconAnimation",
                "panelGlow", "panelGlowReach", "segments")
        before = panel_call("dockConfiguration", "(s)", ("bottom",))
        kept = {key: before.get(key) for key in keys if before.get(key) is not None}
        growth = bool(before.get("magnificationEnabled", True))
        configure_global({"magnificationEnabled": False})
        configure("bottom", {"visibilityMode": "always", "rendererTier": "procedural2d", "panelThemeId": "",
                             "completeThemeId": "", "appearance": "glass", "panelDecoration": "",
                             "hologramPanel": False, "pedestalShape": "none", "hologramIcons": False,
                             "iconAnimation": "none", "panelGlow": 1.0, "panelGlowReach": 1.0,
                             "segments": [{"id": "main", "source": "inherited", "order": 0, "entryIds": [],
                                           "background": "inherited", "corners": "inherited",
                                           "padding": -1, "spacing": -1, "presentation": "open",
                                           "motionProfile": ""},
                                          {"id": "files", "source": "custom", "order": 1, "entryIds": [],
                                           "background": "solid", "color": "#883322", "corners": "capsule",
                                           "padding": -1, "spacing": -1, "presentation": "open",
                                           "motionProfile": ""}]})
        wait_for(lambda: host().get("segmented") is True and host().get("edgeBand") is True
                 and host().get("lookShown") is True and host().get("panelGlows") is True
                 and host().get("overflowHosting") is True and host().get("overflowReach", 0) >= 50,
                 "a segmented panel draws its band whole, its glow past itself")
        configure("bottom", {"panelDecoration": "raptor-hull"})
        wait_for(lambda: host().get("segmented") is True and host().get("lookName") == "panel-decoration"
                 and host().get("lookShown") is True, "a segmented panel wears its decoration")
        configure("bottom", {"panelDecoration": "", "hologramPanel": True})
        wait_for(lambda: host().get("segmented") is True and host().get("hologramPanel") is True
                 and host().get("lookName") != "panel-decoration" and host().get("lookShown") is True
                 and host().get("panelGlows") is True, "a segmented panel is drawn as a holographic panel")
        configure("bottom", kept)
        configure_global({"magnificationEnabled": growth})
        print("PASS: a segmented edge panel draws its band, glow, decoration and holographic panel whole",
              flush=True)

    # A panel that hides stays shown while Panel Studio edits it, and hides
    # again when the Studio closes.
    def studio_holds_a_hiding_panel_shown():
        def host():
            return observations.get(("host", "bottom", ""), {})

        def bottom_hidden():
            window_id = (host().get("nativeState") or {}).get("windowId")
            window = next((w for w in kwin_geometry()["windows"] if w["id"] == window_id), None)
            return window["hidden"] if window else None

        before = panel_call("dockConfiguration", "(s)", ("bottom",))
        kept = {key: before.get(key) for key in ("visibilityMode",) if before.get(key) is not None}
        # The pointer away from every edge: an auto-hiding panel stays
        # revealed while the pointer rests on it.
        motion([320, 100])
        # The settings take "auto-hide"; any other spelling falls back to
        # Always visible, and the panel would never hide.
        configure("bottom", {"visibilityMode": "auto-hide"})
        wait_for(lambda: host().get("mode") == "auto-hide" and bottom_hidden() is True,
                 "an auto-hiding panel hides with the pointer away")
        panel_call("showPanelSettings", "(s)", ("bottom",))
        studio = wait_for(lambda: next((w for w in kwin_geometry()["windows"] if w["app"] == "arch-dock"
                                        and w["caption"] == "Arch Dock Panel Studio"), None),
                          "Panel Studio open on the bottom panel")
        try:
            wait_for(lambda: bottom_hidden() is False and host().get("holdsShown") is True,
                     "the panel Panel Studio edits is held shown")
            deep = deep_segment_drawn_whole(False)
        finally:
            evidence_shot("studio-edits-a-hiding-panel")
        print(f"PASS: a deep Solid segment is drawn whole in a hiding panel's own window ({deep})", flush=True)
        kwin_geometry(studio["id"])
        wait_for(lambda: not any(w["id"] == studio["id"] for w in kwin_geometry()["windows"]), "Panel Studio closed")
        wait_for(lambda: bottom_hidden() is True and host().get("holdsShown") is False,
                 "with the Studio closed the panel hides again")
        configure("bottom", kept)
        print("PASS: a hiding panel stays shown while Panel Studio edits it", flush=True)

    # With the dock in the clear window over an always-shown panel (its icons
    # grow and its glow reaches past it), the folder's deep segment, opened,
    # takes its room from Plasma's window too.
    def deep_segment_whole_in_the_clear_window():
        keys = ("visibilityMode", "rendererTier", "panelThemeId", "completeThemeId", "appearance",
                "panelDecoration", "hologramPanel", "pedestalShape", "hologramIcons", "iconAnimation",
                "panelGlow", "panelGlowReach", "segments")
        before = panel_call("dockConfiguration", "(s)", ("bottom",))
        kept = {key: before.get(key) for key in keys if before.get(key) is not None}
        configure("bottom", {"visibilityMode": "always", "rendererTier": "procedural2d", "panelThemeId": "",
                             "completeThemeId": "", "appearance": "glass", "panelDecoration": "",
                             "hologramPanel": False, "pedestalShape": "none", "hologramIcons": False,
                             "iconAnimation": "none", "panelGlow": 1.0, "panelGlowReach": 1.0,
                             "segments": [dict(item, presentation="open") if item.get("id") == "files" else item
                                          for item in before.get("segments") or []]})
        try:
            deep = deep_segment_drawn_whole(True)
        finally:
            evidence_shot("deep-segment-in-the-clear-window")
        configure("bottom", kept)
        print(f"PASS: a deep Solid segment is drawn whole with the dock in the clear window ({deep})", flush=True)

    # Hide for maximized windows, used over a maximized window: in use, the
    # panel is neither hidden nor switched to always shown (which would make
    # the maximized window smaller), and a moment after it is left alone it
    # follows the windows again. The private desktop's pointer cannot bring a
    # hidden panel out, so the use is reported as the dock reports it.
    def used_cover_panel_over_a_maximized_window():
        caption = "Cover test window"

        def hiding():
            native_id = int(panel_call("dockConfiguration", "(s)", ("bottom",))["nativePanelId"])
            return call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                        (f"print(String(panelById({native_id}).hiding));",)).strip()

        def test_window():
            return next((w for w in kwin_geometry()["windows"]
                         if w["app"] == app_id and w["caption"] == caption), None)

        def use(held):
            assert panel_call("reportPanelInteractionGuards", "(sa{sv})",
                              ("bottom", values({"pointerInside": held})))

        def held():
            return bool(panel_call("panelInteractionGuards", "(s)", ("bottom",)).get("pointerInside"))

        def seen_for(seconds, in_use):
            # Every hiding Plasma's panel had, sampled every 50 ms; the dock
            # itself must not have reported otherwise meanwhile.
            seen = set()
            end = time.monotonic() + seconds
            while time.monotonic() < end:
                pump()
                assert held() == in_use, "the dock's own report replaced the use reported here"
                seen.add(hiding())
                time.sleep(0.05)
            return seen

        def activate():
            # A Wayland client cannot raise itself: KWin's scripting does it.
            source = root / "cover-test-activate.js"
            source.write_text('const w = workspace.windowList().find(w => w.caption === "' + caption
                              + '" && w.resourceClass === "' + app_id + '"); if (w) workspace.activeWindow = w;')
            plugin = "org.archdock.cover-test-activate"
            script = call("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting", "loadScript", "(ss)",
                          (str(source), plugin))
            assert script >= 0
            try:
                call("org.kde.KWin", "/Scripting/Script" + str(script), "org.kde.kwin.Script", "run")
            finally:
                call("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting", "unloadScript", "(s)", (plugin,))
            wait_for(lambda: (test_window() or {}).get("active"), "the test window active")

        # The window's frame, once it holds still. Maximized beside a shown
        # panel, a window leaves the panel its room on the panel's own edge,
        # whichever that is (not after a round trip through full screen:
        # see below).
        def settled_frame():
            def frame():
                window = test_window()
                return (window["x"], window["y"], window["width"], window["height"])
            first = frame()
            time.sleep(0.3)
            pump()
            return first if first[2] > 0 and first[3] > 0 and frame() == first else None

        # The maximized window's frame over the hidden panel: the whole screen.
        # In about one of ten hidings Plasma 6.8 gives up the panel's room but
        # does not commit that to its surface, and KWin goes on keeping it; a
        # window unmaximized and maximized again has Plasma commit it.
        def whole_frame():
            attempts = 6
            for attempt in range(attempts):
                deadline = time.monotonic() + 5
                while time.monotonic() < deadline:
                    frame = settled_frame()
                    if frame and frame[2:] == (screen_width, screen_height):
                        return frame
                    pump()
                # What the last one brought is looked at too.
                if attempt == attempts - 1:
                    break
                print(f"Plasma kept the hidden panel's room (window at {settled_frame()}); maximized anew", flush=True)
                test.unmaximize()
                wait_for(lambda: hiding() == "none", "with no maximized window the panel shows")
                test.maximize()
                activate()
                wait_for(lambda: hiding() == "autohide", "over a maximized window the panel hides")
            raise AssertionError(f"the maximized window never takes the whole screen: {settled_frame()}")

        before = panel_call("dockConfiguration", "(s)", ("bottom",))
        kept = {key: before.get(key) for key in ("visibilityMode",) if before.get(key) is not None}
        # The matrix may have left the panel on another edge.
        edge = str(before.get("edge", "bottom"))
        motion([screen_width // 2, screen_height // 2])
        # After a change of its settings Arch Dock goes over its Plasma
        # panels again (0.5, 2 and 5 s later) and decides a panel in use as
        # shown there; the use below starts once that is over.
        passes_over = []
        subscription = bus.signal_subscribe(None, "local.PanelWindow", "nativePanelRecoveryFinished", "/Control",
                                            None, Gio.DBusSignalFlags.NONE,
                                            lambda *_: passes_over.append(time.monotonic()))
        configured = time.monotonic()
        configure("bottom", {"visibilityMode": "cover"})
        # Made as one of the fixture's own windows, so that KWin names it as
        # the fixture (its resource class is the application's id).
        test = Gtk.ApplicationWindow(application=app, title=caption)
        banner = Gtk.Label()
        banner.set_markup("<span size='xx-large' weight='bold' foreground='white' background='#c01c28'>"
                          " TEST VIEW </span>")
        test.set_child(banner)
        test.set_default_size(480, 320)
        test.present()
        try:
            wait_for(lambda: test.get_mapped() and test_window(), "the test window mapped")
            test.maximize()
            activate()
            wait_for(lambda: hiding() == "autohide", "over a maximized window the panel hides")
            full = whole_frame()
            # The last pass comes 5 s after the change (a coarse timer may
            # fire a little early); one announced sooner was an earlier one's.
            wait_for(lambda: any(at - configured > 4.5 for at in passes_over),
                     "Arch Dock's passes over its Plasma panels after the change are over")

            # In use while two changes of the windows still call for it to
            # hide, then left alone: Plasma's hiding stays throughout, and
            # the maximized window keeps its whole size. The pictures of
            # both moments come before the checks, so that the code before
            # the fix shows them too.
            use(True)
            test.fullscreen()
            in_use = seen_for(1.0, True)
            test.unfullscreen()
            in_use |= seen_for(1.0, True)
            in_use_frame = wait_for(settled_frame, "the maximized window's frame settled")
            # Plasma's hiding just before and after each picture: taking one
            # must not have changed what it shows.
            around = {"in use": [hiding()]}
            evidence_shot("cover-panel-in-use")
            around["in use"].append(hiding())
            use(False)
            left_alone = seen_for(2.0, False)
            left_alone_frame = wait_for(settled_frame, "the maximized window's frame settled")
            around["left alone"] = [hiding()]
            evidence_shot("cover-panel-after-use")
            around["left alone"].append(hiding())
            seen = (f"in use {sorted(in_use)} at {in_use_frame}, left alone {sorted(left_alone)} at "
                    f"{left_alone_frame}, full {full}; before and after each picture {around}")
            print(f"Cover panel in use: {seen}", flush=True)
            assert in_use == {"autohide"}, f"in use, Plasma's panel hiding went {sorted(in_use)}: {seen}"
            assert in_use_frame == full, f"the maximized window made room for the panel in use: {seen}"
            assert left_alone == {"autohide"}, f"left alone, Plasma's panel hiding went {sorted(left_alone)}: {seen}"
            assert left_alone_frame == full, f"left alone, the maximized window kept room for the panel: {seen}"

            # Shown, then used while the window is maximized: it stays shown
            # in use, and hides once left alone.
            test.unmaximize()
            wait_for(lambda: hiding() == "none", "with no maximized window the panel shows")
            use(True)
            test.maximize()
            activate()
            shown = seen_for(1.0, True)
            assert shown == {"none"}, f"in use over the maximized window, Plasma's panel hiding went {sorted(shown)}"
            # Maximized beside the shown panel, the window leaves the panel its
            # room, so the size checks here see a panel on this edge. (Above,
            # after the round trip through full screen, KWin gave the window
            # its earlier size back: a panel shown then stood over it, which
            # only the checks on Plasma's hiding catch.)
            shown_frame = wait_for(settled_frame, "the maximized window's frame settled")
            assert shown_frame != full, f"the maximized window kept {full} beside the shown panel"
            left = time.monotonic()
            use(False)
            wait_for(lambda: hiding() == "autohide", "left alone, the panel hides again")
            assert time.monotonic() - left < 2.0, time.monotonic() - left
            assert whole_frame() == full, "the maximized window takes its whole size again"
        finally:
            bus.signal_unsubscribe(subscription)
            use(False)
            test.destroy()
            # Panel Studio's Apply refuses Always visible right after the
            # windows showed a panel hiding for maximized windows: Plasma is
            # already as asked, so the earlier hiding is read back (an older
            # fault, not this step's). The mode goes back with the call that
            # saves it, and configure then finds nothing to change.
            if kept.get("visibilityMode"):
                panel_call("setPanelVisibilityMode", "(ss)", ("bottom", kept["visibilityMode"]))
            configure("bottom", kept)
        print(f"PASS: a panel hiding for maximized windows stays as Plasma has it while used, and follows "
              f"the windows again once left alone ({edge} edge; maximized window {full[2]}x{full[3]} at "
              f"{full[0]},{full[1]} throughout, {shown_frame[2]}x{shown_frame[3]} at {shown_frame[0]},"
              f"{shown_frame[1]} beside the panel shown)", flush=True)

    # The compositor's window of Plasma's panel (the bottom one unless
    # another is named) along the edge it stands on: where it starts and
    # how long it is. Across the edge Plasma moves it itself (a panel moved
    # onto an edge where another panel keeps room stands beside that one
    # while the edit mode is open, and takes the room once it closes), so
    # that part is left out.
    def panel_window(edge, panel="bottom"):
        window_id = (observations.get(("host", panel, ""), {}).get("nativeState") or {}).get("windowId")
        frame = next(([w["x"], w["y"], w["width"], w["height"]] for w in kwin_geometry()["windows"]
                      if w["id"] == window_id), None)
        if frame is None:
            return None
        return [frame[1], frame[3]] if edge in ("left", "right") else [frame[0], frame[2]]

    # Plasma's hiding as it keeps it among a panel's settings (empty or 0
    # Always visible, 1 Auto-hide, 2 Dodge windows, 3 Windows go below;
    # Plasma's scripts name 0 and 3 alike) and KWin's panel windows (x, y,
    # width, height): a panel keeping room of its own is laid out beside the
    # room other panels keep, one keeping none may run over their corners.
    def hiding_and_panel_windows(panel="bottom"):
        native_id = int(panel_call("dockConfiguration", "(s)", (panel,))["nativePanelId"])
        stored = call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                      ("var views = ConfigFile('plasmashellrc', 'PlasmaViews'); "
                       f"print(String(ConfigFile(views, 'Panel {native_id}').readEntry('panelVisibility')));",)).strip()
        seen = kwin_geometry()
        windows = [[w["x"], w["y"], w["width"], w["height"]] for w in seen["windows"] if w.get("dock")]
        return f"Plasma's hiding {stored!r}, KWin's panel windows {windows}, room for maximized windows {seen.get('area')}"

    # An edge panel set to a length (Fit content off) is the dock all along:
    # Plasma's panel is that long, the dock fills it and its scene runs the
    # panel's length; with Fit content on the panel is as long as the dock.
    # The panel may stand on a side edge here, where its length is its
    # Height (its Width is then its thickness) and the screen's side is
    # shorter, so there it is set shorter than the side for the length to
    # show.
    def length_set_panel_is_the_dock_all_along():
        def host():
            return observations.get(("host", "bottom", ""), {})

        before = panel_call("dockConfiguration", "(s)", ("bottom",))
        edge = str(before.get("edge", "bottom"))
        length_key = "height" if edge in ("left", "right") else "width"
        length = 640 if edge in ("left", "right") else 720
        kept = {key: before.get(key) for key in ("dynamic", length_key) if before.get(key) is not None}
        configure("bottom", {"dynamic": False, length_key: length})
        wait_for(lambda: (panel_window(edge) or [0, 0])[1] == length,
                 f"Plasma's panel {length} px long along the {edge} edge, as its {length_key} says")
        # Judged once the dock has taken its length from the panel as it is
        # now: the dock takes a new length on the event after the panel's.
        wait_for(lambda: host().get("fillsPanel") is True
                 and length - 120 <= host().get("panelLength", 0) <= length
                 and abs(host().get("panelLength", 0) - host().get("settledAlong", -10)) < 2
                 and abs(host().get("sceneAlong", 0) - host().get("panelLength", 0)) < 2,
                 "a panel set to a length is the dock all along")
        # Wearing a decoration, its ends stay inside the length and the length settles.
        decoration = before.get("panelDecoration") or ""
        configure("bottom", {"panelDecoration": "raptor-hull"})
        wait_for(lambda: host().get("lookName") == "panel-decoration" and host().get("fillsPanel") is True
                 and 0 < host().get("panelLength", 0) < length
                 and abs(host().get("sceneAlong", 0) - host().get("panelLength", 0)) < 2,
                 "a decorated panel set to a length keeps its decoration's ends inside it")
        configure("bottom", {"panelDecoration": decoration})
        configure("bottom", {"dynamic": True})
        wait_for(lambda: host().get("fillsPanel") is False and host().get("panelLength", -1) == 0,
                 "with Fit content on the panel is as long as the dock")
        configure("bottom", kept)
        print(f"PASS: an edge panel set to a length is the dock all along ({edge} edge, {length_key} {length}, "
              f"Plasma's panel that long); Fit content on is as before", flush=True)

    # Panel Studio's Length set to Fill: Plasma's panel runs the whole edge,
    # the dock filling it, and made thicker it still does. A length of its
    # own longer than the screen's side: Plasma's panel ends at the screen's
    # end, and the panel keeps its own length. The panel has the plain look,
    # so the pictures show the fix alone. Each picture is taken once Plasma's
    # panel has settled, before its checks; a check that fails is reported
    # once everything is set back.
    def fill_and_a_longer_length_end_at_the_screens_end():
        def host():
            return observations.get(("host", "bottom", ""), {})

        def record():
            return panel_call("dockConfiguration", "(s)", ("bottom",))

        before = record()
        edge = str(before.get("edge", "bottom"))
        side = edge in ("left", "right")
        length_key, thickness_key = ("height", "width") if side else ("width", "height")
        whole = screen_height if side else screen_width

        # How thick Plasma's panel window is, its floating gap included.
        def thickness_shown():
            window_id = (host().get("nativeState") or {}).get("windowId")
            frame = next(([w["width"], w["height"]] for w in kwin_geometry()["windows"] if w["id"] == window_id),
                         None)
            return 0 if frame is None else frame[0] if side else frame[1]

        # Plasma's panel window once a change has settled: two readings half
        # a second apart agree.
        def settled():
            def same():
                first = panel_window(edge)
                time.sleep(0.5)
                pump()
                return first if first is not None and first == panel_window(edge) else None

            time.sleep(1)
            return wait_for(same, f"Plasma's panel settled on the {edge} edge", 20)

        # Along the whole edge as Plasma's Fill lays it out: from the edge's
        # start to its end, or to where another panel keeps its room (48 px
        # and its gap).
        def along_the_whole_edge():
            window = panel_window(edge)
            return bool(window) and window[0] == 0 and whole - 64 <= window[1] <= whole

        # Within the screen, nothing of it past either end, and as long as
        # the screen's side allows.
        def within_the_screen():
            window = panel_window(edge)
            return bool(window) and window[0] >= 0 and window[0] + window[1] <= whole and window[1] >= whole - 64

        failed = []

        def check(predicate, description):
            try:
                wait_for(predicate, description, 20)
            except AssertionError:
                failed.append(f"{description} (Plasma's panel window along the edge: {panel_window(edge)}, "
                              f"the record's lengthMode {record().get('lengthMode')!r}, "
                              f"{length_key} {record().get(length_key)})")

        kept = {key: before.get(key) for key in ("lengthMode", "dynamic", length_key, thickness_key)
                if before.get(key) is not None}
        own = {key: before.get(key) for key in plain_look if before.get(key) is not None}
        try:
            configure("bottom", plain_look)
            configure("bottom", {"lengthMode": "fill"})
            settled()
            evidence_shot("studio-fill")
            print("MEASURED: under Panel Studio's Fill, " + hiding_and_panel_windows(), flush=True)
            check(lambda: along_the_whole_edge() and host().get("fillsPanel") is True,
                  f"Panel Studio's Fill: Plasma's panel along the whole {edge} edge, {whole} px, the dock filling it")
            thin = thickness_shown()
            configure("bottom", {thickness_key: int(before.get(thickness_key) or 76) + 16})
            check(lambda: thickness_shown() > thin and along_the_whole_edge(),
                  "made thicker, Plasma's panel still along the whole edge")
            # Past the passes that put Arch Dock's panels back after a change.
            time.sleep(6)
            check(lambda: along_the_whole_edge() and record().get("lengthMode") == "fill",
                  "past Arch Dock's passes, Plasma's panel still along the whole edge, filling it")
            filled = panel_window(edge)

            configure("bottom", {"lengthMode": "fixed", length_key: 2000})
            settled()
            evidence_shot("longer-than-the-side")
            check(within_the_screen, f"a {length_key} of 2000 px: Plasma's panel ends at the screen's end")
            time.sleep(6)
            check(lambda: within_the_screen() and int(record().get(length_key)) == 2000,
                  "past Arch Dock's passes, Plasma's panel ends at the screen's end, the panel keeping its 2000 px")
            held = panel_window(edge)
        finally:
            configure("bottom", kept)
            configure("bottom", own)
        assert not failed, failed
        print(f"PASS: Panel Studio's Fill: Plasma's panel along the whole {whole} px {edge} edge {filled}, made "
              f"thicker too; a {length_key} of 2000 px: Plasma's panel within the screen {held}, the panel keeping "
              f"its 2000 px", flush=True)

    # Icons grown past an always-shown edge panel are drawn whole in Arch
    # Dock's see-through window, which takes the pointer only over the panel;
    # a panel that hides holds its icons whole inside itself; a panel Plasma
    # moved elsewhere draws its dock in itself.
    def grown_icons_past_the_panel():
        def host():
            return observations.get(("host", "bottom", ""), {})

        before = panel_call("dockConfiguration", "(s)", ("bottom",))
        kept = {key: before.get(key) for key in ("visibilityMode", "iconAnimation", "pedestalShape", "hologramIcons")
                if before.get(key) is not None}
        shared = {key: before.get(key) for key in ("magnification", "magnificationEnabled")
                  if before.get(key) is not None}
        configure("bottom", {"visibilityMode": "always", "pedestalShape": "none", "hologramIcons": False,
                             "iconAnimation": "none"})
        configure_global({"magnificationEnabled": True, "magnification": 2.4})

        # An observation of the settings asked for, not of the ones before.
        def shows(mode, magnifying, animation):
            current = host()
            return (current.get("mode") == mode and current.get("magnifying") is magnifying
                    and current.get("animation") == animation
                    and (not magnifying or abs(current.get("magnification", 0) - 2.4) < 0.01))

        wait_for(lambda: shows("always", True, "none") and host().get("overflowHosting") is True
                 and host().get("shownInside") is True,
                 "grown icons drawn past an always-shown panel, which takes the pointer only over itself")

        configure("bottom", {"visibilityMode": "dodge"})
        wait_for(lambda: shows("dodge", True, "none") and host().get("overflowHosting") is False,
                 "a panel that hides draws its icons in itself")
        # The matrix may have left the panel on another edge.
        edge_now = str(panel_call("dockConfiguration", "(s)", ("bottom",)).get("edge", "bottom"))

        def hovered():
            current = entry("bottom")
            if not current.get("inputPoint"):
                return None
            motion(native_point(current["hostSize"], current["inputPoint"], edge=edge_now,
                                current_target=lambda: (entry("bottom")["hostSize"], entry("bottom")["inputPoint"])))
            sample = entry("bottom").get("sample", 0)
            observed = wait_for(lambda: entry("bottom") if entry("bottom").get("sample", 0) > sample else None,
                                "fresh observation of the hovered icon")
            return observed if observed.get("hovered") and observed.get("visualScale", 1) > 1.001 else None

        first = wait_for(hovered, "an icon of a panel that hides grows when hovered")
        room = first["growthRoom"]
        held = min(2.4, room / max(first["baseSize"] / 2, first["restReach"]))
        assert room > 0, first

        # It grows over its animation; once grown it is as large as its panel
        # holds it whole.
        def settled():
            current = hovered()
            return current if current and abs(current["visualScale"] - held) < 0.02 else None

        grown = wait_for(settled, f"the hovered icon grown to {held:.3f}, as far as its panel holds it")
        assert grown["visualScale"] * grown["restReach"] <= room + 0.5, grown
        motion([320, 100])

        configure("bottom", {"visibilityMode": "always"})
        configure_global({"magnificationEnabled": False})
        wait_for(lambda: shows("always", False, "none") and host().get("overflowHosting") is False,
                 "icons that do not grow stay in the panel")
        configure("bottom", {"iconAnimation": "jump"})
        # Jump hops 0.28 of a cell and stretches 1.06: past the panel when
        # that reaches past half its thickness (DockWindowPolicy.iconReachPast).
        jumping = wait_for(lambda: host() if shows("always", False, "jump") and host().get("hop", 0) > 0 else None,
                           "the hop's room known")
        thickness = float(jumping["panelThickness"])
        hops_past = jumping["cell"] / 2 * jumping["swell"] + jumping["hop"] - thickness / 2 > 0.5
        wait_for(lambda: host().get("overflowHosting") is hops_past,
                 f"a hop drawn past a {thickness:.0f} px panel only when it reaches past it ({hops_past})")

        configure("bottom", {"iconAnimation": "none"})
        configure_global({"magnificationEnabled": True, "magnification": 2.4})
        wait_for(lambda: shows("always", True, "none") and host().get("overflowHosting") is True,
                 "grown again past the panel")
        native_id = int(panel_call("dockConfiguration", "(s)", ("bottom",))["nativePanelId"])

        def plasma_location(location):
            call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                 (f"panelById({native_id}).location = '{location}';",))

        # Arch Dock puts a panel Plasma moved back where it saved it, at once:
        # the dock's move into its panel is counted rather than sampled. On a
        # slow machine the panel can be back before its dock was told of the
        # move; Plasma then moves it again.
        inside_before = host().get("insideCount", 0)
        moved_at = 0.0

        def drawn_inside():
            nonlocal moved_at
            if host().get("insideCount", 0) > inside_before:
                return True
            if time.monotonic() - moved_at > 5:
                plasma_location("top" if edge_now != "top" else "bottom")
                moved_at = time.monotonic()
            return False

        wait_for(drawn_inside, "a panel Plasma moved elsewhere draws its dock in itself", 30)
        plasma_location(edge_now)
        wait_for(lambda: host().get("overflowHosting") is True, "put back, it is drawn past the panel again")

        configure_global(shared or {"magnificationEnabled": True, "magnification": 1.65})
        configure("bottom", kept)
        print("PASS: grown icons are drawn past an always-shown panel and held whole in one that hides; "
              "a panel Plasma moved draws in itself", flush=True)

    # A panel's look with nothing on it but its icons: one group, the panel's
    # own; no tiles, stands, holograms, decoration, glow or motion. The
    # pictures of a fix are taken so, the fix alone in them.
    plain_look = {"pedestalShape": "none", "hologramIcons": False, "panelDecoration": "",
                  "hologramPanel": False, "iconAnimation": "none", "panelGlow": 0.0, "iconGlow": 0.0,
                  "iconTileGlow": 0.0, "pedestalGlow": 0.0, "iconTilesEnabled": False,
                  "segments": [{"id": "main", "source": "inherited", "order": 0, "entryIds": [],
                                "background": "inherited", "corners": "inherited",
                                "padding": -1, "spacing": -1, "presentation": "open",
                                "motionProfile": ""}]}

    # Plasma's own edit mode on or off, and a Plasma panel's own settings
    # (its context menu's Show Panel Configuration, opened by Plasma's
    # script; the same call closes them again).
    def plasma_edit_mode(on):
        call("org.kde.plasmashell", "/PlasmaShell", "org.freedesktop.DBus.Properties", "Set", "(ssv)",
             ("org.kde.PlasmaShell", "editMode", GLib.Variant("b", on)))

    def plasma_panel_settings(native_id):
        call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
             (f"panelById({native_id}).showConfigurationInterface();",))

    def plasma_edits_of_the_panel_are_kept():
        # The bottom panel, set to a length of its own and centred, is moved
        # to the edge across, made 16 px thicker and aligned to the start of
        # that edge in Plasma's own edit mode: Arch Dock leaves it there while
        # the editing goes on, and when it ends the panel takes the edge, the
        # thickness and the alignment as its own settings, keeps the length
        # set for it and stays where Plasma shows it, growing with its icons
        # from there. Moved back with stands
        # under its icons, it draws its dock past itself along the edge it now
        # stands on, while the editing goes on and once it ends. Moved along
        # its edge with Plasma's position handle and given another length on
        # Plasma's ruler, it keeps that spot and takes the shorter of the
        # ruler's two limits as its length; Plasma's Fit content
        # becomes Fit content, and its Fill the panel's Fill, Plasma's panel
        # along the whole edge. Then a hiding set in the panel's own settings
        # becomes its Visibility, and Windows go below, which Arch Dock has no
        # Visibility for, is put back. Last, made thicker than it is long and
        # than 256 px on a side edge and moved back to a flat edge where
        # Plasma shows it as long as on the side edge, it keeps the thickness
        # and that length, neither turned. The panel has the plain look
        # throughout (stands only where they are the point), so the pictures
        # show the fix alone. Each editing's pictures are taken before
        # anything is checked, so that code without the fix shows what it does
        # too. Everything is set back afterwards.
        before = panel_call("dockConfiguration", "(s)", ("bottom",))
        native_id = int(before["nativePanelId"])
        kept = {key: before.get(key) for key in ("edge", "width", "height", "dynamic", "iconSize", "alignment",
                                                  "visibilityMode")
                if before.get(key) is not None}
        own = {key: before.get(key) for key in plain_look if before.get(key) is not None}

        def plasma(script):
            return str(call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                            (f"var p = panelById({native_id}); {script}",))).strip()

        # Where Plasma holds the panel: its edge, thickness, hiding and
        # alignment, its offset along the edge, its length mode and its two
        # length limits.
        def held():
            return json.loads(plasma("print(JSON.stringify({edge: String(p.location), thickness: p.height, "
                                     "hiding: String(p.hiding), alignment: String(p.alignment), offset: p.offset, "
                                     "lengthMode: String(p.lengthMode), "
                                     "limits: [p.minimumLength, p.maximumLength]}));"))

        # Its edge, thickness, hiding and alignment alone.
        def basics(now):
            return {key: now[key] for key in ("edge", "thickness", "hiding", "alignment")}

        # The hiding as Plasma keeps it among the panel's settings, which
        # tells Windows go below (3) from Always visible (0): Plasma's
        # scripts name both "none".
        def stored_hiding():
            return plasma("var views = ConfigFile('plasmashellrc', 'PlasmaViews'); "
                          f"print(String(ConfigFile(views, 'Panel {native_id}').readEntry('panelVisibility')));")

        def record():
            return panel_call("dockConfiguration", "(s)", ("bottom",))

        def host():
            return observations.get(("host", "bottom", ""), {})

        # Where along its edge Plasma shows the panel and how long: its
        # offset, length mode and limits, and its window; now, or as read
        # while an editing was open.
        def place_and_length():
            now = held()
            return {"offset": now["offset"], "lengthMode": now["lengthMode"], "limits": now["limits"],
                    "window": panel_window(now["edge"])}

        # The panel still where Plasma showed it while an editing was open,
        # the length set for it as the shorter of Plasma's limits and the
        # room it may grow into as the longer one, its window between them.
        def stays_there(then, set_length):
            now = place_and_length()
            shorter, longer = now["limits"]
            return (now["offset"] == then["offset"] and now["lengthMode"] == "custom" and shorter == set_length
                    and longer >= shorter and bool(now["window"]) and now["window"][0] == then["window"][0]
                    and shorter <= now["window"][1] <= longer)

        # The same once two readings agree (Plasma lays the panel out again a
        # moment after a change).
        def settled(description):
            return wait_for(lambda: (lambda first: first if first["window"] and first == place_and_length() else None)(
                place_and_length()), description)

        # The panel's own alignment for Plasma's on an edge: on a side edge
        # Plasma's left is its top, which Arch Dock calls the end.
        def own_alignment(edge, plasma_alignment):
            side = edge in ("left", "right")
            return {"left": "end" if side else "start",
                    "right": "start" if side else "end"}.get(plasma_alignment, "center")

        # How long Plasma shows a panel set to a length, worked out as Arch
        # Dock reads it: Plasma's own sum, its floating gap 8 px at each end.
        shown_length_sum = (
            "var area = screenGeometry(p.screen); var location = String(p.location);"
            "var side = location === 'left' || location === 'right' ? area.height : area.width;"
            "var gap = p.floating ? 16 : 0;"
            "var least = Math.max(10, Number(p.minimumLength));"
            "var most = Math.max(least, Math.min(Number(p.maximumLength), side - Number(p.offset)));"
            "print(JSON.stringify({shown: Math.min(Math.max(Number(p.length) + gap, least), most), "
            "content: Number(p.length), floating: Boolean(p.floating), side: side}));")

        # Arch Dock reads where Plasma holds the panel as the editing begins,
        # once the panel's dock has told it; the step then waits a moment, as
        # a person would, before changing the panel.
        def editing_noted():
            wait_for(lambda: panel_call("panelInteractionGuards", "(s)", ("bottom",)).get("editMode") is True,
                     "the panel's dock told Arch Dock that Plasma is editing the panel")
            time.sleep(0.5)

        def taken_or_report(predicate, description):
            try:
                return wait_for(predicate, description)
            except AssertionError:
                raise AssertionError(f"{description}: Plasma holds {held()}, the panel's settings say "
                                     f"{ {key: record().get(key) for key in list(kept) + ['offset']} }") from None

        # Past the passes that put Arch Dock's panels back after a change.
        # Before an editing too: Arch Dock reads where Plasma held the panel
        # only once such a pass is over, and takes nothing of a move made
        # before that reading (docs/KNOWN_LIMITATIONS.md).
        def past_the_passes():
            time.sleep(6)

        # One editing in Plasma's edit mode: the script run on the panel, a
        # picture while it is open, and once it is closed and Arch Dock has
        # had a moment to take the change (what it does not take it puts back
        # at once), a picture of the panel as it then stands. Returns where
        # Plasma held the panel while the editing was open.
        def edit_in_plasma(script, during_picture=None, after_picture=None):
            plasma_edit_mode(True)
            try:
                editing_noted()
                plasma(script)
                time.sleep(1.5)
                if during_picture:
                    evidence_shot(during_picture)
                now = held()
                during = dict(now, window=panel_window(now["edge"]))
            finally:
                plasma_edit_mode(False)
            time.sleep(2)
            if after_picture:
                evidence_shot(after_picture)
            return during

        # As the panel was, to be set back so afterwards.
        initial = basics(held())

        # Set to a length its icons fit in, and that the edge has room for,
        # and centred: Plasma's shorter limit is that length. The panel may
        # stand on a side edge here, where its length is its Height.
        own_length = 560
        length_key = "height" if initial["edge"] in ("left", "right") else "width"
        configure("bottom", dict(plain_look, visibilityMode="always", alignment="center", dynamic=False,
                                 **{length_key: own_length}))
        wait_for(lambda: host().get("segmented") is False, "the panel's icons alone, in one group")
        taken_or_report(lambda: (lambda now: now["alignment"] == "center" and now["lengthMode"] == "custom"
                                 and now["limits"][0] == own_length <= now["limits"][1])(held()),
                        f"the panel centred and at least {own_length} px long, as its settings say")
        start = held()
        across = "right" if start["edge"] in ("top", "bottom") else "bottom"
        side = across in ("left", "right")
        thicker = int(start["thickness"]) + 16
        assert start["hiding"] == "none", (start, kept)
        evidence_shot("plasma-edit-1-before")
        past_the_passes()
        during = edit_in_plasma(f"p.location = '{across}'; p.height = {thicker}; p.alignment = 'left';",
                                "plasma-edit-2-during", "plasma-edit-3-after")
        moved = {"edge": across, "thickness": thicker, "hiding": "none", "alignment": "left"}
        assert basics(during) == moved, ("Plasma's change did not last while the editing was open", during)
        assert during["window"], ("no compositor window of Plasma's panel", host().get("nativeState"))
        taken = taken_or_report(lambda: (lambda now: now if now.get("edge") == across else None)(record()),
                                "the panel takes the edge Plasma's edit mode moved it to")
        assert int(taken["width" if side else "height"]) == thicker, taken
        assert taken.get("visibilityMode") == "always", taken
        assert taken.get("alignment") == own_alignment(across, "left"), taken
        assert taken.get("dynamic") is False and int(taken["height" if side else "width"]) == own_length, (taken, during)
        wait_for(lambda: basics(held()) == moved and stays_there(during, own_length),
                 "the panel where Plasma showed it, the edge, thickness, alignment and its own length kept")
        past_the_passes()
        assert basics(held()) == moved and stays_there(during, own_length), (place_and_length(), during)

        # With stands under its icons the panel draws its dock past itself,
        # in Arch Dock's window along its edge. Moved back in Plasma's edit
        # mode, its dock is drawn past it along the edge it now stands on,
        # stands and all, while the editing goes on and once it ends.
        configure("bottom", {"pedestalShape": "column"})
        wait_for(lambda: host().get("overflowHosting") is True and host().get("overflowEdge") == across,
                 "a panel with stands draws its dock past itself along its edge")

        # Stands and all, whole in the window the dock is drawn in. Across
        # the edge that window ends with the screen on the edge the panel
        # stands on, where nothing past it could be seen. Where along the
        # edge it runs the screen's whole side, the dock itself stands on the
        # screen, and only what is drawn round it, the same at both of its
        # ends (its look's outline and soft glow, which near an end of the
        # edge reach past the screen's end), passes its ends; where it is
        # shorter, all that is drawn stays in it. Its stands take their room
        # inwards, not along the edge.
        def drawn_whole(edge):
            state = host()
            d, origin, along = state.get("drawnInWindow"), state.get("sceneOrigin"), state.get("sceneAlong")
            if not d or not origin or not along:
                return False
            side = edge in ("left", "right")
            first = origin[1] if side else origin[0]
            last = first + along
            drawn_first, drawn_last = (d[1], d[3]) if side else (d[0], d[2])
            room = d[5] if side else d[4]
            on_the_screen = first >= -1 and last <= room + 1
            round_it = abs((first - drawn_first) - (drawn_last - last)) <= 1
            whole_side = room >= (screen_height if side else screen_width) - 1
            in_the_window = drawn_first >= -1 and drawn_last <= room + 1
            inwards = {"left": d[2] <= d[4] + 1, "right": d[0] >= -1,
                       "top": d[3] <= d[5] + 1, "bottom": d[1] >= -1}[edge]
            return on_the_screen and round_it and (whole_side or in_the_window) and inwards

        # Judged once the dock is laid out for that moment: drawn past the
        # panel along the edge, in Plasma's edit mode or out of it as asked,
        # with the length it reads from its place in the panel taken from
        # that place as it is now and drawn that long, the same in two
        # reports in a row. The dock takes a new length on the event after
        # its place in the panel changes, so the first reports from a new
        # edge, or once the edit mode closes, still show the length it had.
        def laid_out(state, edge, editing):
            return (state.get("overflowHosting") is True and state.get("overflowEdge") == edge
                    and state.get("plasmaEditMode") is editing
                    and abs(state.get("panelLength", 0) - state.get("settledAlong", -10)) < 2
                    and abs(state.get("sceneAlong", 0) - state.get("panelLength", 0)) < 2)

        def layout(state):
            return [state.get(key) for key in ("drawnInWindow", "sceneOrigin", "sceneAlong", "panelLength",
                                               "settledAlong")]

        def drawn_whole_or_report(description, edge, editing, shot):
            last = {}

            def steady():
                state = host()
                if state.get("at") != last.get("at"):
                    now = laid_out(state, edge, editing)
                    last.update(at=state.get("at"), steady=now and last.get("laid_out") is True
                                and last.get("layout") == layout(state), laid_out=now, layout=layout(state),
                                earlier=last.get("layout"), earlier_at=last.get("at"),
                                earlier_laid_out=last.get("laid_out"))
                return last.get("steady", False)
            try:
                wait_for(lambda: steady() and drawn_whole(edge), description)
            except AssertionError:
                # The picture, and where the panel stands, show whether
                # anything drawn is really cut off.
                evidence_shot(shot)
                state = host()
                raise AssertionError(f"{description}: not so; left, top, right, bottom and window "
                                     f"{state.get('drawnInWindow')} on the {edge} edge, the dock from "
                                     f"{state.get('sceneOrigin')} {state.get('sceneAlong')} long along it "
                                     f"(in Arch Dock's window {state.get('overflowHosting')}, along the "
                                     f"{state.get('overflowEdge')} edge; panel length "
                                     f"{state.get('panelLength')}, from its place now "
                                     f"{state.get('settledAlong')}; Plasma's edit mode "
                                     f"{state.get('plasmaEditMode')}; Plasma holds it {held()} in "
                                     f"the window {panel_window(edge)} along the edge; the last report "
                                     f"judged, at {last.get('at')}, laid out {last.get('laid_out')}, "
                                     f"the one before it, at {last.get('earlier_at')}, laid out "
                                     f"{last.get('earlier_laid_out')}, both the same "
                                     f"{last.get('layout') == last.get('earlier')}: {last.get('layout')} "
                                     f"after {last.get('earlier')})") from None

        past_the_passes()
        plasma_edit_mode(True)
        try:
            editing_noted()
            plasma(f"p.location = '{start['edge']}';")
            wait_for(lambda: host().get("overflowHosting") is True
                     and host().get("overflowEdge") == start["edge"],
                     "a panel with stands moved in Plasma's edit mode draws its dock past itself along the "
                     "edge it now stands on")
            drawn_whole_or_report("the moved panel's dock drawn whole, stands and all", start["edge"], True,
                                  "plasma-edit-4-stands-during")
            time.sleep(0.5)
            evidence_shot("plasma-edit-4-stands-during")
            back = dict(held(), window=panel_window(start["edge"]))
        finally:
            plasma_edit_mode(False)
        moved = dict(moved, edge=start["edge"])
        taken_or_report(lambda: record().get("edge") == start["edge"],
                        "the panel with stands takes the edge it was moved back to")
        wait_for(lambda: basics(held()) == moved and stays_there(back, own_length)
                 and host().get("overflowHosting") is True and host().get("overflowEdge") == start["edge"],
                 "its dock drawn past the panel along its new edge, where Plasma showed it")
        drawn_whole_or_report("its dock drawn whole, stands and all, on its new edge", start["edge"], False,
                              "plasma-edit-5-stands-after")
        time.sleep(0.5)
        evidence_shot("plasma-edit-5-stands-after")
        configure("bottom", {"pedestalShape": "none"})

        # Moved along its edge with Plasma's position handle, its length
        # limits first dragged apart on Plasma's ruler (the length Plasma then
        # shows, its content with the edit mode's configure button in it,
        # measured against Plasma's own sum), then both at one length: the
        # panel keeps that spot and that length.
        own_offset = int(record().get("offset") or 0)
        offset = int(held()["offset"])
        past_the_passes()
        plasma_edit_mode(True)
        try:
            editing_noted()
            plasma("p.offset = 120; p.maximumLength = 900; p.minimumLength = 300;")
            time.sleep(1.5)
            plasma_sum = json.loads(plasma(shown_length_sum))
            window = panel_window(start["edge"])
            plasma("p.minimumLength = 500; p.maximumLength = 500;")
            time.sleep(1.5)
            evidence_shot("plasma-edit-6-spot-during")
            along = dict(held(), window=panel_window(start["edge"]))
        finally:
            plasma_edit_mode(False)
        time.sleep(2)
        evidence_shot("plasma-edit-7-spot-after")
        print(f"MEASURED: Plasma's panel window along its edge (start, length) {window} with its limits at 300 "
              f"and 900, Plasma's own sum {plasma_sum}", flush=True)
        assert window and window[1] == plasma_sum["shown"], \
            ("the length Plasma shows is not its own sum", window, plasma_sum)
        assert along["offset"] == 120 and along["limits"] == [500, 500], along
        taken_or_report(lambda: (lambda now: int(now.get("offset") or 0) - own_offset == 120 - offset
                                 and int(now["height" if start["edge"] in ("left", "right") else "width"]) == 500
                                 and now.get("dynamic") is False)(record()),
                        "the panel takes the spot and the length set on Plasma's ruler")
        wait_for(lambda: basics(held()) == moved and stays_there(along, 500),
                 "the panel where Plasma showed it, at least as long as set on the ruler")
        past_the_passes()
        assert basics(held()) == moved and stays_there(along, 500), (place_and_length(), along)

        # Plasma's Fit content becomes Fit content, and Plasma's Fill the
        # panel's Fill, which stays, Plasma's panel along the whole edge.
        # Plasma's Fit content after it fits the content again.
        edit_in_plasma("p.lengthMode = 'fit';")
        taken_or_report(lambda: record().get("dynamic") is True, "the panel takes Plasma's Fit content")
        wait_for(lambda: held()["lengthMode"] == "fit", "Plasma's Fit content kept")
        fitted = settled("where Plasma shows the panel fitting its content, settled")
        past_the_passes()
        assert held()["lengthMode"] == "fit" and place_and_length() == fitted, (held(), fitted)
        filled = edit_in_plasma("p.lengthMode = 'fill';", after_picture="plasma-fill-after-editing")
        assert filled["lengthMode"] == "fill", ("Plasma's Fill did not last while the editing was open", filled)
        taken_or_report(lambda: record().get("lengthMode") == "fill" and record().get("dynamic") is False,
                        "the panel takes Plasma's Fill")
        whole = screen_height if held()["edge"] in ("left", "right") else screen_width

        # Along the whole edge as Plasma's Fill lays it out: from the edge's
        # start to its end, or to where another panel keeps its room.
        def filling():
            window = panel_window(held()["edge"])
            return held()["lengthMode"] == "fill" and bool(window) and window[0] == 0 \
                and whole - 64 <= window[1] <= whole

        wait_for(filling, "Plasma's panel along the whole edge", 20)
        past_the_passes()
        assert filling(), (held(), panel_window(held()["edge"]))
        print("MEASURED: under Plasma's Fill, " + hiding_and_panel_windows(), flush=True)
        edit_in_plasma("p.lengthMode = 'fit';")
        taken_or_report(lambda: record().get("dynamic") is True and record().get("lengthMode") == "fit",
                        "the panel takes Plasma's Fit content again")
        wait_for(lambda: held()["lengthMode"] == "fit", "Plasma's Fit content kept")

        past_the_passes()
        plasma_panel_settings(native_id)
        try:
            wait_for(lambda: host().get("panelSettingsOpen") is True, "the panel's own settings opened")
            editing_noted()
            plasma("p.hiding = 'autohide';")
            time.sleep(1.5)
            assert held()["hiding"] == "autohide", held()
        finally:
            if host().get("panelSettingsOpen"):
                plasma_panel_settings(native_id)
            plasma_edit_mode(False)
        taken_or_report(lambda: record().get("visibilityMode") == "auto-hide",
                        "the panel takes the hiding its own Plasma settings set")
        past_the_passes()
        assert basics(held()) == dict(moved, hiding="autohide"), held()

        # Windows go below in the panel's own settings: Arch Dock has no
        # Visibility for it, so the panel hides itself again as its own
        # Visibility says.
        plasma_panel_settings(native_id)
        try:
            wait_for(lambda: host().get("panelSettingsOpen") is True, "the panel's own settings opened again")
            editing_noted()
            plasma("p.hiding = 'windowsgobelow';")
            time.sleep(1.5)
            assert stored_hiding() == "3", stored_hiding()
        finally:
            if host().get("panelSettingsOpen"):
                plasma_panel_settings(native_id)
            plasma_edit_mode(False)
        taken_or_report(lambda: stored_hiding() == "1" and held()["hiding"] == "autohide",
                        "Windows go below put back, the panel hiding itself again")
        assert record().get("visibilityMode") == "auto-hide", record()

        # A side panel Plasma makes thicker than it is long and thicker than
        # 256 px (its Panel Settings let a person make it up to half the
        # screen's width), then moves back to a flat edge: the panel keeps
        # the thickness and the length Plasma shows there, neither turned.
        # Plasma keeps one thickness for both directions and one length mode
        # for the panel. On a flat edge it shows the length limits it keeps
        # for flat edges, or, for a panel never on one before, those it keeps
        # for any edge, the side edge's: then its change gives neither size.
        # That case is played here, the limits set to the side edge's 200 on
        # the flat edge in the same editing. Always visible first, so that
        # the pictures show the panel.
        configure("bottom", {"visibilityMode": "always"})
        taken_or_report(lambda: held()["hiding"] == "none", "the panel always visible again")
        side_edge, flat_edge = (across, start["edge"]) if side else (start["edge"], across)
        past_the_passes()
        edit_in_plasma(f"p.location = '{side_edge}'; p.height = 300; p.lengthMode = 'custom'; "
                       "p.minimumLength = 200; p.maximumLength = 200;", None, "plasma-edit-8-thick-side")
        taken_or_report(lambda: (lambda now: now.get("edge") == side_edge and int(now.get("width") or 0) == 300
                                 and int(now.get("height") or 0) == 200 and now.get("dynamic") is False)(record()),
                        "the panel takes Plasma's side edge, 300 px thick and 200 long")
        past_the_passes()
        back = edit_in_plasma(f"p.location = '{flat_edge}'; p.minimumLength = 200; p.maximumLength = 200;",
                              "plasma-edit-9-thick-back-during", "plasma-edit-10-thick-back-after")
        assert back["edge"] == flat_edge and int(back["thickness"]) == 300 and back["lengthMode"] == "custom", \
            ("Plasma's move back did not last while the editing was open", back)
        assert back["window"], ("no compositor window of Plasma's panel", host().get("nativeState"))
        assert int(back["window"][1]) == 200, ("Plasma did not show the panel 200 long on the flat edge", back)
        taken_or_report(lambda: (lambda now: now.get("edge") == flat_edge and int(now.get("height") or 0) == 300
                                 and int(now.get("width") or 0) == back["window"][1]
                                 and now.get("dynamic") is False)(record()),
                        "the panel moved back keeps the thickness and the length Plasma shows, neither turned")
        wait_for(lambda: int(held()["thickness"]) == 300 and stays_there(back, 200),
                 "the panel where and as thick as Plasma showed it, at least as long")
        past_the_passes()
        assert int(held()["thickness"]) == 300 and stays_there(back, 200), (place_and_length(), back)

        configure("bottom", own)
        configure("bottom", dict(kept, offset=0))
        wait_for(lambda: basics(held()) == initial,
                 "the panel set back where it was")
        print("PASS: what Plasma's own edit mode and panel settings change of an edge panel's edge, thickness, "
              "hiding, alignment, spot along the edge and length stays and becomes its own settings, the panel "
              "staying where Plasma shows it and growing with its icons from there, Plasma's Fill along the whole edge; Windows go below "
              "is put back; a "
              "moved panel with stands draws its dock past itself along the edge it now stands on; a side panel "
              "made thicker than it is long and than 256 px keeps the thickness and the length Plasma shows when "
              "moved back to a flat edge where Plasma shows it as long as on the side edge", flush=True)

    # Two of Plasma's panels at the same end of one edge, each set to a
    # length: the later one stands past the earlier one, the length the
    # earlier one shows and 8 px more from that end, not over it. The bottom panel is
    # set 500 px long at the start of the bottom edge; a new panel, added on
    # a free edge as Panel Studio adds one, is moved to the start of the
    # bottom edge and set 400 px long. Both have the plain look, so the
    # picture shows the two panels alone; it is taken before anything is
    # checked, so that code without the fix shows what it does too. The new
    # panel is removed and the bottom panel set back afterwards.
    def plasma_panels_at_one_end_stand_side_by_side():
        before = panel_call("dockConfiguration", "(s)", ("bottom",))
        kept = {key: before.get(key) for key in ("edge", "width", "height", "dynamic", "alignment",
                                                  "visibilityMode", "offset")
                if before.get(key) is not None}
        own = {key: before.get(key) for key in plain_look if before.get(key) is not None}
        # Its thickness, which on a side edge is its Width.
        thickness = int(before["width" if before.get("edge") in ("left", "right") else "height"])
        side_by_side = dict(plain_look, edge="bottom", visibilityMode="always", alignment="start",
                            dynamic=False, height=thickness, offset=0)

        # Where Plasma holds a panel: its edge, alignment, offset along the
        # edge and length mode.
        def held(panel):
            native_id = int(panel_call("dockConfiguration", "(s)", (panel,))["nativePanelId"])
            return json.loads(str(call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell",
                                       "evaluateScript", "(s)",
                                       (f"var p = panelById({native_id}); print(JSON.stringify({{"
                                        "edge: String(p.location), alignment: String(p.alignment), "
                                        "offset: p.offset, lengthMode: String(p.lengthMode)}));",))).strip())

        configure("bottom", dict(side_by_side, width=500))
        free_edge = next(edge for edge in ("top", "left", "right")
                         if edge not in panel_call("occupiedScreenEdges"))
        second = panel_call("createNativePanel", "(ss)", (free_edge, "launcher"))
        assert second, f"no new edge panel on the {free_edge} edge"
        try:
            # A new panel's dock reports once Plasma has loaded it.
            wait_for(lambda: observations.get(("host", second, "")), "the new panel's dock reports", seconds=30)
            # Thicker than the first one, so that Plasma's room on the edge goes
            # to it: the first one, which kept it before, gives it up, or KWin
            # would stand this panel past the first one's room, off the edge.
            configure(second, dict(side_by_side, width=400, height=thickness + 16))

            # Both panels as Plasma holds them, with their windows along the
            # edge, once both stand at the start of the bottom edge set to a
            # length and two readings agree (Plasma lays a panel out again a
            # moment after a change).
            def placed():
                now = {panel: dict(held(panel), window=panel_window("bottom", panel))
                       for panel in ("bottom", second)}
                return now if all(state["edge"] == "bottom" and state["alignment"] == "left"
                                  and state["lengthMode"] == "custom" and state["window"]
                                  for state in now.values()) else None

            try:
                shown = wait_for(lambda: (lambda first: first if first == placed() else None)(placed()),
                                 "both panels at the start of the bottom edge, each set to a length", seconds=30)
            except AssertionError:
                # KWin's panel windows as they are, to tell a panel standing
                # elsewhere from one whose window was not matched to its dock,
                # and where Plasma and Arch Dock's own settings have the two,
                # to tell which of the three did not follow.
                print("KWin's panel windows: " + json.dumps(
                    [w for w in kwin_geometry()["windows"] if w.get("dock")]), flush=True)
                print("Plasma's and Arch Dock's: " + json.dumps(
                    {panel: [held(panel), {key: panel_call("dockConfiguration", "(s)", (panel,)).get(key)
                                           for key in ("edge", "alignment", "width", "height", "offset")}]
                     for panel in ("bottom", second)}), flush=True)
                raise
            time.sleep(1)
            evidence_shot("side-by-side-1-two-panels")
            first, later = shown["bottom"], shown[second]
            assert first["offset"] == 8, ("the first panel not 8 px in from the start of the edge", first)
            assert first["window"][1] >= 500, ("the first panel shorter than set", first)
            assert abs(later["offset"] - (8 + first["window"][1] + 8)) <= 1, \
                ("the later panel not past the first one", first, later)
            assert later["window"][0] >= first["window"][0] + first["window"][1], \
                ("the later panel's window over the first one's", first, later)
        finally:
            removal = panel_call("removePanel", "(s)", (second,))
            assert removal["success"], removal
            wait_for(lambda: panel_window("bottom", second) is None, "the new panel gone", seconds=30)
            configure("bottom", own)
            configure("bottom", kept)
            wait_for(lambda: held("bottom")["edge"] == kept.get("edge", "bottom"),
                     "the bottom panel set back on its edge", seconds=30)
        print(f"PASS: two of Plasma's panels at the start of one edge, each set to a length, stand side by side, "
              f"the later one {later['offset']} px in, past the first one ({first['window'][1]} px long from "
              f"{first['window'][0]}), not over it", flush=True)

    # An edge panel set shorter than its icons need: Plasma's panel grows with
    # them into the free room on its edge, the icons at full size; with the
    # most icons it takes (20), more than this small screen's edge has room
    # for, they are drawn smaller, every one inside the panel and the panel on
    # the screen, also with a side panel at the edge's far end, and one more
    # is refused. A panel listed after one that fits its content, at
    # the same corner, stands past the length that one shows. Pictures are
    # taken before the checks, and a check that fails is reported once
    # everything is set back. On the top edge.
    def panels_grow_with_their_icons():
        icons = ("system-file-manager", "utilities-terminal", "internet-web-browser", "accessories-calculator",
                 "applications-graphics", "applications-games", "applications-multimedia", "applications-office",
                 "accessories-text-editor", "help-browser")
        before = panel_call("dockConfiguration", "(s)", ("bottom",))
        kept = {key: before.get(key) for key in ("edge", "width", "height", "lengthMode", "dynamic", "alignment",
                                                  "visibilityMode", "offset")
                if before.get(key) is not None}
        own = {key: before.get(key) for key in plain_look if before.get(key) is not None}
        thickness = int(before["width" if before.get("edge") in ("left", "right") else "height"])
        at_the_start = dict(plain_look, edge="top", visibilityMode="always", alignment="start", height=thickness,
                            offset=0)
        pinned = {}
        failed = []

        def host(panel="bottom"):
            return observations.get(("host", panel, ""), {})

        def entries():
            return panel_call("dockEntriesForPanel", "(ss)", ("bottom", "hybrid"))

        def pinned_there():
            return sum(1 for row in entries() if row["pinned"])

        def fixtures(count):
            urls = []
            for number in range(len(pinned) + 1, len(pinned) + count + 1):
                name = "Row fixture " + str(number)
                path = root / "data/applications" / f"org.archdock.rowfixture{number}.desktop"
                path.write_text("[Desktop Entry]\nType=Application\nName=" + name + "\nExec=/usr/bin/true\nIcon="
                                + icons[number % len(icons)] + "\n")
                urls.append((name, path))
            return urls

        def pin(count):
            added = fixtures(count)
            assert panel_call("pinDockUrls", "(as)", ([path.as_uri() for _, path in added],))
            pinned.update(added)
            wait_for(lambda: set(pinned) <= {row["displayName"] for row in entries()},
                     f"{len(pinned)} row fixtures pinned", 20)

        def unpin(names):
            for row in entries():
                if row["displayName"] in names:
                    assert panel_call("togglePinnedDockEntry", "(s)", (row["appId"],))
            for name in names:
                pinned.pop(name, None)
            wait_for(lambda: not any(row["displayName"] in names for row in entries()), "row fixtures unpinned", 20)

        # The panel's window along the edge and the dock in it, once two
        # readings a second apart agree.
        def settled(panels=("bottom",)):
            def now():
                return {panel: (panel_window("top", panel), host(panel).get("rowFit"),
                                host(panel).get("iconEnds"), host(panel).get("sceneAlong"))
                        for panel in panels}

            # Every icon there is stands in the bottom panel's row: Plasma can
            # take seconds to make many new ones.
            def same():
                first = now()
                time.sleep(1)
                pump()
                return first if (all(state[0] and state[2] for state in first.values()) and first == now()
                                 and host().get("entryCount") == len(entries())
                                 and not any(host(panel).get("growsNow") for panel in panels)
                                 and (host().get("panelLength") == 0 or abs(
                                     host().get("panelLength", 0) - host().get("settledAlong", 0)) < 2)) else None

            time.sleep(1)
            return wait_for(same, "the panels along the top edge settled", 30)

        def check(holds, description, seen):
            if not holds:
                failed.append((description, seen))

        def icons_inside(state):
            window, _, ends, along = state
            return ends[0] >= -1 and ends[1] <= along + 1 and along <= window[1] + 1

        second = ""
        try:
            configure("bottom", dict(at_the_start, dynamic=False, width=120))
            pin(6)
            short = settled()["bottom"]
            evidence_shot("grows-1-more-icons-than-its-length")
            check(short[0][1] > 120 + 60 and short[1] == 1 and icons_inside(short),
                  "a panel set to 120 px with more icons as long as they need, at full size", short)
            asked_at = time.time() * 1000
            pin(1)
            longer = settled()["bottom"]
            shrunk = [dip for dip in host().get("rowFitDips") or [] if dip[0] > asked_at]
            check(not shrunk, "no icon drawn smaller while the panel grew for one more (when, ms, how small)", shrunk)
            check(longer[0][1] > short[0][1] + 20 and longer[0][0] == short[0][0] and longer[1] == 1,
                  "one more icon: the panel longer by its place, starting where it did", (short, longer))

            pin(20 - pinned_there())
            whole = settled()["bottom"]
            most = len(entries())
            refused = panel_call("pinDockUrls", "(as)", ([path.as_uri() for _, path in fixtures(1)],))
            time.sleep(1)
            check(not refused and len(entries()) == most and pinned_there() == 20,
                  "a twenty-first icon refused", (refused, most, len(entries())))
            evidence_shot("grows-2-more-icons-than-the-edge")
            check(icons_inside(whole) and 0 < whole[1] < 1 and whole[0][0] >= 0
                  and whole[0][0] + whole[0][1] <= screen_width,
                  "more icons than the edge has room for: all drawn, smaller, inside the panel on the screen", whole)
            free_edge = next(edge for edge in ("right", "left")
                             if edge not in panel_call("occupiedScreenEdges"))
            second = panel_call("createNativePanel", "(ss)", (free_edge, "launcher"))
            assert second, f"no new edge panel on the {free_edge} edge"
            wait_for(lambda: host(second), "the new panel's dock reports", seconds=30)
            configure(second, dict(plain_look, visibilityMode="always"))
            beside = settled()["bottom"]
            check(icons_inside(beside) and beside[0][0] >= 0 and beside[0][0] + beside[0][1] <= screen_width,
                  f"with a panel on the {free_edge} edge: still all inside, on the screen", beside)

            unpin([name for name in pinned if int(name.split()[-1]) > 6])
            settled()
            configure("bottom", {"lengthMode": "fit"})
            configure(second, dict(at_the_start, dynamic=False, width=200))
            try:
                wait_for(lambda: panel_window("top", second) and str(
                    panel_call("dockConfiguration", "(s)", (second,)).get("edge")) == "top",
                    "the second panel on the top edge", seconds=30)
            except AssertionError as late:
                raise AssertionError(("the second panel is not known on the top edge", host(second).get("nativeState"),
                                      host(second).get("nativeBounds"), kwin_geometry()["windows"])) from late
            both = settled(("bottom", second))
            evidence_shot("grows-3-two-panels-at-one-corner")
            first_window, later_window = both["bottom"][0], both[second][0]
            check(first_window[1] > 200 and later_window[0] >= first_window[0] + first_window[1],
                  "a panel after one that fits its content stands past the length that one shows", both)
        finally:
            if second:
                removal = panel_call("removePanel", "(s)", (second,))
                assert removal["success"], removal
                wait_for(lambda: panel_window("top", second) is None, "the new panel gone", seconds=30)
            unpin(list(pinned))
            configure("bottom", own)
            configure("bottom", kept)
        assert not failed, failed
        print(f"PASS: a panel set to 120 px is {short[0][1]} px long with its icons and {longer[0][1]} px with one "
              f"more; with 20 icons, the most it takes, they are drawn {whole[1]:.2f} times their size, all inside the panel "
              f"{whole[0]} on the screen; a panel after one that fits its content starts at {later_window[0]} px, "
              f"past that one's end at {first_window[0] + first_window[1]} px", flush=True)

    folder_app_ids = {}

    def entry(panel):
        return next((value for (kind, owner, _), value in observations.items()
                     if kind == "entry" and owner == panel
                     and (value["app"] == folder_app_ids.get(panel)
                          or any(row["title"].startswith("Interaction ") for row in value["windows"]))), {})

    def folder_window(panel):
        # The open folder, whichever window shows it: a free panel opens Along
        # the dock, Fan, Arc, Stack and Ring on a path; Grid,
        # and every layout of an edge panel, open a popup.
        track = observations.get(("folderTrack", panel, ""), {})
        popup = observations.get(("folder", panel, ""), {})
        return track if track.get("visible") and not popup.get("visible") else popup

    def popup(panel):
        return observations.get(("popup", panel, ""), {})

    def opened(panel):
        state = panel_call("panelPresentationState", "(s)", (panel,))
        return (state.get("surfaceState") == "open"
                and state.get("transitionState") == "idle"
                and state.get("hostPhase") == "revealed")

    def click_entry(panel, edge=None, button=273):
        def hovered_target():
            current = entry(panel)
            if not current.get("inputPoint"):
                return None

            # A native panel can still settle to its applet's minimum
            # thickness after a placement change (the folder matrix asks for
            # 92 px, Plasma grows it to 108). Target the entry where it is
            # now, not where the first sample saw it.
            def latest():
                nonlocal current
                current = entry(panel) or current
                return current["hostSize"], current["inputPoint"]

            point = native_point(current["hostSize"], current["inputPoint"], edge=edge,
                                 current_target=latest)
            lib.ei_device_pointer_motion_absolute(devices[2], *point)
            lib.ei_device_frame(devices[2], lib.ei_now(context))
            sync_input()
            # native_point() pumps compositor/QML observations before the
            # movement. Only a sample after the EIS acknowledgement can prove
            # this pointer target is hovered, particularly after an edge move.
            acknowledged_sample = entry(panel).get("sample", 0)
            # Two such samples agree: right after a change of theme the icon can
            # be pressed for a moment where the new platform's front, still
            # loading, covers it afterwards.
            for _ in range(2):
                observed = wait_for(lambda: entry(panel) if entry(panel).get("sample", 0) > acknowledged_sample else None,
                                    "fresh applet pointer observation")
                acknowledged_sample = observed["sample"]
                if not (observed.get("hovered") and observed.get("pointerAccepted")
                        and observed["center"] == current["center"]
                        and observed["inputPoint"] == current["inputPoint"]):
                    return None
            return point

        try:
            point = wait_for(hovered_target, "target applet icon received pointer hover")
        except AssertionError:
            print("Pointer targeting failure:", kwin_geometry(), flush=True)
            raise
        click(point, button)

    def stays_put(panel):
        # Whether the panel's icon stands still in its window. Changed
        # settings can still move the dock from the panel into the
        # see-through window over it or back, and a menu open on the icon
        # closes with that.
        places = []
        for _ in range(4):
            pump()
            time.sleep(0.12)
            current = entry(panel)
            places.append((current.get("hostSize"), [round(value) for value in current.get("center", [])]))
        return places[0][0] is not None and all(place == places[0] for place in places)

    def run_folder_matrix():
        import math
        import subprocess
        import shutil
        from PySide6.QtGui import QImage
        backend_owner = call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
                             "GetNameOwner", "(s)", ("org.archdock.ArchDock",))
        folder = root / "Folder fixture"
        folder.mkdir()
        for index in range(5):
            (folder / f"Document {index}.txt").write_text("Private folder acceptance document.\n")
        marker = root / "logs/opened-document"
        handler = root / "document-handler.py"
        # Written whole and then renamed, so the marker exists only with its text.
        handler.write_text("import os, pathlib, sys\nmarker = pathlib.Path(" + repr(str(marker)) + ")\n"
                           "part = marker.with_name(marker.name + '.part')\n"
                           "part.write_text(sys.argv[1])\nos.replace(part, marker)\n")
        desktop_id = "org.archdock.folderfixture.desktop"
        applications = root / "data/applications"
        applications.mkdir(exist_ok=True)
        (applications / desktop_id).write_text(
            "[Desktop Entry]\nType=Application\nName=Private folder document handler\n"
            f"Exec=/usr/bin/python3 {handler} %u\nMimeType=text/plain;inode/directory;\nNoDisplay=true\n")
        (root / "config/mimeapps.list").write_text(
            f"[Default Applications]\ntext/plain={desktop_id};\ninode/directory={desktop_id};\n")
        subprocess.run(["update-desktop-database", str(applications)], check=True)
        assert panel_call("pinDockUrls", "(as)", ([folder.as_uri()],))
        assert panel_call("pinPanelUrls", "(sas)", (free_panel, [folder.as_uri()]))
        for panel in ("bottom", free_panel):
            configure(panel, {"type": "hybrid", "presentationMode": "open", "collapseMechanism": "open",
                              "folderExpandOnClick": True})
            rows = panel_call("dockEntriesForPanel", "(ss)", (panel, "hybrid"))
            folder_app_ids[panel] = next(row["appId"] for row in rows
                if row.get("isFolder") and row["displayName"] == folder.name)

        def folder_popup(panel):
            return folder_window(panel)

        def shown_shape(layout, free=True):
            # The shape the dock shows for a saved folder shape: an Arc opens
            # along the dock of a curved free panel and as a fan on an edge
            # panel; the others open as named.
            if layout in ("arc", "track"):
                return "track" if free else "fan"
            return layout

        def convex_hull(points):
            # The convex outline round the points, in order.
            ordered = sorted(set((round(p[0], 3), round(p[1], 3)) for p in points))
            if len(ordered) < 3:
                return ordered

            def turn(o, a, b):
                return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
            lower, upper = [], []
            for point in ordered:
                while len(lower) >= 2 and turn(lower[-2], lower[-1], point) <= 0:
                    lower.pop()
                lower.append(point)
            for point in reversed(ordered):
                while len(upper) >= 2 and turn(upper[-2], upper[-1], point) <= 0:
                    upper.pop()
                upper.append(point)
            return lower[:-1] + upper[:-1]

        def inside_polygon(point, polygon):
            inside = False
            for i in range(len(polygon)):
                a, b = polygon[i], polygon[i - 1]
                if (a[1] > point[1]) != (b[1] > point[1]) and \
                        point[0] < (b[0] - a[0]) * (point[1] - a[1]) / (b[1] - a[1]) + a[0]:
                    inside = not inside
            return inside

        def folder_point(panel, child_name=None, icon=False):
            # Where a child stands (its stand's base on a band), or with
            # `icon` its icon's middle, where a click lands on it.
            def target():
                current = folder_popup(panel)
                if not current.get("visible") or (child_name and child_name not in current["items"]):
                    return None
                points = current.get("icons") if icon and child_name and child_name in (current.get("icons") or {}) else current["items"]
                return current["rect"][2:], points[child_name] if child_name else [0, 0]
            return native_point([], [], current_target=target)

        def verify_capture(panel, count, names):
            layout = folder_popup(panel)["layout"]
            path = root / "logs" / f"folder-{panel}-{layout}-{count}-{str(names).lower()}.png"
            wait_for(lambda: path.exists()
                and folder_popup(panel).get("capture", {}).get("path") == str(path)
                and folder_popup(panel).get("capture", {}).get("saved") is True,
                "native folder pixels captured and saved")
            image = QImage(str(path))
            assert not image.isNull() and image.hasAlphaChannel(), path
            transparent = sum(image.pixelColor(x, y).alpha() == 0
                for y in range(image.height()) for x in range(image.width()))
            painted = sum(image.pixelColor(x, y).alpha() > 0
                for y in range(image.height()) for x in range(image.width()))
            assert transparent > image.width() * image.height() / 3 and painted > 100, (path, transparent, painted)
            evidence = os.environ.get("ARCHDOCK_SCENE_EVIDENCE_DIR")
            if evidence:
                target = pathlib.Path(evidence)
                target.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, target / path.name)
            return path

        layouts = ["fan", "grid", "arc", "ring"]

        # Where the free panel's folder stands on the screen, relative to the
        # dock's drawn centre, and how to put it at a given angle and open it.
        def host():
            return observations.get(("host", free_panel, ""), {})

        def desktop_origin():
            state = host()
            return native_point(state["rect"][2:], [0, 0])

        def folder_and_centre():
            icon, state = entry(free_panel), host()
            origin = desktop_origin()
            folder = (origin[0] + icon["center"][0], origin[1] + icon["center"][1])
            centre = (origin[0] + state["center"][0], origin[1] + state["center"][1])
            return folder, centre

        def angle_of(folder, centre):
            return math.degrees(math.atan2(folder[1] - centre[1], folder[0] - centre[0])) % 360

        def wrap(value):
            return (value + 540) % 360 - 180

        def turn_folder_to(target):
            # A tilted platform turns its icons faster or slower on screen
            # than the layout angle changes: measure that response.
            gain = 1.0
            for _ in range(8):
                wait_for(lambda: entry(free_panel) and host().get("center"), "folder and dock centre observed")
                current = angle_of(*folder_and_centre())
                error = wrap(target - current)
                angle = float(panel_call("dockConfiguration", "(s)", (free_panel,))["layoutAngle"])
                requested = int(round(wrap(angle + max(-170.0, min(170.0, error / gain)))))
                if abs(error) < 6 or requested == int(round(angle)):
                    return
                before = entry(free_panel)["center"]
                configure(free_panel, {"layoutAngle": requested})
                wait_for(lambda: entry(free_panel).get("center") != before, "folder moved along the ring")
                time.sleep(0.3)
                moved = wrap(angle_of(*folder_and_centre()) - current)
                if abs(moved) > 0.5:
                    gain = moved / wrap(requested - angle)
            # The last move may have landed it: the same criterion, once more.
            if abs(wrap(target - angle_of(*folder_and_centre()))) < 6:
                return
            raise AssertionError(("folder could not be placed", target, angle_of(*folder_and_centre())))

        def click_folder():
            def hovered_target():
                current = entry(free_panel)
                if not current.get("inputPoint"):
                    return None
                point = native_point(current["hostSize"], current["inputPoint"])
                lib.ei_device_pointer_motion_absolute(devices[2], *point)
                lib.ei_device_frame(devices[2], lib.ei_now(context))
                sync_input()
                acknowledged = entry(free_panel).get("sample", 0)
                observed = wait_for(lambda: entry(free_panel) if entry(free_panel).get("sample", 0) > acknowledged
                                    else None, "fresh applet pointer observation")
                # A true-3D icon's projected rectangle breathes with its
                # hover motion, so its centre is compared within pixels.
                near = math.hypot(observed["center"][0] - current["center"][0],
                                  observed["center"][1] - current["center"][1]) < 4
                return point if observed.get("hovered") and observed.get("pointerAccepted") and near else None
            point = wait_for(hovered_target, "folder icon hovered")
            click(point, 272)

        def centre_dock():
            # The free panel's dock in the middle of the screen, measured on
            # the dock as drawn after its last change: its host window is the
            # size of the screen, placed at the panel's x and y. It glides
            # there, so it counts as drawn once it stood still for a while: a
            # slow machine draws the way in few steps, each reported for long.
            for _ in range(5):
                since = changed_at.get(free_panel, 0) + 300
                seen = {"centre": None, "from": 0.0}

                def settled():
                    state = host()
                    if not state.get("center") or state.get("at", 0) < since:
                        return None
                    centre = tuple(round(value, 1) for value in state["center"])
                    if centre != seen["centre"]:
                        seen["centre"], seen["from"] = centre, time.monotonic()
                        return None
                    return state if time.monotonic() - seen["from"] > 0.7 else None

                state = wait_for(settled, "dock drawn as configured", seconds=20)
                origin = desktop_origin()
                dx = screen_width / 2 - (origin[0] + state["center"][0])
                dy = screen_height / 2 - (origin[1] + state["center"][1])
                if abs(dx) < 3 and abs(dy) < 3:
                    return
                current = panel_call("dockConfiguration", "(s)", (free_panel,))
                configure(free_panel, {"x": int(round(current["x"] + dx)), "y": int(round(current["y"] + dy))})
            raise AssertionError("the dock could not be centred on the screen")

        def run_folder_anchor_matrix():
            # A curved free panel, flat, baked and in true 3D: each
            # layout opens at the clicked folder, away from the dock, wherever
            # the folder stands on the ring, and covers no icon of the dock.
            # Fan, Arc, Stack and Ring are the panel's own shapes there
            #; Grid is a popup, on the plane of a 3D panel
            # like the others; Along the dock follows the dock's curve.
            panel = free_panel
            evidence = pathlib.Path(os.environ.get("ARCHDOCK_SCENE_EVIDENCE_DIR") or str(root / "logs"))
            evidence.mkdir(parents=True, exist_ok=True)
            positions = [("right", 0), ("bottom", 90), ("left", 180), ("top", 270), ("diagonal", 315)]
            scenarios = [("baked2.5d", "ring-platform-blue", {}, layouts + ["track"]),
                         ("true3d", "mesh-platform-cyan", {"scene3DCameraPitch": 60}, layouts + ["track"]),
                         ("procedural2d", "", {}, layouts + ["track"])]
            icon_size = float(panel_call("dockConfiguration", "(s)", (panel,))["iconSize"])
            rows, failures, notes = [], [], []

            def check_track(tier, position):
                # "Along the dock": the children stand on the dock's own curve
                # outside it, beside the folder, clear of every dock icon.
                state = wait_for(lambda: observations.get(("folderTrack", panel, ""), {})
                    if observations.get(("folderTrack", panel, ""), {}).get("visible")
                    and not observations.get(("folderTrack", panel, ""), {}).get("opening")
                    and observations.get(("folderTrack", panel, ""), {}).get("layout") == "track"
                    and len(observations.get(("folderTrack", panel, ""), {}).get("shown", [])) >= 3 else None,
                    "folder open along the dock")
                folder, centre = folder_and_centre()
                left, top = native_point(state["rect"][2:], [0, 0])
                children = [(left + state["items"][name][0], top + state["items"][name][1])
                            for name in sorted(state["shown"], key=lambda n: int(n.rsplit("-", 1)[1]))]
                outward = (folder[0] - centre[0], folder[1] - centre[1])
                length = math.hypot(*outward) or 1
                outward = (outward[0] / length, outward[1] / length)
                nearest = min(math.hypot(c[0] - folder[0], c[1] - folder[1]) for c in children)
                middle = (sum(c[0] for c in children) / len(children) - folder[0],
                          sum(c[1] for c in children) / len(children) - folder[1])
                facing = (middle[0] * outward[0] + middle[1] * outward[1]) / (math.hypot(*middle) or 1)
                origin = desktop_origin()
                icons = [(origin[0] + value["center"][0], origin[1] + value["center"][1])
                         for (kind, owner, _), value in list(observations.items())
                         if kind == "entry" and owner == panel]
                # The folder itself counts: the children stand clear of it too.
                # Measured on the panel's plane: a tilted ring is drawn as an
                # oval whose vertical distances the tilt shortens, and the
                # dock's own icons outline that oval, so their spread undoes
                # the squash.
                squash = 1.0
                if len(icons) >= 3:
                    xs, ys = [i[0] for i in icons], [i[1] for i in icons]
                    squash = min(1.0, max(0.3, (max(ys) - min(ys)) / ((max(xs) - min(xs)) or 1)))
                clearance = min(math.hypot(c[0] - i[0], (c[1] - i[1]) / squash) for c in children for i in icons)
                gaps = [math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(children, children[1:])]
                row = {"tier": tier, "position": position, "layout": "track",
                       "folder": [round(v, 1) for v in folder], "dockCentre": [round(v, 1) for v in centre],
                       "outward": [round(v, 3) for v in outward], "popup": [left, top] + state["rect"][2:],
                       "nearest": round(nearest, 1), "facing": round(facing, 3),
                       "clearance": round(clearance, 1), "squash": round(squash, 3),
                       "gaps": [round(g, 1) for g in gaps],
                       "children": [[round(v, 1) for v in c] for c in children]}
                rows.append(row)
                problems = []
                # On a 3D panel the curve keeps clear of the panel as drawn,
                # its band and icons, so it starts a little further out.
                # A child stands its own cell's reach outside the curve (its
                # names or its stand never reach back over the dock), so the
                # first one begins that much further from the folder.
                start = (icon_size * 2 + 24 + state["pitch"] * 1.5 if tier == "true3d"
                         else icon_size + 16 + state["pitch"] / 2 + 10) + icon_size * 3
                if nearest > start:
                    problems.append("the contents do not start at the folder")
                # The children's middle lies outward of the folder, unless the
                # curve wraps the dock: a curve that keeps clear only by
                # reaching half-way round stands beside the folder on both
                # sides, and its middle falls back towards the dock's centre.
                # Angles on the ring itself: a tilted ring's drawn oval is unsquashed first.
                turns = [math.atan2((c[1] - centre[1]) / squash, c[0] - centre[0]) for c in children]
                # The smallest arc holding every child: all the way round
                # less the widest empty gap between neighbours.
                ordered = sorted(turns)
                arc_gaps = [b - a for a, b in zip(ordered, ordered[1:])] + [ordered[0] + 2 * math.pi - ordered[-1]] if ordered else []
                spread = 2 * math.pi - max(arc_gaps) if arc_gaps else 0
                if facing < 0.3 and spread < 2.4:
                    problems.append("the contents do not stand outside the dock")
                if clearance < icon_size * 0.9:
                    problems.append("a child overlaps an icon of the dock")
                if gaps and (max(gaps) > state["pitch"] * 1.15 or min(gaps) < state["pitch"] * 0.6):
                    problems.append("the children are not spaced along the curve")
                if problems:
                    failures.append(dict(row, problems=problems))
                print("FOLDER ANCHOR " + ("FAIL" if problems else "PASS") + ": "
                      + json.dumps({k: row[k] for k in ("tier", "position", "layout", "nearest", "facing", "clearance")}
                                   | {"problems": problems}), flush=True)
                escape()
                wait_for(lambda: not observations.get(("folderTrack", panel, ""), {}).get("visible"),
                         "folder along the dock closed")

            def check_shape(tier, position, layout):
                # A free panel's own folder shape: it opens
                # from the folder along the way the folder faces out of the
                # dock - the screen leaves room for it here, so it never turns
                # - drawn as defined, and no child covers an icon
                # of the dock.
                state = wait_for(lambda: folder_popup(panel) if folder_popup(panel).get("visible")
                    and not folder_popup(panel).get("opening") and folder_popup(panel).get("layout") == layout
                    and folder_popup(panel).get("shapeInfo") and len(folder_popup(panel).get("shown", [])) >= 2
                    else None, layout + " folder open")
                folder, centre = folder_and_centre()
                left, top = native_point(state["rect"][2:], [0, 0])
                info = state["shapeInfo"]

                def on_screen(point):
                    return (left + point["x"], top + point["y"])

                def distance(a, b):
                    return math.hypot(a[0] - b[0], a[1] - b[1])

                children = [(left + state["items"][name][0], top + state["items"][name][1])
                            for name in sorted(state["shown"], key=lambda n: int(n.rsplit("-", 1)[1]))]
                outward = (folder[0] - centre[0], folder[1] - centre[1])
                length = math.hypot(*outward) or 1
                outward = (outward[0] / length, outward[1] / length)
                way = (info["direction"]["x"], info["direction"]["y"])
                facing = way[0] * outward[0] + way[1] * outward[1]
                origin = desktop_origin()
                icons = [(origin[0] + value["center"][0], origin[1] + value["center"][1])
                         for (kind, owner, _), value in list(observations.items())
                         if kind == "entry" and owner == panel and value["app"] != folder_app_ids[panel]]
                clearance = min(distance(c, i) for c in children for i in icons) if icons else 1e9
                row = {"tier": tier, "position": position, "layout": layout,
                       "folder": [round(v, 1) for v in folder], "dockCentre": [round(v, 1) for v in centre],
                       "outward": [round(v, 3) for v in outward], "window": [left, top] + state["rect"][2:],
                       "direction": [round(v, 3) for v in way], "turn": info["turn"], "facing": round(facing, 3),
                       "clearance": round(clearance, 1), "shape": info,
                       "children": [[round(v, 1) for v in c] for c in children]}
                problems = []
                edge = tier == "true3d"
                near = icon_size * 2 + 24 if edge else icon_size * 0.75 + 12
                if edge:
                    # On a 3D panel every shape lies on the panel's own tilted
                    # plane, keeps clear of the panel as drawn, starts beside
                    # the folder and may turn to do both. Drawn foreshortened,
                    # a circle is an oval and distances shrink with depth, so
                    # what is checked is what is seen: no child over the dock,
                    # the shape beside the folder, each shape's own look.
                    hull = convex_hull(icons + [folder])
                    over = [c for c in children if inside_polygon(c, hull)]
                    nearest = min(distance(c, folder) for c in children)
                    mean = (sum(c[0] for c in children) / len(children) - folder[0],
                            sum(c[1] for c in children) / len(children) - folder[1])
                    out = (mean[0] * outward[0] + mean[1] * outward[1]) / (math.hypot(*mean) or 1)
                    pitch = state.get("pitch") or icon_size
                    row.update({"nearest": round(nearest, 1), "outwardOfFolder": round(out, 3),
                                "overDock": len(over)})
                    if over:
                        problems.append("a child stands over the dock")
                    if layout != "ring" and nearest > near + 2 * pitch:
                        problems.append("the shape does not start beside the folder")
                    if layout in ("fan", "arc", "grid") and out < 0:
                        problems.append("the shape does not open away from the dock")
                    if layout == "fan":
                        # A sector opening from beside the folder, drawn
                        # foreshortened on the panel's plane.
                        apex = on_screen(info["apex"]) if info.get("apex") else None
                        row["apexFromFolder"] = round(distance(apex, folder), 1) if apex else None
                        if apex is None or distance(apex, folder) > near:
                            problems.append("the fan's apex is not at the folder")
                        if not state.get("outlineDrawn"):
                            problems.append("the fan's outline is not drawn")
                    elif layout == "grid":
                        # Children only, at most two rows of three at once.
                        if len(children) > 6:
                            problems.append("the grid holds more than two rows of three at once")
                        if state.get("outlineDrawn"):
                            problems.append("the grid has a border")
                    elif layout == "ring":
                        if not state.get("outlineDrawn"):
                            problems.append("the ring is not drawn")
                        # Beside the dock on the side with more of the screen;
                        # a dock in the middle may open either way.
                        middle = on_screen(info["centre"])
                        if inside_polygon(middle, hull):
                            problems.append("the ring does not stand outside the dock")
                        if abs(centre[0] - screen_width / 2) > 8:
                            roomy = 1 if centre[0] <= screen_width / 2 else -1
                            if (middle[0] - centre[0]) * roomy <= 0:
                                problems.append("the ring does not open on the side of the dock with more of the screen")
                else:
                    if info["turn"] != 0:
                        problems.append("the shape turned although the screen has room")
                    # A true-3D panel opens its shapes from the platform's rim
                    # beside the folder, the way out of the platform as drawn.
                    # Flat and baked panels open from the folder icon along
                    # its outward direction.
                    edge = tier == "true3d"
                    if layout != "ring" and facing < (0.6 if edge else 0.95):
                        problems.append("the shape does not open along the folder's outward direction")
                    near = icon_size * 2 + 24 if edge else icon_size * 0.75 + 12
                    if layout == "fan":
                        apex = on_screen(info["apex"])
                        radii = [distance(c, apex) for c in children]
                        row["apexFromFolder"] = round(distance(apex, folder), 1)
                        row["radii"] = [round(r, 1) for r in radii]
                        if distance(apex, folder) > near:
                            problems.append("the fan's apex is not at the folder")
                        if max(radii) - min(radii) > 1.5:
                            problems.append("the children do not stand on the fan's arc")
                        # The angle between the fan's middle and each child, seen
                        # from the apex.
                        spread = max(abs(math.degrees(math.atan2(
                            way[0] * (c[1] - apex[1]) - way[1] * (c[0] - apex[0]),
                            way[0] * (c[0] - apex[0]) + way[1] * (c[1] - apex[1])))) for c in children)
                        if spread > info["opening"] / 2 + 1:
                            problems.append("a child stands outside the fan's edges")
                        if not state.get("outlineDrawn"):
                            problems.append("the fan's small panel is not drawn")
                    elif layout == "arc":
                        middle = on_screen(info["centre"])
                        radii = [distance(c, middle) for c in children]
                        row["centreFromFolder"] = round(distance(middle, folder), 1)
                        row["radii"] = [round(r, 1) for r in radii]
                        if distance(middle, folder) > (near if edge else 6):
                            problems.append("the arc is not centred on the folder")
                        if max(radii) - min(radii) > 1.5:
                            problems.append("the children are not at one distance from the folder")
                        mean = (sum(c[0] for c in children) / len(children) - middle[0],
                                sum(c[1] for c in children) / len(children) - middle[1])
                        if (mean[0] * way[0] + mean[1] * way[1]) / (math.hypot(*mean) or 1) < 0.98:
                            problems.append("the arc is not symmetric about the folder's outward direction")
                    else:
                        middle = on_screen(info["centre"])
                        radii = [distance(c, middle) for c in children]
                        row["radii"] = [round(r, 1) for r in radii]
                        if max(radii) - min(radii) > 1.5:
                            problems.append("the children are not on one circle")
                        # A ring opens beside the dock on the side with more of
                        # the screen, from the dock's rim there.
                        dock_radius = distance(folder, centre)
                        if distance(middle, centre) <= dock_radius + info["radius"] - 6:
                            problems.append("the ring does not stand outside the dock")
                        roomy = 1 if centre[0] <= screen_width / 2 else -1
                        if (middle[0] - centre[0]) * roomy <= 0:
                            problems.append("the ring does not open on the side of the dock with more of the screen")
                        if not state.get("outlineDrawn"):
                            problems.append("the ring is not drawn")
                if clearance < icon_size * 0.9:
                    problems.append("a child covers an icon of the dock")
                rows.append(row)
                if problems:
                    failures.append(dict(row, problems=problems))
                print("FOLDER ANCHOR " + ("FAIL" if problems else "PASS") + ": "
                      + json.dumps({k: row[k] for k in ("tier", "position", "layout", "turn", "facing", "clearance")}
                                   | {"problems": problems}), flush=True)
                escape()
                wait_for(lambda: not folder_popup(panel).get("visible"), layout + " folder closed")

            # Neighbours on the ring, so "covers no dock icon" has icons to
            # cover.
            neighbours = []
            for index, icon in enumerate(("applications-system", "utilities-terminal", "system-file-manager",
                                          "preferences-system", "help-browser", "accessories-text-editor")):
                desktop = root / "data/applications" / ("org.archdock.anchors" + str(index) + ".desktop")
                desktop.write_text("[Desktop Entry]\nType=Application\nName=Neighbour " + str(index)
                                   + "\nExec=/usr/bin/true\nIcon=" + icon + "\n")
                neighbours.append(desktop.as_uri())
            assert panel_call("pinPanelUrls", "(sas)", (panel, neighbours))
            wait_for(lambda: len([1 for (kind, owner, _) in list(observations) if kind == "entry"
                                  and owner == panel]) >= 7, "folder and six neighbours on the dock")
            configure(panel, {"folderSpeed": 80, "folderEasing": "outCubic"})
            for tier, theme, extra, scenario_layouts in scenarios:
                configure(panel, dict({"layout": "ring", "layoutRadius": 150, "layoutAngle": 0,
                    "rendererTier": tier, "panelThemeId": theme, "completeThemeId": theme,
                    "panelRotationMode": "none"}, **extra))
                centre_dock()
                for position, target in positions:
                    turn_folder_to(target)
                    for layout in scenario_layouts:
                        configure(panel, {"folderLayout": layout})
                        click_folder()
                        shown = shown_shape(layout)
                        if shown == "track":
                            check_track(tier, position)
                            continue
                        if shown in ("fan", "ring") or (shown == "grid" and tier == "true3d"):
                            check_shape(tier, position, shown)
                            continue
                        state = wait_for(lambda: folder_popup(panel) if folder_popup(panel).get("visible")
                            and not folder_popup(panel).get("opening") and folder_popup(panel).get("layout") == shown
                            and len(folder_popup(panel).get("shown", [])) >= 3 else None, "anchored folder open")
                        folder, centre = folder_and_centre()
                        width, height = state["rect"][2:]
                        left, top = native_point([width, height], [0, 0])
                        outward = (folder[0] - centre[0], folder[1] - centre[1])
                        length = math.hypot(*outward) or 1
                        outward = (outward[0] / length, outward[1] / length)
                        nearest = (min(max(folder[0], left), left + width), min(max(folder[1], top), top + height))
                        gap = math.hypot(folder[0] - nearest[0], folder[1] - nearest[1])
                        middle = (left + width / 2 - folder[0], top + height / 2 - folder[1])
                        facing = (middle[0] * outward[0] + middle[1] * outward[1]) / (math.hypot(*middle) or 1)
                        # The children a person sees: on the path and inside the popup.
                        children = [(left + state["items"][name][0], top + state["items"][name][1])
                                    for name in state["shown"]
                                    if 0 <= state["items"][name][0] < width and 0 <= state["items"][name][1] < height]
                        behind = [round((c[0] - folder[0]) * outward[0] + (c[1] - folder[1]) * outward[1], 1)
                                  for c in children]
                        origin = desktop_origin()
                        covered = [value["app"] for (kind, owner, _), value in list(observations.items())
                                   if kind == "entry" and owner == panel and value["app"] != folder_app_ids[panel]
                                   and left <= origin[0] + value["center"][0] <= left + width
                                   and top <= origin[1] + value["center"][1] <= top + height]
                        row = {"tier": tier, "position": position, "layout": layout,
                               "folder": [round(v, 1) for v in folder], "dockCentre": [round(v, 1) for v in centre],
                               "outward": [round(v, 3) for v in outward], "popup": [left, top, width, height],
                               "gap": round(gap, 1), "facing": round(facing, 3), "childDepth": behind,
                               "children": [[round(v, 1) for v in c] for c in children], "coveredIcons": covered}
                        rows.append(row)
                        problems = []
                        if gap > icon_size * 0.75 + 16:
                            problems.append("the popup does not start at the clicked folder")
                        if facing < 0.3:
                            problems.append("the popup does not open away from the dock")
                        if min(behind) < -0.3 * icon_size:
                            problems.append("children stand behind the folder, over the dock")
                        # Grid keeps the popup beside the folder: on a tilted
                        # baked or 3D ring a neighbour can stand on that side, under
                        # The popup. Recorded, an open point; on a
                        # flat panel it fails.
                        if covered and tier != "procedural2d":
                            notes.append(dict(row, note="the popup covers icons of a tilted dock"))
                        elif covered:
                            problems.append("the popup covers icons of the dock")
                        if problems:
                            failures.append(dict(row, problems=problems))
                        print("FOLDER ANCHOR " + ("FAIL" if problems else "NOTE" if covered else "PASS") + ": "
                              + json.dumps({k: row[k] for k in ("tier", "position", "layout", "gap", "facing", "coveredIcons")}
                                           | {"problems": problems}), flush=True)
                        escape()
                        wait_for(lambda: not folder_popup(panel).get("visible"), "anchored folder closed")
            (evidence / "folder-anchor-geometry.json").write_text(json.dumps(rows, indent=1))
            (evidence / "folder-anchor-notes.json").write_text(json.dumps(notes, indent=1))
            assert not failures, "folder anchoring failed in %d of %d cases: %s" % (
                len(failures), len(rows), json.dumps(failures)[:4000])
            print(f"PASS: {len(rows)} folder openings anchored at the clicked icon, outward; "
                  f"{len(rows) - len(notes)} cover no dock icon, {len(notes)} Grid popups on a tilted dock "
                  "cover a neighbour (noted)", flush=True)

        def run_folder_layout_matrix():
            """ADREP-TASK-003 evidence: every folder layout on the owner's free
            circle (Free panel 13: a flat circle, Futuristic, radius 180,
            icons 52) with folders of 3, 8 and 24 items, the folder at five
            positions. Each opening is kept as a picture of the dock and the
            open folder where they stand on the screen, with a report of where
            the children stood. ARCHDOCK_FOLDER_PHASE names the run (before,
            after); nothing is checked here.
            """
            from PySide6.QtGui import QColor, QPainter
            phase = os.environ.get("ARCHDOCK_FOLDER_PHASE", "after")
            evidence = (pathlib.Path(os.environ.get("ARCHDOCK_SCENE_EVIDENCE_DIR") or str(root / "logs"))
                        / "folder-layouts" / phase)
            evidence.mkdir(parents=True, exist_ok=True)
            # Neighbours on the ring, as on a real dock.
            icons = ("applications-system", "utilities-terminal", "system-file-manager",
                     "preferences-system", "help-browser", "accessories-text-editor")
            uris = []
            for index, icon in enumerate(icons):
                desktop = root / "data/applications" / ("org.archdock.layouts" + str(index) + ".desktop")
                desktop.write_text("[Desktop Entry]\nType=Application\nName=Neighbour " + str(index)
                                   + "\nExec=/usr/bin/true\nIcon=" + icon + "\n")
                uris.append(desktop.as_uri())
            assert panel_call("pinPanelUrls", "(sas)", (free_panel, uris))
            configure(free_panel, {"layout": "circular", "layoutRadius": 180, "layoutAngle": 0,
                                   "rendererTier": "procedural2d", "panelThemeId": "", "completeThemeId": "",
                                   "appearance": "futuristic", "iconSize": 52, "panelRotationMode": "none",
                                   "folderSpeed": 80, "folderEasing": "outCubic", "folderShowNames": True})
            centre_dock()
            positions = [("right", 0), ("bottom", 90), ("left", 180), ("top", 270), ("diagonal", 315)]
            layouts = os.environ.get("ARCHDOCK_FOLDER_LAYOUTS", "track,fan,grid,arc,ring").split(",")
            counts = [int(value) for value in os.environ.get("ARCHDOCK_FOLDER_COUNTS", "3,8,24").split(",")]
            rows = []
            # Each folder window numbers its own openings.
            last_shot = {window: observations.get(("folderShot", free_panel, window), {}).get("serial", 0)
                         for window in ("track", "popup")}

            def open_state(layout):
                for kind in ("folderTrack", "folder"):
                    current = observations.get((kind, free_panel, ""), {})
                    if current.get("visible") and not current.get("opening") and current.get("layout") == layout:
                        return dict(current, kind=kind)
                return None

            def closed():
                return not any(observations.get((kind, free_panel, ""), {}).get("visible")
                               for kind in ("folderTrack", "folder"))

            def compose(name, state, shot, dock):
                dock_origin = desktop_origin()
                scene = host()["sceneOrigin"]
                dock_at = (dock_origin[0] + scene[0], dock_origin[1] + scene[1])
                window = native_point(shot["windowSize"], [0, 0])
                folder_at = (window[0] + shot["origin"][0], window[1] + shot["origin"][1])
                dock_image, folder_image = QImage(dock["path"]), QImage(shot["path"])
                canvas = QImage(screen_width, screen_height, QImage.Format.Format_ARGB32)
                canvas.fill(QColor("#0b1020"))
                painter = QPainter(canvas)
                painter.drawImage(int(round(dock_at[0])), int(round(dock_at[1])), dock_image)
                painter.drawImage(int(round(folder_at[0])), int(round(folder_at[1])), folder_image)
                painter.end()
                left = max(0, int(min(dock_at[0], folder_at[0])) - 30)
                top = max(0, int(min(dock_at[1], folder_at[1])) - 30)
                right = min(screen_width, int(max(dock_at[0] + dock_image.width(),
                                                  folder_at[0] + folder_image.width())) + 30)
                bottom = min(screen_height, int(max(dock_at[1] + dock_image.height(),
                                                    folder_at[1] + folder_image.height())) + 30)
                target = evidence / (name + ".png")
                canvas.copy(left, top, right - left, bottom - top).save(str(target))
                return target, window, (left, top, right - left, bottom - top)

            for count in counts:
                for child in folder.iterdir():
                    child.unlink()
                for index in range(count):
                    (folder / f"Document {index}.txt").write_text("Private folder layout document.\n")
                for position, target in positions:
                    turn_folder_to(target)
                    for layout in layouts:
                        configure(free_panel, {"folderLayout": layout})
                        dock = wait_for(lambda: observations.get(("panelCapture", free_panel, ""))
                            if observations.get(("panelCapture", free_panel, ""), {}).get("saved")
                            and observations[("panelCapture", free_panel, "")]["at"]
                            >= changed_at.get(free_panel, 0) else None,
                            "dock drawn as it is now")
                        click_folder()
                        shown = shown_shape(layout)
                        state = wait_for(lambda: open_state(shown) if open_state(shown)
                            and len(open_state(shown).get("items", {})) == count else None,
                            f"{layout} folder of {count} open at {position}")
                        window_kind = "track" if state["kind"] == "folderTrack" else "popup"
                        shot = wait_for(lambda: observations.get(("folderShot", free_panel, window_kind))
                            if observations.get(("folderShot", free_panel, window_kind), {}).get("serial", 0)
                            > last_shot[window_kind]
                            and observations[("folderShot", free_panel, window_kind)].get("saved") else None,
                            "picture of the open folder")
                        last_shot[window_kind] = shot["serial"]
                        name = f"{layout}-{count}-{position}"
                        picture, window, crop = compose(name, state, shot, dock)
                        folder_at, centre = folder_and_centre()
                        shown = sorted(state.get("shown", []), key=lambda n: int(n.rsplit("-", 1)[1]))
                        rows.append({"layout": layout, "count": count, "position": position,
                                     "host": state["kind"], "picture": picture.name,
                                     "folder": [round(v, 1) for v in folder_at],
                                     "dockCentre": [round(v, 1) for v in centre],
                                     "window": window + shot["windowSize"], "crop": list(crop),
                                     "shown": [[round(window[0] + state["items"][n][0], 1),
                                                round(window[1] + state["items"][n][1], 1)] for n in shown],
                                     "shownCount": len(shown), "shape": state.get("shapeInfo")})
                        print("FOLDER LAYOUT " + phase + ": " + json.dumps({k: rows[-1][k] for k in
                              ("layout", "count", "position", "host", "shownCount", "picture")}), flush=True)
                        escape()
                        wait_for(closed, "folder closed")
            def fill(count):
                for child in folder.iterdir():
                    child.unlink()
                for index in range(count):
                    (folder / f"Document {index}.txt").write_text("Private folder layout document.\n")

            def opening(name, layout, count):
                configure(free_panel, {"folderLayout": layout})
                dock = wait_for(lambda: observations.get(("panelCapture", free_panel, ""))
                    if observations.get(("panelCapture", free_panel, ""), {}).get("saved")
                    and observations[("panelCapture", free_panel, "")]["at"]
                    >= changed_at.get(free_panel, 0) else None,
                    "dock drawn as it is now")
                click_folder()
                state = wait_for(lambda: open_state(layout) if open_state(layout)
                    and len(open_state(layout).get("items", {})) == count else None, f"{name} open")
                window_kind = "track" if state["kind"] == "folderTrack" else "popup"
                shot = wait_for(lambda: observations.get(("folderShot", free_panel, window_kind))
                    if observations.get(("folderShot", free_panel, window_kind), {}).get("serial", 0)
                    > last_shot[window_kind]
                    and observations[("folderShot", free_panel, window_kind)].get("saved") else None,
                    "picture of the open folder")
                last_shot[window_kind] = shot["serial"]
                picture, window, crop = compose(name, state, shot, dock)
                return state, picture

            extras, sensitivity = [], []
            if phase == "after":
                # The new settings, each at its ends, and the names switched
                # off, with the folder at one position each.
                for name, position, count, values in [
                        ("fan-opening-40", "top", 8, {"folderFanOpening": 40}),
                        ("fan-opening-160", "top", 8, {"folderFanOpening": 160}),
                        ("ring-panel-8", "right", 8, {"folderRingSize": "panel"}),
                        ("ring-panel-24", "right", 24, {"folderRingSize": "panel"})]:
                    fill(count)
                    turn_folder_to(dict(positions)[position])
                    configure(free_panel, values)
                    layout = name.split("-")[0]
                    state, picture = opening(name, layout, count)
                    extras.append({"name": name, "values": values, "position": position, "count": count,
                                   "picture": picture.name, "shown": len(state.get("shown", [])),
                                   "shape": state.get("shapeInfo")})
                    print("FOLDER SETTING: " + json.dumps(extras[-1]), flush=True)
                    escape()
                    wait_for(closed, "folder closed")
                configure(free_panel, {"folderFanOpening": 90, "folderRingSize": "small",
                                       "folderShowNames": False})
                fill(8)
                turn_folder_to(dict(positions)["diagonal"])
                for layout in layouts:
                    state, picture = opening(layout + "-8-diagonal-icons", layout, 8)
                    assert not state.get("names"), state.get("names")
                    extras.append({"name": layout + "-8-diagonal-icons", "picture": picture.name,
                                   "shown": len(state.get("shown", []))})
                    escape()
                    wait_for(closed, "folder closed")
                configure(free_panel, {"folderShowNames": True})

                # Sensitivity: what one wheel notch, an eighth of a
                # notch at a time, and smooth scrolling move, at the panel's
                # Scroll sensitivity 1, 2 and 0.5.
                fill(24)
                turn_folder_to(0)

                def aim():
                    state = folder_window(free_panel)
                    name = sorted(state["shown"], key=lambda n: int(n.rsplit("-", 1)[1]))[0]
                    return folder_point(free_panel, name)

                def moved(send, description):
                    before = folder_window(free_panel)["travel"]
                    sent = time.time() * 1000
                    send()
                    time.sleep(0.4)
                    pump()
                    taken = [m for m in motion_trace if m["kind"] == "folderWheel"
                             and m["panel"] == free_panel and m["at"] >= sent - 20]
                    after = wait_for(lambda: folder_window(free_panel) if not folder_window(free_panel)["opening"]
                                     else None, description)["travel"]
                    return {"input": description, "events": len(taken),
                            "angle": sum(m["angle"] for m in taken), "pixels": sum(m["pixels"] for m in taken),
                            "steps": sum(m["steps"] for m in taken), "travel": round(after - before, 6)}

                for scale in (1, 2, 0.5):
                    configure(free_panel, {"scrollSensitivity": scale})
                    for layout in ("track", "fan", "arc", "ring"):
                        opening(f"sensitivity-{layout}-{scale}", layout, 24)
                        point = aim()
                        rows_here = [
                            moved(lambda: wheel(point, 0, -120, discrete=True), "one notch"),
                            moved(lambda: [wheel(point, 0, -15, discrete=True) for _ in range(8)],
                                  "eight eighths of a notch"),
                            moved(lambda: [wheel(point, 0, -2) for _ in range(10)], "smooth scroll, 20 px")]
                        for row in rows_here:
                            row.update(layout=layout, sensitivity=scale)
                            # What arrived, in notches, and the children it moved.
                            row["notches"] = round(row["angle"] / 120, 3)
                            row["childrenPerNotch"] = (round(row["travel"] / row["notches"], 3)
                                                       if row["notches"] else None)
                            sensitivity.append(row)
                            print("FOLDER SENSITIVITY: " + json.dumps(row), flush=True)
                        escape()
                        wait_for(closed, "folder closed")
                    configure(free_panel, {"folderLayout": "grid"})
                    fill(48)
                    state, _ = opening(f"sensitivity-grid-{scale}", "grid", 48)
                    view = folder_window(free_panel)["viewport"]
                    point = folder_point(free_panel, "folder-child-0")
                    start = view["contentY"]
                    wheel(point, 0, 120, discrete=True)
                    wait_for(lambda: not folder_window(free_panel)["viewport"]["moving"]
                             and folder_window(free_panel)["viewport"]["contentY"] != start, "grid scrolled")
                    time.sleep(0.3)
                    pump()
                    rows_at = sorted(set(round(point[1], 1) for point in state["items"].values()))
                    row_height = rows_at[1] - rows_at[0] if len(rows_at) > 1 else None
                    grid = {"layout": "grid", "sensitivity": scale, "input": "one notch",
                            "scrolled": folder_window(free_panel)["viewport"]["contentY"] - start,
                            "row": row_height}
                    sensitivity.append(grid)
                    print("FOLDER SENSITIVITY: " + json.dumps(grid), flush=True)
                    escape()
                    wait_for(closed, "folder closed")
                    fill(24)
                configure(free_panel, {"scrollSensitivity": 1})
            (evidence / "report.json").write_text(json.dumps({"phase": phase, "screen": [screen_width, screen_height],
                                                             "rows": rows, "settings": extras,
                                                             "sensitivity": sensitivity}, indent=1))
            print(f"FOLDER LAYOUTS {phase}: {len(rows)} openings kept in {evidence}", flush=True)

        if os.environ.get("ARCHDOCK_RENDERING_FOLDER_LAYOUTS") == "1":
            run_folder_layout_matrix()
            return
        if os.environ.get("ARCHDOCK_RENDERING_FOLDER_ANCHORS") == "1":
            run_folder_anchor_matrix()
            return

        def on_path(panel):
            state = folder_popup(panel)
            names = sorted(state.get("shown", []), key=lambda name: int(name.rsplit("-", 1)[1]))
            return [(name, state["items"][name]) for name in names if name in state.get("items", {})]

        def assert_edge_fan(panel, points, opening, clear_of=0):
            # An edge panel's Fan: every child on a circle's arc about the
            # folder's point on the popup's near edge, at most Fan opening wide
            # and centred on the way out, its ends standing out of the near
            # edge, every child's near edge well past the folder (and `clear_of`
            # past it, beyond the dock's icons drawn past their cells).
            state = folder_popup(panel)
            shape, fan = state["path"], state["fan"]
            side = shape.get("side")
            width, height = fan["cell"]
            out = {"top": (0, -1), "bottom": (0, 1), "left": (-1, 0), "right": (1, 0)}[side]
            assert len(points) == shape["capacity"] and len(points) >= 1, (points, shape)
            radius = shape["radiusX"]
            apex = fan["apex"]
            folder_edge = [fan["folder"][0] + out[0] * fan["folderSize"] / 2,
                           fan["folder"][1] + out[1] * fan["folderSize"] / 2]

            def depth(point, origin):
                return (point[0] - origin[0]) * out[0] + (point[1] - origin[1]) * out[1]
            angles = []
            for _, probe in points:
                # The probe stands 28 px down the cell's middle; the arc runs
                # through the cell's near-edge middle.
                x, y = probe[0], probe[1] - 28
                point = {"top": (x, y + height), "bottom": (x, y), "right": (x - width / 2, y + height / 2),
                         "left": (x + width / 2, y + height / 2)}[side]
                dx, dy = point[0] - apex[0], point[1] - apex[1]
                assert abs(math.hypot(dx, dy) - radius) < 1.5, (point, apex, radius, side)
                angles.append(math.degrees(math.atan2(dx * -out[1] + dy * out[0], dx * out[0] + dy * out[1])))
                past = depth(point, folder_edge)
                assert past >= depth(apex, folder_edge) + radius * math.cos(math.radians(opening / 2)) - 1.5 \
                    and past > 20, (point, past, apex, folder_edge, radius, opening)
                assert past >= clear_of - 1.5, (point, past, clear_of)
            assert abs(angles[0] + angles[-1]) < 0.5, (angles, shape)
            assert max(abs(angle) for angle in angles) <= opening / 2 + 0.25, (angles, opening)

        # An edge panel's Fan keeps clear of the dock's icons drawn past their
        # cells: a top panel's icons hang below their stands, toward the Fan.
        placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})", ("bottom", values({
            "edge": "top", "dynamic": False, "width": 720, "height": 92})))
        assert placed["success"], placed
        configure("bottom", {"panelThemeId": "", "completeThemeId": "", "rendererTier": "procedural2d"})
        configure("bottom", {"folderLayout": "fan", "pedestalShape": "column", "folderShowNames": False,
                             "folderFanOpening": 160})
        assert panel_call("requestPanelPresentation", "(ss)", ("bottom", "open"))
        wait_for(lambda: entry("bottom") and opened("bottom"), "fan folder owner ready")
        click_entry("bottom", "top", 272)
        state = wait_for(lambda: folder_popup("bottom") if folder_popup("bottom").get("visible")
                         and not folder_popup("bottom").get("opening") and folder_popup("bottom").get("layout") == "fan"
                         and len(folder_popup("bottom").get("items", {})) == 5 else None, "the top panel's fan open")
        reach = (state.get("fan") or {}).get("dockReach")
        assert reach and reach > 0, state.get("fan")
        assert_edge_fan("bottom", wait_for(lambda: on_path("bottom") or None, "fan children shown"), 160,
                        clear_of=reach + 4)
        escape()
        wait_for(lambda: not folder_popup("bottom").get("visible"), "fan closed")
        configure("bottom", {"pedestalShape": "none", "folderShowNames": True, "folderFanOpening": 90})
        print(f"PASS: folder bottom/fan/top: the Fan opens 160 degrees wide, clear of icons {reach} px past their cells",
              flush=True)
        for panel in ("bottom", free_panel):
            for index, layout in enumerate(layouts):
                edge = ["bottom", "top", "left", "right", "bottom"][index] if panel == "bottom" else None
                if edge:
                    vertical = edge in ("left", "right")
                    placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})", (panel, values({
                        "edge": edge, "dynamic": False, "width": 92 if vertical else 720,
                        "height": 600 if vertical else 92})))
                    assert placed["success"], placed
                    # The edge applet lays its row out along the edge it is
                    # on; an edge panel offers no Dock layout.
                    configure(panel, {"panelThemeId": "", "completeThemeId": "", "rendererTier": "procedural2d"})
                else:
                    shape = "ring" if index % 2 == 0 else "arc"
                    theme = "ring-platform-blue" if shape == "ring" else "arc-platform-orange"
                    configure(panel, {"layout": shape, "layoutRadius": 120, "panelThemeId": theme,
                                      "completeThemeId": theme, "rendererTier": "baked2.5d"})
                configure(panel, {"folderLayout": layout, "folderSpeed": 80, "folderEasing": "outCubic"})
                assert panel_call("requestPanelPresentation", "(ss)", (panel, "open"))
                wait_for(lambda: entry(panel) and opened(panel), "folder entry and owning panel ready")
                click_entry(panel, edge, 272)
                current = wait_for(lambda: folder_popup(panel) if folder_popup(panel).get("visible")
                    and not folder_popup(panel).get("opening")
                    and folder_popup(panel).get("layout") == shown_shape(layout, edge is None)
                    and len(folder_popup(panel).get("items", {})) == 5 else None, "five real folder children")
                if edge and shown_shape(layout, False) == "fan":
                    # An edge Fan opens Fan opening wide (90 by default).
                    assert_edge_fan(panel, wait_for(lambda: on_path(panel) or None, "edge fan children shown"), 90)
                assert current["reducedMotion"] == panel_call("panelRendererConfiguration", "(s)", (panel,))["reducedMotion"]
                assert current["background"] == 0 and current["colorAlpha"] == 0, current
                origin = folder_point(panel)
                assert 0 <= origin[0] <= screen_width - current["rect"][2], (origin, current["rect"])
                assert 0 <= origin[1] <= screen_height - current["rect"][3], (origin, current["rect"])
                assert current["showNames"] and len(current["names"]) == 5, current
                verify_capture(panel, 5, True)
                assert not marker.exists(), "expanding a folder launched its root"
                wait_for(lambda: panel_call("panelInteractionGuards", "(s)", (panel,)).get("popupOpen"),
                         "folder popup holds the presentation guard")
                assert panel_call("requestPanelPresentation", "(ss)", (panel, "collapse"))
                assert panel_call("panelPresentationState", "(s)", (panel,))["surfaceState"] == "open"
                selected = current["snapshot"]["entries"][0]
                click(folder_point(panel, "folder-child-0", icon=True))
                wait_for(lambda: marker.exists(), "controlled document handler opened selected child")
                assert marker.read_text() in (selected["url"], str(folder / selected["name"])), marker.read_text()
                marker.unlink()
                wait_for(lambda: not folder_popup(panel).get("visible"), "selection dismisses folder")
                wait_for(lambda: not panel_call("panelInteractionGuards", "(s)", (panel,)).get("popupOpen"),
                         "folder selection releases guard")
                assert call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
                            "GetNameOwner", "(s)", ("org.archdock.ArchDock",)) == backend_owner, "document launch replaced the backend"
                assert panel_call("requestPanelPresentation", "(ss)", (panel, "open"))
                wait_for(lambda: opened(panel), "folder owner reopened")
                click_entry(panel, edge, 272)
                wait_for(lambda: folder_popup(panel).get("visible"), "folder reopened for dismissal")
                if index % 2:
                    current = folder_popup(panel)
                    origin = folder_point(panel)
                    width, height = folder_popup(panel)["rect"][2:]
                    outside = next(point for point in ([20, 400], [1100, 400], [640, 360])
                        if not (origin[0] <= point[0] < origin[0] + width
                                and origin[1] <= point[1] < origin[1] + height))
                    click(outside)
                else:
                    escape()
                wait_for(lambda: not folder_popup(panel).get("visible"), "folder keyboard/outside dismissal")
                assert not marker.exists(), "dismissal launched a document or folder"
                print(f"PASS: folder {panel}/{layout}/{edge}: native selection, private handler, guards, dismissal", flush=True)
                # Expand folders on click, off: a click opens the folder itself
                # in every layout, and its menu still shows the contents in the
                # chosen layout.
                configure(panel, {"folderExpandOnClick": False})
                assert panel_call("requestPanelPresentation", "(ss)", (panel, "open"))
                wait_for(lambda: opened(panel), "folder owner open")
                click_entry(panel, edge, 272)
                wait_for(lambda: marker.exists(), "a click opens the folder itself")
                assert marker.read_text().rstrip("/") in (folder.as_uri(), str(folder)), marker.read_text()
                pump()
                assert not folder_popup(panel).get("visible"), "the folder expanded with Expand folders on click off"
                marker.unlink()
                click_entry(panel, edge, 273)
                wait_for(lambda: entry(panel).get("menu")
                         and "showFolderContentsAction" in entry(panel).get("actions", {}), "folder menu open")
                click(native_point(entry(panel)["menuSize"], entry(panel)["actions"]["showFolderContentsAction"], True))
                wait_for(lambda: folder_popup(panel).get("visible") and not folder_popup(panel).get("opening")
                         and folder_popup(panel).get("layout") == shown_shape(layout, edge is None),
                         "Show contents opens the folder in its layout")
                escape()
                wait_for(lambda: not folder_popup(panel).get("visible"), "folder closed")
                assert not marker.exists(), "Show contents launched the folder"
                configure(panel, {"folderExpandOnClick": True})
                print(f"PASS: folder {panel}/{layout}: Expand folders on click off opens the folder; "
                      f"Show contents opens {layout}", flush=True)
        # Folder item stands on an edge panel: an opened folder stands its
        # children on them, as a free panel's opening does, on every edge; with
        # Same, on the panel's own shape. A free panel's popup has none.
        def assert_stands(panel, count, label, red=True, kind=None):
            state = wait_for(lambda: folder_popup(panel) if folder_popup(panel).get("visible")
                             and not folder_popup(panel).get("opening")
                             and len(folder_popup(panel).get("items", {})) == count
                             and len(folder_popup(panel).get("stands", {})) == count else None,
                             f"{label}: {count} children open")
            picture = QImage(str(verify_capture(panel, count, True)))
            shown = [name for name in state["shown"] if name in state["stands"]]
            assert shown, (label, state.get("shown"))
            for name in shown:
                stand = state["stands"][name]
                assert stand["drawn"], (label, name, stand)
                sx, sy, sw, sh = stand["stand"]
                ix, iy, iw, ih = stand["icon"]
                assert abs((sx + sw / 2) - (ix + iw / 2)) <= 1.5, (label, name, "centred", stand)
                assert sy >= iy + ih - 0.07 * stand["size"] - 1.5, (label, name, "under its icon", stand)
                if stand["name"]:
                    assert stand["name"][1] >= sy + sh - 1.5, (label, name, "the name under the stand", stand)
                if kind:
                    assert stand["kind"] == kind, (label, name, stand["kind"])
                if red:
                    assert stand["look"] == state["standAppearance"], (label, name, stand["look"],
                                                                         state["standAppearance"])
                    # Drawn in the popup's picture: red stand faces.
                    reds = total = 0
                    for y in range(max(0, int(sy)), min(picture.height(), int(sy + sh))):
                        for x in range(max(0, int(sx)), min(picture.width(), int(sx + sw))):
                            total += 1
                            colour = picture.pixelColor(x, y)
                            if colour.alpha() > 200 and colour.red() > 2 * colour.green() \
                                    and colour.red() > 2 * colour.blue():
                                reds += 1
                    assert total and reds >= 0.35 * total, (label, name, reds, total, stand)
            escape()
            wait_for(lambda: not folder_popup(panel).get("visible"), f"{label}: closed")

        stand_keys = ("folderPedestalShape", "folderPedestalOwnStyle", "folderPedestalMaterial",
                      "folderPedestalTexture", "folderPedestalColor", "folderPedestalGlow",
                      "folderPedestalAnimation", "pedestalShape", "folderLayout")
        stands_before = {panel: {key: value for key, value in panel_call("dockConfiguration", "(s)", (panel,)).items()
                                 if key in stand_keys} for panel in ("bottom", free_panel)}
        stands_edge = str(panel_call("dockConfiguration", "(s)", ("bottom",)).get("edge", "bottom"))
        red_cubes = {"folderLayout": "grid", "folderPedestalShape": "cube", "folderPedestalOwnStyle": True,
                     "folderPedestalMaterial": "panel", "folderPedestalTexture": "none",
                     "folderPedestalColor": "#ff2020", "folderPedestalGlow": 0.0, "folderPedestalAnimation": "none"}
        for edge in ("bottom", "top", "left", "right"):
            vertical = edge in ("left", "right")
            placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})", ("bottom", values({
                "edge": edge, "dynamic": False, "width": 92 if vertical else 720, "height": 600 if vertical else 92})))
            assert placed["success"], placed
            configure("bottom", dict(red_cubes, panelThemeId="", completeThemeId="", rendererTier="procedural2d"))
            assert panel_call("requestPanelPresentation", "(ss)", ("bottom", "open"))
            wait_for(lambda: entry("bottom") and opened("bottom"), "stands folder owner ready")
            click_entry("bottom", edge, 272)
            assert_stands("bottom", 5, f"stands on the {edge} edge")
        placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})", ("bottom", values({
            "edge": "bottom", "dynamic": False, "width": 720, "height": 92})))
        assert placed["success"], placed
        configure("bottom", {"folderLayout": "fan", "folderPedestalShape": "same", "folderPedestalOwnStyle": False,
                             "pedestalShape": "disc"})
        assert panel_call("requestPanelPresentation", "(ss)", ("bottom", "open"))
        wait_for(lambda: entry("bottom") and opened("bottom"), "stands folder owner ready")
        click_entry("bottom", "bottom", 272)
        assert_stands("bottom", 5, "Same as the panel's stands", red=False, kind="disc")
        # A free panel's popup (Grid on a flat or baked panel) has no stands.
        configure(free_panel, red_cubes)
        assert panel_call("requestPanelPresentation", "(ss)", (free_panel, "open"))
        wait_for(lambda: entry(free_panel) and opened(free_panel), "free folder owner ready")
        click_entry(free_panel, None, 272)
        state = wait_for(lambda: folder_popup(free_panel) if folder_popup(free_panel).get("visible")
                         and not folder_popup(free_panel).get("opening")
                         and len(folder_popup(free_panel).get("stands", {})) == 5 else None, "free popup open")
        assert not any(stand["drawn"] for stand in state["stands"].values()), state["stands"]
        escape()
        wait_for(lambda: not folder_popup(free_panel).get("visible"), "free popup closed")
        for panel in ("bottom", free_panel):
            configure(panel, stands_before[panel])
            now = panel_call("dockConfiguration", "(s)", (panel,))
            assert all(now.get(key) == value for key, value in stands_before[panel].items()), (panel, now)
        vertical = stands_edge in ("left", "right")
        placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})", ("bottom", values({
            "edge": stands_edge, "dynamic": False, "width": 92 if vertical else 720,
            "height": 600 if vertical else 92})))
        assert placed["success"], placed
        print("PASS: edge popup stands: bottom, top, left, right, Same; a free panel's popup has none", flush=True)

        # On a side panel a folder's popup opens on its folder whatever was
        # opened before it, and a folder clicked while another's popup is still
        # shown opens on itself.
        def assert_opens_on_folder(panel, label, count):
            state = wait_for(lambda: folder_popup(panel) if folder_popup(panel).get("visible")
                             and not folder_popup(panel).get("opening")
                             and len(folder_popup(panel).get("items", {})) == count
                             and folder_popup(panel).get("folder")
                             # The window has its contents' size: placed at its final size.
                             and abs(folder_popup(panel)["rect"][2] - folder_popup(panel)["contentWidth"]) < 1
                             and abs(folder_popup(panel)["rect"][3] - folder_popup(panel)["contentHeight"]) < 1
                             else None, f"{label}: {count} children open")
            # Where KWin shows the popup.
            x, y = folder_point(panel)
            width, height = state["rect"][2], state["rect"][3]
            folder, gap, side = state["folder"], state["gap"], state["side"]
            fx, fy = folder["corner"]
            size = folder["size"]
            near = {"right": x - (fx + size + gap), "left": x + width - (fx - gap),
                    "top": y + height - (fy - gap), "bottom": y - (fy + size + gap)}[side]
            assert abs(near) <= 1.5, (label, "against the folder", near, [x, y, width, height], folder)
            vertical = side in ("top", "bottom")
            middle = (fx if vertical else fy) + size / 2
            extent = width if vertical else height
            reach = screen_width if vertical else screen_height
            expected = min(max(middle - state["anchorAcross"], 0), reach - extent)
            start = x if vertical else y
            assert abs(start - expected) <= 2, (label, "on the folder along the panel", start, expected,
                                                middle, state["anchorAcross"], [x, y, width, height])
            return state

        def open_folder(edge, app_id, label, count):
            folder_app_ids["bottom"] = app_id
            assert panel_call("requestPanelPresentation", "(ss)", ("bottom", "open"))
            wait_for(lambda: entry("bottom") and opened("bottom"), f"{label}: folder owner ready")
            click_entry("bottom", edge, 272)
            return assert_opens_on_folder("bottom", label, count)

        taller = root / "Folder fixture B"
        taller.mkdir()
        for index in range(9):
            (taller / f"Document {index}.txt").write_text("Private folder placement document.\n")
        assert panel_call("pinDockUrls", "(as)", ([taller.as_uri()],))
        first_id = folder_app_ids["bottom"]
        taller_id = next(row["appId"] for row in panel_call("dockEntriesForPanel", "(ss)", ("bottom", "hybrid"))
                         if row.get("isFolder") and row["displayName"] == taller.name)
        placement_edge = str(panel_call("dockConfiguration", "(s)", ("bottom",)).get("edge", "bottom"))
        for edge in ("left", "right"):
            placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})", ("bottom", values({
                "edge": edge, "dynamic": False, "width": 92, "height": 600})))
            assert placed["success"], placed
            configure("bottom", {"panelThemeId": "", "completeThemeId": "", "rendererTier": "procedural2d",
                                 "folderLayout": "grid", "folderShowNames": True})
            open_folder(edge, first_id, f"{edge}: the folder", 5)
            escape()
            wait_for(lambda: not folder_popup("bottom").get("visible"), "folder closed")
            open_folder(edge, taller_id, f"{edge}: a taller folder after it", 9)
            escape()
            wait_for(lambda: not folder_popup("bottom").get("visible"), "taller folder closed")
            state = open_folder(edge, first_id, f"{edge}: the folder after the taller one", 5)
            hosting = observations.get(("host", "bottom", ""), {}).get("overflowHosting")
            # The taller folder, clicked while the first one's popup is shown.
            folder_app_ids["bottom"] = taller_id
            click_entry("bottom", edge, 272)
            assert_opens_on_folder("bottom", f"{edge}: the taller folder clicked while the other is open", 9)
            escape()
            wait_for(lambda: not folder_popup("bottom").get("visible"), "taller folder closed")
            print(f"PASS: folder bottom/grid/{edge}: popups open on their folders after another size and while "
                  f"another is open (dock in the see-through window: {hosting})", flush=True)
        folder_app_ids["bottom"] = first_id
        # Unpinned again, so the steps below see the dock as before.
        assert panel_call("togglePinnedDockEntry", "(s)", (taller_id,))
        wait_for(lambda: not any(row["appId"] == taller_id
                                 for row in panel_call("dockEntriesForPanel", "(ss)", ("bottom", "hybrid"))),
                 "the taller folder unpinned")
        vertical = placement_edge in ("left", "right")
        placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})", ("bottom", values({
            "edge": placement_edge, "dynamic": False, "width": 92 if vertical else 720,
            "height": 600 if vertical else 92})))
        assert placed["success"], placed

        # An edge panel's Ring opens as a small ring beside its folder, every
        # child whole in the popup, on every edge; a saved Mobius opens there
        # as this ring.
        def write_documents(count):
            for child in folder.iterdir():
                child.unlink()
            for index in range(count):
                (folder / f"Document {index}.txt").write_text("Private folder acceptance document.\n")

        def place_bottom(edge):
            vertical = edge in ("left", "right")
            placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})", ("bottom", values({
                "edge": edge, "dynamic": False, "width": 92 if vertical else 720,
                "height": 600 if vertical else 92})))
            assert placed["success"], placed

        def ring_in_view(edge, count, layout):
            assert panel_call("requestPanelPresentation", "(ss)", ("bottom", "open"))
            wait_for(lambda: entry("bottom") and opened("bottom"), "ring folder owner ready")
            click_entry("bottom", edge, 272)
            state = wait_for(lambda: folder_popup("bottom") if folder_popup("bottom").get("visible")
                             and not folder_popup("bottom").get("opening")
                             and folder_popup("bottom").get("layout") == "ring"
                             and len(folder_popup("bottom").get("items", {})) == count else None,
                             f"{layout} on the {edge} edge: a ring of {count} open")
            in_view = sorted(state.get("inView", []), key=lambda name: int(name.rsplit("-", 1)[1]))
            assert in_view == [f"folder-child-{index}" for index in range(count)], \
                (edge, count, layout, in_view, state.get("shown"), state.get("viewport"), state.get("rect"))
            origin = folder_point("bottom")
            assert 0 <= origin[0] <= screen_width - state["rect"][2], (edge, count, origin, state["rect"])
            assert 0 <= origin[1] <= screen_height - state["rect"][3], (edge, count, origin, state["rect"])
            assert state["showNames"] and len(state["names"]) == count, state
            escape()
            wait_for(lambda: not folder_popup("bottom").get("visible"), "ring closed")

        ring_edge = str(panel_call("dockConfiguration", "(s)", ("bottom",)).get("edge", "bottom"))
        for edge in ("bottom", "top", "left", "right"):
            place_bottom(edge)
            configure("bottom", {"panelThemeId": "", "completeThemeId": "", "rendererTier": "procedural2d",
                                 "folderLayout": "ring", "folderShowNames": True, "folderSpeed": 80,
                                 "folderEasing": "outCubic"})
            for count in (2, 4, 6):
                write_documents(count)
                ring_in_view(edge, count, "ring")
            print(f"PASS: folder bottom/ring/{edge}: rings of 2, 4 and 6 stand whole in their popup", flush=True)
        place_bottom("bottom")
        configure("bottom", {"folderLayout": "mobius"})
        write_documents(4)
        ring_in_view("bottom", 4, "mobius")
        print("PASS: folder bottom/mobius/bottom: a saved Mobius opens as the ring, all four whole", flush=True)
        write_documents(5)
        configure("bottom", {"folderLayout": "fan"})
        place_bottom(ring_edge)
        for index in range(5, 48):
            (folder / f"Document {index}.txt").write_text("Private folder scroll document.\n")
        wait_for(lambda: 16 in devices, "native folder scroll capability ready")
        for panel in ("bottom", free_panel):
            configure(panel, {"folderLayout": "fan", "folderShowNames": True})
            if panel == free_panel:
                # The dock in the middle of the screen, so its fan has room.
                centre_dock()
            assert panel_call("requestPanelPresentation", "(ss)", (panel, "open"))
            wait_for(lambda: opened(panel), "dense folder owner open")
            click_entry(panel, button=272)
            current = wait_for(lambda: folder_popup(panel) if folder_popup(panel).get("visible")
                and not folder_popup(panel).get("opening") and len(folder_popup(panel).get("items", {})) == 48
                else None, "48 real folder children open")
            if panel == free_panel:
                # A free panel's Fan is a small panel of its own: the
                # children stand on its arc, at one distance from its apex; one
                # wheel notch moves them one place along it, and a child that
                # leaves one end comes back at the other.
                assert current["layout"] == "fan" and current["outlineDrawn"], current.get("shapeInfo")
                verify_capture(panel, 48, True)
                info = current["shapeInfo"]

                def on_arc():
                    state = folder_popup(panel)
                    names = sorted(state.get("shown", []), key=lambda name: int(name.rsplit("-", 1)[1]))
                    return [(name, state["items"][name]) for name in names]

                resting = wait_for(lambda: on_arc() if len(on_arc()) >= 2 else None, "children on the fan's arc")
                for _, point in resting:
                    assert abs(math.hypot(point[0] - info["apex"]["x"], point[1] - info["apex"]["y"])
                               - info["radius"]) < 1.5, (point, info)
                assert resting[0][0] == "folder-child-0", resting
                point = folder_point(panel, resting[1][0])
                travel = folder_popup(panel)["travel"]
                # EIS positive Y is Qt's negative angle: the next child comes
                # in at the end of the arc.
                wheel(point, 0, 120, discrete=True)
                moved = wait_for(lambda: on_arc() if abs(folder_popup(panel)["travel"] - (travel - 1)) < 1e-6
                                 and not folder_popup(panel)["opening"] and len(on_arc()) == len(resting)
                                 and on_arc()[0][0] == "folder-child-1" else None,
                                 "one wheel notch moves the fan one child along its arc")
                for (_, before), (_, after) in zip(resting, moved):
                    assert abs(before[0] - after[0]) < 1.5 and abs(before[1] - after[1]) < 1.5, (resting, moved)
                wheel(point, 0, -120, discrete=True)
                wait_for(lambda: abs(folder_popup(panel)["travel"] - travel) < 1e-6
                         and on_arc() and on_arc()[0][0] == "folder-child-0", "back one child")
                wheel(point, 0, -120, discrete=True)
                came_round = wait_for(lambda: dict(on_arc()) if abs(folder_popup(panel)["travel"] - (travel + 1)) < 1e-6
                                      and "folder-child-47" in dict(on_arc()) else None,
                                      "the last child comes round to the start of the arc")
                assert abs(came_round["folder-child-47"][0] - resting[0][1][0]) < 1.5
                assert abs(came_round["folder-child-47"][1] - resting[0][1][1]) < 1.5
                assert not marker.exists() and folder_popup(panel)["visible"], "browsing opened a child"
                escape()
                wait_for(lambda: not folder_popup(panel).get("visible"), "dense folder dismissed")
            else:
                assert current["viewport"]["contentWidth"] <= current["viewport"]["width"], current
                assert current["viewport"]["contentHeight"] > current["viewport"]["height"], current
                verify_capture(panel, 48, True)

                resting = wait_for(lambda: on_path(panel) if on_path(panel) and on_path(panel)[0][0] == "folder-child-0"
                                   else None, "dense folder rests on its first child")
                assert_edge_fan(panel, resting, 90)
                point = folder_point(panel, "folder-child-0")
                # EIS positive Y scrolls down, like the existing Studio probe;
                # QtTest's synthetic angleDelta uses the opposite sign.
                wheel(point, 0, 120, discrete=True)
                wait_for(lambda: folder_popup(panel)["viewport"]["contentY"] > 0, "real downward folder wheel")
                moved = wait_for(lambda: on_path(panel) if on_path(panel) and on_path(panel)[0][0] == "folder-child-1"
                                 and len(on_path(panel)) == len(resting) else None,
                                 "one wheel notch moves the folder one child along the curve")
                assert_edge_fan(panel, moved, 90)
                for (_, before), (_, after) in zip(resting, moved):
                    assert abs(before[0] - after[0]) < 1.5 and abs(before[1] - after[1]) < 1.5, (resting, moved)
                wheel(point, 0, -120, discrete=True)
                wait_for(lambda: folder_popup(panel)["viewport"]["contentY"] == 0, "real upward folder wheel")
                wait_for(lambda: on_path(panel) and on_path(panel)[0][0] == "folder-child-0",
                         "the folder returns along the curve")
                start = folder_point(panel, "folder-child-0")
                # Upward, as far as the screen allows: a child near its top
                # edge still gets a drag of some length.
                drag(start, [start[0], max(2.0, start[1] - 100)])
                wait_for(lambda: folder_popup(panel)["viewport"]["contentY"] > 0, "real held-pointer folder drag")
                assert not marker.exists() and folder_popup(panel)["visible"], "scroll drag opened a child"
                escape()
                wait_for(lambda: not folder_popup(panel).get("visible"), "dense folder dismissed")
                # Fan opening reaches the edge Fan.
                configure(panel, {"folderFanOpening": 160})
                click_entry(panel, button=272)
                wait_for(lambda: folder_popup(panel) if folder_popup(panel).get("visible")
                         and not folder_popup(panel).get("opening")
                         and (folder_popup(panel).get("fan") or {}).get("opening") == 160 else None,
                         "the edge fan opens 160 degrees wide")
                wide = wait_for(lambda: on_path(panel) if on_path(panel) and on_path(panel)[0][0] == "folder-child-0"
                                else None, "the wide fan rests on its first child")
                assert_edge_fan(panel, wide, 160)
                escape()
                wait_for(lambda: not folder_popup(panel).get("visible"), "wide fan dismissed")
                configure(panel, {"folderFanOpening": 90})
            configure(panel, {"folderShowNames": False})
            click_entry(panel, button=272)
            current = wait_for(lambda: folder_popup(panel) if folder_popup(panel).get("visible")
                and not folder_popup(panel).get("opening") and not folder_popup(panel).get("showNames") else None,
                "persisted names off reaches the real folder host")
            assert not current["names"], current
            verify_capture(panel, 48, False)
            assert panel_call("dockConfiguration", "(s)", (panel,))["folderShowNames"] is False
            escape()
            wait_for(lambda: not folder_popup(panel).get("visible"), "names-off folder dismissed")
            configure(panel, {"folderShowNames": True})
            assert not marker.exists()
            print(f"PASS: {panel}: transparent native folder pixels, 48-item "
                  + ("fan arc wheel with wrap-around" if panel == free_panel else "vertical wheel/held drag")
                  + ", no launch, names on/off", flush=True)
        for child in folder.iterdir():
            child.unlink()
        assert panel_call("requestPanelPresentation", "(ss)", (free_panel, "open"))
        wait_for(lambda: opened(free_panel), "empty folder owner opened")
        click_entry(free_panel, button=272)
        wait_for(lambda: folder_popup(free_panel).get("visible")
                 and folder_popup(free_panel).get("snapshot", {}).get("status") == "empty", "empty folder popup")
        escape()
        wait_for(lambda: not folder_popup(free_panel).get("visible"), "empty folder dismissed")
        assert not marker.exists()
        print("PASS: empty folder remains a dismissible popup without launching its root", flush=True)

        other = root / "Other segment folder"
        other.mkdir()
        assert panel_call("pinDockUrls", "(as)", ([other.as_uri()],))
        assert panel_call("pinPanelUrls", "(sas)", (free_panel, [other.as_uri()]))
        for panel in ("bottom", free_panel):
            baseline = {"id": "main", "source": "inherited", "order": 0, "entryIds": [],
                        "background": "solid", "color": "#226688", "corners": "square",
                        "padding": 8, "spacing": 4, "presentation": "open", "motionProfile": ""}
            files = {"id": "files", "source": "custom", "order": 1,
                     "entryIds": [folder_app_ids[panel]], "background": "solid", "color": "#883322",
                     "corners": "capsule", "padding": 20, "spacing": 12,
                     "presentation": "closed", "motionProfile": "pulse"}
            # An edge panel lays its row out along its edge and offers no
            # Dock layout; the free panel is made a row.
            configure(panel, {**({"layout": "horizontal"} if panel == free_panel else {}),
                              "rendererTier": "procedural2d",
                              "panelThemeId": "", "completeThemeId": "", "presentationMode": "open",
                              "collapseMechanism": "open", "segments": [baseline, files]})
            assert panel_call("requestPanelPresentation", "(ss)", (panel, "open"))

            def segmented():
                return observations.get(("segments", panel, ""), {})

            state = wait_for(lambda: segmented() if len(segmented().get("segments", [])) == 2 else None,
                             "native/free independent segment surfaces")
            assert [item["id"] for item in state["segments"]] == ["main", "files"]
            assert [item["color"] for item in state["segments"]] == ["#226688", "#883322"]
            assert len({item["app"] for item in state["entries"]}) == len(state["entries"])
            # The entries move to their segments a moment after the segments
            # are there.
            wait_for(lambda: next((item["segment"] for item in segmented().get("entries", [])
                                   if item["app"] == folder_app_ids[panel]), None) == "files",
                     "the folder in its segment")
            click([1200, 500])
            wait_for(lambda: not segmented()["segments"][1]["expanded"], "closed segment rests independently")
            assert not next(item for item in segmented()["entries"] if item["app"] == folder_app_ids[panel])["input"]

            def segment_target():
                state = segmented()
                return state["hostSize"], state["segments"][1]["center"]

            point = native_point(*segment_target(), current_target=segment_target)
            previous_entry_sample = entry(panel).get("sample", 0)
            lib.ei_device_pointer_motion_absolute(devices[2], *point)
            lib.ei_device_frame(devices[2], lib.ei_now(context))
            sync_input()
            wait_for(lambda: segmented()["segments"][1]["expanded"], "native pointer opens the closed segment")
            wait_for(lambda: next(item for item in segmented()["entries"]
                if item["app"] == folder_app_ids[panel])["input"], "opened segment enables its entry")
            wait_for(lambda: entry(panel).get("sample", 0) > previous_entry_sample,
                     "fresh entry geometry after segment opened")
            click_entry(panel, button=272)
            wait_for(lambda: folder_popup(panel).get("visible"), "segmented folder opens through real input")
            lib.ei_device_pointer_motion_absolute(devices[2], 1200, 500)
            lib.ei_device_frame(devices[2], lib.ei_now(context))
            sync_input()
            pump()
            assert segmented()["segments"][1]["expanded"], "popup must hold its segment open"
            escape()
            wait_for(lambda: not folder_popup(panel).get("visible"), "segmented folder dismissed")
            wait_for(lambda: not segmented()["segments"][1]["expanded"], "segment guard releases after dismissal")
            files["order"], baseline["order"] = 0, 1
            files["color"] = "#447722"
            configure(panel, {"segments": [files, baseline]})
            wait_for(lambda: segmented()["segments"][0]["id"] == "files"
                     and segmented()["segments"][0]["color"] == "#447722", "segment reorder and style applied")
            snapshot = panel_call("panelSettingsEditorSnapshot", "(ss)", (panel, "studio"))
            assert snapshot["panelValues"]["segments"][0]["id"] == "files"
            before = snapshot["revision"]
            invalid = dict(files, entryIds=["foreign-entry"])
            rejected = panel_call("applyPanelSettingsTransaction", "(sta{sv}a{sv})",
                                  (panel, before, values({"segments": [invalid, baseline]}), {}))
            assert not rejected["success"], rejected
            assert panel_call("panelSettingsEditorSnapshot", "(ss)", (panel, "studio"))["revision"] == before
            assert not marker.exists(), "segment changes launched a folder root"
            print(f"PASS: segments {panel}: independent surfaces, ownership, native hover, popup guard, reorder, rejection", flush=True)

    def run_mechanism_matrix():
        # Every opening mechanism a panel offers visibly changes what it draws
        # and gives it back when the panel reopens; one it does not offer is
        # refused rather than saved as a mechanism that does nothing.
        import shutil
        from PySide6.QtGui import QImage
        evidence = pathlib.Path(os.environ.get("ARCHDOCK_SCENE_EVIDENCE_DIR") or str(root / "logs"))
        evidence.mkdir(parents=True, exist_ok=True)

        def capture(panel, state, after):
            # What the panel draws: painted pixels (every second one), how far
            # they reach across and down, and the entries it holds.
            observation = wait_for(lambda: next((value for (kind, owner, _), value in list(observations.items())
                if kind == "panelCapture" and owner == panel and value.get("state") == state
                and value.get("at", 0) > after and value.get("saved")), None), panel + " drawn " + state)
            image = QImage(observation["path"])
            assert not image.isNull(), observation
            painted, xs, ys = 0, [], []
            for y in range(0, image.height(), 2):
                for x in range(0, image.width(), 2):
                    if image.pixelColor(x, y).alpha() > 16:
                        painted += 1
                        xs.append(x)
                        ys.append(y)
            # Without an evidence directory the capture already lies in the
            # session's logs, which is where it would be copied to.
            kept = evidence / pathlib.Path(observation["path"]).name
            if kept.resolve() != pathlib.Path(observation["path"]).resolve():
                shutil.copy2(observation["path"], kept)
            return {"painted": painted, "width": max(xs) - min(xs) + 1 if xs else 0,
                    "height": max(ys) - min(ys) + 1 if ys else 0, "entries": observation.get("entries")}

        def settled(panel, state):
            wait_for(lambda: panel_call("panelPresentationState", "(s)", (panel,)).get("surfaceState") == state
                     and panel_call("panelPresentationState", "(s)", (panel,)).get("transitionState") == "idle",
                     panel + " rests " + state)

        # Icons on both panels, so a mechanism has entries to hide as well as
        # a surface to close.
        fixtures = []
        for number in range(3):
            desktop = root / f"data/applications/org.archdock.mechanismfixture{number}.desktop"
            desktop.parent.mkdir(exist_ok=True)
            desktop.write_text(f"[Desktop Entry]\nType=Application\nName=Mechanism fixture {number}\n"
                               "Exec=/usr/bin/true\nIcon=applications-system\n")
            fixtures.append(desktop.as_uri())
        import subprocess
        subprocess.run(["kbuildsycoca6", "--noincremental"], check=True, stdout=subprocess.DEVNULL)
        assert panel_call("pinPanelUrls", "(sas)", (free_panel, fixtures))
        configure(free_panel, {"type": "hybrid"})
        wait_for(lambda: len(panel_call("dockEntriesForPanel", "(ss)", (free_panel, "hybrid"))) >= 3,
                 "free panel lists its pinned fixtures")
        scenarios = [
            # An edge panel's row follows its edge; it offers no Dock layout.
            ("native bottom row", "bottom", {"rendererTier": "procedural2d",
                                             "panelThemeId": "", "completeThemeId": ""}),
            ("native skinned row", "bottom", {"rendererTier": "skinned2d",
                                              "panelThemeId": "sci-fi-chassis-blue",
                                              "completeThemeId": "sci-fi-chassis-blue"}),
            ("free skinned row", free_panel, {"layout": "horizontal", "rendererTier": "skinned2d",
                                              "panelThemeId": "energy-frame-cyan",
                                              "completeThemeId": "energy-frame-cyan"}),
            ("procedural ring", free_panel, {"layout": "ring", "layoutRadius": 120, "rendererTier": "procedural2d",
                                             "panelThemeId": "", "completeThemeId": ""}),
            ("baked blue ring", free_panel, {"layout": "ring", "rendererTier": "baked2.5d",
                                             "panelThemeId": "ring-platform-blue", "completeThemeId": "ring-platform-blue"}),
            ("Cyan 3D ring", free_panel, {"layout": "ring", "rendererTier": "true3d",
                                          "panelThemeId": "mesh-platform-cyan", "completeThemeId": "mesh-platform-cyan"}),
            ("Orange 3D circle", free_panel, {"layout": "circular", "rendererTier": "true3d",
                                              "panelThemeId": "arc-platform-orange", "completeThemeId": "arc-platform-orange"}),
        ]
        rows, failures = [], []
        for name, panel, settings in scenarios:
            scenario_start = time.time() * 1000
            configure(panel, dict(settings, presentationMode="open", collapseMechanism="open"))
            resolution = panel_call("resolvePanelCapabilities", "(sa{sv})", (panel, {}))
            tier = resolution["renderer"]["effectiveTier"]
            offered = [m["id"] for m in resolution["presentationMechanisms"] if m["available"] and m["id"] != "open"]
            unoffered = [m["id"] for m in resolution["presentationMechanisms"] if not m["available"]]
            # A free
            # panel offers no opening or closing mechanism; every one is
            # refused below. Edge panels keep theirs and must draw each.
            if panel == free_panel:
                assert not offered, (name, offered)
            for mechanism in offered:
              try:
                configure(panel, {"presentationMode": "open", "collapseMechanism": "open"})
                settled(panel, "open")
                # The latest drawing of this scenario's open panel: applying
                # settings it already has draws nothing new.
                open_painted = capture(panel, "open", scenario_start)
                before = time.time() * 1000
                # "Opens on" belongs to a panel that can close, so it is set
                # With the mechanism (hidden while the panel is open).
                configure(panel, {"presentationMode": "collapsed", "collapseMechanism": mechanism,
                                  "presentationTrigger": "click"})
                settled(panel, "collapsed")
                collapsed_painted = capture(panel, "collapsed", before)
                before = time.time() * 1000
                assert panel_call("requestPanelPresentation", "(ss)", (panel, "open"))
                settled(panel, "open")
                reopened_painted = capture(panel, "open", before)
                # A collapse closes the panel: fewer pixels, and narrower along the
                # axis it closes on. A theme's end caps may stay as its handle.
                opened, collapsed, reopened = open_painted, collapsed_painted, reopened_painted
                shrinks = {"collapse-horizontal": ("width",), "collapse-vertical": ("height",),
                           "collapse-radial": ("width", "height")}.get(mechanism, ())
                visible = opened["painted"] > 0 and opened["entries"] > 0 \
                    and collapsed["painted"] <= 0.8 * opened["painted"] \
                    and all(collapsed["painted"] == 0 or collapsed[axis] <= 0.85 * opened[axis] for axis in shrinks)
                restored = opened["painted"] > 0 \
                    and abs(reopened["painted"] - opened["painted"]) <= 0.15 * opened["painted"]
                row = {"scenario": name, "panel": panel, "renderer": tier, "mechanism": mechanism,
                       "open": opened, "collapsed": collapsed, "reopened": reopened,
                       "visible": visible, "restored": restored}
                rows.append(row)
                print("MECHANISM " + ("PASS" if visible and restored else "FAIL") + ": " + json.dumps(row), flush=True)
                if not (visible and restored):
                    failures.append(row)
              except AssertionError as error:
                row = {"scenario": name, "panel": panel, "renderer": tier, "mechanism": mechanism,
                       "error": str(error)[:200]}
                rows.append(row)
                failures.append(row)
                print("MECHANISM FAIL: " + json.dumps(row), flush=True)
                assert panel_call("requestPanelPresentation", "(ss)", (panel, "open"))
            for mechanism in unoffered:
                revision = panel_call("dockConfiguration", "(s)", (panel,))["settingsRevision"]
                result = panel_call("applyPanelSettingsTransaction", "(sta{sv}a{sv})", (panel, revision,
                    values({"presentationMode": "collapsed", "collapseMechanism": mechanism}), {}))
                row = {"scenario": name, "panel": panel, "renderer": tier, "mechanism": mechanism,
                       "offered": False, "refused": result.get("success") is not True,
                       "errorCode": result.get("errorCode", "")}
                rows.append(row)
                print("MECHANISM " + ("REFUSED" if row["refused"] else "FAIL") + ": " + json.dumps(row), flush=True)
                if not row["refused"]:
                    failures.append(row)
            configure(panel, {"presentationMode": "open", "collapseMechanism": "open"})
        (evidence / "presentation-mechanism-matrix.json").write_text(json.dumps(rows, indent=1))
        assert not failures, "presentation mechanisms without a visible result: " + json.dumps(failures)
        print(f"PASS: {sum(1 for r in rows if r.get('offered', True))} offered mechanisms visibly collapse and "
              f"reopen; {sum(1 for r in rows if not r.get('offered', True))} unoffered ones are refused", flush=True)

    def run_content_matrix():
        import subprocess

        panels = ("bottom", free_panel)
        native_id = int(panel_call("dockConfiguration", "(s)", ("bottom",))["nativePanelId"])

        def native_widgets():
            return call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                        (f"print(JSON.stringify(panelById({native_id}).widgets().map(w => w.id).sort()));",))

        widgets_before = native_widgets()
        desktop = root / "data/applications/org.archdock.overlayfixture.desktop"
        desktop.write_text("[Desktop Entry]\nType=Application\nName=Private overlay fixture\n"
                           "Exec=/usr/bin/true\nIcon=applications-system\n")
        subprocess.run(["kbuildsycoca6", "--noincremental"], check=True, stdout=subprocess.DEVNULL)
        assert panel_call("pinDockUrls", "(as)", ([desktop.as_uri()],))
        assert panel_call("pinPanelUrls", "(sas)", (free_panel, [desktop.as_uri()]))
        app_ids = {}

        def snapshot(panel):
            return panel_call("panelSettingsEditorSnapshot", "(ss)", (panel, "studio"))

        def fields(panel):
            return {row["key"]: row for row in snapshot(panel)["panelFields"]}

        def runtime(panel="bottom"):
            return panel_call("contentRuntimeSnapshot", "(s)", (panel,))

        def rows(panel):
            return observations.get(("segments", panel, ""), {}).get("entries", [])

        def overlay(panel):
            return next((row for row in rows(panel) if row["app"] == app_ids[panel]), {})

        for panel in panels:
            assert "showBadges" not in fields(panel), "unsupported source control advertised"
            entries = panel_call("dockEntriesForPanel", "(ss)", (panel, "hybrid"))
            assert not any(row.get("isStatus") for row in entries), "status must be explicitly selected"
            app_ids[panel] = next(row["appId"] for row in entries if row["displayName"] == "Private overlay fixture")
            supported = runtime(panel)["availableSources"]
            assert {"status:cpu", "status:memory"} <= set(supported)
            offered = {row["appId"] for row in fields(panel)["segments"]["availableEntries"] if row.get("isStatus")}
            assert offered == set(supported), "unavailable hardware was advertised"
            segments = snapshot(panel)["panelValues"]["segments"]
            segments[0]["presentation"] = "open"
            segments.append(dict(segments[1], id="readings", source="status", order=2,
                                 entryIds=["status:cpu", "status:memory"]))
            configure(panel, {"segments": segments})

        sender = Gio.DBusConnection.new_for_address_sync(address,
            Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION,
            None, None)

        def update(count, progress, urgent=True):
            sender.emit_signal(None, "/Overlay", "com.canonical.Unity.LauncherEntry", "Update",
                GLib.Variant("(sa{sv})", ("application://" + desktop.name, {
                    "count": GLib.Variant("x", count), "count-visible": GLib.Variant("b", True),
                    "progress": GLib.Variant("d", progress), "progress-visible": GLib.Variant("b", True),
                    "urgent": GLib.Variant("b", urgent)})))

        try:
            update(7, 0.42)
            sender.flush_sync(None)
            for panel in panels:
                wait_for(lambda: overlay(panel).get("badge") == "7" and overlay(panel).get("badgeVisible")
                         and overlay(panel).get("progress") == 0.42 and overlay(panel).get("progressVisible")
                         and overlay(panel).get("attention"), "native/free live overlay layers")
                wait_for(lambda: len([row for row in rows(panel) if row["app"].startswith("status:")
                         and row["statusVisible"] and row["status"].endswith("%")]) == 2, "real status readings rendered")
                assert len({row["app"] for row in rows(panel)}) == len(rows(panel)), "duplicate segment ownership"
                assert next(row for row in rows(panel) if row["app"] == folder_app_ids[panel])["segment"] == "files"
                click_entry(panel, button=272)
                wait_for(lambda: folder_window(panel).get("visible"),
                         "folder opens alongside status and application overlays")
                escape()
                wait_for(lambda: not folder_window(panel).get("visible"), "combined folder dismissed")
            assert native_widgets() == widgets_before, "status selection duplicated native applets"

            outcome = panel_call("activateDockEntryOutcome", "(s)", (app_ids["bottom"],))
            assert outcome["outcome"] == "succeeded", outcome
            # Both panels show the one outcome, for five seconds: seen on both
            # before either is changed, which can take longer than that.
            wait_for(lambda: all(overlay(panel).get("temporary") for panel in panels),
                     "actual launch outcome rendered on both panels")
            for panel in panels:
                preferences = {"showBadges": False, "showProgress": False, "showTemporaryStatus": False}
                configure(panel, preferences)
                wait_for(lambda: overlay(panel) and not any(overlay(panel).get(key)
                         for key in ("badgeVisible", "progressVisible", "temporary")), "overlay preferences applied")
                assert all(snapshot(panel)["panelValues"][key] is False for key in preferences)
                configure(panel, {key: True for key in preferences})

            before, started = runtime()["contentRevision"], time.monotonic()
            for index in range(100):
                update(index, index / 100.0)
            sender.flush_sync(None)
            # A host refresh can draw the latest source snapshot before the
            # backend's separate 100 ms content-publication timer fires.
            # Require that publication too within the original wait deadline.
            wait_for(lambda: all(overlay(panel).get("badge") == "99" and overlay(panel).get("progress") == 0.99
                     for panel in panels) and runtime()["contentRevision"] > before,
                     "burst drawn with its coalesced content publication")
            changes = runtime()["contentRevision"] - before
            assert 0 < changes < 100 and changes <= (time.monotonic() - started) * 10 + 3, changes
            print(f"PASS: native/free combined content, persisted overlay controls, no applet duplicates; 100 updates/{changes} revisions", flush=True)

            click([1200, 500])
            # Procedural panels support linear collapse, but not split/shutter
            # mechanisms. Keep that rejection, then exercise native host hiding. The visible
            # free host remains an overlay consumer but opts out of status.
            current = snapshot("bottom")
            rejected = panel_call("applyPanelSettingsTransaction", "(sta{sv}a{sv})", ("bottom", current["revision"],
                values({"presentationMode": "collapsed", "collapseMechanism": "split"}), {}))
            assert not rejected["success"] and rejected["errorCode"] == "capability-unavailable", rejected
            assert snapshot("bottom")["revision"] == current["revision"]
            free_segments = snapshot(free_panel)["panelValues"]["segments"]
            configure(free_panel, {"segments": free_segments[:2]})
            hidden_window = visibility_discriminator()
            # Allow an already queued worker result to settle before measuring.
            time.sleep(0.25)
            concealed = runtime()["sampleCount"]
            update(155, 0.55, False)
            sender.flush_sync(None)
            until = time.monotonic() + 2.2
            while time.monotonic() < until:
                pump()
                time.sleep(0.02)
            assert runtime()["sampleCount"] == concealed, "concealed status polling continued"
            assert overlay("bottom")["badge"] == "99", "concealed host consumed overlay refreshes"
            assert overlay(free_panel)["badge"] == "155", "visible free host lost live updates"
            bottom_shown_again(hidden_window)
            configure(free_panel, {"segments": free_segments})
            wait_for(lambda: all(opened(panel) and overlay(panel).get("badgeVisible")
                     and overlay(panel).get("badge") == "155" and overlay(panel).get("progress") == 0.55
                     and not overlay(panel).get("attention") for panel in panels), "reveal renders latest content")
            wait_for(lambda: runtime()["sampleCount"] > concealed, "revealed status polling resumed")
            print("PASS: hidden native host defers overlays while visible free host updates; no visible status consumer pauses sampling; reveal resumes", flush=True)
        finally:
            sender.close_sync(None)
        for panel in panels:
            wait_for(lambda: overlay(panel) and not overlay(panel).get("badgeVisible")
                     and not overlay(panel).get("progressVisible") and not overlay(panel).get("attention"),
                     "disconnected source clears real overlay layers")
            assert not {"showBadges", "showProgress"} & fields(panel).keys(), "unavailable controls remain exposed"
            wait_for(lambda: not overlay(panel).get("temporary"), "temporary backend outcome expires")
        print("PASS: source disconnect removes native/free feedback and controls; temporary status expires", flush=True)
        switched_off_panel_gives_its_edge_back()
        grown_icons_past_the_panel()
        glowing_panel_reaches_past()
        segmented_panel_draws_its_whole_look()
        length_set_panel_is_the_dock_all_along()
        fill_and_a_longer_length_end_at_the_screens_end()
        studio_holds_a_hiding_panel_shown()
        deep_segment_whole_in_the_clear_window()
        used_cover_panel_over_a_maximized_window()
        plasma_edits_of_the_panel_are_kept()
        plasma_panels_at_one_end_stand_side_by_side()
        panels_grow_with_their_icons()

    def run_runtime_ui_matrix():
        import subprocess
        from urllib.parse import unquote
        gi.require_version("Gdk", "4.0")
        from gi.repository import Gdk
        from PySide6.QtGui import QColor, QImage

        wait_for(lambda: 16 in devices, "native scroll capability ready")
        probe_log = (root / "logs/ui-input-probe.log").open("w")
        environment = dict(os.environ, ARCHDOCK_NATIVE_UI_PROBE="1", QT_QUICK_CONTROLS_STYLE="org.kde.desktop",
                           QT_NO_XDG_DESKTOP_PORTAL="1", XDG_DATA_HOME=str(root / "ui-data"))
        with (root / "logs/icon-tiles-native.log").open("w") as tile_log:
            tiles = subprocess.run([str(pathlib.Path(os.environ["ARCHDOCK_BUILD_DIR"]) / "panel-window-capability-test"),
                                    "studioIconTiles", "studioFolderItemNames", "studioPlainSurfaceOffers3DWhereItWorks", "studioPanelMotionControls", "tiltEditorsFollowTheSelectedRenderer"],
                                   env=environment, stdout=tile_log, stderr=subprocess.STDOUT, timeout=60)
            assert tiles.returncode == 0, ("native Icon Tiles edit/Cancel/Apply/persistence failed\n"
                + (root / "logs/icon-tiles-native.log").read_text())
        # A 3D edge panel's and bar's Appearance and Pedestals pages as Panel
        # Studio draws them with real graphics: its panelpaper list, and its
        # Auto stands' height on Pedestals > 3D; and the colours a see-through
        # decoration has in 3D.
        with (root / "logs/edge-3d-studio-native.log").open("w") as edge_log:
            edge = subprocess.run([str(pathlib.Path(os.environ["ARCHDOCK_BUILD_DIR"]) / "panel-window-capability-test"),
                                   "studioEdgePanelIn3DShowsItsPanelpaper", "edgeAutoStandsIn3DOfferPedestalHeight",
                                   "studioColoursThatShowOnTheLaserGate"],
                                  env=environment, stdout=edge_log, stderr=subprocess.STDOUT, timeout=90)
            assert edge.returncode == 0, ("native 3D edge panel Studio pages failed\n"
                + (root / "logs/edge-3d-studio-native.log").read_text())
        probe = subprocess.Popen([str(pathlib.Path(os.environ["ARCHDOCK_BUILD_DIR"]) / "panel-window-capability-test"),
                                  "studioPageWheelInput"], env=environment, stdout=probe_log, stderr=subprocess.STDOUT)
        def ui():
            path = root / "ui-probe.json"
            return json.loads(path.read_text()) if path.exists() else {}
        def ui_point(local):
            window = wait_for(lambda: next((w for w in kwin_geometry()["windows"]
                if w["caption"] == "Arch Dock UI input probe"), None), "native Studio probe window")
            assert window["buffer"][2:] == ui()["size"], (window, ui())
            return [window["buffer"][axis] + local[axis] for axis in (0, 1)]
        try:
            wait_for(lambda: ui().get("controls"), "production Studio controls observed")
            before = ui()
            page_start = before
            wheel(ui_point(before["header"]), 0, 32)
            wait_for(lambda: ui()["outerY"] > before["outerY"] or ui()["innerY"] > before["innerY"],
                     "Wayland vertical page wheel")
            for _ in range(4):
                wheel(ui_point(ui()["header"]), 0, -120, discrete=True)
                time.sleep(0.08)
                if ui()["outerY"] == page_start["outerY"] and ui()["innerY"] == page_start["innerY"]:
                    break
            wait_for(lambda: ui()["outerY"] == page_start["outerY"] and ui()["innerY"] == page_start["innerY"],
                     "reverse Wayland page wheel restores the visible tab strip")
            # Input must never change the selected page.
            selection = page_start["selection"]
            for name, direction in (("nextTabs", 1), ("previousTabs", -1)):
                before = ui()
                assert before[name]["enabled"], before
                motion(ui_point(before[name]["point"]))
                lib.ei_device_button_button(devices[2], 272, True)
                lib.ei_device_frame(devices[2], lib.ei_now(context))
                sync_input()
                lib.ei_device_button_button(devices[2], 272, False)
                lib.ei_device_frame(devices[2], lib.ei_now(context))
                sync_input()
                wait_for(lambda: direction * (ui()["tabX"] - before["tabX"]) > 0,
                         "Wayland tab navigation arrow " + name)
                assert ui()["selection"] == selection, ui()
            before = ui()
            wheel(ui_point(before["tabs"]), 120, 0, discrete=True)
            wait_for(lambda: ui()["tabX"] > before["tabX"], "Wayland horizontal tab wheel")
            before = ui()
            wheel(ui_point(before["tabs"]), 0, 120, discrete=True, shift=True)
            wait_for(lambda: ui()["tabX"] > before["tabX"], "Wayland Shift-wheel tab scrolling")
            assert ui()["selection"] == selection, ui()
            for prefix in ("studio-spin-", "studio-combo-"):
                def visible_control():
                    state = ui()
                    vx, vy, vw, vh = state["viewport"]
                    return next((row for row in state["controls"] if row["name"].startswith(prefix)
                        and vx <= row["point"][0] < vx + vw and vy <= row["point"][1] < vy + vh), None)
                for _ in range(10):
                    if visible_control(): break
                    wheel(ui_point(ui()["header"]), 0, 35)
                    pump(); time.sleep(0.07)
                control = wait_for(visible_control, "visible native " + prefix)
                before = ui()
                wheel(ui_point(control["point"]), 0, 120, discrete=True)
                wait_for(lambda: ui()["outerY"] != before["outerY"] or ui()["innerY"] != before["innerY"],
                         "native control wheel scrolls the page")
                assert next(row for row in ui()["controls"] if row["name"] == control["name"])["value"] == control["value"]
            (root / "ui-probe.done").touch()
            assert probe.wait(timeout=5) == 0, (root / "logs/ui-input-probe.log").read_text()
            print("PASS: real Wayland tab arrows, vertical, horizontal, Shift-wheel and SpinBox/ComboBox input preserve settings", flush=True)
        finally:
            print("Native Studio final state:", json.dumps(ui()), flush=True)
            if probe.poll() is None:
                probe.terminate()
                try: probe.wait(timeout=3)
                except subprocess.TimeoutExpired: probe.kill(); probe.wait(timeout=3)
            probe_log.close()

        desktop = root / "data/applications" / (app_id + ".desktop")
        desktop.parent.mkdir(exist_ok=True)
        desktop.write_text("[Desktop Entry]\nType=Application\nName=Runtime drag fixture\nExec=/usr/bin/true\nIcon=applications-system\n")
        folder = root / "Custom folder"
        folder.mkdir()
        icon = root / "custom icon.png"
        # Qt writes this trusted fixture without a nested Glycin sandbox,
        # which cannot start inside the installed-payload overlay namespace.
        image = QImage(64, 64, QImage.Format.Format_RGBA8888)
        image.fill(QColor("#ff22cc"))
        assert image.save(str(icon), "PNG"), "custom folder icon fixture written"
        (folder / ".directory").write_text("[Desktop Entry]\nIcon=" + str(icon) + "\n")
        offered, outcomes = [desktop.as_uri()], []
        failed_drags = set()
        drag_starts = []
        source = Gtk.DragSource.new()
        source.set_actions(Gdk.DragAction.COPY)
        source.connect("prepare", lambda *_: Gdk.ContentProvider.new_for_bytes(
            "text/uri-list", GLib.Bytes.new((offered[0] + "\r\n").encode())))
        source.connect("drag-cancel", lambda _, transfer, reason: failed_drags.add(transfer) or False)
        source.connect("drag-end", lambda _, transfer, delete: outcomes.append(
            transfer not in failed_drags and bool(transfer.get_selected_action())))
        source.connect("drag-begin", lambda *_: drag_starts.append(offered[0]))
        label = Gtk.Label(label="Native URI drag source")
        label.add_controller(source)
        first.set_child(label)
        first.set_title("Runtime drag source")
        first.set_default_size(180, 140)
        first.present()
        wait_for(lambda: first.get_mapped(), "native drag source mapped")
        # Wayland clients cannot place their own windows. Use the private KWin
        # scripting API to keep this owned source clear of the desktop applet.
        placement = root / "drag-source-placement.js"
        placement.write_text('const w = workspace.windowList().find(w => w.caption === "Runtime drag source"'
            ' && w.resourceClass === "' + app_id + '"); if (w) w.frameGeometry = {x:1040,y:20,width:180,height:140};')
        plugin = "org.archdock.runtime-drag-placement"
        script = call("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting", "loadScript", "(ss)", (str(placement), plugin))
        assert script >= 0
        try: call("org.kde.KWin", "/Scripting/Script" + str(script), "org.kde.kwin.Script", "run")
        finally: call("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting", "unloadScript", "(s)", (plugin,))
        def source_point():
            w = next(w for w in kwin_geometry()["windows"] if w["caption"] == "Runtime drag source")
            return [w["x"] + w["width"] / 2, w["y"] + w["height"] / 2]
        configure(free_panel, {"type": "launcher", "layout": "ring", "layoutRadius": 120,
                              "rendererTier": "procedural2d", "acceptDrops": True})
        native_before = panel_call("dockEntriesForPanel", "(ss)", ("bottom", "launcher"))
        def rows(): return panel_call("dockEntriesForPanel", "(ss)", (free_panel, "launcher"))
        def observed(app): return observations.get(("entry", free_panel, app), {})
        def entry_point(app):
            # Use the exposed part of a platform entry. Mapping the
            # native window pumps new QML observations, so refresh this point
            # too when switching between differently sized flat/3D scenes.
            def latest():
                data = observed(app)
                return (data["hostSize"], data["inputPoint"]) if data.get("inputPoint") else None
            data = wait_for(latest, "real visible dropped entry")
            return native_point(*data, current_target=latest)
        def drop(uri, target, accepted=True):
            # A refused drop can leave the private Plasma desktop focused.
            # Restore the owned source through KWin before the next real drag;
            # a popup dismissal must not consume that drag's first press.
            wait_for(lambda: source.get_drag() is None, "previous native drag fully released")
            kwin_geometry(activate_drag_source=True)
            wait_for(lambda: any(w["app"] == app_id and w["caption"] == "Runtime drag source"
                and w["active"] for w in geometry["value"]["windows"]), "native drag source activated")
            offered[0] = uri
            previous = len(outcomes)
            previous_starts = len(drag_starts)
            previous_result = observations.get(("drop-result", free_panel, ""), {}).get("at", 0)
            drag(source_point(), target)
            wait_for(lambda: len(drag_starts) == previous_starts + 1 and drag_starts[-1] == uri,
                     "owned source began exactly one native URI drag")
            wait_for(lambda: len(outcomes) == previous + 1 and source.get_drag() is None,
                     "Wayland drop completed and source drag cleared")
            if accepted:
                assert outcomes[-1], (uri, outcomes)
            if panel_call("dockConfiguration", "(s)", (free_panel,))["acceptDrops"]:
                receipt = wait_for(lambda: observations.get(("drop-result", free_panel, ""), {}).get("at", 0) > previous_result
                    and observations[("drop-result", free_panel, "")], "Arch Dock drop result observed")
                assert receipt["accepted"] == accepted and [unquote(value) for value in receipt["urls"]] == [unquote(uri)], (receipt, rows())
            if not accepted:
                print("Private desktop fallback after refused drop:", json.dumps(kwin_geometry()), flush=True)
                escape()
                wait_for(lambda: not any(w["popup"] for w in kwin_geometry()["windows"]),
                         "private desktop fallback menu dismissed")
        host = wait_for(lambda: observations.get(("host", free_panel, ""), {}).get("dropEnabled")
            and observations[("host", free_panel, "")], "empty free launcher drop area ready")
        target = native_point(host["rect"][2:], host["dropPoint"])
        drop(desktop.as_uri(), target)
        wait_for(lambda: len(rows()) == 1, "empty free launcher drop persisted")
        app = rows()[0]["appId"]
        drop(folder.as_uri(), entry_point(app))
        wait_for(lambda: len(rows()) == 2, "folder drop on existing entry persisted")
        folder_id = next(row["appId"] for row in rows() if row.get("isFolder"))
        drop(folder.as_uri(), entry_point(app))
        assert len(rows()) == 2, rows()
        drop("https://example.invalid/unsupported", entry_point(app), False)
        assert len(rows()) == 2, rows()
        # A drop on a Plasma-held panel that the dock does not take adds no
        # Plasma launcher widget. With Accept drops off nothing of the dock
        # catches the drag (on a Tasks panel each icon still refuses a drop
        # itself, so a drop there would prove nothing): before the fix it
        # reached Plasma's own panel, which made a launcher of it. The dock
        # is drawn in Plasma's own window for it (no Magnification, hover
        # animation, stands or glow reaching past the panel), so that
        # Plasma's panel lies under the drop: drawn in the see-through window,
        # a drop meets nothing of Plasma's.
        bottom_before = panel_call("dockConfiguration", "(s)", ("bottom",))
        bottom_kept = {key: bottom_before[key] for key in ("acceptDrops", "pedestalShape", "panelGlow",
                                                           "iconAnimation") if key in bottom_before}
        bottom_growth = bool(bottom_before.get("magnificationEnabled", True))
        bottom_native = int(bottom_before["nativePanelId"])

        def bottom_host():
            return observations.get(("host", "bottom", ""), {})

        def bottom_widget_types():
            return call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                        (f"print(JSON.stringify(panelById({bottom_native}).widgets().map(w => w.type).sort()));",))

        configure_global({"magnificationEnabled": False})
        configure("bottom", {"acceptDrops": False, "pedestalShape": "none", "panelGlow": 0.0,
                             "iconAnimation": "none"})
        host_now = wait_for(lambda: bottom_host() if bottom_host().get("dropEnabled") is False
                            and bottom_host().get("overflowHosting") is False else None,
                            "the bottom dock takes no drops and is drawn in Plasma's own window")
        widgets_before = bottom_widget_types()
        wait_for(lambda: source.get_drag() is None, "previous native drag fully released")
        kwin_geometry(activate_drag_source=True)
        wait_for(lambda: any(w["app"] == app_id and w["caption"] == "Runtime drag source"
            and w["active"] for w in geometry["value"]["windows"]), "native drag source activated")
        offered[0] = desktop.as_uri()
        previous = len(outcomes)
        drag(source_point(), native_point(host_now["rect"][2:], host_now["dropPoint"]))
        wait_for(lambda: len(outcomes) == previous + 1 and source.get_drag() is None,
                 "the drop on the bottom panel completed")
        refused = not outcomes[-1]
        escape()
        wait_for(lambda: not any(w["popup"] for w in kwin_geometry()["windows"]), "no popup left")
        evidence_shot("drop-the-dock-does-not-take")
        widgets_after = bottom_widget_types()
        assert refused and widgets_after == widgets_before, (outcomes[-1], widgets_before, widgets_after)
        # The panel's own drops are held off by the dock, let go in Plasma's
        # edit mode (where widgets are added and moved) and held again after.
        # Plasma's switch is read where Plasma's panel reads it, beside the
        # dock's own hold of it.
        def drops_held(held):
            return bottom_host().get("dropSwitchHeld") is held and bottom_host().get("panelDropsOff") is held

        assert drops_held(True), bottom_host()
        plasma_edit_mode(True)
        try:
            wait_for(lambda: drops_held(False), "in Plasma's edit mode the dock lets go of the panel's drop switch")
        finally:
            plasma_edit_mode(False)
        wait_for(lambda: drops_held(True), "after the edit mode the panel's drops are held off again")
        # Plasma's Add Widgets opens its edit mode too, so a widget dragged
        # from its list lands on the panel as before. Plasma clears the screen
        # for its edit mode and ends that mode when it hears that the windows
        # are back. Word of the last edit mode's end may still be on its way
        # and then ends the one opened here as well, so the windows are waited
        # for, and Add Widgets is asked for again when Plasma's own switch
        # went off. With that switch on, the dock has to let go.
        def shell_property(service, path, interface, name):
            return call(service, path, "org.freedesktop.DBus.Properties", "Get", "(ss)", (interface, name))

        def add_widgets_lets_go():
            wait_for(lambda: shell_property("org.kde.KWin", "/KWin", "org.kde.KWin", "showingDesktop") is False,
                     "the windows are back after the edit mode")
            for attempt in range(3):
                call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "toggleWidgetExplorer")
                deadline = time.monotonic() + 15
                while time.monotonic() < deadline:
                    pump()
                    if drops_held(False):
                        return
                    if attempt < 2 and not shell_property("org.kde.plasmashell", "/PlasmaShell",
                                                          "org.kde.PlasmaShell", "editMode"):
                        print("Plasma ended the edit mode of Add Widgets itself; asked for again", flush=True)
                        break
                    time.sleep(0.02)
            raise AssertionError(f"with Add Widgets open the dock lets go of the panel's drop switch: {bottom_host()}")

        try:
            add_widgets_lets_go()
        finally:
            plasma_edit_mode(False)
        wait_for(lambda: drops_held(True), "after Add Widgets the panel's drops are held off again")
        # The panel's own settings (its context menu's Show Panel
        # Configuration, opened here by Plasma's script), where widgets are
        # dragged too: the dock lets go while they are open. Plasma 6.8 opens
        # them inside its edit mode and closes them when that ends; the dock
        # also watches the settings themselves, should they ever open alone.
        # As with Add Widgets, a late word of the last edit mode's end ends
        # this one too: they are asked for again then.
        def panel_settings_opened():
            wait_for(lambda: shell_property("org.kde.KWin", "/KWin", "org.kde.KWin", "showingDesktop") is False,
                     "the windows are back after Add Widgets")
            for attempt in range(3):
                plasma_panel_settings(bottom_native)
                asked = time.monotonic()
                while time.monotonic() < asked + 15:
                    pump()
                    if bottom_host().get("panelSettingsOpen") is True:
                        return bottom_host()
                    if attempt < 2 and time.monotonic() > asked + 2 and not shell_property(
                            "org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "editMode"):
                        print("Plasma ended the edit mode of the panel's settings itself; asked for again", flush=True)
                        break
                    time.sleep(0.02)
            raise AssertionError(f"the panel's own settings opened: {bottom_host()}")

        try:
            settings_shown = panel_settings_opened()
            print("Panel settings opened; Plasma's edit mode:", settings_shown.get("plasmaEditMode"), flush=True)
            wait_for(lambda: drops_held(False),
                     "with the panel's own settings open the dock lets go of the panel's drop switch")
        finally:
            # They close with the edit mode; should they stay, the call that
            # opened them closes them. Never both at once: made as they close,
            # the call could open them again.
            plasma_edit_mode(False)
            try:
                wait_for(lambda: bottom_host().get("panelSettingsOpen") is False, "the panel's settings closed", seconds=10)
            except AssertionError:
                plasma_panel_settings(bottom_native)
        wait_for(lambda: bottom_host().get("panelSettingsOpen") is False and drops_held(True),
                 "after the panel's settings close its drops are held off again", seconds=20)
        # Plasma's own task manager, standing in the same panel, lets the
        # switch go as each of its drags ends. A stand-in widget beside the
        # dock lets it go once, and finds it already taken back.
        stand_in = str(call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                            (f"var w = panelById({bottom_native}).addWidget('org.archdock.test.dropswitch');"
                             " print(w ? w.id : -1);",))).strip()
        try:
            assert stand_in.lstrip("-").isdigit() and int(stand_in) >= 0, stand_in
            let_go = wait_for(lambda: observations.get(("dropSwitchLetGo", "", "")),
                              "the stand-in for Plasma's task manager let go of the panel's drop switch")
            assert let_go["found"] >= 1 and let_go["before"] is True, let_go
            assert let_go["after"] is True, let_go
            wait_for(lambda: drops_held(True),
                     "after the stand-in for Plasma's task manager lets go of the panel's drop switch"
                     " the dock holds it again")
        finally:
            if stand_in.lstrip("-").isdigit() and int(stand_in) >= 0:
                call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                     (f"var w = panelById({bottom_native}).widgetById({int(stand_in)}); if (w) w.remove();",))
        configure("bottom", bottom_kept)
        configure_global({"magnificationEnabled": bottom_growth})
        print("PASS: a drop the dock does not take adds no Plasma launcher widget; in Plasma's edit mode, with"
              " Add Widgets open and with the panel's own settings open the dock lets go of the panel's drop"
              " switch, and it takes the switch back when a stand-in for Plasma's task manager lets it go",
              flush=True)
        configure(free_panel, {"acceptDrops": False})
        drop(desktop.as_uri(), entry_point(app), False)
        assert len(rows()) == 2, rows()
        configure(free_panel, {"acceptDrops": True})
        wait_for(lambda: observations.get(("host", free_panel, ""), {}).get("dropEnabled"),
                 "live free launcher re-enabled its drop area")
        for desktop_name in ("org.kde.dolphin.desktop", "org.kde.konsole.desktop"):
            path = pathlib.Path("/usr/share/applications") / desktop_name
            assert path.is_file(), path
            count = len(rows())
            drop(path.as_uri(), entry_point(folder_id))
            wait_for(lambda: len(rows()) == count + 1, "real KDE application drop")
        before_order = [row["appId"] for row in rows()]
        drag(entry_point(before_order[0]), entry_point(before_order[-1]))
        wait_for(lambda: [row["appId"] for row in rows()] != before_order, "native pointer reorder committed")
        assert set(row["appId"] for row in rows()) == set(before_order)
        wait_for(lambda: not panel_call("panelInteractionGuards", "(s)", (free_panel,))["dragActive"]
            and all(not observed(row["appId"]).get("dragging", True) for row in rows()), "drag guard cleared")
        assert panel_call("dockEntriesForPanel", "(ss)", ("bottom", "launcher")) == native_before
        for tier, theme in (("procedural2d", ""), ("baked2.5d", "ring-platform-blue"),
                            ("true3d", "mesh-platform-cyan")):
            # The turning checks below ask for the whole panel to move
            #; the entries' travel is checked after them.
            configure(free_panel, {"rendererTier": tier, "panelThemeId": theme, "completeThemeId": theme,
                                   "panelMotionTarget": "panel"})
            for row in rows():
                wait_for(lambda: observed(row["appId"]).get("iconSource") == row["iconName"]
                    and observed(row["appId"]).get("glyphValid")
                    and all(v > 0 for v in observed(row["appId"])["glyphSize"])
                    and observed(row["appId"]).get("meshActive") == (tier == "true3d"),
                    "native application/folder glyph in " + tier + ": " + row["appId"])
            def host_state(): return observations.get(("host", free_panel, ""), {})
            # The glyph facts above are the same in 2D and baked 2.5D, so they
            # do not show that the new surface has replaced the previous one.
            # Wait for its own input region, then for entry positions sampled
            # on it: a wheel sent to the previous surface proves nothing.
            region = "platform-mask" if tier == "baked2.5d" else "geometry-band"
            before = wait_for(lambda: host_state().get("inputRegion") == region
                and host_state().get("rotation", {}).get("wheelAvailable")
                and host_state(), "live wheel rotation ready in " + tier)
            wait_for(lambda: all(observed(row["appId"]).get("sample", 0) > before["at"] for row in rows()),
                     "entries observed on the " + tier + " surface")
            angle = before["rotation"]["angle"]
            wheel(entry_point(app), 0, -120, discrete=True)
            wait_for(lambda: abs(host_state()["rotation"]["angle"] - (angle + 15) % 360) < 0.01,
                "Wayland wheel turns free panel clockwise in " + tier)
            wheel(entry_point(app), 0, 120, discrete=True)
            wait_for(lambda: abs(host_state()["rotation"]["angle"] - angle) < 0.01,
                "Wayland wheel reverses free panel in " + tier)
            # The wheel belongs to the whole drawn surface, not to the icons:
            # the bare platform between two icons turns the panel both ways,
            # and the empty interior leaves it alone.
            probe = wait_for(lambda: host_state().get("surfacePoint") and host_state().get("interiorPoint")
                and host_state(), "bare dock surface and empty interior located in " + tier)
            surface = native_point(probe["rect"][2:], probe["surfacePoint"])
            interior = native_point(probe["rect"][2:], probe["interiorPoint"])
            wheel(surface, 0, -120, discrete=True)
            wait_for(lambda: abs(host_state()["rotation"]["angle"] - (angle + 15) % 360) < 0.01,
                "Wayland wheel turns from the bare surface in " + tier)
            wheel(surface, 0, 120, discrete=True)
            wait_for(lambda: abs(host_state()["rotation"]["angle"] - angle) < 0.01,
                "Wayland wheel reverses from the bare surface in " + tier)
            stamp = host_state()["at"]
            wheel(interior, 0, -120, discrete=True)
            wait_for(lambda: host_state()["at"] > stamp + 400, "host observed after the interior wheel")
            assert abs(host_state()["rotation"]["angle"] - angle) < 0.01, (
                "the empty interior turned the panel in " + tier, host_state()["rotation"])
            print(f"PASS: {tier}: wheel on the bare surface both ways; empty interior passes through "
                  f"({probe['inputRegion']})", flush=True)
            for mode, direction in (("clockwise", 1), ("counter-clockwise", -1)):
                configure(free_panel, {"panelRotationMode": mode, "panelRotationSpeed": 90,
                    "panelRotationTrigger": "idle"})
                before = wait_for(lambda: host_state()["rotation"]["active"] and host_state(), "continuous motion active")
                angle = before["rotation"]["angle"]
                wait_for(lambda: 0.1 < (direction * (host_state()["rotation"]["angle"] - angle)) % 360 < 90,
                    "continuous " + mode + " motion in " + tier)
            configure(free_panel, {"panelRotationMode": "none"})
            wait_for(lambda: not host_state()["rotation"]["active"], "continuous rotation disabled")
            # "Continuous motion moves" Items: the same wheel moves the entries
            # one slot along the panel's path and the panel stays still.
            configure(free_panel, {"panelMotionTarget": "items"})
            ready = wait_for(lambda: host_state().get("rotation", {}).get("travelAvailable")
                and not host_state()["rotation"]["wheelAvailable"] and host_state(),
                "live wheel travel ready in " + tier)
            angle, travel = ready["rotation"]["angle"], ready["rotation"]["travel"]
            point = entry_point(app)
            wheel(point, 0, -120, discrete=True)
            wait_for(lambda: abs(host_state()["rotation"]["travel"] - (travel + 1)) < 1e-6,
                "Wayland wheel moves the entries along the path in " + tier)
            assert abs(host_state()["rotation"]["angle"] - angle) < 0.01, (
                "the panel turned while its entries travelled in " + tier, host_state()["rotation"])
            wheel(point, 0, 120, discrete=True)
            wait_for(lambda: abs(host_state()["rotation"]["travel"] - travel) < 1e-6,
                "Wayland wheel moves the entries back in " + tier)
            if tier == "procedural2d":
                # A pointer reorder and a URI drop land on the entries where
                # they travelled to.
                wheel(point, 0, -120, discrete=True)
                wait_for(lambda: abs(host_state()["rotation"]["travel"] - (travel + 1)) < 1e-6,
                         "entries travelled before the reorder")
                def observed_since(stamp):
                    return all(observed(row["appId"]).get("sample", 0) > stamp + 50 for row in rows())
                moved_at = time.time() * 1000
                wait_for(lambda: observed_since(moved_at), "entries observed where they travelled")
                order = [row["appId"] for row in rows()]
                drag(entry_point(order[0]), entry_point(order[-1]))
                wait_for(lambda: [row["appId"] for row in rows()] != order,
                         "pointer reorder of travelled entries committed")
                wait_for(lambda: not panel_call("panelInteractionGuards", "(s)", (free_panel,))["dragActive"]
                    and all(not observed(row["appId"]).get("dragging", True) for row in rows()),
                    "drag guard cleared after the travelled reorder")
                travelled = root / "data/applications" / "org.archdock.travelled.desktop"
                travelled.write_text("[Desktop Entry]\nType=Application\nName=Travelled drop\n"
                                     "Exec=/usr/bin/true\nIcon=help-browser\n")
                settled_at = time.time() * 1000
                wait_for(lambda: observed_since(settled_at), "reordered entries observed")
                count = len(rows())
                drop(travelled.as_uri(), entry_point(rows()[0]["appId"]))
                wait_for(lambda: len(rows()) == count + 1, "a URI dropped on a travelled entry is kept")
                wheel(point, 0, 120, discrete=True)
                wait_for(lambda: abs(host_state()["rotation"]["travel"] - travel) < 1e-6,
                         "entries travelled back after the drop")
                print("PASS: procedural2d: a pointer reorder and a URI drop land on travelled entries",
                      flush=True)
            print(f"PASS: {tier}: the wheel moves the entries along the path both ways; the panel stays still",
                  flush=True)
            configure(free_panel, {"panelMotionTarget": "panel"})
        configuration = panel_call("dockConfiguration", "(s)", (free_panel,))
        record = configuration["panel"]
        def free_geometry(command=None, clear=False):
            write = ""
            if command is not None:
                # A place on the screen, as Arch Dock asks for one.
                payload = dict(command, panelId=free_panel, ownerToken=record["freeOwnershipToken"], space="screen")
                write = "widget.writeConfig(\"auditionRestoreGeometry\", " + json.dumps(json.dumps(payload)) + ");"
            elif clear:
                write = "widget.writeConfig(\"auditionRestoreGeometry\", \"\");"
            script = f'''const desktop = desktopById({record["freeDesktopContainmentId"]});
                const widget = desktop ? desktop.widgetById({record["freeDockAppletId"]}) : null;
                if (!widget || widget.type !== "org.archdock.dock") throw new Error("missing owned widget");
                widget.currentConfigGroup = ["General"];
                if (String(widget.readConfig("panelId", "")) !== {json.dumps(free_panel)} ||
                    String(widget.readConfig("ownerToken", "")) !== {json.dumps(record["freeOwnershipToken"])})
                    throw new Error("ownership mismatch");
                {write}
                const g = widget.geometry;
                print("ARCHDOCK_GEOMETRY:" + JSON.stringify({{x:g.x, y:g.y, width:g.width, height:g.height}}));'''
            reply = call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)", (script,))
            assert reply.strip().startswith("ARCHDOCK_GEOMETRY:"), reply
            return json.loads(reply.strip().split(":", 1)[1])
        # A move Arch Dock asks for is over with the panel's own report of
        # where it stands. One asked for while the last one's report is still
        # to come may be taken for a move made by hand and saved as the
        # panel's place, in the middle of the refused change below.
        def told_of(place):
            told = observations.get(("areaReport", free_panel, ""), {}).get("place")
            return told and abs(told[0] - place["x"]) < 1 and abs(told[1] - place["y"]) < 1

        actual = free_geometry()
        configure(free_panel, {"x": round(actual["x"]) + 40, "y": round(actual["y"]) + 30})
        moved = free_geometry()
        assert moved == dict(actual, x=round(actual["x"]) + 40, y=round(actual["y"]) + 30), (actual, moved)
        wait_for(lambda: told_of(moved), "the panel told of its move")
        drifted = dict(moved, x=moved["x"] + 5, y=moved["y"] + 4)
        free_geometry(command=drifted)
        wait_for(lambda: free_geometry() == drifted, "owned widget moved independently of saved intent")
        free_geometry(clear=True)
        wait_for(lambda: told_of(drifted), "the panel told of the move that is not in its settings")
        # A bounded invalid command must restore the actual moved widget,
        # not the older saved intent or a different desktop applet.
        before = panel_call("dockConfiguration", "(s)", (free_panel,))
        rejected = panel_call("applyPanelSettingsTransaction", "(sta{sv}a{sv})",
            (free_panel, int(before["settingsRevision"]), values({"x": 1000001}), {}))
        assert not rejected["success"] and rejected["rolledBack"], rejected
        assert free_geometry() == drifted
        after = panel_call("dockConfiguration", "(s)", (free_panel,))
        assert (after["x"], after["y"]) == (before["x"], before["y"])
        motion([1200, 500])
        # A free panel
        # has no opening or closing mechanism. Asking it to rest collapsed is
        # refused and it stays open; this replaces the hover opening and
        # closing of a collapsed free panel that was checked here.
        configure(free_panel, {"rendererTier": "procedural2d", "panelThemeId": "", "completeThemeId": ""})
        revision = panel_call("dockConfiguration", "(s)", (free_panel,))["settingsRevision"]
        refused = panel_call("applyPanelSettingsTransaction", "(sta{sv}a{sv})", (free_panel, revision,
            values({"presentationMode": "collapsed", "collapseMechanism": "collapse-horizontal"}), {}))
        # The free host offers no mechanism, so the resolver refuses it.
        assert not refused["success"] and refused["errorCode"] == "capability-unavailable" \
            and refused["errorMessage"] == "presentation-mechanism-unavailable", refused
        wait_for(lambda: opened(free_panel) and host_state().get("collapseProgress") == 0,
            "free panel stays open")
        print("PASS: real Wayland wheel and optional continuous rotation in 2D/3D; owned free position read-back/rollback; a free panel refuses to collapse and stays open", flush=True)
        # Last: a radius-300 ring grows the desktop widget, which keeps the place
        # it grew to, so no later step may depend on the panel's position.
        # Real free panels, with continuous animation off: free-9
        # (circular, Orange in true 3D, pitch 60, radius 300) and free-4
        # (circular, flat, radius 145). The wheel turns them from an icon
        # and from the bare platform once the scene rests: a changed pitch
        # eases in, and a point measured mid-way is not where the icon is.
        import math
        def host_state(): return observations.get(("host", free_panel, ""), {})
        owner_keys = ("layout", "layoutRadius", "rendererTier", "panelThemeId", "completeThemeId",
                      "scene3DCameraPitch", "scene3DCameraYaw", "panelRotationMode", "panelMotionTarget")
        baseline = {key: value for key, value in panel_call("dockConfiguration", "(s)", (free_panel,)).items()
                    if key in owner_keys}
        def resting(app):
            first = observed(app)
            time.sleep(0.35)
            # The log reader advances only in pump(). Compare two actual
            # scene samples rather than the same cached record twice.
            pump()
            second = observed(app)
            a, b = first.get("center"), second.get("center")
            return a and b and second.get("sample", 0) > first.get("sample", 0) \
                and math.hypot(a[0] - b[0], a[1] - b[1]) < 0.5
        for name, settings in (
                ("owner free-9", {"layout": "circular", "layoutRadius": 300, "rendererTier": "true3d",
                                  "panelThemeId": "arc-platform-orange", "completeThemeId": "arc-platform-orange",
                                  "scene3DCameraPitch": 60, "scene3DCameraYaw": 5, "panelRotationMode": "none",
                                  "panelMotionTarget": "panel"}),
                ("owner free-4", {"layout": "circular", "layoutRadius": 145, "rendererTier": "procedural2d",
                                  "panelThemeId": "", "completeThemeId": "", "panelRotationMode": "none",
                                  "panelMotionTarget": "panel"})):
            configure(free_panel, settings)
            before = wait_for(lambda: host_state().get("rotation", {}).get("wheelAvailable")
                and not host_state()["rotation"]["active"] and host_state(), name + " wheel ready")
            wait_for(lambda: all(observed(row["appId"]).get("sample", 0)
                > max(before["at"], changed_at.get(free_panel, 0))
                and observed(row["appId"]).get("meshActive") == (settings["rendererTier"] == "true3d")
                for row in rows()),
                     "entries observed on " + name)
            wait_for(lambda: resting(app), name + " scene at rest")
            start = host_state()["rotation"]["angle"]
            def turned_to(degrees, what):
                wait_for(lambda: abs(host_state()["rotation"]["angle"] - degrees % 360) < 0.01,
                         "Wayland wheel turns " + name + " " + what + " with animation off")
                wait_for(lambda: resting(app), name + " scene at rest")
            def surface_point():
                probe = wait_for(lambda: host_state().get("surfacePoint") and host_state(),
                                 "bare surface located on " + name)
                return native_point(probe["rect"][2:], probe["surfacePoint"]), probe
            # Down at an icon, down on the bare platform, then back up the
            # same way: the panel rests where it started.
            wheel(entry_point(app), 0, -120, discrete=True)
            turned_to(start + 15, "from an icon")
            surface, probe = surface_point()
            wheel(surface, 0, -120, discrete=True)
            try:
                turned_to(start + 30, "from the bare platform")
            except AssertionError:
                print("MISSED WHEEL " + json.dumps({"probe": probe.get("surfacePoint"), "target": surface,
                      "missed": observations.get(("missedWheel", free_panel, ""))}), flush=True)
                raise
            surface, probe = surface_point()
            wheel(surface, 0, 120, discrete=True)
            turned_to(start + 15, "back from the bare platform")
            wheel(entry_point(app), 0, 120, discrete=True)
            turned_to(start, "back from an icon")
            print(f"PASS: {name}: wheel turns the panel both ways from an icon and the bare platform, "
                  "animation off", flush=True)
        configure(free_panel, baseline)

        # Last, so that no step before it depends on what it changes: a
        # Plasma panel at the top reserves room, so Plasma's widget area
        # starts below it, while Plasma reports a widget's place on the
        # screen. Asked for a place on the screen, the free panel stands
        # exactly there; moved by something else and put back after a refused
        # change, it stands exactly where it stood; and a place in the top
        # panel's own room keeps to the area's edge, as Plasma keeps its
        # widgets.
        def plasma_script(script):
            return call("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript", "(s)",
                        (script,)).strip()
        def widget_area():
            return observations.get(("host", free_panel, ""), {}).get("widgetArea", [0, 0])
        # Plasma's desktop eases its widgets to a changed widget area: a
        # place is read once it has held still for a while inside the area.
        def settled_place(description):
            state = {"value": None, "since": 0.0}
            def check():
                value, now = free_geometry(), time.monotonic()
                if value != state["value"]:
                    state["value"], state["since"] = value, now
                    return None
                return value if now - state["since"] >= 0.6 and value["y"] >= widget_area()[1] else None
            return wait_for(check, description)
        saved = panel_call("dockConfiguration", "(s)", (free_panel,))
        top_panel = int(plasma_script("const p = new Panel; p.location = 'top'; p.height = 66; print(p.id);"))
        wait_for(lambda: widget_area()[1] >= 66, "the widget area starts below a 66 px top panel")
        under = settled_place("the free panel settled below the top panel")
        configure(free_panel, {"x": round(under["x"]) + 40, "y": round(under["y"]) + 30})
        placed = settled_place("the free panel placed below the top panel")
        assert placed == dict(under, x=round(under["x"]) + 40, y=round(under["y"]) + 30), (under, placed)
        nudged = dict(placed, x=placed["x"] + 5, y=placed["y"] + 4)
        free_geometry(command=nudged)
        wait_for(lambda: free_geometry() == nudged, "owned widget moved under the top panel")
        free_geometry(clear=True)
        kept_before = panel_call("dockConfiguration", "(s)", (free_panel,))
        refused_move = panel_call("applyPanelSettingsTransaction", "(sta{sv}a{sv})",
            (free_panel, int(kept_before["settingsRevision"]), values({"x": 1000001}), {}))
        assert not refused_move["success"] and refused_move["rolledBack"], refused_move
        assert free_geometry() == nudged, "put back exactly where it stood, not lower"
        configure(free_panel, {"y": 10})
        kept = settled_place("the free panel kept out of the top panel's room")
        assert kept["y"] == widget_area()[1] and kept["x"] == kept_before["x"], (kept, widget_area(), kept_before)
        plasma_script(f"panelById({top_panel}).remove(); print('removed');")
        wait_for(lambda: widget_area()[1] == 0, "the top panel gone, the widget area starts at the top again")
        configure(free_panel, {"x": saved["x"], "y": saved["y"]})
        settled_place("the free panel back at its saved place")
        print("PASS: a free panel stands exactly where asked under a 66 px top panel, is put back exactly, "
              "and keeps out of the top panel's room", flush=True)

        print("PASS: actual Wayland URI/application/folder drops, deduplication, refusals, pointer reorder, native ownership and 2D/3D glyphs", flush=True)

    def run_travel_matrix():
        """ADREP-TASK-002: on a free panel the wheel moves the entries along
        the panel's own outline while the drawn panel stays still.

        With ARCHDOCK_TRAVEL_PHASE=before the same steps only record what
        the scene does, to show the problem; by default every step is
        checked. Frames, timings, a capture of every resting state and a
        report are kept under ARCHDOCK_SCENE_EVIDENCE_DIR/travel.
        """
        import math
        import shutil
        phase = os.environ.get("ARCHDOCK_TRAVEL_PHASE", "after")
        checking = phase == "after"
        evidence = pathlib.Path(os.environ.get("ARCHDOCK_SCENE_EVIDENCE_DIR") or str(root / "logs")) / "travel"
        evidence.mkdir(parents=True, exist_ok=True)
        report = {"phase": phase, "layouts": {}, "input": {}, "modes": {}, "continuous": {},
                  "directions": {}, "hits": {}}
        wait_for(lambda: 2 in devices and 16 in devices, "native pointer and scroll devices ready")
        icons = ("applications-system", "utilities-terminal", "system-file-manager",
                 "preferences-system", "help-browser", "accessories-text-editor")
        uris = []
        for index, icon in enumerate(icons):
            desktop = root / "data/applications" / ("org.archdock.travel" + str(index) + ".desktop")
            desktop.parent.mkdir(exist_ok=True)
            desktop.write_text("[Desktop Entry]\nType=Application\nName=Travel " + str(index)
                               + "\nExec=/usr/bin/true\nIcon=" + icon + "\n")
            uris.append(desktop.as_uri())
        # A radius at which the shortest open path, the fan, has room for
        # all six icons: a panel holds only as many as its size has room for.
        base = {"type": "launcher", "rendererTier": "procedural2d", "panelThemeId": "",
                "completeThemeId": "", "panelRotationMode": "none", "layout": "circular",
                "layoutRadius": 180, "layoutAngle": 0}
        if checking:
            base.update(panelMotionTarget="items", scrollSensitivity=1)
        configure(free_panel, base)
        assert panel_call("pinPanelUrls", "(sas)", (free_panel, uris))
        def rows(): return panel_call("dockEntriesForPanel", "(ss)", (free_panel, "launcher"))
        wait_for(lambda: len(rows()) == len(uris), "six travel launchers pinned")
        apps = [row["appId"] for row in rows()]
        count = len(apps)

        def state(): return observations.get(("travelState", free_panel, ""), {})
        def frame_key(value):
            return json.dumps([value.get("angle"), value.get("travel"),
                               [[item["s"], item["v"], item["o"]] for item in value.get("entries", [])]])
        def rest(description, minimum=0.5):
            stable = {"key": None, "since": 0.0}
            def settled():
                current = state()
                if len(current.get("entries", [])) != count:
                    return None
                now = time.monotonic()
                if frame_key(current) != stable["key"]:
                    stable.update(key=frame_key(current), since=now)
                    return None
                return current if now - stable["since"] >= minimum else None
            return wait_for(settled, description)
        captured = {"key": None, "name": None}
        def capture(name, rested):
            if frame_key(rested) == captured["key"]:
                return captured["name"]
            shot = wait_for(lambda: (shot := observations.get(("travelCapture", free_panel, ""), {}))
                and shot.get("saved") and shot.get("at", 0) >= rested["at"] - 800
                and shot.get("angle") == rested["angle"] and shot.get("travel") == rested["travel"]
                and shot, "capture of " + name)
            target = evidence / (phase + "-" + name + ".png")
            shutil.copyfile(shot["path"], target)
            captured.update(key=frame_key(rested), name=target.name)
            return target.name
        def shown(item): return item["v"] and item["o"] > 0.99
        def aim(rested):
            for item in rested["entries"]:
                if shown(item) and item["e"]:
                    return native_point(rested["hostSize"], item["c"])
            raise AssertionError("no visible entry to aim the wheel at: " + json.dumps(rested))
        # ei: a negative vertical value scrolls up, which Qt reports as a
        # positive angle delta - forward, clockwise.
        def notches(point, number, value=-120):
            motion(point)
            sent = time.time() * 1000
            for _ in range(number):
                lib.ei_device_scroll_discrete(devices[16], 0, value)
                lib.ei_device_frame(devices[16], lib.ei_now(context))
            sync_input()
            return sent
        def smooth(point, steps, delta):
            motion(point)
            sent = time.time() * 1000
            for _ in range(steps):
                lib.ei_device_scroll_delta(devices[16], 0, delta)
                lib.ei_device_frame(devices[16], lib.ei_now(context))
                sync_input()
            return sent
        def timing(sent, before, after):
            mine = [m for m in motion_trace if m.get("panel") == free_panel and m["at"] >= sent - 20]
            used = [m["at"] for m in mine if m["kind"] == "wheelUsed"]
            moved = [m for m in mine if m["kind"] == "motionFrame" and frame_key(m) != frame_key(before)]
            arrived = [m["at"] for m in moved if frame_key(m) == frame_key(after)]
            painted = [m["at"] for m in mine if m["kind"] == "surfacePainted" and m["at"] <= after["at"]]
            receipt = used[0] if used else None
            first = moved[0]["at"] if moved else None
            used_frames = [m.get("frame") for m in mine if m["kind"] == "wheelUsed"]
            first_frame = moved[0].get("frame") if moved else None
            return {"wheelEventsTaken": len(used),
                    "framesFromWheelToFirstMove": first_frame - used_frames[0]
                        if first_frame is not None and used_frames and used_frames[0] is not None else None,
                    "sentToSceneMs": round(receipt - sent, 1) if receipt else None,
                    "sceneToFirstMovedFrameMs": first - receipt if receipt and first else None,
                    "firstMovedFrameToRestMs": arrived[0] - first if arrived and first else None,
                    "lastWheelToRestMs": arrived[0] - used[-1] if arrived and used else None,
                    "movedFrames": len(moved), "surfaceRepaints": len(painted),
                    "sceneToSurfaceRepaintMs": painted[0] - receipt if painted and receipt else None}
        def frames_between(sent, after):
            return [m for m in motion_trace if m.get("panel") == free_panel and m["kind"] == "motionFrame"
                    and sent - 20 <= m["at"] <= after["at"]]
        def positions(rested): return [item["s"] if shown(item) else None for item in rested["entries"]]
        # The scene keeps travel within one loop at rest, so travel is
        # compared modulo the loop.
        def moved_by(after, before, slots, loop):
            difference = (after - before - slots) % loop
            return min(difference, loop - difference) < 1e-6
        def distance(a, b): return math.hypot(a[0] - b[0], a[1] - b[1])
        def expected_slots(slots, loop, travel):
            # Entry i stands in slot (i + travel) mod loop; slots past the
            # visible ones are off the path.
            return [slots[(i + travel) % loop] if (i + travel) % loop < len(slots) else None
                    for i in range(count)]
        def check_slots(rested, slots, loop, travel, what):
            expected = expected_slots(slots, loop, travel)
            for index, item in enumerate(rested["entries"]):
                if expected[index] is None:
                    assert not item["e"] and (not item["v"] or item["o"] < 0.01), (
                        what + ": entry " + str(index) + " should be off the path", item)
                    assert rested["rects"][index][2] == 0, (what + ": hidden entry has a hit rectangle",
                                                            rested["rects"][index])
                else:
                    assert shown(item) and item["e"], (what + ": entry " + str(index) + " should be shown", item)
                    assert distance(item["s"], expected[index]) < 1.5, (
                        what + ": entry " + str(index) + " is not in slot " + str((index + travel) % loop),
                        item["s"], expected[index])
                    rect = rested["rects"][index]
                    assert rect[0] - 1 <= item["s"][0] <= rect[0] + rect[2] + 1 and \
                        rect[1] - 1 <= item["s"][1] <= rect[1] + rect[3] + 1, (
                        what + ": hit rectangle does not follow entry " + str(index), rect, item["s"])

        def outline(layout, rested, slots):
            # The real outline in window coordinates: polygon vertices from
            # the first slot (a vertex at the top), the star's inner corners
            # at 1 / sqrt(3) of its radius (LayoutEngine.starNotchRadius).
            centre = rested["centre"]
            offset = [rested["entries"][0]["c"][axis] - rested["entries"][0]["s"][axis] for axis in (0, 1)]
            top = [slots[0][0] + offset[0], slots[0][1] + offset[1]]
            radius = distance(top, centre)
            sides = {"triangle": 3, "square": 4, "hexagon": 6, "star": 6}[layout]
            corners = []
            for corner in range(sides * (2 if layout == "star" else 1)):
                step = 360 / (sides * (2 if layout == "star" else 1))
                reach = radius * (1 / math.sqrt(3) if layout == "star" and corner % 2 else 1)
                angle = math.radians(-90 + corner * step)
                corners.append([centre[0] + reach * math.cos(angle), centre[1] + reach * math.sin(angle)])
            return corners
        def outline_distance(point, corners):
            best = float("inf")
            for index, start in enumerate(corners):
                end = corners[(index + 1) % len(corners)]
                dx, dy = end[0] - start[0], end[1] - start[1]
                share = max(0, min(1, ((point[0] - start[0]) * dx + (point[1] - start[1]) * dy)
                                   / max(1e-9, dx * dx + dy * dy)))
                best = min(best, distance(point, [start[0] + share * dx, start[1] + share * dy]))
            return best

        closed = ("circular", "ellipse", "ring", "triangle", "square", "hexagon", "star")
        layouts = (("circular", "hexagon", "star", "fan", "arc") if not checking else
                   closed + ("spiral", "fan", "arc", "semicircle", "radial"))
        for layout in layouts:
            configure(free_panel, {"layout": layout})
            start = rest(layout + " at rest")
            # Triangle to hexagon are read as the polygon with that many corners.
            assert start["layout"] == ("polygon" if layout in ("triangle", "square", "hexagon") else layout), start
            row = {"capturedAtRest": capture(layout + "-0-rest", start), "steps": []}
            slots = [item["s"] for item in start["entries"] if shown(item)]
            capacity = len(slots)
            loop = count if layout in closed else max(count, capacity + 1)
            row.update(visibleAtRest=capacity, loopSlots=loop)
            assert capacity >= 3, (layout, start)
            # One notch forward.
            sent = notches(aim(start), 1)
            moved = rest(layout + " after one notch")
            step = {"wheel": "one notch forward", "angleBefore": start["angle"], "angleAfter": moved["angle"],
                    "travelBefore": start["travel"], "travelAfter": moved["travel"],
                    "timing": timing(sent, start, moved), "capture": capture(layout + "-1-notch", moved)}
            row["steps"].append(step)
            if checking:
                assert moved["angle"] == start["angle"], (layout + ": the panel surface turned", step)
                assert step["timing"]["surfaceRepaints"] == 0, (layout + ": the surface was repainted", step)
                assert moved_by(moved["travel"], start["travel"], 1, loop), (layout + ": one notch is one slot", step)
                check_slots(moved, slots, loop, 1, layout + " one notch")
                assert step["timing"]["framesFromWheelToFirstMove"] == 1, (
                    layout + ": the first frame after the wheel did not move", step)
                assert step["timing"]["lastWheelToRestMs"] <= 120, (layout + ": the step took too long", step)
                if layout in ("triangle", "square", "hexagon", "star"):
                    corners = outline(layout, start, slots)
                    worst = max(outline_distance(item["c"], corners)
                                for frame in frames_between(sent, moved) for item in frame["entries"]
                                if shown(item))
                    step["worstDistanceFromOutlinePx"] = round(worst, 2)
                    assert worst < 2.5, (layout + ": an entry left the outline between slots", worst)
            # Open paths: go round the whole loop backwards, one notch at a
            # time; every entry leaves one end and comes back at the other.
            if layout not in closed:
                seen = {index: set() for index in range(count)}
                travel = 1
                current = moved
                for number in range(loop + 1):
                    sent = notches(aim(current), 1, 120)
                    after = rest(layout + " after backward notch " + str(number + 1))
                    travel -= 1
                    record = {"wheel": "one notch back", "angleAfter": after["angle"],
                              "travelAfter": after["travel"], "timing": timing(sent, current, after),
                              "visible": [shown(item) for item in after["entries"]],
                              "capture": capture(layout + "-back-" + str(number + 1), after)}
                    row["steps"].append(record)
                    for index, item in enumerate(after["entries"]):
                        seen[index].add(shown(item))
                    if checking:
                        assert after["angle"] == start["angle"], (layout + ": the panel turned", record)
                        assert moved_by(after["travel"], 0, travel, loop), (layout + ": travel", record)
                        check_slots(after, slots, loop, travel % loop, layout + " back " + str(number + 1))
                    current = after
                row["everyEntryLeftAndReturned"] = all(len(values) == 2 for values in seen.values())
                if checking:
                    assert row["everyEntryLeftAndReturned"], (layout + ": wrap-around", seen)
            report["layouts"][layout] = row
            print(("PASS: " if checking else "RECORDED: ") + layout + ": " + json.dumps(row["steps"][0]["timing"]),
                  flush=True)

        # Input devices, on the circle: a fast spin, a high-resolution wheel
        # and touchpad-like smooth deltas.
        configure(free_panel, {"layout": "circular"})
        start = rest("circle at rest for input checks")
        sent = notches(aim(start), 10)
        spun = rest("circle after a fast spin")
        report["input"]["spin10"] = {"angleBefore": start["angle"], "angleAfter": spun["angle"],
                                     "travelBefore": start["travel"], "travelAfter": spun["travel"],
                                     "timing": timing(sent, start, spun), "capture": capture("circle-spin", spun)}
        if checking:
            assert moved_by(spun["travel"], start["travel"], 10, count), report["input"]["spin10"]
            assert report["input"]["spin10"]["timing"]["lastWheelToRestMs"] <= 120, report["input"]["spin10"]
        start = spun
        sent = time.time() * 1000
        for _ in range(8):
            notches(aim(start), 1, -15)
        fine = rest("circle after eight high-resolution steps")
        report["input"]["highResolution8x15"] = {"angleBefore": start["angle"], "angleAfter": fine["angle"],
                                                 "travelBefore": start["travel"], "travelAfter": fine["travel"],
                                                 "timing": timing(sent, start, fine)}
        if checking:
            assert moved_by(fine["travel"], start["travel"], 1, count), report["input"]["highResolution8x15"]
        start = fine
        pitch = 2 * math.pi * distance(start["entries"][0]["c"], start["centre"]) / count
        sent = smooth(aim(start), 12, -pitch / 10)
        touch = rest("circle after touchpad-like deltas")
        # What Qt delivered for these smooth deltas decides what they are
        # worth: pixels count by a slot's distance, angle units by 120.
        delivered = [m.get("input") or {} for m in motion_trace
                     if m["kind"] == "wheelUsed" and m.get("panel") == free_panel and m["at"] >= sent - 20]
        equivalents = sum((item.get("pixelDelta") or 0) / ((start.get("pitch") or {}).get("pixels") or 1)
                          if item.get("pixelDelta") else (item.get("angleDelta") or 0) / 120
                          for item in delivered)
        report["input"]["touchpadLike"] = {"pitchPx": round(pitch, 1), "sentPx": round(pitch * 1.2, 1),
                                           "delivered": delivered, "notchEquivalents": round(equivalents, 3),
                                           "angleBefore": start["angle"], "angleAfter": touch["angle"],
                                           "travelBefore": start["travel"], "travelAfter": touch["travel"],
                                           "timing": timing(sent, start, touch)}
        if checking:
            expected = math.floor(equivalents + 1e-6)
            assert moved_by(touch["travel"], start["travel"], expected, count), report["input"]["touchpadLike"]
        print(("PASS" if checking else "RECORDED") + ": input " + json.dumps(report["input"]), flush=True)

        if checking:
            # The hit-test matrix: the pointer over each travelled entry
            # hovers that entry and no other.
            for layout in ("circular", "hexagon", "star", "fan"):
                configure(free_panel, {"layout": layout})
                start = rest(layout + " at rest for hit tests")
                notches(aim(start), 1)
                moved = rest(layout + " moved for hit tests")
                rows_seen = []
                for index, item in enumerate(moved["entries"]):
                    if not shown(item):
                        continue
                    point = native_point(moved["hostSize"], item["c"])
                    motion(point)
                    moved_at = time.time() * 1000
                    shown_apps = [apps[k] for k, other in enumerate(moved["entries"]) if shown(other)]
                    # Every shown entry has reported since the pointer moved:
                    # this one is under it, and no other.
                    wait_for(lambda: (values := {app: observations.get(("entry", free_panel, app), {})
                                                 for app in shown_apps})
                        and all(value.get("sample", 0) > moved_at + 50 for value in values.values())
                        and values[apps[index]].get("hovered")
                        and not any(value.get("hovered") for app, value in values.items() if app != apps[index]),
                        layout + ": travelled entry " + str(index) + " takes the pointer, alone")
                    rows_seen.append({"entry": index, "at": item["c"], "hovered": apps[index]})
                report["hits"][layout] = rows_seen
                motion([1200, 500])
            print("PASS: hit tests follow the travelled entries " + json.dumps(
                {layout: len(value) for layout, value in report["hits"].items()}), flush=True)

            # What the wheel and continuous motion move.
            configure(free_panel, {"layout": "circular"})
            for target, turns, travels in (("panel", True, False), ("both", True, True), ("items", False, True)):
                configure(free_panel, {"panelMotionTarget": target})
                start = rest("circle at rest, motion moves " + target)
                sent = notches(aim(start), 1)
                moved = rest("circle after a notch, motion moves " + target)
                result = {"angleBefore": start["angle"], "angleAfter": moved["angle"],
                          "travelBefore": start["travel"], "travelAfter": moved["travel"],
                          "timing": timing(sent, start, moved), "capture": capture("circle-" + target, moved)}
                report["modes"][target] = result
                assert (abs((moved["angle"] - start["angle"]) % 360 - 15) < 0.01) == turns, (target, result)
                assert moved_by(moved["travel"], start["travel"], 1, count) == travels, (target, result)
            for target in ("items", "panel", "both"):
                configure(free_panel, {"panelMotionTarget": target, "panelRotationMode": "clockwise",
                                       "panelTravelSpeed": 2, "panelRotationSpeed": 90,
                                       "panelRotationTrigger": "idle"})
                wait_for(lambda: state().get("motionTarget") == target, "continuous " + target)
                # Entries that stop travelling first ease into their slots.
                time.sleep(0.3)
                pump()
                first = state()
                time.sleep(1.0)
                pump()
                second = state()
                change = (second["travel"] - first["travel"] + count / 2) % count - count / 2
                result = {"angleChange": round((second["angle"] - first["angle"]) % 360, 2),
                          "travelChange": round(change, 3),
                          "seconds": round((second["at"] - first["at"]) / 1000, 2)}
                report["continuous"][target] = result
                assert (result["angleChange"] > 5) == (target != "items"), (target, result)
                if target == "panel":
                    assert abs(result["travelChange"]) < 0.01, (target, result)
                else:
                    assert result["travelChange"] > 0.5, (target, result)
            # The shell's processor time with continuous travel running, then
            # off: off, nothing in the scene advances (the probes of this test
            # still poll ten times a second).
            shell = int(call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
                             "GetConnectionUnixProcessID", "(s)", ("org.kde.plasmashell",)))
            def processor(seconds):
                def ticks():
                    fields = (pathlib.Path("/proc") / str(shell) / "stat").read_text().rsplit(")", 1)[1].split()
                    return int(fields[11]) + int(fields[12])
                first, started = ticks(), time.monotonic()
                while time.monotonic() - started < seconds:
                    pump()
                    time.sleep(0.05)
                return round(100 * (ticks() - first) / os.sysconf("SC_CLK_TCK") / (time.monotonic() - started), 1)
            configure(free_panel, {"panelMotionTarget": "items"})
            wait_for(lambda: state().get("travelActive"), "continuous travel running")
            report["continuous"]["shellCpuPercentRunning"] = processor(3)
            configure(free_panel, {"panelRotationMode": "none", "panelMotionTarget": "items"})
            stopped = rest("continuous motion off")
            report["continuous"]["off"] = {"angle": stopped["angle"], "travel": stopped["travel"]}
            assert stopped["travel"] == round(stopped["travel"]), ("motion off rests in a slot", stopped)
            assert stopped["travelActive"] is False and stopped["rotationActive"] is False, stopped
            report["continuous"]["shellCpuPercentOff"] = processor(3)
            assert report["continuous"]["shellCpuPercentOff"] < report["continuous"]["shellCpuPercentRunning"], \
                report["continuous"]
            print("PASS: motion moves items, the whole panel or both " + json.dumps(
                {"wheel": report["modes"], "continuous": report["continuous"]}), flush=True)

            # Direction: the open shapes turn to the chosen side.
            configure(free_panel, {"layout": "fan"})
            for name, degrees, axis, sign in (("up", 0, 1, -1), ("down", 180, 1, 1),
                                              ("left", -90, 0, -1), ("right", 90, 0, 1)):
                configure(free_panel, {"layoutAngle": degrees})
                faced = rest("fan facing " + name)
                points = [item["c"] for item in faced["entries"] if shown(item)]
                rects = [rect for rect in faced["rects"] if rect[2] > 0]
                mean = [sum(p[k] for p in points) / len(points) - faced["centre"][k] for k in (0, 1)]
                offset = [faced["entries"][0]["c"][k] - faced["entries"][0]["s"][k] for k in (0, 1)]
                hit = [sum(r[k] + r[k + 2] / 2 for r in rects) / len(rects) + offset[k] - faced["centre"][k]
                       for k in (0, 1)]
                report["directions"][name] = {"meanEntryOffset": [round(v, 1) for v in mean],
                                              "meanHitOffset": [round(v, 1) for v in hit],
                                              "capture": capture("fan-" + name, faced)}
                assert sign * mean[axis] > 20 and abs(mean[1 - axis]) < abs(mean[axis]), (name, mean)
                assert sign * hit[axis] > 20 and abs(hit[1 - axis]) < abs(hit[axis]), (name, hit)
            configure(free_panel, {"layoutAngle": 0})
            print("PASS: the fan and its hit regions face up, down, left and right " + json.dumps(
                report["directions"]), flush=True)

        (evidence / (phase + "-report.json")).write_text(json.dumps(report, indent=1))
        (evidence / (phase + "-frames.json")).write_text(json.dumps(motion_trace))
        configure(free_panel, {"layout": "circular", "panelRotationMode": "none"})

    first = Gtk.ApplicationWindow(application=app)
    second = Gtk.ApplicationWindow(application=app)
    try:
        wait_for(lambda: 2 in devices and 4 in devices, "native EIS devices ready")
        studio = wait_for(lambda: next((window for window in kwin_geometry()["windows"]
            if window["app"] == "arch-dock" and window["caption"] == "Arch Dock Panel Studio"), None),
            "free dock setup opened private Studio")
        kwin_geometry(studio["id"])
        wait_for(lambda: not any(window["id"] == studio["id"] for window in kwin_geometry()["windows"]),
                 "private Studio closed before desktop input")
        no_panel_on_the_edge_of_plasmas_own()
        if os.environ.get("ARCHDOCK_RUNTIME_UI") == "1":
            run_runtime_ui_matrix()
            return
        if os.environ.get("ARCHDOCK_RENDERING_TRAVEL") == "1":
            run_travel_matrix()
            return
        if os.environ.get("ARCHDOCK_VISIBILITY_DISCRIMINATOR") == "1":
            configure("bottom", {"rendererTier": "procedural2d",
                                 "panelThemeId": "", "completeThemeId": ""})
            click([1200, 500])
            wait_for(lambda: opened("bottom") and observations.get(("host", "bottom", "")), "native host ready")
            bottom_shown_again(visibility_discriminator())
            print("PASS: native reveal restores the same compositor window and lifecycle", flush=True)
            return
        if os.environ.get("ARCHDOCK_RENDERING_MECHANISMS") == "1":
            run_mechanism_matrix()
            return
        if os.environ.get("ARCHDOCK_RENDERING_FOLDERS") == "1":
            run_folder_matrix()
            if (os.environ.get("ARCHDOCK_RENDERING_FOLDER_ANCHORS") != "1"
                    and os.environ.get("ARCHDOCK_RENDERING_FOLDER_LAYOUTS") != "1"):
                run_content_matrix()
            return
        marker = root / "logs/unexpected-icon-launch"
        desktop = root / "data/applications" / (app_id + ".desktop")
        desktop.parent.mkdir(exist_ok=True)
        desktop.write_text("[Desktop Entry]\nType=Application\nName=Interaction fixture\n"
                           f"Exec=/usr/bin/touch {marker}\nIcon=applications-system\n")
        assert panel_call("pinDockUrls", "(as)", ([desktop.as_uri()],))
        assert panel_call("pinPanelUrls", "(sas)", (free_panel, [desktop.as_uri()]))
        for index, window in enumerate((first, second)):
            window.set_title("Interaction " + str(index + 1))
            window.set_default_size(250, 180)
            window.present()
        second.minimize()
        wait_for(lambda: first.get_mapped() and second.get_mapped(), "fixture windows mapped")
        assert call("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting",
                    "isScriptLoaded", "(s)", ("org.archdock.windowwatcher.runtime",))
        call("org.kde.KWin", "/KWin", "org.kde.KWin", "reconfigure")
        first.set_title("Interaction reload observed")
        wait_for(lambda: any(row["title"] == "Interaction reload observed"
                            for item in panel_call("dockEntries", "(s)", ("tasks",))
                            for row in item["windowPreviews"]), "watcher survives KWin reconfiguration")
        first.set_title("Interaction 1")

        # Right after the bottom panel grows as icons arrive, with no size
        # change in between, its newest icon takes the pointer. Plasma reads
        # a panel window's pointer area when it asks for a new size, before
        # the window has that size; with the panel's background turned off
        # nothing read it again, so only the panel's old length reacted.
        # The dock is drawn in its Plasma panel for this: nothing grows or
        # moves past the panel, so no window past it is used.
        growth_before = panel_call("dockConfiguration", "(s)", ("bottom",))
        configure_global({"magnificationEnabled": False})
        configure("bottom", {"iconAnimation": "none"})
        placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})",
                            ("bottom", values({"edge": "bottom", "dynamic": True})))
        assert placed["success"], placed
        assert panel_call("requestPanelPresentation", "(ss)", ("bottom", "open"))
        wait_for(lambda: opened("bottom") and entry("bottom").get("hostSize")
                 and observations.get(("host", "bottom", ""), {}).get("overflowHosting") is False,
                 "bottom panel's icons shown in the panel")

        # The width of the panel window, as the fixture's icon in it reports it.
        def bottom_width():
            return entry("bottom").get("hostSize", [0, 0])[0]

        def settled_width():
            widths = []
            for _ in range(6):
                pump()
                time.sleep(0.12)
                widths.append(bottom_width())
            return widths[-1] if widths[-1] and len(set(widths)) == 1 else None

        width_before = wait_for(settled_width, "bottom panel window settled")
        growth_names = ["Growth fixture " + str(number) for number in (1, 2, 3)]
        growth_urls = []
        for number, name in enumerate(growth_names, 1):
            path = root / "data/applications" / f"org.archdock.growthfixture{number}.desktop"
            path.write_text("[Desktop Entry]\nType=Application\nName=" + name
                            + "\nExec=/usr/bin/true\nIcon=applications-system\n")
            growth_urls.append(path.as_uri())
        assert panel_call("pinDockUrls", "(as)", (growth_urls,))
        wait_for(lambda: bottom_width() > width_before + 40, "bottom panel grew with its new icons")
        growth_apps = {row["displayName"]: row["appId"]
                       for row in panel_call("dockEntriesForPanel", "(ss)", ("bottom", "hybrid"))
                       if row["displayName"] in growth_names}
        newest = growth_apps[growth_names[-1]]

        def newest_observed():
            return observations.get(("entry", "bottom", newest), {})

        def newest_hovered():
            current = newest_observed()
            if not current.get("inputPoint"):
                return None

            def latest():
                data = newest_observed() or current
                return data["hostSize"], data["inputPoint"]

            motion(native_point(current["hostSize"], current["inputPoint"], edge="bottom",
                                current_target=latest))
            sample = newest_observed().get("sample", 0)
            observed = wait_for(lambda: newest_observed() if newest_observed().get("sample", 0) > sample
                                else None, "fresh observation of the newest icon")
            return observed if observed.get("hovered") and observed.get("pointerAccepted") else None

        wait_for(newest_hovered, "newest icon took the pointer right after the panel grew")
        print("PASS: the bottom panel's newest icon takes the pointer right after the panel grew "
              f"from {width_before} px", flush=True)
        motion([320, 100])
        # The launchers of an edge panel that does not hold its own items
        # are the shared pinned list. The rest of the matrix starts once the
        # panel is back to its old length.
        for app in growth_apps.values():
            assert panel_call("togglePinnedDockEntry", "(s)", (app,))
        wait_for(lambda: not any(row["displayName"] in growth_names for row in
                                 panel_call("dockEntriesForPanel", "(ss)", ("bottom", "hybrid")))
                 and abs(bottom_width() - width_before) <= 2 and settled_width(),
                 "bottom panel back to its old length")
        configure("bottom", {"iconAnimation": growth_before.get("iconAnimation", "scale")})
        configure_global({"magnificationEnabled": bool(growth_before.get("magnificationEnabled", True))})

        # On an edge panel an icon's window list opens on its icon even when
        # the icon stands near the screen's middle: Plasma moved such a list
        # to the middle of the screen when it was attached to a narrow point.
        def window_lists_stay_on_their_icons():
            current = panel_call("dockConfiguration", "(s)", ("bottom",))
            kept = {key: current[key] for key in ("visibilityMode", "iconAnimation", "type", "rendererTier",
                                                   "panelThemeId", "completeThemeId", "presentationMode")
                    if key in current}
            shared = {key: current[key] for key in ("magnification", "magnificationEnabled") if key in current}
            fixtures = {}
            records = []

            def along(edge):
                return 0 if edge in ("top", "bottom") else 1

            def icon_centre(edge, after):
                # The icon's centre on the screen, from an observation made
                # after `after`, once two of them agree.
                def settled():
                    samples = []
                    for _ in range(2):
                        current = entry("bottom")
                        if not current.get("hostSize") or current.get("sample", 0) <= after \
                                or len(current.get("windows", [])) != 2:
                            return None
                        samples.append(native_point(current["hostSize"], current["center"], edge=edge,
                            current_target=lambda: (entry("bottom")["hostSize"], entry("bottom")["center"])))
                        time.sleep(0.15)
                        pump()
                    return samples[-1] if all(abs(a - b) <= 1 for a, b in zip(*samples)) else None
                return wait_for(settled, f"the window icon on the {edge} edge settled")

            # Opened by the pointer the list is a tooltip to the compositor, a
            # popup as a menu is one; opened from the menu it is a window
            # that takes the keyboard.
            def measure_list(edge, centre, label, hovered=False):
                def placed():
                    state = popup("bottom")
                    if not state.get("visible") or len(state.get("windows", [])) != 2:
                        return None
                    first = native_point(state["rect"][2:], [0, 0], hovered,
                                         current_target=lambda: (popup("bottom")["rect"][2:], [0, 0]))
                    time.sleep(0.15)
                    pump()
                    second = native_point(popup("bottom")["rect"][2:], [0, 0], hovered,
                                          current_target=lambda: (popup("bottom")["rect"][2:], [0, 0]))
                    if any(abs(a - b) > 1 for a, b in zip(first, second)):
                        return None
                    return second, popup("bottom")["rect"][2:]
                (left, top), (width, height) = wait_for(placed, f"{label}: the window list shown and still")
                axis = along(edge)
                size = (width, height)[axis]
                middle = (left + width / 2, top + height / 2)[axis]
                offset = centre[axis] - (screen_width, screen_height)[axis] / 2
                outward = {"bottom": top + height <= centre[1], "top": top >= centre[1],
                           "left": left >= centre[0], "right": left + width <= centre[0]}[edge]
                state = popup("bottom")
                # The screen as shown, for the evidence when it is asked for.
                evidence = os.environ.get("ARCHDOCK_SCENE_EVIDENCE_DIR")
                if evidence:
                    import subprocess
                    pathlib.Path(evidence).mkdir(parents=True, exist_ok=True)
                    picture = pathlib.Path(evidence) / ("window-list-" + label.replace(", ", "-").replace(" ", "-") + ".png")
                    subprocess.run(["spectacle", "-b", "-n", "-o", str(picture)], timeout=20,
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                records.append({"case": label, "offset": round(offset, 1), "listSize": size,
                                "oldRuleApplies": abs(offset) <= size / 2 - 12,
                                "onIcon": abs(middle - centre[axis]) <= 3, "outward": outward,
                                "leavesKeyboard": not hovered or any(
                                    window["active"] and window["app"] == "org.archdock.visibilityfixture"
                                    for window in kwin_geometry()["windows"]),
                                "list": [left, top, width, height], "icon": centre,
                                "location": state.get("location"), "edge": state.get("edge"),
                                "normal": state.get("normal")})

            configure("bottom", {"type": "hybrid", "rendererTier": "procedural2d", "panelThemeId": "",
                                 "completeThemeId": "", "presentationMode": "open", "iconAnimation": "none",
                                 "visibilityMode": "always"})
            for magnified in (False, True):
                configure_global({"magnificationEnabled": magnified, **({"magnification": 2.4} if magnified else {})})
                for edge in ("bottom", "top", "left", "right"):
                    label = f"{edge}, {'in the see-through window' if magnified else 'in its panel'}"
                    after = entry("bottom").get("sample", 0)
                    host_before = observations.get(("host", "bottom", ""), {}).get("at", 0)
                    placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})",
                                        ("bottom", values({"edge": edge, "dynamic": True})))
                    assert placed["success"], placed
                    assert panel_call("requestPanelPresentation", "(ss)", ("bottom", "open"))

                    # A sample taken after the move, from a window on this edge,
                    # with the dock in the window asked for.
                    def placed_here(edge=edge, magnified=magnified, host_before=host_before):
                        host = observations.get(("host", "bottom", ""), {})
                        x, y, width, height = host.get("rect") or [0, 0, 0, 0]
                        on_edge = {"bottom": abs(y + height - screen_height) <= 1 and width > height,
                                   "top": abs(y) <= 1 and width > height,
                                   "left": abs(x) <= 1 and height > width,
                                   "right": abs(x + width - screen_width) <= 1 and height > width}[edge]
                        return opened("bottom") and host.get("at", 0) > host_before and on_edge \
                            and host.get("mode") == "always" and host.get("magnifying") is magnified \
                            and host.get("overflowHosting") is magnified
                    wait_for(placed_here, f"{label}: the dock where it is asked for")
                    centre = icon_centre(edge, after)
                    offset = centre[along(edge)] - (screen_width, screen_height)[along(edge)] / 2
                    # Launchers pinned before the window's icon move it along
                    # the panel half a cell at a time, until it stands just
                    # beside the screen's middle.
                    if edge == "bottom" and not magnified:
                        while not 12 <= abs(offset) <= 45:
                            assert len(fixtures) < 8, ("the icon never came beside the middle", offset, centre)
                            number = len(fixtures) + 1
                            name = "List fixture " + str(number)
                            path = root / "data/applications" / f"org.archdock.listfixture{number}.desktop"
                            path.write_text("[Desktop Entry]\nType=Application\nName=" + name
                                            + "\nExec=/usr/bin/true\nIcon=applications-system\n")
                            after = entry("bottom").get("sample", 0)
                            assert panel_call("pinDockUrls", "(as)", ([path.as_uri()],))
                            fixtures[name] = path
                            wait_for(lambda: any(row["displayName"] == name for row in
                                                 panel_call("dockEntriesForPanel", "(ss)", ("bottom", "hybrid"))),
                                     "list fixture pinned")
                            time.sleep(0.5)
                            centre = icon_centre(edge, after)
                            offset = centre[along(edge)] - (screen_width, screen_height)[along(edge)] / 2
                    assert 12 <= abs(offset) <= 45, (label, "the icon beside the screen's middle", offset, centre)
                    # Opened from the icon's menu.
                    click_entry("bottom", edge)
                    wait_for(lambda: entry("bottom").get("menu")
                             and "showWindowPreviewAction" in entry("bottom").get("actions", {}), f"{label}: menu open")
                    click(native_point(entry("bottom")["menuSize"],
                                       entry("bottom")["actions"]["showWindowPreviewAction"], True))
                    measure_list(edge, centre, label + ", from the menu")
                    if edge == "bottom" and not magnified:
                        # The pointer that comes to rest on the icon leaves it
                        # open for the keys.
                        current = entry("bottom")
                        motion(native_point(current["hostSize"], current["inputPoint"], edge="bottom",
                            current_target=lambda: (entry("bottom")["hostSize"], entry("bottom")["inputPoint"])))
                        time.sleep(1.5)
                        assert popup("bottom").get("visible") and popup("bottom")["keyboard"], popup("bottom")
                    escape()
                    wait_for(lambda: not popup("bottom").get("visible"), f"{label}: list closed")
                    if edge == "bottom" and not magnified:
                        # Opened by resting the pointer on the icon, once it
                        # has left it: a list just closed stays closed under a
                        # pointer that rests where it was.
                        motion([320, 100])
                        wait_for(lambda: not entry("bottom").get("hovered"), f"{label}: pointer off the icon")
                        current = entry("bottom")
                        motion(native_point(current["hostSize"], current["inputPoint"], edge="bottom",
                            current_target=lambda: (entry("bottom")["hostSize"], entry("bottom")["inputPoint"])))
                        measure_list(edge, centre, label + ", by hover", True)
                        motion([320, 100])
                        wait_for(lambda: not popup("bottom").get("visible"), f"{label}: hover list closed")
            names = set(fixtures)
            for row in panel_call("dockEntriesForPanel", "(ss)", ("bottom", "hybrid")):
                if row["displayName"] in names:
                    assert panel_call("togglePinnedDockEntry", "(s)", (row["appId"],))
            wait_for(lambda: not any(row["displayName"] in names for row in
                                     panel_call("dockEntriesForPanel", "(ss)", ("bottom", "hybrid"))),
                     "list fixtures unpinned")
            configure_global(shared)
            configure("bottom", kept)
            print("WINDOW LISTS: " + json.dumps(records), flush=True)
            # Along the edge every list is held to its icon, and across it
            # every list opens on the desktop side of its panel, on all four
            # edges (each panel's icons take their outward side from its real
            # screen edge). A list the pointer opened leaves the keyboard with
            # the active window.
            assert len(records) == 9 and all(r["oldRuleApplies"] and r["onIcon"] and r["outward"]
                                             and r["leavesKeyboard"] for r in records), json.dumps(records)
            print("PASS: window lists stay on their icons near the screen's middle on all four edges, in the panel "
                  "and in the see-through window, opened from the menu and by hover", flush=True)

        window_lists_stay_on_their_icons()
        for panel, layout in [("bottom", edge) for edge in ("bottom", "top", "left", "right")] + [
                (free_panel, "ring"), (free_panel, "arc")]:
            if panel == "bottom":
                placed = panel_call("applyNativePanelPlacementDraft", "(sa{sv})",
                                    (panel, values({"edge": layout, "dynamic": False,
                                                    "width": 92 if layout in ("left", "right") else 720,
                                                    "height": 600 if layout in ("left", "right") else 92})))
                assert placed["success"], placed
                shape = "vertical" if layout in ("left", "right") else "horizontal"
                theme = "energy-frame-cyan" if shape == "horizontal" else ""
            else:
                shape = layout
                theme = "ring-platform-blue" if layout == "ring" else "arc-platform-orange"
            # An edge panel's row follows its edge; it offers no Dock layout.
            configure(panel, {"type": "hybrid",
                              **({"layout": shape, "layoutRadius": 120} if panel == free_panel else {}),
                              "panelThemeId": theme, "completeThemeId": theme,
                              "rendererTier": "baked2.5d" if panel == free_panel else "skinned2d" if theme else "procedural2d",
                              "presentationMode": "collapsed" if theme == "energy-frame-cyan" else "open",
                              **({"presentationTrigger": "manual"} if panel == "bottom" else {}),
                              **({"collapseMechanism": "collapse-horizontal"}
                                 if theme == "energy-frame-cyan" else {})})
            assert panel_call("requestPanelPresentation", "(ss)", (panel, "open"))
            wait_for(lambda: len(entry(panel).get("windows", [])) == 2, "two grouped applet windows")
            wait_for(lambda: opened(panel), "actual applet finished opening")
            wait_for(lambda: stays_put(panel), "the changed panel stands still")
            click_entry(panel, layout if panel == "bottom" else None)
            wait_for(lambda: entry(panel).get("menu"), "actual context menu opened")
            assert panel_call("requestPanelPresentation", "(ss)", (panel, "collapse"))
            wait_for(lambda: panel_call("panelInteractionGuards", "(s)", (panel,)).get("popupOpen"), "menu guard")
            assert panel_call("panelPresentationState", "(s)", (panel,))["surfaceState"] == "open"
            click(native_point(entry(panel)["menuSize"], entry(panel)["actions"]["showWindowPreviewAction"], True))
            wait_for(lambda: popup(panel).get("visible") and len(popup(panel)["windows"]) == 2
                     and all("window-state-" + row["windowId"] in popup(panel)["items"]
                             for row in popup(panel)["windows"]), "both native preview rows rendered")
            assert panel_call("panelPresentationState", "(s)", (panel,))["surfaceState"] == "open"
            assert not marker.exists(), "menu click launched underlying icon"
            rows = {row["title"]: row for row in popup(panel)["windows"]}
            first_id, second_id = rows["Interaction 1"]["windowId"], rows["Interaction 2"]["windowId"]
            click(native_point(popup(panel)["rect"][2:], popup(panel)["items"]["window-state-" + first_id]))
            wait_for(lambda: any(row["windowId"] == first_id and row["minimized"]
                                 for row in popup(panel)["windows"]), "selected minimize")
            click(native_point(popup(panel)["rect"][2:], popup(panel)["items"]["window-state-" + first_id]))
            wait_for(lambda: any(row["windowId"] == first_id and not row["minimized"]
                                 for row in popup(panel)["windows"]), "selected restore")
            assert any(row["windowId"] == second_id and row["minimized"]
                       for row in popup(panel)["windows"]), "other window changed"
            escape()
            wait_for(lambda: not popup(panel).get("visible"), "keyboard dismissal")
            assert panel_call("requestPanelPresentation", "(ss)", (panel, "open"))
            wait_for(lambda: opened(panel), "reopen")
            click_entry(panel, layout if panel == "bottom" else None)
            wait_for(lambda: entry(panel).get("menu"), "reopened menu")
            origin = native_point(entry(panel)["menuSize"], [0, 0], True)
            width, height = entry(panel)["menuSize"]
            outside = next(point for point in ([20, 400], [1100, 400], [640, 360])
                           if not (origin[0] <= point[0] < origin[0] + width
                                   and origin[1] <= point[1] < origin[1] + height))
            click(outside)
            wait_for(lambda: not entry(panel).get("menu"), "outside-click dismissal")
            assert not marker.exists(), "popup/menu click launched underlying icon"
            print(f"PASS: real applet {panel}/{layout}: grouped rows, exact actions, guards, dismissal, no launch", flush=True)
            if theme == "energy-frame-cyan":
                configure(panel, {"presentationMode": "open", "collapseMechanism": "open"})
            assert panel_call("requestPanelPresentation", "(ss)", (panel, "collapse"))
        def open_final_preview():
            assert panel_call("requestPanelPresentation", "(ss)", (free_panel, "open"))
            wait_for(lambda: opened(free_panel), "final free applet opened")
            click_entry(free_panel)
            wait_for(lambda: entry(free_panel).get("menu"), "final menu opened")
            current = entry(free_panel)
            click(native_point(current["menuSize"], current["actions"]["showWindowPreviewAction"], True))
            wait_for(lambda: popup(free_panel).get("visible")
                     and "window-close-" + second_id in popup(free_panel)["items"], "final preview rendered")

        def fixture_rows():
            return [row for item in panel_call("dockEntries", "(s)", ("tasks",))
                    for row in item["windowPreviews"] if row["windowId"] in (first_id, second_id)]

        open_final_preview()
        running_app_id = next(item["appId"]
                              for item in panel_call("dockEntries", "(s)", ("tasks",))
                              if any(row["windowId"] == first_id for row in item["windowPreviews"]))
        click(native_point(popup(free_panel)["rect"][2:],
                           popup(free_panel)["items"]["window-preview-" + second_id]))
        wait_for(lambda: any(row["windowId"] == second_id and row["active"] and not row["minimized"]
                             for row in fixture_rows()), "selected row activated and restored")
        wait_for(lambda: not popup(free_panel).get("visible"), "selection dismissed preview")
        open_final_preview()
        click(native_point(popup(free_panel)["rect"][2:],
                           popup(free_panel)["items"]["window-close-" + first_id]))
        wait_for(lambda: len(popup(free_panel)["windows"]) == 1
                 and popup(free_panel)["windows"][0]["windowId"] == second_id,
                 "exact close leaves the other window visible")
        assert not panel_call("requestDockWindowAction", "(sss)", (running_app_id, first_id, "close"))
        click(native_point(popup(free_panel)["rect"][2:],
                           popup(free_panel)["items"]["window-close-" + second_id]))
        wait_for(lambda: not fixture_rows() and not popup(free_panel).get("visible"),
                 "last window closes and dismisses preview")
        wait_for(lambda: not panel_call("panelInteractionGuards", "(s)", (free_panel,)).get("popupOpen"),
                 "last window releases popup guard")
        assert not marker.exists(), "window controls launched underlying icon"
        print("PASS: real applet activation, exact close, one/zero windows, stale-ID rejection and guard release", flush=True)
    finally:
        if geometry["registration"]:
            call("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting", "unloadScript",
                 "(s)", (geometry_plugin,))
            wait_for(lambda: not call("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting",
                                     "isScriptLoaded", "(s)", (geometry_plugin,)), "geometry probe unloaded")
            bus.unregister_object(geometry["registration"])
            geometry_script.unlink()
        first.close()
        second.close()
        for device in devices.values():
            lib.ei_device_unref(device)
        lib.ei_unref(context)
        call("org.kde.KWin", eis_path, eis_interface, "disconnect", "(i)", (cookie,))
        log.close()


if len(sys.argv) == 3 and sys.argv[1] == "--instrument-interaction-stage":
    instrument_interaction_stage(sys.argv[2])
    raise SystemExit(0)
if len(sys.argv) == 3 and sys.argv[1] == "--instrument-preset-stage":
    instrument_preset_stage(sys.argv[2])
    sys.exit(0)

if len(sys.argv) == 3 and sys.argv[1] == "--interaction-matrix":
    run_interaction_matrix(sys.argv[2])
    raise SystemExit(0)


from PySide6.QtCore import QRect, QTimer, Qt
from PySide6.QtGui import (
    QBackingStore,
    QColor,
    QGuiApplication,
    QPainter,
    QRegion,
    QWindow,
)

FIXTURE_TITLE = "Arch Dock Visibility Fixture"


class VisibilityWindow(QWindow):
    def __init__(self):
        QWindow.__init__(self)
        self._backing_store = QBackingStore(self)

    def render(self):
        if not self.isExposed() or self.width() <= 0 or self.height() <= 0:
            return

        rectangle = QRect(0, 0, self.width(), self.height())
        region = QRegion(rectangle)
        self._backing_store.resize(self.size())
        self._backing_store.beginPaint(region)
        painter = QPainter(self._backing_store.paintDevice())
        painter.fillRect(rectangle, QColor("#20242b"))
        painter.end()
        self._backing_store.endPaint()
        self._backing_store.flush(region)

    def exposeEvent(self, event):
        QWindow.exposeEvent(self, event)
        self.render()

    def resizeEvent(self, event):
        QWindow.resizeEvent(self, event)
        self._backing_store.resize(event.size())
        self.render()


if len(sys.argv) != 3:
    raise SystemExit("usage: visibility-window.py COMMAND_FILE SCREEN_INDEX")

command_file = pathlib.Path(sys.argv[1])
screen_index = int(sys.argv[2])

application = QGuiApplication(sys.argv)
application.setApplicationName("Arch Dock Visibility Fixture")
application.setDesktopFileName("org.archdock.visibilityfixture")

screens = application.screens()
if screen_index < 0 or screen_index >= len(screens):
    raise SystemExit(f"screen index {screen_index} is unavailable")

screen = screens[screen_index]
window = VisibilityWindow()
window.setScreen(screen)
window.setTitle(FIXTURE_TITLE)
window.setFlags(Qt.WindowType.Window | Qt.WindowType.FramelessWindowHint)

last_serial = ""


def normal_geometry():
    geometry = screen.geometry()
    width = min(520, max(240, geometry.width() // 2))
    height = min(320, max(180, geometry.height() // 2))
    return geometry.x() + 32, geometry.y() + 32, width, height


def overlap_geometry():
    geometry = screen.geometry()
    width = min(700, max(360, geometry.width() - 160))
    height = min(240, max(160, geometry.height() // 3))
    return (
        geometry.x() + max(40, (geometry.width() - width) // 2),
        geometry.y() + geometry.height() - height,
        width,
        height,
    )


def activate():
    window.raise_()
    window.requestActivate()


def request_geometry(state, geometry):
    x, y, width, height = geometry
    window.setTitle(
        f"{FIXTURE_TITLE} [{state}:{x}:{y}:{width}:{height}]"
    )
    window.setGeometry(x, y, width, height)


def apply_command(serial, command):
    if command == "quit":
        print(f"STATE:{serial}:quit", flush=True)
        application.quit()
        return

    if command == "normal":
        window.showNormal()
        request_geometry(command, normal_geometry())
    elif command == "overlap":
        window.showNormal()
        request_geometry(command, overlap_geometry())
    elif command == "maximized":
        window.setTitle(f"{FIXTURE_TITLE} [{command}]")
        window.showMaximized()
    elif command == "fullscreen":
        window.setTitle(f"{FIXTURE_TITLE} [{command}]")
        window.showFullScreen()
    else:
        raise RuntimeError(f"unknown fixture command: {command}")

    QTimer.singleShot(50, activate)
    print(f"STATE:{serial}:{command}", flush=True)


def poll_command():
    global last_serial

    try:
        contents = command_file.read_text(encoding="utf-8").strip()
    except FileNotFoundError:
        return
    if not contents:
        return

    parts = contents.split(maxsplit=1)
    if len(parts) != 2 or parts[0] == last_serial:
        return

    last_serial = parts[0]
    try:
        apply_command(parts[0], parts[1])
    except Exception as error:  # The harness treats any fixture exit as a failure.
        print(f"ERROR:{parts[0]}:{error}", flush=True)
        application.exit(1)


timer = QTimer()
timer.setInterval(50)
timer.timeout.connect(poll_command)
timer.start()
poll_command()

raise SystemExit(application.exec())
