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

### Report 2

Recheck of the pushed commit `fad4397` on a fresh clone of `origin/main`,
built with one job (1908 seconds): the piece's thirteen tests passed
(`dock-geometry-test`, `folder-expansion-test`, `window-preview-popup-test`,
`platform-geometry-test`, `icon-scene-test`, `folder-easing-test`,
`panel-window-capability-test`, `studio-truth-matrix-smoke`,
`edge-panel-3d-smoke`, `folder-interaction-smoke`, `folder-anchor-smoke`,
`window-interaction-smoke` and `rendering-import-smoke`, 1716 seconds).
Of the 1147 committed files, 1138 are identical to the workspace's; the
other nine are the files piece 6 was being written in while the recheck
ran, and each of them in the clone is byte for byte the one in `fad4397`
(`recheck-p5`).

## 6. What Panel Studio offers on edge panels and bars (faults 16, 18, 31, 32, 33, 34, 35, 39)

### Report 1

Panel Studio shows a setting only where it acts. On edge panels and bars
some settings that act were hidden, and some that do nothing were shown.
This piece puts each one right. A free panel's pages are as they were,
except for fault 31's Notifications, which the check names for free panels
too.

**Fault 16 (Empty edge panels and bars: no drop and folder settings).** An
Empty panel counts as taking drops on every host now, not only a free one.
Its Panels > Behavior page holds Accept drops, Folder layout, Fan opening
(piece 5's rule), the folder animation's speed and easing, Expand folders on
click and Always show folder item names, beside how it hides: the same rows
as a Launcher panel. Plasma's own Configure dialog and a saved profile's
copy take them as well, and a change made in either reaches the panel.

**Fault 31 (Notifications and Indicators).** Icons > Notifications
(badges, task progress, launch feedback) is offered on an Empty panel,
edge, bar or free, while it holds an application among its own items (a
desktop entry of an application it was given, or an application the dock
knows; a link shortcut is none); with folders, files and links alone the
page stays away, and the panel keeps its values for later. A change to them
still waiting in Panel Studio when the panel's last application is taken off
it on the desktop is dropped, and the panel's other waiting changes are
kept, instead of Apply refusing them all. Icons > Indicators is offered on
Launcher edge panels and bars, whose pinned applications are marked while
they run; not on an Empty panel, whose own items never run, and not on a
free panel, which draws no marks.

**Fault 18 (3D edge panels and bars: no Panelpaper list, Reset material
does nothing).** An edge panel's or a bar's 3D plate is made along its edge
and wears the flat panelpaper. Its Appearance page now has the Panelpaper
list again, under its heading, with the look's own settings (a Lightning
look's background, colour and strike rate) beside it as when it is flat;
the choice dresses the plate in 3D. A decoration worn in the plate's place
greys the list out, as on a flat panel. Reset material, which reset a free
panel's 3D look and found nothing here (a script error), is no longer
offered there, and asked for anyway it does nothing and raises no error. A
free 3D panel keeps its 3D Panelpaper and the button.

**Fault 32 (Neon glow and Aurora glow on edge panels and bars).** An edge
panel's or a bar's flat look is a band drawn without a halo, so that its
light stays in the panel. Neon's light is all halo and Aurora's is in its
curtains, so their glow row did nothing there; it is no longer offered on a
flat edge panel or bar in those looks. A value set in another look is kept.
Lightning, Plasma and Circuit glow stay; a 3D edge panel's looks keep their
glow; free panels keep every glow.

**Fault 33 (the preview's hover animation).** On Icons > Behavior the
Studio's preview shows one icon as under the pointer playing the animation
the pointer starts; it now does so for edge panels and bars as for free
panels, flat and in 3D.

**Fault 34 (Pedestal height for Auto stands on 3D edge panels).** Pedestals
> 3D offers Pedestal height on a 3D edge panel or bar while Shape is Auto,
as on a free panel; with another shape the value is kept unseen. Offering it
showed what follows, which I fixed in this piece, since the setting would
otherwise draw wrongly over most of its range:
- An edge panel's camera stands very near its panel, so a stand reaching
  toward the viewer (a stand lying on the tilted plate: an Auto column, or
  a column made thick) is seen much larger and further out than its outline
  from far away, by which the icon was placed. Above a Pedestal height of
  about 0.6 (and a Column's Thickness above about 2, which edge panels have
  offered since piece 2) the stand's top was drawn over its icon: at 1.2,
  or Thickness 3, its lower half; at Thickness 4 all of it. Each icon now
  clears its stand as it is seen (the larger of the two outlines). Stands
  that were not that tall are where they were.
- A column taller than about 1.8 icon sizes reaches almost to that camera
  and is seen as a spike running off the screen, its icon carried along. A
  free panel's camera is far away and shows no such thing.
- A stand's own motion (Bob, Float, Pulse) still moves the stand alone: its
  icon is held clear of the stand's highest bob and stays still.
- A stand of another shape made to reach almost to the camera (an Orb, or a
  wide Column, at a great Thickness) cannot be measured as seen: its icon
  keeps the place its outline gives it, as before, and the stand still
  covers it (written in the known limitations).

**Fault 35 (3D quality on edge panels).** See the choices.

**Fault 39 (a saved profile's edge panel offers only Always visible).** The
hiding choices are worked out from the panel's own record now: its edge and
whether Plasma or Arch Dock's bar host shows it. A profile's panel that is
not on the desktop is offered what it would be offered there, with its own
choice selected; a bar's copy, while this Qt cannot hide bars, shows the
orange line in its place. The Profiles page's list says which panels are
bars. A preset tried on a new panel (always one of Arch Dock's bars) is
offered the bar's choices, and the one chosen is the kept bar's. A
profile's edge panel also showed orange "Visibility detail:" (Behavior) and
"Placement detail:" (General, the page it opens on) lines with nothing after
them: the Studio read the empty state it keeps for a profile's copy as a
problem (the old code did too). Both are gone.

**Choices** (each can be changed later):
- Fault 35, as the owner asked: I picked what matches free panels best.
  A 3D edge panel's or bar's 3D page now offers **Render quality** under
  Tilt, as a free panel's 3D page does: Low, Medium or High, Medium unless
  chosen (the default since 26 November, breakage step 2). Nothing else of
  a free panel's 3D page joins it there (the owner's 26 October words: one
  3D option, a thin plate with Tilt). The other way, keeping Tilt alone and
  correcting the texts, would have left edge panels without High.
- Fault 34, mine: on edge panels and bars Pedestal height goes up to 1.2
  icon sizes (a free panel's to 2), and a column saved taller (on a free
  panel moved to an edge, say) stands 1.2 tall there. Up to 1.2 the edge
  column looks as a free panel's does, its icon on top; taller, it becomes
  the spike described above.

**For the owner to know.**
- Launcher edge panels and bars now have an Icons > Indicators tab, and
  Empty panels holding an application an Icons > Notifications tab.
- Pedestal height on edge panels goes to 1.2, not 2 (see the choices).
- Tall stands on 3D edge panels (Thickness above about 2 on a Column) now
  hold their icons further out, above their tops as seen; the panel's
  window grows for them as for any icon past the panel.

**Where the code differs from the check.** Fault 18: the list was hidden by
the rule that a panel in 3D takes its look from its 3D page, which an edge
panel's 3D page does not hold; Reset material's error was its reading of
settings the panel is not offered. Fault 31: Launch feedback followed the
same rule as Notifications, and goes with it. Fault 32: the glow acts on a
3D edge panel's looks, so the rule is for flat bands only. Fault 39: a new
panel a preset is tried on had the same fault, by the same cause.

**Noticed, not fixed.**
- Piece 5's report passed two things it noticed to this piece: on 3D panels
  the folder stands' View angle and relief rows are offered but cannot act,
  and Folder item stands is offered on content that holds no folders
  (Tasks). Both are on free panels' pages too, and they are not among the
  45 faults, so they are left for the owner to decide (free panels are the
  reference).
- The offscreen test renderer draws no Canvas shadow, so no offscreen
  picture can show a flat look's halo at all; fault 32's guard checks the
  band and the rule that leaves the halo out instead of pixels.

**Tests.** New or changed in `panel-window-capability-test` (offscreen):
- `studioFolderShapeRows`: the edge part also on an Empty top panel and an
  Empty bar (Fan opening 125).
- `emptyFreePanelShowsItsBehaviorPage`: an Empty top panel and an Empty bar,
  flat and in 3D, have a Launcher panel's rows; Plasma's dialog offers them;
  changes made behind the Studio's back, `setDockConfiguration` and a
  profile's copy take them; a Tasks panel's page holds how it hides alone.
- `emptyPanelsOfferNotificationsWhileHoldingApplications`: Empty top panel,
  bar and free panel: nothing with folders, files and a link; all three rows
  with an application, its badge, progress and launch feedback shown and
  each switched off; the rows go with it and the values stay.
- `studioDropsAChangeToASettingThatWent`; `launcherEdgePanelsAndBarsOfferIndicators`
  (every content type on the bottom panel, a bar and a free panel; a running
  pinned launcher marked; the switch reaching the applet).
- `edgePanelIn3DOffersItsOwnSettings` (was `edgePanelIn3DOffersItsTiltAlone`):
  the edge 3D set, Render quality as a free panel's, High, Low and Medium
  applied and kept after a restart, a bar, a profile's copy.
- `edgePanelIn3DWearsItsOwnPanelpaper`, `studioEdgePanelIn3DShowsItsPanelpaper`
  and `edgeAutoStandsIn3DOfferPedestalHeight` (the last two also with real
  graphics in `runtime-ui-interaction-smoke`; 0 to 1.2 on edges, 2 on a free
  panel); `edgeBandsOfferNoNeonOrAuroraGlow` (with the flat renderer's halo
  rule as a guard).
- `studioPreviewPlaysHoverAnimations` (edge panel and bar now),
  `studioEdgePreviewPlaysTheHoveredIconsAnimation`.
- `profilePanelsOfferTheirOwnVisibilityModes` (Behavior and General of a
  profile's panels; bars that cannot hide), `newPanelTrialsOfferTheirBarsVisibilityModes`.
- `studioEdgePagePictures` (pictures only; skipped without an evidence folder).
With real graphics in `edge-panel-3d-smoke`: `studioEdge3DPageOffersRenderQuality`
(the preview's own view drawing High) and `studioEdge3DPreviewPlaysHoverAnimations`;
`RendererCapabilityTest::edgeStandsStandUnderTheirIcons` steps G (a Column
at Thickness 4, Auto at 0.3, 1.2 and a saved 2, on every edge) and H (a
bobbing stand's icon still within half a pixel; an Orb at Thickness 4
keeping its icon by the panel); `edgePanelDrawsAtItsRenderQuality` (each
quality's size and smoothing, pictures against Medium drawn twice: 0 px
apart, High and Low 15 000 and 19 000); `edgePlateWearsItsPanelpaper`.
`tst_PanelScene::test_edgeBandDrawsNoLookGlowForNeonOrAurora` (a guard) and
`tst_PlatformGeometry::test_edgeStandReachSeenThroughTheNearCamera`.

**Old-code proof** (`p6-oldcode/run`): on the code before the piece
(`fad4397`), with only the test files copied in, every new and changed
check fails where it should: the fourteen Studio tests at their first
check of the fault, the geometry test (no such function), the stands test
at the Column of Thickness 4 and Auto at 1.2 (covered) and a saved 2 (seen
as a spike), both real-graphics Studio tests and both native Studio pages.
The guards pass there: the band draws no halo, and Render quality and the
panelpaper already acted on edge views (so the offered rows act). The two
Studio fixes the review led to were also shown failing with only that part
taken out (`p6-focus/t9-without-fix`, `t11-without-fix`).

**Pictures** (evidence folder; Panel Studio and the 3D stands in a private
KWin; BEFORE = `fad4397`, AFTER = this piece; TEST VIEW banner):
`p6-16-before-after.png`, `p6-31-before-after.png`, `p6-18-before-after.png`,
`p6-32-before-after.png`, `p6-33-before-after.png` (the hover state; a still
cannot show the turn), `p6-35-34-before-after.png`, `p6-39-before-after.png`,
`p6-stands-before-after.png`.

**Review.** A read-only review (workflow `wf_e4d02f49-700`: six reviewers,
each finding checked apart by two skeptics, 32 helpers) gave 13 findings: 6
confirmed, 1 plausible, 6 refuted (`p6-review.json`). Fixed:
- a change to Notifications waiting in Panel Studio when the panel's last
  application was taken off it kept Apply from working (a refused draft now
  names its field; Panel Studio drops that change after an outside change);
- a link shortcut counted as an application;
- a tall stand's own motion moved its icon every frame;
- a stand of another shape reaching the camera threw its icon far out;
- the smoke's check for skipped Studio tests failed a build without 3D;
- two tests that could not fail for the reason they named (the Render
  quality test read back its own draft; the quality test computed its sizes
  from the renderer's own values and had no picture control).
Refuted: launch feedback on Empty panels (it does show), a Pedestal height
above 1.2 shown as such (it is capped where it is drawn), a preset trial's
detail lines, and two test doubts. The empty "Placement detail:" line was
refuted as older than the piece; I fixed it with its twin on Behavior.

**Complete suite** (`p6-suite`, serial, on the working tree): 157 of 158
passed in 3569 seconds; `path-travel-smoke` failed at its interaction matrix,
before the piece's code, as in every piece (the known gate, the same failure
in `p5-suite`).

**Files.** Code: `src/panel/PanelWindowSettings.cpp`, `PanelWindowEntries.cpp`,
`PanelWindowNativePlacement.cpp`, `PanelWindow.h`, `PanelSettingsTransaction.h`
and `.cpp`, `ProfileManager.cpp`; `qml/runtime/SettingsPopup.qml`;
`qml/ArchDock/Rendering/PlatformGeometry.js`, `optional3d/PanelScene3D.qml`;
`CMakeLists.txt` (a comment). Tests: `PanelWindowCapabilityTest.cpp`,
`RendererCapabilityTest.cpp`, `tst_PanelScene.qml`, `tst_PlatformGeometry.qml`,
`run-rendering-import-smoke.sh`, `visibility-window.py`,
`data/studio-truth-matrix.json`. Records: this report (and piece 5's Report
2), `CHANGELOG.md`, `docs/CURRENT_STATE.md`, `docs/KNOWN_LIMITATIONS.md`,
`docs/shared-renderer.md` (its quality table no longer matched the code),
`docs/INSTALL.md` (Pedestal height is on Pedestals > 3D, and its edge
maximum).

### Report 2

Recheck of the pushed commit `6b5aa6d` on a fresh clone of `origin/main`,
built with one job (2173 seconds): the piece's eleven tests passed
(`profile-manager-test`, `panel-window-capability-test`, `update-guard-test`,
`panel-visibility-test`, `platform-geometry-test`, `panel-scene-test`,
`rendering-import-smoke`, `edge-panel-3d-smoke`, `studio-truth-matrix-smoke`,
`runtime-ui-interaction-smoke` and `settings-editor-model-test`, 1728
seconds), and all 1147 committed files are identical to the workspace's
(`recheck-p6`).

## 7. Panel Studio's preview of edge panels; segmented edge panels (faults 17, 20)

### Report 1

Panel Studio's preview now draws an edge panel or a bar as the desktop
does, and a Plasma-held edge panel split into segments draws its look
along the whole panel, as a segmented bar does. Both faults also asked for
an Empty edge panel's own items, which the Studio and Apply looked for in
the wrong place; that part is shared. Free panels, the preset cards'
previews and bars on the desktop are drawn as before.

**Fault 17 (the preview).** The preview drew every edge panel and bar as a
card lying along the bottom or the left. It now gets the panel's real edge,
its thickness and who shows it (Plasma or Arch Dock's bar host), and lays
the row out as the dock does (the icon's cell, the room the dock keeps for
Magnification and for icons that move, no scaling or turning):
- a top panel's stands, holograms, decoration and 3D tilt point away from
  the top edge, a right panel's away from the right;
- a flat edge panel's look runs to the panel's ends, a bar's look along the
  bar, as thick as the panel;
- the picture is fitted to all it draws, so floating holograms and stands
  are no longer cut at the card's edge;
- a side panel's card is as tall as it needs (up to half the window), so
  the panel is no longer drawn very small;
- changing Panels > General > Edge moves the preview at once (the preview
  read its mode once, when the panel was chosen).
A saved profile's panels and a preset tried on a new panel (a bar) are
drawn so too. An Empty edge panel or bar is drawn with the folders, files
and applications it holds, as on the desktop: flat (where it was bare), and
in 3D or with a skin (where it showed stand-in icons; not in the check).
Holding nothing it is still drawn bare flat, and with the stand-ins in 3D
or a skin (a bare 3D preview would draw a stand and a bubble on each empty
place).

**Fault 20 (segmented edge panels).** A Plasma-held edge panel split into
segments drew a short strip of its look under each segment, with bare gaps
between, and lost its picture, holographic panel, decoration and glow. It
is now drawn as a segmented bar is:
- the panel's own look runs along the whole panel, its band end to end;
- an Inherited segment draws nothing of its own over it, a Solid one its
  own background (colour, corners) over the band;
- the picture, holographic panel, decoration and glow are drawn, the
  decoration from the first icon to the last, the glow reaching past the
  panel as on an unsegmented one (piece 4's room);
- a closed segment keeps its grip over the band and opens under the
  pointer;
- Panels > Segments offers "Surface motion on hover" there only for Solid
  segments: under the panel's band only a Solid background is a segment's
  own surface for the motion to move. A value kept on another segment
  stays.
On an Empty edge panel or bar, Panels > Segments now lists the items the
panel holds, with a switch for each under a Custom segment, and Apply takes
a segment holding one (it was refused as foreign). A saved profile's copy
the same. A segment still cannot take an application the edge panels share,
which an Empty panel does not show.

**Choices** (edge panels follow how the desktop's bars draw segments; each
can be changed later):
- Inherited and None look the same on edge panels, as in a bar: only a
  Solid background adds anything.
- A closed segment on an edge panel keeps its grip and opens on hover. A
  bar hides such a segment whole (and so it cannot be opened); that rule is
  not taken over.
- The decoration runs from the first icon's middle to the last's, whatever
  the end segments' padding, as on the panel unsegmented; an empty Solid
  end segment (as Add segment makes one) draws its own background, while
  an empty Inherited or None one takes the decoration to its middle, so
  that no stretch of the panel is left bare.
- "Surface motion on hover" is hidden for non-Solid segments on Plasma-held
  edge panels only, where this piece makes it do nothing; bars and free
  panels keep the row.
- An Empty edge panel holding nothing keeps the stand-ins in its 3D or
  skinned preview (see fault 17).

**For the owner to know.**
- A side panel's preview card is taller than before.
- A segmented edge panel with a glow, always shown, is drawn in the
  see-through window as an unsegmented one is (piece 4), with its known
  lack of keyboard Tab focus.
- A decoration's launcher seat leaves an empty place in its segment, as in
  a bar.

**Where the code differs from the check.** Fault 17: the preview's panel
had no screen edge at all (the dock widget gives one), so everything that
points away from an edge followed the bottom or left; it had no thickness,
so the band, the bar's look and the 3D plate's depth were never used; and
the Studio's preview mode was set once, when the panel was chosen. Fault
20: more was lost than the check names: each segment's strip took only the
look, its colour and opacity, so Lightning's background, the colour
palette, the look's own glow and speed and the sparkle went too; all are
drawn again with the panel's look. "A segment cannot hold the panel's own
items" was no drawing fault: the shared dock has no entries for Empty
content, and three places (the Segments list, Apply's check and a preset
tried on a new panel) took a panel's items from it, by asking whether the
panel was a free one instead of whether it holds its own items, as the
desktop asks.

**Noticed, not fixed.**
- Bars (not among the 45): a closed Inherited segment in a bar is not drawn
  at all, so it cannot be hovered open; and a bar's "Surface motion on
  hover" moves nothing on a segment without a Solid background.
- Free panels (the reference, not among the 45): a free row split into
  segments draws each segment's own strip, without the decoration, glow,
  holographic panel or picture.
- A preset tried on a panel shows the preset's stand-in icons in the
  preview, as on a free panel.
- Where every segment has a small Padding of its own (an icon cell and
  twice the padding thinner than the band), the band is cut at its long
  sides; a Solid segment deeper than its panel is drawn past it where the
  panel's window reaches past (a glow, Magnification). Both written in the
  known limitations.

**Tests.** New in `panel-window-capability-test` (offscreen unless said):
- `studioPreviewDrawsEdgePanelsAsTheyAre` (every edge, Plasma-held and bar:
  the edge, the thickness, the dock's row, the same frame as the desktop's),
  `studioPreviewFollowsTheDraftedEdge`,
  `studioPreviewDrawsProfileAndTrialPanelsOnTheirEdges` (a profile's bar copy
  and a preset tried on a new panel);
- `emptyEdgePanelSegmentsHoldTheirOwnItems` (a side panel and a bar: a
  segment takes one of its items; a shared launcher and an unknown item are
  refused; a profile's copy; the shared dock's panels and a free row as
  before; a source guard that no place picks a panel's items by its host),
  `studioSegmentsListAnEmptyEdgePanelsOwnItems` (the list, the switches,
  Apply, a profile's copy), `studioPreviewDrawsAnEmptyEdgePanelsOwnItems`,
  `studioPreviewOfASkinnedOr3DEmptyEdgePanelDrawsItsItems` (skin, 3D, and
  the stand-ins kept when it holds nothing);
- `studioSegmentMotionOnlyWithABackgroundOfItsOwn` (the bottom panel, a bar,
  a free row, profile copies; a kept motion stays through Apply);
- `studioEdge3DPreviewStandsOnItsOwnEdge` (real graphics, in
  `rendering-import-smoke`), `studioEdgePreviewPictures` (pictures only).
`tst_LivePanelPreview`: seven edge picture tests (stands and holograms on
their own edge, the dock's row for Magnification and motion, the look to
the panel's ends, everything inside the card, a side panel's height,
segmented panels drawn as the desktop draws them; cards and free panels as
before). `tst_SettingsEditorModel::test_previewEntriesWhereSegmentsAreNotOffered`.
`tst_PanelScene`: a segmented edge panel's look along the whole panel on
every edge (with its pixels), its picture and holographic panel, its glow
reaching past it and fading at a window it cannot pass (segmented rows),
a closed Inherited segment opening on hover; guards for free rows and bars.
`tst_PanelDecoration2D`: the decoration from the first icon to the last
(padded and empty end segments). `folder-interaction-smoke`: a segmented
bottom panel's band, glow past the panel, decoration and holographic panel
on the private desktop.

**Old-code proof** (`p7-oldcode/run`): on the code before the piece
(`6b5aa6d`), with only the test files copied in, every new check fails
where it should: the eight new Studio tests at their first check of the
fault, the edge picture tests (stands and holograms, the row, the card,
the side height, segmented pictures), the editor model's, the scene's
segmented rows and the decoration's; the real-graphics 3D preview check
fails there too. The guards pass: the segment transactions, cards and
free panels' previews, free rows and bars. The proof caught one of my
tests passing on the old code: the "look to the panel's ends" check read
the grab's alpha, which is always full (the window behind is opaque); it
now compares with the window's white and fails on the old code in all four
rows. The scene tests' pixel checks had the same mistake and were put
right the same way (shown with a probe: the old code leaves the gap and the
panel's start bare). The folder smoke's new step was not run on the old
code, to spare the GPU: the same properties are shown old by the scene
tests.

**Pictures** (evidence folder; TEST VIEW banner; BEFORE = `6b5aa6d`, AFTER =
this piece). Panel Studio's preview in a private KWin:
`p7-17-stands-before-after.png`, `p7-17-holograms-before-after.png`,
`p7-17-look-before-after.png`, `p7-17-3d-before-after.png`,
`p7-17-empty-items-before-after.png`. The private test desktop (copies of
the owner's three edge panels, each split into a main segment holding
Dolphin and Konsole and a Solid capsule holding the test folder Projects;
nothing else that glows or moves): `p7-20-look-before-after.png`,
`p7-20-glow-before-after.png`, `p7-20-decoration-before-after.png`,
`p7-20-hologram-picture-before-after.png`, `p7-20-closed-before-after.png`;
the Segments page `p7-20-studio-segments-before-after.png`; after only,
`p7-preview-matches-desktop.png`. The hover-open of a closed segment is
shown by the tests, not in a picture.

**Review.** A read-only review (workflow `wf_9e2bbe8e-071`: four reviewers,
each finding checked by a skeptic, 11 helpers) gave 7 findings: 3
confirmed, 4 refuted (`p7-review.json`). Fixed:
- a saved profile's copy of an edge panel or bar was previewed without the
  room the desktop's Magnification needs (a profile keeps no shared
  settings), so its look stopped short of its ends; the preview now takes
  the desktop's Magnification, which the dock draws the copy with once the
  profile is applied (`studioPreviewDrawsProfileAndTrialPanelsOnTheirEdges`
  checks the room);
- a badge, progress or launch status switched off in a waiting change came
  back in the preview when the applications reported again; it now stays
  off (the Segments page's own list had the same flaw, in the same helper,
  and is fixed with it);
- with a decoration worn, an empty Inherited or None segment at a
  segmented edge panel's end was left with no look at all (the decoration
  takes the band's place, and such a segment draws nothing of its own): the
  decoration now runs to that segment's middle (a new decoration test row).
Refuted: reduced motion in the edge preview's row (it is read), the live
entries refresh, reading a panel's items twice per projection (only where
both lists are built), and Solid segments past the panel in the see-through
window (written in the known limitations as a choice of the design).

**Complete suite** (`p7-suite`, serial, on the working tree): 157 of 158
passed in 3806 seconds; `path-travel-smoke` failed at its interaction
matrix's travel step, before the piece's code, as in every piece (the known
gate).

**Files.** Code: `qml/ArchDock/Rendering/previews/LivePanelPreview.qml`,
`qml/ArchDock/Rendering/PanelScene.qml`, `PanelSegment.qml`,
`renderers/PanelDecoration2D.qml`; `qml/runtime/SettingsPopup.qml`,
`SettingsEditorModel.js`; `src/panel/PanelWindow.h`,
`PanelWindowEntries.cpp`, `PanelWindowSettings.cpp`, `PanelWindowPresets.cpp`.
Tests: `PanelWindowCapabilityTest.cpp`, `tst_LivePanelPreview.qml`,
`tst_SettingsEditorModel.qml`, `tst_PanelScene.qml`,
`tst_PanelDecoration2D.qml`, `run-rendering-import-smoke.sh`,
`visibility-window.py`. Records: this report (and piece 6's Report 2),
`CHANGELOG.md`, `docs/CURRENT_STATE.md`, `docs/KNOWN_LIMITATIONS.md`,
`docs/shared-renderer.md`.

### Report 2

Recheck of the pushed commit `6df2b0e` on a fresh clone of `origin/main`,
built with one job (2139 seconds): the piece's eight tests passed
(`panel-window-capability-test`, `settings-editor-model-test`,
`panel-scene-test`, `panel-decoration-test`, `live-panel-preview-test`,
`folder-interaction-smoke`, `rendering-import-smoke` and
`studio-truth-matrix-smoke`, 1461 seconds), and the committed files are
identical to the workspace's: of 1147 compared, the 12 that differ are the
next piece's work in progress, none of piece 7's (`recheck-p7`).

## 8. Icon size past the thickness (fault 41); an edge panel set to a length (fault 40)

### Report 1 (part 1: fault 41)

**Fault 41 (Icons > Size past the thickness).** On an edge panel or bar
Icons > Size went up to 128 whatever the panel's thickness, so larger icons
stuck out of the panel's look or were cut along its sides. It now stops at
what the panel's thickness holds (the thickness less 8, the depth of its
band), never below the size the panel already has, and the row says that a
thicker panel (Panels > Size) holds larger icons. A drafted thickness moves
the stop at once. A thicker panel still takes its icons along; a panel
made thinner now takes them no further than its new stop (icons set at 68
on a 76 px panel became 43 at 48 px, past its 40 px band).

**Choice** (can be changed later): Size stops at what the panel holds, as a
free panel's stops where its icons fit. The check's other way, a larger icon
making the panel thicker, would move Plasma's panel on every step of the
Size control. The stop is the thickness less 8, which holds every built-in
preset's own pair; it is Panel Studio's only, so a preset or a saved
profile keeps its own pair.

**Fault 40 (Fit content off), in progress.** Designed and built: the dock
fills a Plasma panel set to a length, its look runs the length with the
row centred, a row longer than the panel is drawn smaller
(`p8-design.md`; pictures `p8-40-before-after.png`,
`p8-40-side-before-after.png` show it working on the private desktop). The
complete suite then found five checks failing: Plasma's panel ended 644 px
long where 660 was set (the profile and preset trial matrices), and two
smokes on the private desktop. It is kept back for part 2 (the whole change
is saved as `p8-workspace-full.diff`, with what was found); this commit
holds fault 41 alone.

**Tests.** `panel-window-capability-test`:
`edgeIconSizeStopsWhereThePanelHoldsIt` (the bottom panel at 76, 100, a
drafted 60, a size above the stop, a thinner panel after the stop, a side
panel, a bar; the row's description on edge panels and bars, not on a free
panel), `studioIconSizePictures` (pictures only).

**Old-code proof** (`p8-oldcode/run`, on `6df2b0e`): the test fails there
(the stop is 128).

**Pictures** (TEST VIEW; BEFORE = `6df2b0e`, AFTER = this part):
`p8-41-before-after.png` (Icons > Appearance of a 76 px bottom panel).

**Review.** One read-only helper reviewed the whole of piece 8 (both
faults). For fault 41 it found two things, both fixed: a panel made thinner
scaled icons set at its old stop past the new one (the thickness rule now
stops them there), and a test line that could not fail (removed; a free
panel's own stop is checked where its rule is). Its three findings on
fault 40 (a binding loop with a decoration, the preview's decoration room,
a long side panel's preview) were fixed in the saved part 2.

**Complete suite** (`p8a-suite`, serial, on the working tree): 155 of 158
passed in 4105 seconds. `path-travel-smoke` failed at its known gate.
`edge-panel-3d-smoke` (the 3D glow-room check `glow-bottom-25`: 256 px
measured along the panel after hover, 0 before) and
`runtime-ui-interaction-smoke` (a mouse-wheel turn of a free panel on the
private desktop) also failed; both fail the same way on the pushed piece 7
(`6df2b0e`, run on its clean clone: `p8a-smokes-on-6df2b0e.log`), where
they had passed three hours before, with no package updated in between.
They are not this part's (it changes neither path) and are the first
thing to look into next time.

**Files.** Code: `src/panel/PanelWindowSettings.cpp`,
`qml/runtime/SettingsPopup.qml`. Tests: `PanelWindowCapabilityTest.cpp`.
Records: this report (and piece 7's Report 2), `CHANGELOG.md`,
`docs/CURRENT_STATE.md`, `docs/KNOWN_LIMITATIONS.md`.

### Report 2 (part 1)

Recheck of the pushed commit `9e800f5` on a fresh clone of `origin/main`,
built with one job (2347 seconds): the part's three tests passed
(`panel-window-capability-test`, `studio-truth-matrix-smoke` and
`settings-editor-model-test`, 1381 seconds), and all 1147 committed files
are identical to the workspace's (`recheck-p8`).

### Report 1 (part 2: fault 40)

**Fault 40 (Fit content off).** A Plasma panel whose Fit content is off is
as long as its Width (Height on a side edge). The dock's widget asked Plasma
only for its row's length, so Plasma packed it at the panel's start and
filled the rest with its own empty space: invisible (Arch Dock turns Plasma's
panel background off), yet taking clicks, opening Plasma's own panel menu
and holding a hiding panel up; a row longer than the panel was cut at its
end. The dock now fills such a panel: its look (band, glow, decoration, 3D
plate) runs the panel's length with its icons centred on it, and a row
longer than the panel is drawn smaller until it fits. Panel Studio's preview
shows the panel at its length. With Fit content on, on bars and on free
panels nothing changes.

**Choices** (each can be changed later): the look runs the whole panel, as
bars and Plasma draw theirs; the row is centred, where Fit content puts it
(at the start instead is a one-line change); a row longer than the panel is
drawn smaller, as a bar's skin draws its icons, rather than the Plasma panel
growing past the length set for it.

**What part 1's suite found, and how it was put right.** The first build
asked Plasma for the dock's own drawn length, which now included the
panel's whole length; Plasma's panel then followed the room it gave the
dock inside its margins and ended 644 px long where 660 was set (the
profile and preset trial matrices). The dock now asks for its row's own
length, and the fill hint stretches it. Two more binding loops showed on
the private desktop and were cut: a decoration's room (taken once the
decoration is made, its reach measured against the box it was made for)
and the dock's padding, which follows its icons' reach while the fit sets
their size (the fit counts with the padding once a change has settled).
A second complete suite still showed binding loops on the private desktop
now and then: the panel's length, taken from the dock's size, set the icons'
size, which decides whether they reach past the panel and so where the dock
is drawn, which changed its size again. The dock now takes the panel's
length once a change of its size has settled (on the next event). The same
run brought out a circle that has stood since piece 4 (the icons' room
follows whether their tiles reach past the panel, which follows the icons'
room) and fires when the icons' places change often, as they now do; the
dock reads its tiles' reach the same way, once it has settled.

**For the owner to know.** Panels set to a length (after setting a Width in
Panel Studio, with the built-in panel presets, and a fresh install's Bottom
panel) now show the dock's look along their whole length. A Plasma widget
added to the same panel is pushed to the panel's ends.

**Noticed, not fixed.** A row so long that its icons would be smaller than
16 px is still cut; a skin's or a baked theme's artwork keeps its own
length, centred; with Fit content on, and on bars, nothing stops more icons
than fit; a side panel set to a great length is drawn smaller in the
Studio's preview card (at most half the window tall).

**Tests.** `tst_PanelScene`: `test_edgePanelSetToALengthRunsItsLookAlongIt`
(bottom and left: the scene and the band run 300 px, the row centred, the
look drawn 12 px from each end, compared with the window's colour),
`test_edgePanelSetToALengthDrawsALongRowSmaller`,
`test_aLengthActsOnPlasmaEdgePanelsAlone` (free panels and bars as before).
`tst_LivePanelPreview`: `test_edgePanelPictureRunsASetLength`,
`test_decoratedEdgePanelPictureRunsASetLength` (no binding loop allowed).
`folder-interaction-smoke`: `length_set_panel_is_the_dock_all_along` (on the
private desktop: the dock fills a 720 px panel, also wearing a decoration;
with Fit content on the panel is as long as the dock).

**Old-code proof** (`p8-oldcode/run`, on `6df2b0e`): every new check fails
there (no `panelLength`, the preview as long as its row); the guard passes.

**Pictures** (TEST VIEW; BEFORE = `6df2b0e`, AFTER = the first build of this
part, whose drawing the fix above did not change): `p8-40-before-after.png`
(the bottom panel with Fit content on, then off at 1200 px, then 200 px,
shorter than its row) and `p8-40-side-before-after.png` (the right panel at
700 px).

**Review.** The read-only review of piece 8 (part 1's report) found the
decoration loop, the preview's decoration room and the long side panel's
card; all three are dealt with here.

**Complete suite** (`p8c-suite`, serial): 157 of 158 passed in 3707
seconds; `path-travel-smoke` failed at its known gate.

**Files.** Code: `plasma-dock-widget/contents/ui/main.qml`,
`qml/ArchDock/Rendering/PanelScene.qml`, `previews/LivePanelPreview.qml`,
`renderers/PanelDecoration2D.qml`. Tests: `tst_PanelScene.qml`,
`tst_LivePanelPreview.qml`, `visibility-window.py`. Records: this report, `CHANGELOG.md`, `docs/CURRENT_STATE.md`,
`docs/KNOWN_LIMITATIONS.md`.

### Report 2 (part 2)

Recheck of the pushed commit `a0d0ce3` on a fresh clone of `origin/main`,
built with one job (2017 seconds): the part's eight tests passed
(`panel-scene-test`, `live-panel-preview-test`, `panel-decoration-test`,
`folder-interaction-smoke`, `window-interaction-smoke`,
`profile-matrix-apply`, `preset-audition-matrix-existing` and
`preset-audition-matrix-recovery`, 257 seconds), and all 1147 committed
files are identical to the workspace's (`recheck-p8c`).

## 9. Side panels' looks (part 1: faults 36, 45)

### Report 1

On a left or right edge panel or bar the flat look is a band running down
the screen, but three parts of it were drawn as if it ran across: the
look's shine (its polished top edge) ran down the band's middle; a slab
look's depth (Pedestal, Platform, Floating glass, Plate) showed only past
the band's bottom end; and a picture, River or Magma was tiled in screen
axes, so each repeat showed only an upright strip (a red and blue test
picture showed red alone). They are now drawn in the band's own frame, as a
bottom panel's turned a quarter clockwise: the shine along the band's right
side, the depth along its left, the repeats, the water and the lava running
down the panel. The looks that were already drawn along the band (every
wrapped texture, lightning, the flowing light, waves, sparkle) are
unchanged. Horizontal panels and bars and free panels draw exactly as
before. Side bars had the same fault and are fixed with it.

**Choice** (can be changed later): the side band is the bottom band turned
clockwise, the frame the wrapped textures already used; so a picture's
relief is lit from the screen's top right.

**Tests.** `tst_PanelScene`: `test_sidePanelPictureRunsAlongTheBand` (red
and blue take turns along the band on every edge),
`test_sidePanelLookIsTheBottomPanelsTurned` (glass, metallic, Pedestal and
Plate on left and right: the side band's colours across it, averaged along
it, are the bottom band's within 0.05), `test_onlyASideBandIsTurned` (a
guard: bottom bands and free vertical rows are not turned); the materials
test (free panels' looks) still passes.

**Old-code proof** (`p9a-oldcode`, the new tests against the module of
`2daed29`): every side check fails there; the bottom and top rows pass.

**Pictures** (the private test desktop, a copy of the owner's right panel;
TEST VIEW; BEFORE = `2daed29`, AFTER = this part):
`p9a-36-45-before-after.png` (glass, Pedestal, a test picture, River).

**Review.** No separate review run, for the usage left: the design came
from a read-only helper, and every change acts only on a band that runs
down the screen.

**Complete suite** (`p9a-suite`, serial): 157 of 158 passed in 3673
seconds; `path-travel-smoke` failed at its known gate.

**Files.** `qml/ArchDock/Rendering/renderers/PanelProcedural2D.qml`;
`tests/tst_PanelScene.qml`; this report, `CHANGELOG.md`,
`docs/CURRENT_STATE.md`, `docs/KNOWN_LIMITATIONS.md`.

### Report 2

Recheck of the pushed commit `aa8cb03` on a fresh clone of `origin/main`,
built with one job (1953 seconds): the part's two tests passed
(`panel-scene-test` and `panel-materials-test`, 79 seconds), and all 1147
committed files are identical to the workspace's (`recheck-p9a`).

## 9. Stands wearing the decoration; bars in 3D (part 2: faults 11, 14)

### Report 1

**Fault 11 (stands Same as the panel), flat.** On flat edge panels and
bars, stands whose Look is Same as the panel did not wear the panel's
decoration, as they do on free panels. They now do: a piece of the
decoration on each, at the size it was designed at, its lights pulsing with
the panel's. Panel Studio hides the stands' own Colour and Opacity while
they wear it. The stands under a bar's Plasma widgets wear it too.

**Fault 14 (a bar in 3D).** The check's fallback: an Arch Dock bar is no
longer offered 3D, as its tilted plate covered only the dock's icons and not
the bar's widgets. A bar set to 3D before (an older record, a profile) is
drawn in its flat look, with its flat settings; nothing is refused. The full
fix (the 3D scene along the whole bar, the widgets on a tilted plate) needs a
decision on the camera, whose near view tapers a long tilted plate, and
meets the texture limit and the open 3D picture-grab crash.

**Set aside** (the code is as before; the attempt is saved as
`p9b-workspace-all4.diff`):
- Fault 21 (3D decorations past the panel's ends). Squeezing the hull into
  the panel's thickness, as the check proposed, made it a thin string: the
  owner crossed that picture ("not even a panel") and ticked the before
  (2 December). Keeping its size with its nose and tail on the panel's ends
  made it small on a panel only as long as its icons (Fit content on). The
  fix that keeps the look makes the panel longer and deeper for the hull, as
  a flat edge panel is made longer for a decoration's ends: a piece of its
  own.
- Fault 15 (skins on edge panels). Drawn as thick as the panel, the Sci-fi
  Chassis came out small on the test desktop and the icons overlapped it
  (they were not drawn smaller there). Whether a skin should rather keep its
  size, the panel growing, is the owner's call.
- Fault 11 in 3D. Stands wearing the hull looked like beads on the 3D panel;
  the owner ticked the plain stands. A 3D edge panel's stands keep a look of
  their own, and their Colour and Opacity rows.

**Choices** (each can be changed later):
- 11: the stands wear the decoration at its designed size, as on free
  panels; a thin edge panel draws its band narrower, so the stands' hull can
  look larger than the panel's.
- 11: an opened folder's stands on an edge panel or bar keep a look of their
  own (that popup has no piece of the decoration).
- 14: the fallback, as the check offered.

**Noticed, not fixed.** A theme package with its own 3D model made for edge
panels would still draw a bar in 3D (no shipped theme has one).

**Tests.** `panel-window-capability-test`:
`edgeStandsWearingTheDecorationHideColourAndOpacity` (the bottom panel, a
left panel and a bar, flat: the Colour and Opacity rows hidden while the
stands wear it, back in a look of their own; the folder rows stay; in 3D
the rows stay), `barsAreNotOffered3D` (bottom and left bars set to 3D are
drawn flat with no 3D fields, a 3D setting refused; the bottom edge panel
still in 3D); six older checks no longer put a bar in 3D.
`tst_PanelDecoration2D`: `test_flatEdgeStandsWearThePanelsDecoration`
(bottom, top, left and a bar: the stands wear the piece, its lights
following the panel's).

**Old-code proof** (`p9b-oldcode`): the flat stands test fails on the module
of `a0d0ce3` in all four rows; the bar's before picture shows the 3D plate.

**Pictures** (the private test desktop; TEST VIEW; BEFORE = `a0d0ce3`,
AFTER = this part): `p9b-11-desktop-flat.png` (a flat bottom panel wearing
the Raptor Hull, disc stands), `p9b-14-11-desktop-bar.png` (a bottom bar set
to 3D; the bar wearing the hull, with disc stands). Set aside:
`p9b-21-11-3d-before-after.png` (the squeezed hull the owner crossed),
`p9b-21-11-3d-before-after-b.png`, `p9b-21-11-desktop-3d.png`,
`p9b-11-15-desktop-flat.png`.

**Review.** One read-only helper reviewed the change (it saw all three
versions). Fixed: four older checks still put a bar in 3D; the 3D rows check
had no guard for builds without 3D; one check could not fail; a stale line
in `docs/shared-renderer.md`. Its other findings: no binding loops, free
panels unchanged, and the theme-package gap above.

**Complete suite** (`p9b-suite`, serial): 156 of 158 passed in 3669
seconds; `path-travel-smoke` failed at its known gate, and
`rendering-import-smoke` at its native renderer gate (a free panel's
settings changed under a draft, a stale revision). Run again alone, it
passed (`p9b-tests-ris`, 212 seconds), as it has before.

**Files.** Code: `qml/ArchDock/Rendering/PanelScene.qml`,
`plasma-dock-widget/contents/ui/main.qml`,
`src/panel/PanelWindowSettings.cpp`, `src/PanelRegistry.cpp`. Tests:
`PanelWindowCapabilityTest.cpp`, `tst_PanelDecoration2D.qml`. Records: this
report, `CHANGELOG.md`, `docs/CURRENT_STATE.md`, `docs/KNOWN_LIMITATIONS.md`,
`docs/shared-renderer.md`.

### Report 2

Recheck of the pushed commit `689e07b` on a fresh clone of `origin/main`,
built with one job (2239 seconds): the part's two tests passed
(`panel-window-capability-test` and `panel-decoration-test`, 738 seconds).
Of the 1147 committed files, 1135 are identical to the workspace's; the 12
that differ are exactly the files of piece 10's work then in progress, not
yet committed (`recheck-p9b`).

## 10. Hovered icons on decorations; holograms and the pointer (part 1: faults 24, 25a, 25b)

### Report 1

**Fault 24.** On a flat edge panel or bar wearing a decoration, a hovered
icon, or one whose application's window was focused, got a translucent tile
under it, unlike Panel Studio's preview and the rule that icons on a
decoration stand bare. The dock's icons on edge panels and bars (and a
bar's Plasma widget icons) are now told that the panel wears a decoration,
as the scene's own icons already were, and stand bare; Panel Studio's
preview of such a panel does the same.

**Fault 25a.** Pointing at a hologram hanging past an edge panel or bar (or
at an icon over its stand past it) counted as leaving the panel: a window
list opened and closed again, and a panel that closes when the pointer
leaves closed under it. The dock's hover area on edge panels and bars now
takes in what it shows past the panel while the panel is open, so the
pointer there is still on the panel.

**Fault 25b.** On a 3D edge panel, holographic icons took clicks in an empty
strip past them, about one and a half icons deep (58 px past 35 px icons),
so the window behind could not be clicked there. Each icon now takes the
pointer over the icon as drawn, its glow and its place in the row, with
nothing past it.

**Choices** (each can be changed later):
- 24: free panels are left as they are, as the list's rule has it: there a
  hovered or focused icon on a decoration still gets the tile (the code is
  shared). Leaving it off there too is one line, for the owner to decide.
- 25a: while the panel is collapsed, what would hang past it is not part of
  the panel.

**Noticed, not fixed.** Qt calls a mask's `contains` only when it is typed
(`contains(point: point): bool`); the first build of 25a had it untyped and
its window test failed until it was typed. `qml/ArchDock/Rendering/inputs/
AlphaHitMask.qml` declares an untyped `contains(point)`; whether it is meant
to be called by Qt as a mask was not checked.

**Tests.** `tst_DockEntry` `test_iconOnADecorationStandsBare` (a focused
icon has no tile with `panelDecorated`, a tile without);
`tst_PanelDecoration2D` `test_entriesAreToldThePanelWearsADecoration`;
`tst_DockWindowPolicy` `test_pointOnDock` and
`test_pointingAtWhatHangsPastThePanelStaysOnTheDock` (in a shown window, the
dock's hover holds over an icon hanging 60 px past it and lets go elsewhere
past the panel or once collapsed); `RendererCapabilityTest`
`edgeHologramsFloatAwayFromTheEdge` (real graphics, four edges: each icon's
shown rectangle holds it and reaches nothing past it but its glow);
`PanelWindowCapabilityTest` `dockWindowsAndBarPopupsFollowTheirRules` (the
main.qml lines).

**Old-code proof** (`p10-oldcode`, `p10-rhi-before`): every new check fails
on `689e07b`; there the shown rectangles reach 58 px past the icons on all
four edges.

**Pictures** (the private test desktop; TEST VIEW; BEFORE = `689e07b`,
AFTER = this part): `p10-24-desktop-hover.png` and
`p10-24-desktop-hover-zoom.png` (a flat bottom panel wearing Collective
Hull, an icon hovered), and in `p10-pictures-before` and
`p10-pictures-after` the two folders and Dolphin hovered and Dolphin's
window focused (H1 to H5). Before and after look the same, measured to
within 2 of 255 per channel round each icon: on this desktop no extra tile
shows under a hovered or focused icon even before, and every icon stands on
its resting tile (the glass bubble tiles of `7c0255a`), hovered or not. So
fault 24's change is proven by its tests alone. That icons on a decoration
stand on those resting tiles at all goes against the 20 October rule that
they stand bare: two of the owner's rules disagree there, which is left for
the owner. Faults 25a and 25b change no picture and are proven by their
tests.

**Review.** No separate review run, for the usage left: the design came from
a read-only helper, and the one mechanism in doubt (a hover area past its
item) was tried in a small window first.

**Complete suite** (`p10a-suite`, serial): 157 of 158 passed in 3721
seconds; `path-travel-smoke` failed at its known gate.

**Files.** Code: `plasma-dock-widget/contents/ui/main.qml`,
`plasma-dock-widget/contents/ui/DockEntry.qml`,
`plasma-dock-widget/contents/ui/DockWindowPolicy.js`,
`qml/ArchDock/Rendering/PanelScene.qml`,
`qml/ArchDock/Rendering/previews/LivePanelPreview.qml`. Tests:
`tst_DockEntry.qml`, `tst_DockWindowPolicy.qml`, `tst_PanelDecoration2D.qml`,
`RendererCapabilityTest.cpp`, `PanelWindowCapabilityTest.cpp`. Records: this
report, `CHANGELOG.md`, `docs/CURRENT_STATE.md`.

### Report 2

Recheck of the pushed commit `c6d0cb2` on a fresh clone of `origin/main`,
built with one job (2240 seconds): the part's five tests passed
(`panel-window-capability-test`, `panel-decoration-test`, `dock-entry-test`,
`dock-window-policy-test` and `decoration-3d-smoke`, 868 seconds), and all
1147 committed files are identical to the workspace's (`recheck-p10a`).

## 10. Top and right panels (part 2: fault 23)

### Report 1

On a top panel Jump hopped up into the screen's edge, and on a right panel
right into it; an open application's running mark sat on the icon's inner
side there, where bottom and left panels and Plasma's own task manager put
it at the screen edge. The dock lays every edge row out as a bottom or left
one, and the scene took its icons' outward side from that. It now takes it
from the panel's real screen edge, so top and right panels hop into the
screen, and the running mark sits over the icon on a top panel and at its
right on a right one. No icon moves, and free panels keep their own
outward side.

**For the owner to know.** The same outward side anchors an icon's window
list; on the test desktop it already opened on the desktop side of the top
panel before (Plasma turned it there), and an opened folder places itself
by the screen edge on its own: both look the same before and after.
Animations that rise up the screen (Bounce and the like) still rise on a
top panel, and the launcher in a decoration's seat keeps its upward side
(written in the known limitations): the fault names Jump and the running
mark only.

**Tests.** `tst_PanelScene` `test_edgeEntriesPointAwayFromTheirScreenEdge`
(bottom, top, left and right laid out as the dock lays them, each pointing
away from its real edge) and `test_freePanelEntriesKeepTheirOwnOutwardSide`
(a guard), with rows for panels split into segments;
`tst_IconScene` `test_runningMarkSitsAtTheScreenEdge` (the same icon moved
to the other edge and back keeps its mark's size); two older
checks now expect the real edge: `RendererCapabilityTest`
`edgePanelIconsKeepThePointerAsTheyMove` (real graphics, its own edge 3D
session: 31 rows passed) and `visibility-window.py`'s window lists (every
list opens on the desktop side, on all four edges).

**Old-code proof** (`p10b-oldcode`, on `c6d0cb2`): the top and right rows
and the running mark check fail there; bottom and left pass, as they were
right before. The mark's size check also fails on the first build of this
part, which switched the mark's anchors (the mark 64 px tall instead of 4:
`mark-anchor-variant.log`).

**Pictures** (the private test desktop; TEST VIEW; BEFORE = `c6d0cb2`,
AFTER = this part): `p10b-23-top-panel.png` (the top panel with Dolphin
open: its running mark under the icon before, over it after; Jump hopping
up before, down after; the window list and an opened folder, the same
before and after) and `p10b-23-right-panel.png` (the running mark at the
icon's left before, at its right after).

**Review** (one read-only workflow: two reviewers, each finding checked by
a skeptic). Fixed from it: the running mark was moved by switching anchors,
which stretches it over the icon when a panel changes edge with an
application running (now moved by a margin, a test covers it); panels split
into segments had no test; the records said folder openings move with the
change (they place themselves already); the known limitation for the
decoration's seated launcher was put back. Refuted: the seated launcher
itself is no fault of this change.

**Complete suite** (`p10b-suite`, serial): 157 of 158 passed in 3818
seconds; `path-travel-smoke` failed at its known gate (the window lists' smoke
with its new expectation passed).

**Files.** Code: `qml/ArchDock/Rendering/PanelScene.qml`,
`qml/ArchDock/Rendering/IconScene.qml`. Tests: `tst_PanelScene.qml`,
`tst_IconScene.qml`, `RendererCapabilityTest.cpp`, `visibility-window.py`.
Records: this report, `CHANGELOG.md`, `docs/CURRENT_STATE.md`,
`docs/KNOWN_LIMITATIONS.md`.

### Report 2

Recheck of the pushed commit `61750db` on a fresh clone of `origin/main`,
built with one job (2244 seconds): the part's four tests passed
(`panel-scene-test`, `icon-scene-test`, `window-interaction-smoke` and
`edge-panel-3d-smoke`, 225 seconds), and all 1147 committed files are
identical to the workspace's (`recheck-p10b`).

## 10. Icon names beside the panel (part 3: fault 22)

### Report 1

On an edge panel or a bar an icon's name on hover was drawn inside the
panel's own thin window, so Qt pushed it back over the icon and its
neighbours. It now stands beside the panel on the desktop's side, in a small
window of its own that Plasma places as it places its own panels'
tooltips: above a bottom panel, below a top one, beside a side one. It
appears after the usual delay and goes when the pointer leaves the icon.
Free panels, which live in the desktop's full-screen window, keep their tip.

**Choices** (each can be changed later): the name is shown in Plasma's own
tooltip box (the check's proposed fix); drawing the free panels' box
instead is possible. The line along the edge that keeps a popup on its icon
is now one shared piece (`EdgeAttachLine.qml`) for the window list and the
name.

**Tests.** `tst_DockEntry` `test_nameStandsBesideAnEdgePanel` (on each edge
the name window opens after the delay, on the panel's edge, with the icon's
name, no tip inside the panel, and goes when the pointer leaves; a free
panel keeps its tip); `tst_WindowPreviewPopup` `test_nameTipStandsOnItsEdge`
(its edge, a tooltip that takes no input, attached to the line along the
edge); the window list's own tests guard the shared line;
`PanelWindowCapabilityTest` `dockWindowsAndBarPopupsFollowTheirRules` (the
main.qml line).

**Old-code proof** (`p10c-oldcode`, on `61750db`): every new check fails
there.

**Pictures** (the private test desktop; TEST VIEW; BEFORE = `61750db`,
AFTER = this part): `p10c-22-names.png` (the middle icon's name on the
bottom, top and right panels: inside the panel over the icons before,
beside the panel on the desktop's side after) and `p10c-22-names-after2.png`
(the same after the review's fixes, the name window click-through).

**Review** (one read-only workflow: two reviewers, each finding checked by a
skeptic). All six findings held and are fixed: the name window could take
the pointer where its box meets the icon (Plasma's `outputOnly` acts on
on-screen displays only; it is now click-through,
`Qt.WindowTransparentForInput`); it stayed over the folder opening or menu a
click opens (a press now puts it away until the pointer leaves, as Plasma's
own tooltips go); a name that changed while shown was cut off (the text now
sizes the window); the live smoke's QML-error scan left out the two new
files; no test checked that the window shows; one test line could not fail.

**Complete suite** (`p10c-suite`, serial): 157 of 158 passed in 3741
seconds; `path-travel-smoke` failed at its known gate.

**Files.** Code: `plasma-dock-widget/contents/ui/NameTipHost.qml` (new),
`plasma-dock-widget/contents/ui/EdgeAttachLine.qml` (new),
`plasma-dock-widget/contents/ui/DockEntry.qml`,
`plasma-dock-widget/contents/ui/WindowPreviewHost.qml`,
`plasma-dock-widget/contents/ui/main.qml`. Tests: `tst_DockEntry.qml`,
`tst_WindowPreviewPopup.qml`, `PanelWindowCapabilityTest.cpp`. Records: this
report, `CHANGELOG.md`, `docs/CURRENT_STATE.md`.

### Report 2

Recheck of the pushed commit `f28d245` on a fresh clone of `origin/main`,
built with one job (1999 seconds): the part's four tests passed
(`dock-entry-test`, `window-preview-popup-test`,
`panel-window-capability-test` and `window-interaction-smoke`, 851 seconds),
and all 1149 committed files are identical to the workspace's
(`recheck-p10c`).

## 11. The panel Panel Studio edits; drops the dock does not take (part 1: faults 38, 43)

### Report 1

**Fault 38.** An edge panel or bar set to hide (Auto-hide, Dodge windows,
Hide for maximized windows) stayed hidden while Panel Studio edited it, so
a change could not be seen. Panel Studio now tells Arch Dock which desktop
panel it edits, and that panel stays shown until the Studio closes or turns
to another panel (a saved profile's copy, the new-panel page and the
Updates page while an update holds the settings hold nothing). An edge
panel is held the way Plasma holds a panel whose widget asks for attention
(the dock's widget asks while it is edited); a bar is held by its own host.
Nothing is saved: the panel's hiding setting stays as it is, and a panel
switched off stays off. If Arch Dock stops, the hold goes with it, and it
does not come back by itself when Arch Dock starts again.

**Fault 43.** A file or application dropped on an edge panel that does not
take it (a Tasks panel, Accept drops off, or while Arch Dock is stopped)
fell through to Plasma's own panel, which made a launcher widget of it
beside the dock. While the dock stands in a Plasma panel it now holds that
panel's own "take no drops" switch (the one Plasma's task manager uses
during its drags); in Plasma's edit mode and the panel's own settings it
lets go, so widgets are added and moved there as before. When the dock
leaves the panel it lets go too, forgetting the switch first, so that it
does not take it back. Nothing is saved.

**The owner's mark on fault 38's picture: "Gets cut off".** The green Solid
segment round the right edge panel's first folder was cut flat on both
sides. Measured on that picture: the segment is 116 pixels deep (a 76-pixel
icon cell and twice its 20-pixel Padding), centred on a floating panel 84
pixels thick whose Plasma window is 108 pixels deep (Plasma keeps a
12-pixel gap on each side), so about 4 pixels went at the window's inner
edge and 4 at the screen's edge. No window can draw past the screen's edge,
and a hiding panel has no window past itself, so the segment could not be
drawn whole at that depth. On a Plasma-held edge panel a Solid segment's
own background is now drawn only as deep as Plasma's window has room for
round the panel's middle, at its full length along the panel, with the
corners it is set to (a capsule stays a capsule); its icon stays where it
was. Here that is 108 pixels instead of 116, nearly round. Where the panel
stands nearer one side of its window, the room is what the nearer side
leaves. On hover any Solid segment there swells only as far as that room,
as the panel holds its icons whole. Free panels and bars draw it as before.
Piece 7 had written the cut down as a known limitation; that line now says
what is drawn. The first try fitted the segment to the dock's own thickness (84
pixels, a narrow pill); measured on its picture, it was put right to the
window's room before anything was shown. Panel Studio's preview was then
checked offscreen: it has no panel window, and the fix's first version drew
the segment there only as deep as the panel, a narrow pill where it had
been round. Where no window is known nothing cuts the segment, so it now
keeps its own depth there: the preview's picture is the same as before the
fix, pixel for pixel. Shown the old round picture beside the first
version's pill, the owner said both are good "as long as nothing gets cut
off"; the preview keeps the round one, which nothing cuts. (The desktop
draws it a little shallower than the preview round a floating panel, and
only as deep as the panel round one that does not float; Known limitations
says so.) As it makes the segment smaller, the before and after picture
(`p11a-cut-off-before-after.png`) was shown to the owner first, who
approved it on 6 December ("Good", with a tick on the after picture).

**A choice made here, which the owner can change.** Holding the hover swell
to the room means a Solid segment that already fills it no longer swells at
all (this folder's segment does; round a panel that does not float, so does
any Solid segment as deep as the panel), while Panel Studio's preview, which
has no window, still shows it swelling, and the Studio still offers its
"Surface motion on hover": the Studio cannot see the window's room, so it
cannot tell when the setting does nothing. Picked: hold the swell, as
"nothing gets cut off" asks, and say so in Known limitations and the
changelog. Other ways, if wanted: let such a segment swell along the panel
only; draw it a little shallower so that its swell fits; or have the dock
tell the Studio its room, so the setting is hidden where it does nothing.

**Why the private-desktop proofs failed on 2 December, and what changed.**
Both failures were mistakes in the proofs, not in the fix. Fault 38's proof
set the hiding mode as "autohide", which the settings do not know, so the
panel was quietly kept Always visible and never hid; the proof now sets
"auto-hide". Fault 43's proof switched the panel to Tasks and then waited
only for an observation that was already there, so the drag could meet the
dock while it still took drops; besides, on a Tasks panel each icon refuses
a drop itself, so a drop there proves nothing either way. The proof now
turns Accept drops off, waits until the dock reports it, and drops where
nothing of the dock catches the drag. Plasma's panel checks the switch when
a drag enters (read in Plasma 6.8.3's own panel code), so the switch is held
from the moment the dock stands in the panel.

**Plasma's panel settings open inside its edit mode.** Seen on the private
desktop (Plasma 6.8.3): a panel's own settings (Show Panel Configuration)
open with Plasma's edit mode switched on, and leaving the edit mode closes
them. So there the edit mode alone already lets the switch go, and the
dock's watch of the settings themselves (`userConfiguring`) changes nothing
a test can show; it stays, as a cheap guard should a later Plasma open them
alone. Part 2 (fault 30, following changes made in Plasma's own panel
settings) builds on this.

**Tests.** `PanelWindowCapabilityTest` `studioHoldsTheEditedPanelShown`
(the edited edge panel and bar are held; another panel, the new-panel page,
a saved profile's copy, an update holding the settings and a closed Studio
hold nothing; the bars' host is told of each change of the held bar);
`BarRecordTest` `heldShownIsReadFromTheRecord`; `tst_DockWindowPolicy`
`test_holdsTheEditedPanelShownAndItsDropsOff` (whom the holds hold, the
switch found up the item's parents and moved); `bar-host-smoke` (a held
auto-hiding bar stays shown with the pointer away, hides when let go, and
hides when a stand-in for Arch Dock leaves the bus though its last list
still holds it); the folder smoke (the auto-hiding panel "bottom", which
stands on the right edge in that session, hides, stays shown while the
Studio edits it, hides again when it closes); the runtime smoke (a drop
with Accept drops off, the dock drawn in Plasma's own window so that
Plasma's panel lies under the drop, is refused and adds no launcher
widget; the switch is held, let go in Plasma's edit mode, with Add Widgets
open and with the panel's own settings open, and held again after, read
both on the dock's own hold and where Plasma's panel reads it; a stand-in
for Plasma's task manager, a small test widget added beside the dock, lets
the switch go as the task manager does after its drags and finds it taken
back at once; no real drop is made in edit mode).
`tst_PanelScene` `test_solidSegmentDeeperThanItsEdgePanelIsDrawnWhole`
(every edge: the segment's colour just inside the panel's two sides and
none just past them, at rest and swollen by its pulse, in a window as deep
as the panel; its background as deep as the panel, in its middle, along its
own length; as deep as a floating panel's window holds it, drawn so; as
deep as the panel in a window that reaches past the panel on one side only;
its own depth in a deeper window and with no window known; swollen, as deep
as a window with room past it holds it and no deeper; a shallow segment
keeps its whole swell; on a free panel and in a bar, each in a window no
deeper than the panel, its own depth).
`tst_LivePanelPreview` `test_deepSolidSegmentPreviewDrawnWhole`
(bottom and right: Panel Studio's picture draws the segment's background at
its own depth, inside the picture). On the code before, the scene test
fails on every edge at its first check (the colour reaches past both
sides); with the swell not held, with the window not read, with the whole
window's depth taken instead of its room round the middle, with the
background not centred, or with the panel's thickness taken where no window
is known (the first version), it fails on every edge at the matching check,
and the last also fails the preview test on both edges. On the code before,
the preview test fails only because the background had no name yet; the
old preview drew it whole, as the picture comparison shows. The folder
smoke checks the folder's deep segment on the private desktop in a hiding
panel's own window and with the dock in the clear window over an
always-shown panel, with a picture of each: its room is taken from
Plasma's window in both, and the window the dock measures is checked,
across the panel, against where the compositor has Plasma's panel window.

**Private-desktop proofs** (this part, after the review's fixes,
`p11a-fix`): `bar-host-smoke` (11 seconds): the bar Panel Studio edits stays
shown, hides again once let go, and hides when Arch Dock leaves the bus. The
folder smoke (142 seconds): the auto-hiding panel "bottom" (named Bottom
panel, standing on the right edge, 84 pixels thick in a 108-pixel window)
stays shown while the Studio edits it; the folder's Solid segment, 116
pixels deep, is drawn 108 deep, in the hiding panel's own window and with
the dock in the clear window over an always-shown panel, the measured window
matching the compositor's across the panel. The runtime smoke (88 seconds):
a drop with Accept drops off adds no launcher widget; in Plasma's edit mode
and with Add Widgets open the dock lets go of the panel's drop switch.
After the second review (`p11a-review2`), the runtime smoke (88 seconds)
also opens the panel's own settings (Plasma's edit mode came on with them)
and finds the switch let go, and adds the stand-in beside the dock, which
finds the switch held, lets it go and reads it held again at once. Its
first three tries failed on mistakes in the test, now put right: the
settings step first expected Plasma's edit mode to stay off with the
settings open (it comes on with them, as above;
`runtime-ui-interaction-smoke.log`); the stand-in was written into the test
desktop only for another test's runs (`-2.log`); and the settings step
reused the name of one of the test's helpers, which a later step then could
not call (`-3.log`).

**Old-code proof** (`p11a-oldcode` and `p11a-oldcode-43`, on `f28d245`):
every new test fails there. `studioHoldsTheEditedPanelShown`, the policy
test and the scene test (on every edge, at its first check) fail;
`BarRecordTest` does not build (the record has no `heldShown`). On the
private desktop the held bar stays hidden, and the edited auto-hiding panel
hides while the Studio is open (its picture shows the panel gone). The
first old-code run showed a hole in the drop check: it dropped on the dock
while the dock was drawn in the see-through window over the panel
(Magnification and the hover animation reach past it), where nothing of
Plasma's lies under the drop, so the old code refused that drop too. The
check now turns Magnification, the hover animation, stands and glow off for
the drop, so the dock is drawn in Plasma's own window; then the old code
fails it exactly as the fault says: Plasma took the drop and added its own
launcher widget (`org.kde.plasma.icon`) beside the dock, and this part
refuses it and adds nothing.

The checks added after the review were each run against code broken on
purpose, and each fails at its own step: the scene test with the swell
switched off on edge panels, with free panels and bars given the edge
panel's room, and with the swell capped below a shallow segment's; the
Studio-hold test with the saved-profile rule removed, with the update rule
removed, and with the bars' host never told; `bar-host-smoke` with the bar
host built as before the review (it watched Arch Dock leave the bus only
when it read its bars from Arch Dock, so the held bar stayed shown); the
runtime smoke with the dock letting go of the switch before forgetting it
(its own reference gone, Plasma's switch still on). After the second
review, the runtime smoke with the dock's watch on Plasma's switch removed
fails where the stand-in reads the switch straight after letting it go: it
stays let go (`p11a-review2/runtime-mut-no-rehold.log`). The dock's watch
of the panel's own settings cannot be broken to any effect on Plasma 6.8.3,
as said above.

**Pictures** (the private test desktop; TEST VIEW; BEFORE = `f28d245`,
AFTER = this part): `p11a-38-before-after.png` (Panel Studio editing the
auto-hiding panel on the right edge: hidden before, shown after),
`p11a-43-before-after.png` (an application dropped on the bottom panel with
Accept drops off: Plasma's own launcher beside the dock before, nothing
added after) and `p11a-cut-off-before-after.png` (the owner's mark: the
folder's green segment cut flat before, whole after; approved by the owner).
Panel Studio's preview of the same segment: `p11a-preview/preview-sheet.png`
(the same before and after).

**Found along the way.**
- `bar-host-smoke` let the private session's bus start the computer's own
  installed Arch Dock (0.1.1-56) whenever a dock widget in a bar called it:
  the test reads its bars from a file and never meant to run it. The test
  now keeps Arch Dock's name free on its private bus (the new step puts a
  stand-in there).
- Not fixed, for the owner: on the private desktop's right-edge panel the
  clear window draws the dock 28 pixels lower than Plasma's panel window
  really is. The clear window lays the dock where Qt says Plasma's window
  is (68 pixels down the screen), while the compositor has it at 40. So the
  dock moves along that panel as it goes into the clear window and back
  (seen in the folder smoke's log and pictures). It is older than this piece
  and not among the 45 faults; the segment fix takes only the depth across
  the panel, which matches.

**Review.** Three rounds, each finding checked by readers told to refute
it. The first found 19 (16 distinct), all fixed: the dock's release of
Plasma's switch when it goes was undone by its own watch of the switch (it
now forgets the switch first); a Studio hold came back when Arch Dock
returned to the bus (it is now dropped when Arch Dock leaves); the bars'
host saw Arch Dock leave only when it read its bars from Arch Dock, so with
bars read from a file a held bar stayed shown; the edit-mode and Add
Widgets checks read only the dock's own hold, not Plasma's switch; the
deep-segment checks worked their expectation out from the value under test;
the scene test's free-panel, bar and swell checks passed without the guard
they meant to prove; the Studio-hold test left out the saved profile's copy
and the update's hold; a check in the capability test still expected the
dock's old code text; a task code stood in a code comment; and the records
said the smoke saw panels take drops in edit mode (no drop is made there),
said only deep segments stop swelling (any Solid segment stops at the
room), and put the segment's room on the wrong side for top and left
panels. One of its checkers refuted the hole in fault 43's first old-code
check; the old-code run showed the hole was real (see the old-code proof).
The "Surface motion on hover" finding is the choice described above. The
second round found 9 (7 distinct), all fixed: the records said the window
the dock measures is checked against the compositor's in full (only across
the panel; along it a difference is noted, as the 28 pixels above); the
changelog and the scene test's comment said a segment with room to spare
swells as before (it swells only as far as the room); INSTALL.md still said
a dodging bar hides under Panel Studio and an Auto-hide panel picked there
stays out of sight; the Studio-hold test checked that the bars' host is
told for two of its four changes (now all four); a broken line wrap; "the
dock layer" where the code takes the scene's place in `dockContent`; and no
test ran the dock taking the switch back after Plasma's task manager lets
it go, nor the panel's own settings (now the runtime smoke's stand-in and
settings steps). Its reader of the code itself found nothing. A third
round, on the second round's fixes alone, found 3 (in 6 reports; 3 more
were refuted), all fixed: the proofs above counted two failed tries of the
runtime smoke where there were three; this paragraph said two of the
capability test's code-text checks were out of date where it was one; and
the smoke's closing line said Plasma's task manager let the switch go,
where it is the stand-in.

**Complete suite** (`p11a-suite`, serial): 157 of 158 passed in 3621
seconds; `path-travel-smoke` failed at its known gate (the star outline
check of its travel step, as at the piece before).

**Files.** Code: `plasma-dock-widget/contents/ui/main.qml`,
`plasma-dock-widget/contents/ui/DockWindowPolicy.js`,
`qml/runtime/SettingsPopup.qml`, `src/panel/PanelWindow.cpp`,
`src/panel/PanelWindow.h`, `src/panel/PanelWindowSettings.cpp`,
`src/panel/PanelWindowBars.cpp`, `src/bars/BarHost.cpp`,
`src/bars/BarRecord.cpp`, `src/bars/BarRecord.h`,
`qml/ArchDock/Rendering/PanelScene.qml`,
`qml/ArchDock/Rendering/PanelSegment.qml`. Tests:
`PanelWindowCapabilityTest.cpp`, `BarRecordTest.cpp`,
`tst_DockWindowPolicy.qml`, `tst_PanelScene.qml`, `tst_LivePanelPreview.qml`,
`run-bar-host-smoke.sh`, `visibility-window.py`.
Records: this report, `CHANGELOG.md`, `docs/CURRENT_STATE.md`,
`docs/KNOWN_LIMITATIONS.md`, `docs/INSTALL.md`.

### Report 2

Recheck of the pushed commit `6fc287a` on a fresh clone of `origin/main`,
built with one job (1830 seconds): the part's eight tests passed
(`bar-host-smoke`, `barrecord-test`, `panel-window-capability-test`,
`panel-scene-test`, `live-panel-preview-test`, `folder-interaction-smoke`,
`runtime-ui-interaction-smoke` and `dock-window-policy-test`, 949 seconds),
and all 1149 committed files are identical to the workspace's
(`recheck-p11a`).

## 11. Profiles after a panel is removed in edit mode (part 2: fault 28)

### Report 1

**Fault 28.** A bar removed while the bars' edit mode was on left every
Profiles action failing with "Profile action failed (edit-mode-active)"
until Arch Dock was restarted. Each panel's dock tells Arch Dock what it is
doing (edit mode, an open menu, a drag), and Profiles wait while any of
them says so. A bar removed in edit mode goes before its dock can say that
edit mode is over, so its last word stayed, and since panel numbers are
never reused (`b3df165`) no later report could replace it. The same held
for Bottom, Top or Side when its Plasma panel was removed in Plasma's edit
mode: those stay in the panel list, hidden, so their last word counted
even though their dock was gone.

**What changed.** Profiles now wait only for panels that are still there.
What a panel's dock last said goes with the panel: when its record goes
(with Remove Panel, or after Plasma removed its widget or its Plasma
panel), when Bottom, Top or Side is hidden because its Plasma panel was
removed, and when an applied profile leaves the panel out, so a profile
that brings the same panel back finds it free. Each of these is announced
as a cleared report is. A report for a panel that is gone was already
refused, and still is. Nothing looks different.

**When.** A bar removed with Remove Panel lets Profiles go at once. A panel
whose Plasma panel or widget is deleted in Plasma counts as gone, as
before, only when two looks at least half a minute apart find it gone;
until then its dock's last word still counts. That matters only when Plasma
really deletes it while its edit mode is on: while Plasma keeps a deleted
panel for Undo, its dock is still there and reports the end of edit mode
itself.

**Test.** PanelWindowCapabilityTest
`profilesWorkAfterABarIsRemovedInEditMode`: a bar whose dock reports edit
mode holds Profiles up; removed with Remove Panel, it holds nothing (a
profile is made, renamed and deleted) and a late report for it is refused;
a second bar in edit mode whose record goes without Remove Panel (as a new
panel that could not be made is taken back) holds nothing; the first bar
brought back under its own number by a panel-set transaction holds nothing
and reports no edit mode. The profiles it makes, and the copies of the bar
that Remove Panel keeps to bring it back, are dropped again whatever
happens; each is tried even if another cannot be.

**Old-code proof.** The test on the code before this fix fails where the
removed bar should no longer hold Profiles up (line 10836, the profile
"After the bar", `edit-mode-active`). Each half of the fix alone fails at
its own step: with only the "still there" check, the bar brought back under
its own number is held up by what it said before it went (line 10872, "With
the bar back"); with only the forgetting on removal, the second bar, whose
record went without Remove Panel, still holds Profiles up (line 10852,
"Without the second bar"). With the whole fix the test passes, beside its
four neighbours that use the same reports
(`profileServicePersistsAndHonorsPanelGuards`,
`presetAuditionGuardsAndInvalidRequestsLeaveNoWrites`,
`interactionGuardsReachTheHostVisibilityDecision`,
`removalReportsAndRefusals`), and leaves the kept-panels list as it found
it but for the oldest entries the list's limit of ten lets go. These runs
were made again on the test as finally reviewed.

**Read, not checked.** No test checks the forgetting when Bottom, Top or
Side is hidden after its Plasma panel was removed (no test runs it: that
needs Plasma to lose a panel for half a minute) or when an applied profile
leaves a panel out (profile-matrix-apply runs it, as its first apply leaves
Bottom, Top and Side out, but checks nothing it forgets); both were checked
by reading the code. That a bar's dock reports the bars' edit mode was read
in the dock (`plasmaEditMode` from its containment's corona, through
`reportedGuards`), not watched on the test desktop.

**Not changed.** When Plasma itself restarts, what its docks last said
stays until each new dock reports again; that is left as it was.

**Review.** A read-only review in four parts (which panels can go and
whether each is covered; what the new announcement and the dropped entries
can set off; the test; the records), each finding put to two more readers
who tried to refute it, found 6. Fixed: the test left two kept copies of
its bar in the kept-panels list on every run, which later runs would find
(it now drops them again, as it does its profiles); the records said no
test runs the profile commit's forgetting (profile-matrix-apply runs it,
though nothing checks it); the changelog said nothing of the half minute
Bottom, Top and Side wait (one of its two checkers agreed; taken). Refuted,
but changed anyway: the headline's "goes in edit mode" could be read as
going into edit mode (reworded); the test's profile clean-up stopped at the
first removal that failed (each is now tried). Refuted and left: a hidden
edge panel whose Plasma panel is unhooked from its record during that half
minute keeps its dock's last word, but both checkers found that only a
hand-made D-Bus call, which no Arch Dock window makes, can unhook it then
(fault 27, which will remove the Plasma panel of a switched-off edge panel,
must drop the last word there too). The reader of what the change can set
off found nothing. A second, narrow review of these fixes found this
paragraph listing a changed item as left (put right); its two other
reports, that the kept-panels check had no saved evidence, were refuted
(the listings are kept with the evidence anyway, as `kept-list-*.txt` in
the audit folder's `evidence/EDGE-FIX/p11b-28/`).

**Complete suite** (`p11b-28-suite`, serial): 157 of 158 passed in 3616
seconds; `path-travel-smoke` failed at its known gate (the star outline
check of its travel step, as at the piece before).

**Files.** Code: `src/panel/PanelWindow.h`,
`src/panel/PanelWindowScreens.cpp`, `src/panel/PanelWindowPresets.cpp`,
`src/panel/PanelWindowFreePanels.cpp`. Test:
`tests/PanelWindowCapabilityTest.cpp`. Records: this report,
`CHANGELOG.md`, `docs/CURRENT_STATE.md`.

### Report 2

Recheck of the pushed commit `2403194` on a fresh clone of `origin/main`,
built with one job (1850 seconds): the part's two tests passed
(`panel-window-capability-test` and `profile-matrix-apply`, 720 seconds),
and all 1149 committed files are identical to the workspace's
(`recheck-p11b-28`).

## 11. Hide for maximized windows (part 2: fault 26)

### Report 1

**Fault 26.** Two things went wrong with Hide for maximized windows on
Bottom, Top and Side, the panels Plasma holds. While the panel was in use
(the pointer on it, a folder, menu or window list open, a drag), Arch Dock
counted it as one that must be shown, so the next change of the windows
switched Plasma's panel to always shown, which takes room from maximized
windows or stands over them; when the use ended nothing switched it back,
so it stayed shown until some other window changed (since 5 September,
`f61c9ab`). And when KWin's list of windows was briefly away, as in a KWin
restart, Arch Dock gave up on the mode: it saved the panel as Always
visible for good, and a switched-off panel was switched on and saved as on
(the saving since 23 August, `fac95a6`; a KWin restart reaches it since
26 November, `3598b1b`, in 0.1.1-55 and 0.1.1-56).

**What changed.** A change of the windows no longer shows a panel for being
in use. While it is in use, a panel the windows would hide stays as Plasma
has it: Plasma keeps an auto-hidden panel up while the pointer, a drag or
one of its popups or menus is on it (Plasma's
`PanelView::restoreAutoHide`). A panel the windows call for, as when the
maximized window is minimized from it, is shown at once, as before. When
the panel's widget reports that nothing holds the panel any more, Arch Dock
decides it again from the windows 0.4 s later, the pause Arch Dock's own
bars take before hiding once the pointer leaves them. That waits while a
recovery runs or Panel Studio's settings are being taken over, and while a
profile is being applied it waits until profiles settle.

Without KWin's list of windows the panel is decided on the windows known,
none then: shown for the moment, or hidden when switched off, as Arch
Dock's own bars stay shown when they cannot hide. Nothing of it is saved,
and the panel follows the windows again once KWin sends them. Panel Studio
shows an orange line meanwhile: "KWin has not sent its list of windows
yet: until it does, the panel stays shown (or off) and keeps Hide for
maximized windows." Beside that line Panel Studio goes on showing the
panel's own setting, where its Visibility list left that mode out and read
Always visible, and offers it again after another one is picked before
Apply; the Profiles page does the same for a profile's own copy of such a
panel. Other panels are offered the mode once the list is there, as
before. Arch Dock started before KWin could take its window script never
tried again, so such a panel had no windows to follow for the whole
session; it now tries again for five seconds, as after a KWin restart. And
a hiding that Plasma does not take after a change of the windows was
replaced by a saved Always visible, the same write as after a KWin
restart; it is now shown in Panel Studio's orange line and tried again at
the next change. Nothing else looks different.

**Tests.** Five new checks run in a new test entry, `cover-hiding-test`:
the capability test's own program on a private message bus of its own,
where the test stands in for Plasma's shell and KWin's scripting (the
Plasma part shared with the Plasma panel adapter's test, moved into
`tests/FakePlasmaHost.h`). It also takes Arch Dock's own bus name, so the
installed Arch Dock is never started by the bus, and it refuses to run
unless its settings folders are test folders; in the usual run of the
capability test the five are skipped.
`coverPanelInUseIsDecidedWhenItsGuardsClear`: over a maximized window the
panel is hidden; reported in use, a window added leaves Plasma's hiding as
it was and sends Plasma nothing; the maximized window minimized from it
shows it at once; left alone with nothing maximized it stays shown; used
again while a window is maximized it stays shown, and hides once it is left
alone, not at once but within 2 seconds; the panel's own setting never
changes. `coverPanelKeepsItsSettingWhileKWinIsAway`: a switched-off panel
over a maximized window; KWin leaves and comes back before its scripting
takes the window script: the panel keeps Hide for maximized windows and
stays off, Plasma's panel is not touched, what Panel Studio reads says the
list of windows is away, and its Visibility list still holds Hide for
maximized windows for the panel, also in a draft that picks Always visible,
while the top panel is offered Auto hide but not it; set to Always visible
at the end, the panel, still held by Plasma, is not offered it either.
`coverPanelFollowsTheWindowsAgainAfterKWinIsBack`: a panel that is on,
through the same restart: shown meanwhile with its setting kept; once
KWin's scripting takes the script, Panel Studio is told and the maximized
window hides the panel again.
`coverPanelKeepsItsSettingWhenPlasmaRefusesAHiding`: Plasma's script fails
on the first hiding: the panel keeps its setting, its status reports the
failure with no Always visible put in its place, and the next change of the
windows hides it. `windowScriptIsLoadedWhenKWinComesUpLate`: KWin's
scripting refuses the window script as Arch Dock starts, then takes it at a
later try; Panel Studio's Visibility list offers Hide for maximized windows
then, and not before. `test_coverWaitingForKWinIsReported`
(`tests/tst_VisibilityStatus.qml`): the orange line while the list is away,
after an error code when there is one, and none for other modes or once the
list is back. On the private desktop,
`used_cover_panel_over_a_maximized_window` in `folder-interaction-smoke`
(real Plasma and KWin): the tested panel (on the right edge by then),
hidden over a maximized TEST VIEW window and reported in use while the
window goes full screen and back, keeps Plasma's auto-hide throughout and
the window keeps its whole size, also once the panel is left alone; shown
over a window that is not maximized, then used while the window is
maximized, it stays shown in use (the window making room for it) and hides
within 2 seconds of being left alone, the window taking its whole size
again. The use begins once Arch Dock's own passes over its Plasma panels
after the switch to Hide for maximized windows are over: such a pass
decides a panel in use as shown, as before.

**Old-code proof.** On the code before this fix the five checks fail where
they should: a window added while the panel is in use switches Plasma's
panel to always shown (line 7123); a KWin restart overwrites the panel's
setting with Always visible, switched off or on (lines 7183 and 7247); a
hiding Plasma refuses is replaced by a saved Always visible (line 7288);
KWin's scripting, refusing the window script as Arch Dock starts, is never
asked again (line 7323). The orange line's check fails too (line 98), and
the Plasma panel adapter's 37 checks pass with their stand-in moved into
the shared header. With one part of the fix taken out at a time, each
fails at its own step: deciding a panel in use with its guards, at line
7123; without the decision once it is left alone, at line 7147 (it never
hides again); deciding as before while KWin's list is away, at lines 7183
and 7247; taking the saving fallback after a change of the windows, at
line 7288; without the tries at start, at line 7323; with the watcher's
state kept as recorded, at lines 7190 and 7249 (Panel Studio is not told
the list is away); without Panel Studio being told when the list comes
back, at line 7260; with Panel Studio's list leaving the panel's own
setting out while KWin's list is away, at line 7195; with a draft
forgetting it once another one is picked, at line 7197; with the mode
offered to every panel meanwhile, at lines 7206 and 7320; with it kept for
any panel Plasma holds rather than for one set to it, at line 7216. With
the whole fix the five pass.

**On the private desktop.** On the code before the fix the step fails:
the panel, reported in use while the window went full screen and back,
was switched to always shown, and 2 seconds after the use ended it was
still shown over the maximized window (KWin had kept the window's size
from before it went full screen, so the panel covered its right side).
With the fix the step passes: Plasma's auto-hide stayed throughout, the
maximized window keeping 1280 by 680; shown in use over it, the panel
left the window 1188 wide, and hid within 2 seconds of being left alone.
Pictures: `p11b-26-pictures-before` and `p11b-26-pictures-after`
(`cover-panel-in-use`, `cover-panel-after-use`), side by side in
`p11b-26-before-after.png`.

**Read, not checked.** That a panel whose widget reports nothing held is
decided only once a recovery or the taking over of Panel Studio's
settings is over, and once profiles settle while a profile is being
applied, is checked by no test (read in the code). A folder or window
list opened from the panel takes the keyboard, so the maximized window is
not the active one while it is open: the windows then call for the panel,
and the maximized window makes room for it until the folder closes, as
before (read in the code, not tried); after that the panel follows the
windows again 0.4 s after it is left. That the Profiles page keeps the
mode for a profile's own copy of a panel set to it, as Panel Studio does,
is read in the code (both pages build their lists the same way), not
checked.

**Not changed.** Panel Studio, a profile or Arch Dock's look at its Plasma
panels deciding the panel while it is in use still count the use and show
it; the end of the use decides it again, and a change of the windows does
too once the panel is no longer in use, or when the windows call for it. A
profile holding such a panel is still refused while KWin's list of windows
is away, as before: the profile's own check counts Hide for maximized
windows only while the list is there, although the Profiles page shows the
panel's setting meanwhile; it can be applied again once the list is back.
A preset tried on such a panel meanwhile offers the preset's own
Visibility and the ways to hide available then, not the panel's setting,
as before: a preset sets a Visibility of its own, and one tried on a new
panel has no setting to keep.

**Noticed, not fixed.** Panel Studio refuses a change of a Plasma-held
panel's Visibility that leaves Plasma's panel as it already is: Arch Dock
sends Plasma nothing, reads back the earlier hiding and rolls the change
back (since 26 August, `c55a89b`; a profile is not affected). On the
private desktop it refused Hide for maximized windows to Always visible
while the windows had the panel shown, so the new step there puts the
panel's mode back with the call that saves it. Read in the code, it also
refuses Always visible to Hide for maximized windows while the windows
would show the panel (as while Panel Studio itself is in front), and any
change of a switched-off panel's Visibility. The owner asked on 7 December
for it to be fixed, in a piece of its own. Also read in the code, and
older than this fix: a hiding Plasma does not take in a recovery pass,
when a panel is switched off or on, on Panel Studio's Apply of a
Visibility change, or through Arch Dock's own call that sets a panel's
Visibility is still replaced by a saved Always visible, and a panel being
switched off is then saved as on; in Panel Studio, Apply reports such a
switch-off of an Always visible panel as done.

**Review.** A read-only round in five parts (the panel in use, KWin away,
the tests, the records, what is missing), each finding checked by two
readers told to refute it: 18 findings, 12 upheld by both, 5 by one, 1 by
neither. Fixed: a panel keeping Hide for maximized windows while KWin's
list was away read Always visible in Panel Studio, and an open Panel Studio
still did once the list was back: such a panel now keeps the mode among its
own choices meanwhile (checked in two of the tests). A step meant to show
that a panel with another hiding is left as it is could not fail (no Plasma
panel stood behind it, and one that had a panel would find its hiding
already set): taken out, with its line here. The CHANGELOG and a test
comment read as if an open folder no longer showed the panel. The records
said the pause waits for every Panel Studio change, named only a change of
the windows for the decision that is reported rather than saved, said a
change of the windows decides a panel still in use, left the pause's waits
out of what no test checks, and gave the older Studio refusal one direction
only; a comment in the private-desktop step claimed more than its checks.
Recorded, not changed: a profile refused while KWin's list is away, and the
saving fallback left in recovery passes, the panel switch and Arch Dock's
own Visibility call (both older). Left, with reasons: that a hiding Plasma
refuses is tried again at every change of the windows, unpaced (one reader
upheld it; the other traced in Plasma 6.8.3 that a refusal that lasts
refuses showing too, and a failed read of Plasma's panel was already tried
again at every change); that the private-desktop step reads only the
pointer among the guards the dock reports (refuted by both: nothing in the
step sets another). A second, narrower round on what changed after the
first (the new Studio rule, the changed tests, the rewritten records), each
finding again checked by two readers: 9 findings, 6 upheld by both, 2 by
one, 1 by neither. Fixed: while KWin's list was away the panel's own
setting left Panel Studio's list once another was picked before Apply, so
it could not be picked back (Apply of Always visible was then refused, and
only dropping every pending change or picking another hiding got out): a
draft in Panel Studio now keeps among its choices the setting of the panel
it was made from (checked with a draft), and so does one on the Profiles
page (read in the code); the tests could not tell a list kept for the
setting from one kept for any panel Plasma holds, and their checks that a
mode is not offered would also pass on an empty list: the panel is now set
to Always visible at the end, still held by Plasma, and the lists are
checked to offer Auto hide; a comment in the private-desktop step still
said a panel switched to always shown makes room; the records gave the
profile refusal a reason that no longer holds and left Panel Studio's own
Apply out of the paths that still save Always visible; the proofs' variant
writer, outside the repository, named one of the two tests a variant fails.
Left, with reasons: that a window list opened by pointing leaves the
maximized window active (refuted by both: the list is a window that takes
the keyboard, and KWin activates it when it is shown); that a preset tried
on such a panel is not offered the panel's own setting (a preset sets its
own, see Not changed). A third, small round on that change (two readers,
each finding checked by two more): 2 findings, both upheld by both, both
about this paragraph, which left out the variant writer and the preset
trial and gave the Profiles page a check no test makes: corrected.

**Complete suite** (`p11b-26-suite`, serial): 158 of 159 passed in 3672
seconds; `path-travel-smoke` failed at its known gate (the star outline
check of its travel step, as at the piece before).

**Files.** Code: `src/panel/PanelWindow.h`, `src/panel/PanelWindow.cpp`,
`src/panel/PanelWindowNativePlacement.cpp`,
`src/panel/PanelWindowScreens.cpp`, `src/panel/PanelWindowSettings.cpp`,
`src/WindowWatcher.cpp`, `qml/runtime/VisibilityStatus.js`. Tests:
`tests/PanelWindowCapabilityTest.cpp`, `tests/FakePlasmaHost.h` (new),
`tests/PlasmaPanelAdapterTest.cpp`, `tests/tst_VisibilityStatus.qml`,
`tests/visibility-window.py`, `CMakeLists.txt`. Records: this report,
`CHANGELOG.md`, `docs/CURRENT_STATE.md`, `docs/KNOWN_LIMITATIONS.md`.

### Report 2

Recheck of the pushed commit `f6abae7` on a fresh clone of `origin/main`,
built with one job (1875 seconds): the part's five tests passed
(`panel-window-capability-test`, `cover-hiding-test`,
`plasma-panel-adapter-test`, `folder-interaction-smoke` and
`visibility-status-test`, 895 seconds), and all 1150 committed files are
identical to the workspace's (`recheck-p11b-26`).

## 12. Plasma widgets beside the dock (fault 42)

### Report 1

A clock or an application menu added to the same Plasma panel as the dock
stands on no panel of its own since Arch Dock turns Plasma's panel
background off (26 October, as the owner asked), and the known limitations
still said they stood on Plasma's background.

**Choice** (as the owner asked, what matches free panels best; it can be
changed later): a free panel holds nothing beside its look, and in a bar of
Arch Dock's own Plasma widgets stand inside the look. So Panels > General of
a Plasma-held edge panel now offers "Make it an Arch Dock bar" (the action
the panel's right-click menu and a hiding panel's line already offer), with
a line saying why; it is not offered on a bar, a free panel, a saved
profile's copy, a preset being tried, or while changes wait for Apply. The
known limitations now say how such widgets stand and where the bar is
offered. Panel Studio cannot see which widgets a Plasma panel holds, so the
offer stands on every Plasma-held edge panel; drawing a look under widgets
inside a Plasma panel was not done (that is what the bar is for).

**Tests.** `panel-window-capability-test`:
`edgePanelsOfferTheBarForWidgetsBeside` (the bottom and a left panel offer
it; a bar, a free panel and a profile's copy do not; the page's picture
when an evidence folder is given). The hiding-panel offer's test still
passes.

**Old-code proof** (`p12-oldcode`, on `9e800f5` with only the test copied
in): it fails at its first check (no offer on the bottom panel).

**Pictures** (TEST VIEW; BEFORE = `9e800f5`, AFTER = this piece):
`p12-42-before-after.png` (Panels > General of the bottom panel).

**Review.** No separate review run, for the usage left: the change is one
action row reusing an existing action, and its rules match the hiding
panel's offer.

**Complete suite** (`p12-suite`, serial): 154 of 158 passed in 4046
seconds. `path-travel-smoke` failed at its known gate. `edge-panel-3d-smoke`
failed at the 3D glow-room check found in piece 8's suite (it fails on the
earlier commits too). `rendering-import-smoke` and
`wayland-hardening-scale150-test` failed once and then passed, both with
this piece and on the commit before it (`p12-smokes-again.log`,
`p12-smokes-on-9e800f5.log`): this night's machine leaves some real-graphics
tests unsettled. None of them reaches what this piece changes.

**Files.** `qml/runtime/SettingsPopup.qml`; `tests/PanelWindowCapabilityTest.cpp`;
this report (and piece 8's Report 2), `CHANGELOG.md`,
`docs/KNOWN_LIMITATIONS.md`, `docs/CURRENT_STATE.md`.

### Report 2

Recheck of the pushed commit `0ca9832` on a fresh clone of `origin/main`,
built with one job (2346 seconds): the piece's two tests passed
(`panel-window-capability-test` and `studio-truth-matrix-smoke`, 1387
seconds), and all 1147 committed files are identical to the workspace's
(`recheck-p12`).
