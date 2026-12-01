# Edge-panel fixes (from 30 November 2026)

On 30 November the owner asked to fix all 45 faults of the edge-panel check
(`EDGE-PANEL-CHECK-2026-11.md`, same folder), in the check's suggested
order: first the pointer, then the 3D stands together with the 3D bubbles
and the 3D hover, then the rest. Fault numbers below are the check's.

Three faults in the check left a choice to the owner. Their answer: follow
how free panels do it and do not stop to ask.

- **Fault 12 (folder item stands on edge panels):** the stands are drawn in
  an edge panel's opened folders, as free panels draw them.
- **Fault 35 (3D render quality on edge panels)** and **fault 42 (Plasma
  widgets beside the dock):** the closest match to free panels is chosen
  and the piece's report says what was chosen, so that the owner can change
  it later. (The owner's message called the render-quality fault "fault
  34"; in the check it is number 35.)

How the list is run, one piece at a time: the piece's faults are traced
again in the code by read-only helpers; the fix touches edge panels and
bars only, free panels stay as they are, since they are the reference; new
tests catch each fault where a test can; before and after pictures come from
a private test desktop (plain Plasma with a copy of the owner's Arch Dock
settings, test folders and applications in place of the owner's own,
labelled TEST VIEW); a read-only review checks the change, every finding
tested by a second helper trying to refute it; then the complete test suite,
this report, one commit and push, and a recheck on a fresh clone of the
pushed code built with one job. The owner's desktop, Plasma layout and files
are never touched, and nothing is packaged or published.

| Piece | Faults | Subject |
|---|---|---|
| 1 | 1 | The pointer along the whole edge panel |
| 2 | 2, 9, 10, 25 (turning holograms), 37 | 3D edge panels: stands, bubbles and 3D icons, hover, the hologram light |
| 3 | 3, 4 | Moving between edges; a switched-off panel |
| 4 | 5, 7, 19, 29 | Room past the panel: hiding panels, grown icons, glows, skins |
| 5 | 6, 8, 12, 13, 44 | Opened folders and window lists on edge panels |
| 6 | 16, 18, 31, 32, 33, 34, 35, 39 | What Panel Studio offers on edge panels and bars |
| 7 | 17, 20 | Panel Studio's preview; segments |
| 8 | 40, 41 | Fit content off; icon size and the panel's thickness |
| 9 | 11, 14, 15, 21, 36, 45 | Looks: "Same as the panel" stands, 3D bar, skins, 3D decoration ends, side panels |
| 10 | 22, 23, 24, 25 (hanging holograms, 3D strip) | Names, top and right panels, hover tiles, holograms and the pointer |
| 11 | 26, 27, 28, 30, 38, 43 | Hiding for maximized windows, freed edges, profiles, Plasma's own settings, editing hidden panels, drops |
| 12 | 42 | Plasma widgets beside the dock |

The pictures and logs are in the audit folder
(`/mnt/F/archdock-audit-2026-10-08/evidence/EDGE-FIX/`).

## 1. The pointer along the whole edge panel (fault 1)

### Report 1

**What was wrong.** After Arch Dock or Plasma started, an edge panel
reacted to the pointer only near its start: magnification, names, hover
animations and clicks worked on the first icon or two and nowhere else.
Plasma 6.8 takes a panel window's pointer area from the panel's background
picture. Arch Dock turns that background off (so that Plasma's own panel
does not show behind the dock's look), and without a background Plasma
uses the window's size instead, read at the moment it asks for a new size,
before the window has it, and never again. A panel grows as its icons
arrive, so its pointer area stayed at the length it had before growing.

**What changed.** While the dock keeps Plasma's background off, the panel
window takes the pointer over its whole area, set again after every real
size change (`plasma-dock-widget/contents/ui/main.qml`, the same
`WindowInputShape` part that Arch Dock's bars and its see-through window
already use). When the dock lets go of a Plasma panel window it leaves the
whole-window area in place instead of clearing it, and it lets go before it
gives the background back, so the pointer area Plasma then sets stays:
Plasma also places a panel's popups by that area, and a window with no area
would put them at its corner. Bars and free panels are not touched: they
are never held this way, and the part keeps its old behaviour for them.

**Test.** The window interaction smoke (`window-interaction-smoke`) has a
new first step: the bottom panel is set to fit its content, three
launchers are added so that it grows, and right away, with no other size
change, the test pointer is moved onto the newest icon, which must take
it. On the old dock widget this step fails ("newest icon took the pointer
right after the panel grew"); with the fix it passes. The old tests never
met this fault: they set the panel's size before every click, and a size
change refreshes Plasma's measurement. A second new check
(`RendererCapabilityTest::windowInputShapeLetsGoAsAsked`) proves that the
pointer-area part clears a window's area when it lets go unless told to
keep it, as the dock tells it for Plasma's panels.

While checking the change, the window smoke once failed later on, at a
window list's minimize button, after the new step had passed. It then
passed 15 times in a row with the fix and 4 times out of 4 on the old code;
the window list stood in exactly the same place in every run, and the
button the test clicks lies 14 px clear of the panel, so the click was not
taken by the panel's new pointer area. That one failure is counted as a
timing slip of the test, seen once in 16 runs.

**Pictures.** `p1-pointer-before-after.png` (evidence folder): the test
pointer resting on the last icon of the bottom, top and side panels of a
copy of the owner's panels. Before: nothing happens. After: the icon grows
and shows its name.

**Review.** A read-only review (workflow `wf_d297b695-a85`: one helper each
for the fix, the test and what the fix might miss, every finding checked by
a second helper trying to refute it) made three findings, none refuted, and
all three were acted on. Letting go of a Plasma panel window cleared its
pointer area, which Plasma also uses to place the panel's popups: the area
now stays until Plasma replaces it (a new check covers this). The new test
step did not wait for the panel to shrink back before the rest of the test:
it now waits. A saved copy of the change was out of date (no code change).
Checked and found right: bars and free panels untouched, the see-through
window, popups placed as under Plasma's own area, and every place where
Plasma measures the area.

**Complete suite.** 155 of 157 on the final code (`p1-suite-2`).
`path-travel-smoke` is the known failure of every suite since October (a
free star panel's travel). `preset-audition-matrix-icons` ran out of its
300 seconds while the next piece's read-only helpers were reading the code
at the same time; alone it passed in 237 seconds, against 235 seconds for
the old code (`p1-pam`).

**Files.** `plasma-dock-widget/contents/ui/main.qml`,
`src/inputs/WindowInputShape.h`, `tests/visibility-window.py`,
`tests/RendererCapabilityTest.cpp`; records: this report, `CHANGELOG.md`,
`docs/CURRENT_STATE.md`.

### Report 2

Recheck of the pushed commit `32a7e75` on a fresh clone of `origin/main`,
built with one job (1982 seconds): the piece's seven tests passed
(`window-interaction-smoke` with the new step, `folder-interaction-smoke`,
`runtime-ui-interaction-smoke`, both renderer capability tests,
`bar-host-smoke`, `overflow-host-test`). Every committed file of the
piece is identical to the workspace's; the 14 files that differ are the
next piece's work in progress (`recheck-p1` in the evidence folder).

## 2. 3D edge panels: stands, bubbles and 3D icons, hover, the hologram light (faults 2, 9, 10, 25, 37)

### Report 1

**What was wrong.** An edge panel or bar tilted in 3D is seen through a
camera very close to its thin plate, so the icons toward the panel's ends
are seen far from straight ahead (up to about 70 degrees).
- *Stands* (fault 2, the one the owner said must be fixed) were each turned
  to face that camera along their own line of sight, a rule written for
  free panels, where the angles stay small. Toward the ends they stood on
  their rims and were drawn up to six times too big, overlapping and
  running past the panel; on a top panel the icons on them were pushed off
  the screen, on side panels they drifted along the panel.
- *Glass bubbles and 3D icons* (fault 9) were stretched into wide ovals
  toward the ends, and 3D icons there were seen from the side.
- *Hover animations* (fault 10, and the turning holograms of fault 25)
  lost the pointer as they turned or moved the icon, snapped back and
  started again; hops were shorter and leaned into the plate; the Glow
  animation lit nothing. Free panels had been given the right way on
  29 November, behind gates that kept edge panels out.
- *The hologram light* (fault 37) started about 20 px above its stand's
  lens on a 3D top panel.

**What changed** (edge panels and bars only; free panels compute exactly
the same values as before):
- *Stands.* Every stand is now slanted along the row, so that it is drawn
  exactly as the stand straight in front of the camera is, only moved
  along the row: lying on the plate under its icon and lit as the plate is.
  Stands are fitted to the plate's thickness as on a flat edge panel (as
  large as made, or 0.86 of the thickness), a stand lying on the plate
  stands on the plate's real face, and an icon on a stand floats past it
  away from the screen's edge: below it on a top panel, beside it toward
  the screen's middle on a side panel, above it on a bottom panel (where
  the icons stand as before).
- *Bubbles and 3D icons.* Each icon's bubble and 3D icon is slid across its
  line of sight about the plane its picture rests in (what a camera's
  shift lens does), so it is drawn round and as large as the middle one,
  seen straight on; its picture and its pointer square stay where they
  were. The glass and the 3D icon are lit with the surface directions they
  had before that slide, through a material that draws exactly what the
  built-in ones draw where nothing is slid (measured: no difference at all).
- *Hover.* Edge panels take the free panels' way: the pointer finds an
  icon where it rests, whatever its animation does to it; hops go across
  and up the screen at their full length; the Glow animation lights the
  icon. On a long panel the room kept round the view for that glow stops
  where the view would pass its texture size, so a long panel never drops
  to a lower resolution because Glow is chosen.
- *The hologram light* leaves the lens as it is drawn on the slanted stand,
  and the icon floats from where that lens is seen.

**The stands' look, chosen.** The design work compared three ways on a
model of the owner's kind of panel (60 px plate, ten 52 px icons): today's
discs ran 58 to 323 px wide, up to 145 px off their icons; stands simply
laid flat came out 49 to 87 px, with columns leaning 34 px off their icons;
turned and narrowed stands were 47 to 49 px but lit very unevenly at the
ends; slanted stands are 48.5 px on every stand, centred under their
icons, every top lit as the plate is. The slant was built. Should the
owner prefer stands literally laid flat, one value (the slope) set to
nothing gives that look.

**Choices the owner can change later.**
- With Glow chosen as the icon animation (or reduced motion on), a 3D edge
  panel keeps its glow ready and the room round it, as free panels do, so
  that a hover never resizes the panel's window and loses the pointer. It
  costs some drawing at rest; the lighter way is to light the glow only
  while an icon glows.
- An icon's highlights still follow where the eye really is, so the glints
  on a far icon sit a little differently from a middle one's, as on real
  glass seen from aside; only the stretching was a fault.

**Noticed, left for their own pieces.** On a 3D bottom panel with stands an
icon fills the panel's own room, so Jump has no room to hop there
(fault 7, piece 4). Jump on top and right panels still hops toward the
screen's edge, as on flat panels (fault 23, piece 10). A top panel tilted
below 0 with Stand facing Auto changes its stands' direction at Tilt -50,
where Auto lays them on the plate's face; that is the rule free panels
follow to keep stands upright.

**Measured on the private desktop.** With Slow y turn on Hover and the test
pointer resting on one icon of the copy of the owner's bottom panel, the
hover switched 14 times in 13 seconds in 3D before and 4 times after, the
same as on the flat panel (`p2-hover-counts.txt`).

**Tests.** A new private-session test, `edge-panel-3d-smoke`, runs four new
checks on all four edges (about 110 seconds):
`edgePanelIconsKeepThePointerAsTheyMove` (28 rows: turns, hops, Glow, a
long Low-quality panel, holograms, stands, a bar, a negative tilt),
`edgeStandsStandUnderTheirIcons` (every stand as wide as the others, under
its icon, on the plate, its top parallel to the plate; icons past their
stands; a free ring left exactly as it was),
`edgeIconsAreSeenStraightOn` (bubbles round and as large as the middle one,
3D icons and their light seen straight on, pictures where they rest, the
edge materials in place) and `edgeIconMaterialsMatchTheBuiltInLook` (the
new material draws exactly what the built-in ones do; a ball seen far
aside is lit 2.7/255 off the middle one on average, 17.3/255 without the
light undone). Five new checks of the geometry helpers are in
`platform-geometry-test`, and the free ring's bubble test now checks that
free panels get none of this. On the old drawing code every new check
fails (23 of the 28 hover rows, the five resting rows passing as they
should; all stand, straight-on and helper checks), so they catch the
faults (`p2-oldcode`).

**Pictures** (evidence folder): `p2-stands-before-after.png` and
`p2-stands-side-before-after.png` (stands on the bottom, top and side
panels, discs and columns, Tilt 25 and 60), `p2-bubbles-before-after.png`
(glass bubbles, bubbles with 3D icons, 3D icons alone),
`p2-hologram-light-before-after.png` (the light from each lens on the top
panel). Glows, decorations, holograms (except the light's picture) and
animations are off in all of them.

**Review.** A read-only review (workflow `wf_771efb4b-00d`: one helper each
for the stands, the icons and their materials, the hover, the tests, every
finding checked by a second helper) made 16 findings; two were refuted.
Acted on: a stand tall enough to reach the near camera could have thrown a
hologram icon far off (now clamped); several checks were made stricter or
could not fail before (the blended stand's lean, the edge materials
actually in place, hover measured while the icon glows, a firmer material
control); comments corrected. Left as notes: the unreachable old branch of
the pointer test (removed in the final cleanup), and the choices above.

**Complete suite.** 157 of 158 on the final code (`p2-suite`; one more test
than before, the new `edge-panel-3d-smoke`); `path-travel-smoke` is the known
failure of every suite since October.

**Files.** `qml/ArchDock/Rendering/optional3d/PanelScene3D.qml`,
`qml/ArchDock/Rendering/PlatformGeometry.js`, new
`qml/ArchDock/Rendering/optional3d/EdgeIconSurface.qml` and
`edge-icon-surface.frag`, the light's undo in `IconSurface.qml`,
`icon-surface.frag`, `HologramSolid.qml`, `hologram-solid.vert/.frag`,
`HologramObject.qml`, `hologram-object.vert/.frag`; `CMakeLists.txt` (the
new files, the new test); tests `tests/RendererCapabilityTest.cpp`,
`tests/tst_PlatformGeometry.qml`, `tests/run-rendering-import-smoke.sh`;
records: this report, `CHANGELOG.md`, `docs/CURRENT_STATE.md`,
`docs/KNOWN_LIMITATIONS.md`.

### Report 2

Recheck of the pushed commit `f9ffee5` on a fresh clone of `origin/main`,
built with one job (1978 seconds): the piece's eight tests passed
(`edge-panel-3d-smoke`, `decoration-3d-smoke`, `rendering-import-smoke`,
`window-move-3d-smoke`, `platform-geometry-test`, `icon-scene-test` and
both renderer capability tests), and all 1145 committed files are
identical to the workspace's (`recheck-p2`).

## 3. Moving between edges; a switched-off panel (faults 3, 4)

### Report 1

**What was wrong (fault 3).** A panel keeps its size as a width and a
height on the screen: along a top or bottom edge the width is its length
and the height its thickness, along a side edge the other way round.
Nothing turned the two when a panel moved between the two kinds of edge,
so Panels > General > Edge moving the top panel (720 long, 76 thick) to the
left made a left panel 720 px thick, its icons floating far from the
screen's edge, with Plasma keeping that much of the screen for it. The
same for bars, for a saved profile's panel, for a preset tried with its
Edge changed, and for the old settings putting the bottom panel back on
their edge.

**What was done.** One shared rule (`src/model/PanelEdgeSize.h`): a panel
moved between a top or bottom edge and a side edge keeps its thickness and
length, as Plasma's own panel does; its width and height trade places. It
is used wherever a panel's edge is changed: the settings change every
Panel Studio Apply, profile edit and D-Bus call goes through (it comes
first there, so that "a length set by hand ends Fit content" and "a
thickness set by hand takes the icons along" read the sizes on the edge
the panel goes to; a length the move carried over does not end Fit
content), the placement draft (bars and Plasma panels), preset trials, the
old settings' bottom panel and Arch Dock's first start from old settings.
A width or height set to a new value in the same change stays as set, so a
panel moved and sized at once gets the size asked for; a change that gives
both sizes and sets either anew keeps both as given. Panel Studio turns its
own draft as the Edge is chosen, so its Size page shows at once the sizes
Apply will save, a thickness set before the move stays the thickness, and a
length typed on the new edge stays as typed.

A panel already made too thick by the old behaviour (one whose saved
thickness is more than its length and past any panel's thickness, over
256 px) is left as it is when moved, by the backend and by Panel Studio
alike: moving it back to the edge it came from puts it right, without a
question to the owner, and its icons keep the size they had. The owner's
own panels are all healthy (bottom and top 720 long and 76 thick, the side
panel 76 thick and 420 long).

**What was wrong (fault 4).** An edge panel always shown with stands or
holographic icons is drawn in Arch Dock's see-through window over its
Plasma panel. The rule that chooses that window looked only at the
Visibility mode, never at Visible, so a panel switched off with Panels >
Behavior > Visible stayed drawn at the screen's edge, over windows, taking
clicks there, also after a Plasma restart or a login (the window kept
showing, and Plasma keeps a panel shown while that window shows).

**What was done.** The rule now takes the panel's Visible value
(`DockWindowPolicy.overlayWanted`): a switched-off panel's dock is drawn in
its Plasma panel, which Plasma then hides with it; switched on again, its
stands and holograms are drawn past the panel again. Until Arch Dock has
answered (a moment after Plasma starts) a panel counts as switched on, as
before. Switching Visible off in Panel Studio takes effect on Apply, as
before: the preview leaves the panel shown.

**Choices.** None of the owner's three open choices belongs to this piece.

**Noticed, not fixed** (not among the 45 faults): a preset tried on an
existing panel moves the panel to the preset's own edge (most presets are
made for the bottom edge) until the trial is kept or cancelled; and a
preset cannot be tried on an existing Arch Dock bar at all: the trial is
refused ("invalid-preview-record"), because its recovery record needs the
Plasma panel's ownership token, which a bar does not have. Trying a preset
on a new panel (a bar) works. Also, a change sent by a script that moves a
panel and sets one size to exactly its own old value, leaving the other
out, is read as leaving that size alone; Panel Studio sends both sizes,
turned by itself, so it is never misread.

**Tests.** New: `movesAcrossKeepThicknessAndLength` in
`panel-settings-transaction-test` (the rule itself: sizes carried and set,
both sizes given, records never turned, the 256 px line);
`anEdgeChangedInATrialTurnsThePresetsSize` in `preset-preview-session-test`;
`test_edgeMovedAcrossTurnsWidthAndHeight` in `settings-editor-model-test`
(Panel Studio's draft, a record never turned, a newer saved Edge); in
`panel-window-capability-test`, `edgeMovesKeepThicknessAndLength` (a
settings change, Panel Studio's whole draft, a saved profile's panel, moved
and sized at once, a bar by its settings and by the placement draft, a
preset tried on a new panel with its Edge changed, the old settings, a
record never turned put right with its icons) and
`studioEdgeMoveKeepsTheThickness` (the real Panel Studio window: a thickness
set before the move, a length typed after it, a record never turned put
right), and a switched-off block in `dockWindowsAndBarPopupsFollowTheirRules`;
the old settings' first import in `panel-registry-test`;
`test_aSwitchedOffPanelDrawsInItsPanel` in `dock-window-policy-test`; and a
private-desktop check at the end of `folder-interaction-smoke`'s content
check: the bottom panel with stands, switched off, draws its dock in its
hidden Plasma panel, and switched on, past the panel again. The Studio
truth matrix's side-edge case now starts from a side panel as moving one
there leaves it (it was made 720 px thick directly in the settings, the
kind of record this piece puts right). On the code before the piece (the pushed `f9ffee5`, only the new tests
copied in) every new check fails at the fault: the move gives 720×76 where
76×720 belongs, the preset trial keeps 860 wide where the turned 88
belongs, Panel Studio shows a width of 720, the first import saves the
right panel 720 wide, the window rule keeps the see-through window for a
switched-off panel, and on the private desktop the switched-off bottom
panel with stands never hides (`p3-oldcode`).

**Pictures** (evidence folder): `p3-move-edge-before-after.png` (the top
panel moved to the left edge: 720 px thick before, 76 after; Arch Dock's
record and Plasma's panel are logged in each run's `steps.log`) and
`p3-switched-off-before-after.png` (the bottom panel switched off with
stands, with holographic icons and with 3D stands: still drawn before,
gone after; switched on again, its stands reach past the panel again, in
`V2` and `V7` of the run). Runs `p3-pictures-before` (the build and widget
of `f9ffee5`) and `p3-pictures-after`; the owner's files untouched.

**Review.** A read-only review (workflow `wf_6e9d08a2-526`: one helper
each for the rule in the backend, Panel Studio, the switched-off panel and
the tests, every finding checked by a second helper) made 13 findings; two
were refuted. Acted on: Panel Studio turned the sizes of a record never
turned, so moving it back in Studio saved it 720 px thick on the top edge
(Studio now leaves such sizes, as the backend does); a length or thickness
typed equal to a saved size was replaced on Apply (a change that gives both
sizes and sets either anew now keeps both); a record never turned, put
right, scaled its icons by the 720 px it was saved with; a draft's Edge
replaced by a newer saved one kept its turned sizes; a test check that
could not fail, a missing test of the first import, and a trial a failed
check would leave open. Refuted and left: drawing the line for records
never turned lower than 256 px (a fitted side panel's hidden length can be
shorter than its thickness) and edge names the settings do not know
(nothing sends them). The switched-off panel had no findings.

**Complete suite.** 157 of 158 on the final code (`p3-suite`);
`path-travel-smoke` is the known failure of every suite since October.

**Files.** `src/model/PanelEdgeSize.h` (new), `src/panel/PanelWindowSettings.cpp`,
`src/panel/PanelWindowNativePlacement.cpp`, `src/panel/PanelWindow.cpp`,
`src/PanelRegistry.cpp`, `src/presets/PresetApplication.cpp`,
`qml/runtime/SettingsEditorModel.js`, `qml/runtime/SettingsPopup.qml`,
`plasma-dock-widget/contents/ui/DockWindowPolicy.js`,
`plasma-dock-widget/contents/ui/main.qml`, `CMakeLists.txt`; tests
`tests/PanelSettingsTransactionTest.cpp`, `tests/PresetPreviewSessionTest.cpp`,
`tests/tst_SettingsEditorModel.qml`, `tests/PanelWindowCapabilityTest.cpp`,
`tests/PanelRegistryTest.cpp`, `tests/tst_DockWindowPolicy.qml`,
`tests/visibility-window.py`; records: this report, `CHANGELOG.md`,
`docs/CURRENT_STATE.md`, `docs/KNOWN_LIMITATIONS.md`.

### Report 2

Recheck of the pushed commit `2f423e2` on a fresh clone of `origin/main`,
built with one job (2054 seconds): the piece's nine tests passed
(`panel-settings-transaction-test`, `preset-preview-session-test`,
`settings-editor-model-test`, `dock-window-policy-test`,
`panel-registry-test`, `panel-window-capability-test`,
`folder-interaction-smoke`, `studio-truth-matrix-smoke` and
`bar-host-smoke`), and all 1146 committed files are identical to the
workspace's (`recheck-p3`).

## 4. Room past the panel: hiding panels, grown icons, glows, skins (faults 5, 7, 19, 29)

### Report 1

An edge panel shows only what lies inside its window. An always-shown
Plasma-held panel can draw its dock in Arch Dock's own see-through window
over the panel, and a bar's own window can reach past the bar; until now
both were used only for stands and holograms. This piece gives them one
rule for everything that reaches past a panel, and makes a panel with no
such window hold what it draws whole.

**Fault 7 (grown and moving icons cut flat).** Icons grown by
Magnification, swollen by their animation (Pulse, Enlarge), turned by it
(Spin, Swing) or hopping (Jump) now count as reaching past the panel when
they do. How far is measured from the widest icon tile as drawn (a round or
hexagonal tile reaches past its cell), the magnification, the animation's
largest swell and turn, and its hop, on the thickness the panel has (held
while Plasma's edit mode drags it). An always-shown Plasma-held panel whose
icons reach past it is drawn in the see-through window, which then cuts
nothing across the panel; it still takes the pointer only over the panel,
and grown icons alone are not drawn past the panel's own ends. A bar gets
its deeper window. Growth counts only once Arch Dock has sent the panel's
settings, only while the panel stands on the edge Arch Dock put it on (a
panel moved in Plasma's own edit mode draws its dock in itself), and not on
a panel wearing a skin or baked artwork until fault 15 fits those to the
panel. A right-click between the icons in the see-through window opens
Plasma's own menu for the widget (Make it an Arch Dock bar, Remove,
Configure, Start Arch Dock), as it does in the panel itself.

Where no window reaches past the panel (a Plasma-held panel that hides:
Auto-hide, Dodge windows, Hide for maximized windows), each icon grows only
as far as the panel holds its tile whole, its swell, turn and hop
included, and hops only as far as its tile still fits. **The owner's own
bottom panel is set to Auto-hide, so its hovered icons now grow only a
little (at 76 px thick, about a quarter, or hardly at all with the Scale
animation's swell) instead of growing large and being cut flat**: that is
the check's proposed fix for panels that hide. Full growth there comes with
"Make it an Arch Dock bar" (fault 5). On a 3D edge panel with stands, Jump
hopped by 0 px (its room was measured from the icon over its stand, which
fills the panel's box); it is now measured from the cell, as on a flat
panel, and the icon hops.

**Fault 19 (glows cut at the panel's edge).** The panel's glow (Panels >
Glow) and the holographic panel's glow now count as reaching past the
panel, read from the settings as each look draws them (a 3D panel as its
view does), under the same conditions as growth. On a flat panel the
window past it is made as deep as the glow's halo reaches (the effect's
own 8 to 64 px blur); a 3D view already keeps its glow's room; the glow is
not cut along the panel's ends either. A flat Plasma-held panel that hides,
where no window can reach past it, now fades its glow out over the last
3 px before Plasma's panel window ends, instead of cutting it in a straight
line there. A 3D panel that hides keeps the cut (no fade over a 3D view);
always shown, or as an Arch Dock bar, its glow is whole. The approved glow
look (its bloom values) is unchanged.

**Fault 29 (skinned panels: no room for icons over stands or holograms).**
A skin's margins are only the skin's own, so the see-through window over an
always-shown skinned top or bottom panel ended where the skin's art ended,
cutting holograms and icons over their stands. Their room is now part of
where the panel is drawn, for Plasma-held edge panels only; a flat look, a
bar and free panels already had it and are drawn exactly as before. This
does not wait for fault 15 (the skin's size, piece 9): the room is added
where fault 15 will not undo it.

**Fault 5 (hiding panels cut stands and holograms).** The check's first
choice: Panel Studio now says it in one orange line on a Plasma-held edge
panel that hides, with stands or with holographic icons floating in their
light, on Panels > Behavior (under Visibility mode), Pedestals (under
Shape) and Icons > Hologram (under Holographic icons), and offers the panel
menu's own "Make it an Arch Dock bar" under it: as a bar it hides the same
way and shows them whole (its Plasma widgets go with it, with their
settings, except the system tray, which starts afresh). Nothing is said on
a panel always shown, switched off, a bar or a free panel; there is no
offer while a change waits for Apply, or when bars cannot hide with the Qt
that runs (until a bar has answered, that is told from Qt's own version).
What the hiding panel draws is unchanged (the check's smaller second
choice, keeping icon and stand inside the panel, needs the owner, because
of the 30 October hologram ruling).

**Choices.** None of the owner's three open choices belongs to this piece.
For the owner to know: the owner's Auto-hide bottom panel now grows its
icons only as far as it holds them (above); default always-shown panels
(Magnification on) are now drawn in the see-through window, which, like the
window for stands, takes no keyboard (Plasma's shortcut that focuses a
panel and then Tab no longer reach their icons) and does not follow a
panel set to hide in Plasma's own panel settings (fault 30, piece 11).

**Where the code differs from the check.** Fault 5: the conversion is the
panel menu's moveEdgePanelIntoBar (the check named it only by its menu
words); holographic icons are lost wholly only with the projector light on
and a light height above about 0.77; "only their lower part" holds on a
bottom panel (a top panel's icons hang under their stands). Fault 19: bars
lost their glow room on 21 October (33cfd63), Plasma-held panels on 27
October (dad2e11); in 3D it is the window, not the view, that cut the glow.
Fault 29: at the default Magnification much of the cut is hidden by fault
15's oversized skin; side panels have no skin with sideways art and fall
back to the flat look, which already had the room.

**Noticed, not fixed.** A 3D holographic panel's Glow reach is not used
(its room is the base bloom's); a bar floating off the screen's edge has
its glow cut on its screen-edge side; Panels > Glow is offered by a rule
that counts the "theme" look as glowing on panels whose look then draws
none. Also found while testing: the session's content checks leave the
"bottom" panel on the right edge and segmented, which earlier steps assumed
otherwise; the new steps ask for the panel's real edge.

**Tests.** New: in `panel-scene-test`, skinned edge panels drawn as far as
their stands and holograms reach (fault 29, with a guard that free panels,
bars and flat edge panels are drawn as before), hops kept inside a hiding
panel, the glow rule on every look, the halo in the drawn area on every
edge and in bars, the fade on every edge, at Plasma's real window edge, and
nowhere else; in `dock-window-policy-test`, how far a grown icon reaches
past its panel and that Panel Studio's line follows the dock's own window
rule in every combination; in `motion-channels-test`, an animation's swell
and turn and the growth a panel can hold; in `icon-scene-test`, the tile's
reach at rest; in `dock-entry-test`, the hold and the hop room of a held
icon; in `overflow-host-test`, the dock's layer along the panel on every
edge; in `visibility-status-test`, what Plasma cuts; in
`panel-window-capability-test`, `studioSaysWhatPlasmaCutsOnAHidingPanel`
(the line and the offer on every page and edge, every hiding mode, never on
bars, free panels, panels always shown or switched off, nothing done while
bars cannot hide or a change waits, the menu's own move) and the window
rule's wiring; in `edge-panel-3d-smoke`, the glow fading on a hiding panel
(pixels on every edge), 3D glows counted as their view draws them, and Jump
on a 3D bottom panel with stands (the row held back since piece 2), its hop
never held; and two private-desktop steps in `folder-interaction-smoke`:
grown icons drawn past an always-shown panel and held whole in one that
hides (checked at the hovered icon), a panel Plasma moved drawing in
itself, and a glowing panel drawn past itself as far as its glow reaches,
fading in one that hides. The fault 1 step of `window-interaction-smoke`
runs with Magnification off, so that it still measures the Plasma panel
itself. On the code before the piece (`2f423e2`, only the new tests copied
in) every new check fails, the guard passes (`p4-oldcode`).

**Pictures** (evidence folder): `p4-grown-icons-before-after.png`
(Magnification 2.4 on the bottom, top and side panels: cut flat before,
whole after), `p4-hiding-panel-before-after.png` (the bottom panel hiding:
grown and cut before, held whole after, at the owner's settings and at 2.4;
and its cut stands, then whole after "Make it an Arch Dock bar"),
`p4-glow-before-after.png` (an always-shown panel's glow cut in a line, then
whole; a hiding panel's glow cut in a line, then fading over 3 px at
Plasma's window edge; a 3D panel's glow cut in a box, then whole),
`p4-skin-room-before-after.png` (holographic icons on a skinned panel, cut
before, whole after; icons over stands at the default lift fit in both),
`p4-studio-line-before-after.png` (Panel Studio's Pedestals and Icons >
Hologram pages, drawn by the test) and `p4-right-click-menu.png` (after
only: the widget's own menu over the see-through window; it opens beside
the panel's start rather than under the pointer, where the compositor
places it). Runs `p4-pictures-before` (the build and widget of `2f423e2`),
`p4-pictures-after` and, after the fixes the pictures found,
`p4-pictures-after2` to `after5`; the owner's files untouched.

**Review.** The pictures found two faults in the first version: a hiding
panel's glow faded at the dock's edge, inside Plasma's taller window, losing
most of the glow Plasma had shown (it now fades at the window's real edge),
and a 3D glow was cut at the panel's ends (only grown icons alone are kept
within the panel's length now). A read-only review (workflow
`wf_f55d3649-a61`: one helper each for growth, glows, the drawn area,
Panel Studio and the tests, every finding checked by a second helper) made
20 findings; two were refuted. Acted on: default always-shown panels, now
in the see-through window, lost Plasma's right-click menu over the dock
(a right-click between the icons now opens the widget's own menu, with
Plasma's panel options); a glowing panel Plasma moved, or one wearing a skin,
went into the window like grown icons should not (one shared condition
now); the window rule measured half a cell while the hold measured the
tile; turning animations and larger tiles could still poke past a hiding
panel; a decoration's glow was cut at its ends on a hiding panel; Panel
Studio could promise that bars hide before any bar had answered (now told
from Qt's version until one does); the offer's words about the system tray;
and six test weaknesses. Refuted: a wording point, and a stale observation
that could not reach the asked value (the step was made stricter anyway).
A binding loop the fixes made (the tile's reach followed the motion it
limits) was found by the private-desktop checks and removed.

**Complete suite.** 157 of 158 on the final code (`p4-suite`);
`path-travel-smoke` is the known failure of every suite since October.

**Files.** `plasma-dock-widget/contents/ui/main.qml`, `DockEntry.qml`,
`DockWindowPolicy.js`, `OverflowHost.qml`; `qml/ArchDock/Rendering/PanelScene.qml`,
`PanelSurfaceLoader.qml`, `IconScene.qml`, `MotionChannels.js`, new
`shaders/window-fade.frag`; `qml/runtime/SettingsPopup.qml`,
`VisibilityStatus.js`; `src/panel/BarHostSupervisor.h/.cpp`; comments in
`plasma-bar-containment/contents/ui/main.qml`,
`plasma-bar-shell/contents/views/Bar.qml` and
`plasma-bar-shell/contents/applet/CompactApplet.qml`; `CMakeLists.txt` (the
shader); tests `tests/tst_PanelScene.qml`, `tst_DockWindowPolicy.qml`,
`tst_MotionChannels.qml`, `tst_IconScene.qml`, `tst_DockEntry.qml`,
`tst_OverflowHost.qml`, `tst_VisibilityStatus.qml`,
`PanelWindowCapabilityTest.cpp`, `RendererCapabilityTest.cpp`,
`visibility-window.py`, `run-rendering-import-smoke.sh`; records: this
report, `CHANGELOG.md`, `docs/CURRENT_STATE.md`, `docs/KNOWN_LIMITATIONS.md`.

### Report 2

Recheck of the pushed commit `d37aecf` on a fresh clone of `origin/main`,
built with one job (2013 seconds): the piece's twelve tests passed
(`dock-window-policy-test`, `motion-channels-test`, `icon-scene-test`,
`dock-entry-test`, `panel-scene-test`, `overflow-host-test`,
`visibility-status-test`, `panel-window-capability-test`,
`edge-panel-3d-smoke`, `folder-interaction-smoke`,
`window-interaction-smoke` and `rendering-import-smoke`), and all 1147
committed files are identical to the workspace's (`recheck-p4`).

## 5. Opened folders and window lists on edge panels (faults 6, 8, 12, 13, 44)

### Report 1

A folder on an edge panel or an Arch Dock bar opens in a popup beside it;
a free panel opens shapes of its own on the desktop. This piece makes the
popup's Ring and Fan the free panel's, draws Folder item stands in it,
opens it on its folder on side panels, and keeps an icon's window list on
the icon. Free panels' own openings and popups are unchanged.

**Fault 6 (Ring folders show only some items).** The edge Ring is now the
free panel's small ring, at the first of its sizes that fits the popup:
four named items stand on a ring about 310 px across beside the folder, all
of them whole (before: two of four, the others outside the popup with
nothing to show they were there). Up to six named items share one ring;
with more, six are shown and the wheel, the keys or a drag bring the others
round, one item a notch, from the first to the last. Without names a second
ring round the first holds up to seventeen at once. Very large items (the
folder's Icons set to Huge) give way to the popup: two at once with names,
five without. A saved Möbius opens as this ring, as before.

**Fault 13 (the edge Fan is a half circle).** The edge Fan is now the free
panel's Fan: it opens Fan opening wide (90 degrees by default, 40 to 160),
centred on the way out of the panel, with the free Fan's size and number of
items at once, and its end items stand out of the panel's line (before: a
half circle whose end items stood level with the folder, on a bottom panel
their names on the panel's edge). Where the panel's icons are drawn past
their places (on stands, or in a hologram's light), the Fan's ends keep
4 px clear of them, and the Fan grows only as far as that needs. A folder
of one item stands it straight out. Panel Studio now offers Fan opening on
edge panels and bars, right under Folder layout, whenever their folders
open as a fan (Fan, and a saved Arc or Along the dock), and hides it with
Grid, Ring and Möbius; Ring size and how far a folder opens along the dock
stay free-panel settings.

**Fault 12 (folder item stands), the owner's choice: drawn as free panels
draw them.** An edge panel's or a bar's popup now stands its items on
Folder item stands as a free panel's opening does: the shape, Same or Own
settings, look, colour, opacity, glow and motion, in the panel's look where
the stand wears it, and on a 3D panel seen at the panel's own stand angle.
Each item's place grows by its stand and its stand's motion; the name
stands under the stand.

**Fault 8 (side panels: a folder opens away from itself).** The popup is
now laid out before it is measured, so it opens on its folder whatever was
opened before it (before: a side panel's popup was placed by the height of
the folder opened before it, up to about 150 px along the panel). A folder
clicked while another folder's popup is still shown now opens on itself too
(before: on the first folder, on every edge).

**Fault 44 (window lists jump to the screen's middle).** An icon's window
list on an edge panel or bar is attached to a line through the icon along
the edge, so Plasma no longer moves it to the middle of the screen when the
icon stands near it (before: up to half the list's length beside its icon;
32 px in the pictures). Across the edge it opens where it did.

**Choices.** Fault 12 is the owner's choice (stands drawn like free
panels). One more choice of mine, which the owner can change: an item on a
stand does not rise into its place as the popup opens (it would pass over
its stand); a free panel's opening does not raise its items either. Items
without stands keep their rise.

**For the owner to know.**
- Fan is the default folder layout, so every edge panel's and bar's Fan
  changes from a half circle to a 90-degree fan: three named items at once
  instead of four (four icons alone instead of up to nine); the rest come
  with the wheel.
- On top and right panels a Ring now turns clockwise, like the free ring.
- Edge panels and bars with icon stands now show stands in their opened
  folders by default (Folder item stands is Same by default), and their
  popups are taller by the stand.
- The stands' glow is cut at the popup's edge, where a free panel's opening
  keeps 12 px round its items.
- Free panels' own popups (a Grid on a flat panel, or a folder whose path
  cannot be traced) keep their old ways, by the rule that free panels are
  the reference: no stands, the half-circle Fan, and a side popup placed by
  the folder opened before it; a free panel's window lists can still be
  moved to the screen's middle by Plasma.

**Where the code differs from the check.** Fault 6: the stretch was not the
only cause: the popup's ring never went below a 140 px radius either, about
twice the free ring's; with names a second ring never fits the popup, so
"a second round it" happens without names, and with names six are shown at
once (the free ring's own step for a short screen). Fault 8: a folder
clicked while another's popup was shown also opened on the first folder, on
every edge; Plasma's own left and right placement is not at fault. Fault
13: the opening was already centred and Fan opening was already in the
widget's settings; Panel Studio's rule, not the schema, kept it from edge
panels. Fault 44: "the middle" is the screen's own middle, whatever room
panels take; side panels were hit too.

**Noticed, not fixed.**
- On top and right panels the icons take their outward side as on bottom
  and left panels (fault 23, piece 10), so their window lists can open over
  the panel; the private-desktop check holds every list to its icon along
  the edge, and across it on bottom and left panels only.
- A panel moved in Plasma's own way is put back on its saved edge within a
  fraction of a second (fault 30, piece 11). Piece 4's private-desktop step
  for that case caught the dock in its panel only in that moment and failed
  once the new steps ran before it; it now counts the dock leaving
  Arch Dock's window over the panel instead of sampling it.
- Animated folder stands (here and on free panels) keep moving in a closed
  popup until another folder opens: recorded for the queued light RAM/GPU
  task.
- Folder stands set to Same do not take the panel's stand glow colour, its
  glowing looks' palette or its Lightning background (on free panels too).
- On 3D panels Panel Studio offers the folder stands' View angle and relief
  rows, which cannot act there; Folder item stands is offered on content
  that holds no folders (Tasks). For piece 6.

**Tests.** New: in `dock-geometry-test`, the edge Ring against the free
small ring on every side (2 to 6 named, 12 without names) and kept to its
popup's room (12 named, a second ring with room, a lower room, Huge items),
the edge Fan against the free Fan (72 rows: four sides, three openings,
names on and off, 1, 3 and 24 items), its clearance from the dock's icons,
its centre in a short view, and cells holding their stands; in
`folder-expansion-test`, every child of an edge Ring whole on every edge
(also Möbius and Huge), the ring turning with the wheel and the keys, the
edge Fan Fan opening wide on every edge (also one item, a free panel's
popup, large icons with names off, a long folder at 160) and clear of the
dock's icons, stands under the items on every layout and side, at the
panel's 3D angle, with room for their motion and no rise, the host passing
them on every edge and not on free panels, a side popup opening on its
folder after folders of other sizes and a shown popup moving onto another
folder; in `window-preview-popup-test`, the window list's line along every
edge and, on the private Wayland session, a list beside the screen's middle
staying on its icon; in `platform-geometry-test`, the stand motion's
amounts; in `panel-window-capability-test`, Panel Studio's Fan opening row
on the bottom panel and a bar for every saved layout and the popup's
wiring; in `edge-panel-3d-smoke`, the stand angle a 3D edge panel gives its
folders; in `folder-interaction-smoke`, a top panel's Fan clear of its
icons on stands, stands drawn red on every edge (counted in the popup's
picture), Same, a free panel's popup without them, side popups on their
folders, rings of 2, 4 and 6 whole on every edge and a saved Möbius, the
five-item and 48-item Fans on their arcs; in `window-interaction-smoke`, a
window list near the screen's middle on its icon on every edge, in the
panel and in Arch Dock's window over it, from the menu and by hover.

**Old-code proof** (`p5-oldcode/run`): on the code before the piece
(`d37aecf`, only the new tests copied in) every new check fails; the guards
pass. The private-desktop sessions, with the earlier new steps cut out one by
one, fail at each new step in turn: Apply refuses Fan opening on an edge
panel; the five-item Fan's end items lie on the panel's line; no stand is
drawn; the left panel's popup lands 156 px off its folder; a Ring of two
shows one; the window list's middle is the screen's middle.

**Pictures** (evidence folder; the owner's three edge panels on the private
test desktop, test folders only; before = the code of `d37aecf`):
`p5-ring-before-after.png`, `p5-ring-counts-before-after.png` (2, 6, 12 and
12 without names), `p5-fan-before-after.png` (bottom, top, side; 160; the
top panel with stands), `p5-folder-stands-before-after.png` (bottom, top,
Same, 3D), `p5-side-placement-before-after.png`, `p5-bar-before-after.png`
(the bottom panel made a bar) and `p5-window-lists-before-after.png` (from
the private window session). Runs `p5-pictures-before`,
`p5-pictures-after`, `p5-window-lists-before`, `p5-window-lists-after`; the
owner's files untouched.

**Review.** A read-only review (workflow `wf_2b68cc09-e77`: one helper each
for the Ring, the Fan and Panel Studio, the stands, side placement and window
lists, and the tests, every finding checked by a second helper) made four
findings; three held and were fixed: a side panel's Fan moved off its
folder when the popup's view was shorter than the popup (large icons with
names off, or a long folder's notice), now sized to the view and shrunk
about the folder; moving stands (Bob, Float, Pulse, Sway) were cut at the
popup's edge, now given room for their motion (the motion's amounts are
now read from one place by the stands on panels and in folders, with the
same values); and the window-list check could take a sample from the edge
before. Refuted: animated stands moving in a closed popup (free openings
do the same; noted above).

**Complete suite** (`p5-suite`, serial, on the working tree): 157 of 158
passed in 58 minutes; `path-travel-smoke` failed as it does before this
piece (the known gate, the same failure in `p4-suite`).

**Files.** Code: `qml/ArchDock/Rendering/LayoutEngine.js`,
`FolderExpansion.qml`, `PlatformGeometry.js`, `IconScene.qml` (the stand
motion's amounts read from PlatformGeometry, same values);
`plasma-dock-widget/contents/ui/FolderExpansionHost.qml`,
`WindowPreviewHost.qml`, `main.qml`; `src/panel/PanelWindowSettings.cpp`,
`src/model/PanelSettingsSchema.cpp` (a comment); `CMakeLists.txt`
(window-interaction-smoke's time limit 120 -> 180 s). Tests:
`tst_DockGeometry.qml`, `tst_FolderExpansion.qml`,
`tst_WindowPreviewPopup.qml`, `tst_PlatformGeometry.qml`,
`PanelWindowCapabilityTest.cpp`, `RendererCapabilityTest.cpp`,
`data/studio-truth-matrix.json`, `visibility-window.py`. Records: this
report, `CHANGELOG.md`, `docs/CURRENT_STATE.md`,
`docs/KNOWN_LIMITATIONS.md`, `docs/INSTALL.md`, `docs/shared-renderer.md`.
