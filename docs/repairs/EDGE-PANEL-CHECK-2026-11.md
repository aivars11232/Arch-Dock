# Edge panels and bars: check of 30 November 2026

The owner asked, after the free-panel list was released in 0.1.1-56, for a
check of everything an edge panel does: the panels along the top, bottom,
left and right edges, and Arch Dock's own bars where they share the same
code, with the free panels as the reference. Nothing was fixed. This report
lists what is wrong, worst first, says which faults are old and which came
from recent changes, and proposes a fix for each. The owner decides which
fixes to do.

**Owner's note after seeing the pictures (30 November):** the bottom panel
in 3D with deformed stands "have to be fixed" (fault 2).

How it was checked:

- **Read-only code trace.** Eight helpers read the code, one each for looks,
  stands, icons, holograms, folders, Panel Studio, hiding and restarts, and
  what recent changes did to edge panels (workflow `wf_968c9faa-374`). Every
  fault they reported was then checked by a second helper trying to refute
  it. None of the 53 checked faults was refuted; some were made smaller or
  corrected. The six faults first seen on the test desktop were traced and
  checked the same way (workflow `wf_e3c0c3dd-24a`).
- **Private test desktop.** A plain Plasma desktop in its own private
  session, with a copy of the owner's Arch Dock settings: the three edge
  panels (bottom, top, side) switched on, the Circle beside them, test
  folders and system applications in place of the owner's own. The owner's
  real desktop, Plasma layout and files were not touched; every run checked
  that the owner's settings file was unchanged. Bars were checked on a
  private desktop of their own.
- **Older Arch Dock for comparison.** The same steps on 0.1.1-53 and 0.1.1-49
  told old faults from new ones.

All pictures are test views of the private desktop, labelled TEST VIEW, in
the audit folder `evidence/EDGE-CHECK/` (`/mnt/F/archdock-audit-2026-10-08/`).
The sheets named below are in `evidence/EDGE-CHECK/report/`; the runs
behind them are in the folders beside it.

## In short

- **45 faults: 9 serious, 23 of middle weight, 13 small ones** (six of them
  from a last completeness pass). The worst: edge
  panels react to the pointer on only part of their length; in 3D, stands
  are drawn several icons wide; moving a panel from the bottom to a side
  makes it as thick as it was long; a switched-off panel with stands stays on
  the screen; a panel that hides loses its holographic icons; Ring folders
  show only some of their items.
- **Old or new.** Most faults are older than November. The edge 3D work of
  26-27 October (0.1.1-50) brought the pointer fault and most 3D faults; the
  holograms of 30 October (0.1.1-54) made hiding panels lose their icons.
  From November: breakage step 2 (26 November) made 3D edge panels lose High
  render quality and made a KWin restart able to turn "Hide for maximized
  windows" into Always visible for good; step 1 (25 November) carried an old
  edge fault over to Bring back; the free-panel fixes (29-30 November) kept
  edge panels on the old stands on purpose. None of the November changes
  broke what an edge panel draws.
- **The three known leftovers** from the free-panel list are all real (see
  the section on them).

## Serious faults

### 1. Edge panels react to the pointer on only part of their length

**What you see.** After Arch Dock or Plasma starts, an edge panel reacts to
the pointer only near its start: the first one or two icons of a top or
bottom panel, the top end of a side panel. Over the other icons nothing
happens: no magnification, no name, no hover animation, and a click does
nothing either. Switching the panel off and on does not help. Changing its
size brings the pointer back, but only up to the size it had before.
Plasma's own panels, Arch Dock's bars and free panels are fine.

**Where.** Every Plasma-held edge panel, all four edges, flat and 3D.

**Picture.** `01-pointer.png`: the pointer resting on the bottom panel's
third icon. Released code: nothing. The same panel in a test copy that
leaves Plasma's panel background on: the icon grows and shows its name (the
light strip behind it is Plasma's own panel, which Arch Dock normally
hides).
The probe logs are in `pointer-matrix-1`, `pointer-matrix-2`,
`pointer-plasma-control` (Plasma's own panel reacts in the same session),
`pointer-keep-background` and `pointer-old-049`.

**Why.** Plasma 6.8 takes a panel's pointer area from its own background
picture. Arch Dock turns that background off, so that Plasma's white panel
does not show behind the dock. With no background, Plasma uses the panel's
size at that moment, measures it just before the panel grows, and never
measures again; the panel grows when its icons arrive after start. Read in
Plasma 6.8.3's own code (`shell/panelview.cpp`, `updateMask` and
`positionAndResizePanel`).

**Since.** 26 October (`12e5b1a`, the commit that removed Plasma's panel
from behind edge panels), in every package from 0.1.1-50 to 0.1.1-56.
0.1.1-49 reacts on the whole panel.

**Proposed fix.** Keep Plasma's background off and give the panel window
its pointer area again, the whole window, after every size change. Arch
Dock already has a part that does this for its bars and its see-through
window (`WindowInputShape`); use it in `plasma-dock-widget/contents/ui/
main.qml` beside `holdPlasmaPanelBackground`. Add a test that hovers the
last icon right after the panel grows: the folder test sets the panel's size
before it clicks, and that hides this fault.

### 2. 3D edge panels and bars: stands drawn several icons wide

**What you see.** With an edge panel or bar tilted in 3D and stands on, the
stands are drawn up to six times too big: they stand on their rims, overlap
and run far past the panel's ends. On a top panel the icons on stands are
pushed off the top of the screen; on side panels they drift along the
panel. The same stands on a flat edge panel sit small and neat under each
icon. The owner saw this and said it has to be fixed.

**Where.** Edge panels and bars with 3D on, all four edges, every stand
shape.

**Picture.** `03-3d-stands.png` (top, bottom and right panels in 3D with
disc stands; the same without stands; the flat panel; a bar in 3D).

**Why.** A 3D edge panel is seen through a camera very close to its thin
tilted plate. Each stand is turned to face the camera along its own line of
sight, a rule written in October for free panels, where the angle stays
small. On an edge panel the stands near the ends are seen almost from the
side (up to about 70 degrees), so they are stood on their rims and lifted
toward the camera, which draws them several icons wide. Separately, an icon
on a stand is placed by the free panel's rule, which on a top or side panel
points away from the plate.

**Since.** 26 October (`12e5b1a`, edge panels in 3D, which met the stand
turn of `006f554`, 13 October). In every package from 0.1.1-50.

**Proposed fix.** On edge panels and bars, lay every stand flat on the plate
under its icon instead of turning it toward the camera, and place the icon
on its stand from the plate's real face, as edge holograms already are
(`optional3d/PanelScene3D.qml`, edge branches only; free panels unchanged).
Fit stands to the plate's thickness as a flat edge panel does. Pictures
before and after on every edge.

### 3. Moving a panel between a top or bottom edge and a side edge makes it as thick as it was long

**What you see.** Panels > General > Edge: moving the top panel to the left
makes a left panel 720 px thick. Its icons float in its middle, about
370 px from the screen edge, with no look behind them; Plasma keeps that
much of the screen for it, and a free panel is pushed aside.

**Where.** Every Plasma-held edge panel and, by the same rule, every bar;
also when a profile or the Edge setting of a saved profile's panel does it.

**Picture.** `02-move-edge.png`. 0.1.1-53 does the same
(`old-053/O-top-moved-left.png`).

**Why.** A panel keeps its size as a width and a height on the screen.
Along a top or bottom edge the width is the length; along a side edge the
height is. Nothing swaps the two when the panel changes between the two
kinds of edge, so the old length becomes the thickness
(`src/panel/PanelWindowNativePlacement.cpp:911-918`). The tests never see
it because they swap the two themselves before each move.

**Since.** The rule is from July (`e27175e`); Panel Studio has offered the
Edge choice since 26 August (`c55a89b`). In every release.

**Proposed fix.** One shared rule: when the edge changes between the two
kinds, swap the width and height the change leaves as they were, in the
settings transaction (and for profiles and preset trials, which go through
it). Tests: a top panel moved left keeps its thickness, and back again.

### 4. An edge panel switched off with stands or holograms stays on the screen

**What you see.** On an Always visible edge panel with stands or holographic
icons, Panels > Behavior > Visible off is saved, but the panel stays drawn
at the screen edge, over windows, and still takes clicks there. After a
Plasma restart or a login it shows again in the same way.

**Where.** Plasma-held edge panels, all edges, flat and 3D. A switched-off
bar is gone, as it should be.

**Picture.** `04-switched-off.png` (on with stands; switched off and saved
as off, still drawn).

**Why.** Such a panel is drawn in Arch Dock's own see-through window over
Plasma's panel. The rule that chooses that window looks only at the
Visibility mode, never at Visible (`DockWindowPolicy.js`).

**Since.** 21 October (`e327f06`, the see-through window).

**Proposed fix.** Give the window rule the panel's Visible value and use the
Plasma panel (which then hides) while it is off. Add a test case for it and
a private-desktop check with stands and with holograms.

### 5. Edge panels that hide cut off icons on stands and lose their holographic icons

**What you see.** On an edge panel set to Auto-hide (the owner's bottom
panel), Dodge windows or Hide for maximized windows, icons on stands are cut
off at the panel's inner edge, only their lower part showing, and
holographic icons are not seen at all: only the lights' lenses and short
stubs of light. Panel Studio says nothing about it.

**Where.** Plasma-held edge panels that hide, all edges, flat and 3D. Bars
that hide are fine: their window grows.

**Picture.** `05-hiding.png` (Dodge windows against Always visible, with
stands and with holograms).

**Why.** Plasma cannot hide a panel while Arch Dock's see-through window is
over it, so a panel that hides draws everything inside Plasma's panel
window, cut at its edge. This is written down as a limitation, but the
owner never approved it. Since 30 October the edge holograms hang wholly
outside the panel, so on a hiding panel they are lost completely.

**Since.** The cut since 21 October (`e327f06`); the lost holograms since
30 October (`b06ac49`, 0.1.1-54).

**Proposed fix.** The bars already do this right: their window grows by what
hangs past them, hiding or not. Offer "Make it an Arch Dock bar" for such a
panel, and until it is a bar show one orange line on Pedestals, Icons >
Hologram and Panels > Behavior that says what Plasma cuts. Keeping the icon
and its stand together inside the panel is a smaller second choice.

### 6. Ring folders on edge panels and bars show only some of their items

**What you see.** A folder opened as a Ring on an edge panel or bar does not
open as a small ring beside it: a large see-through box opens that shows
only part of a much bigger ring. With four items two are seen; the others
are far away or out of the box, with nothing to show they are there.

**Where.** All edge panels and bars, flat and 3D, any content with folders;
a saved Möbius opens as this Ring too.

**Picture.** `06-ring.png` (bottom and left panels: two of four; the top
panel with names off: all four; the Circle's ring for comparison).
0.1.1-53 does the same.

**Why.** The ring's radius is worked out for the cells with their names and
then stretched a second time by the cells' size
(`LayoutEngine.js:1654-1659`).

**Since.** 4-6 October (`332037b`, `16e556c`).

**Proposed fix.** Place the items at the worked-out radius once, as small as
fits, as the free panel's small ring does; one ring of up to six, a second
round it after that. Test: rings of 2 to 6 named items fit the popup on
every edge.

### 7. Grown and moving icons are cut flat where the panel's window ends

**What you see.** On an edge panel or bar, an icon that grows on hover
(Magnification, on by default), pulses (the default Scale animation) or
hops is cut off in a straight line at the panel's inner edge. At the
defaults the tile loses a few pixels; at Magnification 2.4 the picture
itself is cut; a magnified Jump leaves the panel.

**Where.** All edges, flat and 3D, and bars, except an Always visible panel
that already uses the see-through window because of stands or holograms.

**Picture.** `07-grown-icons-and-names.png` (Magnification 2.4).

**Why.** The edge scene has room for growth, but that room lies outside
Plasma's panel window (or the bar's window), which is only as deep as the
panel.

**Since.** 28 August and 4 September (`a7f818e`, `c400364`); seen in the
12 October audit.

**Proposed fix.** Make the window reach past the panel whenever
magnification, the chosen animation or the icon size reach past it, not only
for stands and holograms: the see-through window for an Always visible
panel, the deeper window for a bar. A panel that hides has no such window
(fault 5); there, keep growth and hops inside the panel.

### 8. On side panels a folder opens away from the clicked folder

**What you see.** On a left or right edge panel a folder's opening appears
along the panel away from the folder: a fan about half its own height above
it (about 80 px for three items, 150 px for four), a grid below it. On top
and bottom panels it is centred on the folder.

**Where.** Left and right edge panels and, by the same code, left and right
bars; every folder layout.

**Picture.** `11-side-popups.png`. 0.1.1-53 does the same.

**Why.** The popup is placed by its height before its contents are laid
out, so the height of the folder opened before is used
(`FolderExpansionHost.qml` `attach()`).

**Since.** 6 October (`16e556c`, `9525257`).

**Proposed fix.** Lay the contents out before measuring, then place the
popup on the folder the way free panels place theirs (a fixed attachment
and the popup's own rectangle), so Plasma's own left and right placement
plays no part. Test on all four edges, also after opening a folder of
another size.

### 9. 3D edge panels widen glass bubbles and 3D icons toward the panel's ends

**What you see.** On a tilted edge panel the icons' glass bubbles widen into
overlapping ovals toward the panel's ends, and 3D icons there are seen from
the side; on side panels the same toward the top and bottom.

**Where.** Edge panels and bars in 3D, worst on long panels; tiles on (the
default) or Icons > 3D on.

**Picture.** `17-3d-bubbles-and-ends.png` (top strip), `03-3d-stands.png`.

**Why.** The same close camera as in fault 2: icons far from the middle are
seen at a wide angle. The tilt was approved with flat pictures; the
bubbles (28 October) and 3D icons on 3D panels (22 October) came onto that
camera later.

**Since.** 26-28 October; in every release from 0.1.1-51.

**Proposed fix.** Draw each bubble and 3D icon as if seen straight on
wherever it stands (turned toward the camera and narrowed by the angle),
keeping the approved tilt. Before and after pictures first.

## Faults of middle weight

### 10. 3D edge panels: hover animations stop, snap back and start again

**What you see.** The known leftover. On a tilted edge panel, an animation
started by the pointer that turns or moves the icon (Slow y turn, Spin,
Bounce, Jump and the like) loses the pointer as it moves, snaps back and
starts again. Measured with Slow y turn on Hover and the pointer resting for
13 seconds: the icon's hover switched 12 times on the 3D panel, twice on the
flat one (arriving and leaving), and the turn never got past edge-on. Hops
are shorter and lean into the plate. The Glow animation lights nothing on a
panel without stands. Icons in glass bubbles do not turn at all (by design),
so this shows with tiles off.

**Where.** Edge panels and bars in 3D, all edges. Only visible once fault 1
is fixed, or near the panel's start.

**Picture.** `10-3d-hover.png` (3D frames: turning, edge-on, snapped back;
flat frames: a smooth turn). Probe logs in `hover-notiles`.

**Why.** The free-panel fix of 29 November (`f2eeb96`) made the pointer use
the icon's resting square and moved icons up the screen, for free panels
only.

**Since.** 26 October (`12e5b1a`).

**Proposed fix.** Take the same path on edge panels: the resting square for
the pointer, a still input square, moves away from the screen edge, the Glow
lighting the icon (the `!edgePanel` gates in `PanelScene3D.qml`).

### 11. "Same as the panel" stands do not wear the decoration on edge panels and bars

**What you see.** On a decorated edge panel or bar (Collective Hull) stands
set to Same as the panel are plain glass discs (the look hidden under the
decoration) on a flat panel, and huge plain marble discs in 3D. Holographic
ones are plain light. Colour and Opacity are still offered for them. On the
Circle every stand wears a piece of the hull, lit with the panel.

**Picture.** `13-same-as-panel.png`.

**Why.** The free-panel fixes of 29-30 November (`8fda915`, `a380e40`) kept
edge panels and bars out on purpose, until this check; `30dc6a1` changed the
3D edge stands from the hidden platform to the decoration's body alone.

**Proposed fix.** Remove the free-only gates in the drawing and in Panel
Studio, and bake the piece with the edge band's width. Check it after
fault 2 is fixed.

### 12. Folder item stands are offered on edge panels and bars but never drawn

**What you see.** Pedestals > Folder item stands (shape, own settings, look,
colour, glow) is shown on every edge panel and bar, but a folder opened
there shows its items without stands, whatever is set. On a free panel the
same settings put stands under the items.

**Picture.** `14-folder-stands.png`.

**Since.** 12 October (`c2b27cf`, folder stands for free panels' openings
only).

**Proposed fix.** The owner chooses: draw the stands in the popup as the
free openings do (recommended), or hide the section wherever folders open
as a popup.

### 13. The edge Fan is a half circle whose end items sit on the panel's line

**What you see.** An edge panel's Fan spreads the items over a half circle
whose two end items stand level with the clicked folder: on a bottom panel
their names lie on the panel's edge; on a top panel with stands an end item
is drawn over the panel's own icons. A free panel's Fan uses Fan opening
(90 degrees by default) and keeps clear of its dock.

**Picture.** `12-fan-ends.png`.

**Since.** 4-7 October (`948b557`, `30d27d0`, `16e556c`); kept for edge
panels on purpose when free panels got Fan opening (`047bdc5`).

**Proposed fix.** Make the edge Fan the free panel's Fan: pass Fan opening to
the popup, centre the opening on the outward direction, and offer Fan
opening on edge panels.

### 14. A bar in 3D: the tilted plate covers only the dock's icons

**What you see.** With 3D on, a bar does not become one tilted plate: a
short plate stands under the dock's own icons, while the application menu,
clock and tray stand on the bare desktop. Flat, the look runs under all of
them.

**Picture.** `08-3d-bar.png`.

**Since.** 26 October (`12e5b1a`, 3D offered on bars).

**Proposed fix.** Give a 3D bar the same whole-bar box the flat look gets
and size the plate to it, keeping each icon group in its place. Until then,
do not offer 3D on bars.

### 15. Skins on Plasma-held edge panels are blown up and cut off

**What you see.** A skin (Dark Sci-Fi Chassis, Energy frame) on a top or
bottom edge panel shows only a slice of a much larger chassis: rims cut,
end pieces stretched far past the icons. A bar wearing it shows it whole.

**Picture.** `09-skin.png`.

**Since.** 28-30 August (`a7f818e`, `c857fd7`); bars got their fit on
22 October (`ac095da`).

**Proposed fix.** Fit the skin to the panel's thickness as a bar does (its
own fit, modelled on the bar's). Until then, do not offer skins on
Plasma-held edge panels.

### 16. Empty edge panels and bars: Panels > Behavior lacks the drop and folder settings

**What you see.** The known leftover. Behavior shows only Visible and
Visibility mode. Accept drops, Folder layout, the folder animation's
duration and easing, Expand folders on click and Always show folder item
names are missing, although the panel takes drops and opens its folders
with them. The folder layout cannot even be changed behind the Studio's
back: Arch Dock refuses it. If Accept drops was ever switched off, it cannot
be switched on again.

**Picture.** `15-studio.png` (top row: the Empty right panel and the Circle).

**Since.** The rule of 7 October (`b06349f`) went stale on 27-28 October,
when Empty edge panels and bars got their own items. 90df6f4 fixed free
panels only.

**Proposed fix.** Count every Empty panel as taking drops
(`PanelWindowSettings.cpp:647-649`); keep Fan opening, Ring size and Along
the dock reach free-only. Extend `emptyFreePanelShowsItsBehaviorPage`.

### 17. Panel Studio's preview does not show an edge panel or bar as it is

**What you see.** The preview draws every top panel as a bottom one and every
right panel as a left one (stands, holograms and the tilt point the wrong
way); a flat edge panel's look stops at its end icons; a bar's look is not
drawn along it; floating holograms are cut at the preview's top; a side
panel is drawn very small; and an Empty edge panel is drawn bare, without
the items it holds.

**Picture.** `15-studio.png` (bottom row: the top panel's preview; middle
row: the Empty right panel's bare preview).

**Since.** 28 August (`a7f818e`); edge-aware drawing came later only on the
desktop. The bare Empty preview since 27 October (`36ce959`).

**Proposed fix.** Give the preview the panel's real edge and thickness, fit
flat previews to what is drawn, and take an Empty panel's items by "holds
its own items" (as the desktop does), in the three places that still ask
"is it a free panel" (`PanelWindowSettings.cpp:805-806` and `2022-2024`,
`PanelWindowPresets.cpp:890-891`). That last change also lets Segments hold
an Empty panel's items (fault 20).

### 18. 3D edge panels and bars: no Panelpaper list, and Reset material does nothing

**What you see.** With 3D on, Panels > Appearance shows a "Panelpaper"
heading and its sentence with no list under it: the look cannot be changed
without turning 3D off. With an energy look a "Reset material" button
appears; pressing it does nothing and logs a script error.

**Picture.** `15-studio.png` (the 3D bottom panel's Appearance page).

**Since.** 26 October (`12e5b1a`).

**Proposed fix.** Offer the Panelpaper list on a 3D edge panel or bar, and
show Reset material only where its setting is offered.

### 19. Glows are cut at the panel's edge

**What you see.** Panels > Glow on an edge panel or bar shows as a thin strip
that stops in a straight line at the panel's inner edge; Glow reach changes
almost nothing. The same for the holographic panel's glow and, in 3D, the
plate's glow.

**Picture.** `16-glow.png`.

**Since.** 13 October (`947fc5c`); worse since 27 October (`dad2e11`, the
full-thickness band leaves 4 px for the halo).

**Proposed fix.** Count glows as reaching past the panel, so the
see-through window or the bar's deeper window is used; where no window can
reach (a panel that hides), fade the glow out at the edge.

### 20. Segments bring back the cut-off look and drop decorations and glow

**What you see.** A Plasma-held edge panel split into segments shrinks its
look back to short strips between each segment's first and last icon (the
look fixed in 0.1.1-50), and its decoration, glow, holographic panel and
picture are not drawn, though Panel Studio offers them. On an Empty panel a
segment cannot hold the panel's own items.

**Since.** 27 September (`983e5d7`), left out of the edge band on
27 October.

**Proposed fix.** Draw a segmented edge panel as a segmented bar: the
panel's own surface along the whole panel, segments adding a background only
where one is chosen; and the "holds its own items" change of fault 17.

### 21. 3D edge decorations run past the panel's ends

**What you see.** A decoration's ends (a hull's nose and tail) on a 3D edge
panel or bar are cut flat at the panel's ends or drawn over what stands
beside it. Flat, a tall decoration such as the Raptor Hull shrinks to a thin
line (a written-down limitation, but it reads as broken).

**Picture.** `17-3d-bubbles-and-ends.png`.

**Since.** 26 October (`12e5b1a`).

**Proposed fix.** Bake the 3D edge decoration as the flat one is: fitted to
the panel's thickness, its ends on the plate's ends.

### 22. An icon's name on hover is drawn inside the panel, over the icons

**What you see.** Resting the pointer on an icon without window previews
shows its name inside the panel, over the icon and its neighbours, instead
of beside the panel over the desktop.

**Picture.** `07-grown-icons-and-names.png`.

**Since.** 23 July; in its present form since 7 October (`fe0ec4a`).

**Proposed fix.** On edge panels and bars show the name in a small window of
its own, placed by the screen edge toward the desktop (free panels keep
their approved name).

### 23. Top and right panels are handled as bottom and left

**What you see.** On a top panel Jump hops up into the screen's top edge; on
a right panel it hops right into the screen edge. An open application's
running mark sits on the inner side of the icon on top and right panels,
where bottom and left panels (and Plasma's own task manager) put it at the
screen edge.

**Picture.** `07-grown-icons-and-names.png` (Jump on the top panel).

**Since.** 28 August (`a7f818e`).

**Proposed fix.** Use the panel's real screen edge for the hop direction and
the running mark.

### 24. Decorated edge panels: a hovered or focused icon gets a tile

**What you see.** On a flat edge panel or bar wearing a decoration, a hovered
icon gets a translucent square under it, against the rule that icons on a
decoration stand bare. The Studio preview shows them bare, so the two
disagree.

**Picture.** `07-grown-icons-and-names.png`.

**Since.** 20 October (`b5dec54`).

**Proposed fix.** Pass "the panel wears a decoration" to the live icons too.

### 25. Holograms and the pointer

- **Pointing at a hanging hologram counts as leaving the panel:** a window
  preview opens and closes again, and a panel that closes when the pointer
  leaves closes under it. Since 19 September, all edge holograms since
  30 October.
- **3D holograms take clicks in an empty strip past them,** about one and a
  half icons deep, so the window behind cannot be clicked there. Since
  26 October.
- **Turning holographic icons lose the pointer** on a 3D edge panel as they
  turn edge-on (the same cause as fault 10).

**Proposed fixes.** Count everything the dock shows past the panel as "on the
panel"; on 3D, use the projected icon square as it is for the clickable
area; the fault 10 fix for the turning icons.

### 26. "Hide for maximized windows" misbehaves on Plasma-held panels

- **It stays shown after use:** reveal it over a maximized window, click an
  icon, move away: the panel stays over the window until some other window
  changes. Since 5 September (`f61c9ab`).
- **It can become Always visible for good:** if KWin's window watcher is
  briefly away (a KWin restart), Arch Dock saves Always visible and switches
  a switched-off panel on. The saving is old (23 August, `fac95a6`); a KWin
  restart can set it off only since 26 November (`3598b1b`, breakage
  step 2, which follows KWin restarts), in 0.1.1-55 and 0.1.1-56.

**Proposed fix.** Re-decide when the panel's guards clear, without forcing it
shown; keep a fallback for a missing watcher temporary, never saved.

### 27. A switched-off or removed Plasma-held edge panel still blocks its edge

**What you see.** After Remove Panel on Bottom, Top or Side (or Visible off),
nothing shows at that edge, yet Panel Studio's new-panel page greys the edge
out ("Another panel already stands on this edge") and Bring back is refused;
the hidden panel still slides in when the pointer touches the edge.

**Since.** 21 August (hiding instead of removing) and 14 October (the
occupied-edge rule); Bring back is refused since 25 November (`6e5aa52`,
breakage step 1, 0.1.1-55).

**Proposed fix.** Remove the built-in panel's Plasma panel for real (or move
it into a bar), keeping its record, so the edge is free.

### 28. Profiles refuse every action after a bar is removed in its edit mode

**What you see.** After a bar is removed while the bars' edit mode is on,
every Profiles action fails with "Profile action failed
(edit-mode-active)" until Arch Dock is restarted. Found by reading the code,
not tried on the test desktop.

**Since.** 2 October and 23 October; since 29 November (`b3df165`, panel
numbers never reused) it lasts until restart.

**Proposed fix.** Count only guards of panels that still exist, and drop a
panel's guard when its record goes.

### 29. Skinned edge panels leave no room for icons above stands or for holograms

**What you see.** On a top or bottom panel with a skin, icons floating above
their stands and holographic icons are cut at the window's edge, even on an
Always visible panel. Found by reading the code.

**Since.** 13 and 21 October.

**Proposed fix.** Add the stands' and holograms' room to the skinned panel's
margins, edge panels only (after fault 15).

### 30. Changes made in Plasma's own panel settings are not followed

**What you see.** A Plasma-held panel moved to another edge, resized or given
another visibility in Plasma's own edit mode keeps its old values in Panel
Studio; a panel with stands or holograms keeps drawing at the old edge; at
the next recovery (a panel switched, a screen change, a Plasma restart)
Arch Dock moves it back. Found by reading the code.

**Since.** 23 August (placement is only ever written, never read back).

**Proposed fix.** Read Plasma's location, thickness and hiding back into the
panel's record when they change, or take Plasma's own panel controls away
from Arch Dock's panels; at least take the dock's edge from where Plasma
put it.

## Small faults

31. **Icons > Notifications** (badges, progress, launch sign) is hidden on
    Empty panels that hold applications, edge, bar and free alike, though
    the saved switches act on those applications (the known leftover).
    **Icons > Indicators** is hidden on Launcher edge panels and bars, where
    running marks do show. Fix: offer Notifications on an Empty panel while
    it holds an application, and Indicators on Launcher edge panels and bars
    (not on Empty, where no mark is drawn).
32. **"Neon glow" and "Aurora glow" do nothing** on edge panels and bars: the
    band leaves Neon no halo (by design, so the light stays in the panel), yet
    the slider is offered. Fix: do not offer them there.
33. **The Studio preview plays hover animations only for free panels.** The
    preview takes no pointer, so this can simply be switched on for edge
    panels and bars.
34. **Pedestal height is hidden for Auto stands on 3D edge panels,** where it
    sets the column's height. Fix: offer it there while Shape is Auto.
35. **3D edge panels lost High render quality** on 26 November (breakage
    step 2 made Medium the default) and cannot choose it, since an edge
    panel's 3D page shows Tilt alone. Owner's call: keep one 3D setting and
    correct the texts, or offer Render quality there.
36. **Side panels' look:** the shine runs down the middle of the band and a
    slab look's depth shows only at the bottom end. Fix: draw them across a
    vertical band.
37. **3D top panel: the hologram light starts above its stand's lens** (about
    20 px at Tilt 25). Fix: start the light at the lens as drawn.
38. **A panel or bar that hides stays hidden while Panel Studio edits it,**
    so a change cannot be seen. Fix: hold it shown while edited.
39. **Editing a saved profile's edge panel offers only Always visible** when
    the panel is not on the desktop. Fix: work the choices out from the
    panel's own record.

## Found in the completeness pass

A last helper looked for parts of the owner's list that the eight areas had
left out. Its six faults were each checked by a second helper (workflow
`wf_80247682-2cc`, none refuted) and the first three pictured
(`18-completeness-pass.png`).

### 40. With Fit content off, the dock sits at the panel's start inside an invisible panel (middle weight)

**What you see.** On a Plasma-held edge panel whose Fit content is off (for
example 720 px), the dock and its look are only as long as the icons and
sit at the panel's start, left of the screen's middle (top on a side
panel). The rest of the panel is invisible yet takes clicks, opens Plasma's
own panel menu and holds a hiding panel up. Width changes only that
invisible part. With about ten icons of the default size the row reaches
the panel's end and is cut there. The owner's saved panels have Fit content
on, but setting a Width or Height in Panel Studio switches it off, the
built-in panel presets carry it off, and a fresh install's Bottom panel
starts with it off.

**Since.** The packing since July (`e27175e`); the invisible remainder since
26 October (`12e5b1a`).

**Proposed fix.** Let the dock fill its Plasma panel along the edge (a fill
hint on the dock's widget), so the row, band and plate are centred and run
the panel's length; keep the row within the length.

### 41. Icons can be set larger than the edge panel is thick (middle weight)

**What you see.** Icons > Size goes up to 128 on every edge panel and bar
whatever its thickness; past the band the icons stick out of the look, past
the thickness they are cut along both long sides. A thicker panel takes its
icons along, but larger icons never make the panel thicker. Free panels
stop Size at what fits.

**Since.** In every release with edge panels.

**Proposed fix.** Let a larger icon size make the edge panel or bar thicker
(the existing rule run the other way), or stop Size at what the panel holds
and say why.

### 42. Plasma's own widgets in an edge panel stand on bare wallpaper (small)

A clock or application menu added to the same Plasma panel as the dock has
no panel under it since Plasma's background was turned off (26 October, as
the owner asked); `KNOWN_LIMITATIONS.md` still says they stand on Plasma's
background. Proposed: correct the text and offer "Make it an Arch Dock bar",
where such widgets stand inside the look.

### 43. Drops the dock does not take become Plasma launcher widgets (small)

On a Tasks panel, with Accept drops off, or while Arch Dock is stopped, a
file or application dropped on a Plasma-held edge panel is caught by Plasma,
which adds its own launcher widget beside the dock. Proposed: switch
Plasma's panel drops off while the dock stands in the panel (Plasma's own
switch for this), outside Plasma's edit mode.

### 44. Window previews jump to the screen's middle (small)

On the owner's edge panels (launchers + open apps), the window list of an
icon near the screen's middle opens centred on the screen, up to 170 px
beside its icon: Plasma moves such popups to the middle when they are
attached to a 1 px point. Proposed: attach the preview like the folder
popup, to a long item centred on the icon.

### 45. Pictures on side panels show only a strip (small)

On a left or right panel the Imported picture look (and River, Magma) shows
only an upright strip of each repeat; the picture is not turned to run along
the panel as other looks are. Proposed: draw the repeats in the band's own
frame, as the other looks do.

Smaller notes, not checked on screen: Overview shows "Layout: Adaptive" for
edge panels; `KNOWN_LIMITATIONS.md` still says edge panels are 2D only and
that only free panels keep their own items; a saved Möbius on an edge panel
is listed but opens as a Ring; opened-folder items are 48 px whatever the
dock's icon size; along edge panels and bars nothing stops more icons than
fit (the free panels' icon limit does not cover straight rows); a bar's
application-menu icon does not grow or animate with the dock's icons.

## The known leftovers from the free-panel list

- **Empty edge panel's Behavior page:** real (fault 16), with a worse side:
  the folder layout cannot be changed at all.
- **Icons > Notifications on Empty panels:** real (fault 31), on every kind
  of panel.
- **The 3D edge hover fault:** real (fault 10), measured: 12 hover switches
  against 2.
- **"Edge panels unchanged" in the free-panel fixes:** true for what the
  owner sees, with small exceptions: on a decorated 3D edge panel,
  holographic "Same as the panel" stands now glow in the decoration's light
  colour (`8fda915`); 3D edge "Same as the panel" stands wear the
  decoration's body material instead of the hidden platform (`30dc6a1`); a
  flat edge stand's Float now turns smoothly (`a380e40`, an improvement). The
  0.1.1-56 notes read as if "Same as the panel" now followed the panel
  everywhere; on edge panels and bars it does not (fault 11).

## Checked and right

- A flat edge panel's look runs the whole panel with round ends, on all four
  edges, and decorations are fitted to its thickness; decoration lights
  animate and rest with the panel.
- Flat edge panels keep the pointer for every animation (where the pointer
  reaches, fault 1); magnification grows only the hovered icon.
- Flat edge stands fit inside the panel and stand on the screen-edge side;
  an Always visible panel with stands or holograms draws them whole in the
  see-through window; bars grow their window for them, hiding or not.
- Holographic icons and their light point away from the screen edge on all
  four edges, flat and 3D, and Light glow and its reach act on edge panels.
- Folder popups open away from the screen edge, use the new desktop letters
  on whole pixels, take keyboard and wheel, and keep a hiding panel shown
  while open; Empty edge panels take drops and open their own folders.
- Panel Studio shows edge-only rows only on edge panels and hides the free
  panels' own rows there; no tab of an edge panel or bar is empty; no green
  notes.
- Restarts: the background is turned off again after a Plasma restart, 3D
  views are made anew when the dock moves between windows, panel numbers are
  never reused, a switched-off bar frees its edge.

## Limits of this check

- Only a private desktop was used; the owner's own desktop was not touched.
- The test pointer could not reveal an Auto-hide panel at the screen edge, so
  the hiding faults were pictured with Dodge windows, which hides the same
  way.
- Bars were pictured flat, in 3D, with stands and a decoration; their folder
  popups, hiding and profiles were checked in the code only.
- A second screen, a real touchpad and Plasma's own edit mode were not
  tried. Faults 26 to 30, 38, 39, 43 to 45 and the smaller notes come from
  the code and its checks.

## Suggested order

1. Fault 1 (the pointer), since nothing else on an edge panel can be used
   until it is fixed.
2. Fault 2 (3D stands), which the owner asked for, with fault 9 (the 3D
   bubbles) and fault 10 (3D hover), which share the edge camera.
3. Faults 3 and 4 (the edge move and the switched-off panel), small and
   self-contained.
4. Faults 5, 6, 7 and 8 (hiding, Ring, grown icons, side popups).
5. The Panel Studio faults (16, 17, 18, 31 to 35) with 40 and 41 (the
   panel's length and icon size), then the rest.
