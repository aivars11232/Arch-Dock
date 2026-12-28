# Shared renderer foundation

`ArchDock.Rendering` is the installed, host-neutral QML module introduced by
TASK-0024 and integrated into live and preview consumers by TASK-0025. It is
shared infrastructure for plasmashell, the Arch Dock service, Panel Studio,
and tests. The module does not own Plasma containments, D-Bus mutation, panel
lifecycle, settings persistence, or visibility policy.

The module URI is `ArchDock.Rendering`, version `1.0`. CMake installs it below
the relative `ARCHDOCK_QML_INSTALL_DIR` and tests it from a disposable staged
prefix. Consumers import it normally:

```qml
import ArchDock.Rendering 1.0
```

No source-tree-relative or absolute repository path is part of the module
contract.

## Window interaction and entry lifetime

TASK-0037 keeps per-window preview content in the host-neutral
`WindowPreviewPopup`. Where the host can show live pictures of the windows
(`pictures`, a thumbnail delegate) it is laid out as Plasma's own task manager
lists them: a tile of 16 grid units for each window, title and buttons over an
8 grid units high picture, side by side, or one below another beside a side
edge (`sideBySide`). Where it cannot, the same windows are a list of titles
with the same actions. Selection and capability-filtered minimize, restore and
close signals carry exact window IDs; the backend revalidates membership and
capabilities before dispatch. Native desktop actions use KService/KIO.

`PanelScene` preserves entry delegates while their identity and order remain
unchanged, binding their data to the current snapshot. Active, minimized and
title updates therefore preserve an open menu and its guard. Membership or
order changes rebuild the delegates and release removed owners' guards.

The Plasma adapter owns native placement and window roles. DockEntry menus use
Qt popup windows so thin native panels cannot clip actions. The preview host
uses Plasma's Wayland AppletPopup role when it is opened from the keyboard and
its Tooltip role when the pointer opens it, which leaves the keyboard with the
active window. Native compact-only panels and desktop
full representations both route through the current visible representation.
The backend-owned watcher uses a distinct runtime script ID so Plasma/KWin
configuration reload does not unload it as a disabled installed package.

The complete TASK-0037 gate passed 68/68 CTests. `window-interaction-smoke`
reuses the staged private KWin/Plasma harness, with real EIS pointer/keyboard
input and six edge/free-layout cases. Observation hooks are staged only;
production components contain no test input path. The older synthetic Qt
Icon Properties fixture selects an in-scene menu because Qt test events have
no compositor input serial; the new gate exercises production popup windows.
See [the current evidence](CURRENT_STATE.md#phase-c-and-consolidated-closure)
for corrections, native research and the limits of this private evidence.

## Optional spatial renderer capability

`ARCHDOCK_ENABLE_QUICK3D` accepts `AUTO` (the default), `OFF`, or `ON`.
`AUTO` packages the optional QML resources when `Qt6Quick3D` is found; `OFF`
does not search for or package them; `ON` requires the development module at
configure time. None of these modes links the core service to Quick 3D.
Explicit build/install lists keep optional files out of disabled builds,
including when an existing build is reconfigured from ON to OFF.

Generated `RendererBuildConfig` metadata records build facts in C++ and QML.
`RendererCapabilityProbe` compiles a fixed application-owned import probe in
the consuming QML engine, without creating a spatial scene. It reads
`GraphicsInfo.api` from that consumer's window. On the supported Linux target,
OpenGL and Vulkan are eligible; the Qt Quick software and null backends are
not. A window without an initialized graphics backend fails closed until its
actual API is known. This capability is never read from saved panel settings.

`PanelScene.true3DCapability`, also exposed as
`runtimeCapabilityStatus.true3d`, contains `buildAvailable`, `importAvailable`,
`backendSupported`, `graphicsApi`, `moduleAvailable`, `sceneBuilt`,
`rendererAvailable`, `reasonCode`, and `importDiagnostic`. Reasons distinguish
`renderer-not-installed`, `renderer-import-loading`,
`renderer-import-unavailable`, `renderer-backend-uninitialized`,
`renderer-backend-unsupported`, and `renderer-scene-unavailable`.

TASK-0035 Phase A established these facts with `sceneBuilt` false. Phase B
implements and packages the actual scene, so enabled builds now report both
build facts true. OFF reports both false. Runtime eligibility and the selected
theme's validated scene support are required before detailed controls appear;
saved settings cannot grant either capability. `surface3D` remains internal.

The software and missing-module tests run in separate processes. The latter
blocks optional import URLs in its engine, preventing the installed system
module or another engine's cache from satisfying the negative case. The
staged import smoke checks generated metadata and probes a real graphics
backend in its disposable KWin Wayland session. Full OFF and ON builds and
CTest suites are the phase gate; successful import alone is not visual proof.

## Base true-3D renderer

`optional3d/PanelScene3D.qml` owns a native Qt Quick 3D `View3D`, perspective
camera, two directional lights, textured/emissive materials, one platform mesh,
and mesh icon bases. `optional3d/IconStyle3D.qml` uses Qt's `ProceduralMesh`
with validated numeric vertices, normals, UVs and triangle indices. The import
probe compiles the same native helper type used by the renderer. Only these
optional files import Quick 3D; the core service does not link to it.

Scene inputs are explicit: `sceneDefinition`, `resources`, `textureSource`,
`entryGeometry`, `entryVisuals`, `layoutAngle`, `collapseProgress`, `mechanism`,
`hovered`, `reducedMotion`, `glowIntensity`, `quality`, `panelOpacity`, and
`sceneConcealed`. Mesh/material
data comes from the bounded ThemePackage parser, not executable package code.
The [Theme v2 scene contract](THEME_PACKAGE_V2.md#5a-optional-3d-scene)
defines resource IDs, camera/light parameters and numeric limits. A package
cannot supply QML, shaders or scripts to this renderer.

The original `mesh-platform-cyan` theme has a beveled octagonal ring with side
walls and an underside: 192 vertices and 96 triangles. A material and UV
texture are applied to real geometry. It is the sixteenth built-in theme and
the eleventh packaged theme. Its asset record identifies original authorship
and the user's redistribution authorization; it does not invent a public
license identifier.

Logical entry rectangles, pointer handling, keyboard order and accessibility
stay in the shared 2D delegates. Their glyph and tile items supply textures to
the optional mesh scene while their duplicate drawing is suppressed. Source
items and the mesh consumer share one window; no cross-window texture is used.
Mesh picks support gizmos and visible-entry checks; application actions and
accessibility remain in the shared 2D delegates. The native scene projects the
glyphs' bounds back to those delegates as the camera, platform or fold changes.
Changing render quality scales the target without changing this input mapping.
Projection and unprojection use the public Camera normalized mapping methods.
Unlike the View3D overloads, these read the render-camera projection without
recalculating it from the GUI thread. This avoids shared projection mutation
during threaded rendering; the native pixel and input assertions remain intact.

### Fallback and diagnostics

The selected backend tier is further checked in each consumer's QML engine
and graphics window. If the optional module/backend or validated scene
resources are unavailable, the surface loader follows the theme's declared
`fallbackRendererTiers` in order. Procedural 2D terminates that search. A baked
fallback uses its anchor track, depth ordering and platform input mask; a
skinned fallback uses its declared content bounds. Their geometry matches a
direct selection of the same renderer. Invalid/unavailable themes retain the
procedural safety surface and real entries.

Scene failures distinguish `scene3d-resources-unavailable`,
`scene3d-mesh-unavailable`, `scene3d-texture-unavailable`, `scene3d-load-failed`
and loading state. Missing textures make the scene unavailable without
crashing; restoring valid inputs can select the mesh scene again.

### Quality and editor boundaries

| Quality | Render scale | Maximum target axis | Antialiasing |
| --- | ---: | ---: | --- |
| low | 0.75 | 1024 | off |
| medium (the default) | 1.0 | 2048 | multisampling, High |
| high | 1.0 | 2048 | supersampling, Very high (four times the pixels) |

These are at 100% display scaling. On a scaled display a scene is drawn in the
display's own pixels: the render scale and the largest axis are multiplied by
the scaling (at 200% twice), the axis up to 4096. What an effect counts in the
scene's pixels (how far a glow reaches, a hologram's lines and noise) is
multiplied by `PanelScene3D.finerPixels`, so it is as large at every scaling.

Free panels and edge panels in 3D offer the same three on Panels > 3D (an
edge panel's 3D page holds its Tilt, which a round blade of light does not
have, and its Render quality). Arch Dock's own bars are drawn flat.

Both target axes are at least one pixel and retain the scene's aspect ratio
under the cap. Texture decoding is capped at 1024 by 1024; texture caching is
disabled for that source. Quality changes reuse the same logical geometry.
`scene3DQuality` is the schema-backed editor field stored in
`surface.parameters3D.quality`; invalid choices normalize to `medium`, and
other persisted members of that parameter map survive.

3D is optional. Panel Themes / Skins separates **Flat looks** and **Platform
looks**. Loading a platform remembers the complete previous flat appearance in
`surface.parameters2D.previousFlatLook`: surface, layout, icon appearance and
icon motion settings, excluding host identity, placement, content and user
data. **Platform presentation** on Panels > 3D edits `rendererTier`; turning
it off restores that saved look exactly and clears the snapshot. A legacy
platform with no snapshot returns to its retained procedural appearance.
Platforms with perspective artwork additionally offer **Use true 3D**; off
selects their baked artwork, while Platform presentation off restores the flat
look. Detailed quality controls require the
active preview to be true 3D, and the backend rejects quality changes while
3D is off. Runtime fallback also hides mesh-part presentation mechanisms.
Ordinary 2D presentation controls remain available where supported.

Apply uses the ordinary revisioned settings transaction. Unchanged formerly
available fields may survive a renderer switch; changing an unavailable field
or submitting protected state is still rejected. Restoring the saved flat look
may also restore hidden appearance fields, only when each value exactly matches
this panel's durable snapshot and the same transaction clears it. Cancel closes the draft, and
reopening reloads the saved renderer. Existing capability metadata preserves
requested intent, effective tier and fallback reason independently, including
when a preset requests 3D on a build without the optional module.

The base renderer is available on the free desktop host only. Native edge
hosts do not gain true 3D. TASK-0036 connects free mesh scenes to the existing
whole-panel rotation controller: its angle drives both the platform and shared
entry geometry. Per-entry Y rotation and emission consume the existing icon
motion channels. Preview entries use the same controller class and backend
catalog; live entries retain their existing controller. Glyph texture transforms
are neutral while the mesh applies them, preventing double application.

Declarative lids, shutters, ring segments and pedestals consume the shared
presentation progress. Only validated mechanisms on the active mesh tier expose
part controls. Reduced motion selects static states. Concealed scenes, zero
opacity and hidden windows stop motion; theme/tier changes reset the context.
The built-in cyan platform reuses its existing mesh/material for ring segments
and pedestals. Entry mesh nodes are retained while angles change, bounded by
the expanded index budget, and destroyed when the optional loader unloads.
Runtime failure reports the resource reason and restores the ordinary glyph
and tile drawing. Texture consumers detach when mesh visuals become inactive
or their source leaves the renderer's window, before the 2D layer is released.
This also covers destruction of Studio theme-preview scenes while their
replacement form is being created. Item-level input geometry does not claim compositor-wide
nonrectangular click-through.

### Verification boundary

The 2026-09-23 final TASK-0036 gates passed 67/67 CTests in each of OFF, AUTO
and ON after fresh builds and the final lifetime/test-fixture corrections.
OFF disables dependency discovery and omits optional QML resources. Separate
tests block optional imports and use the software backend. Enabled private
Wayland checks render mesh pixels, verify projected icon centers and camera
changes, exercise shared motion/parts, low/high/low quality, missing resources
and baked/procedural fallback, and drive the actual Studio switch with
Apply/Cancel/reopen and form recreation. The staged smoke creates real
`org.archdock.dock` applets and observes rendered frames and bounded quality
targets in the actual applet. In every build mode, a private service restart
preserves saved 3D intent and the same unique native/free hosts; enabled modes
also prove fresh quality frames after recovery. The source/window lifetime
regression and ordinary 2D/2.5D coverage remain part of the full suite.
These are disposable private D-Bus/KWin/PlasmaShell results, not personal
desktop or physical GPU/monitor acceptance. The owner committed the verified
work as `80d0820`; authenticated removal of the two diagnostic OS crash dumps
and an absence check completed TASK-0036 cleanup. Exact results are recorded in
[CURRENT_STATE.md](CURRENT_STATE.md#task-0036--resumed-phase-b-implementation-2026-09-23).

## Exported foundation types

- `RenderingModuleProbe` is the harmless module identity/import probe.
- `LayoutEngine` is the canonical geometry engine. `entryGeometry()` returns
  position, tangent angle, outward normal, depth order, scale factor, path
  progress, panel and entry bounds, a safe input region, and nullable 3D fields.
- `PanelScene` is the shared visual contract.
- `IconScene` is the layered icon contract: rear effects, base/tile, glyph,
  front treatment, running indicator, badge, and progress layers consume
  explicit runtime states while retaining a fixed logical input rectangle.
- `RunningIndicator` is the shared orientation-aware indicator with a style
  contract for thickness, length, color, window steps, and pulse behavior.
- `PanelSurfaceLoader` selects the safe available surface and reports fallback.
- `PanelProcedural2D` is the initial dependency-free renderer and the fallback
  for missing, invalid, or unavailable theme renderers.
- `PanelSkin2D` is the Theme v2 skinned renderer. It composes fixed left/right
  caps with a stretched or tiled center, applies declared surface, frame, glow,
  energy, and highlight layers in manifest order, and exposes package content,
  effect, and input bounds.
- `PanelSkinLayer2D` renders one declared layer and applies colorization only to
  assets typed as masks.
- `PanelBaked25D` is the Theme v2 baked 2.5D renderer. It draws a perspective
  platform as layered artwork and supplies the foreground layers the scene
  interleaves with real icons. It is not a mesh scene and must not be described
  as true 3D.
- `ThemeStateSelection` is the single Theme v2 state and layer selection
  contract: which declared layers are active, in what order, and at what
  opacity. Both `PanelSkin2D` and `PanelBaked25D` read it, so a state, a hover
  and an opening crossfade cannot mean two different things depending on which
  renderer drew the panel.
- `AlphaHitMask` samples the package input-mask alpha through a bounded cached
  raster and supplies the scene containment predicate.
- `LivePanelPreview` hosts exactly one `PanelScene` with draft or preset data.
  It supports horizontal-native, vertical-native, and free modes; open and
  collapsed presentation; explicit icon states; and truthful renderer status.
  With `edgeHost` ("plasma" or "bar") it draws an edge panel or bar as the
  applet does: on its own screen edge, as thick as it is, its row laid out
  as the dock lays it out, fitted to all it draws.

`LayoutEngine.position()` remains as an incremental compatibility wrapper.
The `live` profile preserves free-applet placement compatibility. The
`runtime` profile remains for frozen compatibility coverage after the dormant
service-side free window was removed. Native live scenes, previews, and new
shared-scene code use the `canonical` profile.

## Geometry hardening, upright icons, and whole-scene rotation

TASK-0033 hardened `LayoutEngine` and added whole-scene rotation for free
radial panels.

- Every numeric input to `metrics()`, `entryGeometry()` and `surface()` is
  coerced through one finite guard. NaN, Infinity, strings, negative sizes,
  zero scale and absurd radii yield a finite, non-empty panel with unit
  normals and progress in `[0, 1]`; the geometry property test exercises every
  layout at counts 0, 1, 7 and 24 against five hostile input sets.
- The open paths (`arc`, `semicircle`, `fan`, `radial`) read one sweep table,
  so the first and last entries sit exactly on the end points of the surface
  drawn under them. The fan keeps its historical angle frame so existing
  tangent and normal values are unchanged.
- `pathOrientation: "upright"` now means exactly that for the canonical and
  live profiles: the decorative tilt the fan, ribbon and floating paths carried
  is applied only by the frozen `runtime` compatibility profile. `tangent`
  follows the path; `radial` faces outward.
- The `diagonal` layout is sized by `(count - 1)` steps plus one icon, so its
  last entry no longer overhangs the panel once several entries are present.
- `SceneRotationController` turns a free radial scene. It yields one angle
  offset from the configured mode (`none`, `clockwise`, `counter-clockwise`),
  speed in degrees per second and trigger (`idle`, `hover`); it runs only when
  the resolver reports whole-panel rotation available, the layout is radial,
  and nothing pauses it. It advances by the time that has passed, so the set
  speed holds at any frame rate. What pauses it: a drag, Plasma Edit Mode, configuration, concealment
  and reduced motion all stop it. A pause holds the angle; switching rotation
  off, losing the capability or enabling reduced motion returns to the
  configured layout angle. The offset is runtime state and is never persisted.
- `PanelScene` adds the offset to the configured layout angle and passes the
  sum to every geometry call, so entries, hover targets, drop targets, popup
  anchors and the drawn surface turn together. While rotation is enabled the
  scene keeps the square envelope every angle fits in
  (`LayoutEngine.rotationEnvelope`) and open paths are centred on it, so the
  host is never asked to resize on every frame and an arc pivots on its own
  circle centre.
- `GeometryHitRegion` is installed as the scene's `containmentMask` for free,
  non-skinned radial scenes. It accepts input on the band the surface draws and
  on the entries themselves, at the same effective angle, so the empty
  interior and corners of a ring or arc pass through. This narrows Qt Quick
  item hit testing only; a Plasma desktop applet is still a rectangle to the
  compositor, and the `nonrectangular-input` host capability is not claimed.
  `activeInputRegionKind` reports `alpha-mask`, `platform-mask`,
  `geometry-band` or `rectangle`. The predicate is annotated
  `contains(point): bool` so Qt actually consults it; an unannotated signature
  is silently ignored and falls back to the plain rectangle.

## Track placement, spacing and overflow — AD3D-TASK-001

Every curved layout places its entries through `LayoutEngine.trackPlacement()`.
It takes the entry index and count, the length of the track, whether the track
is closed, the icon size, the configured spacing and the reference spacing
(`canonicalSpacing` 8 times the layout scale, published by `metrics()` as
`spacingReference`), and returns the entry's `progress` along the track with
`onTrack` and `trackVisibility`. `curvedTrack()` supplies the length: `2πR` for
the circle family, `sides · 2R · sin(π / sides)` for regular polygons and
`sweep · R` for open sweeps. Star and spiral paths are not regulated.

- At or above the reference spacing the entries are spread evenly, as before.
- Below it the gap becomes `min(evenGap, max(spacing, evenGap · spacing / reference))`
  and the entries draw together about the middle of the track: the front of a
  ring or platform, the apex of an arc. Zero spacing makes neighbours touch.
- An **open** track whose even pitch is smaller than an icon cannot hold every
  entry. It holds `floor(length / (icon + spacing)) + 1` of them, centred, at a
  pitch of `icon + spacing`, and the rest wait off the track. `pathWindow()`
  reports `windowed`, `capacity` and `maximumOffset`. A closed ring is never
  windowed; it turns.

The offset of that window is `PanelScene.browseTravel`: transient scene state,
never written to settings. The scene's wheel handler is enabled when the panel
can rotate **or** browse; one notch moves the window by one entry and stops at
both ends. An entry off the track has `onTrack: false`: its delegate is
invisible and takes no input, its rectangle leaves the input region, and the
3D scene hides its node. Order never changes and no straight tail is appended.

Panel and folder wheel input shares `ScrollInput`'s source normalization.
Qt Wayland can supply both angle and pixel deltas for a physical notch and
label its seat as a touchpad. The Qt-only `ArchDock.Input.WheelSource` observes
`QWheelEvent::source()` on the owning window without changing or accepting the
event. Physical wheel input uses angle steps; synthesized smooth input keeps
pixel travel, including devices without scroll phases. The existing travel,
rotation and scrolling reducers keep their bounds and sensitivity.

The same placement feeds every renderer. `trackMetrics()` receives
`{ spacing, spacingReference, browseOffset }` for a baked track, whose length
is measured on the track's own radius, and `trackEntryGeometry()` returns the
entry centre in scene-box coordinates: `trackMetrics()` has already moved the
track centre by the scene offset, so adding it again put icons beside the
platform. A mesh scene draws its entries on `PanelScene3D.entryTrackRadius`,
the middle of the platform's flat top; `PanelScene` passes that radius to the
placement as `trackRadius`, so spacing is measured where the icons really are.
Each 3D entry is placed by its **direction** from the scene centre at that
radius. Scaling the layout's own shape instead let a square or polygon path put
icons over the hole of a ring platform.

`PanelSkinLayer2D` with a raster budget decodes its asset at the drawn size.
Qt applies `sourceClipRect` to that scaled image, so the layer scales the
declared rectangle and the whole-image `sourceSize` by the same factors
(`rasterSource`). Left in natural pixels, the clip cut a natural-sized piece
out of a smaller picture and the artwork was drawn shrunk into the top-left
corner of its layer, at `radius / trackRadius` of its size.

## Generic 3D, transform and desktop editing — AD3D-TASK-002

`PanelRegistry::genericScene3D()` lets a free panel whose look ships no scene be
drawn by the mesh renderer when its layout has an exact generated platform
(see [Generated platforms](#generated-platforms-and-icon-composition--adfix-task-002)).
Until ADFIX-TASK-002 it reused the built-in Cyan package's octagonal mesh and
recoloured it, whatever the look and layout were; the scene now carries
`generated` instead. `themeCapabilityProfile()` adds the `true3d` tier
and puts the look's own tier first among the fallbacks;
`themeRuntimeProjection()` adds `scene3D`, `scene3DResources` and
`genericScene3D: true`, and gives a procedural look a minimal projection of its
own. Every value in it is a real variant: D-Bus aborts the service on an empty
one. A look with its own scene is never replaced, and open arcs and semicircles
are not adapted.

The scene's transform is stored in `surface.parameters3D` and edited on the
Panels > 3D page. Pitch and yaw keep their meaning (the camera rig); roll turns
the camera about its view axis; position and uniform scale move the
`mesh-scene-content` node that holds the platform and the icons. Position is a
fraction of the room the panel has around them, and depth stops before the
platform outgrows the panel, so no value can carry the scene out of its panel.
Icon rectangles, input and anchors follow without a copy because they are
projected from the same nodes. Changes ease in through one `FrameAnimation`
rather than a Behavior per value: Qt creates a Behavior's animation on first
use, which made the scene's object count depend on its history. Transitions
and the float stop under reduced motion and during a drag.

Desktop editing is a `scene3d` audition of the panel itself
(`PresetPreviewSession`, `PresetApplication::prepareSceneEdit()`): only
`scene3D*` settings may change, the host shows every draft, Apply as Active
commits one revision-checked transaction, Cancel restores the panel exactly,
and the journal recovers an interrupted edit. The panel's configuration
carries `sceneEditActive` while the edit runs. `PanelScene3D` then shows the
gizmo, picks its handles with `View3D.pickAll` and reports each finished drag
once through `transformEdited`; the applet forwards it to
`PanelWindow::updateSceneEditDraft`, which merges it into the audition's
customizations. During an edit the scene's whole box takes input, wheel and
drag rotation wait, and entries take no presses. The pointer arithmetic lives
in `GizmoMath.js` so it can be tested without a GPU.

## Generated platforms and icon composition — ADFIX-TASK-002

**Generated platforms.** `PlatformGeometry.js` builds a platform in the theme
mesh format along the panel's own layout path: a circle, the layout's ellipse
(0.62 squeeze), a regular polygon with its first corner up (mitred band
corners, a smaller centre line for few sides so the corners stay within 1.05),
or the radial layout's 300-degree arc, extended past its end icons by the
band's width so their pedestals stand on it. Arcs, semicircles and fans curve
about a centre below their panel's middle, so they have none and stay flat
(`shapeForLayout()` returns null; the registry does not adapt them). An icon's
foot is its 2D position relative to the track, scaled onto the platform's
centre line (`standPoint()`), which lies on the platform for every shape.
The band's cross-section has a flat top, bevelled edges and walls; `band`
(half the top's width, 0.06 to 0.16) and `bend` (the top tilting outward up or
down about the icons' line, -1 to 1) come from the Panels > 3D page
(`scene3DBand`, `scene3DBend`, capability `scene3d-shape`, offered only for a
generated platform).

**The look's colours.** Faces carry vertex colours (`top`, `rim`, `wall`,
`under`) and the rim faces are a separate index range drawn with a glowing
material (`IconStyle3D` subsets). A look drawn from artwork lends the palette
of its own platform layers: `LookPalette::fromArtwork()` decodes the `rear`
and `foreground` layers, composes them, and takes the mean colours of
luminance bands (body 40 to 75 percent, shade 5 to 25, rim the brightest 2),
cached by package digest; the rim glows in the look's glow colour. A
procedurally drawn look is coloured from the same `LayoutEngine.themeStyle()`
its 2D surface uses (`paletteFromStyle()`): the stroke for the band, the
shadow colour for a glowing rim. Values crossing D-Bus are doubles; D-Bus has
no float, and a float in the projection stopped the backend's reply.

**A theme's own scene.** Cyan and Orange keep their own meshes. Orange's
texture is now its top view in the colours of its 2D artwork (dark brown slab,
copper rim strokes), mapped by the mesh's planar UVs, and every model drawn in
a theme's material (pedestals, icon bases, parts) takes the theme's texture.

**Icons.** Each entry's origin is where its icon stands: on the track, on top
of its pedestal (`size × iconElevation`). The pedestal is a solid column
(`PlatformGeometry.pedestal()`) in the platform's material; a theme's
`iconMesh` lies around its foot as a base. The tile and the glyph are flat
quads in a node turned by `iconFacing` (the entry frame's rotation undone, the
camera's taken), so the application's glyph faces the viewer at every pitch,
yaw and roll and stands on the pedestal; hover and motion scale it about its
foot. Before, the tile was drawn with the theme's platform mesh (a dark ring
around every icon) and the glyph as a card lying in the platform's plane, so
the camera's tilt flattened it. The input rectangle is the projection of
`mesh-input-anchor-N`, the icon's resting square, untouched by hover and
motion, so it no longer breathes under the pointer.

**Desktop editing.** A press that misses every handle but lands on the
platform or an icon takes the body: across turns it (yaw), up and down tilts
it (pitch), a quarter degree per pixel, Ctrl snapping to 15 degrees and Shift
dragging a tenth as far (`GizmoMath.orbit()`). A move arrow drawn shorter than
12 pixels points at the viewer: it moves one arrow length per 120 pixels of
vertical drag instead of doing nothing, and the hint under the toolbar says so
(`endOnAxes`).

**Unavailable 3D.** A panel that cannot be drawn in 3D has no 3D page; its
Appearance lists the platform decorations. `CapabilityModel.scene3DBlocker()`
names the first real blocker: an edge panel, the renderer (with its reason), a look
that could not be loaded, imported artwork, a flat skin for straight panels,
a layout without a platform, missing resources, the resolver refusing the 3D
tier, or no flat renderer to return to.

Evidence: `platform-geometry-test` (watertight, wound, every layout's icons on
the top including each pedestal's footprint), the real-RHI rows of
`generatedPlatformsFollowTheLayoutAndLook` (every supported shape, the baked
blue ring and steel octagon: the silhouette is the layout's shape, the colours
are the look's, the icons face the viewer and have a pedestal under them), and
the gizmo test's body drags and end-on arrow.

## PanelScene inputs

| Property | Contract |
|---|---|
| `panelDefinition` | Normalized schema-v2 panel definition. The current flat backend map and the planned logically sectioned form are both accepted. |
| `runtimeState` | Transient hover, popup, drag, transition, quality, and renderer-fallback state. |
| `orderedEntries` | Ordered entry objects to render. Identity, label, active, and minimized fields are consumed without mutating the model. |
| `hostCapabilities` | Backend-resolved host/capability and renderer-selection result. |
| `themeDefinition` | Resolved theme metadata. Missing, invalid, mismatched, or explicitly unloadable themes fail safely. |
| `iconStyleDefinition` | Resolved icon size, spacing, shape, and optional foreground color overrides. |
| `animationProfiles` | Resolved motion-profile input reserved for shared motion components. TASK-0024 does not add animation behavior. |
| `screenBounds` | Current logical screen rectangle supplied by the host. |
| `availableBounds` | Logical work-area rectangle supplied by the host. |
| `entryDelegate` | Optional host delegate. The live applet supplies `DockEntry`; previews use the shared `IconScene`. |
| `entryInteractionEnabled` | Host-owned input gate mirrored to every delegate without changing scene geometry. |
| `geometryCompatibilityProfile` | Explicit canonical or retained compatibility profile. |
| `entryDelegateContext` | Host-neutral context values mirrored to delegates. `hostKind` (`free` or `native`) selects the geometry hit region for free radial scenes. |
| `rotationAnimationEnabled` | Previews set this false to show the configured angle without turning. |

The scene accepts these inputs as values. It does not query or mutate a Plasma
host and does not call the Arch Dock service.

## PanelScene outputs

| Property or function | Contract |
|---|---|
| `layoutGeometry` | Canonical panel metrics from `LayoutEngine`. |
| `contentBounds` / `visualBounds` | Local safe content and complete surface rectangles. A skinned scene offsets entries into the declared content-safe rectangle. |
| `effectBounds` | Visual rectangle expanded by the active procedural or Theme v2 effect margins. |
| `inputRegion` | Stable local safe-input rectangle. For a valid skin, `containsInputPoint()` also applies the package alpha mask and threshold. Visual effects do not enlarge it. |
| `revealHandle` | Host-neutral edge, mode, and local rectangle for a future presentation controller. |
| `popupAnchors` | Per-entry outward popup anchors plus a primary anchor. |
| `previewAnchors` | Scene center and the same deterministic per-entry anchor list for previews. |
| `runtimeCapabilityStatus` | Requested, resolved, and effective renderer tiers plus fallback status and reason. |
| `effectiveRendererTier` | Renderer actually instantiated by the scene: `procedural2d` or `skinned2d`. |
| `fallbackApplied` / `fallbackReason` | Truthful safe-fallback result. |
| `visualPanel` | Instantiated surface item. |
| `iconDelegates` / `entryItemAt(index)` | Rendered entry-delegate access for hosts and tests. |
| `entryGeometryAt(index)` | Full canonical geometry output for an ordered entry at the effective angle. |
| `sceneRotationEnabled` / `sceneRotationActive` / `sceneRotationAngle` | Whether whole-scene rotation is configured and permitted, whether it is advancing right now, and the current offset in degrees. |
| `effectiveLayoutAngle` | Configured layout angle plus the rotation offset; the angle every geometry consumer receives. |
| `activeInputRegionKind` / `containsInputPoint(point)` | Which input region is active and the predicate it applies. |
| `activeTrackMetrics` | Baked 2.5D scene geometry, or `null` when the scene is not laid out on a theme track. |
| `occlusionDepth` / `foregroundOcclusionItem` | The declared depth at which foreground layers cut across the entries, and the instantiated layer. |

## Textured procedural materials — ADREP-TASK-004

The thirteen retained procedural looks use original bundled texture maps in
`qml/ArchDock/Rendering/materials`, generated deterministically by
`tools/generate-material-textures.py` in two stages: an SVG swatch per look
that defines its colours and pattern, and the 512 px PNG the renderers load,
which is that swatch rendered and given the surface its name says (grass
blades, flowing plasma, marble veins, brushed streaks, stone speckle, frost
or a soft shimmer) from tileable value noise and strokes on fixed seeds. A
generated 3D platform wraps the texture round its band on every face, with
whole repeats along the ring (`PlatformGeometry` texture coordinates and the
mesh's `textureRepeats`); a flat panel's Canvas paints the texture along its
track in pieces turned to the track's direction, with whole repeats on a
ring (`paintWrappedMaterial`). Each look also ships a relief map
(`<look>-normal.png`, a tangent-space normal map from the texture's
brightness); the generated meshes carry tangents and binormals, so the 3D
scene lights the surface as bumps, and the energy looks glow through their
texture and flow round the band. Theme packages keep their vector surfaces.
Their licence and provenance are in
[packaging/LICENSING.md](../packaging/LICENSING.md). A multiply tint
preserves the material's detail, including with the software scene graph.
There is no runtime download or replacement rendering framework.

Glass has a translucent body, light frost, a refraction-like gradient and a
fine edge highlight; Floating Glass adds elevation and a cast shadow. Crystal
has facets; Metallic has brushed grain; Futuristic has seams and circuit light
lines; Organic has soft grain; Neon has tubes; Plasma has energy waves;
Minimal has satin detail; Lime has cells; Platform, Plate and Pedestal have
solid panel, joint or flute detail and depth. All thirteen remain distinct
under a common tint. Opacity scales the whole material. Sparkle defaults to
zero and is offered only for Crystal and Plasma.

Only Futuristic and Plasma have an animated light overlay, capped at 8 Hz.
Their textured body is cached. Hidden, concealed and reduced-motion scenes
stop the overlay; static looks have no periodic paint timer. A look with its
own skinned, baked or 3D material hides the procedural Theme control and
explains where to choose a different look.

Panels > 3D offers **Platform colour**, **Material** and **Texture** from the
same thirteen maps, plus Theme and texture None. **Reset material** restores
the selected look's own colour/material/texture. Native PrincipledMaterial
properties and bounded 512-pixel source textures implement these controls;
the numerical mesh, validated package resources and renderer tier remain
shared. Animated energy materials stop when the native scene is hidden. The flat
Appearance colour field is absent in the native tier; Platform colour edits
the material the native mesh actually draws.

**Bend** folds the rear half of a generated or numerical platform up or down
by up to 90 degrees. Mesh positions and normals and the icons' feet use the
same bounded fold, preserving the platform outline and entry anchoring. The
generated platform's previous cross-section control remains as **Edge tilt**.
Perspective artwork cannot fold and says so on the page; supported true 3D
provides the numerical alternative. Native entry input refines Qt's bounding
volume picks against the same platform triangles, including folds, and ignores
rear glyphs covered by the platform or its panel parts.

PD-17's complete flat-look restore normalizes many appearance keys for each
theme candidate. The immutable settings schema is indexed once by scope and
key with Qt's `QHash`; field ordering and the descriptor objects are unchanged.
This avoids repeated linear descriptor scans in Studio's draft and catalog
projection while retaining the same normalization and transaction rules.

## Skinned 2D and safe fallback

TASK-0027 adds the first production `skinned2d` implementation without changing
the fallback contract. `PanelSkin2D` accepts only a validated Theme Package v2
projection whose package ID, horizontal orientation, state slice, asset URLs,
fixed caps, center mode, content rectangle, effect margins, input mask, alpha
threshold, and blend modes are complete. Only `source-over` composition is
claimed by this Qt Quick image path. Unsupported orientation or blend metadata,
an unavailable asset, invalid geometry, or a mismatched package fails closed to
`PanelProcedural2D` with a specific renderer reason.

The fixed caps scale with panel thickness but not panel length. Only the center
part changes length, using the manifest's `stretch` or `tile` mode. The scene
uses the declared content rectangle for icon layout and expands its root for
the complete skin and effect margins, so glow cannot silently consume icon
space. Open, collapsed, and normal slices are selected deterministically from
`runtimeState.presentationState`; TASK-0027 adds no opening interaction or host
geometry animation.

A named theme that is absent, mismatched, invalid, failed, unavailable, or
explicitly not loadable reports `theme-unavailable` and uses procedural 2D. A
backend capability fallback or runtime fallback is also reflected in the scene
status. True 3D is optional and capability-gated as described above; baked
2.5D is available on the free desktop host and is described below.

The fallback always retains deterministic geometry, visible entries, bounds,
input-region output, and popup/reveal anchors.

## Baked 2.5D

TASK-0034 adds the `baked2.5d` tier. It renders a perspective ring, polygon or
arc platform as layered artwork with real application icons standing on it. It
requires no Qt Quick 3D module, declares no mesh, and is never described as
true 3D; the module validator rejects 3D imports outside the dynamically
loaded `optional3d` directory.

The tier is installed and enabled for the **free desktop host only**. A Plasma
edge panel is a fixed rectangle and cannot present a perspective platform, so a
native panel resolves `renderer-host-unsupported` and falls back through the
package's declared fallback tiers.

Geometry comes from the theme's declared `tracks`, not from the configured
path. `LayoutEngine.trackMetrics()` scales the artwork so the track's own
radius matches the configured layout radius, applies the theme's bounded tilt
to the track and the drawn platform together, and returns a scene box that is
the union of the platform and every scaled icon. `trackEntryGeometry()` returns
the same output contract every other layout returns, plus a normalized `depth`,
the interpolated `scaleFactor`, and `inFront`.

Depth is normalized: `0` at the far edge of the path, `1` at the near edge. An
entry's `z` is its depth, and the theme's `occlusionDepth` becomes the `z` of
the foreground layers the scene instantiates among the entries. An entry nearer
than that depth paints over the platform rim; a further one paints under it.
That ordering is the only reason a real icon can pass behind the artwork. The
logical order the keyboard and accessibility tree walk is the entry order and
is unaffected: only paint order changes.

A closed track (`ellipse`, `polygon`) supports whole-scene rotation and is
measured around its whole path so a turning ring never asks its host to resize.
An open `arc` does not rotate, because sweeping it would carry entries off the
platform drawn beneath them.

Input is the package's own alpha mask, positioned at the platform rectangle,
combined with the visible entry rectangles; `activeInputRegionKind` reports
`platform-mask`. The empty desktop inside and around a ring passes through,
while an icon standing proud of the rim stays clickable. As with every other
tier this narrows Qt Quick item hit testing only: a Plasma desktop applet is
still a rectangle to the compositor, and `nonrectangular-input` remains
unclaimed.

ADREP-TASK-004 gives all three production perspective platforms a foreground
surface layer using their existing original platform artwork, before the
existing foreground rim. Rear entries paint beneath the solid body as well as
the rim; front entries paint over both. Orange Arc uses depth 0.9 because its
open track stays on the front half of its artwork: 0.62 put every on-track
entry in front. The numerical platform keeps its own mesh and material.
The platform input predicate also exposes its decoder readiness to the scene;
without it, the scene used a procedural band instead of the loaded mask.
Foreground alpha masks are decoded at bounded drawn sizes and cached by the
renderer's retained layer instances; readiness includes them. The drawn layer
and the entry input use the same masks. Matching background, foreground and
readiness artwork shares Qt's pixmap cache by URL, decode size and crop. The
per-axis raster cap is retained, and Qt bounds and evicts unused cache entries;
this avoids duplicate body decodes during repeated theme switching.
A parent's containment mask does not
prevent Qt Quick from delivering input to its children, so the actual live
DockEntry MouseArea and DropArea also apply the scene's visible-entry predicate.
Their masks and the entry delegate's mask check local rectangular bounds first:
Qt's custom containment mask replaces the default bounds test. Without that
check, an entry with no platform occlusion could accept points outside itself.

An entry owns its passive native tooltip. Qt draws a Popup's content in the
window overlay without inheriting the entry's perspective scale; a tooltip
over a small rear icon could intercept a press on its exposed glyph. The
owned tooltip's popup item has an empty containment mask, so it still paints
and shows the same text while presses reach the visible icon beneath it. This
changes only that tooltip, not Plasma's menus or the window overlay.

A missing or undecodable platform layer fails closed to procedural 2D with a
specific reason and leaves every entry rendered; a decorative layer that fails
is skipped and counted instead, because losing a reflection is not worth losing
the dock. The bounded glow modulation runs only when the package declares
`dynamic-glow`, a glow layer is present, reduced motion is off, and the panel
can be seen.

### Resource policy

A perspective platform is drawn far larger than a rail skin, so its layers
carry a raster budget. `PanelSkinLayer2D.rasterBudget` is zero for skins, which
keeps Qt's own behaviour: the asset is decoded at its natural size and every
size it has been drawn at stays in the shared pixmap cache. `PanelBaked25D`
sets a budget of 2048 pixels per axis and `cacheImage: false`, so each layer is
rasterised at the size it is actually drawn, capped, and released when the
layer goes away.

That is what bounds resource use across repeated theme changes: switching
families destroys the previous platform's layer delegates and its textures with
them, instead of retaining one cache entry per size each platform was ever
drawn at. The staged smoke measures it directly — sixteen theme changes across
the three perspective families and the cyan energy skin, with the private
PlasmaShell's resident memory required not to grow.

### Supported hosts and limitations

- The tier is available on the free desktop host only. A native edge panel
  resolves `renderer-host-unsupported` and falls back.
- A baked package declares no end caps, so a collapsed baked panel keeps no
  handle of its own; the presentation controller supplies the bounded minimum.
- A baked package offers no collapse mechanism: the shipped baked packages
  declare only `open`, so Panel Studio hides the choice and the backend refuses
  a collapse. `collapse-radial` is drawn by the true-3D renderer only (see
  [Opening mechanisms](#opening-mechanisms--adfix-task-001)); a flat renderer
  asked for it falls back to a centred clip and fade.
- Input narrowing is Qt Quick item hit testing only. A Plasma desktop applet
  is still a rectangle to the compositor, so `nonrectangular-input` stays
  unclaimed.
- Tilt is read from the internal `surface.parameters2_5D` map and clamped to
  the theme's declared range. No editor exposes it yet, so no visible control
  claims it.

The alpha mask filters QML item hit testing through `containmentMask`. It does
not claim compositor-wide click-through outside the applet's enclosing window:
Qt documents a `QWindow` mask as a window-manager hint, so Arch Dock does not
advertise the `nonrectangular-input` host capability on that evidence alone.

## Energy renderer cost and pause policy

An energy state has seven active draw items: three surface slices plus frame,
glow, energy-overlay, and highlight masks. An opening or closing crossfade can
temporarily retain both state-specific glow and energy layers, raising the
maximum to nine draw items. Mask colorization uses Qt Quick `MultiEffect` with
blur and shadow disabled; no custom shader, framebuffer blur, or compositor
effect is required. Image caching remains enabled.

The only continuous panel-skin motion is one 3600 ms energy-overlay phase. It
modulates that layer within a two-pixel vertical range and a six-percent
opacity range. The animation runs only when the package declares
`dynamic-glow`, an energy overlay is available, reduced motion is off, and the
skin is visible, enabled, and non-transparent. Hidden, disabled, transparent,
or reduced-motion skins stop the animation and reset its effective phase to
zero. State selection, tint, and static glow remain visible under reduced
motion, preserving hover/open/collapsed feedback without continuous movement.

## Opening mechanisms — ADFIX-TASK-001

A mechanism is offered only when the host, the theme and the effective
renderer can all draw it (`PanelCapabilityResolver::resolve`): Panel Studio
lists only those, hides the choice when a panel has none, and the settings
transaction refuses any other with `capability-unavailable`.
`PanelMotionController` turns the offered mechanism into per-role tracks; each
renderer applies them:

| Renderer | Offered | What a collapse draws |
| --- | --- | --- |
| Procedural 2D | `collapse-horizontal`, `collapse-vertical` | The drawn shape is squeezed about its centre onto the handle along the axis (`surface` track `scaleX`/`scaleY`); entries are clipped by the same track. |
| Skinned 2D | what the theme declares (`collapse-horizontal`, `split`) | Caps converge and the centre gives up its travel, or the halves leave the frame; the theme's end caps stay as the handle. |
| Baked 2.5D | none (shipped packages declare only `open`) | — |
| True 3D | `collapse-radial` when the theme declares 3D parts for it | The whole platform closes toward its centre like an iris (`radialCollapseScale`, down to 20%), entries fade, and the theme's parts move between their open and closed positions. |

Before this task the procedural renderer applied only a track's clip and
opacity, so a collapsed procedural ring or bar was drawn full size behind its
hidden icons, and the 3D platform never changed size. The native gate
`presentation-mechanism-smoke` now captures the drawn panel open, collapsed and
reopened for every offered mechanism (native and free procedural, skinned,
3D Cyan and Orange) and checks that it shrinks along its axis and comes back;
every mechanism not offered must be refused.

## Live and preview integration

The production `org.archdock.dock` applet now contains one `PanelScene`. Its
host delegate is the existing interactive `DockEntry`, so launch, context-menu,
drag/drop, reorder, edit-mode, native-service, and free-host input policy stay
host-owned. The applet no longer has separate Canvas or horizontal, vertical,
and free renderer branches. The obsolete service-side `FreePanelWindow` was
removed after its lack of runtime callers was verified.

`DockEntry` renders one shared `IconScene` inside a transformed visual layer.
Its outer logical root and pointer/drop regions remain fixed at the base icon
size, so magnification and motion do not move the hit target. The former
applet-local `IconVisual` and `RunningIndicator` implementations were removed.

`MotionChannels.js` is the single mapping from composed animation channels to
concrete transforms. It reads the entry's own geometry — outward normal, tangent
and the room the theme reserved — so `translate-normal` and `translate-tangent`
mean the same thing in the applet and in a preview. `IconScene` takes the
resolved result as `glyphMotion`, `tileMotion` and `indicatorMotion` and applies
it to those layers only; all three default to an exact identity, so a host that
supplies nothing renders precisely as before. The glyph layer additionally
carries the flat-card Y-axis turn and its derived highlight.

Panel Studio builds a pure renderer candidate from its loaded editor baseline,
local panel/global changes, and backend capability result. The active editor
preview and every available built-in theme card use `LivePanelPreview`; the old
generic theme strip is gone. Package-backed chassis cards use the installed
Theme v2 projection plus catalog-declared deterministic mode, presentation,
entry-state, icon-state, and seed values. Preview controls mutate only embedded
QML state. Persisted settings still change only through the existing
transactional Apply operation; no desktop audition or `PreviewSession`
semantics are introduced.

The staged-install gate runs module import, preview, and deterministic parity
tests against installed files, then starts the staged service/Studio and real
native/free applet hosts in a disposable private KWin/Plasma session. Before
the service starts, an exact `PanelSkin2D` test runs against the staged QML
module on the private Wayland scenegraph. It captures normal, hover, open,
collapsed, animated, and reduced-motion cyan pixels; requires visible tinted
effect pixels to remain inset from the item boundary; proves reduced-motion
frames remain static; and checks center, corner, and out-of-bounds item-level
containment. This is isolated runtime evidence, not personal-desktop or
compositor-wide click-through acceptance.

The live host smoke then selects `energy-frame-green`,
`energy-frame-orange`, `energy-frame-purple`, and finally
`energy-frame-cyan` for both isolated panel records through atomic settings
transactions. For every variant, both renderer configurations must report
`skinned2d`, a ready projection, `dynamic-glow`, the exact package ID, and its
exact staged manifest path; the service and Plasma shell must remain alive and
free of relevant QML import errors. Finishing on cyan restores the deterministic
default used by later checks.

The staged-install gate also requires all three chassis packages and all four
energy packages, and rejects any installed source-sample or `Screenshot_*`
file. The parity harness feeds the same deterministic definitions to preview
and direct `PanelScene` instances. It compares geometry contracts and safe
procedural pixels for the baseline renderer, then compares direct-versus-preview
energy state, layer order, glow, reduced-motion, input containment, and surface
pixels for normal, hover, open, and collapsed states.

## Folder expansion — TASK-0038 Phase A

`FolderContentModel` supplies a nonrecursive page of at most 48 immediate
children, the first ones in the order the folder's icon asks for
(`FolderOrder`), plus explicit empty/unavailable/truncated status. The legacy folder
API and both panel hosts use this provider. Panel-scoped selection resolves the
current entry and child again, blocks links, programs and scripts (the
executable bit alone does not make a file one), .desktop and .exe files and
special files, and opens
accepted documents through KIO with execution and execute-choice dialogs off.
KIO job completion cannot stop the resident backend: its Qt quit-lock and
last-window automatic exits are both disabled.

`LayoutEngine.expansionGeometry` owns fan/grid/stack/arc/ring positions and
bounds. `FolderExpansion` renders those positions through `IconScene`, uses
`IconMotionController` for opening motion and reduced-motion suppression, and
scrolls large pages without shrinking their hit targets. Keyboard traversal
preserves provider order; stacked children also retain exposed pointer areas.
Legacy saved layouts are preserved and visibly fall back to Fan, while the
transactional editor offers only the five implemented layouts.

`FolderExpansionHost` supplies the native Plasma AppletPopup surface.
`main.qml` supplies PanelScene's anchor/normal, authoritative host and panel
identity, asynchronous request invalidation, and presentation guards while
loading/displaying. Removal, service loss, input disable, dragging and Edit Mode
close or invalidate expansion. Selection and dismissal do not launch the root;
normal root activation is available only when expand-on-click is explicitly off.

Phase A passed a fresh build and all 71 CTests. The private folder matrix opened
controlled documents in all five layouts on native/free hosts, covered four
native edges and free ring/arc hosts, checked stable service lifetime, popup
guards, stack keyboard selection, outside/Escape dismissal and empty folders.
Model/backend tests cover deleted/unavailable paths and stale/unsafe children;
shared QML tests cover reduced motion and bounded dense layouts. Segment
implementation is described below; current verification is in `CURRENT_STATE.md`.


### Half-circle path — AD3D-TASK-001

A compact Fan or Arc popup is an exact half circle that opens to the right.
`expansionGeometry()` keeps the folder's radius (140), shrinks it to
`(count − 1) · pitch / π` for a folder that needs less, never below 1.2 icons,
and limits each radius to the room the popup has: `pathRadiusX` to the width,
`pathRadiusY` to `maximumHeight`. The pitch is one cell extent plus the gap:
the icon size for bare icons, the cell diagonal when names are shown.

`expansionPath(geometry, viewportHeight)` fits the path into the height the
viewport really has, so a short popup shows a half ellipse, and returns
`radiusX`, `radiusY`, `capacity`, `windowed`, `maximumOffset` and `step`. The
capacity is the largest number of children that keeps one pitch between
neighbours along the path (arc length, exact for a circle) and one cell
between its two ends. Those children span exactly 180 degrees: 4 named or 9
unnamed children at the reference radius.

`expansionPathPoint(geometry, path, index, offset)` gives one child's position
when the folder has moved `offset` children along the path, with `onPath` and
`visibility`. `FolderExpansion` derives the offset from the viewport:
`pathTarget = round(contentY / pathScrollStep)`, where one step is one wheel
notch, and animates `pathOffset` to it, so the folder always rests with a child
on each end of the curve wherever a drag lets go. The viewport scrolls only by
`maximumOffset` steps; the children are positioned against `contentY`, so the
curve stays still while wheel, held drag and keys walk the same path. A child
beyond either end stays in the scene with zero opacity and no pointer input.

### Outward popups — ADFIX-TASK-001

`expansionGeometry(…, { side, lean })` lays every popup layout out in the frame
of the side it opens on (`left`, `right`, `top`, `bottom`): the Fan and Arc half
circle bulges away from the folder, a Ring begins beside it, and the
returned `anchor` says where the folder stands on the popup's near edge.
Without a side the original right-opening frame is kept.
`FolderExpansionHost` chooses the side when the folder opens: a native panel
opens away from its screen edge; a free panel opens along the folder's outward
normal and flips only without screen room. Free panels measure that normal from
the drawn centre (`PanelScene.drawnCentre()`, the projected platform in 3D). The
popup is attached to an item on the folder icon, placed once from the
popup's size when it opens, so the anchor lands on the folder. An edge
panel's or a bar's popup is laid out first (`FolderExpansion.layOut()`: a
hidden window draws no frame, so its Column still had the last folder's
height); a free panel's Grid popup is measured as before. A popup or
window still shown for another folder is placed again on the new one, on
every panel (its `visualParent` set anew). The item is twice as
long as the popup across its side: `PlasmaQuick::Dialog::popupPosition` moves
an `AppletPopup` to the middle of the screen when that middle lies inside the
popup and the attachment is narrow (it compares the distance with half the
popup's width less a third of the attachment's), which once threw wide
folders on the middle of the screen. `FolderTrackHost` attaches the same way.
An edge panel's or a bar's window list (WindowPreviewHost) is attached for the
same reason to a line through its icon's point along the edge, a screen's
longer side either way and the point itself across the edge.
A free panel's window list is attached to its icon's square and opens the way
the icon faces, or on the icon's other side where the screen ends too soon for
it and has more room there (`roomOnlyBehind()`).

An edge popup's Fan (`fanOpening`, `fanClearance`) is the free Fan:
`fanAtSmallest()` (shared with `folderShapePlanned`) gives its radius and
children at once, `fanRadius()` grows it only until its ends clear the dock's
icons drawn past their cells (`PanelScene.pedestalHeadroom`), `fanHold()` says
how many stand on it and how far round, and `expansionPath()` turns it about
the folder's point (`acrossCentre`), shrinking a short view's fan about that
point. Its Ring is `expansionRing()`: the free small ring (`smallRingSteps`,
`smallRingRadius`, `ringChordFit`, `folderCurvePitch`, shared) at the first size
whose circles fit the popup's room, its children laid out and moved by
`folderTrackLayout()`. Folder item stands enlarge the cells by the stand and
its motion (`PlatformGeometry.pedestalMotionReach`).

### Along the dock — ADFIX-TASK-001

A curved free panel can use folder layout `track` ("Along the dock"), the
default for new curved free panels. `PanelScene.folderTrackSamples()` traces an
outer curve an icon and a 16 px gap beyond the dock, over 120 degrees centred
on the folder, through the dock's own projection: the 2D circle, the baked ellipse with its tilt, or true 3D via
the renderer's Camera projection with a depth scale. `FolderTrackHost` (applet) measures
those samples in screen coordinates when the folder opens and shows a
transparent dialog just large enough for them; `FolderTrack` (shared) stands
the children on the curve with `LayoutEngine.folderTrackLayout()` (arc-length
placement centred on the folder, `capacity`, `windowed`, `maximumOffset`),
unfolds them from the folder icon and moves them along the curve with the wheel
and the arrow keys. A click outside or Esc closes it. The other five layouts
stay outward popups; `folder-anchor-smoke` checks both kinds on every
renderer.

## Independent segments — TASK-0038 Phase B

`PanelDefinition.segments` stores 1–16 typed records with stable IDs, contiguous
order, content source, exclusive entry claims, background/color, padding/spacing,
corners, open/closed resting state and optional motion profile. Existing records
migrate idempotently to one inherited segment. That default keeps the original
scene path, dimensions, input anchors and pixels.

`PanelContentTransaction.segmentEntries` partitions the host's authoritative
entries once. Explicit claims reserve identity even when their launcher/task
source temporarily stops matching. Automatic sources receive only remaining
entries; custom groups receive only explicitly assigned entries. Duplicate or
foreign claims fail before persistence. Missing running windows stay absent.
Native shared pins and free-panel content retain their existing authorities;
entry reordering cannot cross segment ownership.

`LayoutEngine.segmentGeometry` composes bounded runs using the existing metrics
and entry geometry. `PanelScene` uses those same outputs for surfaces, delegates,
input targets and popup anchors. `PanelSegment` reuses presentation, clipping
and animation controllers. A closed segment hides/disables its entries and opens
on hover; its background and owning entry share hover state so an animated
handoff cannot close beneath the icon. Popup, drag and Edit Mode guards keep it
open. Pulse/breathe affect surface pixels while logical targets stay fixed;
reduced motion suppresses continuous movement.

Segment customization is available for horizontal/vertical/adaptive procedural
surfaces. Sources are filtered by actual host/content capabilities. Status is
hidden until a real provider exists; no status data is fabricated. Artwork,
true-3D and nonlinear segment surfaces are unavailable. Solid backgrounds offer
square/rounded/capsule corners; inherited backgrounds use the panel renderer.
Unsupported requests are also rejected by the backend. On a Plasma-held edge
panel and an Arch Dock bar the panel's own look runs along the whole panel
under its segments (`PanelScene.lookAlongPanel`): a segment adds only a Solid
background there (Inherited and None alike), the decoration runs from the
first icon to the last, and a closed edge segment keeps its grip and opens on
hover. A free row keeps each segment's own strip.

Studio edits nested segment drafts through the existing revisioned transaction.
Add/remove/reorder, appearance and exclusive entry assignment update the embedded
preview; Apply persists atomically and Cancel restores the prior record. Optional
schema bounds are omitted from exported descriptors when absent, allowing the
same snapshots to be serialized over D-Bus. Nested segment variants are decoded
at the existing backend boundary and then checked by the typed model.

## Content feedback and status — TASK-0039

`OverlayModel` accepts supported `com.canonical.Unity.LauncherEntry.Update`
feedback for installed desktop entries: unread badge, progress and attention.
Values are validated; it does not invent counts or own the notification service.
It stays as long as the program that told it runs: a source reports again only
when something changes. What a program told that had ended before the bus could
be asked to watch it goes after five minutes. Where two programs tell of one application, the value
told last counts, as in Plasma's task manager. Backend launch outcomes can
supply temporary status for five seconds.
The shared `IconScene` renders these layers for both native and free entries.
Persisted badge, progress and temporary-status preferences control rendering;
unavailable integration sources hide their corresponding editor controls.

`SystemStatus` collects battery, network-interface, CPU, memory, root-disk and
GPU readings where the backend exposes data. Collection runs on its existing
worker thread. GPU readings require a supported `gpu_busy_percent` sysfs node;
missing/invalid values remain unavailable. Bounded discovery precedes opt-in,
then visible status consumers enable the two-second sampling timer. An enabled
reading older than six seconds is unavailable. Explicitly selected unavailable
readings are identified as unavailable rather than given fabricated values.

Status entries use the existing segment transaction and exclusive ownership
rules. They are informational, and selecting a status segment is an explicit
choice. Standard Plasma applets remain the native-panel strategy for clock,
sound, Wi-Fi/Bluetooth controls and notification-center functions; Arch Dock
does not automatically add duplicate applets. Studio edits and the native/free
runtime consume the same persisted content preferences and capabilities.

`PanelWindow` reuses its content-revision transport and 100 ms coalescing timer.
Concealed panels defer rendered feedback while visible consumers continue to
update. With no visible status consumer, periodic status sampling stops; reveal
resumes demand and current content. Final integration measured 100 application
updates producing two global content revisions, within the retained one-to-two
range; global revisions also include status-provider changes.

Native visibility comes from the existing KWin watcher because compositor
hiding can leave Qt window/item visibility true. The read-only observation
requires a unique Plasma dock frame with matching dimensions and majority area
overlap with the applet host. Missing/ambiguous matches remain unavailable.
Existing ownership-token checks still govern all native mutations. The native
revision signal feeds the existing `hostConcealed` and presentation-controller
path, preserving a single lifecycle owner. The private discriminator verifies
actual KWin hiding, one terminal concealed report, unchanged widgets and reveal
of the same window.

Content snapshots can refresh a segment definition without changing its
requested presentation. `PanelSegment` therefore calls the existing guarded
presentation request instead of resetting the controller on every definition
notification. Resetting during hovered-entry visibility evaluation previously
caused hover loss to re-enter the controller's `surfaceState` binding. The
regression covers animated and reduced-motion refreshes, real preference
changes, preserved hover, and collapse after pointer exit, with binding-loop
warnings treated as failures. Initial state, transitions and native lifecycle
semantics remain owned by the existing controller.

The final Debug/AUTO build and full 75/75 CTest gate pass, including private
staged rendering/Studio, window actions and combined folder/segment/content
integration. The historical blocked checkpoints and final evidence are recorded
in `CURRENT_STATE.md`; private virtual Wayland results are not physical hardware
or release acceptance.

## Theme cards — AD3D-TASK-001

`PanelRegistry::themeCandidateForTheme()` is the one place a catalogue theme is
turned into a panel candidate. `themeCandidateForDefinition()` (Load, presets)
and `PanelWindow::resolvedThemeDefinitions()` (the cards) both use it, so a
card's `available`, `reasonCode` and `capabilityResolution` are exactly what
Load would decide. A theme whose style names no `rendererTier` adopts its
declared `capabilities.preferredRendererTier` on the panel and complete
layers; without that, the tier left by the previous theme kept asking for a
renderer the new theme never declared.

`SettingsEditorModel.rendererThemeCandidate()` draws a card in a fixed context.
The selected panel still supplies its entries and icons, but its angle, scale,
rotation, presentation, collapse, tilt, 3D camera, radius and renderer tier are
replaced by neutral values before the theme's own styles are merged, so a
theme that sets one of them keeps it. The radius is capped at 110 so a wide
platform's icons stay readable, and the tier is the one the theme resolved
with. The card preview is 110 pixels tall, like a preset card's.

## Preset cards — TASK-0040

Panel Preset and Icon Preset cards are drawn by the same `LivePanelPreview`
that draws theme cards and the Studio preview. There is no preset renderer.

- `PresetLibrary` builds one record per preset in the shape
  `PanelWindow::panelRendererConfiguration()` gives a live panel: the panel's
  runtime values, `capabilityResolution`, `effectiveRendererTier`,
  `iconStyleDefinition` and `animationProfiles`. Global settings are the schema
  defaults, so a preset previews the same on every machine. Host association
  and content fields are not runtime values and are absent from the record.
- A Panel Preset is drawn with the Icon Preset it recommends. An Icon Preset is
  drawn on a plain default dock that takes only its icon-layer settings.
- `SettingsEditorModel.presetRendererCandidate()` hands the record to the
  preview. It copies the record with `copyValue`, because a list that arrives
  from C++ is a Qt sequence and `LivePanelPreview` copies only real arrays as
  lists.
- A card is a still picture (`reducedMotion: true`). The selected preset plays
  its motion in the Studio preview unless reduced motion is enabled.
- An incompatible preset creates no scene. Its card states the reason and
  shows no stand-in picture.

`tests/ValidateStudioPreview.cmake` forbids `PanelScene`, `IconScene`,
`LayoutEngine`, `Canvas`, `Image` and `ShaderEffect` in `PresetCard.qml` and
`PresetBrowser.qml`, and forbids them any reference to `panelController`,
`panelRegistry`, `presetLibrary` or an Apply action. `preset-library-test`
instantiates the real card for all 30 built-ins and requires a non-empty,
repeatable picture at the tier the library reported, with no QML warning.

Known limitation recorded by TASK-0040, not changed by it: the Studio's own
panel preview and its theme cards pass the draft's `segments` list to
`LivePanelPreview` as a Qt sequence. `PanelScene.qml:196` then logs
`TypeError: Property 'some' of object [object Object] is not a function` for a
procedural linear panel whose segments have not been edited in that session.
The preset cards and the Icon Styles cards are not affected.
