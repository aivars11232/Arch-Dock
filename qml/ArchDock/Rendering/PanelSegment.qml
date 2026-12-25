import QtQuick
import ArchDock.Rendering 1.0

// One independent segment of a segmented panel: its own background,
// padding, corners and open or closed resting state, opened by hover and held
// open by the panel's guards like a whole panel.
Item {
    id: root
    property var definition: ({})
    property var geometry: ({})
    property var runtimeState: ({})
    property var motionCatalog: ({})
    property bool reducedMotion: false
    property bool concealed: false
    // The panel cannot be seen but stays drawn (PanelScene.sceneResting):
    // motion only rests, the segment still takes input.
    property bool resting: false
    property string layout: "horizontal"
    property real layoutAngle: 0
    property string appearance: "glass"
    property string customColor: ""
    property real panelOpacity: 0.9
    // The panel's look as the panel itself would draw it: its glow, how dark
    // its sky is, its pace, its palette and its sparkle.
    property real glowIntensity: 1
    property real lightningBackground: 0
    property real lookMotionSpeed: 1
    property string lookPalette: ""
    property real sparkleIntensity: 0
    property bool forceOpen: false
    property bool entryHovered: false
    // The panel's own look is drawn under this segment (along an Arch Dock
    // bar or a Plasma-held edge panel): it adds only a background of its own.
    property bool panelLookUnder: false
    // On a Plasma-held edge panel: how deep across the panel its own
    // background may be drawn, round its middle (0: no limit). Deeper, it
    // would be cut flat where the panel's window and the screen end, so it
    // is drawn that deep at most, and swells on hover only as far as that.
    property real acrossRoom: 0
    readonly property bool guarded: Boolean(runtimeState.popupOpen || runtimeState.dragInProgress
        || runtimeState.editMode || forceOpen)
    readonly property bool hovered: pointer.hovered || entryHovered
    readonly property bool expanded: presentation.surfaceState === "open"
    readonly property real collapseProgress: motion.collapseProgress
    readonly property var contentClip: motion.contentClip
    readonly property var channels: animation.channels
    readonly property var visualMotion: MotionChannels.motionFor(channels, "icon", { size: Math.min(width, height) })
    readonly property real ownAcross: layout === "vertical" ? width : height
    readonly property real drawnAcross: acrossRoom > 0 ? Math.min(ownAcross, acrossRoom) : ownAcross
    readonly property real backgroundWidth: layout === "vertical" ? drawnAcross : width
    readonly property real backgroundHeight: layout === "vertical" ? height : drawnAcross
    readonly property real shownScale: acrossRoom > 0 && visualMotion.scale > 1 && drawnAcross > 0
        ? Math.max(1, Math.min(visualMotion.scale, acrossRoom / drawnAcross)) : visualMotion.scale
    readonly property real cornerRadius: definition.corners === "square" ? 0
        : definition.corners === "capsule" ? Math.min(backgroundWidth, backgroundHeight) / 2 : 12
    objectName: "panel-segment-" + String(definition.id || "")
    width: Number(geometry.width || 0)
    height: Number(geometry.height || 0)
    function updatePresentation() {
        if (hovered || guarded || definition.presentation !== "closed") presentation.requestOpen()
        else presentation.requestCollapse()
    }
    onHoveredChanged: updatePresentation()
    onGuardedChanged: updatePresentation()
    // Content snapshots also refresh this definition. Preserve the active
    // state and let the controller's requests/guards handle preference changes;
    // resetting here can hide an entry while its hover binding is evaluating.
    onDefinitionChanged: updatePresentation()
    Component.onCompleted: updatePresentation()
    HoverHandler { id: pointer; enabled: !root.concealed }
    PanelPresentationController {
        id: presentation
        restingState: root.definition.presentation === "closed" ? "collapsed" : "open"
        reducedMotion: root.reducedMotion
        pointerInside: root.hovered
        popupOpen: root.guarded
    }
    PanelMotionController {
        id: motion
        surfaceWidth: root.width
        surfaceHeight: root.height
        contentBounds: ({ x: 0, y: 0, width: root.width, height: root.height })
        mechanism: root.layout === "vertical" ? "collapse-vertical" : "collapse-horizontal"
        surfaceState: presentation.surfaceState
        transitionState: presentation.transitionState
        presentationProgress: presentation.progress
        reducedMotion: root.reducedMotion
        handleExtent: Math.min(24, root.layout === "vertical" ? root.height : root.width)
    }
    IconMotionController {
        id: animation
        profiles: root.motionCatalog[String(root.definition.motionProfile || "")]
            ? [root.motionCatalog[String(root.definition.motionProfile)]] : []
        catalog: root.motionCatalog
        reducedMotion: root.reducedMotion
        hovered: root.hovered
        sceneVisible: !root.concealed && !root.resting && root.visible && root.expanded
    }
    Item {
        x: motion.contentClip.x
        y: motion.contentClip.y
        width: motion.contentClip.width
        height: motion.contentClip.height
        clip: root.collapseProgress > 0
        Item {
            x: -motion.contentClip.x
            y: -motion.contentClip.y
            width: root.width
            height: root.height
            scale: root.shownScale
            opacity: root.visualMotion.opacity
            // Solid segment surfaces use Qt's native rounded rectangle. An
            // inherited one draws the panel's look along the segment on a
            // free panel, and nothing of its own over the panel's look.
            Rectangle {
                objectName: "segment-own-background"
                anchors.centerIn: parent
                width: root.backgroundWidth
                height: root.backgroundHeight
                visible: root.definition.background === "solid"
                color: String(root.definition.color || "#202b36")
                radius: root.cornerRadius
                opacity: root.panelOpacity
            }
            PanelSurfaceLoader {
                anchors.fill: parent
                visible: !root.panelLookUnder
                    && !["none", "solid"].includes(String(root.definition.background || "inherited"))
                geometry: root.geometry
                layout: root.layout
                layoutAngle: root.layoutAngle
                appearance: root.appearance
                customColor: root.customColor
                panelOpacity: root.panelOpacity
                glowIntensity: root.glowIntensity
                lightningBackground: root.lightningBackground
                lookMotionSpeed: root.lookMotionSpeed
                lookPalette: root.lookPalette
                sparkleIntensity: root.sparkleIntensity
                reducedMotion: root.reducedMotion
                sceneConcealed: root.concealed
                sceneResting: root.resting || root.collapseProgress >= 1
            }
        }
    }
    Rectangle {
        anchors.centerIn: parent
        width: root.layout === "vertical" ? 18 : 6
        height: root.layout === "vertical" ? 6 : 18
        radius: 3
        color: "#aabac7"
        visible: !root.expanded
    }
}
