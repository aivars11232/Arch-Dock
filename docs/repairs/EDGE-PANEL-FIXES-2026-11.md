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
