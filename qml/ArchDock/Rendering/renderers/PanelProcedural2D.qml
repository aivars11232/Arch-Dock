import QtQuick
import ArchDock.Rendering 1.0

// The dependency-free fallback surface. Original vector material maps are
// painted on the existing track, including the software scene-graph backend
// where ShaderEffect is unavailable. Geometry and rotation stay shared.
Item {
    id: root

    property string layout: "horizontal"
    property var geometry: ({
        width: 0,
        height: 0,
        iconSize: 40,
        padding: 0,
        radius: 40,
        layout: "horizontal"
    })
    property real layoutAngle: 0
    // The configured angle without the scene's turn. A turning free panel is
    // drawn in a square centred on its path (LayoutEngine.rotationEnvelope),
    // so the path is painted at its resting angle and the turn rotates the
    // painting as a whole: the threaded canvas would otherwise show each turn
    // after the icons had already moved.
    property real restingAngle: layoutAngle
    readonly property bool turnsAsDrawn:
        Boolean(geometry && geometry.rotationEnvelope === true)
    readonly property real drawnAngle: turnsAsDrawn ? restingAngle : layoutAngle
    readonly property real canvasTurn: turnsAsDrawn ? layoutAngle - restingAngle : 0
    property int polygonSides: 6
    property string appearance: "glass"
    // Lightning's bolts are drawn on a clear band; this much of the dark
    // storm shows behind them (the Lightning background setting).
    property real lightningBackground: 0
    // An energy look's own light (its Lightning, Plasma, Neon, Lime or
    // Circuit glow): 1 as the look is drawn, 0 none, 2 twice as much; and how
    // fast it moves.
    property real glowIntensity: 1
    property real lookMotionSpeed: 1
    readonly property real lookGlow: LayoutEngine.lookGlow(surfaceStyle, glowIntensity)
    // How far the look's halo shines past the panel's box, where its picture
    // gets as much room: it was cut off straight there. A bar's band has none.
    // Whole pixels of the screen, as the picture's repeats are laid in them.
    readonly property real haloRoom: {
        if (Number(geometry.bandWidth || 0) > 0 || !surfacePath.points.length) return 0
        let inset = Infinity
        for (const point of surfacePath.points)
            inset = Math.min(inset, point.x, point.y, width - point.x, height - point.y)
        return Math.ceil(LayoutEngine.haloPast(surfaceStyle, lookGlow, inset) * canvas.ratio) / canvas.ratio
    }
    readonly property real motionPace: Math.max(0.1, Math.min(3, lookMotionSpeed))
    property string customColor: ""
    property real panelOpacity: 0.9
    property real sparkleIntensity: 0
    property bool reducedMotion: false
    property bool sceneConcealed: false

    // The presentation track. A procedural surface has no declared parts to
    // slide or split, so it takes the whole-surface track: a collapse squeezes
    // the drawn shape onto its handle along the collapse axis, other
    // mechanisms clip and fade it. PanelMotionController has already decided
    // the geometry; this only applies it.
    property var motionTracks: null

    readonly property var surfaceMotionTrack: {
        const source = motionTracks && typeof motionTracks === "object"
            ? motionTracks : null
        const track = source ? source["surface"] : null
        return track && typeof track === "object" ? track : null
    }
    readonly property real motionOpacity: {
        const value = Number(surfaceMotionTrack
                             && surfaceMotionTrack.opacity !== undefined
                             ? surfaceMotionTrack.opacity : 1)
        return isFinite(value) ? Math.max(0, Math.min(1, value)) : 1
    }
    readonly property var motionClipRect: {
        const clip = surfaceMotionTrack && surfaceMotionTrack.clip
                && typeof surfaceMotionTrack.clip === "object"
            ? surfaceMotionTrack.clip : null
        function number(value, fallback) {
            const candidate = Number(value)
            return isFinite(candidate) ? candidate : fallback
        }
        if (!clip)
            return Qt.rect(0, 0, Math.max(0, width), Math.max(0, height))
        return Qt.rect(
            Math.max(0, number(clip.x, 0)),
            Math.max(0, number(clip.y, 0)),
            Math.max(0, number(clip.width, width)),
            Math.max(0, number(clip.height, height)))
    }
    readonly property bool motionClipActive:
        motionClipRect.width < width - 0.0001
        || motionClipRect.height < height - 0.0001
        || motionClipRect.x > 0.0001 || motionClipRect.y > 0.0001
    function motionNumber(key, fallback) {
        const value = Number(surfaceMotionTrack && surfaceMotionTrack[key] !== undefined
                             ? surfaceMotionTrack[key] : fallback)
        return isFinite(value) ? value : fallback
    }

    readonly property bool rendererReady: width > 0 && height > 0
    readonly property var surfacePath: geometry.bandToEnds === true ? edgeBandPath
        : LayoutEngine.surface(layout, geometry, drawnAngle, polygonSides)
    // On a Plasma-held edge panel the band is the panel itself: its line runs
    // from one end of the box to the other, between the middles of its round
    // ends, and every pass of the look follows it.
    readonly property var edgeBandPath: {
        const radius = Number(geometry.bandWidth || 0) / 2
        const vertical = layout === "vertical"
        const extent = vertical ? height : width
        const points = []
        for (let index = 0; index < 72; ++index) {
            const at = radius + Math.max(0, extent - 2 * radius) * index / 71
            points.push(vertical ? { x: width / 2, y: at } : { x: at, y: height / 2 })
        }
        return { points: points, closed: false }
    }
    // A band that runs down the screen (a left or right edge panel or bar) is
    // drawn in its own frame, the one paintWrappedMaterial turns a material
    // into: a bottom band turned a quarter clockwise, its top edge on the
    // right.
    readonly property bool bandRunsDown: Number(geometry.bandWidth || 0) > 0 && layout === "vertical"
    // The look's band, as wide as a bar holding widgets asks (bandWidth) so
    // that they stand inside it.
    readonly property var surfaceStyle: {
        const style = LayoutEngine.themeStyle(appearance, customColor, Number(geometry.iconSize || 40))
        const band = Number(geometry.bandWidth || 0)
        return band > 0 ? Object.assign({}, style, { lineWidth: band }) : style
    }
    // A clear-ground look (lightning, aurora) in its chosen palette.
    property string lookPalette: ""
    // The picture of the "picture" look, Arch Dock's copy of it.
    property string picture: ""
    // The picture's relief: how far it stands out (0 flat, 1 tallest) and
    // whether its light or its dark parts do.
    property real pictureDepth: 0.8
    property bool pictureRaisesDark: false
    // The depth map's regulators: the brightness that is half height, how
    // steeply the height climbs through it, and how far apart the pixels
    // compared lie (a blur of the map).
    property real pictureLevel: 0.38
    property real pictureContrast: 0.35
    property real pictureSmoothing: 0
    // Along a bar: how deep the relief of its pattern is, and how far in from
    // its side its body is round, each 0 (flat, as it is drawn) to 1.
    property real paperRelief: 0
    property real paperThickness: 0
    readonly property var paperDepth: LayoutEngine.depthOfLook(appearance)
    // The band in the canvas, its round ends too: where it is laid.
    readonly property rect paperBand: {
        const points = surfacePath.points, across = Number(geometry.bandWidth || 0)
        if (!(across > 0) || surfacePath.closed || points.length < 2) return Qt.rect(0, 0, 0, 0)
        const first = points[0], last = points[points.length - 1], down = bandRunsDown
        const half = across / 2, extent = down ? height : width
        const from = Math.max(0, Math.min(down ? first.y : first.x, down ? last.y : last.x) - half)
        const to = Math.min(extent, Math.max(down ? first.y : first.x, down ? last.y : last.x) + half)
        return down ? Qt.rect(first.x - half, from, across, to - from) : Qt.rect(from, first.y - half, to - from, across)
    }
    // One repeat of the picture across the band: twice as tall as the band
    // is wide, at the picture's own proportions.
    readonly property int tileHeight: Math.max(48, Math.round(surfaceStyle.lineWidth * 2))
    readonly property int tileWidth: pictureSize.implicitHeight > 0
        ? Math.max(1, Math.round(tileHeight * pictureSize.implicitWidth / pictureSize.implicitHeight)) : 1
    // That repeat shaded for its relief (pixels the canvas can draw), made
    // once per picture and setting in a small software canvas: the panel's
    // own canvas draws on the graphics card and cannot read its pixels back.
    property var shadedData: null
    readonly property bool reliefWanted: surfaceStyle.picture && pictureDepth > 0.001
        && String(materialSource).length > 0
    onReliefWantedChanged: embossTile.refresh()
    onMaterialSourceChanged: embossTile.refresh()
    onPictureDepthChanged: embossTile.refresh()
    onPictureRaisesDarkChanged: embossTile.refresh()
    onPictureLevelChanged: embossTile.refresh()
    onPictureContrastChanged: embossTile.refresh()
    onPictureSmoothingChanged: embossTile.refresh()
    onTileWidthChanged: embossTile.refresh()
    onTileHeightChanged: embossTile.refresh()
    onShadedDataChanged: canvas.requestPaint()
    readonly property url materialSource: surfaceStyle.picture ? picture
        : Qt.resolvedUrl("../materials/" + LayoutEngine.lookTexture(surfaceStyle.material, lookPalette) + ".png")
    readonly property bool materialReady: canvas.materialLoaded
    readonly property bool materialAnimationActive: visible && !sceneConcealed
        && !reducedMotion && surfaceStyle.animated && motionOpacity > 0 && panelOpacity > 0
    property real energyPhase: 0

    // The material wraps along the track the way a label wraps round a tin:
    // each piece of the path is painted in its own frame, the texture turned
    // to the path's direction there, its height the track's width and its
    // phase the distance travelled along the path, so it runs on from piece
    // to piece. It runs once along the whole track: repeated every track
    // width, its picture showed as sections along the panel instead of one
    // continuous colour. A closed track carries it
    // round its first half and back, mirrored, round its second, so the two
    // ends meet without a seam.
    function paintWrappedMaterial(context) {
        const points = surfacePath.points
        const count = points.length
        if (count < 2) return
        const closed = surfacePath.closed === true
        const last = closed ? count : count - 1
        const lengths = [0]
        for (let i = 1; i <= last; ++i) {
            const a = points[i - 1], b = points[i % count]
            lengths.push(lengths[i - 1] + Math.hypot(b.x - a.x, b.y - a.y))
        }
        const total = lengths[last]
        const width = surfaceStyle.lineWidth
        if (!(total > 0) || !(width > 0)) return
        const texture = 512
        // A bar's band, as deep as the bar, is a capsule along a straight
        // line: its round ends carry the material as its middle does, the
        // picture laid once over the whole capsule.
        const first = points[0], end = points[count - 1]
        const straight = !closed && points.every(point =>
            Math.abs((end.x - first.x) * (point.y - first.y) - (end.y - first.y) * (point.x - first.x))
                <= 0.5 * Math.max(1, total))
        if (straight && Number(geometry.bandWidth || 0) > 0) {
            // The capsule's round ends lie inside this box whatever the
            // band's depth: the line runs between the icons' centres, and a
            // band deeper than the room before the first icon would reach
            // past the box and be cut flat. Its ends are moved in as far as
            // the half band they add, and meet in the middle on a box too
            // short for both.
            const radius = width / 2
            const along = Math.abs(end.x - first.x) >= Math.abs(end.y - first.y) ? "x" : "y"
            const extent = along === "x" ? root.width : root.height
            const start = { x: first.x, y: first.y }, finish = { x: end.x, y: end.y }
            start[along] = Math.max(start[along], radius)
            finish[along] = Math.min(finish[along], extent - radius)
            if (finish[along] < start[along])
                start[along] = finish[along] = extent / 2
            const span = Math.hypot(finish.x - start.x, finish.y - start.y)
            context.save()
            context.translate(start.x, start.y)
            context.rotate(Math.atan2(finish.y - start.y, finish.x - start.x))
            // The capsule's outline is fixed as it is drawn; the picture
            // follows the scale the fill is made with, so it is stretched over
            // the capsule while the round ends stay round.
            context.beginPath()
            context.moveTo(0, -radius)
            context.lineTo(span, -radius)
            context.arc(span, 0, radius, -Math.PI / 2, Math.PI / 2, false)
            context.lineTo(0, radius)
            context.arc(0, 0, radius, Math.PI / 2, Math.PI * 3 / 2, false)
            context.closePath()
            context.translate(-radius, -radius)
            context.scale((span + width) / texture, width / texture)
            context.fillStyle = context.createPattern(String(materialSource), "repeat")
            context.fill()
            context.restore()
            // Saving and restoring keeps no path: the passes after this one
            // stroke the band's own line, not the capsule's outline.
            trace(context)
            return
        }
        // Distances added up another way differ by less than this.
        const hair = 0.001
        const half = closed ? total / 2 : total
        const bends = []
        for (let i = 0; i < count; ++i)
            bends.push(closed || (i > 0 && i < count - 1)
                ? bend(points[(i + count - 1) % count], points[i], points[(i + 1) % count]) : 0)
        const curve = Math.max(0, ...bends.map(turn => Math.abs(turn)).filter(turn => turn < corner))
        // Pieces overlap so far that no gap shows between them on the outer
        // side of a bend, and no farther: a longer overlap sticks out past
        // the bend as a small tooth. The run keeps `margin` texels inside the
        // picture, at least as many as the overlap takes, so what is laid
        // never wraps round to the picture's other edge.
        const lap = Math.max(0.75, width / 2 * Math.tan(curve / 2))
        const margin = Math.max(2, texture * lap / (half + 2 * lap))
        const scaleX = half / (texture - margin * 2)
        const scaleY = width / texture
        const overlap = lap / scaleX
        const pattern = context.createPattern(String(materialSource), "repeat")
        // One stretch of the path [from, to] of the piece that starts at
        // `start`: the texture runs on with the distance travelled, or back
        // from the far end when mirrored.
        // `turnedIn` and `turnsOut` are the corners it runs between, 0 where
        // there is none: it is cut along the middle of a corner on its inner
        // side, as a picture frame is.
        function paintStretch(a, angle, start, from, to, mirrored, turnedIn, turnsOut) {
            if (!(to - from > hair)) return
            context.save()
            context.translate(a.x, a.y)
            context.rotate(angle)
            const mitred = turnedIn !== 0 || turnsOut !== 0
            if (mitred) {
                const near = from - start - 0.5, far = to - start + 0.5, middle = (near + far) / 2
                const cut = function(turn, side) {
                    return turn * side > 0 ? width / 2 * Math.tan(Math.min(2.8, Math.abs(turn)) / 2) : 0
                }
                context.beginPath()
                context.moveTo(near, 0)
                context.lineTo(Math.min(middle, near + cut(turnedIn, -1)), -width / 2)
                context.lineTo(Math.max(middle, far - cut(turnsOut, -1)), -width / 2)
                context.lineTo(far, 0)
                context.lineTo(Math.max(middle, far - cut(turnsOut, 1)), width / 2)
                context.lineTo(Math.min(middle, near + cut(turnedIn, 1)), width / 2)
                context.closePath()
            }
            context.translate(mirrored ? total - start + margin * scaleX : -start - margin * scaleX,
                              -width / 2)
            context.scale(mirrored ? -scaleX : scaleX, scaleY)
            context.fillStyle = pattern
            const near = (mirrored ? total - to : from) / scaleX + margin - overlap
            if (mitred)
                context.fill()
            else
                context.fillRect(near, 0, (to - from) / scaleX + overlap * 2, texture)
            context.restore()
        }
        // No straight piece reaches the outer round of a corner or of an open
        // line's ends. Near an end of the picture the texture taken there is
        // moved inside it.
        function placeTexture(point, angle, at, reach) {
            const mirrored = at > half
            const room = margin + reach / scaleX
            const texel = Math.max(room, Math.min(texture - room, (mirrored ? total - at : at) / scaleX + margin))
            context.translate(point.x, point.y)
            context.rotate(angle)
            context.scale(mirrored ? -scaleX : scaleX, scaleY)
            context.translate(-texel, -texture / 2)
            context.fillStyle = pattern
            return texel
        }
        // At an end the texture runs straight on.
        function paintEnd(point, angle, at) {
            context.save()
            context.save()
            context.translate(point.x, point.y)
            context.rotate(angle)
            context.beginPath()
            context.arc(0, 0, width / 2, (at > 0 ? -0.5 : 0.5) * Math.PI, (at > 0 ? 0.5 : 1.5) * Math.PI, false)
            context.closePath()
            context.restore()
            placeTexture(point, angle, at, width / 2)
            context.fill()
            context.restore()
        }
        // Round a corner it turns with the line, in steps as fine as a ring's
        // pieces.
        function paintCorner(point, angle, at, turn) {
            const steps = Math.ceil(Math.abs(turn) * 36 / Math.PI)
            const reach = width / 2 * Math.tan(Math.abs(turn) / steps / 2) + 0.5
            for (let step = 0; step < steps; ++step) {
                context.save()
                const texel = placeTexture(point, angle + turn * (step + 0.5) / steps, at, reach)
                context.fillRect(texel - reach / scaleX, turn > 0 ? 0 : texture / 2, 2 * reach / scaleX, texture / 2)
                context.restore()
            }
        }
        if (!closed) {
            const before = points[count - 2]
            paintEnd(first, Math.atan2(points[1].y - first.y, points[1].x - first.x), 0)
            paintEnd(end, Math.atan2(end.y - before.y, end.x - before.x), total)
        }
        for (let i = 1; i <= last; ++i) {
            const turn = bends[i % count], a = points[i - 1], b = points[i % count]
            if (Math.abs(turn) >= corner)
                paintCorner(b, Math.atan2(b.y - a.y, b.x - a.x), lengths[i], turn)
        }
        function mitre(index) {
            return Math.abs(bends[index]) >= corner ? bends[index] : 0
        }
        for (let i = 1; i <= last; ++i) {
            const a = points[i - 1], b = points[i % count]
            const start = lengths[i - 1], end = lengths[i]
            if (!(end > start)) continue
            const angle = Math.atan2(b.y - a.y, b.x - a.x)
            const turnedIn = mitre(i - 1), turnsOut = mitre(i % count)
            paintStretch(a, angle, start, start, Math.min(end, half), false, turnedIn, end <= half + hair ? turnsOut : 0)
            if (closed)
                paintStretch(a, angle, start, Math.max(start, half), end, true, start >= half - hair ? turnedIn : 0, turnsOut)
        }
        // As above: the passes after this one stroke the line.
        trace(context)
    }

    // How far a line turns at a point, in radians, clockwise above 0, and from
    // where on a turn is a corner (a square's, a star's) and no part of a
    // curve.
    readonly property real corner: 0.35
    function bend(before, at, after) {
        const x = at.x - before.x, y = at.y - before.y, toX = after.x - at.x, toY = after.y - at.y
        return Math.atan2(x * toY - y * toX, x * toX + y * toY)
    }

    // A picture fills the panel's own shape once, scaled to cover the whole
    // of it, rather than running along the track as a texture does. The band
    // is drawn first without its glow, the picture only where the band is,
    // then the glow behind both, so no picture shows in the glow.
    function paintPicture(context) {
        context.shadowBlur = 0
        context.shadowColor = "transparent"
        trace(context)
        context.stroke()
        const points = surfacePath.points
        const half = surfaceStyle.lineWidth / 2
        let left = Infinity, top = Infinity, right = -Infinity, bottom = -Infinity
        for (let i = 0; i < points.length; ++i) {
            left = Math.min(left, points[i].x)
            right = Math.max(right, points[i].x)
            top = Math.min(top, points[i].y)
            bottom = Math.max(bottom, points[i].y)
        }
        const width = right - left + half * 2
        const height = bottom - top + half * 2
        const pictureWidth = pictureSize.implicitWidth
        const pictureHeight = pictureSize.implicitHeight
        // Water and lava are laid at their natural size: the band shows a
        // strip of the real surface, never a whole repeat squeezed into it.
        const natural = surfaceStyle.ownColours
        const repeatWidth = natural ? 512 : tileWidth
        const repeatHeight = natural ? 512 : tileHeight
        if (canvas.materialLoaded && width > 0 && height > 0 && (natural || (pictureWidth > 0 && pictureHeight > 0))) {
            // The picture at its own proportions, repeated across the shape
            // as the 3D band repeats it along, so a texture keeps its grain
            // whatever the panel's size: each repeat twice as tall as the
            // band is wide, the band showing the middle of it; in relief,
            // the repeat already shaded for it.
            const shaded = reliefWanted ? shadedData : null
            // Down a side band the repeats run along it: laid in the band's
            // own frame, turned a quarter (a point (u, v) there lands at the
            // screen's (-v, u)).
            const turned = bandRunsDown
            const x0 = turned ? top - half : left - half
            const y0 = turned ? -(right + half) : top - half
            const along = turned ? height : width, across = turned ? width : height
            context.save()
            if (turned)
                context.rotate(Math.PI / 2)
            context.globalCompositeOperation = "source-atop"
            // Laid in whole pixels of the screen, each repeat to where the
            // next one begins: a pixel shared by two lets the band's own
            // colour through, a line across it. A shaded repeat has the
            // screen's own pixels and is copied as it is.
            const ratio = embossTile.ratio, copied = shaded !== null && embossTile.shrink === 1
            const oneLong = copied ? shaded.width : Math.max(1, Math.round(repeatWidth * ratio))
            const oneHigh = copied ? shaded.height : Math.max(1, Math.round(repeatHeight * ratio))
            context.scale(1 / ratio, 1 / ratio)
            for (let y = Math.floor((y0 - repeatHeight / 2) * ratio); y < (y0 + across) * ratio; y += oneHigh)
                for (let x = Math.floor(x0 * ratio); x < (x0 + along) * ratio; x += oneLong)
                    if (copied)
                        context.drawImage(shaded, x, y)
                    else
                        context.drawImage(shaded !== null ? shaded : String(materialSource), x, y, oneLong, oneHigh)
            context.restore()
        }
        // None round a band, which fills its panel's depth (as in onPaint).
        if (lookGlow > 0 && !(Number(geometry.bandWidth || 0) > 0)) {
            context.save()
            context.globalCompositeOperation = "destination-over"
            context.shadowColor = surfaceStyle.shadow
            context.shadowBlur = surfaceStyle.blur * lookGlow
            trace(context)
            context.stroke()
            context.restore()
        }
    }

    // The picture's relief on a flat panel, shaded into one repeat of it
    // the way normal maps are made from height maps (GIMP's normal map
    // filter and its descendants): its
    // brightness is its height, a Sobel filter over the heights around
    // each pixel (farther apart the more smoothing) gives its slope, and
    // normalize(-dx, -dy, 1 / strength) its surface normal, lit here by a
    // light from the top left and the viewer's own reflection, so a
    // stone's upper edge is lit and its lower edge shadowed. Relief depth
    // is the strength; with the dark parts raised the map is turned round.
    // A level stretch keeps its colour. `perPixel`: how many of the canvas's
    // pixels one of the panel's takes, so that a slope is as bright on any
    // screen.
    function shadeHeights(context, w, h, perPixel) {
        if (w < 3 || h < 3)
            return null
        const data = context.getImageData(0, 0, w, h)
        const pixels = data.data
        // The height each pixel's brightness stands for: half height at
        // Relief level, the climb as steep as Relief contrast says.
        const heights = new Float32Array(w * h)
        const span = Math.max(0.02, 1 - pictureContrast)
        const low = pictureLevel - span / 2
        const flip = pictureRaisesDark ? -1 : 1
        for (let i = 0, p = 0; i < heights.length; ++i, p += 4) {
            let t = ((pixels[p] * 0.299 + pixels[p + 1] * 0.587 + pixels[p + 2] * 0.114) / 255 - low) / span
            t = Math.max(0, Math.min(1, t))
            heights[i] = flip * t * t * (3 - 2 * t)
        }
        const reach = Math.max(1, Math.round((1 + pictureSmoothing * 3) * perPixel))
        // The Sobel filter's sum is 8 heights wide over 2 * reach pixels.
        const scale = (3 + pictureDepth * 45) * perPixel / (8 * reach)
        // The light, from the top left and above; the half-way vector
        // between it and the viewer for the shine.
        const lx = -0.55, ly = -0.55, lz = 0.63
        const hl = Math.hypot(lx, ly, lz + 1)
        const hx = lx / hl, hy = ly / hl, hz = (lz + 1) / hl
        const ambient = 0.3, diffuse = 0.8, shine = 0.45
        // What a level stretch gets, so that it keeps its colour.
        const level = ambient + diffuse * lz + shine * Math.pow(hz, 24)
        for (let row = 0; row < h; ++row) {
            const up = Math.max(0, row - reach) * w, mid = row * w, down = Math.min(h - 1, row + reach) * w
            for (let col = 0; col < w; ++col) {
                const i = mid + col, p = i * 4
                if (pixels[p + 3] === 0)
                    continue
                const left = Math.max(0, col - reach), right = Math.min(w - 1, col + reach)
                // Sobel: the derivative across, smoothed along (1, 2, 1).
                const sx = (heights[up + right] + 2 * heights[mid + right] + heights[down + right]
                            - heights[up + left] - 2 * heights[mid + left] - heights[down + left]) * scale
                const sy = (heights[down + left] + 2 * heights[down + col] + heights[down + right]
                            - heights[up + left] - 2 * heights[up + col] - heights[up + right]) * scale
                const length = Math.hypot(sx, sy, 1)
                const nx = -sx / length, ny = -sy / length, nz = 1 / length
                const lit = Math.max(0, nx * lx + ny * ly + nz * lz)
                const glint = Math.pow(Math.max(0, nx * hx + ny * hy + nz * hz), 24)
                const shade = (ambient + diffuse * lit + shine * glint) / level
                pixels[p] = Math.max(0, Math.min(255, pixels[p] * shade))
                pixels[p + 1] = Math.max(0, Math.min(255, pixels[p + 1] * shade))
                pixels[p + 2] = Math.max(0, Math.min(255, pixels[p + 2] * shade))
            }
        }
        return data
    }

    // The track as the moving light runs along it, back to its first point
    // where it is closed: each point with its share of the way round (`at`).
    // The sides of a square, a star or another shape of few pieces are cut
    // into short stretches, as many round the track as a ring has, so that
    // the light slides along them.
    function lightTrack() {
        const points = surfacePath.points
        const count = points.length
        if (count < 2) return []
        const last = surfacePath.closed ? count : count - 1
        const stretches = Math.max(1, Math.round(72 / last))
        const track = [{ x: points[0].x, y: points[0].y, at: 0 }]
        for (let i = 1; i <= last; ++i) {
            const a = points[i - 1], b = points[i % count]
            for (let stretch = 1; stretch <= stretches; ++stretch) {
                const part = stretch / stretches
                track.push({ x: a.x + (b.x - a.x) * part, y: a.y + (b.y - a.y) * part,
                             at: (i - 1 + part) / count })
            }
        }
        return track
    }

    // The light sliding along a flowing look on a flat panel: the river's
    // three pale gleams, or the magma's two broad hot streaks adding their
    // light to the crust. Each is a soft stretch of light that laps the
    // band a whole number of times per round of the phase, so nothing
    // jumps when the phase wraps.
    //
    // A gleam is brightest along its middle, as if the track were rubbed with
    // a round brush, one stroke a piece: `strokes` is how many of them lie
    // over each other so far from the middle. Drawn so, every stroke's round
    // end showed. All gleams together are drawn in passes instead, the widest
    // first, each pass in place of what it covers.
    function paintFlowingLight(context, track) {
        const lava = surfaceStyle.lava
        const pieces = track.length - 1
        if (pieces < 1) return
        const width = surfaceStyle.lineWidth
        let length = 0
        for (let i = 1; i <= pieces; ++i)
            length += Math.hypot(track[i].x - track[i - 1].x, track[i].y - track[i - 1].y)
        const piece = Math.max(0.5, length / pieces)
        const gleams = []
        for (let band = 0; band < (lava ? 2 : 3); ++band) {
            const spread = lava ? 0.2 + band * 0.08 : 0.09 + band * 0.03
            const peak = lava ? 0.3 - band * 0.08 : 0.28 - band * 0.05
            const light = []
            for (let i = 0; i <= pieces; ++i) {
                let place = (track[i].at - (energyPhase * (band + 1) + band * 0.37)) % 1
                if (place < 0) place += 1
                const near = Math.min(place, 1 - place) / spread
                light.push(Math.exp(-near * near) * peak)
            }
            gleams.push({ reach: Math.max(1, width * (lava ? 0.8 - band * 0.25 : 0.5 - band * 0.12)) / 2, light: light })
        }
        const reaches = []
        for (const gleam of gleams)
            for (const share of [1, 0.85, 0.5])
                reaches.push(gleam.reach * share)
        reaches.sort((a, b) => b - a)
        context.globalCompositeOperation = "copy"
        context.lineCap = "round"
        context.lineJoin = "round"
        for (let pass = 0; pass < reaches.length; ++pass) {
            const across = (reaches[pass] + (pass + 1 < reaches.length ? reaches[pass + 1] : 0)) / 2
            const strokes = gleams.map(gleam => gleam.reach < reaches[pass] ? 0
                : 1 + 2 * Math.sqrt(Math.max(0, gleam.reach * gleam.reach - across * across)) / piece)
            const bright = []
            for (let i = 0; i <= pieces; ++i) {
                let sum = 0, dark = 1
                for (let band = 0; band < gleams.length; ++band) {
                    sum += gleams[band].light[i] * strokes[band]
                    dark *= Math.pow(1 - gleams[band].light[i], strokes[band])
                }
                bright.push(lava ? sum : 1 - dark)
            }
            context.lineWidth = reaches[pass] * 2
            // A few pieces at a stroke, its colour running from end to end.
            for (let from = 0, to = 0; from < pieces; from = to) {
                to = Math.min(pieces, from + 6)
                let brightest = 0
                for (let i = from; i <= to; ++i) brightest = Math.max(brightest, bright[i])
                if (brightest < 0.01) continue
                const a = track[from], b = track[to]
                const along = context.createLinearGradient(a.x, a.y, b.x, b.y)
                context.beginPath()
                context.moveTo(a.x, a.y)
                for (let i = from; i <= to; ++i) {
                    along.addColorStop((i - from) / (to - from), flowingColour(lava, bright[i]))
                    if (i > from) context.lineTo(track[i].x, track[i].y)
                }
                context.strokeStyle = along
                context.stroke()
            }
        }
        context.globalCompositeOperation = "source-over"
    }

    // Lava brighter than its own colour turns yellow, then white.
    function flowingColour(lava, bright) {
        const hot = Math.max(1, bright)
        return lava ? Qt.rgba(1, Math.min(1, 170 / 255 * hot), Math.min(1, 60 / 255 * hot), Math.min(1, bright))
                    : Qt.rgba(220 / 255, 240 / 255, 1, bright)
    }

    // The picture's own size, for fitting it.
    Image {
        id: pictureSize
        visible: false
        asynchronous: true
        source: root.surfaceStyle.picture ? root.picture : ""
        onStatusChanged: if (status === Image.Ready) { canvas.requestPaint(); embossTile.refresh() }
    }


    function trace(context) {
        context.beginPath()
        const points = surfacePath.points
        context.moveTo(points[0].x, points[0].y)
        for (let i = 1; i < points.length; ++i)
            context.lineTo(points[i].x, points[i].y)
        if (surfacePath.closed) context.closePath()
    }

    Timer {
        interval: Math.round(125 / root.motionPace)
        repeat: true
        // Not while the energy canvas has nothing to draw: Aurora's light is
        // all in its curtains, and a look whose own glow is 0 has no wave.
        running: root.materialAnimationActive && !root.surfaceStyle.flicker
            && !root.surfaceStyle.clearGround && root.lookGlow > 0
        onTriggered: {
            root.energyPhase = (root.energyPhase + 0.025) % 1
            energy.requestPaint()
        }
    }
    // Lightning: at random moments a bolt strikes
    // along part of the panel and dies away in a fifth of a second; between
    // strikes it flickers faintly. Each strike has its own shape (its seed),
    // kept while it fades.
    property real lightningFlash: 0
    property int lightningSeed: 1
    onLightningFlashChanged: if (root.surfaceStyle.flicker) energy.requestPaint()
    Timer {
        interval: 120
        repeat: true
        running: root.materialAnimationActive && root.surfaceStyle.flicker === true && root.lookGlow > 0
        onTriggered: {
            interval = Math.round((60 + Math.random() * 520) / root.motionPace)
            if (Math.random() < 0.28) {
                root.lightningSeed = 1 + Math.floor(Math.random() * 2147483646)
                lightningFade.stop()
                root.lightningFlash = 0.75 + Math.random() * 0.25
                lightningFade.start()
            } else if (!lightningFade.running) {
                root.lightningFlash = Math.random() * 0.25
            }
        }
        onRunningChanged: if (!running) { lightningFade.stop(); root.lightningFlash = 0 }
    }
    NumberAnimation {
        id: lightningFade
        target: root
        property: "lightningFlash"
        to: 0
        duration: Math.round(200 / Math.sqrt(root.motionPace))
        easing.type: Easing.OutQuad
    }
    // A bolt along `span` points of the track from `start`: the track's own
    // line, pushed across it by a jagged amount at every point.
    function paintLightning(context, points) {
        const flash = Math.min(1, root.lightningFlash * root.lookGlow)
        if (flash <= 0.01 || points.length < 3) return
        let seed = root.lightningSeed
        const random = function() {
            seed = (seed * 48271) % 2147483647
            return seed / 2147483647
        }
        const count = points.length
        const span = Math.max(3, Math.round(count * (0.2 + 0.35 * random())))
        const start = Math.floor(random() * count)
        const across = root.surfaceStyle.lineWidth * 0.45
        const path = []
        for (let k = 0; k <= span; ++k) {
            const at = start + k
            if (!root.surfacePath.closed && at >= count) break
            const point = points[at % count], before = points[(at - 1 + count) % count]
            const after = points[(at + 1) % count]
            const dx = after.x - before.x, dy = after.y - before.y
            const length = Math.hypot(dx, dy) || 1
            const offset = (random() - 0.5) * 2 * across * Math.sin(Math.PI * k / span)
            path.push({ x: point.x - dy / length * offset, y: point.y + dx / length * offset })
        }
        context.lineCap = "round"
        context.lineJoin = "round"
        context.shadowColor = "rgba(125, 140, 255, 0.9)"
        context.shadowBlur = 14 * root.lookGlow
        for (const pass of [{ width: 4.5, alpha: 0.32 }, { width: 1.6, alpha: 1 }]) {
            context.lineWidth = pass.width
            context.strokeStyle = "rgba(228, 234, 255," + (pass.alpha * flash) + ")"
            context.beginPath()
            context.moveTo(path[0].x, path[0].y)
            for (let k = 1; k < path.length; ++k) context.lineTo(path[k].x, path[k].y)
            context.stroke()
        }
    }

    width: Number(geometry.width || 0)
    height: Number(geometry.height || 0)

    Item {
        id: motionClipper

        x: root.motionClipRect.x
        y: root.motionClipRect.y
        width: root.motionClipRect.width
        height: root.motionClipRect.height
        clip: root.motionClipActive

    Canvas {
        id: canvas
        objectName: "procedural-surface-canvas"
        property bool materialLoaded: false
        // The screen's own pixels to one of the panel's. Canvas does not paint
        // anew when they change.
        readonly property real ratio: Window.window ? Window.window.devicePixelRatio : Screen.devicePixelRatio
        onRatioChanged: {
            requestPaint()
            if (root.surfaceStyle.animated) energy.requestPaint()
        }

        function loadMaterial() {
            if (!String(root.materialSource).length) {
                materialLoaded = false
                requestPaint()
                return
            }
            if (!isImageLoaded(root.materialSource)) loadImage(root.materialSource)
            materialLoaded = isImageLoaded(root.materialSource)
            requestPaint()
        }
        onAvailableChanged: if (available) loadMaterial()
        Component.onCompleted: if (available) loadMaterial()
        onImageLoaded: {
            materialLoaded = isImageLoaded(root.materialSource)
            requestPaint()
        }

        x: -motionClipper.x - root.haloRoom
        y: -motionClipper.y - root.haloRoom
        width: root.width + 2 * root.haloRoom
        height: root.height + 2 * root.haloRoom
        opacity: Math.max(0, Math.min(1, root.panelOpacity))
            * root.motionOpacity * root.surfaceStyle.alpha
        rotation: root.canvasTurn
        // A collapse along an axis squeezes the drawn shape about its centre
        // onto the handle the controller keeps.
        transform: [
            Scale {
                origin.x: canvas.width / 2
                origin.y: canvas.height / 2
                xScale: Math.max(0, root.motionNumber("scaleX", 1))
                yScale: Math.max(0, root.motionNumber("scaleY", 1))
            },
            Translate {
                x: root.motionNumber("offsetX", 0)
                y: root.motionNumber("offsetY", 0)
            }
        ]
        // Cooperative can replay costly shadow painting on Plasma's GUI
        // thread. Keep the same image commands on Canvas's private worker.
        renderStrategy: Canvas.Threaded

        onPaint: {
            const context = getContext("2d")
            context.reset()
            context.translate(root.haloRoom, root.haloRoom)
            materialLoaded = isImageLoaded(root.materialSource)
            if (!root.rendererReady || root.surfacePath.points.length === 0
                    || !root.surfaceStyle.trackVisible)
                return

            context.lineWidth = root.surfaceStyle.lineWidth
            context.strokeStyle = root.surfaceStyle.stroke
            // A bar's band fills the bar's depth: a halo round it would only
            // be cut square at the bar's edges, so it has none.
            context.shadowColor = root.lookGlow > 0 && !(Number(root.geometry.bandWidth || 0) > 0)
                ? root.surfaceStyle.shadow : "transparent"
            context.shadowBlur = root.surfaceStyle.blur * root.lookGlow
            context.lineCap = "round"
            context.lineJoin = "round"
            if (root.surfaceStyle.depth > 0) {
                context.save()
                // The slab's depth below the band: to the left of one that
                // runs down the screen.
                if (root.bandRunsDown)
                    context.translate(-root.surfaceStyle.depth, 0)
                else
                    context.translate(0, root.surfaceStyle.depth)
                context.strokeStyle = root.appearance === "floating-glass"
                    ? "rgba(84,131,156,0.45)" : "#28343f"
                root.trace(context)
                context.stroke()
                context.restore()
            }
            if (root.surfaceStyle.picture || root.surfaceStyle.ownColours) {
                root.paintPicture(context)
                return
            }
            root.trace(context)
            if (root.surfaceStyle.clearGround) {
                // Lightning, aurora: their light as it is, neither tinted nor
                // edged, then their dark sky behind it as strong as chosen.
                // The light is clear in places: where two pieces of it
                // overlap one takes the other's place, as both would show as
                // a brighter stripe.
                context.shadowBlur = 0
                context.shadowColor = "transparent"
                if (materialLoaded) {
                    context.globalCompositeOperation = "copy"
                    root.paintWrappedMaterial(context)
                }
                context.globalCompositeOperation = "destination-over"
                context.strokeStyle = "rgba(" + root.surfaceStyle.skyColour + ", "
                    + Math.max(0, Math.min(1, root.lightningBackground)) + ")"
                context.stroke()
                context.globalCompositeOperation = "source-over"
                return
            }
            // Keep the cast shadow separate from the textured, tinted body.
            context.strokeStyle = root.surfaceStyle.stroke
            context.stroke()
            context.shadowBlur = 0
            context.shadowColor = "transparent"
            if (materialLoaded) {
                root.paintWrappedMaterial(context)
            } else {
                context.strokeStyle = root.surfaceStyle.stroke
                context.stroke()
            }
            // Multiply preserves the map's grain and facets under every tint.
            context.shadowBlur = 0
            context.shadowColor = "transparent"
            context.globalCompositeOperation = "qt-multiply"
            context.strokeStyle = root.surfaceStyle.stroke
            context.stroke()
            context.globalCompositeOperation = "source-over"
            // Fine polished edge, rather than random glitter.
            context.save()
            // Along the band's top edge: its right edge where it runs down
            // the screen.
            if (root.bandRunsDown)
                context.translate(root.surfaceStyle.lineWidth / 2 - 1, 0)
            else
                context.translate(0, -root.surfaceStyle.lineWidth / 2 + 1)
            context.lineWidth = 1.1
            context.strokeStyle = "rgba(255,255,255,0.45)"
            root.trace(context)
            context.stroke()
            context.restore()
            if (root.surfaceStyle.sparkle && root.sparkleIntensity > 0) {
                context.strokeStyle = "rgba(255,255,255," + Math.min(1, root.sparkleIntensity) + ")"
                context.lineWidth = 1
                const points = root.surfacePath.points
                for (let i = 3; i < points.length; i += 13) {
                    const p = points[i]
                    context.beginPath()
                    context.moveTo(p.x - 3, p.y); context.lineTo(p.x + 3, p.y)
                    context.moveTo(p.x, p.y - 3); context.lineTo(p.x, p.y + 3)
                    context.stroke()
                }
            }
        }

        Connections {
            target: root

            function onLayoutChanged() { canvas.requestPaint() }
            function onGeometryChanged() { canvas.requestPaint() }
            function onDrawnAngleChanged() { canvas.requestPaint() }
            function onPolygonSidesChanged() { canvas.requestPaint() }
            function onAppearanceChanged() { canvas.requestPaint() }
            function onCustomColorChanged() { canvas.requestPaint() }
            function onPanelOpacityChanged() { canvas.requestPaint() }
            function onSparkleIntensityChanged() { canvas.requestPaint() }
            function onLookGlowChanged() { canvas.requestPaint() }
            function onLightningBackgroundChanged() { if (root.surfaceStyle.clearGround) canvas.requestPaint() }
            function onMaterialSourceChanged() { canvas.loadMaterial() }
        }

        // It stands out where the viewer asks for that on a bar: light and
        // shade laid over the picture, as it moves and shows.
        Loader {
            x: root.haloRoom + root.paperBand.x
            y: root.haloRoom + root.paperBand.y
            width: root.paperBand.width
            height: root.paperBand.height
            active: GraphicsInfo.api !== GraphicsInfo.Software && width > 1 && height > 1 && canvas.materialLoaded
                && (root.paperDepth.relief > 0 && root.paperRelief > 0.001 || root.paperDepth.thickness && root.paperThickness > 0.001)
            sourceComponent: ShaderEffect {
                id: standing
                objectName: "procedural-paper-depth"
                Image {
                    id: pattern
                    // (Many of its pixels lie in one of the bar's.)
                    mipmap: true
                    source: Qt.resolvedUrl("../materials/" + (root.paperDepth.relief > 0 ? root.surfaceStyle.material : "glass") + "-normal.png")
                    visible: false
                }
                readonly property var normals: pattern
                readonly property real relief: root.paperDepth.relief * Math.min(1, root.paperRelief)
                readonly property real edge: root.paperDepth.thickness ? Math.min(1, root.paperThickness) * Math.min(width, height) / 2 : 0
                readonly property real down: root.bandRunsDown ? 1 : 0
                readonly property vector2d size: Qt.vector2d(width, height)
                // The pattern lies once over the whole band, or, where it is
                // water or lava, at its own size (paintPicture).
                readonly property bool natural: root.surfaceStyle.ownColours
                readonly property vector2d repeats: !natural ? Qt.vector2d(1, 1)
                    : Qt.vector2d(Math.max(width, height) / 512, Math.min(width, height) / 512)
                readonly property vector2d start: natural ? Qt.vector2d(0, 0.5) : Qt.vector2d(0, 0)
                fragmentShader: Qt.resolvedUrl("../shaders/paper-depth.frag.qsb")
            }
        }
    }

    // Only the small light overlay repaints at 8 Hz. Static textured bodies
    // remain cached; neither canvas paints periodically while hidden.
    Canvas {
        id: energy
        objectName: "procedural-material-energy"
        anchors.fill: canvas
        anchors.margins: root.haloRoom
        rotation: canvas.rotation
        transform: [
            Scale {
                origin.x: energy.width / 2
                origin.y: energy.height / 2
                xScale: Math.max(0, root.motionNumber("scaleX", 1))
                yScale: Math.max(0, root.motionNumber("scaleY", 1))
            },
            Translate {
                x: root.motionNumber("offsetX", 0)
                y: root.motionNumber("offsetY", 0)
            }
        ]
        visible: root.surfaceStyle.animated
        opacity: canvas.opacity
        renderStrategy: Canvas.Threaded
        onPaint: {
            if (!root.surfaceStyle.animated) return
            const context = getContext("2d")
            context.reset()
            const points = root.surfacePath.points
            if (points.length < 2) return
            if (root.surfaceStyle.flicker) {
                root.paintLightning(context, points)
                return
            }
            if (root.surfaceStyle.water || root.surfaceStyle.lava) {
                root.paintFlowingLight(context, root.lightTrack())
                return
            }
            // Aurora's light is all in its curtains.
            if (root.surfaceStyle.clearGround) return
            context.lineWidth = root.appearance === "plasma" ? 3 : 1.6
            const track = root.lightTrack()
            for (let i = 1; i < track.length; ++i) {
                const wave = (track[i].at - root.energyPhase + 1) % 1
                context.strokeStyle = "rgba(225,250,255," + Math.min(1, root.lookGlow *
                    (root.appearance === "plasma" ? Math.max(0, 1 - wave * 4)
                        : 0.2 + 0.4 * (1 + Math.sin(wave * Math.PI * 6)))) + ")"
                context.beginPath()
                context.moveTo(track[i - 1].x, track[i - 1].y)
                context.lineTo(track[i].x, track[i].y)
                context.stroke()
            }
        }
        Connections {
            target: root
            function onSurfacePathChanged() { if (root.surfaceStyle.animated) energy.requestPaint() }
            function onAppearanceChanged() { if (root.surfaceStyle.animated) energy.requestPaint() }
            // A glow turned down to nothing stops the timer: the last wave
            // is cleared here.
            function onLookGlowChanged() { if (root.surfaceStyle.animated) energy.requestPaint() }
        }
    }
    }
    // One repeat of the picture, shaded for its relief, drawn in software
    // (its pixels can be read back) and handed to the panel's canvas as
    // pixels it draws like a picture. The repeat of a long thin picture,
    // longer than any panel, is shaded smaller and drawn at its full length.
    Canvas {
        id: embossTile
        readonly property real ratio: canvas.ratio
        readonly property real shrink: Math.min(1, 4096 / (Math.max(root.tileWidth, root.tileHeight) * ratio))
        onRatioChanged: refresh()
        visible: false
        width: shrink < 1 ? Math.max(3, Math.round(root.tileWidth * shrink)) : root.tileWidth
        height: shrink < 1 ? Math.max(3, Math.round(root.tileHeight * shrink)) : root.tileHeight
        renderTarget: Canvas.Image
        renderStrategy: Canvas.Immediate
        function refresh() {
            if (!root.reliefWanted) {
                root.shadedData = null
                return
            }
            // A picture already in the engine's cache loads at once and no
            // loaded signal follows.
            if (!isImageLoaded(root.materialSource)) {
                loadImage(root.materialSource)
                if (!isImageLoaded(root.materialSource))
                    return
            }
            requestPaint()
        }
        onImageLoaded: refresh()
        onPaint: {
            const context = getContext("2d")
            context.reset()
            if (!root.reliefWanted || !isImageLoaded(root.materialSource))
                return
            // To its last whole pixel, so that no edge of it is half there.
            const long = Math.round(width * ratio), high = Math.round(height * ratio)
            context.save()
            context.scale(1 / ratio, 1 / ratio)
            context.drawImage(String(root.materialSource), 0, 0, long, high)
            context.restore()
            root.shadedData = root.shadeHeights(context, long, high, shrink * ratio)
        }
    }

}
