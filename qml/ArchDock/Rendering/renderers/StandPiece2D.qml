import QtQuick
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0
import "../PlatformGeometry.js" as PlatformGeometry

// A panel's decoration as stands drawn flat wear it (a stand's Look "Same as
// the panel" on a panel wearing one: a flat panel's stands, an opened
// folder's): one short straight piece of it, lit once for all the stands in
// this window as the panel's own band is, cut to the shape of a stand's top,
// as large on a stand as on the panel unless the stand is wider than the
// band, when it is drawn smaller to fit. Each stand lays it on its top
// (IconScene's pedestal top), its lights as bright as the panel's are now
// (`level`, from `levels`, the panel's decoration), so they pulse together.
// It draws nothing itself.
Item {
    id: root

    visible: false
    // The panel's decoration and the viewer's colours.
    property string decoration: ""
    property var choices: ({})
    // The panel band's half width (pixels); the stands' Shape (a
    // PlatformGeometry pedestal kind) and pixels per unit of it.
    property real halfWidth: 30
    property string kind: "disc"
    property real standUnit: 20
    // The pictures' pixels per path pixel (the window's device pixel ratio).
    property real pictureScale: 1
    // The panel's decoration, whose lights' levels the stands' follow (it
    // has level(group)): a flat panel's PanelDecoration2D or a 3D panel's
    // PanelDecoration3D.
    property var levels: null
    readonly property LightFollower follower: LightFollower {
        decoration: root.entry && root.topOutline ? root.levels : null
    }

    readonly property var entry: decoration.length ? DecorationCatalogue.decoration(decoration) : null
    // The top's outline in the shape's units, as the stand painter draws it
    // (sixteen steps round); none for a top that is not flat.
    readonly property var topOutline: entry ? PlatformGeometry.pedestalTopOutline(kind, 16) : null
    readonly property real standReach: PlatformGeometry.pedestalShapeReach(kind)
    // The stand's reach on the piece: as on the panel, or smaller to stay
    // inside the band (at its narrower side).
    readonly property real bandHalf: {
        const contour = (entry || ({})).contour || ({})
        const base = function(side) {
            const value = Number((side || ({})).base)
            return isFinite(value) ? Math.max(0.2, Math.min(3, value)) : 1
        }
        return halfWidth * Math.min(base(contour.outer), base(contour.inner))
    }
    readonly property real reachPixels: Math.max(1, standUnit * standReach)
    readonly property real fit: Math.min(1, 0.9 * bandHalf / reachPixels)
    // The piece's pixels per unit of the stands' shape.
    readonly property real patternUnit: standUnit * fit
    readonly property real pieceLength: Math.max(2 * reachPixels * fit, 2 * halfWidth)
    // Lit and cut, ready to be laid on a stand's top.
    readonly property bool ready: topOutline !== null && baker.frames > 0 && baker.error.length === 0
        && baker.bounds.width > 0 && bakedKind === kind
    // The Shape its pictures were last cut for: a new Shape's stands wait
    // for their own.
    property string bakedKind: ""
    Connections {
        target: baker
        function onBaked() { root.bakedKind = root.kind }
    }
    // The body's own picture and colours, for the stands' sides.
    readonly property var finish: entry ? DecorationScene.standFinish(decoration, choices) : null
    property alias baker: baker

    function level(group) {
        return levels && levels.level ? levels.level(group) : 1
    }

    DecorationBaker {
        id: baker
        directory: Qt.resolvedUrl("..")
        decoration: root.entry && root.topOutline ? root.decoration : ""
        // Along x, its outer side toward the viewer (+y, down the picture);
        // y down as on a flat panel, the stand's own y up the top.
        path: root.entry && root.topOutline
            ? ({ points: [{ x: -root.pieceLength / 2, y: 0 }, { x: root.pieceLength / 2, y: 0 }],
                 closed: false, outward: { x: 0, y: 1 } }) : null
        halfWidth: root.halfWidth
        iconPlaces: []
        choices: root.choices
        animated: false
        ends: 1.5
        // Drawn larger on a stand wider than the band: made as much finer.
        scale: root.pictureScale / Math.max(0.25, root.fit)
        finer: true
        // Cut to the top's outline, in the piece's pixels (the stand's y up
        // is the picture's up).
        outline: (root.topOutline || []).map(function(ring) {
            return ring.map(function(point) {
                return { x: point[0] * root.patternUnit, y: -point[1] * root.patternUnit }
            })
        })
    }
}
