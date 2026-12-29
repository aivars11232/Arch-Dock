.pragma library

// Panel Studio's editor session as plain data: the snapshot it loaded, the
// user's draft changes to panel and shared settings, the candidates sent to
// the backend for projection and Apply, and the renderer candidates the
// preview, theme cards and preset cards draw. Pure functions, so the session
// can be tested without a window.

function hasOwn(map, key) {
    return map !== null && map !== undefined && Object.prototype.hasOwnProperty.call(map, key);
}

function copyMap(source) {
    const result = {};
    if (source === null || source === undefined)
        return result;

    const keys = Object.keys(source);
    for (let index = 0; index < keys.length; ++index)
        result[keys[index]] = source[keys[index]];
    return result;
}

function copyValue(source) {
    // Qt's sequential containers have length and slice, but Array.isArray()
    // returns false. Preserve nested resource arrays when copying snapshots.
    if (Array.isArray(source) || (source !== null && typeof source === "object"
            && Number.isInteger(source.length) && source.length >= 0
            && typeof source.slice === "function")) {
        const result = [];
        for (let index = 0; index < source.length; ++index)
            result.push(copyValue(source[index]));
        return result;
    }
    if (source !== null && source !== undefined
            && typeof source === "object") {
        const result = {};
        const keys = Object.keys(source);
        for (let index = 0; index < keys.length; ++index)
            result[keys[index]] = copyValue(source[keys[index]]);
        return result;
    }
    return source;
}

function merge(base, changes) {
    const result = copyMap(base);
    const keys = changes === null || changes === undefined ? [] : Object.keys(changes);
    for (let index = 0; index < keys.length; ++index)
        result[keys[index]] = changes[keys[index]];
    return result;
}

function equivalent(left, right) {
    if (left === right)
        return true;
    if (typeof left === "number" && typeof right === "number")
        return Math.abs(left - right) < 0.000001;
    if (left !== null && right !== null && typeof left === "object" && typeof right === "object") {
        const leftKeys = Object.keys(left).sort();
        const rightKeys = Object.keys(right).sort();
        if (leftKeys.length !== rightKeys.length)
            return false;
        for (let index = 0; index < leftKeys.length; ++index) {
            const key = leftKeys[index];
            if (key !== rightKeys[index] || !equivalent(left[key], right[key]))
                return false;
        }
        return true;
    }
    return false;
}

function withoutKey(map, key) {
    const result = {};
    const keys = map === null || map === undefined ? [] : Object.keys(map);
    for (let index = 0; index < keys.length; ++index) {
        if (keys[index] !== key)
            result[keys[index]] = map[keys[index]];
    }
    return result;
}

// Whether a draft changes the panel's size, which its icons may follow.
function resized(changes) {
    return hasOwn(changes, "width") || hasOwn(changes, "height");
}

// Whether it changes the panel's look, whose angles the panel is seen from.
function lookChanged(changes) {
    return ["panelThemeId", "completeThemeId", "rendererTier"].some(function(key) { return hasOwn(changes, key); });
}

// Whether a setting follows something the draft changes (followedKeys).
function follows(changes, key) {
    return key === "iconSize" ? resized(changes) : followedKeys.includes(key) && lookChanged(changes);
}

// A value like the saved one is no change. Only one that follows others can
// be: an edge panel made thicker or thinner takes its icons with it unless the
// icon size is set too, so the saved size chosen beside a new width or height
// is kept until the panel has its saved size again; as is the saved angle
// beside another look, until the panel has its saved look again.
function changedValue(changes, baseline, key, value) {
    let result = copyMap(changes);
    if (equivalent(value, baseline[key]) && !follows(changes, key))
        result = withoutKey(changes, key);
    else
        result[key] = value;
    for (const followed of followedKeys)
        if (hasOwn(result, followed) && !follows(result, followed) && equivalent(result[followed], baseline[followed]))
            result = withoutKey(result, followed);
    return result;
}

function validSnapshot(snapshot) {
    return snapshot !== null && snapshot !== undefined && snapshot.success === true && String(snapshot.status || "") === "loaded" && String(snapshot.panelId || "").length > 0;
}

function fieldKeys(fields) {
    const result = [];
    const source = fields || [];
    for (let index = 0; index < source.length; ++index) {
        const key = String(source[index].key || "");
        if (key.length > 0 && result.indexOf(key) < 0)
            result.push(key);
    }
    return result;
}

function projectedBaseline(baseline, oldPresentedKeys, fields, values) {
    let result = copyMap(baseline);
    const currentKeys = fieldKeys(fields);
    const previousKeys = oldPresentedKeys || [];
    for (let index = 0; index < previousKeys.length; ++index) {
        if (currentKeys.indexOf(previousKeys[index]) < 0)
            result = withoutKey(result, previousKeys[index]);
    }
    for (let index = 0; index < currentKeys.length; ++index) {
        const key = currentKeys[index];
        if (!hasOwn(result, key) && hasOwn(values, key))
            result[key] = values[key];
    }
    return result;
}

function projectedChanges(changes, oldPresentedKeys, fields) {
    const result = {};
    const currentKeys = fieldKeys(fields);
    const previousKeys = oldPresentedKeys || [];
    const keys = changes === null || changes === undefined ? [] : Object.keys(changes);
    for (let index = 0; index < keys.length; ++index) {
        if (previousKeys.indexOf(keys[index]) < 0 || currentKeys.indexOf(keys[index]) >= 0)
            result[keys[index]] = changes[keys[index]];
    }
    return result;
}

function emptySession(errorCode, errorMessage) {
    return {
        loaded: false,
        panelId: "",
        revision: 0,
        consumer: "",
        panelBaseline: {},
        followingValues: {},
        settledValues: {},
        initialPanelKeys: [],
        globalBaseline: {},
        panelChanges: {},
        globalChanges: {},
        panelFields: [],
        globalFields: [],
        panelPresentedKeys: [],
        globalPresentedKeys: [],
        themes: [],
        themesOnRequest: false,
        themeDefinition: {},
        themeProjectionStatus: "unavailable",
        themeProjectionError: "",
        iconStyles: [],
        animationProfiles: [],
        iconStyleDefinition: {},
        iconStyleProjectionStatus: "unavailable",
        iconStyleProjectionError: "",
        capabilityResolution: {},
        status: "load-failed",
        errorCode: String(errorCode || "invalid-editor-snapshot"),
        errorMessage: String(errorMessage || "")
    };
}

function load(snapshot) {
    if (!validSnapshot(snapshot)) {
        return emptySession(snapshot ? snapshot.errorCode : "", snapshot ? snapshot.errorMessage : "");
    }
    return {
        loaded: true,
        panelId: String(snapshot.panelId),
        revision: Number(snapshot.revision),
        consumer: String(snapshot.consumer || ""),
        panelBaseline: copyMap(snapshot.panelValues),
        // Values the backend gives the draft because of the changes made to
        // others: shown until the user sets them, and never sent.
        followingValues: {},
        // Values the backend settles otherwise than the draft has them, as
        // Apply will save them: shown in their place, and never sent, so
        // each goes back to the draft's own once nothing changes it.
        settledValues: {},
        flatLookValues: copyValue(snapshot.flatLookValues || {}),
        initialFlatLookValues: copyValue(snapshot.flatLookValues || {}),
        restoredLookKeys: [],
        initialPanelKeys: Object.keys(snapshot.panelValues),
        globalBaseline: copyMap(snapshot.globalValues),
        panelChanges: {},
        globalChanges: {},
        panelFields: (snapshot.panelFields || []).slice(),
        globalFields: (snapshot.globalFields || []).slice(),
        panelPresentedKeys: fieldKeys(snapshot.panelFields),
        globalPresentedKeys: fieldKeys(snapshot.globalFields),
        // Every theme as this panel would wear it, or, themesOnRequest, the
        // worn one alone where themeDefinition does not describe it.
        themes: (snapshot.themes || []).slice(),
        themesOnRequest: snapshot.themesOnRequest === true,
        themeDefinition: copyValue(snapshot.themeDefinition || {}),
        themeProjectionStatus: String(
            snapshot.themeProjectionStatus || "unavailable"),
        themeProjectionError: String(snapshot.themeProjectionError || ""),
        iconStyles: (snapshot.iconStyles || []).slice(),
        animationProfiles: copyValue(snapshot.animationProfiles || []),
        iconStyleDefinition: copyValue(snapshot.iconStyleDefinition || {}),
        iconStyleProjectionStatus: String(
            snapshot.iconStyleProjectionStatus || "unavailable"),
        iconStyleProjectionError: String(
            snapshot.iconStyleProjectionError || ""),
        capabilityResolution: copyMap(snapshot.capabilityResolution),
        // An Empty edge panel's or bar's own items where Panels > Segments is
        // not offered (3D, a skin), for the preview to draw.
        previewEntries: copyValue(snapshot.previewEntries),
        // The widgets that stand on a bar, for its picture to grow for: no
        // setting, and never sent.
        barWidgets: copyValue(snapshot.barWidgets || []),
        status: "loaded",
        errorCode: "",
        errorMessage: ""
    };
}

function copySession(session) {
    const result = {};
    const keys = session === null || session === undefined ? [] : Object.keys(session);
    for (let index = 0; index < keys.length; ++index)
        result[keys[index]] = session[keys[index]];
    return result;
}

function setPanelValue(session, key, value) {
    if (!session || !session.loaded || !hasOwn(session.panelBaseline, key))
        return session;
    const result = copySession(session);
    result.panelChanges = changedValue(session.panelChanges, session.panelBaseline, key, value);
    // An angle both the saved one and the drafted look's own needs no setting.
    if (key !== "iconSize" && followedKeys.includes(key) && equivalent(value, session.panelBaseline[key])
            && (session.panelFields || []).some(function(field) { return field.key === key && equivalent(field.defaultValue, value); }))
        result.panelChanges = withoutKey(result.panelChanges, key);
    if (hasOwn(session.settledValues, key))
        result.settledValues = withoutKey(session.settledValues, key);
    result.status = "editing";
    result.errorCode = "";
    result.errorMessage = "";
    return result;
}

// The draft without its change to a setting: that is as saved again, or goes
// on following others.
function dropPanelChange(session, key) {
    if (!session || !session.loaded || !hasOwn(session.panelChanges, key))
        return session;
    const result = setPanelValue(session, key, session.panelBaseline[key]);
    result.panelChanges = withoutKey(result.panelChanges, key);
    return result;
}

function setGlobalValue(session, key, value) {
    if (!session || !session.loaded || !hasOwn(session.globalBaseline, key))
        return session;
    const result = copySession(session);
    result.globalChanges = changedValue(session.globalChanges, session.globalBaseline, key, value);
    result.status = "editing";
    result.errorCode = "";
    result.errorMessage = "";
    return result;
}

function stagePanelValues(session, values) {
    let result = session;
    const keys = values === null || values === undefined ? [] : Object.keys(values);
    for (let index = 0; index < keys.length; ++index)
        result = setPanelValue(result, keys[index], values[keys[index]]);
    return result;
}

// Whether a panel moved from one edge to another turns across: from a top
// or bottom edge to a side edge, or back (src/model/PanelEdgeSize.h). A free
// panel has no edge to turn.
function edgeTurnsAcross(from, to) {
    const side = edge => edge === "left" || edge === "right";
    const along = edge => edge === "top" || edge === "bottom";
    const a = String(from), b = String(to);
    return (side(a) && along(b)) || (along(a) && side(b));
}

// Whether saved sizes were never turned: a panel moved across before sizes
// turned is thicker than it is long and past any panel's thickness
// (src/model/PanelEdgeSize.h). Its width and height already fit the other
// kind of edge.
function sizesNeverTurned(edge, width, height) {
    const side = edge === "left" || edge === "right";
    const thickness = side ? width : height;
    const length = side ? height : width;
    return thickness > 256 && thickness > length;
}

// The Edge chosen. A panel turned across keeps its thickness and length:
// its width and height trade places in the draft at once, as Apply saves
// them, so the Size page shows the sizes the panel will have and a
// thickness set before the move stays its thickness. Saved sizes never
// turned stay as they are, so moving such a panel back puts it right. A
// draft without both sizes leaves them to the backend, which turns them as
// it saves.
function setPanelEdge(session, edge) {
    const before = String(panelValue(session, "edge", ""));
    const result = setPanelValue(session, "edge", edge);
    const saved = result.panelBaseline || {};
    if (!hasOwn(saved, "width") || !hasOwn(saved, "height")
            || !edgeTurnsAcross(before, panelValue(result, "edge", ""))
            || sizesNeverTurned(String(saved.edge), Number(saved.width), Number(saved.height)))
        return result;
    return stagePanelValues(result, { width: panelValue(session, "height", 0),
                                      height: panelValue(session, "width", 0) });
}

function platformTier(tier) {
    return ["baked2.5d", "true3d"].includes(String(tier || ""));
}

function currentFlatLook(session) {
    const values = copyValue(session.flatLookValues || {});
    for (const key of Object.keys(values))
        if (hasOwn(session.panelChanges, key)) values[key] = copyValue(session.panelChanges[key]);
    return values;
}

// A theme/remembered look can change tier and therefore reveal fields that
// were absent from the old tier's controls. Only the backend's complete
// appearance projection supplies these extra keys; ordinary controls
// still use setPanelValue's fail-closed snapshot rule.
function stageLookValues(session, values) {
    let result = copySession(session);
    result.panelBaseline = copyMap(session.panelBaseline);
    for (const key of Object.keys(values || {})) {
        if (!hasOwn(result.panelBaseline, key) && hasOwn(session.flatLookValues, key))
            result.panelBaseline[key] = copyValue(session.flatLookValues[key]);
        // (A look brings no angle as one the user chose.)
        if (key !== "iconSize" && followedKeys.includes(key) && equivalent(values[key], result.panelBaseline[key]))
            result = dropPanelChange(result, key);
        else
            result = setPanelValue(result, key, copyValue(values[key]));
    }
    return result;
}

function rememberFlatLook(session) {
    if (platformTier(panelValue(session, "rendererTier", ""))) return session;
    return setPanelValue(session, "previousFlatLook", currentFlatLook(session));
}

function platformOff(session) {
    const saved = copyValue(panelValue(session, "previousFlatLook", {}));
    // An edge panel can be thinner now than when its look was remembered:
    // its icons come back no larger than the panel holds, its thickness
    // less 8.
    const edge = String(panelValue(session, "edge", "free"));
    const thickness = edge === "free" ? 0
        : Number(panelValue(session, edge === "left" || edge === "right" ? "width" : "height", 0));
    if (thickness > 0 && hasOwn(saved, "iconSize"))
        saved.iconSize = Math.min(Number(saved.iconSize), Math.max(24, thickness - 8));
    let result;
    if (Object.keys(saved).length) {
        result = stageLookValues(session, saved);
        result.restoredLookKeys = Object.keys(saved).filter(key => hasOwn(session.flatLookValues, key));
    } else {
        // Legacy platforms have no previous snapshot. Their preserved
        // procedural appearance is the deterministic flat fallback.
        result = stageLookValues(session, plainLook);
    }
    return setPanelValue(result, "previousFlatLook", {});
}

// A panel's own flat surface, no theme's.
const plainLook = { rendererTier: "procedural2d", panelThemeId: "", completeThemeId: "" };

// The panel without the decoration or theme it wears.
function withoutLook(session) {
    const result = stageLookValues(session, plainLook);
    return setPanelValue(setPanelValue(result, "panelDecoration", ""), "previousFlatLook", {});
}

function stageThemeLook(session, candidate) {
    let values = copyValue(candidate.values || {});
    const wasPlatform = platformTier(panelValue(session, "rendererTier", ""));
    const becomesPlatform = platformTier(values.rendererTier);
    let result = session;
    if (becomesPlatform && !wasPlatform)
        values.previousFlatLook = currentFlatLook(session);
    else if (!becomesPlatform && wasPlatform) {
        result = platformOff(session);
        values = copyValue(candidate.themeValues || values);
        values.previousFlatLook = {};
    }
    // A loaded look is the panel's look: a decoration would cover it.
    if (String(panelValue(session, "panelDecoration", "")).length > 0 && !hasOwn(values, "panelDecoration"))
        values.panelDecoration = "";
    return stageLookValues(result, values);
}

function panelValue(session, key, fallback) {
    if (!session)
        return fallback;
    if (hasOwn(session.settledValues, key))
        return session.settledValues[key];
    if (hasOwn(session.panelChanges, key))
        return session.panelChanges[key];
    if (hasOwn(session.followingValues, key))
        return session.followingValues[key];
    return hasOwn(session.panelBaseline, key) ? session.panelBaseline[key] : fallback;
}

function globalValue(session, key, fallback) {
    if (!session)
        return fallback;
    if (hasOwn(session.globalChanges, key))
        return session.globalChanges[key];
    return hasOwn(session.globalBaseline, key) ? session.globalBaseline[key] : fallback;
}

function keyCount(map) {
    return map === null || map === undefined ? 0 : Object.keys(map).length;
}

function dirty(session) {
    return Boolean(session && session.loaded) && (keyCount(session.panelChanges) > 0 || keyCount(session.globalChanges) > 0);
}

function draftedValues(session) {
    return merge(merge(session.panelBaseline, session.followingValues), session.panelChanges);
}

function panelCandidate(session) {
    return session && session.loaded ? merge(draftedValues(session), session.settledValues) : {};
}

// How a panel rests and hides hang together, and not every panel can rest
// collapsed: what the backend makes of the draft's values (settledValues). A
// way of resting that is not offered is the open one.
function settledBy(drafted, projected) {
    const result = {};
    for (const key of ["presentationMode", "collapseMechanism", "visibilityMode"]) {
        const value = hasOwn(projected, key) ? projected[key] : key === "visibilityMode" ? undefined : "open";
        if (value !== undefined && hasOwn(drafted, key) && !equivalent(value, drafted[key]))
            result[key] = value;
    }
    return result;
}

// Values that follow others while the user has not set them, and are sent only
// where they have: an edge panel's icons follow its thickness
// (preparePanelSettingsDraftOn), and the angles a panel is seen from are its
// look's. The backend keeps those the panel has of its own.
const followedKeys = ["iconSize", "bakedTilt", "scene3DCameraPitch", "scene3DCameraYaw", "scene3DFieldOfView"];

function transactionPanelCandidate(session) {
    const candidate = session && session.loaded ? draftedValues(session) : {};
    // Projected controls supply preview values. Submit newly exposed fields
    // only when edited, so switching back does not send inactive defaults.
    for (const key of Object.keys(candidate)) {
        if (!(session.initialPanelKeys || []).includes(key)
                && !hasOwn(session.panelChanges, key))
            delete candidate[key];
    }
    for (const key of followedKeys)
        if (!hasOwn(session.panelChanges, key))
            delete candidate[key];
    return candidate;
}

// The settings of all panels changed here. What is not among them stays as it
// is now, not as it was when the panel was opened.
function globalCandidate(session) {
    return session && session.loaded ? copyMap(session.globalChanges) : {};
}

// How bright a 3D panel's lights are where nobody set them, whatever its
// look's own file says (PanelSettingsSchema).
const panelLights = { scene3DKeyLight: 1.0, scene3DFillLight: 0.4 };

function rendererCandidate(session) {
    if (!session || !session.loaded)
        return {};
    const result = merge(merge(session.globalBaseline, session.globalChanges), panelCandidate(session));
    result.capabilityResolution = copyValue(session.capabilityResolution);
    const renderer = result.capabilityResolution
        && typeof result.capabilityResolution.renderer === "object"
        ? result.capabilityResolution.renderer : {};
    result.effectiveRendererTier = String(renderer.effectiveTier
        || result.rendererTier || "procedural2d");
    result.iconStyleDefinition = copyValue(
        session.iconStyleDefinition || {});
    result.animationProfiles = copyValue(session.animationProfiles || []);
    const segments = (session.panelFields || []).find(function(field) { return field.key === "segments"; });
    if (segments) {
        result.segmentCapabilities = copyValue(segments.segmentCapabilities || {});
        result.segmentEntries = copyValue(segments.segmentEntries || []);
    } else if (session.previewEntries !== undefined) {
        // An Empty edge panel or bar whose Segments are not offered (3D, a
        // skin): the preview draws the items it holds.
        result.segmentEntries = copyValue(session.previewEntries);
    }
    result.barWidgets = copyValue(session.barWidgets || []);
    // A panel not offered the two lights has them all the same on the desktop.
    for (const light in panelLights)
        if (result[light] === undefined)
            result[light] = panelLights[light];
    // The size of the panel's screen, which the preview draws a panel
    // filling its edge as long as (and one longer than the side, as the side).
    const lengthChoice = (session.panelFields || []).find(function(field) { return field.key === "lengthMode"; });
    if (lengthChoice && lengthChoice.screenWidth !== undefined) {
        result.screenWidth = lengthChoice.screenWidth;
        result.screenHeight = lengthChoice.screenHeight;
    }
    return result;
}

// The record a theme card hands the shared renderer. A card shows a theme, not
// the panel it would be loaded on: the panel still supplies its entries and
// icons, but its angle, scale, rotation, collapse, tilt, camera, radius and
// renderer tier are one panel's state, and they bent every other theme's card.
// A theme that sets one of these in its own style keeps it.
function rendererThemeCandidate(session, theme) {
    let result = merge(rendererCandidate(session), Object.assign({
        layoutAngle: 0, layoutScale: 1, panelRotationMode: "none",
        presentationMode: "open", collapseMechanism: "open"
    }, panelLights));
    const ownDefaults = [
        "rendererTier", "layoutRadius", "bakedTilt", "scene3DCameraPitch",
        "scene3DCameraYaw", "scene3DThickness", "scene3DIconElevation",
        "scene3DRoll", "scene3DPositionX", "scene3DPositionY", "scene3DPositionZ",
        "scene3DScale", "scene3DScaleX", "scene3DScaleY", "scene3DFieldOfView",
        "scene3DTransitions", "scene3DFloat", "scene3DBand", "scene3DBend", "scene3DFold",
        "scene3DColor", "scene3DMaterial", "scene3DTexture", "sparkleIntensity",
        // The panel's own decoration takes the look's place: without it the
        // card shows the look, not the panel.
        "panelDecoration"
    ];
    for (let index = 0; index < ownDefaults.length; ++index)
        delete result[ownDefaults[index]];
    const source = theme && typeof theme === "object" ? theme : {};
    const styleGroups = [
        "panelStyle", "iconStyle", "tileStyle", "indicatorStyle",
        "animationStyle", "layoutStyle"
    ];
    for (let index = 0; index < styleGroups.length; ++index) {
        const style = source[styleGroups[index]];
        if (style && typeof style === "object")
            result = merge(result, copyValue(style));
    }
    const themeId = String(source.id || "");
    if (themeId.length > 0) {
        result.panelThemeId = themeId;
        result.completeThemeId = themeId;
    }
    result.recommendedIconStyleId = String(source.iconStyleRef
        && source.iconStyleRef.id || "");
    // A wide platform is drawn at card scale, so its icons stay readable.
    const cardRadius = 110;
    const radius = Number(result.layoutRadius);
    result.layoutRadius = radius > 0 ? Math.min(radius, cardRadius) : cardRadius;
    // The tier is the one the theme was resolved with; the selected panel's
    // own resolution describes a different candidate and is not passed on.
    result.capabilityResolution = copyValue(
        source.capabilityResolution
        && typeof source.capabilityResolution === "object"
        ? source.capabilityResolution : {});
    const renderer = result.capabilityResolution.renderer;
    result.rendererTier = String(renderer && renderer.requestedTier
        || result.rendererTier || "procedural2d");
    result.effectiveRendererTier = String(renderer
        && renderer.effectiveTier || result.rendererTier);
    return result;
}

// The record a preset card hands the shared renderer, in the shape
// rendererCandidate() produces, or {} when the preset cannot be drawn here.
// A still candidate keeps the preset's look and stops its motion.
function presetRendererCandidate(card, still) {
    const preview = card ? card.preview : null;
    const definition = preview ? preview.panelDefinition : null;
    if (definition === null || definition === undefined || typeof definition !== "object")
        return {};
    // A record from the backend carries native lists. The renderer is handed
    // plain arrays, as it is by rendererCandidate().
    const result = copyValue(definition);
    if (still === true)
        result.reducedMotion = true;
    return result;
}

// The theme a preset card is drawn on, or {} for the procedural surface.
function presetPreviewTheme(card) {
    const preview = card ? card.preview : null;
    const theme = preview ? preview.themeDefinition : null;
    return theme !== null && theme !== undefined && typeof theme === "object"
        ? copyValue(theme) : {};
}

// How a preset card presents itself: "ready", "fallback" when it is usable
// through the safe fallback it declares, or "incompatible" when there is
// nothing to draw or apply.
function presetState(card) {
    const compatibility = card && card.compatibility ? card.compatibility : {};
    if (compatibility.available !== true || keyCount(presetRendererCandidate(card, false)) === 0)
        return "incompatible";
    return compatibility.fallbackApplied === true ? "fallback" : "ready";
}

function cancel(session) {
    if (!session || !session.loaded)
        return session;
    const result = copySession(session);
    result.flatLookValues = copyValue(session.initialFlatLookValues || {});
    result.restoredLookKeys = [];
    result.panelChanges = {};
    result.followingValues = {};
    result.settledValues = {};
    result.globalChanges = {};
    result.status = "cancelled";
    result.errorCode = "";
    result.errorMessage = "";
    return result;
}

function canSwitchPanel(session, panelId) {
    if (!session || !session.loaded)
        return true;
    return String(panelId || "") === session.panelId || !dirty(session);
}

function withProjection(session, projection) {
    if (!session || !session.loaded || !projection || projection.success !== true || String(projection.status || "") !== "resolved")
        return session;
    const result = copySession(session);
    result.panelFields = (projection.panelFields || []).slice();
    result.globalFields = (projection.globalFields || []).slice();
    result.panelBaseline = projectedBaseline(session.panelBaseline, session.panelPresentedKeys, result.panelFields, projection.panelValues || {});
    result.globalBaseline = projectedBaseline(session.globalBaseline, session.globalPresentedKeys, result.globalFields, projection.globalValues || {});
    result.panelChanges = projectedChanges(session.panelChanges, session.panelPresentedKeys, result.panelFields);
    for (const key of session.restoredLookKeys || [])
        if (hasOwn(session.panelChanges, key)) result.panelChanges[key] = session.panelChanges[key];
    const projectedValues = projection.panelValues || {};
    result.followingValues = {};
    for (const key of followedKeys)
        if (hasOwn(result.panelBaseline, key) && hasOwn(projectedValues, key) && !hasOwn(result.panelChanges, key))
            result.followingValues[key] = projectedValues[key];
    result.settledValues = settledBy(draftedValues(result), projectedValues);
    result.flatLookValues = copyValue(projection.flatLookValues || session.flatLookValues || {});
    result.globalChanges = projectedChanges(session.globalChanges, session.globalPresentedKeys, result.globalFields);
    result.panelPresentedKeys = fieldKeys(result.panelFields);
    result.globalPresentedKeys = fieldKeys(result.globalFields);
    result.themes = (projection.themes || []).slice();
    result.themesOnRequest = projection.themesOnRequest === true;
    result.themeDefinition = copyValue(projection.themeDefinition || {});
    result.themeProjectionStatus = String(
        projection.themeProjectionStatus || "unavailable");
    result.themeProjectionError = String(
        projection.themeProjectionError || "");
    result.iconStyles = (projection.iconStyles || []).slice();
    result.animationProfiles = copyValue(projection.animationProfiles || session.animationProfiles || []);
    result.iconStyleDefinition = copyValue(
        projection.iconStyleDefinition || {});
    result.iconStyleProjectionStatus = String(
        projection.iconStyleProjectionStatus || "unavailable");
    result.iconStyleProjectionError = String(
        projection.iconStyleProjectionError || "");
    result.capabilityResolution = copyMap(projection.capabilityResolution);
    result.previewEntries = copyValue(projection.previewEntries);
    result.barWidgets = copyValue(projection.barWidgets || []);
    result.status = dirty(session) ? "editing" : "loaded";
    result.errorCode = "";
    result.errorMessage = "";
    return result;
}

function transactionSucceeded(result) {
    return result !== null && result !== undefined && result.success === true && String(result.status || "") === "succeeded";
}

function transactionConflict(result) {
    return result !== null && result !== undefined && (String(result.status || "") === "revision-conflict" || String(result.errorCode || "") === "stale-revision");
}

function retainFailure(session, result) {
    if (!session || !session.loaded)
        return session;
    const failed = copySession(session);
    failed.status = transactionConflict(result) ? "conflict" : "failed";
    failed.errorCode = String(result && result.errorCode ? result.errorCode : "transaction-failed");
    failed.errorMessage = String(result && result.errorMessage ? result.errorMessage : "");
    return failed;
}

function adoptResult(session, result, refreshedSnapshot) {
    if (!transactionSucceeded(result))
        return retainFailure(session, result);
    const refreshed = load(refreshedSnapshot);
    if (!refreshed.loaded)
        return retainFailure(session, {
            errorCode: "refresh-failed",
            errorMessage: refreshed.errorMessage
        });
    return refreshed;
}

// The panel's settings changed outside the editor (another settings change,
// a profile, the user's hand) while the editor's changes were not applied:
// start again from the new settings and keep each change made here, except
// where the outside change set the same value itself; there, the newer one
// stands.
function rebase(session, snapshot) {
    const rebased = load(snapshot);
    if (!session || !session.loaded)
        return rebased.loaded ? rebased : session;
    // Another panel's settings, or ones that did not load, leave the draft.
    if (!rebased.loaded || rebased.panelId !== session.panelId)
        return session;
    const keep = function(changes, oldBaseline, baseline) {
        let kept = {};
        // What follows others last: the saved value is kept only beside a
        // change of those (changedValue).
        const every = Object.keys(changes || {}), late = function(key) { return followedKeys.includes(key); };
        const keys = every.filter(function(key) { return !late(key); }).concat(every.filter(late));
        for (const key of keys) {
            if (hasOwn(baseline, key) && !equivalent(oldBaseline[key], baseline[key]))
                continue;
            if (!hasOwn(baseline, key))
                baseline[key] = copyValue(oldBaseline[key]);
            kept = changedValue(kept, baseline, key, changes[key]);
        }
        return kept;
    };
    rebased.panelChanges = keep(session.panelChanges, session.panelBaseline, rebased.panelBaseline);
    // An Edge change that a newer one replaced takes the sizes turned with
    // it along, so that they fit the edge the panel is on.
    if (hasOwn(session.panelChanges, "edge") && !hasOwn(rebased.panelChanges, "edge")
            && edgeTurnsAcross(String(session.panelBaseline.edge), String(session.panelChanges.edge))) {
        delete rebased.panelChanges.width;
        delete rebased.panelChanges.height;
        if (hasOwn(rebased.panelChanges, "iconSize"))
            rebased.panelChanges = changedValue(rebased.panelChanges, rebased.panelBaseline,
                                                "iconSize", rebased.panelChanges.iconSize);
    }
    // One kept that turns the panel across: a size changed outside is, on
    // the drafted edge, the other one, and what it did not change stays as
    // drafted.
    const before = session.panelBaseline, saved = rebased.panelBaseline;
    if (hasOwn(rebased.panelChanges, "edge")
            && edgeTurnsAcross(String(before.edge), String(rebased.panelChanges.edge))
            && ["width", "height"].every(function(key) { return hasOwn(before, key) && hasOwn(saved, key); })
            && !sizesNeverTurned(String(before.edge), Number(before.width), Number(before.height))) {
        const widthChanged = !equivalent(before.width, saved.width);
        const heightChanged = !equivalent(before.height, saved.height);
        if (widthChanged || heightChanged) {
            rebased.panelChanges = changedValue(rebased.panelChanges, saved, "width",
                heightChanged ? saved.height : panelValue(session, "width", 0));
            rebased.panelChanges = changedValue(rebased.panelChanges, saved, "height",
                widthChanged ? saved.width : panelValue(session, "height", 0));
        }
    }
    rebased.globalChanges = keep(session.globalChanges, session.globalBaseline, rebased.globalBaseline);
    rebased.flatLookValues = copyValue(session.flatLookValues || {});
    rebased.restoredLookKeys = (session.restoredLookKeys || []).slice();
    rebased.status = dirty(rebased) ? "editing" : "loaded";
    return rebased;
}

// Refresh runtime feedback without turning changing source availability into a
// user edit, or dropping an unsaved preference when its source disappears.
function withContentFeedback(session, snapshot) {
    if (!session || !session.loaded || !snapshot || snapshot.success !== true)
        return session;
    const result = copySession(session);
    const liveFields = snapshot.panelFields || [];
    const overlayKeys = ["showBadges", "showProgress"];
    result.panelFields = result.panelFields.filter(function(field) {
        return !overlayKeys.includes(field.key);
    });
    for (const field of liveFields) {
        if (!overlayKeys.includes(field.key)) continue;
        result.panelFields.push(copyValue(field));
        if (result.panelBaseline[field.key] === undefined)
            result.panelBaseline[field.key] = snapshot.panelValues[field.key];
    }
    const live = liveFields.find(function(field) { return field.key === "segments"; });
    const target = result.panelFields.find(function(field) { return field.key === "segments"; });
    if (live && target) {
        target.segmentCapabilities = copyValue(live.segmentCapabilities || {});
        target.availableEntries = copyValue(live.availableEntries || []);
        target.segmentEntries = withReportedState(target.segmentEntries, target.availableEntries, result);
    }
    // The preview's own items of an Empty edge panel or bar without Segments.
    const reported = snapshot.previewEntries || (live ? live.availableEntries : undefined);
    if (result.previewEntries !== undefined && reported)
        result.previewEntries = withReportedState(result.previewEntries, reported, result);
    result.panelPresentedKeys = fieldKeys(result.panelFields);
    return result;
}

// Entries with what their applications report now (a count, progress, a
// launch status, a status reading), taken from `rows` by application; what
// the session's draft switches off (Icons > Notifications) stays off.
function withReportedState(entries, rows, session) {
    const off = {
        badgeText: panelValue(session, "showBadges", true) === false,
        progress: panelValue(session, "showProgress", true) === false,
        temporaryStatus: panelValue(session, "showTemporaryStatus", true) === false
    };
    return (entries || []).map(function(entry) {
        const next = copyValue(entry);
        const source = (rows || []).find(function(row) { return row.appId === entry.appId; }) || {};
        for (const key of ["badgeText", "progress", "urgent", "temporaryStatus", "overlayAvailable",
                           "statusAvailable", "statusText"]) {
            next[key] = source[key] !== undefined ? source[key]
                : key === "progress" ? -1 : key.endsWith("Available") || key === "urgent" ? false : "";
            if (off[key])
                next[key] = key === "progress" ? -1 : "";
        }
        return next;
    });
}

// The session with the segments field's entries (the applications it lists
// and the preview draws) taken from a newer snapshot; the settings and the
// changes being made stay as they were.
function withLiveEntries(session, snapshot) {
    if (!session || !session.loaded || !snapshot || snapshot.success !== true)
        return session;
    const result = copySession(session);
    // An Empty edge panel's or bar's own items where Segments is not offered.
    result.previewEntries = copyValue(snapshot.previewEntries);
    result.barWidgets = copyValue(snapshot.barWidgets || []);
    const live = (snapshot.panelFields || []).find(function(field) { return field.key === "segments"; });
    const target = result.panelFields.find(function(field) { return field.key === "segments"; });
    // The given session keeps its own field: the caller compares the two.
    if (live && target) {
        const fresh = merge(target, { availableEntries: copyValue(live.availableEntries || []),
                                      segmentEntries: copyValue(live.segmentEntries || []) });
        result.panelFields = result.panelFields.map(function(field) { return field.key === "segments" ? fresh : field; });
    }
    return result;
}

// What of those entries is drawn (which applications, pinned or running,
// their icons and names), not which window is active or its title.
function drawnEntriesKey(session) {
    const field = ((session && session.panelFields) || []).find(function(field) {
        return field.key === "segments";
    }) || {};
    const shown = function(entry) {
        return [entry.appId, entry.segmentId || "", entry.iconName, entry.displayName,
                entry.pinned === true, entry.running === true];
    };
    return JSON.stringify([(field.availableEntries || []).map(shown), (field.segmentEntries || []).map(shown),
                           ((session && session.previewEntries) || []).map(shown)]);
}

// The status readings among the system status's entries, by entry id: each
// with its text, whether it is available, and the name it shows with its
// reading. Other entries are left out.
function statusReadings(entries) {
    const result = {};
    for (const entry of entries || []) {
        if (!entry || entry.isStatus !== true) continue;
        result[String(entry.appId)] = {
            statusText: String(entry.statusText || ""),
            statusAvailable: entry.statusAvailable === true,
            displayName: String(entry.displayName || "")
        };
    }
    return result;
}

// Entries with the status readings laid over their status entries; other
// entries, and status entries without a reading, as they were. The entries
// given are not changed.
function withStatusReadings(entries, readings) {
    return (entries || []).map(function(entry) {
        const reading = entry && entry.isStatus === true ? (readings || {})[String(entry.appId)] : undefined;
        if (!reading) return entry;
        const next = copyValue(entry);
        next.statusText = reading.statusText;
        next.statusAvailable = reading.statusAvailable;
        return next;
    });
}

// Whether a name is longer than profiles and presets take one: 256 bytes of
// UTF-8, in which most letters outside English take two bytes or three.
function nameTooLong(name) {
    let bytes = 0;
    for (const letter of String(name || "").trim()) {
        const code = letter.codePointAt(0);
        bytes += code < 0x80 ? 1 : code < 0x800 ? 2 : code < 0x10000 ? 3 : 4;
    }
    return bytes > 256;
}
