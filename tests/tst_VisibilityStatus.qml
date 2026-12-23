import QtQuick 2.15
import QtTest 1.3
import "../qml/runtime/VisibilityStatus.js" as VisibilityStatus

TestCase {
    name: "VisibilityStatus"

    function test_unattemptedStatusIsNeutral() {
        const result = {success: false, verified: false,
            status: "not-attempted", errorCode: ""}
        verify(!VisibilityStatus.isProblem(result))
        verify(!VisibilityStatus.isProblem(null))
        compare(VisibilityStatus.statusLabel(result.status), "Not checked yet")
        compare(VisibilityStatus.problemText(result), "")
        verify(VisibilityStatus.isProblem({success: false, status: "failed", errorCode: "ownership-denied"}))
    }

    // A panel switched off has no Plasma panel, which is no problem of its
    // Visibility.
    function test_aSwitchedOffPanelIsNoProblem() {
        const result = {success: true, verified: true, status: "switched-off", errorCode: "",
            requestedMode: "auto-hide", effectiveMode: "", fallbackApplied: false}
        verify(!VisibilityStatus.isProblem(result))
        compare(VisibilityStatus.problemText(result), "")
        compare(VisibilityStatus.statusLabel(result.status), "Switched off; it has no native host")
    }

    readonly property var labels: ({
        "always": "Always visible",
        "auto-hide": "Auto-hide",
        "dodge": "Dodge touching windows",
        "cover": "Hide for maximized/fullscreen"
    })

    function test_nativeOptionsFollowBackendCapabilities() {
        const options = VisibilityStatus.modeOptions({
            supportedModes: ["always", "auto-hide", "dodge", "cover"]
        }, true, labels)

        compare(options.length, 4)
        compare(options[0].value, "always")
        compare(options[1].value, "auto-hide")
        compare(options[2].label, "Dodge touching windows")
        compare(options[3].label, "Hide for maximized/fullscreen")
    }

    function test_unsupportedCoverIsAbsentRatherThanDisabled() {
        const status = {
            supportedModes: ["always", "auto-hide", "dodge"]
        }
        const values = VisibilityStatus.supportedModeValues(status, true)

        compare(values, ["always", "auto-hide", "dodge"])
        verify(!VisibilityStatus.containsMode(status, true, "cover"))
    }

    function test_freeHostHasNoNativeVisibilityOptions() {
        const status = {
            supportedModes: ["always", "auto-hide", "dodge", "cover"]
        }

        compare(VisibilityStatus.modeOptions(status, false, labels), [])
        verify(!VisibilityStatus.containsMode(status, false, "always"))
    }

    function test_missingNativeStatusFailsSafeToAlwaysOnly() {
        const options = VisibilityStatus.modeOptions(null, true, labels)

        compare(options.length, 1)
        compare(options[0].value, "always")
        compare(options[0].label, "Always visible")
    }

    function test_fallbackIsReportedAsAProblemDespiteSafeSuccess() {
        const result = {
            success: true,
            status: "fallback-applied",
            errorCode: "cover-controller-unsupported",
            requestedMode: "cover",
            effectiveMode: "always",
            fallbackApplied: true,
            fallbackReason: "cover-controller-unsupported"
        }

        verify(VisibilityStatus.isProblem(result))
        compare(
            VisibilityStatus.statusLabel(result.status),
            "Fallback applied and verified")
        compare(
            VisibilityStatus.problemText(result),
            "Requested Hide for maximized windows could not be applied (cover-controller-unsupported). "
                + "Always visible was applied and verified.")
    }

    // While KWin's window list is away a panel set to Hide for maximized
    // windows cannot follow the windows: an orange line says so, whatever
    // was last applied. Other modes do not need the list.
    readonly property string waitingText: "KWin has not sent its list of windows yet: until it does, the panel stays shown (or off) and keeps Hide for maximized windows."

    function test_coverWaitingForKWinIsReported() {
        const waiting = {
            success: true,
            status: "applied",
            errorCode: "",
            requestedMode: "cover",
            watcherAvailable: false
        }
        verify(VisibilityStatus.isProblem(waiting))
        compare(VisibilityStatus.problemText(waiting), waitingText)
        verify(VisibilityStatus.isProblem(Object.assign({}, waiting, {status: "not-attempted", success: false})))
        verify(!VisibilityStatus.isProblem(Object.assign({}, waiting, {watcherAvailable: true})))
        verify(!VisibilityStatus.isProblem(Object.assign({}, waiting, {requestedMode: "auto-hide"})))
        verify(!VisibilityStatus.isProblem(Object.assign({}, waiting, {watcherAvailable: undefined})))
        compare(VisibilityStatus.problemText(Object.assign({}, waiting, {
            success: false, status: "rolled-back", errorCode: "script-failure"})),
            "script-failure | " + waitingText)
    }

    function test_failedFallbackIncludesBothBoundaries() {
        const result = {
            success: false,
            status: "fallback-failed",
            errorCode: "readback-mismatch",
            fallbackAttempted: true,
            fallbackApplied: false,
            fallbackErrorCode: "ownership-denied",
            rollbackAttempted: true,
            rollbackSucceeded: false,
            rollbackErrorCode: "script-failure"
        }

        compare(
            VisibilityStatus.problemText(result),
            "readback-mismatch | always-visible fallback=ownership-denied "
                + "| rollback=script-failure")
    }

    // What Plasma cuts of an edge panel it holds that hides at times: the
    // icons over their stands, or holographic icons floating in their light.
    function test_plasmaCutsWhatHangsPastAHidingPanel() {
        const base = { plasmaHeld: true, visible: true, visibilityMode: "dodge", pedestalShape: "disc" }
        const with_ = function(extra) { return Object.assign({}, base, extra) }
        compare(VisibilityStatus.plasmaCut(base), "stands")
        for (const mode of ["auto-hide", "cover", "autohide", "dodge-windows", "hide-maximized"])
            compare(VisibilityStatus.plasmaCut(with_({ visibilityMode: mode })), "stands", mode)
        compare(VisibilityStatus.plasmaCut(with_({ visibilityMode: "always" })), "")
        compare(VisibilityStatus.plasmaCut(with_({ visibilityMode: "" })), "", "an unknown mode counts as always shown")
        compare(VisibilityStatus.plasmaCut(with_({ visible: false })), "", "switched off, nothing is shown")
        compare(VisibilityStatus.plasmaCut(with_({ visible: undefined })), "stands", "on until Arch Dock answers")
        compare(VisibilityStatus.plasmaCut(with_({ plasmaHeld: false })), "", "a bar or a free panel")
        compare(VisibilityStatus.plasmaCut(with_({ plasmaHeld: undefined })), "")
        compare(VisibilityStatus.plasmaCut(with_({ pedestalShape: "none" })), "")
        compare(VisibilityStatus.plasmaCut(with_({ hologramIcons: true })), "holograms")
        compare(VisibilityStatus.plasmaCut(with_({ hologramIcons: true, pedestalShape: "none" })), "holograms")
        compare(VisibilityStatus.plasmaCut(with_({ hologramIcons: true, hologramBeam: false, pedestalShape: "none" })), "",
                "without its light a hologram stays in its cell")
        compare(VisibilityStatus.plasmaCut(with_({ hologramIcons: true, hologramBeam: false })), "stands")
        compare(VisibilityStatus.plasmaCut(undefined), "")
    }

    function test_whichModesHideAtTimes() {
        for (const mode of ["auto-hide", "autohide", "dodge", "cover", "hide-maximized"])
            verify(VisibilityStatus.hidesAtTimes(mode), mode)
        for (const mode of ["always", "none", "", undefined, "sideways"])
            verify(!VisibilityStatus.hidesAtTimes(mode), String(mode))
    }
}
