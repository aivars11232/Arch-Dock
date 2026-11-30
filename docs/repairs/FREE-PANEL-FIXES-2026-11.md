# Free-panel fixes after 0.1.1-55 (29 November 2026)

On 29 November, after installing 0.1.1-55, the owner tested their free
panel "Circle" (a 3D ring wearing the Collective Hull decoration, Content
Empty) and sent six pictures of what needs fixing. They had not tested
the panels along the screen edges yet, so this list covers free panels
only; where a fix lives in code that edge panels share, edge panels keep
their old behaviour until the owner tests them.

The owner's pictures are kept in the audit folder
(`evidence/references/owner-2026-11-29-0.1.1-55-free-panels/`). Every
fault was first traced in the code and its history by read-only helpers
(workflow `wf_5a647f2f-16e`, each diagnosis checked by a second helper
trying to refute it) and reproduced on a private desktop that carries a
copy of the owner's Circle panel with test folders and applications in
place of theirs (`evidence/FREE-FIX-0155/` in the audit folder).

What the owner reported, and what the tracing found:

1. **Panels > Behavior is empty.** A Studio rule from 7 October still
   treated Empty panels as panels that take no drops, although Empty
   panels have held dropped folders, files and applications since
   27 October; and nothing hid a Behavior tab with nothing on it.
2. **Icon animations do not work on a 3D panel.** On a 3D panel the
   pointer was found on an icon by testing the picture as drawn, which
   the animation turns and moves; turning edge-on, the icon lost the
   pointer, stopped, snapped back and started again. Moves went into the
   ring instead of up the screen, the Glow animation lit nothing, and the
   Studio's preview never shows an animation started by the pointer.
3. **Holograms: rounded squares instead of light.** Not broken by 55:
   holographic stands alone are drawn as see-through stands of light, the
   same in 0.1.1-53, and Projector stands are rounded squares. The light
   rising from the panel comes with holographic icons (Icons > Hologram).
   Shown both, the owner chose the holographic icons with their light,
   "except for that overwhelming glow, the glow I should be able to
   regulate": the light's glow where it leaves the panel has no setting.
4. **Stand looks.** 3D stands were never tinted with their look's colour,
   a stand's glow washed out a light look's own light, "Same as the
   panel" copied a hidden glass platform instead of the panel as seen,
   and the panel's Platform, Plate and Pedestal looks were offered for
   stands, where they read as shapes.
5. **"Panel theme animations".** The lights the owner remembered moving
   were the hologram icons' light (their 29 October ring had holographic
   icons on); shown clips, they ticked that one. Nothing to change beyond
   item 3.

How the list is run: one piece per fault, each with its focused tests,
before and after pictures from the private desktop, this report, one
commit and push. Because the owner is testing now, the complete suite and
the recheck on a fresh clone built with one job run once, after the last
piece, for all of them together (as for the last two pieces of the
30 October list); then the package.

## 1. Panels > Behavior on Empty free panels

### Report 1

**What was wrong.** Panel Studio offers a panel's drop and folder settings
(Accept drops, Folder layout and the rows for each folder shape, the
folder animation's duration and easing, Expand folders on click, Always
show folder item names) only to panels that take dropped items. Its rule,
written on 7 October, counted launcher and hybrid panels only. Since
27 October an Empty panel holds the folders, files and applications
dropped on it, and its folders open with those settings, but the rule was
never brought along. Every other row of that page belongs to edge panels
(Visible, Visibility mode), and Show tooltips moved to Icons > Behavior on
13 October, so on an Empty free panel such as the owner's Circle the page
showed its heading and nothing else. New free panels start Empty, so every
new free panel had the blank page. 0.1.1-53 had it too.

**What changed.**

- An Empty free panel counts as a panel that takes dropped items, as its
  widget already does: its Behavior page offers Accept drops, Folder
  layout with the row of the chosen shape (Fan opening, Ring size or Along
  the dock reach), the folder animation's duration and easing, Expand
  folders on click and Always show folder item names.
- A Behavior tab with nothing on it is not shown (the owner's rule that a
  tab with nothing to change is not offered). Of the free panels this
  hides it only on a panel showing open applications alone, which takes
  no drops and opens no folders.
- Panels along the screen edges are unchanged. An Empty edge panel or bar
  also takes dropped items and lacks the same rows; that waits for the
  owner's test of the edge panels.

**Checks.**

- `panel-window-capability-test`, with a new case
  (`emptyFreePanelShowsItsBehaviorPage`): on an Empty free circle, flat
  and in 3D, the page shows exactly those seven rows, in that order; with
  Fan the Fan opening row takes the reach row's place; the values reach the
  widget; a free panel of open applications has no Behavior tab; the
  bottom edge panel keeps Visibility mode. Whole test passed (592 s). The
  new case fails on the code before this piece (the page had 0 of its 7
  rows) and passes on this piece's code.
- On the private desktop with the copy of the owner's Circle: Panel
  Studio > Panels > Behavior, before (the installed 0.1.1-55) and after
  (this piece), `evidence/FREE-FIX-0155/p1-behavior-before-after.png` in
  the audit folder.

**Risks.** None found: the rows were already saved for every panel and
already used by the folder openings; only their place in the Studio was
missing.

**Seen, not changed.** Icons > Notifications (application badges, task
progress, the five-second launch sign) is hidden on Empty panels by the
same old rule, although it acts on the applications an Empty panel holds.
The owner did not ask for it; it is left as it was.

## 2. Icon animations on 3D free panels

### Report 1

**What was wrong.** On a 3D panel Arch Dock found the icon under the
pointer by testing the icon's picture as drawn. An animation that the
pointer starts turns and moves that picture: Slow y turn turns it edge-on,
and then the pointer was no longer "on" it. The icon lost the pointer,
its animation stopped and it snapped back to rest, the pointer was on it
again, and the turn started over. On the private desktop with the copy of
the owner's Circle, a probe in the dock showed the hover switching off and
on again about twice a second while the pointer rested on one icon. Flat
panels test the icon's fixed square and were not affected. Three more
gaps on 3D panels: an animation's moves (Bounce, Elastic, Spring, Float,
Wave, Jump, Orbit, Spiral, Shake along the path) went along the tilted
ring, so they looked short and went partly into the ring instead of up
the screen; the Glow animation lit nothing on a panel without stands; and
Panel Studio's preview takes no pointer, so an animation started by the
pointer never played there, flat or 3D. None of this changed in
November: 0.1.1-53 had it too.

**What changed.** For free panels:

- The pointer finds a 3D icon at its picture's resting square, as on a
  flat panel, so an icon that turns, moves or grows keeps the pointer and
  its animation plays through. The icon's input square (where its tooltip,
  menu and folder opening stand) stays still too.
- An animation's moves go across and up the screen, as on a flat panel.
- The Glow animation lights the icon's own glow (the Icons > Glow halo).
  The 3D view keeps its glow pass ready while the chosen animation can
  glow, so it is not switched on and off at every hover.
- On Icons > Behavior of a free panel, with an animation the pointer
  starts, the Studio's preview shows one icon as under the pointer, so the
  chosen animation plays there.
- Edge panels keep their old behaviour in the shared 3D code until the
  owner tests them. One guard there changes nothing seen: when a 3D
  preview turns into an edge panel, the scene no longer reads the edge
  panel's frame a moment before it is worked out (a warning seen in the
  tests since October, more often with this piece's code).

**Checks.**

- `decoration-3d-smoke` (real graphics in a private compositor), new check
  `freePanelIconsKeepThePointerAsTheyMove` on a free ring tilted 50°:
  turned edge-on by Slow y turn, the icon still has the pointer at its
  resting square and that square stays still; a hop goes up the screen
  without moving into it; the Glow animation started by the pointer lights
  the icon's own glow, with the view's glow pass ready before and after.
  It fails on the 3D scene before this piece (the edge-on icon lost the
  pointer) and passes now.
- `panel-window-capability-test` passed (598 s), with a new case
  (`studioPreviewPlaysHoverAnimations`: the preview's hovered icon only on
  a free panel's Icons > Behavior with an animation the pointer starts;
  not on another page, another trigger, no animation, or a bottom edge
  panel).
- Passed: `rendering-import-smoke` (its first run stopped at the known
  race of its own set-up that also stopped it on 12 and 30 October, when
  it reads a free panel's revision too early; the rerun passed),
  `renderer-capability-software-test`, `requested-icon-motions-test`,
  `dock-entry-motion-contract-test`, `motion-channels-test`,
  `icon-scene-test`, `folder-anchor-smoke`, `folder-interaction-smoke`,
  `window-interaction-smoke`, `runtime-ui-interaction-smoke`.
- On the private desktop with the copy of the owner's Circle, Slow y turn
  on Hover at speed 0.2, the pointer resting on one icon for about twelve
  seconds: the probe counted the icon's hover switching 12 times before
  (installed 0.1.1-55) and twice after (when the pointer came and went);
  the stills, `evidence/FREE-FIX-0155/p2-hover-before-after.png` in the
  audit folder, show the turn snapping back before and running on after.

**Risks.** The raised or grown part of a 3D icon outside its resting
square no longer takes the pointer, as on a flat panel. While Glow is the
chosen animation (or reduced motion is on), a free 3D panel keeps its glow
pass on even when no icon glows: a little graphics work, chosen over
switching the pass at every hover.

**Seen, not changed.** Every change made in Panel Studio starts the icons'
animations over (only while editing). Icons in glass bubbles on a 3D panel
never turn (they face the viewer by design). 3D edge panels have the same
pointer fault; it waits for the owner's edge test.

## 3. The hologram light's glow, set by the owner

### Report 1

**What was wrong.** Shown three ways of holograms on their Circle, the
owner chose holographic icons with their projector light, "except for that
overwhelming glow, the glow I should be able to regulate". The glow they
mean is where each light leaves the panel: there the light is drawn at
more than twice white and its lens adds to it, and on a 3D panel the view
spreads everything brighter than white round it as glow. Icons > Hologram
has a Glow setting, but it sets the icons' own halo; the light's glow
followed only Light strength, which dims the whole light with it. So the
light's glow had no setting of its own, against the owner's rule that
every glow gets its intensity and its reach.

**What changed.**

- Icons > Hologram > Projector light has two new settings after Light
  strength: **Light glow** (none to 1.5) and **Light glow reach** (0 to 1),
  shown while the light is on, the reach only while the light glows.
- Light glow keeps the light's and its lens's brightest part at that share
  of its strength, in its own colour: at 1 they are drawn exactly as
  before, at none the light keeps its shape, colour and motion and nothing
  round it is lit. Above 1 the light glows more and so does the soft light
  round the lens; the lens's own bright middle stays as at 1. Light glow
  reach widens the soft light round the lens and, on a 3D panel, the
  view's glow while the light glows. Both act on flat and 3D panels.
- Their first values draw the light as before (glow 1, reach 0), so
  nothing changes until the owner moves them.
- They sit with the projector light, so an edge panel's Icons > Hologram
  page offers them too; their first values change nothing there.

**Checks.**

- `decoration-3d-smoke`, new check `hologramLightGlowFollowsItsSetting`
  on a still ring of holographic icons and their light: at Light glow 1,
  2482 pixels near white; at none, 923 (what is left is the icons
  themselves, which their own Glow sets). On the drawing before this piece
  the setting changed nothing (2482 and 2411) and the check fails. Light
  glow reach widens the view's glow only while the light glows.
- `icon-scene-test`: a flat panel's light and lens take both settings and
  their shaders still build. `hologram-look-test` and
  `panel-settings-schema-test`: first values 1 and 0, limits 0 to 1.5 and
  0 to 1, kept through saving. `panel-window-capability-test` (567 s): the
  rows show with the light and go without it.
- Passed as well: `rendering-import-smoke`, `platform-geometry-test`,
  `panel-capability-resolver-test`.
- On the private desktop with the copy of the owner's Circle, holographic
  icons and their light: the 0.1.1-55 code, then this piece at Light glow
  1, 0.5 and none, `evidence/FREE-FIX-0155/p3-light-glow.png` in the audit
  folder. At 1 it is drawn as before; at 0.5 the bright spots where the
  light leaves the ring are smaller; at none they are gone and the light
  still rises.

**Risks.** None found: until the owner moves them, the light is drawn as
before.

**Seen, not changed.** On the private desktop a holographic ring stood
about 60 px higher with the installed 0.1.1-55 than with a test build of
the same code (a test build of the plain 0.1.1-55 code too), so it comes
from neither this list nor the owner's panel; left as it is.

## 4. Stand looks

### Report 1

**What was wrong.** On the owner's 3D Circle the Neon stands were pale
blue discs with white stripes, "Same as the panel" did not look like the
panel, and the Look list offered Platform, Plate and Pedestal, which read
as shapes. Traced in the code, none of it changed in November; 0.1.1-53
drew the same:

- 3D stands were never tinted with their look's colour. Most look pictures
  are grey patterns that the panel tints with the look's colour; a 3D
  stand multiplied them by white. A stand's glow also replaced a light
  look's own light (Neon's tubes, Plasma, Lightning) with one flat colour
  over the whole stand: Neon became a pale blue disc with white stripes.
- A saved glow was still drawn on looks where Panel Studio hides the glow
  (Organic, Pedestal, Lime, River).
- "Same as the panel" copied the platform hidden under a decoration
  (glass, here) instead of the decoration the panel is seen wearing, and
  on an undecorated 3D panel it shared the band's own texture, which is
  laid seven to ten times round the band, so each stand showed it squeezed
  into streaks.
- Platform, Plate and Pedestal are the panel's own looks that draw a flat
  panel as a raised slab; they were copied into the stands' Look list,
  where they read as shapes (a stand has its form in Shape, and Plate is
  also a shape).
- On flat stands, River, Magma and an imported picture were tinted over,
  which a flat panel wearing them is not.

**What changed.**

- A 3D stand in a look of its own takes that look's colour, as a 3D panel
  in that look does, unless a colour is chosen; Lightning, Aurora, River,
  Magma and pictures keep their own colours.
- A glowing stand keeps a light look's own light; its halo comes from its
  glow as before.
- No glow is drawn where Panel Studio offers none, flat and 3D.
- "Same as the panel": on a panel wearing a decoration, the stands wear
  the decoration's body as it is worn (for the owner's Circle the black and
  gold marble), unlit as it is on the panel and at most half metal, since a
  stand is lit by the scene and not by the decoration's own light (fully
  metal, the black marble showed nothing at all); a stand's glow takes the
  decoration's lights' colour (the hull's green) unless one is chosen. On
  an undecorated 3D panel, the panel's look with its picture laid once
  across the stand (Lightning's and Aurora's moving skies stay shared).
- The stands' Look lists (stands and folder stands) no longer offer
  Platform, Plate and Pedestal. A stand that wears one keeps it, listed,
  until another is chosen; saved panels and profiles are unchanged.
- Flat stands in River, Magma or a picture are not tinted over.
- Stands on edge panels and bars are drawn by the same code, so they get
  the same looks; nothing else of the edge panels changes.

**Checks.**

- `decoration-3d-smoke`, new check `standsWearTheirLook`: Neon stands in
  Neon's cyan with their own light kept under a glow; Lime with no glow
  though one is saved; Same as a glass panel with the glass picture laid
  once, not the band's texture; Same as Collective Hull in black and gold
  marble with the marble's picture, half metal, and the hull's green for
  the glow. It fails on the drawing before this piece (the Neon stand was
  not tinted) and passes now.
- `icon-scene-test`, new case `test_standLooksKeepTheirColoursAndGlow`
  (flat): no glow on Lime or on Same as an Organic panel, glow on Neon and
  Same as a Glass panel, River in its own colours. It fails before this
  piece (Lime glowed) and passes now.
- `panel-window-capability-test` (593 s), new case
  `standLooksLeaveOutPanelForms`: the stands' and folder stands' Look lists
  without Platform, Plate and Pedestal, and a stand wearing Plate keeps it.
  It fails before this piece (Platform offered) and passes now.
- Passed as well: `studio-truth-matrix-smoke` (463 s), `rendering-import-smoke`.
- On the private desktop with the copy of the owner's Circle, disc stands
  in every look, before (installed 0.1.1-55) and after:
  `evidence/FREE-FIX-0155/p4-stand-looks.png` in the audit folder.

**Risks.** Every 3D stand in a look whose picture is a grey pattern
changes colour (to its look's colour, as its panel wears it); that is the
fix. A saved glow on Organic, Pedestal, Lime or River stands no longer
shows, as Panel Studio already hid it.

**Seen, not changed.** Neon on a stand stays straight glowing lines across
it, as its picture is drawn on a panel; glowing rings round a stand's edge
would be a new look. A flat panel wearing a decoration still gives "Same
as the panel" stands its flat look (the owner's panel is 3D).

### Report 2: "Same as the panel" wears the whole decoration

**What the owner said.** After Report 1: "Same as panel should look same
as panel, meaning the pedestals theme should be exactly same as panels
theme, if it's borg ship on panel, then it should be borg ship on
pedestals theme", and: "Borg ship on the panel means Borg ship on the
stands (same plates, greebles, pipes, green stripes, pulse). Piece 4 only
copied the marble and light colour."

**What was wrong.** Report 1's "Same as the panel" gave a stand on a
decorated panel only the decoration's body material (the black and gold
marble) and its light colour for a glow: a plain marble disc, nothing of
the hull's plates, details, pipes or lights.

**How it was worked out.** A read-only design workflow (`wf_543de532-6a3`:
four readers of the decoration baker, the 3D and flat decoration and the
stands, then three designs written independently) weighed three ways:
sampling the panel's own band under each stand, putting a baked piece's
own solid on each stand, and laying one baked piece on each stand's own
shape. The owner's Circle turns (clockwise, its icons travelling round
the ring), so a stand showing the band under it would show the pattern
sliding across it; a baked solid is a slab three times as thick as a
disc stand. The third way was chosen, as one of the designs also
proposed.

**What changed.**

- A free 3D panel's stands in Same as the panel wear the panel's
  decoration itself: one short straight piece of it, worked out once for
  all the stands with the panel's own decoration, colours (the owner's
  marble included) and band width, so its plates, greebles and pipes are
  the panel's size. It has no icon places, so the hull's lit green grille
  lies across each stand's middle, with the pipes and their clamps beside
  it and the green dashes and stars where their rhythm falls.
- Each stand wears it through the panel decoration's own lighting (the
  same maps, metal, relief shading, studio reflections and light groups),
  laid from above along the band under the stand; the stand's sides wear
  what the hull is made of at their edge, as the panel's walls do.
- The stand's top is cut finely and rises and sinks with the hull's
  relief as real geometry, from the height of the hull's plates; the
  rim of the top stays put, so the sides meet it with no gap. The icon
  floats as far over the relief as it did over the plain top. The cut
  takes at most three quarters of what the rest of the 3D view leaves
  under its triangle limit (a ring of up to about eight icons gets the
  full cut), so more icons never push the panel back to flat; with too
  little left the top is not cut and its relief is drawn by light only.
  The count of the view's triangles now includes a stand under every
  icon; before, stands under icons without tiles were left out.
- No light runs down a stand's sides: the hull's green lights show on its
  top and bevel only, as the owner ruled for decorations' walls.
- The stands' lights are as bright as the panel's at every moment, so they
  pulse with them. The piece holds still while a stand turns (Spin,
  Float), so Float's quarter turn never makes it jump.
- A stand wider than the band wears the piece smaller, to stay inside it.
- Panel Studio hides a stand's Colour and Opacity while stands wear the
  decoration (its own colours; solid), unless an opened folder's stands,
  drawn flat, still take them.
- Until the piece is worked out (a moment after the panel's own bake),
  the stands wear the body as in Report 1, whose picture is let go once
  the piece shows. A decoration with no picture of its own lends the
  stands none, never the platform hidden under it. A stand whose Texture
  is a look of its own (saved before the Look and Texture became one
  setting) keeps that look.
- A holographic Same as the panel stand on a decorated panel stays light,
  now in the decoration's light colour (the hull's green); Report 1 had
  turned it white, its marble's tint.
- Not changed: Projectors (their own metal), edge panels and bars (until
  the owner tests them), an opened folder's stands and flat panels, which
  keep Report 1's look.

**Checks.**

- `decoration-3d-smoke`, new check `standsWearThePanelsDecoration` on a
  free ring wearing Collective Hull in black and gold marble with six disc
  stands: every stand wears the one piece, baked from the panel's own
  decoration and marble; its top is cut finely and the icons float over
  its relief, within the full share of the triangle limit, the body's
  picture let go and no lights on its sides; its lights' level equals
  the panel's at eight moments across the pulse, which moves; in the
  picture the stands carry the hull's green lights, which plain stands
  do not; a stand with a Texture of its own keeps it; a holographic stand
  keeps its light, in the hull's green. It fails on the code before this
  report (the stands never wear the decoration).
  `standsWearTheirLook` keeps Report 1's other looks.
- `platform-geometry-test`, new case `test_pedestalTopsCutForADecoration`
  (disc, hexagon, cube, ring, column, star): only the top is cut, only its
  inside may move, every point where a side meets the top stays put, and
  a top cut too coarsely does not move at all.
  It fails before (no such cut).
- `panel-window-capability-test`, new case
  `standsWearingTheDecorationHideColourAndOpacity`: the rows go on a
  decorated 3D free panel's Same as the panel stands, come back with
  another look, with folder stands taking them, and on a Projector. It
  fails before (Colour shown).
- The focused set: `decoration-lighting-test`, `decoration-scene-test`,
  `panel-decoration-test`, `platform-geometry-test`, `icon-scene-test`,
  `decoration-3d-smoke`, `rendering-import-smoke`,
  `panel-window-capability-test`, `studio-truth-matrix-smoke` (results in
  `evidence/FREE-FIX-0155/stand-decoration-tests-3/` in the audit folder; all passed).
- On the private desktop with the copy of the owner's Circle, disc stands
  in Same as the panel, the owner's stand glow kept, before (Report 1) and
  after: `evidence/FREE-FIX-0155/stands-same-as-panel-before-after.png`;
  the owner ticked it ("Good"). The final code, with the rim kept still,
  no light down the sides and the triangle share, against the ticked
  look: `evidence/FREE-FIX-0155/sd-final-check.png` (the same look). Ten
  frames 0.7 s apart
  (`evidence/FREE-FIX-0155/sd-pulse-1/`): the stands' grilles and the
  band's are brightest in the same frames, every 2.8 s, the hull's pulse
  (also as a short clip, `evidence/FREE-FIX-0155/stands-pulse-with-panel.webm`).

**Risks.** The stands' tops run the panel decoration's lighting, heavier
than a plain stand's, and the piece is one more small job on the
decoration worker; neither was measured on the owner's computer (the
queued lighter-GPU task measures such costs). A stand wearing the hull
cannot be see-through.

**Left for later** (from the design workflow's plan, none needed for the
look the owner ticked): the same for flat panels, an opened folder's
stands and holographic stands (the piece drawn as light); placing the
piece so a green dash always crosses each stand; a wider band, not a
smaller pattern, on stands wider than the band; one mesh shared by all
the stands; faceted stands turning with their piece. The owner chose to
have the package first (29 November); flat panels are the next piece.

### Report 3: "Same as the panel" everywhere a stand follows the panel

**What the owner said.** On 30 November the owner sent the rule again:
"Same as panel should look same as panel, meaning the pedestals theme should
be exactly same as panels theme". Asked whether that meant the places
Report 2 had left out, they chose "Do all of it now" before the package.

**What was left.** On a free panel wearing a decoration, Report 2's stands
wore it only on 3D panels. A flat panel's stands showed the flat look, an
opened folder's stands showed plain glass (no look was passed to the folder
window at all, a gap older than this list), and a holographic stand was
one colour of light.

**What changed.** The same design as Report 2, worked out by a read-only
design study and four read-only maps of the code (workflows
`wf_543de532-6a3`, `wf_6c067b98-aad`):

- **Flat panels and opened folders.** One short piece of the panel's
  decoration is lit for the stands drawn flat in each window (the panel's
  own, the folder window's for the folder stands' Shape and size), cut to
  the outline of a stand's top (the decoration engine now takes such an
  outline and cuts every picture, the cast shadow and halos included, to
  it, keeping only that box), and laid on each stand's top exactly as the
  stand is drawn, seen from its view angle. Its lights are as bright as the
  panel's at every moment, so they pulse together. The stand's sides wear
  the decoration's body, also on shapes with no flat top (a dome, an orb).
  A round stand's piece holds still while the stand turns; a faceted
  one's turns with it, so on flat stands Float now turns on smoothly
  instead of snapping back each loop (a pre-existing jump on hexagon and
  star stands is gone with it).
- **Opened folders take the panel's look.** Their stands in the panel's
  look wore glass whatever the panel wore; they now wear the panel's own
  look, or its decoration when it wears one, on flat and 3D panels. The
  children's icon tiles are unchanged.
- **Holographic stands** wear the same piece made light, the hull's own
  colours kept, as the panel's decoration is drawn when it is a hologram;
  their lights stay still, as there.
- Panel Studio hides a stand's Colour and Opacity wherever stands wear the
  decoration, flat or 3D, solid or as light, and an opened folder's own
  Colour and Opacity when its stands in their own style wear it; what is
  hidden no longer applies either.
- The decoration's body as stands wear it now carries the material's own
  tint, as the panel's bake does (a rose-gold body came out untinted).

**Checks.**

- `panel-decoration-test`, new cases `test_standPieceIsCutToTheStandsTop`
  (a lit piece over magenta: its middle covered, the band past the top cut
  away, its lights following the panel's, none for a top that is not flat)
  and `test_flatStandsWearThePanelsDecoration` (a flat decorated free
  panel's stand wears the piece, its lights as bright as the panel's at
  four moments, its sides in the hull's marble; a stand in a look of its
  own keeps it).
- `folder-expansion-test`, new case
  `test_trackHostStandsWearThePanelsDecoration`: an opened folder's
  stands wear the piece with the panel's levels, and without a decoration
  the panel's look, not glass.
- `icon-scene-test`, new case `test_standWearsTheDecorationsBody`: a dome
  stand wears the body on its sides with no piece; a saved colour and
  opacity do not apply.
- `platform-geometry-test`, new case `test_pedestalTopOutlines`: the top
  outlines of a disc, ring (with its hole), hexagon and star, none for an
  orb or a dome.
- `decoration-3d-smoke`, `standsWearThePanelsDecoration` now also checks
  that holographic stands wear the piece made light, with the body's
  picture let go.
- `panel-window-capability-test`'s
  `standsWearingTheDecorationHideColourAndOpacity` now also checks flat
  panels, holographic stands and folder stands in a style of their own.
- On the private desktop with the copy of the Circle (its folder opened,
  flat, and holographic), before and after:
  `evidence/FREE-FIX-0155/same-as-panel-everywhere-before-after.png`.
- Each new check fails on the code before (`places-on-old-code`: the
  flat piece is not there, folder stands wear glass, the dome's sides
  keep their own look, no top outlines, holographic stands wear no piece,
  Panel Studio still shows the colour), and the focused set passes on the
  new code (`places-tests-1`).

**Risks.** Each flat stand shows its piece through a few small pictures
of its own (cut to its top, so a few kilobytes each); the lights' level is
followed at each step of the panel's clock while a window is shown. Very
thin lines (the hull's dashes) are drawn smaller on a flat stand's top
than on the band and may shimmer slightly as a stand bobs. Edge panels and
bars still keep their own look until the owner tests them.

## 5. Review of pieces 2 to 4

### Report 1

After piece 4 a read-only review (workflow `wf_19e6b1f5-79d`: four
reviewers, then each finding checked by a helper trying to refute it)
went over the four commits. What held up, and what changed:

- **An icon's glow counted twice.** A 3D free panel counts its icons whose
  animation lights their glow, to keep the view's glow pass on while one
  does. An icon made while already glowing could be counted twice, keeping
  the pass on for good. Each icon is now counted once, however its glow
  starts, and let go of once.
- **The Glow animation widened every glow.** With the Glow animation
  chosen, the view's glow reached as far as the icons' Glow reach all the
  time, so the hologram light, its lens and a decoration's lights were
  drawn with a halo about eight times wider even while no icon glowed.
  Now the halo reaches that far only while an icon glows; the room kept
  round the view stays as large as the animation may need, so a glow lit
  by the pointer never resizes the view (a resize can lose the pointer).
- **Light glow reach showed the lens's square.** The soft light round a
  projector's lens is drawn on a square round it; with a long Light glow
  reach it was still bright at the square's edge, so the edge showed.
  The square now grows with the reach (the lens itself keeps its size)
  and the light fades out before its edge, flat and 3D.
- **A chosen colour was lost on flat River and Magma stands.** Piece 4
  kept them in their own colours, but also when a colour is chosen, which
  Panel Studio still offers; they take the chosen colour again, as 3D
  stands do.
- **Words.** The lens's bright middle stays as at Light glow 1 above 1
  (the soft light round it grows); section 3 now says so.

Refuted by the second look: a stand's texture look differing from its
material look (Panel Studio cannot set them apart since 13 October), and
holding the glow's reach for the Glow animation being a fault in itself
(the view's room is kept for it; only the halo now follows what is lit).
The "Same as the panel" findings are superseded by its redo (section 4,
Report 2).

**Checks.**

- `decoration-3d-smoke`, `freePanelIconsKeepThePointerAsTheyMove` now
  also checks the Glow animation: nothing counted and three glow levels
  at rest, one icon counted and six levels while it glows, back to none
  and three after, and the view's margins the same all the while; on the
  code before these fixes it fails (six levels at rest).
  `hologramLightGlowFollowsItsSetting` checks that the lens's square
  doubles at Light glow reach 1.
- `icon-scene-test`: the flat lens's room grows by half at reach 0.5 while
  the lens keeps its size (fails before); new case
  `test_chosenColourTintsAStandInItsOwnColours`, a red River stand read
  from its canvas (blue against red 1.37 before, the fix brings it under
  half; fails before).
- `rendering-import-smoke` passed. `panel-window-capability-test`'s
  `studioPreviewPlaysHoverAnimations` now also checks that the preview
  itself shows its icon as under the pointer.

## 6. An opened folder's names

### Report 1

**What the owner said.** On 30 November, looking at an opened folder on
the copy of the Circle, the owner circled a child's name ("alpha"):
"What's with the weird font? That must be fixed too."

**What was wrong.** Every word an opened folder draws over the desktop
(its children's names, its notice, and in the folder popup its title,
notices and selected name) and the hint under a 3D panel being turned
were drawn with a hard dark outline round each letter, which makes small
letters look blotted; the same since these labels were written. The
names over their icons (children on the far side of a tilted ring) also
sat on the top edge of their tiles: such a child's cell is drawn
smaller, but its icon keeps its size round the cell's middle, so the
icon reached over the cell's top, where the name was placed.

**What changed.**

- These words are now drawn as Plasma draws the names under the
  desktop's icons: white letters with a soft black shadow under them
  (`DesktopLabel`, made by the method of Plasma's own desktop label,
  `ShadowedLabel`: the same shadow from Qt's compatibility effects, which
  the package now names among its needs, `qt6-5compat`; Plasma's own
  libraries bring it already). Arch Dock's drawing module stays apart
  from Plasma, so it carries this label itself. Words that stayed on one
  line before still do. They stand on whole pixels, as the desktop's
  names do, so the letters stay sharp (the label is drawn through its
  shadow's picture).
- A name over its icon now keeps clear of the icon as drawn, its tile
  included (the icon now tells how far it reaches, `restingReach`); the
  folder's window grows to hold it. Names under their icons are where
  they were.

**Checks.**

- `folder-expansion-test`, new cases
  `test_trackWordsAreTheDesktopsAndClearTheirIcons` (four far children
  drawn at 0.6: each name on whole pixels, ending above its icon's tile
  and inside what the opening draws; no word with an outline, each shown
  word the desktop label with its shadow; the empty folder's notice too)
  and
  `test_popupWordsAreTheDesktops` (the popup's title, notices, names and
  selected name).
- `rendering-import-smoke`: the 3D panel's turning hint has no outline
  and draws its shadow.
- `rendering-module-host-neutral-test` now also reads the folder files and
  the label for anything of Plasma's. The first complete run of this list
  caught the first version of this fix, which used Plasma's label itself
  from the 3D panel's file (`suite-2`: 155 of 157, this and the known
  `path-travel-smoke`); the label was then made in the module.
- Each new check fails on the code before (`names-on-old-code`,
  `names-on-old-code-2`: the popup's title outlined, child 0's name ending
  at 141.6 px below its tile's top at 135.6 px, the hint's style), and the
  focused set passes on the new code (`names-tests-3`, `names-tests-4`).
- On the private desktop with the copy of the Circle, its folder opened,
  before and after:
  `evidence/FREE-FIX-0155/folder-names-font-before-after.png`
  (`names-before`, `names-after-3`); the owner ticked the first after
  picture (`names-after-2`, "Much better"). The letters between pixels and
  on whole pixels: `folder-names-whole-pixels-4x.png`.

**Review.** A read-only review (workflow `wf_53ec7147-528`: three
reviewers, each finding checked by a helper trying to refute it) found
that the shadow's picture made the letters slightly soft where a name
stood between pixels; names now stand on whole pixels. The folder
window's planner, which picks where the children may stand clear of the
screen's edge and of other free panels, still allows for a name over its
icon where it was before, a few pixels lower than it is now drawn for a
far child; the reviewers disagreed whether to change it (allowing for
the higher name would push such children further out where there is no
room, and the planner already allows this much for names under a
stand), so it is left as it was. A name under a far child running into
its tile was refuted: that rule is unchanged, and with the default tiles
they only meet.

**Risks.** Each name is drawn through a small picture of its own (as the
desktop's names are), a few kilobytes each, at most 48 in a folder. Only
where a folder opens squeezed against the top of the screen or another
free panel can a far child's two-line name reach a few pixels past what
the planner allowed for.

**Seen along the way.** On the private desktop the Circle's ring settled
24 pixels lower with the stands' commit (a380e40) than before it
(8fda915) and than with this fix, in every run (two each); taking back
only the 3D panel's hint label (never shown unless the panel is being
turned) gave the 24 pixels back. The panel's saved place was the same in
every run. The likeliest reading is that a free 3D panel's widget briefly
asks for more height while it loads and Plasma's desktop keeps a widget
grown at start-up, so how long the 3D panel takes to load decides it.
Nothing was changed for it; if the owner's Circle is ever seen sitting
lower after a restart, this is where to look.

## 7. The whole list: suite and recheck

### Report 2

**Complete suite.** On `95c2a3e` (every piece of this list, the folder
names included), one test at a time on the working build: 156 of 157
passed in 3212 s. `path-travel-smoke` failed at the same gate as in
0.1.1-55's suite and before this list (`visibility-window.py
--interaction-matrix`), not from this list. The run before it, on
`9ef071b`, also failed `rendering-module-host-neutral-test`, which caught
Plasma's own label imported into the shared drawing module; `95c2a3e`
fixed that (section 6). Logs: `evidence/FREE-FIX-0155/suite-1`
(`8fda915`), `suite-2` (`9ef071b`), `suite-3` (`95c2a3e`).

**Recheck on a fresh clone.** `origin/main` at `95c2a3e`, cloned fresh
(nothing copied from the working build), built with one job (1794 s),
and the thirteen tests this list's pieces name, one at a time: 13 of
13 passed in 22 minutes, and all 1141 committed files are the same
in the clone and the workspace. Logs: `evidence/FREE-FIX-0155/recheck/`.

**Released.** 0.1.1-56 carries this list. With the owner's OK it was
signed and published on GitHub on 30 November as the first release with
the Update button (latest and immutable; the release checklist records the
steps), so an Arch Dock 0.1.1-55 offers it under Panel Studio > Updates.
Edge panels and bars keep their old behaviour until the owner tests them.
