.pragma library

// Visibility modes as Panel Studio offers and reports them: the modes a
// panel's host supports, their labels, and plain-language text for what was
// requested and what is in effect.

function hasValue(map, key) {
    return map !== null
        && map !== undefined
        && Object.prototype.hasOwnProperty.call(map, key)
}

// Whether a panel in this mode hides at times.
function hidesAtTimes(mode) {
    return ["auto-hide", "dodge", "cover"].indexOf(canonicalMode(mode)) >= 0
}

// What Plasma cuts of an edge panel it holds for Arch Dock: "holograms",
// "stands" or "" (nothing). Such a panel that hides at times draws its dock
// inside Plasma's panel window, cut where the panel ends (overlayWanted and
// standsOrHolograms in plasma-dock-widget main.qml); a switched-off one shows
// nothing. A hologram floats in its light over its stand's lens, so
// "holograms" wins over "stands"; without its light it stays in its cell.
function plasmaCut(values) {
    const v = values || ({})
    if (v.plasmaHeld !== true || v.visible === false)
        return ""
    if (!hidesAtTimes(v.visibilityMode))
        return ""
    if (v.hologramIcons === true && v.hologramBeam !== false)
        return "holograms"
    return String(v.pedestalShape || "none").toLowerCase() !== "none" ? "stands" : ""
}

function canonicalMode(value) {
    const mode = String(value || "").trim().toLowerCase()
    if (mode === "always" || mode === "none" || mode === "always-visible")
        return "always"
    if (mode === "auto-hide" || mode === "autohide")
        return "auto-hide"
    if (mode === "dodge" || mode === "dodge-windows"
            || mode === "dodgewindows")
        return "dodge"
    if (mode === "cover" || mode === "hide-maximized"
            || mode === "hide-for-maximized-or-fullscreen")
        return "cover"
    return ""
}

// A mode by the name Panel Studio's Visibility mode list gives it.
function modeName(value) {
    switch (canonicalMode(value)) {
    case "always":
        return "Always visible"
    case "auto-hide":
        return "Auto-hide"
    case "dodge":
        return "Dodge windows"
    case "cover":
        return "Hide for maximized windows"
    default:
        return String(value || "mode")
    }
}

function supportedModeValues(status, nativeHost) {
    if (!Boolean(nativeHost))
        return []

    const source = status && Array.isArray(status.supportedModes)
        ? status.supportedModes : ["always"]
    const result = ["always"]
    for (let index = 0; index < source.length; ++index) {
        const mode = canonicalMode(source[index])
        if (mode.length > 0 && result.indexOf(mode) < 0)
            result.push(mode)
    }
    return result
}

function modeOptions(status, nativeHost, labels) {
    const modes = supportedModeValues(status, nativeHost)
    const result = []
    for (let index = 0; index < modes.length; ++index) {
        const mode = modes[index]
        result.push({
            label: labels && hasValue(labels, mode) ? labels[mode] : mode,
            value: mode
        })
    }
    return result
}

function containsMode(status, nativeHost, mode) {
    return supportedModeValues(status, nativeHost)
        .indexOf(canonicalMode(mode)) >= 0
}

function statusLabel(status) {
    switch (String(status || "")) {
    case "not-attempted":
        return "Not checked yet"
    case "applied":
        return "Applied and verified"
    case "fallback-applied":
        return "Fallback applied and verified"
    case "switched-off":
        return "Switched off; it has no native host"
    case "deferred-no-host":
        return "Saved; no native host is available"
    case "rolled-back":
        return "Failed; host restored"
    case "rollback-failed":
        return "Failed; host restoration failed"
    case "fallback-failed":
        return "Requested mode and fallback failed"
    case "unsupported":
        return "Unsupported for this host"
    case "failed":
        return "Failed before verification"
    default:
        return "No visibility result"
    }
}

// Hide for maximized windows follows the windows KWin reports. While that
// list is away (KWin restarting, or not up yet) the panel cannot follow
// them: it stays shown, or off, and keeps the setting.
function waitsForWindows(result) {
    return result !== null && result !== undefined
        && canonicalMode(result.requestedMode) === "cover"
        && result.watcherAvailable === false
}

function isProblem(result) {
    return result !== null && result !== undefined
        && (waitsForWindows(result)
            || (result.status !== "not-attempted"
                && (!Boolean(result.success) || Boolean(result.fallbackApplied))))
}

function problemText(result) {
    if (result === null || result === undefined)
        return ""

    if (Boolean(result.fallbackApplied)) {
        return "Requested " + modeName(result.requestedMode)
            + " could not be applied ("
            + String(result.fallbackReason || result.errorCode || "unsupported")
            + "). Always visible was applied and verified."
    }

    const parts = []
    if (hasValue(result, "errorCode") && String(result.errorCode).length > 0)
        parts.push(String(result.errorCode))
    if (Boolean(result.fallbackAttempted)
            && String(result.fallbackErrorCode || "").length > 0) {
        parts.push("always-visible fallback=" + String(result.fallbackErrorCode))
    }
    if (Boolean(result.rollbackAttempted) && !Boolean(result.rollbackSucceeded))
        parts.push("rollback=" + String(result.rollbackErrorCode || "failed"))
    if (waitsForWindows(result))
        parts.push("KWin has not sent its list of windows yet: until it does, the panel stays "
            + "shown (or off) and keeps Hide for maximized windows.")
    return parts.join(" | ")
}
