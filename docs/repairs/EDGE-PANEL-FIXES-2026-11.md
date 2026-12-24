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
| 13 | none (found with fault 30) | The private desktop's length step on a side edge |
| 14 | none (the usual place; take-4 from fault 30's review) | Two panels at one end of an edge |
| 15 | none (owner's 8 Dec ruling; length cut-off) | Fill, Fit content and Custom |
| 16 | none (owner's 7 and 14 Dec rulings) | A panel set to a length grows with its icons |
| 17 | none (owner's 22 Dec ruling) | No panel on an edge where Plasma's own panel stands |
| 18 | 27 | A panel switched off or removed is gone from Plasma |
| 19 | none (found items) | Visibility can be changed whatever the windows do |
| 20 | none (found items) | Panel Studio offers nothing that cannot act |
| 21 | none (found items) | Presets leave a panel on its edge; bars can try them |
| 22 | none (found items) | Glow: reach, the screen's edge, where it is offered |
| 23 | none (owner's 7 Dec ruling) | Icons on a decoration stand bare |
| 24 | none (found items) | A side panel's dock beside a bottom panel |
| 25 | none (owner's 7 Dec ruling) | A flat edge panel is thick enough for its decoration |
| 26 | none (owner's 2 Dec ruling) | A 3D edge panel holds its decoration at full size |
| 27 | none (found items) | A frame theme is as thick as its panel |
| 28 | none (found items) | Very wide screens |
| 29 | none (found items) | A free panel follows its size again |
| 30 | none (found items) | Plasma no longer crashes when a panel with stands goes |
| 31 | none (found items) | The river on a theme's own platform |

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
  Corrected on 23 December (`BUG-SCAN-2026-12.md`, the fourth reading).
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

## 11. Changes made in Plasma's own panel settings (part 2: fault 30)

### Report 1

**Fault 30.** On Bottom, Top and Side, the panels Plasma holds, what
Plasma's own edit mode or panel settings changed did not stay. A panel
moved to another edge or made thicker or thinner there was put back by Arch
Dock within about a tenth of a second: the move changes the screen's free
area, and on every such change Arch Dock set each of its Plasma panels back
to its own settings, as its recovery passes also do (after its start, a
Plasma restart or a changed setting). A hiding set in the panel's own
Plasma settings stayed in Plasma only until Arch Dock next set the panel's
hiding. Panel Studio went on showing the old edge, thickness and Visibility
throughout (since 23 August: Arch Dock only ever wrote the placement, never
read it back).

**What changed.** As the owner decided on 6 and 7 December, Arch Dock now
follows such a change. The panel's dock tells Arch Dock while Plasma's edit
mode or the panel's own Plasma settings are open, as it already told it
about Plasma's edit mode; meanwhile Arch Dock leaves that panel as Plasma
has it, through changes of the screens, its recovery passes and Hide for
maximized windows. Arch Dock reads where Plasma holds the panel (its edge,
thickness, hiding and screen, its alignment and offset, its length mode,
the length Plasma shows it at and Plasma's two length limits) when the
editing begins, by scripts that set nothing, and again when it ends. What
changed in between becomes the panel's own settings through the same step
as Panel Studio's Apply, so the sizes turn on a move between a top or
bottom edge and a side edge, the icons follow a new thickness as on Panel
Studio's Size page, and Panel Studio shows the new edge, thickness and
Visibility.

As the owner decided on 8 December, the panel also takes where along its
edge Plasma shows it and how long. Plasma's alignment becomes Panel
Studio's Alignment (Start, Center or End; on a side edge Plasma's Top is
Arch Dock's End and its Bottom Arch Dock's Start, until a later piece names
them alike). At the start or end of its edge, the exact spot Plasma shows
it at becomes its own Offset, which Panel Studio now offers for the panels
Plasma holds too (on General, as for Arch Dock's bars): 0 is Arch Dock's
usual place, 8 pixels in from the corner for a panel alone on its edge
(each switched-on panel listed before it there adds its thickness and 8
pixels, not its length), a negative Offset is nearer the corner, as far as
the corner, and a positive one further along, as far as the panel still
fits on its screen, at most 4,096 pixels (a spot set in Plasma further
along than that, which only a screen longer along the edge than the usual
place, 4,096 pixels and the panel's length together leaves room for, about
4,700 pixels for a panel 600 pixels long, is taken as 4,096 pixels past the
usual place); the Offset is hidden while the panel is centred, fits its
content or is as long as its edge, where it would move nothing. A length
set in Plasma (Custom, on Plasma's ruler) becomes the panel's Width or
Height (the length Plasma shows it at, at most 4,096 pixels, the most Panel
Studio's Width and Height take), with Fit content off, also where the panel
had that length already, and Plasma's Fit content turns Fit content on. The
place is taken only when the editing moved the panel there (its alignment
changed, or at the start or end its spot or edge), the length only when the
editing changed the length mode or set a length, or moved a panel not set
to Fit content to another edge, where it takes the length Plasma shows
there (a move alone leaves Fit content on). A length is set where Plasma's
length limits changed, read along edges of one orientation (Plasma keeps
the limits apart for the top and bottom and for the side edges, and reads
them back on a move across), not as Plasma's ruler moves both of them each
time its position handle takes the panel out of the middle of its edge or
back to it (halfway towards the panel's length in the edit mode on the way
out, as far again away from it on the way back, told from the limits alone
after one or two such moves the same way or a move out and back; the
Alignment menu's own moves of the panel move no limit, but once the panel
was dragged in the same editing, its Centre for a panel at one end halves
them as a move out does and leaves the panel there (chosen again it centres
the panel and moves no limit; after a further drag it halves them once more
and moves the panel too); limits at one length, as Arch Dock sets them, the
ruler never moves), and where Plasma, asked by a script that sets nothing,
would show another length with the limits as they were read, or cannot say.
The cases this cannot tell apart are written down as limits: with Panel
Studio's Fit content chosen during an editing, a length set on Plasma's
ruler afterwards is not taken where the ruler set it, or where Plasma holds
the panel when the editing ends, along an edge of the other orientation
(the top or bottom against a side) than the one Plasma held it on when Fit
content was chosen, as the limits Plasma reads back there cannot be told
from a length set, so the panel keeps Fit content; and where the limits
stood apart when Arch Dock last read the length (a length set on the ruler,
then Panel Studio's Apply or a trial in the same editing), a later length
set on the ruler is taken for the ruler's own moves, and so not taken,
where the limits end within 2 pixels each of where Arch Dock read them
(whatever was dragged in between), where the ruler's moves since that
reading, before or after it, come to one or two the same way (the panel
dragged out of the middle once, for example), it moved the two limits by
about the same amount (the two changes a few pixels apart at most, one
limit dragged alone counting too: about 2 where no move of the ruler
follows it, 4 to 5 where one move out follows and about 10 where two do, 1
where a move back follows and none where two do) and the length those moves
take the limits towards or away from lies between the limits as read, or
where both limits moved and end, by chance, within a pixel of where one or
two such moves the same way could leave them, while the ruler's own moves
can be taken as a length set: where the panel in the edit mode was as long
as its upper limit (the ruler then moves the lower one alone), where the
ruler took the upper limit past the screen's end and Plasma brought it in
there, where, since that reading, the ruler moved the limits out of the
middle at least three more times than back, or back at least three more
times than out, and after some other runs in which it moved them back at
least twice after a move out (the shortest: twice out and twice back, and
once out and three times back), as Plasma drops up to half a pixel of a
limit each time it halves it and each move back doubles what was dropped;
these runs count the ruler's moves of the limits, not the panel's trips, so
a move of the menu's counts only where it halves the limits. While Plasma's
edit mode is open its panel is longer by the room of its configure button;
the length taken is the one Plasma shows once the edit mode is closed,
without that room, but the room still counts wherever the ruler moved the
limits towards or away from the edit-mode length (out of the middle or back
to it) after Arch Dock's reading and those limits give the length: after a
length set followed by a move out of the middle or back to it, and where
one of those runs of the ruler is taken for a length set. A panel set to a
length and moved between a top or bottom edge and a side edge keeps the
length and the thickness Plasma shows it at there. Arch Dock places these
panels at their Offset, never past the corner, and never past the screen's
end unless the panel is longer than that side of the screen; its put-backs,
which read Plasma's values first, no longer fail on an offset or a length
limit Plasma left below zero.

A moved panel's dock is drawn at once for the edge it now stands on: its
stands, holograms and decorations face away from that edge, and so do its
folder openings, its window lists and the strip that shows a hidden panel.
A moved panel that draws its dock past itself (stands or holograms on an
always-shown panel) draws its grown icons and glow there too; any other
keeps them inside itself until Arch Dock takes the move, as before. When
the editing ends, the rest is put back from the panel's settings: Plasma's
Fill (Panel Studio has no such choice yet; a later piece of the owner's
list adds it), Windows go below (Arch Dock has no such Visibility), a move
to another screen (the whole move: its edge, alignment, spot and length
with it), a move to an edge the panel's look is not drawn along and what
was set together with it (a hiding set with it is still taken), a thickness
under 48 pixels (made 48, the least Arch Dock takes) and a hiding set on a
switched-off panel. A Hide for maximized windows panel goes back to
following the windows. Plasma's Floating and Opacity, which Arch Dock does
not set, stay as Plasma's settings leave them. While Panel Studio shows an
unsaved change of the panel, a preset is tried on it, or it was removed in
Plasma's edit mode and Plasma's Undo is still offered, Arch Dock leaves the
panel as Plasma made it, and takes the change once that is over: the change
in Panel Studio cancelled, the trial not kept, the removal undone. What
Panel Studio's Apply or a kept trial gives the panel meanwhile (its edge,
thickness, alignment, spot or length) comes after Plasma's change of the
same, so the panel keeps that; Plasma's change of anything else is still
taken, on an edge chosen in Panel Studio too (a drag, an alignment chosen
or a length set along the edge the editing began on, where Plasma holds the
panel when Panel Studio's last edge is given, is kept there, also after
Plasma took the panel away and back), but where Plasma had moved the panel
to another edge and Panel Studio gives it yet another one, the alignment,
spot and length the panel had along Plasma's edge are not; given the edge
Plasma moved it to, the panel keeps them there, also when Panel Studio gave
it another edge first (the last edge given counts). Arch Dock reads where
Plasma holds a panel only when the editing begins and ends and when its own
settings change the panel, so a change Plasma makes in between shows only
as a difference between two readings. Where its last reading of the place
along the edge (the alignment and the spot) or of the length was made while
Plasma held the panel on another edge (as when Panel Studio set that part
there), Panel Studio giving the panel an edge other than the one Plasma
holds it on, while Plasma holds it on the edge the editing began on, reads
that part again there, unless an earlier reading made there was set aside,
which then comes back instead. A change Plasma made of that part along that
edge before then (such as a drag, an alignment chosen or a length set on
its ruler) is in that new reading, so it is not taken where it is the last
change of that part (neither Plasma nor Panel Studio's Apply or a kept
trial changes that part again afterwards), that reading is still the last
one of that part when the editing ends, and Plasma holds the panel on that
edge then; where Plasma holds the panel on another edge then, the rules
above for the edge Plasma moved it to decide. Profiles, and a preset trial
on the edited panel, are refused until the editing ends. Nothing else looks
different, but for Panel Studio's Offset.

While a profile is being applied or waits to be put right, a change already
made waits too, and is taken once the profile is done; a profile applied
while a change waits sets the panel as the profile says. Where an editing
began is read only once profiles are settled, so a change made while a
profile is applied or waits is put back. If Plasma deletes the panel's Arch
Dock widget during the editing, the widget is put back as soon as the
removal is next looked at, and the editing goes on until the new widget
tells whether Plasma's edit mode is still open (at most ten seconds;
meanwhile the panel holds Profiles up as in the edit mode). If Plasma
refuses the widget then, the editing ends at once, and a recovery puts the
widget back once what it changed is taken. An update under way does not
hold the change up, and the update's restart waits while an editing is open
or its change waits, up to half a minute, as it waits for an unsaved change
in Panel Studio, then asks for Restart Arch Dock.

**Tests.** Eight new checks run in a new test entry, `plasma-edit-test`:
the capability test's own program on a private message bus of its own, as
`cover-hiding-test` runs (the test stands in for Plasma's shell, and now
also plays Plasma's placement scripts, its alignment menu, position handle,
ruler and length modes, a preset trial's reading and putting back of the
panel, its dock's type written back only by a restore that writes it to the
panel's own dock, and the panel's Arch Dock widget going and being put back
or refused, when a check asks). In the usual run of the capability test the
eight are skipped.

`plasmaEditsOfAPanelAreKept`: outside an editing, a thickness Plasma
changed is put back when the screen's free area changes, as before; then,
reported as edited in Plasma, the panel is moved to the left, made 92 thick
and set to hide, and the screen's free area changes, which also starts Arch
Dock's recovery passes (the stand-in shell answers each pass's scripts for
the panel, so they reach it): through all of them Plasma's panel stays so
and the panel's settings still say bottom; when the editing ends, they say
left, 92 wide, 720 long (the length carried over), icons 68, Fit content as
before, Auto hide, and Plasma's panel is unchanged, also after another
change of the screen's free area. Then the panel is made 100 thick in
Plasma while Panel Studio shows an unsaved change of it: the panel's
settings keep 92 until that change is cancelled, then say 100.

`plasmaEditsArchDockDoesNotTakeArePutBack`: Plasma's alignment (to its
start), Windows go below and a thickness of 40 changed in one editing:
afterwards Plasma's panel is 48 thick and always shown, its alignment kept,
and the panel's settings say 48, icons 24, Start, Always visible; an
editing that only makes the panel fill its edge takes nothing and is put
back (720 long again, Fit content still off); icons chosen by hand (40) on
a panel 48 thick stay when Plasma makes it 30; a move to a side edge, which
the panel's look (Metallic shelf) is not drawn along, together with a
thickness of 64 and Auto hide: the move and the thickness are put back, the
hiding taken, and the panel stands where its settings say (at the start, 8
px in, 720 long); Always visible set in Plasma just as its edit mode opens,
before Arch Dock has read where the editing began: not taken, and put back
to Auto hide.

`ownHidingIsNotTakenForAPlasmaEdit`: a Hide for maximized windows panel
hidden over a maximized window goes through an editing during which the
window is minimized: Arch Dock writes no hiding meanwhile, and afterwards
the panel keeps its setting and is shown for the windows; switched off and
on in Panel Studio during an editing, the hiding Arch Dock gives it
meanwhile is not taken for Plasma's, and it follows the windows again
afterwards; switched off, an editing that sets Plasma's panel to always
shown leaves it hidden and off, still set to Hide for maximized windows.

`plasmaEditsWaitForStudioTrialsAndRemovals`: Panel Studio shows the panel
84 thick, and in Plasma's edit mode it is moved to the left, 92 thick;
while the change in Panel Studio is shown, also once made 88 thick,
Plasma's panel stays left and 92, and cancelled, the panel takes the left
edge and 92. The change in Panel Studio cancelled while Plasma's edit mode
is still open: Plasma's panel stays as Plasma has it, and the panel takes
that once the edit mode closes. Made 90 thick in Plasma while Panel Studio
shows a change of the icons, then 80 applied in Panel Studio: the panel
keeps 80. A preset tried on the panel (along the bottom, 76 thick), the
panel moved to the left in Plasma meanwhile, 96 thick, the trial made 84
thick and the dock's type changed: Plasma's panel stays left and 96, and
with the trial not kept the panel takes them and its dock's type is put
back. Tried again, made 100 thick in Plasma, then kept: the panel keeps the
preset's 76. Moved to the top in Plasma's edit mode and removed there, then
brought back with Plasma's Undo after the edit mode closed: the panel takes
the top within a second (the removal's own check comes only every 5
seconds); moved back to the bottom, removed and brought back while the edit
mode is still open: the panel takes the bottom; removed first, the edit
mode opened after, the removal undone and the panel moved to the top: the
panel takes the top.

`plasmaEditsOutliveTheirWidgetNotPlasma`: moved to the left in Plasma's
edit mode, its Arch Dock widget removed there and deleted by Plasma while
the edit mode stays open: when the removal is next looked at, a new widget
is put in the panel at once and the panel still holds the edit mode; the
new widget reports the edit mode open, and a move to the top meanwhile
stays through a change of the screen's free area, the recovery passes and
eleven seconds, the panel's settings still saying bottom; the edit mode
closed, the panel takes the top. Deleted again, and the new widget never
reports: the panel still holds the edit mode and its settings say top after
0.6 seconds, and within 15 seconds the editing is over, the panel takes the
left and holds nothing. Moved to the top in Plasma's edit mode and Plasma
restarted before it closes: after the restart the panel is put back on the
left, and the new widget reporting the edit mode closed takes nothing. With
Panel Studio showing a change of the panel's icons, moved to the bottom and
the widget deleted: the widget is put back at once all the same, and the
move waits for Panel Studio, then is taken. Plasma refusing the widget in
an editing that changed nothing, with Panel Studio showing a change: the
editing ends at once, no widget is put in during the recovery passes, and
once the change in Panel Studio is cancelled the recovery asked for the
refused widget puts a new one in. Moved to the left and the widget deleted,
the new widget reporting the edit mode open while it is being put in (as
when the removal's check runs inside a recovery pass, during which Arch
Dock answers other calls): the editing goes on past the ten seconds, and
the panel takes the left once the edit mode closes.

`plasmaEditsWaitForProfilesNotForUpdates`: the record of a profile apply
cut short is found during an editing (putting it right is refused while
Plasma's edit mode is open); the panel moved to the left, 92 thick, and the
edit mode closed: its settings still say bottom while the profile waits,
and say left and 92 once it is put right; Update Now pressed during the
next editing: the panel moved back to the bottom, 84 thick, still takes
that, and a change is counted as under way while Arch Dock asks Plasma
about it, which the update's restart waits for.

`plasmaEditsKeepTheSpotAndLength` (76 rows; the stand-in shell plays
Plasma's alignment menu, position handle, ruler and length modes, moves
along and across, a snap to the middle and the room its edit mode adds for
the configure button): each row an editing, then the panel's settings and
where Plasma holds the panel compared with what the row expects; rows 14 to
24 and 26 to 72 Panel Studio's decisions before and after an editing's
change, of the same part and of another (16 a preset kept; 28 and 29: Panel
Studio choosing the very edge Plasma moved the panel to, after a drag along
it or a length set on its ruler; 30 to 32, 35 and 36: two edges chosen in
one editing, the last one Plasma's edge or a third, and Panel Studio's
length or offset set between them; 33, 34 and 39: Panel Studio's length or
offset set while Plasma held the panel on another edge, Plasma then taking
it back to the edge the editing began on and Panel Studio choosing a third,
in 39 after another; 37 and 38: Plasma taking the panel back there after
Panel Studio chose another edge, and a drag or a length set along it before
Panel Studio chooses a third; 40 and 41: the panel taken back there and
left as it was, and nothing of it taken, Panel Studio's length set there
before kept in 41; 42 and 43: Panel Studio's offset or length set while
Plasma held the panel on another edge and another edge chosen, then a drag
or a length set along Plasma's edge before Panel Studio chooses a third;
44, 47, 48 and 55: a length set on Plasma's ruler after Panel Studio's Fit
content or Width, in 44 the ruler set back to the panel's own length, which
ends Fit content all the same, and in 48 a move across, which sets no
length; 45: the ruler's move of both limits as the panel leaves the middle
after Panel Studio's Width, and 46: the upper limit moved further out after
it, the length Plasma shows staying as it was in both; 49 and 50: Panel
Studio choosing two other edges before Plasma's; 51: a move along, another
edge, then Plasma's; 52: the edge the editing began on chosen last; 53 and
54: Plasma taking the panel away and back again after Panel Studio's other
edge read the part along the first edge, in eight steps; 56 to 58: Panel
Studio's Fit content kept on a move, across to where Plasma reads back
other limits it kept for the side edges or to a side shorter than the
panel, and along after Panel Studio's Width; 59 to 62: the ruler's move of
both limits where the lower one is near the panel's content, so that the
length Plasma shows changes once its edit mode closes, as the panel leaves
the middle after Panel Studio's Width or Fit content or comes back to it,
in 62 coming back to the middle after Panel Studio's Width read the length
away from it, the limits compared with those read then; 63: a length set
aside on the edge the editing began on, brought back after a move along, so
that the length Plasma shows after the move is taken; 64: a length set
aside coming back as it was read, the ruler's move of its limits told from
them; 65 to 72: the ruler's move told from the limits alone, whatever
alignment the panel ends with: Plasma's alignment menu before or after it
(65 to 67), out of the middle and back with a pixel dropped from a limit an
odd distance from the panel's length (68, and 69 after Panel Studio's Fit
content), out of the middle from such a limit (70), and twice out or twice
back (71, 72)), row 25 a move across where Plasma shows the panel as long
as it was thick, and rows 73 and 74 a length a few pixels, and a pixel or
two, shorter set on Plasma's ruler from Arch Dock's own length, both limits
at it, which the ruler never moves, and row 75 a move to a side edge with a
thickness set in Plasma as large as the length the panel had, kept as
Plasma gives it, and row 76 a side panel Plasma made thicker than it is
long (300 thick, 200 long) moved back to the top, which keeps the sizes
Plasma shows and an icon size chosen by hand; row 13 centres its panel
through Plasma's Alignment menu, which before a drag sets the alignment
alone, and rows 2, 11, 12, 18, 19, 24, 26, 28, 31, 35, 36, 37, 42, 50, 52
and 53 move the panel to a place only a script sets, as no drag of Plasma's
position handle gets there with the limits at one length (their comments
say so); every row also checks that Plasma's panel ends on the screen it
began on, and that the stand-in played every step of Plasma's ruler and
menu the row makes (none left in its stepsNotFollowed).
`studioOffsetReachesPlasmaAtOnce`: an Offset applied, drafted or put back
in Panel Studio reaches Plasma at once, and the place reported as saved
while a draft is drawn is the saved one; it too checks that the stand-in
played every step of Plasma's ruler and menu its rows make.

`UpdateInstallerTest` `afterTheInstall`, a new row: with Plasma's own
settings at work on a panel the restart waits, then asks for Restart Arch
Dock.

`PlasmaPanelAdapterTest`: `readsWhatPlasmaHoldsWithoutChangingIt` (edge,
thickness, hiding, screen, alignment, offset, length mode, the length shown
and both length limits read by ten scripts that change nothing and set no
value; Windows go below read from the panel's stored settings, as Plasma's
scripts name it "none", which the stand-in shell now does too; a screen
Plasma does not name is not known, the rest still read; nothing when the
panel is not Arch Dock's, gone, its script fails, its screen is gone, its
hiding is unknown, or its id or token is missing);
`readsWherePlasmaHoldsThePanelAlongItsEdge` (each new reading, on both edge
directions, each one Plasma cannot say left unknown while the rest is read,
a lower limit below zero); `shownLengthIsPlasmasOwnSum` (Plasma's length
sum run in a script engine: limits equal and apart, an upper limit under
the content, not floating, past the screen's end, side edges, Fit content,
Fill; and asked with two limits given, against a panel with other limits,
the same sum with those); `takesALengthOnlyWhereTheLimitsShowAnother` (36
rows: limits moved with the length shown as it was and with another, Plasma
unable to say, Fit content ended by a length set and kept where none is set
or the length shown is not known, the limits Plasma is asked with, and when
it is not asked: the limits as they were or an earlier one not known; the
ruler's move of both limits as the panel leaves the middle or comes back to
it, once or twice, told from the limits alone, whatever alignment the place
and the length were read at: from a length set with it, out and back with a
pixel dropped, and both limits 2 pixels off still the ruler's, 3 not
(Plasma's ruler alone leaves them 3 pixels off twice out and twice back, a
written limit), from a limit an odd distance from the panel's length or
near it, from one limit alone moved as far as the ruler would, a few pixels
or two less on Arch Dock's own length, and both limits moved towards a
length outside them, at one length and apart; a length set moving both
limits alike with the panel dragged out of the middle after it or before
it, taken for the ruler's move (a written limit); the moves written down as
limits (three times out of the middle, three times back to it, once out and
three times back, the lower limit alone, the upper one brought in at the
screen's end), where the length is taken; and a move across or along, with
Fit content and with a length); `plasmaStandInFollowsPlasmasRuler` (27
rows: the steps of Plasma's ruler, Alignment menu and setters that the
stand-in shell plays for the tests that edit a panel in Plasma, each played
on its own: Plasma's panel after every step where Plasma 6.8.4's own ruler
leaves it, or the step left undone where the stand-in does not play it
(while the ruler is out of step, or a snap whose doubled upper limit would
pass the screen's end): the menu before and after a drag, a drag out of the
middle to either end, the menu's Centre at one end and the ruler then out
of step, the snap to the middle as far as the screen's end and past it, a
centred panel's snap, a script's offset past the upper limit's room and
limits set past each other, and edit mode opened again; each of 20 breaks
of the stand-in's rules fails a row); `takesWhatPlasmaEditsChanged` (the
rule for what a panel takes: a move along and across, with and without a
thickness, a thickness alone, a side panel, a move to another screen, each
hiding, Windows go below, a switched-off panel, a mode the panel cannot
have, values its settings already say, the thickness held to Panel Studio's
Height range); `takesThePlaceAndLengthPlasmaShows` (22 rows: each place and
length rule, a move along and across, Fill and Fit content after a drag, a
centred panel's offset, the edit mode's room with the limits unchanged,
Panel Studio's alignment before a position or a snap to the middle, a move
across where Plasma shows the panel as long as it was thick, what Plasma
could not say); `placesAPanelWhoseLowerLimitPlasmaTookBelowZero` and
`placesAPanelPlasmaHeldPastTheCorner` (put-backs that read Plasma's values
first no longer fail on a negative limit or offset);
`readsAHeldValueAmongTheFailureAnswersAsAValue` (a value Plasma holds
between -1005 and -1000, the numbers the scripts answer failures with, is
read as -1006). `PanelModelTest` `anOffsetIsKeptOnlyWhereItMovesThePanel`.
`PanelSettingsTransactionTest` `movesAcrossKeepThicknessAndLength`, a new
case: a left panel 300 pixels thick and 200 long, moved to the top in
Plasma's own settings, keeps its thickness and its length there, though its
sizes look like those of a record saved before sizes turned.

`PanelWindowCapabilityTest`, in its usual run:
`plasmaPanelsAreAskedForTheirOwnSpot` (where Arch Dock asks Plasma to put
the panel and the place it reports as saved: at the start and end, too far
to fit, as long as the edge, in the middle; a Start spelled otherwise, an
offset no screen holds), `studioOffersPlasmaPanelsTheirOwnOffset` (Panel
Studio's Offset shown, its range, hidden in the middle, fitting its content
and as long as the edge, drafts, a draft undone, applied to the middle) and
`barsFollowTheirRecords` (a bar fitting its content held only by the widest
limits, 48 and 4096). In a new test entry, `wide-screen-placement-test`,
the same program on one offscreen screen 6000 pixels wide
(`tests/data/offscreen-wide-screen.json`; the entry asks for the check,
which there fails on any other screen; in the program's other runs it is
left out): `plasmaPanelsOnAWideScreenAreAskedForTheirOwnSpot` (an own
offset of 4000 stands the panel at 4008; one of 5000, and one too large for
any number, stand it at 4104, as far as Panel Studio's Offset goes, though
the screen has room further along; and the place saved is the one Plasma is
asked for, the panel's settings holding the offset as far as their range
keeps it). `tst_DockWindowPolicy` `test_plasmaEditing` and
`test_sceneDrawnForTheEdgePlasmaHolds` (the scene's edge is the one Plasma
holds the panel at, else the panel's own), and the capability test's checks
that `main.qml` feeds the dock's edit mode and its drop hold with Plasma's
edit mode or the panel's own settings and draws its scene, its widget
icons, its folder openings and window lists, the strip that shows a hidden
panel and Arch Dock's window over the panel for the edge Plasma holds it
at.

`tests/visibility-window.py` `plasma_edits_of_the_panel_are_kept` in
`folder-interaction-smoke`, on the private Plasma desktop, the panel in the
plain look (no tiles, stands, holograms, decoration, glow, motion or
groups; stands only where they are the point), rewritten. The panel, set to
700 pixels and centred, is moved in Plasma's own edit mode to the edge
across, made 16 pixels thicker and aligned to the start of that edge: once
the editing ends it must take the edge, the thickness, the alignment and
the length as its own settings and stay where and as long as Plasma shows
it, also past Arch Dock's passes. Moved back with stands under its icons,
its dock must be drawn whole along the edge it now stands on, while the
editing goes on and once it ends. Moved along its edge (offset 120) and
given a length (its limits first 300 and 900, the length Plasma then shows
checked against Plasma's own sum, then both 500), as Plasma's position
handle and ruler set them, it must keep that spot and length; Plasma's Fit
content must become Fit content, and Fill be put back; a hiding set in the
panel's own Plasma settings must become its Visibility, and Windows go
below be put back. Last (round 11, finding 6), made 300 pixels thick and
200 long on a side edge and moved back to the flat edge, where Plasma shows
it 200 long as well (as it shows a panel never on a flat edge before, from
the length limits it keeps for any edge), it must keep the thickness and
that length, neither turned. Each editing's pictures are taken before
anything is checked, so that code without the fix shows what it does too;
everything is set back afterwards.

**Old-code proof** (`p11b-30zz11-oldcode-rows`, a clone of `6692081` with
only the tests and the stand-in Plasma copied in):
`plasmaEditsKeepTheSpotAndLength` failed 60 of its 76 rows there and passed
16, all of them rows the new rules must leave as they were (14, 15, 20, 23,
24, 27, 31, 32, 33, 40, 41, 43, 46, 62, 66 and 68); every row the new rules
need failed. Row 69 is one they must leave as it was too, and it passed on
the old code in round 9, but it now stops there before its checks: since
round 10 the stand-in Plasma plays no step Plasma's ruler would not, and on
the old code Panel Studio's fit content reaches Plasma while Plasma's
settings are still open, with the length limits 48 and 4,096, so the drag
of the position handle that follows halves the room to 247 and 2,271
(Plasma's setOffset then brings the upper limit in to 792) and the handle
could no longer snap the panel back to the middle ("a snap to the middle
past the screen's end"). The new code places the panel from Panel Studio's
change once Plasma's editing is taken, so there the drag and the snap play
on the 600-pixel panel and the row passes; in round 9 the stand-in still
played that snap past the screen's end, and the row's end values came out
right. The old code takes nothing of Plasma's place or length, so some of
those failures are not on the row's own point: rows 48, 56 to 58, 75 and 76
failed on the edge, 45, 59 to 61, 64, 65, 67 and 70 to 72 on the place, 63
only because no length was taken, and 21, 34, 36, 39, 42, 52 and 53 stopped
at the editing itself, before their checks, as the old code refuses Panel
Studio's Offset for a panel Plasma holds. Their proof rests on runs of the
code just before the fix each row was added for (in `p11b-30z-round11`:
`A-before-row76.log`, row 76 failing on round 10's code with the panel 300
pixels long and 200 thick on the top, Plasma's thickness and length turned;
in `p11b-30z-runs`: `r9-row75-testfirst.log`, row 75 failing on round 8's
code with the panel 76 pixels thick for Plasma's 300; in `p11b-30zz-runs`:
`r7-testfirst-private.log`, rows 56 to 62 failing with the values the model
gives for that code; `r8-testfirst-private.log`, rows 65, 66, 68, 69, 71
and 72 failing with the values the model gives for round 7's code, and row
67 in its first form, which had Plasma's menu centre the panel, so that row
as it stands rests on the variants; `rows54-before-private.log`, row 45
failing with 416 for Panel Studio's 500; `r7-row64-before-private.log`, row
64 failing with 433, but in its first form, a 150-pixel drag: the row as it
stands, a 50-pixel drag, was not run on that code, where the model gives it
433 too) and on the variants that take out the part each row needs (rows
21, 34, 36, 39, 42, 48, 52, 53, 63, 64, 65, 67, 70 to 72, 75 and 76 among
them; see Variants).

**Variants.** First part (`p11b-30-variants`): 55 variants, each the whole
fix with one part taken out, the capability test program built again for
each and the six Plasma-edit tests run together on their private bus (a
part in `main.qml` ran the source check instead; one in the adapter, the
adapter's checks too; one in the update's restart, its own check). 50
failed where they should. Three passed, as expected: their cases are the
ones read, not checked, below. Two passed that should have failed, through
gaps in the tests, not in the fix: the round in which only the alignment
changes ran while the recovery passes started by the round before were
still due, and each of them puts Plasma's alignment back too, so the round
passed without the put-back at the end of the editing; and in the round in
which Plasma deletes the panel's widget, the old widget held only the edit
mode, so the put-back had nothing to drop. The first of those rounds now
waits until the passes are over, and in the second the old widget also
holds the pointer over the panel, which must go. That run was made with the
follow-up to fault 40 still in the workspace; run again on this fix alone
(`p11b-30-variants-2`), both fail where meant (lines 7772 and 8131), and so
does a new variant that keeps all the old widget held (line 8132). With the
whole fix every check passed in both runs. Place and length, with the
review's fixes (`p11b-30y-variants`): 39 variants, each the whole fix with
one of their parts taken out, the tests built again for each and the checks
named for that part run: all 39 failed where they should. With the whole
fix every check passed: the adapter's 52, the model's 10, the capability
test's 30 in its usual run, the 36 on the private bus and
`cover-hiding-test`'s 7. The final review's fixes (`p11b-30z-variants`): 2
variants, each the whole fix with one of them taken out. With an own offset
no longer held to the Offset's range, the wide-screen check failed in its
two rows past that range; with the rule for an edit on the very edge Panel
Studio then sets taken out, rows 28 and 29 on the private bus failed. With
the whole fix every check passed: the adapter's 52, the model's 10, the
capability test's 30 in its usual run, the 38 on the private bus, the 5 on
the wide screen and `cover-hiding-test`'s 7. The fix as it stands, every
round's parts included (`p11b-30zz11-variants`): 83 variants, each the
whole fix with one part taken out, the tests built again for each and the
adapter's checks run with those named for that part. Every variant failed
somewhere. 74 failed in every check named for them, finding 6's two halves
among them (row 76 each). Four failed in some of them, row for row as on 8
December: Panel Studio's Offset applied, not the one drawn as a draft;
Plasma's length sum in the adapter, not row 6; row 5, not row 6; the wide
screen, not the usual run's row with an offset no screen holds. Two no
longer fail a row they failed on 8 December, though each still fails in the
adapter's own checks: without a lower limit read below zero, row 13 passes,
as round 10 takes that row to the middle through Plasma's Alignment menu
instead of a snap Plasma's handle cannot make, so no row on the private bus
leaves a lower limit below zero now (the adapter's
`placesAPanelWhoseLowerLimitPlasmaTookBelowZero` fails); and without the
thickness a move across takes along, row 25 passes, as since round 9 the
step that applies Plasma's change carries a size left out over from the
panel's settings itself, which on a move across is that thickness, so the
part is held twice (three of the adapter's rows fail). Three name no check,
as before, and each failed in the adapter's. With the whole fix every check
passed: the adapter's 88, the model's 10, the capability test's 30 in its
usual run, the 85 on the private bus, the 5 on the wide screen and
`cover-hiding-test`'s 7.

**On the private desktop.** On the code before the fix (`6692081`,
`p11b-30y-oldcode`) the step fails at its first check: the panel, moved to
the bottom edge in Plasma's edit mode, was put back on the right edge,
centred, while the editing was still open ("Plasma's change did not last
while the editing was open"), and it was still there once the editing
ended. With the fix the step passes whole (`p11b-30-after-7`, 230 seconds):
the panel stays at the start of the bottom edge during the editing and
after it, and keeps the spot and the 500-pixel length set with Plasma's
position handle and ruler. Finding 6's part was also run on the fix with
its two halves taken out again (variants `ve` and `vf`,
`p11b-30z-round11/thick-before-2`): there it fails, the panel moved back to
the bottom 300 pixels long and 200 thick, its thickness and length turned
(Plasma holding it 200 thick, its limits 300); with the fix it stays 300
thick and 200 long, Arch Dock taking only the edge, the alignment and the
offset from the move back and carrying both sizes over. The part's first
form, in which Plasma showed the panel on the flat edge as long as it keeps
for that edge (720 pixels), passed on that code too, as Plasma's change
then gave both sizes (`p11b-30z-round11/thick-before`, kept); it now sets
the side edge's 200 on the flat edge in the same editing, the case finding
6 is about. In that part's pictures the panel, 200 long, is shorter than
its icons, which overlap and are cut at its end, on the code before the fix
too (`plasma-edit-8-thick-side`): that is the queued item in which a panel
grows with its icons (the owner's choice of 7 December), not this fix.
Pictures: `p11b-30y-pictures-before` and `p11b-30y-pictures-after-8`
(`plasma-edit-2-during`, `plasma-edit-3-after`; `plasma-edit-6-spot-during`
and `plasma-edit-7-spot-after` with the fix only, as the code before it
never gets that far), side by side in `p11b-30-before-after.png`; finding
6's, `p11b-30z-round11/thick-pictures-before-2` and
`p11b-30y-pictures-after-8` (`plasma-edit-8-thick-side`,
`plasma-edit-9-thick-back-during`, `plasma-edit-10-thick-back-after`), side
by side in `p11b-30-thick-side-before-after.png`.

**Read, not checked.** No test drives an editing that ends during a
recovery pass. A hiding Arch Dock writes during an editing is noted as
where the editing began only once Plasma took it; no test drives a write
Plasma refuses then, as a refused write is followed by a fallback or
rollback write, which is noted (the variant without that check passes:
`no-hiding-success-check`). A move to another screen is checked by the
rule's own test, not on a desktop (the private desktop has one screen). No
test drives a panel Plasma lost while starting during an editing, whose
entry is then dropped so that the recovery can remake its Plasma panel: its
Plasma panel would have to be missing for half a minute (the variant
without the drop passes: `no-putback-forget`). An editing that begins while
a profile is being applied or waits to be put right is read only once that
is over, so what it changed before is put back when it ends; no test drives
it. The hook through which the update's restart waits for an editing is
read, not checked, as the one for Panel Studio's unsaved change is (the
variant without it passes: `no-plasma-editing-hook`). With no editing open,
what the old widget reported is dropped before the new widget is put in, so
a report the new widget makes while it is put in is kept; no test drives
that (an editing opening just then).

**Decided.** The owner decided on 8 December: Plasma's alignment, the exact
spot and the length are kept (Offset 0 is the usual place); a move to
another screen and Fill are put back; Fit content stays a length setting
only. Asked about what the final review brought up, the owner decided the
same day: the private desktop's step that never sets a length (below) is
fixed in a small piece of its own right after this one. Then come two
Plasma panels on one edge both changed in one editing (taken one after the
other in no set order, so one panel's offset can be worked out from the
other's old thickness), a piece of its own that also makes Arch Dock's
usual place count the length of the panels before it (below); then Fill,
Fit content and Custom as Panel Studio's own three choices, a piece that
also holds a panel's length to its screen's side (below); then "Panel
grows". Side-edge names (Studio's End is Plasma's Top) are a piece of their
own at the end of the list. A gap in Panel Studio's undo of a draft (look
settings the saved panel does not hold keep their preview shown; nothing
looks different) is a piece of its own later. Asked about what the review
of those fixes brought up, the owner decided the same day that the Offset's
limit of 4,096 pixels past the usual place, which Arch Dock's panel lengths
and thickness share, is written into the records now, and that very wide
screens, where it matters, are a piece of their own after this one.

**Noticed, not fixed.** When Plasma refuses the widget put back during an
editing whose edit mode is still open, the editing ends then, so a change
made after that in the same edit mode is put back until a recovery has put
the widget back (written in `docs/KNOWN_LIMITATIONS.md`). The code index
(the owner's indexing rule) missed C++ functions whose parameters hold a
braced default (`= {}`), among them this fix's `settingsFromPlasmaEdit`;
fixed in the audit tool (68 units now found, none lost). The private
desktop's step `length_set_panel_is_the_dock_all_along` (an earlier
piece's) sets the panel's Width whatever its edge: where the panel stands
on a side edge at that point of the run, as it does now, that makes it 720
px thick for a moment and leaves its length as it was, so the step passes
without setting a length (fixed in the next piece, as decided above). Arch
Dock's usual place counts each panel before it on the edge by its
thickness, not its length, so a panel at Offset 0 can stand over such a
panel, or away from a corner where nothing stands; Arch Dock placed these
panels so before this fix too (now written in `docs/KNOWN_LIMITATIONS.md`;
changed in the two-panels piece, as decided above). A panel longer than its
screen's side is still cut off at the screen's end: Arch Dock writes both
of Plasma's length limits as its length, and Plasma then shows it at that
length (read in Plasma's code, not tried on a desktop; changed in the Fill,
Fit content and Custom piece). One of my commands on 7 December left two
empty folders, from a folder path with a space that was not quoted:
`/mnt/F/Arch` and `Dock/build-codex-adrep/...` inside the project folder;
they held no files and were moved to the Trash on 8 December.

**Review.** First part: round 1: 21 findings, 0-20, 17 refuted, the rest
fixed; round 2, with the overlap fix: 26 findings from six reviewers,
several found by more than one, 3 refuted by both of their checkers, the
rest fixed; round 3: 11 findings, 0-10, and 3 gaps; 2 findings refuted, the
rest fixed: the editing left open for good when Plasma deletes the widget
during it, which this fix had brought in, the Undo rounds that passed
without the Undo's code, the trial's type restore never driven, the
old-code proof of the overlap fix made on an earlier version of it, and
records; the gaps: an update's hold refused the follow (its settings draft
was held too, found while writing the test), and no test of a Plasma
restart or of a profile during an editing; round 4: 7 findings, none
refuted, all fixed: a widget Plasma deleted while Panel Studio's change or
a trial held the panel was never put back (found twice), the editing ended
with the deleted widget though Plasma's edit mode could still be open, so a
move made after that was put back, the trial round passed without the
restore's write of the dock's type, the update's restart did not wait for
an editing, and the records' sentences on profiles; round 5: 3 findings,
one of them found twice, none refuted, fixed: the new widget's first report
was lost when the removal's check ran inside a recovery pass, so the
editing ended after ten seconds with Plasma's edit mode still open; the
refused-widget round passed without the recovery asked for the refused
widget, as its move asked for one itself; and 2 comments; round 6, of those
fixes: no findings. Rounds 2 to 6 also read the follow-up to fault 40 that
drew a row longer than its panel's set length with smaller icons, then
meant to be committed first; it is not in this commit, as the owner, shown
its pictures, chose that such a panel grows instead (a later piece).

Place and length (8 December): the design was reviewed twice (4 and 3
reviewers, each finding checked): the first design needed a second (a
centred panel does not move with its offset; Fit content's limits; limits
below zero), and the second a third (19 findings, all real). The extension
was then reviewed by five reviewers, each finding checked: 18 findings, 17
confirmed, 1 refuted. Fixed: the place taken at the panel's own alignment
instead of Plasma's; an Offset or a length Panel Studio applied during an
editing lost once Plasma had moved the panel; the length compared with the
configure button's room in it; Plasma's place and length taken from a move
to another screen once Panel Studio set an edge; the length on a move
across compared with the old thickness; the saved place's offset read from
a draft; a raw "Start" and an unbounded offset in Arch Dock's own
placement; a negative offset failing every put-back; Plasma values among
the failure answers; Panel Studio's Offset shown where it moves nothing; a
test whose forced failure never fired; stale comments. One departure from
the fixes' design: the failure answers are told from values for every
number read, not only the offset and the limits (the thickness, screen and
length can never hold such a value; one rule is simpler). One narrowing,
found while writing the variants: a Panel Studio edge decided during an
editing read Plasma's place and length again, dropping a drag along the
edge Plasma still held the panel on; now only a place or length Plasma gave
along another edge is dropped (rows 26 and 27). Final review of these
fixes, the records and the desktop step: five reviewers (the code, the
tests, the records twice, the desktop step), each finding checked: 12
findings, 9 confirmed, 3 refuted. Fixed: the narrowing did not go far
enough, as a Panel Studio edge decided during an editing still dropped a
drag or a length Plasma gave along the very edge Panel Studio chose (kept
now; rows 28 and 29 failed before the fix); the 800 pixel check of an
offset no screen holds could not tell Panel Studio's Offset range from the
screen's end (the wide-screen check added); the desktop step set the Width
on a side edge, compared the whole window though Plasma moves it across its
edge when the edit mode ends, and never checked that Plasma showed Fill;
and in the records, the usual place said to lie past any panel before it,
the alignment left out of what a new edge or a screen move does not keep,
"never cut off" for a panel longer than its screen's side, and "the screen
read last". Review of those fixes: three reviewers (the code and tests, the
desktop step, the records), each finding checked: 11 findings, all
confirmed. Fixed: with two Panel Studio edges in one editing the rule held
only for the first, so the length Plasma gave along its edge was lost when
Panel Studio chose another edge and then that one, and a drag along it was
taken when Panel Studio chose two other edges (now decided for the whole
editing: rows 30 and 31 failed before the fix, and row 32 keeps Panel
Studio's length set between the two edges); the desktop step's check that
the dock is drawn whole counted the dock's own look past the screen's ends,
where nothing can be seen: the step now sets the side panel 700 pixels long
on a 720 pixel side, and the look's outline and soft glow reach 33 pixels
past the dock at each end, past both ends of the screen wherever the panel
stands on that side (9 past its top and 5 past its bottom at the top end,
where the kept alignment puts it), not its stands, which are narrower than
their icons; the check then left out both ends along the edge, and its
failure takes its picture; the wide-screen check was left out on any 800
pixel screen, so had its screen settings been lost it would have passed
without running (now the entry asks for it, and it fails on any other
screen: before, left out with exit 0; after, its 3 rows failed); and in the
records, the Offset's limit of 4,096 pixels past the usual place left
unsaid where they promise the exact spot (written now; very wide screens
are a piece of their own, as the owner decided), a hiding set with a move
put back said put back too in the commit message, "the narrowing went too
far", rows 19 to 29 all said to be Panel Studio's decisions (row 25 is
not), the usual place said to lie past the panels before it in one comment
and three test comments (two row names renamed with them), and two more
comments: the declaration of the note a Panel Studio decision makes,
without the exception for the very edge Plasma moved the panel to, and the
wide check's saved step, which said the settings hold the offset unbounded
(it now names their range and compares with it). Review of those fixes: the
same three reviewers, each finding checked: 13 findings, all confirmed.
Fixed: the rule for two Panel Studio edges no longer read a place or length
again while Plasma held the panel on the edge the editing began on, so
where Plasma had taken the panel back there after Panel Studio set its
length or offset on another edge, and Panel Studio then chose a third edge,
Plasma's length or spot along that first edge was taken over Panel Studio's
(now a part read along another edge is read again there too: rows 33 and 34
failed before the fix, with 720 for Panel Studio's 500 and -84 for its 40);
the spot half of that rule was untested (rows 35 and 36 added: the spot
Plasma gave along its edge kept when Panel Studio chose another edge and
then that one, and Panel Studio's offset set between the two kept); the
desktop step's check could not fail along the edge, as Arch Dock's window
there always runs the screen's whole side, so both ends were always left
out (now the dock itself must stand on the screen along the edge, and what
is drawn round it reach past both its ends alike, which a dock drawn so far
along that it leaves the screen, or with its stands turned along the edge,
fails); and in the records, the editing rule in plasma-lifecycle.md still
the one from before two edges, the CHANGELOG's and KNOWN_LIMITATIONS's
sentence on Panel Studio's edges without "the last edge given counts", the
length's limit of 4,096 pixels unsaid in the CHANGELOG, this report and the
commit message and the Offset's in plasma-lifecycle.md, "only the first
time" for what is set aside (it is set aside again once it came back), rows
14 to 18 left out of Panel Studio's decisions, the desktop step's
description in CURRENT_STATE, this report's list of the previous fixes and
its account of why the drawn-whole check failed, and the comment on what is
set aside. Review of those fixes: the same three reviewers, each finding
checked: 8 findings, all confirmed. Fixed: the rule for two Panel Studio
edges then dropped a drag or a length set along the edge the editing began
on after Plasma took the panel back there, where Panel Studio had chosen
another edge before (the same steps without that edge kept it): the reading
set aside along that first edge now comes back instead of a new one (rows
37 and 38 failed before the fix, with no offset for 58 and 720 for 500; row
39 keeps Panel Studio's offset where what was set aside was read along
another edge, and rows 40 and 41 take nothing where the panel came back as
it was, which a reading set aside along the first edge and left there
instead of brought back would not); rows 34 and 36 stood among the rows the
old code passes, though it never placed a panel Plasma holds past its usual
place (moved to the rows the new rules need); the desktop step's check no
longer made sure that Arch Dock's window runs the screen's whole side
before letting what is drawn round the dock reach past the window's ends
(now, where the window is shorter, all that is drawn must stay in it: two
made-up reports of a shorter window passed the check before and fail it
now); and in the records, what is set aside said in plasma-lifecycle.md to
give way to a later reading, Panel Studio's Apply said in KNOWN_LIMITATIONS
and the commit message to be kept over any change Plasma makes (only over
one made before it), and this report's account of what the drawn-whole
check catches (a dock drawn further along fails it only once it leaves the
screen). Written down as a limit: where Panel Studio last set the
alignment, spot or length while Plasma held the panel on another edge,
Plasma's change of that part along the first edge after Plasma took the
panel back can be lost when Panel Studio then chooses another edge, as Arch
Dock has no reading of that edge to compare it with. Review of those fixes:
the same three reviewers, each finding checked: 11 findings, all confirmed
(two pairs the same). Fixed: no row and no variant checked that a reading
set aside comes back only on the edge the editing began on (row 42 added:
Panel Studio's offset kept over a drag Plasma then gave along the edge it
had moved the panel to, before Panel Studio chose a third edge; row 43 the
same for the length); rows 7 and 11 stood among the rows the old code
passes, though it fails them, and rows 20, 23, 24, 27 and 31 among the rows
the new rules need, though the old code passes them (each moved to its
group); the desktop step judged the dock on the first report from its new
edge, sent while the dock is still being laid out there (its reading of its
length still 100, the panel's thickness, while its place was already 560
long; the dock 201), so a dock misplaced only once laid out would have
passed (now it waits for a report with the dock as long as its reading of
its place, in Plasma's edit mode or out of it as asked: replayed over the
reports of the three desktop runs before (runs 3 to 5), the check before
took the half laid-out report and the new one the laid-out report 72 to 103
milliseconds later, every laid-out report there drawn whole, and a made-up
laid-out report running past the screen's side fails it); and in the
records, the limit named only the spot and the length (the alignment too,
on both sides, and each part only for itself), said "before the next edge"
where the edge the editing began on, given next, keeps the change, had no
bounds in CURRENT_STATE and was missing from the CHANGELOG and the commit
message, and this report still gave the rule for the edge the editing began
on in its older form. The limit's new wording was checked against an
offline model of the code (the review's, which gave the 27 rows it was run
on, of the 42 it could then play, as the test expects once it keeps the
first edge's lengths as the test's placement does) over every sequence of
Plasma's moves, drags, alignments and ruler lengths and Panel Studio's
edges, offsets, alignments and lengths up to seven steps, leaving out a
change Plasma made before moving the panel again: it said right for each of
the 2,559,366 changes checked (19,116 of them in the limit). Review of
those fixes: four reviewers (the code and tests, the desktop step, the
records, the model), each finding checked: 15 findings, all confirmed (the
limit's wording found wrong by three of them, this report's account of the
model check by two). Fixed: Panel Studio's Fit content stayed on where
Plasma's ruler then set the length the panel already had (row 44; a length
the panel did not have ended it already, through Panel Studio's own rule
that a length set ends Fit content, row 55); Plasma's ruler moves both
length limits when the panel is dragged from the middle of its edge (and,
as was thought then, the upper one when it is dragged near the screen's
end; the next review found that it does not), the length it shows staying
as it was, which was taken as a length set, so a Width Panel Studio set
before was lost (now Plasma is asked, by a script that sets nothing, how
long it would show the panel with the limits as they were read, and only
another length counts: rows 45 and 46 failed before the fix, with 416 and
600 for Panel Studio's 500); four parts of the rule for Panel Studio's
edges had no row that failed without them (rows 49 to 54 added: a reading
set aside only once, with two other edges before Plasma's; a place brought
back read along the edge it was read on; the edge the editing began on
chosen last; Plasma taking the panel away and back after a reading made
along that edge); rows 11 and 24 did not check that the panel ends on the
screen it began on (every row does now); the desktop step could take the
first report after Plasma's edit mode closed, sent before the dock had
taken the length of its place in the panel, and its failure message did not
say whether the dock stood in Arch Dock's window or along which edge (now
the host report gives the length the dock's place in the panel says, and
the step waits for two reports in a row that show the dock laid out for
that moment and the same; replayed over the reports of desktop runs 3 to 6,
which do not give that length (the replay takes it as the panel's), it
passes over that half laid-out report in run 6 and takes the second
laid-out report after it, 202 milliseconds later); and in the records, the
limit's wording, which went by Plasma's last move back to the first edge
and is wrong from seven steps on (from eight where Plasma does not move the
panel after the change) (now stated as Arch Dock's readings; checked
against the model, now with Panel Studio's rule for a length set and giving
all 54 rows it can play, the preset one left out, as the test expects, over
every sequence up to five steps for the place and six for the length and
300,000 sampled sequences of 8 to 12 steps for each, half of them built
towards the limit, Plasma's later moves included: it says right for each of
the 177,374 changes after which Plasma holds the panel on the first edge
when the editing ends (15,209 of them in the limit), counting only a change
of a part that neither Plasma nor Panel Studio changes again afterwards;
the other 112,952, where Plasma then holds the panel on another edge, were
only counted, the rules for that edge deciding them), plasma-lifecycle.md's
account of the edge the editing began on leaving out an alignment chosen,
and this report's account of the model check. Review of those fixes: four
reviewers (the code and tests, the desktop step, the records, the model),
each finding checked: 21 findings, all confirmed (two pairs the same).
Fixed: a move across compared Plasma's length limits with those of the edge
the length was read on, though Plasma keeps them apart for the top and
bottom and for the side edges and reads them back on such a move, so the
limits it read back there were taken as a length set and Panel Studio's Fit
content ended, and a move along took the length Plasma shows from a panel
set to Fit content (now limits are compared only along edges of one
orientation, and a move alone takes a length only from a panel set to one:
rows 56 to 58 failed before the fix, with 300, 600 and 600 and Fit content
off for Fit content on); Plasma's ruler moves both limits towards the
length the panel has in its edit mode, the room for its configure button
with it, so where the lower limit is near the panel's content the length
Plasma shows changes once the edit mode closes, which was taken as a length
set (now the ruler's move is told from the limits alone, as it moves both
halfway towards one length between the limits as they were as the panel
leaves the middle, or as far again away as it comes back, counted from the
alignment the length was read at, which a length set aside brings back with
it: rows 59 to 62 and 64 failed before the fix, with 433, 416, 420 and 433
for Panel Studio's 500 and 433 with Fit content off for Fit content on; row
64 then dragged the panel 150 pixels along and with the fix failed only on
that spot, as Arch Dock places on Qt's offscreen screen, 800 pixels high,
while the stand-in Plasma takes 600, so it now drags 50, within both);
Plasma's ruler does not move the upper limit when the panel is dragged near
the screen's end, as the records said, as its handles stop at the screen's
end (the clause is gone, and row 46 now moves the upper limit further out
after Panel Studio's Width, which the old code passes as well, so it stands
among those rows); no row checked that a length set aside comes back as
read along the edge the editing began on (row 63 added); six parts of the
previous fixes had no variant: Plasma unable to say, the length shown not
known, an earlier limit not known, the failure answers of the script that
asks Plasma, the edge a length set aside comes back with, and row 48
(variants added for each, and an adapter row for an earlier limit not
known); the old code takes nothing of Plasma's place or length, so the
old-code run's failures of rows 45, 48, 52 and 53 are not on their point
(their proof rests on the run before the fix and on variants, see the
old-code proof); the desktop step's made-up reports of a dock not yet as
long as its place failed the check on how they were drawn, not on their
length (now made up drawn alike past both ends and centred in its place:
taken where its place is as long as the dock, turned down where its place
is 560 pixels long; and in run 7, the only desktop run whose reports give
that length, three reports with the dock as long as its own reading of its
place and that place another length are not laid out on that alone, and are
laid out with their place made as long: 834 is drawn whole, but the report
before it stood on the top edge, so the step, which takes two reports in a
row laid out alike, would not take it there; 832 and 879 run past the
screen's top and fail the drawn-whole part too), and its failure message
said nothing of the report before the one judged (now it gives both, laid
out or not, and whether they were the same); and in the records,
CURRENT_STATE said the dock is as long as the panel where it means the
length read from its place, the row ranges stopped at 43,
plasma-lifecycle.md left out Plasma unable to say what it would show, and
that a reading set aside comes back instead of a new one, the limit's
wording covered a change that Plasma or Panel Studio changes again
afterwards, which the model check had left out (now the limit holds only
for the last change of that part), the commit message tied Fit content's
end to a move to another edge, and this report's account of the round-5
model, of the wording's first wrong sequence, of the model check and of the
desktop step's replay. The model's checker now names the old form as round
6's, no longer in the records, and the readings column as the records'
account, and leaves the changes that end on another edge out as not
checked; run again with round 7's rules, the model made to match the code
where the runs showed it did not (Arch Dock holds a panel's own spot to its
own screen, not the stand-in's), it gives the same counts as before (as it
was bound to: its sequences never reach round 7's rules, as the next review
found), the records' account right for each of the 177,374 changes checked,
and counts what it leaves out as the limit names only the last change of a
part: 251,848 changes of the place and 192,285 of the length that Plasma or
Panel Studio changed again afterwards (the length part counted later ruler
steps that changed nothing, as the next review found). The old-code run
after those fixes found row 62, added in this round, among the rows the new
rules need, though the old code passes it (the old code keeps Panel
Studio's Width and the centred place, which is what the row expects): it
now stands among the rows the old code passes as well. Review of those
fixes: four reviewers (the code and tests, the desktop step, the records,
the model), each finding checked: 25 findings, all confirmed (four pairs
the same: 2 and 9, 6 and 12, 7 and 11, 15 and 25). Fixed: the ruler's move
was told from the alignment the length was read at and the one Plasma ends
with, so it was taken as a length set where Plasma's alignment menu took
the panel back to the middle or out of it, before or after the ruler's
move, where the panel left the middle and came back, a limit then a pixel
off as Plasma drops the fraction of a halved limit, and where it left the
middle twice or came back twice (on round 7's code with the new tests, rows
65 to 69, 71 and 72 failed and 70 passed: the panel ended 433, 416, 433,
420, 439 and 416 long in 65 to 68, 71 and 72 for Panel Studio's 500, and in
69 Panel Studio's Fit content was switched off at 420); and the alignment
noted with a length was left empty at the editing's first reading, so the
rule counted from a later reading of the place, and made two readings that
differed only in it count as different, so after a length Apply of Panel
Studio an editing that changed nothing in Plasma was logged as put back.
Now the move is told from the limits alone, whatever the alignment
(`plasmaRulerMovedTheLimits`): both limits within a pixel of a move halfway
towards one length within the limits as they were, once or twice, or as far
again away from it, once or twice, or both within 2 pixels of where they
were, are the ruler's; one limit exactly where it was, the other moved
further, is a person's drag; and limits read at one length, as Arch Dock
sets them, are never the ruler's, as Plasma holds the panel's length
between its limits (added while the C++ was written, when the rule as first
written was found to take a person's drag of a pixel or two on Arch Dock's
own length for the ruler's move: row 74 and an adapter row). The alignment
noted with a length is gone. What the limits alone cannot tell is written
down as limits: a move back to the middle that took the upper limit past
the screen's end, which Plasma brings in there (the review's first
finding), the panel in the edit mode as long as its upper limit, three
times out of the middle, a change of 2 pixels or less, and limits that end
by chance where the ruler could leave them; each needs the limits apart
when the length was last read, a length set on the ruler and then Panel
Studio's Apply or a trial in the same editing. The rule was checked with a
checker that played a stand-in of Plasma's ruler in the model: its
alignment menu, its position handle, its snap to the middle, a person's
drags of the limits, and Panel Studio's Width and Fit content between them,
over every sequence of 1 to 4 steps (203,683 the stand-in allowed) and
300,000 sampled sequences of 5 to 9 steps (136,992 it allowed), against
what a person did: every difference it found fell under a limit then
written down (in the two runs, a change of 2 pixels or less, 380 and 746;
the lower limit alone, 108 and 575; the upper limit brought in at the
screen's end, 10 and 38; the limits ending by chance where a ruler move
could leave them, none and 125; three times out of the middle, none and 2),
where round 7's rules gave 162 and 439 differences written down nowhere.
With four limit drags near Arch Dock's own length added (two of 2 pixels
from it, and two that are 2 pixels from it only after a person's drag to
that length, 98 and 102 pixels otherwise) (every sequence of 1 to 3 steps,
20,513 played, and 50,000 sampled of 4 to 7, 28,174 played), the rule as
first written showed 1,858 and 1,897 differences, nearly all a person's
drag of a pixel or two taken for the ruler's move, the final rule 16 and
145, all under the written limits. The checker's first version let Plasma's
handles go past where Plasma stops them, and over-reported; the shares of
three and four moves out of the middle were left out of the rule, as they
matched a person's drags far more often than the panel leaves the middle
three times. Plasma works a halved limit out in JavaScript and Qt drops the
fraction as it stores it (433.5 becomes 433, checked with Qt's own QML
tool); the stand-in Plasma rounded a halved upper limit up (601 halved
towards 446 became 524, where Plasma makes it 523), and now drops the
fraction as Plasma does, as the model does; and row 72 now sets the upper
limit to 520 first, as from 600 the first snap back took it to 754, too
long for Plasma's handle to reach the middle a second time. Also fixed: in
the records, CURRENT_STATE still said a change of a part is never taken
where the editing ends with a later reading of it (it holds only for the
last change of that part), the CHANGELOG left out the two length limits,
CURRENT_STATE named only the adapter test's first rows, and limit (2) said
a move across loses the ruler's length where only a length set, or an
editing that ends, along an edge of the other orientation than the one
Plasma held the panel on when Fit content was chosen loses it; in this
report, run 7's three reports said to fail on their place's length alone
(the replay now also judges how they are drawn and the report before each),
the dock's own reading of its place still called the panel's length in
three places, the old-code proof's list of rows that stop at the editing
itself without five of them, row 64's proof cited from a run of its first
form, and the limit checker said to exercise round 7's rules, which its
sequences never reach (they never cross the middle, choose Fit content or
change the length mode; limit (2) rests on the rows and the variants, limit
(3) on them and the ruler checker); in the limit checker, a later step of
Plasma that changed nothing counted as a change made again, and scope B
counted moves that changed nothing (run again on round 8's model with both
put right: the records' account right for each of the 266,688 changes
checked, 115,243 of the place and 151,445 of the length, 33,586 of them in
the limit, a change counted as taken where it made a difference to the end
settings, so a change Plasma itself undid before the last reading counts as
taken, though limit (1)'s first sentence loses it); the replay's comments;
two adapter test comments still in round 6's form; the model holding a
panel's spot to its screen only where it had its own offset; and a variant
for each part of the new rule, each first checked in the model, among them
one that makes the check exact, which row 70 and an adapter row with a
limit an odd distance from the panel's length fail in the model (the
variant run on the code follows). Review of those fixes: four reviewers
(the code and tests, the model, the ruler checker, the records), each
finding checked: 23 findings, all confirmed. Plasma had meanwhile been
updated to 6.8.4 (on 8 December, Qt to 6.12.1); its ruler and Alignment
menu were read, and run, in that version. Fixed: the stand-in's and the
model's Alignment menu was not Plasma's: choosing the alignment the panel
has changes nothing; before a drag of the panel in the same settings the
menu sets the alignment alone; after one, its Centre for a panel at one end
halves the limits again and leaves the panel there (Plasma's ruler is then
out of step, its position drags going other ways, until Centre chosen again
centres the panel without moving the limits), and its Start and End both
take a centred panel to the end, offset 0 (row 67 now expects what Plasma
does: the panel left at the start, 142, with Plasma's 500; the stand-in now
refuses the steps Plasma's ruler takes elsewhere while out of step); a
panel moved between a top or bottom edge and a side edge lost a thickness
Plasma gave it as large as its old length, which Arch Dock took for that
length sent along and turned (now Plasma's sizes are taken as given on such
a move: row 75, which failed first, 76 thick for Plasma's 300); the model
worked the rule's shared length out in another order than the C++; the
rule's hold of that length below the upper limit had no test (an adapter
row, and a variant that takes it out); the records said a person's change
of the limits by 2 pixels or less in all is not taken, where the rule
allows 2 pixels on each limit, and listed too few of the ruler's own runs
taken for a length set: the panel back to the middle three times, the menu
taking it to the end between, and runs that come back twice or more after
leaving the middle, as Plasma drops up to half a pixel of a limit each time
it halves it and each move back doubles what was dropped, the shortest
twice out and twice back (Plasma's ruler alone takes 421/600 to 418/598 so,
the limits of the adapter row 'both limits 3 pixels off') and once out and
three times back (now written down, with adapter rows for three times back
and for once out and three times back); three comments gave how far Arch
Dock's rule reaches as what Plasma does; the room of Plasma's configure
button was said never to be taken, though where a written-down run is taken
the limits moved towards or away from the edit-mode length give the length;
CURRENT_STATE lacked rows 65 to 74; the CHANGELOG gave half of limit (2);
and this report's account of review 8 (four pairs the same, not two; the
round-7 length count; 'the rule as first written'; the exact-check variant
run only in the model so far) and of the limit checker's count of changes
taken. The ruler checker was rebuilt (finding 9 and those after it): it now
plays Plasma 6.8.4's own Ruler.qml and SliderHandle.qml, unchanged, against
a stand-in panel whose setters are PanelView's own, as Plasma's settings
window feeds them back (tools/ruler-oracle), so it plays only what Plasma
lets a person do, with the menu and the handles' stops as Plasma has them,
and Arch Dock's side from the model; it adds nudges of 1 and 2 pixels from
where a limit stands, an upper limit short enough for three moves back to
stay on the screen, every state its 11 steps of the ruler and the menu
reach in 1 to 8 steps after each of its 33 openings, counted by the run of
moves since the reading, a person's change that later ruler moves wiped out
counted apart, and the upper limit counted as brought in only where Plasma
did so; two faults of its own were found and fixed on the way (a state put
back was known by its handles' places and values alone, though after the
menu's Centre Plasma's ruler keeps stops worked out mid-change, and its
driver swapped the left-hand limit handles), and its two self-checks agree
(20,000 steps put back against replayed, though a put-back that failed fell
back to a replay and was counted as put back, as review 10 found; 20,000
whole sequences against its table). It played every sequence of 1 to 4 of
its 28 steps in Plasma and 2 in Panel Studio that Plasma lets be made
(817,357), the 9,614 ruler runs after the readings and 18,235 sampled
sequences of 5 to 9 steps: every difference falls under a written limit
(limits ending within 2 pixels each of where the ruler alone leaves them,
6,562; within 2 pixels each of the reading or within a pixel of where one
or two of its moves the same way could, 87; the lower limit moved alone,
183; the upper limit brought in at the screen's end, 1,554; three or more
moves out of the middle more than back, 1,347; three or more back more than
out, 72; twice out and twice back, 21; three times out and twice back, 2),
and the arithmetic of every run of up to 8 moves out and back, over 7,958
limit pairs, shows every run taken with fewer than three net moves one way
coming back at least twice after leaving, the shortest the two now written
down. Of the 358 changes of a person that later ruler moves wiped out, the
code takes 351 as a length set (or finds the length unchanged); the other 7
are among the differences above. The old-code run on round 9's tests: 17 of
the 75 rows pass, the old-code group exactly; 67 and 75 now fail there.
Review of those fixes: four reviewers (the code and tests, the model, the
ruler checker, the records), each finding checked: 15 findings, all
confirmed. Fixed: the room of Plasma's configure button counts in the
length taken wherever the ruler moved the limits towards or away from the
edit-mode length (out of the middle or back to it) after Arch Dock's
reading and those limits give the length, so also after a length set
followed by one move out of the middle or back to it, not only in the runs
written down (finding 1; the code's comment and this report); the
stand-in's comment on the snap zone (a middle less than 5 pixels from the
screen's middle is centred, and only one further past it is named from the
other end; finding 2); the rows pinned only one of the stand-in's rules for
Plasma's Alignment menu and its ruler out of step (finding 3): the stand-in
now leaves undone, and lists, each step of the position handle or the menu
that would move the panel while Plasma's ruler is out of step (Plasma's own
ruler gives each a known answer, which the stand-in does not play) and a
snap whose doubled upper limit would pass the screen's end, every
capability row fails on such a step, and a new adapter test,
plasmaStandInFollowsPlasmasRuler (20 rows), plays the stand-in's steps on
their own against what Plasma 6.8.4's own ruler does after the same steps,
each of 13 deliberate breaks of the stand-in's rules failing it (among them
the snap rule below taken out, which is how the test ran before that rule
was written: three rows failed); 16 capability rows, not 5, take the panel
to places only a script sets, which no person's drag reaches, and the
reason given for 100 pixels from the start was wrong (the panel's middle
would lie at the edge's middle, where Plasma's ruler centres it, not past
it): the 16 are now marked so in the test, with both reasons (a middle at
the edge's middle centred, one further past it named from the other end),
and their limits are at one length there, so the stand-in's drag moves none
of them, as a script's setting of the place moves none; row 35's comment
now says its place is one only a script sets, as its middle would pass the
edge's middle (finding 4); the model's move across with Panel Studio's
sizes (finding 5) and its check's header (finding 7); a snap to the middle
was followed where Plasma's position handle stops short of the middle, or
where Plasma brings the doubled upper limit in by the way the handle was
dragged (finding 6): it is no longer followed, and row 13, which made one,
now centres its panel through the menu, which before a drag sets the
alignment alone (test first: the old row fails on the new check, the new
one passes); a person's length set moving both limits by about the same
amount, with one or two of the ruler's moves before or after it, is taken
for the ruler's as long as the length those moves take the limits towards
or away from lies between the limits read, not by chance (finding 8:
written down as a limit, with two adapter rows, and played by the checker);
the records' 'three times more often' read as a ratio (findings 11 and 14),
the ruler said to move the limits on the menu's moves too (finding 13: it
moves them as its position handle takes the panel out of the middle or
back; the menu's own moves move none, but its Centre after a drag halves
them for a panel at one end), and 'within a pixel of where the ruler alone
could' wider than the rule, which knows one or two moves the same way only
(finding 15); and the checker's labels (finding 9), its count of
PanelView's setOffset raising the upper limit as a move back (finding 10),
and its self-check, which counted put-backs that fell back to a replay as
put back, with this report's account of what it covers (finding 12).
Checker 10 plays the same Plasma 6.8.4 ruler; its person's steps now also
move both limits by 10 pixels either way, it sorts each difference under
the records' own clauses, and Plasma's setOffset is never a move of the
ruler. It played every sequence of 1 to 4 of its 30 steps in Plasma and 2
in Panel Studio that Plasma lets be made (1,077,044), every state its 11
steps of the ruler and the menu reach in 1 to 8 steps after each of its 39
openings (11,896) and 18,358 sampled sequences of 5 to 9 steps; its
self-checks agree (17,713 steps from states really put back against
replayed, and 2,287 more where the put-back failed and a replay stood in,
counted apart; 20,000 whole sequences against its table). Every difference
falls under a written limit: a length set taken for the ruler's where the
limits end within 2 pixels each of the reading, 6,416 (187 of them with
moves of the ruler between); where both limits moved by about the same
amount and the ruler's moves since the reading, before or after it, came to
one or two the same way, 1,166 (the person's drags before the ruler's moves
929, after them 230, between them 7; in 433 the person moved each limit by
2 pixels or less); by chance, 59 (54 of them with the ruler's moves since
the reading coming to none); the ruler's own moves taken for a length set
where the upper limit was brought in at the screen's end, 1,555; at least
three more moves out than back, 1,347; the lower limit moved alone, 182; at
least three more moves back than out, 72; back at least twice after a move
out, 23 (twice out and twice back 21, three times out and twice back 2).
The records' 'most often where the limits read lay close together' for the
chance cases did not hold (35 of the 59 had their limits read more than 60
pixels apart) and was taken out. Of the 585 changes of a person that later
ruler moves wiped out, the code takes 580 as a length set (or finds the
length unchanged); the other 5 are among the differences above. Review of
those fixes: four reviewers (the code and tests, the model, the ruler
checker, the records), each finding checked: 18 findings, all confirmed (3
of them of medium weight). Fixed: one fault in the code (finding 6,
medium): a side panel Plasma made thicker than it is long and than 256
pixels (Plasma's Panel Settings allow up to half the screen's width), moved
back to the top in Plasma's edit mode, had its sizes swapped, Arch Dock's
settings saying 300 long and 200 thick where Plasma showed 200 long and 300
thick, as the exception for records saved before sizes turned was not
limited to Panel Studio's moves; now it is, for the sizes and for the icon
scaling that reads them (a unit case and row 76 failed first, "size: 0,
expected 2" and "settings top|center|none|300|200|false, not
top|center|none|200|300|false", and pass now; with either half taken out
again, row 76 fails, see Variants; the private desktop's real Plasma plays
it too, above). The stand-in's reasons for the steps it leaves undone
(findings 1, 7 and 15, 7 medium): replayed on Plasma's own ruler, every one
of them has a known answer (the menu's Centre again centres the panel at
offset 0, the other end's item puts it at offset 0 at the end it stands at,
the ruler then in step again after either; the position handle is drawn at
the ruler's start and takes the panel where a person leaves it; a snap
stops short), so the records no longer give the handle stopping short, or
the way it was dragged, as the reason for all of them: the stand-in leaves
them undone because it does not play the ruler out of step. The configure
button's room counts after a move back to the middle too (findings 2 and
13). The limit on a length set taken for the ruler's is said whole
(findings 3, 12 medium, and 14), checked against the rule's own arithmetic:
the ruler's moves since the reading come to one or two the same way, the
two limits moved by about the same amount (2 pixels apart at most where no
move of the ruler follows the set, 4 to 5 where one move out does, about 10
where two do, 1 where a move back does and none where two do; one limit
dragged alone by that much counts too), and the length those moves take the
limits towards or away from lies between the limits as read (limits 420 and
600 read with the panel 446 long: sets lowering both by up to 28 pixels
before a move out or 14 after one, raising both by up to 12 before a move
back or 27 after one). The comment over the two equal-shift rows (findings
5 and 17): the limits point to a length 10 pixels past the panel's where
the length set came first, 20 where the move out did. The run script builds
the adapter test too (finding 4). studioOffsetReachesPlasmaAtOnce checks
that no step is left undone, as the stand-in's comment says both tests do
(finding 16). The stand-in's rules that no row checked (finding 8): a row
each for a drag out of the middle to the end, a centred panel's snap with a
high upper limit, a script's offset past the upper limit's room, limits set
past each other and edit mode opened again (Plasma 6.8.4's PanelView
setters and PanelConfigView read for them; 27 rows now), and each of 20
breaks of the stand-in's rules fails a row (round 10's 13, and 7 new ones
each failing exactly its new row); round 10's 'every rule pinned' was not
true and is corrected in the notes. The report's lists (finding 18). The
checker (findings 9, 10 and 11): PanelView's setOffset counts as raising
the upper limit only where Plasma's own condition holds (the new offset and
the upper limit before the change past the screen's end), so the ruler's
own move back is no longer taken for it; round 9's 87 are named as they are
(finding 10, above); the opening pairs Plasma refuses are printed, exactly
the six review 11 named, and two openings that can be made are added.
Checker 11 plays the same ruler; it also prints every played sequence in
which setOffset raised the upper limit, and sorts a length set of one limit
alone apart from one of both. It played the same 1,077,044 sequences of 1
to 4 steps, every state the ruler and the menu reach in 1 to 8 steps after
each of its 41 openings at both starts where Plasma lets the pair be made
(76 of 82: the 6 refused are exactly review 11's; 12,859 states) and the
same 18,358 sampled sequences of 5 to 9 steps; its self-checks agree as
before (17,713 steps from states really put back, 2,287 replays counted
apart, 20,000 whole sequences). Every difference falls under a written
limit, each count as in round 10 but one: the length sets where the limits
moved by about the same amount, 1,306 now, as the two new openings add 140
in which the person's drags came before the ruler's moves (before them
1,069, after them 230, between them 7); one limit moved alone, by 2 pixels
or less, in 429 of them, both limits in 877. No played sequence has
setOffset raising the upper limit (checker 10 took the ruler's own move
back for it in 7). Of the 686 changes of a person that later ruler moves
wiped out (the new openings add 101), the code takes 681 as a length set
(or finds the length unchanged); the other 5 are among the differences
above. The old-code run on round 11's tests: 16 of the 76 rows pass, round
9's old-code group but row 69, which now stops there before its checks (see
Old-code proof); row 13 as round 10 changed it and the new row 76 fail
there.

**Complete suite** (`p11b-30-suite`, serial): 159 of 161 passed in 4419
seconds. `path-travel-smoke` failed at its known gate (the star outline
check of its travel step, as at the pieces before). `plasma-edit-test`, new
with this fault, was stopped by its own time limit of 600 seconds during
row 54 of `plasmaEditsKeepTheSpotAndLength`, every check before it passing:
the limit was set when the test took about 200 seconds, its rows have grown
since, and the checks above ran the same functions without ctest's limit,
so none of them met it. The limit is now 1800 seconds, and the test, run
alone under ctest on the final state, passed in 989 seconds
(`p11b-30-plasma-edit-rerun`). `folder-interaction-smoke`'s limit went from
300 to 480 seconds as well: the steps this fault adds take it from about
150 seconds to about 220 (219 here, 230 in the run for the pictures), near
the old limit; it was not run again for that, as a longer limit changes
nothing it does.

**Files.** Code: `src/integration/PlasmaPanelAdapter.h`,
`src/integration/PlasmaPanelAdapter.cpp`,
`src/integration/PlasmaPanelEdit.h` (new), `src/PanelVisibility.h`,
`src/PanelVisibility.cpp`, `src/model/PanelDefinition.cpp`,
`src/model/PanelEdgeSize.h`, `src/model/PanelSettingsSchema.cpp`,
`src/panel/PanelWindow.h`, `src/panel/PanelWindow.cpp`,
`src/panel/PanelWindowFreePanels.cpp`,
`src/panel/PanelWindowNativePanels.cpp`,
`src/panel/PanelWindowNativePlacement.cpp`,
`src/panel/PanelWindowPresets.cpp`, `src/panel/PanelWindowScreens.cpp`,
`src/panel/PanelWindowSettings.cpp`,
`src/panel/PanelSettingsTransaction.h`,
`src/panel/PanelSettingsTransaction.cpp`, `src/updates/UpdateHold.h`,
`src/updates/ArchDockUpdates.h`, `src/updates/ArchDockUpdates.cpp`,
`plasma-dock-widget/contents/ui/main.qml`,
`plasma-dock-widget/contents/ui/DockWindowPolicy.js`,
`plasma-dock-widget/contents/ui/SceneDefinition.js`, `CMakeLists.txt`.
Tests: `tests/PanelWindowCapabilityTest.cpp`, `tests/FakePlasmaHost.h`,
`tests/PlasmaPanelAdapterTest.cpp`, `tests/PanelModelTest.cpp`,
`tests/PanelSettingsTransactionTest.cpp`, `tests/UpdateInstallerTest.cpp`,
`tests/tst_DockWindowPolicy.qml`, `tests/visibility-window.py`,
`tests/data/offscreen-wide-screen.json` (new). Records: this report,
`CHANGELOG.md`, `docs/CURRENT_STATE.md`, `docs/KNOWN_LIMITATIONS.md`,
`docs/plasma-lifecycle.md`.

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

## 13. The private desktop's length step on a side edge

### Report 1

The private desktop's step `length_set_panel_is_the_dock_all_along`
(`folder-interaction-smoke`, piece 8) set the panel's Width to 720 px
whatever edge the panel stood on. At that point of the run the panel stands
on the right edge, where the Width is the panel's thickness, so the step
asked for a panel 720 px thick and set no length at all; it still passed,
because its check asked only for a dock at least 600 px long and never
looked at the length Plasma's panel was given. Found while fault 30 was
fixed (section 11, part 2); on 8 December the owner chose to fix it as its
own small piece right after fault 30. Severity: low. It is a test's fault
and nothing in Arch Dock changes, but it left a side-edge panel's length
unchecked.

**Change** (`tests/visibility-window.py` only). The step reads the edge the
panel stands on and sets that edge's length, as fault 30's step does: the
Height on a side edge, the Width on the top or bottom. On a side edge it
asks for 640 px, shorter than the 720 px side, so a length that was set
shows apart from one that fills the side; on the top or bottom 720 px, as
before. It then waits for Plasma's own panel window, as the compositor
lists it, to be exactly that long along the edge, and for the dock to fill
it: at most that long and no more than 120 px shorter, the length taken
from the panel as it is now, and the dock's scene as long as the dock.
Wearing a decoration, the dock must be shorter than the length set (before,
shorter than 720 px whatever the length). The helper that reads Plasma's
panel window, until now inside fault 30's step, moved one level up
unchanged, so both steps share it.

**Test first.** Run A (`q1-length-before`): the new step with only its key
put back to the Width, the old fault: `folder-interaction-smoke` failed
where it should, "Plasma's panel 640 px long along the right edge, as its
width says", after 221 earlier checks had passed; so the panel does stand
on the right edge at that point of the run. Run B (`q1-length-after`): the
step as committed: `folder-interaction-smoke` passed in 220 seconds, fault
30's step (which now uses the shared helper) included. A first try ran
`window-interaction-smoke`, which never reaches this step; it does not
count. The step's own line in the complete suite's verbose log: "PASS: an
edge panel set to a length is the dock all along (right edge, height 640,
Plasma's panel that long); Fit content on is as before".

**Complete suite** (`q1-length-suite`, serial, with ctest's verbose
output): 159 of 161 passed in 4865 seconds. `path-travel-smoke` failed at
its known gate, as in fault 30's suite. `runtime-ui-interaction-smoke`
failed once, in a free panel's step this change does not reach: the free
panel's place read back wrong right after the step had removed its Plasma
top panel. Run alone again on the same tree it passed, that step included
(`q1-length-runtime-again`, 87 seconds).

**Pictures.** None: nothing Arch Dock draws changes.

**Review.** None now: the owner reviews the whole list once at the end (13
December).

**Files.** `tests/visibility-window.py`; this report.

## 14. Two panels at one end of an edge

### Report 1

Two faults the owner put together on 8 December, to be fixed right after
the private desktop's length step (section 13):

**1. The usual place counted thickness.** At Offset 0 a panel Plasma holds
stood 8 px in from its corner, plus the thickness and 8 px more of each
switched-on panel listed before it on the same edge and screen, whatever
corner that panel stood at. Along the edge thickness is the wrong measure.
Of two panels at the start of the bottom edge, the first 48 px thick and
300 px long, the second was asked for 64 px from the corner, over most of
the first; and a panel at the start was pushed along by one at the end or
in the middle, which take no room there. Severity: medium. Two panels at
one end of an edge covered each other at Offset 0.

**2. The take order ("take-4", found in fault 30's review).** When Plasma's
edit mode changed two of Arch Dock's panels on one edge in one editing,
Arch Dock took their changes one panel at a time in the order of a hash,
which is random. A panel's own Offset is worked out as Plasma's offset less
the usual place, and the usual place counts the panels before it on the
edge. When the later panel's change was taken first, its own Offset was
worked out against the earlier panel as it stood before the editing; once
the earlier panel's change was taken, the later panel was placed again, off
the spot Plasma showed it at, by as much as the earlier panel's size
changed (16 px in the test, where the first panel was made 48 to 64 px
thick). Severity: low. It takes two panels on one edge changed in the same
editing, the later one at the start or end.

**Change: the usual place** (`src/PanelPlacement.h`, `.cpp`). An edge
panel, as the usual place counts it, now carries its saved length along the
edge and the corner it stands at, worked out by a new `edgeEnd(edge,
alignment, bar)`: Start is the first corner (left, or the top of a side
edge) and End the last, except that Plasma stands a panel it holds on a
side edge with its Start at the bottom (Plasma's own "right" there,
`shell_panelview.cpp` 579-617), so there Start is the last corner; a bar's
Start is the top. `edgeOffset` counts only the switched-on panels listed
before the panel on the same edge, screen and corner, by their length and 8
px each; a centred panel gets 8, as Plasma puts it in the middle whatever
its offset.

**Change: where the usual place is asked for**
(`src/panel/PanelWindowNativePlacement.cpp`, `PanelWindowSettings.cpp`,
`src/integration/PlasmaPanelEdit.h`). `usualNativePanelOffset` takes the
alignment the panel stands at: the placement's, Panel Studio's draft's (its
Offset range), or the one Plasma's editing left (the own Offset taken from
it), so the place is counted at that corner.

**Change: the take order** (`PanelWindowNativePlacement.cpp`,
`PanelWindowScreens.cpp`). The changes are taken in the order the panels
are listed, which is the order the usual place counts them in; entries of
panels no longer listed come last. A panel's change also waits while a
panel listed before it on its screen still has a change to be taken, open
or waiting itself (for Panel Studio's draft, a preset being tried or its
removal). When an editing's entry is dropped without being taken, the
taking runs again, so a later panel never waits for nothing.

**Change: the lifecycle smoke** (`tests/run-plasma-lifecycle.sh`). Its copy
of the rule, in jq, counts corners and lengths the same way; checked on
sample panels against the C++ rule.

The choices taken under the owner's night rule (13 December) are in the
plan (`take4-usual-place/plan.md`), each with its reason: the strict wait
(the lenient one, only while an earlier panel's editing is open, leaves the
fault in place when that panel's change waits for Panel Studio); only
panels at the same end count (the other end's lengths would push a panel
across the edge onto a panel standing there); an earlier panel's own Offset
is not counted, as before; a panel fitting its content counts by its saved
length (the length it shows belongs to the Fill, Fit content and Custom
piece); bars count at their own corner; own Offsets are not shifted to make
up for the new rule (no released version has them: they came with fault 30,
after 0.1.1-56); and the moves below.

**What moves after the update.** On 0.1.1-56 every panel Plasma holds is at
Offset 0. A panel set to a length at the start or end of an edge, with a
switched-on panel listed before it at the same end of the same edge and
screen, moves along by that panel's length less its thickness, off it,
never past the screen's end. A panel whose earlier panels on its edge all
stand at the other end or in the middle moves back toward its corner by
their thickness and 8 px each. Nothing else moves: the first panel on an
edge, centred panels, panels fitting their content (Plasma does not use
their offset), bars, and the default layout.

**Test first.** On the code before the fix with the new tests (9e3c2a4,
`t4-before`), `plasmaPanelsStandPastEarlierOnesAtTheirEnd` (new, 9 rows,
normal test run; the later panel held by a second Plasma panel of the
stand-in): 8 rows failed as they must, each asked for at the old 64 (8, the
first panel's 48 px thickness, and 8) where 316 or 8 is right, and Panel
Studio's Offset range was -64 to 436 where -316 to 184 is right; the guard
row (the earlier panel switched off: 8) passed.
`plasmaEditsOfTwoPanelsOnOneEdgeAreKept` (new, 2 rows, private bus;
Plasma's stand-in now holds two panels): both rows failed at their first
check, Plasma holding the second panel at 416, not the 400 it was dragged
to. The row where both editings end at once runs under a hash seed found to
list the later panel first (checked in the row), so it fails on the old
order every time.

**Variant.** The new usual place with the old take order (a variant of the
final code with only the take loop and the wait put back as they were,
`t4-variant`): both rows of `plasmaEditsOfTwoPanelsOnOneEdgeAreKept`
failed, Plasma holding the second panel at 440, not 400: its own Offset was
taken against the first panel's old length (300 px), and the panel then
placed past its new one (340 px). So the order is needed beside the new
usual place. The final file was put back and checked by its checksum and by
the checksum of git's diff of it.

**On the private desktop.** The new step
(`plasma_panels_at_one_end_stand_side_by_side`, the last of
`folder-interaction-smoke`): the bottom panel is set 500 px long at the
start of the bottom edge, and a new edge panel, added on a free edge as
Panel Studio adds one, is moved to the start of the bottom edge and set 400
px long; both have the plain look and stand at their usual place. Run on
the code before the fix (9e3c2a4 in the recheck clone, `smoke-before`), it
failed where it should, after 227 passing lines: Plasma held the new panel
108 px in (8, the bottom panel's 92 px thickness, and 8), its window over
the first panel's, which runs from 8 to 508. On the fix (`smoke-after`) it
passed: "the later one 516 px in, past the first one (500 px long from 8),
not over it".

**Updated with the fix** (they do not fail first): panel-registry-test's
`reservesAndOffsetsOnlySameScreenPanels` (lengths and corners, and 12
checks of `edgeEnd`, Plasma's own side-edge names among them); the adapter
test (its usual-place stand-in takes the alignment; the row "position, past
an earlier panel at that corner", and a new row "moved to the other corner,
past nothing there", which takes 142 where the record's alignment would
give 58); fault 30's capability test, whose bar now stands at the start of
the bottom edge, 76 px long, so the rows ending at the start keep their 92,
while the 10 centred rows' Plasma offset is now 8, not 92.

**Focused runs** on the fix (`t4-after1`, `t4-after2`): the build of Arch
Dock and the four test programs (122 s, the same five warnings as before,
all in the capability test); the new normal-run test, all 9 rows, with
`plasmaPanelsAreAskedForTheirOwnSpot`,
`studioOffersPlasmaPanelsTheirOwnOffset` and `barsFollowTheirRecords` (39
passed); on a private bus, `plasmaEditsOfTwoPanelsOnOneEdgeAreKept` and
`studioOffsetReachesPlasmaAtOnce` (10 passed); the adapter test's ten
Plasma checks (116 passed); panel-registry-test (91 passed) and
panel-placement-test (11 passed); then, through ctest, plasma-edit-test (92
passed in 1029 s), cover-hiding-test (7 passed) and
wide-screen-placement-test (5 passed).

**Complete suite** (`t4-suite`, serial, with ctest's verbose output): 159
of 161 passed in 4926 seconds. `path-travel-smoke` failed at its known
gate, as in the suites before. `runtime-ui-interaction-smoke` failed in the
same step as in section 13's suite, a step this change does not reach: a
free panel's place read back wrong right after the step had removed its
Plasma top panel. Run alone again on the same tree it passed, that step
included (`t4-runtime-again`, 92 seconds). It has now failed so in two
suites running, each time passing alone; it is listed for the owner, not
fixed here. The new step's own line in the suite's verbose log: "PASS: two
of Plasma's panels at the start of one edge, each set to a length, stand
side by side, the later one 516 px in, past the first one (500 px long from
8), not over it"; `folder-interaction-smoke` passed in 223 seconds and
`plasma-edit-test` in 1030.

**Pictures.** Taken by the new step before its checks, on the private
desktop, the code before the fix above the fix, under a red TEST VIEW
banner (in the evidence folder `take4-usual-place/`):
`p14-before-after-strip.png`, the bottom of the screen at full size, and
`p14-before-after-screens.png`, the whole screen. Before, the new panel's
dock is drawn over the first panel's and hides most of its icons; after,
the two docks stand side by side, the panels 8 px apart. The private
desktop's own full-width Plasma panel stands under both in every picture,
and the screen's middle holds other steps' fixtures.

**Review.** None now: the owner reviews the whole list once at the end (13
December).

**Files.** `src/PanelPlacement.h`, `src/PanelPlacement.cpp`,
`src/panel/PanelWindowNativePlacement.cpp`, `src/panel/PanelWindow.h`,
`src/panel/PanelWindowSettings.cpp`, `src/panel/PanelWindowScreens.cpp`,
`src/integration/PlasmaPanelEdit.h`, `tests/PanelWindowCapabilityTest.cpp`,
`tests/PanelRegistryTest.cpp`, `tests/PlasmaPanelAdapterTest.cpp`,
`tests/run-plasma-lifecycle.sh`, `tests/visibility-window.py`,
`CMakeLists.txt`, `docs/KNOWN_LIMITATIONS.md`, `docs/CURRENT_STATE.md`,
`docs/plasma-lifecycle.md`, `CHANGELOG.md`; this report.

## 15. Fill, Fit content and Custom

### Report 1

Three things the owner put together on 8 December, to be done right after
the two panels at one end of an edge (section 14):

**1. Panel Studio had no Fill.** Plasma gives a panel one of three lengths:
Fill, the whole side of its screen; Fit content, as long as what it holds;
Custom, a length of its own. Panel Studio's Size page had a Fit content
switch with the Width and Height, and Arch Dock asked Plasma for Fit
content or a set length, never for Fill (`PanelWindowNativePlacement.cpp`,
which wrote the switch alone). A record could hold the length mode Fill,
but nothing used it. The owner ruled that Panel Studio gets Plasma's three
choices, that Fill follows the whole edge, also after the screen changes,
and that the thickness stays changeable.

**2. Plasma's Fill was put back.** When Plasma's edit mode or the panel's
own Plasma settings chose Fill, Arch Dock took only "set to a length" and
"fit content" from the editing (`PlasmaPanelEdit.h`) and then wrote the
panel's own settings back over the Fill, as section 11 (fault 30) ruled it
until this piece.

**3. A length longer than the screen's side ran past the screen's end.**
Arch Dock held a length only to 48 to 4,096 px and wrote both of Plasma's
length limits as that length. Plasma lets the lower limit win (Plasma
6.8.4, `shell_panelview.cpp` 795-807): on the private desktop a centred
panel set to 2,000 px on a side 720 px high ran from 640 px before the
side's start to 640 px past its end, over the private desktop's own bottom
panel. Severity: medium. It takes a panel set longer than its screen's
side, as after a move to a smaller screen.

**Change: the length choice** (`src/model/PanelEdgeSize.h`,
`src/model/PanelSettingsSchema.cpp`, `src/PanelRegistry.cpp`). A panel's
record keeps its choice as its length mode, Fill, Fit content or Custom,
and its Fit content switch in step with it. A new `panelLengthChoice` reads
the choice from the two, the switch deciding fitting, so a record saved
before this piece has the choice its switch gives it, Fit content or
Custom, and nothing saved changes. The length mode is now Panel Studio's
Length list on the Size page; the switch is no longer shown. A change of
the choice has the edge panels placed again, as a change of the switch had.

**Change: Panel Studio** (`src/panel/PanelWindowSettings.cpp`,
`qml/runtime/SettingsPopup.qml`, `qml/runtime/SettingsEditorModel.js`,
`qml/ArchDock/Rendering/previews/LivePanelPreview.qml`). The Size page
shows Length with Plasma's own names, Fill, Fit content and Custom; the
length row (Width on a top or bottom edge, Height on a side edge) shows
only under Custom, the thickness row always. Fill is offered only while no
other switched-on panel or bar stands on that edge of that screen (a panel
that fills its edge already keeps it), and Edge no longer offers an edge
another switched-on panel fills (the panel's own edge stays). Under Fill,
Offset and Alignment are hidden and the icons stand in the middle. A length
set by hand ends Fill, as it ended Fit content. Another length choice sets
the switch, and the switch set alone, as older callers set it, sets the
choice. The length row goes up to the screen's side along the edge, never
below the length the panel already has, within the 48 to 4,096 px a length
can be. The preview draws a filling panel as long as its screen's side, and
one set longer than the side as long as the side.

**Change: what Plasma is asked for**
(`src/panel/PanelWindowNativePlacement.cpp`, `src/panel/PanelWindow.h`).
Plasma is asked for the panel's choice, Fill, Fit content or Custom. The
panel's own length is held to its screen's side along the edge before it is
written; the saved length stays, for a larger screen. Under Fill, Plasma's
two length limits are the panel's own length, held so too: Plasma does not
use them while the panel fills, and shows that length when Custom is chosen
in Plasma. A centred panel set to a length gets Arch Dock's usual offset of
8 px held to the room it has on either side, so a panel as long as its side
stands at its corner. What Arch Dock asked, which the passes after a screen
change compare with, carries the choice.

**Change: Plasma's edits** (`src/integration/PlasmaPanelEdit.h`,
`PanelWindowNativePlacement.cpp`). An editing that chose Fill becomes the
panel's Fill, which keeps its own length; Fill to Custom takes Custom and
the length Plasma shows; Fill to Fit content takes Fit content. A panel
saved longer than its side is compared with what Plasma shows at its held
length, so holding it to the side is not read as a length set in Plasma. A
change of the choice alone counts as a change of how long the panel is.

**Change: the smoke's time** (`CMakeLists.txt`,
`tests/run-rendering-import-smoke.sh`). `folder-interaction-smoke` gets 600
seconds in place of 480, and its inner session 420 in place of 300, for the
new step.

**The owner's choices** (14 December), all four the recommended ones: Fill
offered only while no other switched-on panel stands on that edge; under
Fill the icons in the middle and Alignment hidden; a length held to the
side keeps the saved length; the two Fit content notes left by section 14
go to the next piece, Panel grows. **Choices taken**, each with its reason
in the plan (`fill-fit-custom/plan.md`): the choice kept as the length mode
with the switch in step; old records read as before; a length set by hand
ends Fill; under Fill the panel's own length written as Plasma's two
limits; Arch Dock's bars get the same three choices (their host already
draws a bar set to Fill along its whole free edge).

**Written limits** (`docs/KNOWN_LIMITATIONS.md`). Only Arch Dock's own
panels and bars are counted for Fill: a panel of Plasma's own or of another
dock on that edge is not. Plasma's own edit mode can still put a second
panel on an edge one fills, or set Fill on a panel that shares its edge;
Arch Dock then follows Plasma. Switching on a panel on an edge another
fills is not refused. A screen side longer than 4,096 px, the most a length
can be, is run whole only by Fill. A centred panel set to a length stands 8
px to one side of the middle: Plasma moves a centred panel of a length of
its own by the offset, and Arch Dock's usual offset is 8 (less where 8 px
would take the panel past its screen's end).
Since section 28 the most is 16,384 px.

**What moves after the update.** Nothing saved changes its length or place:
Fit content and Custom read as before. A panel set longer than its screen's
side is now exactly as long as the side, from one end to the other; its
saved length stays. A Fill chosen in Plasma now stays.

**Test first.** On the code before the fix with the new tests (2f91dff,
`p15-before2`, normal test run), 22 rows failed as they must: 14 of the 16
rows of the new `studioOffersPlasmasThreeLengths` (no Length list, the Fit
content switch shown, Offset and Alignment shown under Fill, the edge
another panel fills offered, the length row going to 4,096 px), 4 of the 7
of `plasmaPanelsAreAskedToFillOrToEndAtTheirSide` (Fill asked as Custom 600
px at 8, and 1,000 px asked on an 800 px side) and 4 of the 8 of
`lengthChoiceAndFitContentAgree` (the choice and the Fit content switch
saying different things, a length set by hand leaving Fill); their 9 guard
rows passed. The adapter's `takesThePlaceAndLengthPlasmaShows`: its 5 new
and changed rows failed, Plasma's Fill dropped. On a private bus
(`p15-before`), `plasmaEditsKeepTheSpotAndLength` rows 3, 77, 78, 80, 81
and 82 failed (Plasma's Fill put back, Panel Studio's Fill asked as Custom
600 px, 1,000 px asked on the 800 px side), and
`plasmaEditsOfAPanelAreKept` failed at its new Fill part; row 79, Fit
content after Fill, which the old code already took, passed as a guard. The
QML tests `live-panel-preview-test` (the filling panel drawn 720 px long,
not the screen's 1,600) and `settings-editor-model-test` (no screen size
for the preview) failed.

**A test row fixed on the way.** On the fix,
`studioOffersPlasmasThreeLengths` failed at first in one row, "the edge
another switched-on panel fills", which saw all four edges. The cause was
the row: the registry's default top panel fits its content, so its Fill
alone read as Fit content (the switch decides). Real records never hold
that pair, since Panel Studio and Plasma's take write the switch off with
Fill. The row and its guard row now set the switch off; the corrected row
still fails on 2f91dff, which offered all four edges.

**On the private desktop.** The new step
(`fill_and_a_longer_length_end_at_the_screens_end`, in
`folder-interaction-smoke` after section 13's length step) gives the bottom
panel the plain look and Panel Studio's Fill (the panel stands on the right
edge at that point of the smoke, a side 720 px high), makes it 16 px
thicker, then sets Custom with a height of 2,000 px, checking Plasma's
panel window each time and again past Arch Dock's passes, five checks. On
the code before the fix (2f91dff in the recheck clone, `smoke-before`) it
failed where it should, all five checks: Plasma held the panel at its own
600 px, from 60, while its record said Fill; and the 2,000 px ran past both
ends of the side. The Plasma-edits step of section 11 now expects Plasma's
Fill kept, then Fit content; on the code before the fix, with the new step
left out of the smoke (`smoke-before-plasma-fill`), that step failed at its
Fill: Arch Dock put Plasma's Fill back to Fit content, limits 48 and 4,096.
On the fix the smoke ran three times (`smoke-after`, `smoke-after2`,
`smoke-after3`). The new step passed in all three: Plasma's panel along the
whole 720 px side, from 0 to 720, also 16 px thicker and past Arch Dock's
passes, and with a height of 2,000 px within the screen, from 0 to 720, the
record keeping its 2,000 px. The Plasma-edits step passed in all three with
Plasma's Fill kept along the edge. The first run failed once in section
14's last step, the two panels at one end of an edge: Arch Dock's journal
shows both panels placed as they should be, the later one 516 px in and 400
px long, as in section 14's own runs, but the check did not find the new
panel's window within its 30 seconds (its dock reported no window of
Plasma's matching it). The second and third runs passed that step, as
section 14's own runs and complete suite did; the step now prints KWin's
panel windows when it fails, so a next failure tells a missed window from a
panel standing elsewhere.

**Panel Studio's truth matrix** (`studioTruthMatrix`, 25 rows passed) with
its evidence written (`truth-matrix-evidence/`): on the bottom and left
edge panels the Length list is shown on the Size page and reaches Plasma's
placement, changed from Custom to Fill; the Fit content switch is among the
settings no longer shown; free panels have no Length.

**Focused runs** on the fix (`p15-after1`, `p15-after2`): the build of Arch
Dock and the test programs (the same five warnings as before, all in the
capability test); the three new normal-run tests with
`plasmaPanelsAreAskedForTheirOwnSpot`,
`studioOffersPlasmaPanelsTheirOwnOffset`, `barsFollowTheirRecords` and
`edgeMovesKeepThicknessAndLength` (61 passed, then the fixed row's test 16
of 16); the whole adapter test (157 passed); on a private bus,
`plasmaEditsKeepTheSpotAndLength` with its new rows,
`plasmaEditsArchDockDoesNotTakeArePutBack`, `plasmaEditsOfAPanelAreKept`
and `studioOffsetReachesPlasmaAtOnce` (92 passed in 895 seconds), then the
other Plasma-edit tests (8 passed); the wide screen's test (5 passed); and
through ctest the bar layout, bar record, settings schema, registry,
placement, live preview, rendering module, preview contract and settings
editor model tests (9 passed).

**Complete suite** (`p15-suite`, serial, with ctest's verbose output): 159
of 161 passed in 5317 seconds. The two failures are those of sections 13
and 14, at the same place with the same answer. `path-travel-smoke` failed
at its known gate, as in the suites before. `runtime-ui-interaction-smoke`
failed in its last step, which puts a free panel back right after removing
its Plasma top panel: when Arch Dock read the free panel back, Plasma's
desktop held it 736 by 624 px at 80, 0, not 734 by 734 at 72, 62 as asked.
Run alone again on the same tree it failed the same way
(`p15-runtime-again`), and so it did alone on the code before this piece
(`p15-runtime-oldcode`, 2f91dff in the recheck clone), with the same
numbers to the pixel. In that run and in the one on the fix Arch Dock asked
Plasma for the bottom panel's place 14 times, every request alike: bottom,
centred, 720 px long, offset 8, 76 px thick. So the failure is not this
piece's: after sections 13 and 14 the step passed alone, today it fails
alone with this piece and without it. It is listed for the owner, not fixed
here. The new step's own line in the suite's verbose log: "PASS: Panel
Studio's Fill: Plasma's panel along the whole 720 px right edge [0, 720],
made thicker too; a height of 2000 px: Plasma's panel within the screen [0,
720], the panel keeping its 2000 px"; section 14's step passed, "the later
one 516 px in, past the first one (500 px long from 8), not over it";
`folder-interaction-smoke` passed in 249 seconds and `plasma-edit-test` in
1098.

**Pictures.** `fill-fit-custom/p15-studio-before-after.png`: Panel Studio's
bottom panel in the offscreen test, the code before the fix on the left,
the fix on the right. Before, the Size page has the Fit content switch with
Width and Height, asking for Fill changes nothing on it, and General still
shows Alignment; after, Size has Length with Fill, Fit content and Custom,
under Fill only the thickness row stays, and General has no Alignment.
`fill-fit-custom/p15-smoke-before-after.png`: the private desktop's right
edge, in pairs of before and after. Panel Studio's Fill: before, the panel
stays 600 px long in the middle; after, it runs the whole side. A height of
2,000 px: before, the panel runs past both ends of the screen, no end of it
shown; after, it is a whole panel within the screen. Plasma's Fill: before,
Arch Dock puts it back to a short panel fitting its content; after, it
stays, along the edge above the desktop's own panel. Both sheets carry the
red TEST VIEW banner and show the plain look.

**Found on the way: a filling panel over another panel's corner.** Under
Panel Studio's Fill the right panel ran the whole 720 px side, over the
right end of the private desktop's own bottom panel, the end of its clock
under it (the smoke sheet's Studio Fill after); under Plasma's own Fill,
right after Plasma's edit mode, it stopped above that panel at 680 px,
leaving it its 40 px. The right panel was Always visible both times
(measured in `smoke-after3` and in the complete suite: Plasma's hiding 0;
KWin's windows 108 by 720 and 124 by 680 beside the bottom panel's 1280 by
56). Arch Dock asks Plasma for Fill alone. KWin lays a side panel held at
both ends over the room the panels keeping room leave it, or over the whole
side when it keeps none (KWin 6.8, `src/layershellv1integration.cpp`), and
Plasma decides whether a panel keeps room, Always visible and the thickest
such panel on its edge, only when that panel's own hiding changes, its edit
mode opens or closes, or its floating changes; not when another panel
leaves its edge or a panel's thickness changes (Plasma 6.8,
`shell/panelview.cpp` `updateExclusiveZone` and `setThickness`,
`shell/shellcorona.cpp` `shouldPanelReserveSpace`). The complete suite
measured which panel kept no room, as the room KWin leaves maximized
windows: under Panel Studio's Fill 1,188 by 720 px from the screen's top
left corner, so the right panel kept its 92 px and the desktop's own bottom
panel none; under Plasma's Fill, its edit mode closed, 1,172 by 680, the
bottom panel keeping its 40 px and the right panel its 108. Outside edit
mode only an Always visible panel keeps room, so the bottom panel is Always
visible too. By Plasma's code such a panel keeps none when Plasma last
decided its room while another Always visible panel at least as thick stood
on its edge, as Arch Dock's panel did earlier in the smoke; that moment was
not measured. Plasma's rule does not depend on this piece; on the code
before it, Panel Studio's Fill left the panel 600 px long in the middle of
its side, short of the corner. Not changed here: it goes to the owner.

**Review.** None now: the owner reviews the whole list once at the end (13
December).

**Files.** `src/model/PanelEdgeSize.h`,
`src/model/PanelSettingsSchema.cpp`, `src/PanelRegistry.cpp`,
`src/integration/PlasmaPanelEdit.h`, `src/panel/PanelWindow.h`,
`src/panel/PanelWindowNativePlacement.cpp`,
`src/panel/PanelWindowSettings.cpp`, `qml/runtime/SettingsPopup.qml`,
`qml/runtime/SettingsEditorModel.js`,
`qml/ArchDock/Rendering/previews/LivePanelPreview.qml`,
`tests/PanelWindowCapabilityTest.cpp`, `tests/PlasmaPanelAdapterTest.cpp`,
`tests/tst_LivePanelPreview.qml`, `tests/tst_SettingsEditorModel.qml`,
`tests/visibility-window.py`, `tests/run-rendering-import-smoke.sh`,
`tests/data/studio-truth-matrix.json`, `CMakeLists.txt`,
`docs/KNOWN_LIMITATIONS.md`, `docs/CURRENT_STATE.md`,
`docs/plasma-lifecycle.md`, `CHANGELOG.md`; this report.

## 16. A panel set to a length grows with its icons

### Report 1

The owner's rulings of 7 and 14 December: an edge panel set to a length
grows with its icons, the length set being its shortest; its icons are drawn
smaller only when the whole edge is too short, and nothing is cut off. With
it go the two notes on Fit content that section 14 left.

**1. A panel stayed at its set length whatever it held.** Arch Dock wrote
the length set for a panel as both of Plasma's length limits, so Plasma could
not make the panel longer (`PanelWindowNativePlacement.cpp`). Its row was
drawn smaller to fit, down to 16 px places, and cut past that; a skin's or a
baked theme's artwork kept its own length and hung out of the panel; and the
icons were drawn at their full size on places made smaller, so they
overlapped. Severity: medium. It takes more icons than the length set holds.

**2. A panel after one that fits its content stood over it.** The usual
place counted the length saved for the earlier panel, not the one it shows.
Severity: medium.

**3. Fit content could put a panel over another.** Plasma stands a panel that
fits its content at its corner whatever its offset, and Panel Studio offered
it there too. Severity: low.

**Change: the edge's plan** (`src/PanelPlacement.h`, `.cpp`). One function,
`planEdge`, works out where the switched-on panels of an edge stand and how
far each may grow, from the panels in their listed order and the other panel
windows KWin shows across that edge. A panel gets its set length as Plasma's
shorter limit and the free room ahead of it as the longer one, 8 px clear of
the screen's end and of the next panel. Where its icons need more, it moves
itself back into the free room behind it; a centred panel that is blocked
leaves the middle. The other panels stay. A panel set longer than its free
room stands over what is in its way, as little as it can.

**Change: what Plasma is asked for** (`PanelWindowNativePlacement.cpp`,
`PanelWindow.h`, `PanelWindow.cpp`, `PlasmaPanelAdapter.cpp`). The longer
limit is written before the shorter one, and Plasma's own length is no longer
written, as it follows the panel's content. The edge is planned again when a
dock reports another length or KWin's panel windows change, and only the
panels that differ are written. The usual place counts the length an earlier
panel shows.

**Change: Plasma's edit mode** (`PlasmaPanelEdit.h`). Only the
shortest-length handle sets the panel's length; the longest one is put back
to the room, and a move to another edge keeps the length set.

**Change: the dock** (`plasma-dock-widget/contents/ui/main.qml`,
`DockWindowPolicy.js`, `PanelScene.qml`, `LayoutEngine.js`). The dock asks
Plasma for its whole look at full size, its skin's or baked platform's ends
included, whatever the panel's length is. Where the panel cannot be that
long, the whole look is drawn smaller until it fits, below 16 px too, and the
icons, their stands' room and their hops with it. A panel that fits its
content does the same past its whole edge. While Plasma makes the panel
longer for an added icon the row keeps its size and its place (without this
it was drawn at 87% for about 240 ms at each added icon); only a panel still
too short after 400 ms has its row drawn smaller.

**Change: Panel Studio** (`PanelWindowSettings.cpp`, `SettingsPopup.qml`,
`LivePanelPreview.qml`). Fit content is offered only where no panel stands
before the panel at its corner, and a panel that fits its content is offered
no such edge or corner. Custom's description says the panel is at least as
long as set. The preview grows as the panel does, up to its screen's side.

**Change: a preset's trial** (`PanelWindowPresets.cpp`). Putting a panel back
after a trial no longer writes and compares Plasma's own length, which on a
grown panel follows its content.

**Change: at most 20 icons on an edge panel** (the owner's ruling of 22
December, on a picture of 30 icons drawn small: "Make max 20 icon Limit,
excluding the widgets"). Edge panels that share their launchers hold 20 of
them together, an Empty edge panel 20 of its own; a drop or a pin that would
pass that is refused whole, and the panel says why. Widgets do not count.
Neither does an open application that is not pinned: it still shows, so its
window can be reached. A panel that already holds more keeps them
(`PanelIconCapacity`, `DockModel`, `PanelWindowEntries.cpp`,
`PanelContentTransaction.cpp`, `main.qml`).

**Found on the way: a panel in front of another on the same edge.** The plan
counted every window KWin shows across the edge as in the way, one lying
nearer the edge or further in than the panel too, so a full-width Plasma
panel on the same edge kept a centred Arch Dock panel from growing at all.
Only a window that reaches the depth the panel itself stands at is in its way
now.

**Found on the way: the later of two panels on one edge could hang off it.**
Of two Always visible panels on one edge the later one sometimes stood 76 to
92 px away from the edge, past the first one's room, and stayed there. Plasma
lets only the thickest panel of an edge keep room, and asks a panel about it
only after that panel itself moved: when the arriving panel gets the room, the
first one is not asked to give it up. It was seen by chance with panels of one
thickness; by Plasma's own code it is certain when the later one is thicker
(read there, not measured on the code before the fix). Severity: medium. Arch
Dock now sees that KWin shows a panel away from the edge Plasma holds it at,
and after 0.7 s makes Plasma decide again for the Arch Dock panels on that
edge.

**The owner's answers** (14 December): with a flexible spacer the panel runs
to the end of its room; only the shortest-length handle sets the length; a
grown panel moves itself back into free room and the others stay; the gaps
are 8 px.

**A correction to section 15.** It said a centred panel set to a length
stands 8 px to one side of the middle. That was read in Plasma's code and not
measured. KWin stands a centred panel in the very middle (measured on the
private desktop: 448 px long at 416, and 1,096 px at 92, on a side of 1,280);
only Plasma's own reckoning for popups and for what a dodging panel gives way
to is 8 px off. `KNOWN_LIMITATIONS.md` and `CURRENT_STATE.md` are put right.

**Written limits** (`docs/KNOWN_LIMITATIONS.md`): a preset, a profile, a
script and Plasma's own edit mode can still put a panel that fits its content
over another one; many open applications beside 20 pinned icons can still make them small; the
ruler's position handle cannot pull a growing panel from one end into the
middle (the Alignment menu can); Panel Studio's preview does not know the
other panels on the edge; no panel grows past 4,096 px.

**What moves after the update.** A panel set shorter than its icons need
becomes longer. A panel after one that fits its content or has grown moves
along, past it. A panel that Plasma left standing over another at its corner
stands past it, keeping its own Offset. A centred panel too long for the free
room on both sides leaves the middle. Nothing saved changes.

**Test first.** On the code before the fix (2aab6e6) the private desktop's
new step fails in five of its six checks: the panel set to 120 px stays 120 px
long with six icons more, its icons drawn over each other, and with thirty;
a panel after one that fits its content is drawn over it. The preset trial
test, the planner's rows for a panel in front of another (3 of 4), the
preview, scene, baked platform and layout tests of the fit failed there or on
the state before their part was written (`oldcode/`). The hanging later panel
was caught by the side-by-side step of section 14, which stopped with KWin's
windows printed: the later panel at y 520 where Plasma held it at 612.

**Verified.** The new step on the private desktop passes: a panel set to
120 px grows for six icons and for twenty and draws every icon inside it, one
icon more is refused with a notice, a panel at the end of a side edge moves
itself back into free room, and a later panel at a corner stands past the
earlier one. The planner's, the adapter's, the preset trial's and the dock's
own tests pass with it, and so does the whole test run named in section 17.
Panels of a length were also grown and shrunk over restarts of Plasma and of
Arch Dock: a panel that a
hull had made 149 px thick stood at 149 px after each, and at its usual 76 px
once the hull was gone. With twenty icons all are drawn whole, and one more is
refused.

**Pictures.** `panel-grows/p16-before-after.png`, the top edge of the
private desktop, the code before the fix on the left, under a red TEST VIEW
banner: a panel set to 120 px with six icons added; thirty icons before, and
the twenty it takes now; and a second panel at the corner of one that fits
its content. The screen is 1,280 px wide, so twenty icons are drawn at 0.84
of their size there; a 1,920 px one has room for them at full size at the
usual icon sizes.

Sections 17 to 31 were written and tested together, on 22 and 23 December.
Another program ran on the owner's PC in those days and was not to be
disturbed, so the builds and the tests ran in cloud machines, with KWin and
Plasma on a private desktop drawn by software. On the finished code 163 of
166
tests passed: all 133 that need no desktop, the 252 checks of Panel Studio
and
the panels, and 29 of the 32 on a private desktop. What the other three are
is
said at the end of section 31.

## 17. No Arch Dock panel on an edge where Plasma's own panel stands

### Report 1

The owner's ruling of 22 December: "If there's plasma panel, it shouldn't
be
possible to put Arch Dock panel on same edge at all, problem solved."

**What was wrong.** Arch Dock counted only its own panels on an edge, so
its
panel and Plasma's could be put on one edge and lie over each other.

**What changed.** A switched-on panel is refused an edge of a screen where
it
does not stand already and where a Plasma panel without Arch Dock's mark
stands. It is asked before anything changes, for every way there: adding a
panel or bar, Panel Studio, a script, a move in Plasma's edit mode,
switching
on, making a panel a bar, a preset's trial and a profile. Panel Studio's
Edge
no longer offers such an edge, and Panel Studio and Profiles say why. A
preset
made for such an edge leaves a panel where it is and puts a new one on the
opposite edge. A panel that shared an edge before the update stays, and
where
Plasma does not answer nothing is refused.

**Verified.** New tests: every way to an edge with Plasma's panel is
refused with the reason, nothing changed, and Studio's list leaves the edge
out. On the private desktop Plasma's own panel is moved to the top edge: no
panel is added there and none moves there; a profile with a panel for such
an edge is refused, and applied once Plasma's panel is gone.

## 18. A panel switched off or removed is gone from Plasma (fault 27)

### Report 1

The owner's ruling of 7 December: "If I remove panel / switch off, it
should
be removed not mearly hidden."

**What was wrong.** A switched-off Bottom, Top or Side panel was only
hidden.
Plasma cannot hide a panel for good, so it slid in at its edge when the
pointer came there, and it counted as standing there. Severity: medium.

**What changed.** Such a panel loses its Plasma panel at once, with the
widgets in it, and gives its edge back. Arch Dock keeps its settings and
makes
it again when it is switched on or its edge is picked on the new-panel
page.
Where Plasma does not remove it, it is hidden as before, and Arch Dock
tries
again. A new Plasma panel is put on its own edge by the script that makes
it,
so it is never seen on another one first.

**What happens once at the update.** Panels already switched off are
removed
from Plasma the first time Arch Dock starts.

**Verified.** New tests, which fail on the code before: the panel's own
Plasma panel is gone, its edge free, its settings kept, and it stands there
again when switched on; a removal Plasma does not carry out hides the panel
and is tried again. On the private desktop the same with a real Plasma,
also over restarts of Plasma and of Arch Dock (gone after both, nothing
slides in when the pointer is pushed at that edge, and as thick as before
when switched on again).

## 19. A panel's Visibility can be changed whatever the windows do

### Report 1

Found while testing fault 26. Going from Hide for maximized windows to
Always
visible, or back, was refused and rolled back while the windows had the
panel
shown anyway. What Arch Dock remembered of Plasma's panel held whether it
hides, not the mode it hides for, so a new mode with the same hiding looked
like no change. The mode is remembered now.

**Verified.** New test with the windows' four states and both directions.

## 20. Panel Studio offers nothing that cannot act

### Report 1

Of the items the owner had fixed on 7 December ("fix all found items").
"Make
it an Arch Dock bar" on General did nothing unless Plasma was cutting the
panel's look; it acts on every edge panel Plasma holds and shows now.
Folder
item stands were offered on a panel of running applications, which opens no
folders, their View angle on a 3D panel, which stands them at the panel's
own
angle, and the relief of their picture, which is not drawn: none of these
is
offered now.

**Verified.** New tests for each of the three offers and for the bar
button.

## 21. A preset leaves a panel on its edge, and bars can try presets

### Report 1

**What was wrong.** A preset holds the edge it was made for, mostly the
bottom, and took the panel there. On one of Arch Dock's own bars a preset
could not be tried at all: the trial asked for the bar's mark in Plasma,
where
a bar has none.

**What changed.** A preset gives an edge panel its look, thickness and
length
on the edge the panel has; only a new panel goes to the preset's own edge.
A
bar tries presets as a Plasma panel does: shown at once, put back on
Cancel,
kept on Apply.

**Verified.** New tests: a preset made for the bottom tried on a panel at
the left leaves it there, on trial, on Cancel and on Apply; a bar tries,
puts back and keeps a preset.

## 22. Glow: reach, the screen's edge, and where it is offered

### Report 1

- A 3D holographic panel's glow reaches as far as its own Glow reach says.
  That setting did nothing before, so at its usual 75 % the glow now
reaches
  further than it did.
- A bar standing off the screen's edge keeps its glow on that side: its
window
  covers as much of the gap as the glow shines into, and clicks pass
through
  there.
- Panels > Glow is offered only where the panel is drawn with it: not on a
  holographic panel, on a free panel's segments, or on a look or 3D texture
  that takes no glow.

**Verified.** New tests for the reach, the bar's window over its gap with
clicks passing through, and where the setting is offered. The 3D glow
itself can be judged only with a graphics card. Measured on the owner's, as
lit pixels on the desktop round the panel without and with glow: the
holographic panel 1,604 and 6,042, a decorated one 822 and 2,441, stands
415 and 14,566, stands on a holographic panel 344 and 11,556.

## 23. Icons on a decoration stand bare until a tile is picked

### Report 1

The owner's pick of 7 December, for free panels too. Since every icon with
tiles stands in one, the panel's own tile, or a 3D panel's bubble, was
drawn
under icons on a decoration as well. An icon on a decoration now has no
tile
unless one is picked for it: a custom tile, an icon style with a tile of
its
own, a texture or thickness on a flat panel, or the icon's own switch. A
tile
shape alone picks none, as presets set one. Panel Studio hides the settings
of
a tile that is not drawn and says so on Tile appearance.

**Verified.** The owner approved the icons standing bare on the whole flat
hull by picture on 23 December. New tests for free and edge panels, flat
and 3D, and for what Panel Studio shows.

## 24. A side panel's dock keeps its place beside a bottom panel

### Report 1

The 28 px jump noted in section 11. Beside a bottom panel, a side panel's
dock
moved along its panel each time it went between the panel's window and the
see-through window over it. KWin centres a side panel in the room the other
edges' panels leave, and Qt is not told. The see-through window now lays
the
dock where KWin shows the panel.

**Verified.** The private desktop's test of a side panel beside a bottom
panel measures the icons in both windows: no jump now.

## 25. A flat edge panel is thick enough for its decoration

### Report 1

The owner's ruling of 7 December: the panel grows, the icons keep their
size.

**What was wrong.** A decoration that rises past the band its icons stand
on
(the Raptor Hull's launcher seat, arches, spires, a crown) was squeezed
into
the panel's thickness: at the usual settings the hull was drawn at about a
third of its designed width.

**What changed.** The band is as wide as the thickness set, and what rises
past
it is added to the panel, up to half the screen. With the Raptor Hull a
panel
of 76 px becomes about 148 px. A thickness dragged in Plasma's edit mode is
read as the one set. Panel Studio's preview shows the same. Arch Dock's own
bars are unchanged.

**Verified.** The owner approved the whole flat hull by picture on 23
December, with and without stands (evidence/EDGE-FIX/hull-approved-23dec/).
New tests for the thickness asked of Plasma, for each kind of tall
decoration, for one that asks for nothing, and for Plasma's edit mode; they
fail on the code before.

## 26. A 3D edge panel holds its decoration at full size

### Report 1

The owner's ruling of 2 December (the full-size hull, not the squeezed
one).
In 3D the decoration kept its size, but nothing measured it, so its ends
and
whatever rose past the panel were cut off, and on a top panel and one of
the
side panels its tall parts faced the screen's edge. The panel now asks for
the
thickness and the room at its ends that the decoration needs, and the tall
side faces into the screen on every edge. Even a plain band makes a 3D
panel
about 11 px thicker.

**Verified.** New tests: every 3D decoration on every edge is drawn whole,
measured on the picture, and faces into the screen. On the owner's graphics
card the tests of this pass, and before and after pictures were taken of
the Raptor Hull on three edges: whole, where its lens and its ends were cut
off before (evidence/EDGE-FIX/panel-grows/for-owner-23dec/). They also show
a fault older than this work: in 3D eleven decorations miss some round
parts, as the hull's arms, which are three loose bits on each side. A fix
was tried and pictured; it waits for the owner's word.

## 27. A frame theme is as thick as its panel

### Report 1

**What was wrong.** A theme that frames the row was sized by the room icons
grow and hop in, so it came out two to three times as thick as the panel:
its
rims were cut off and its ends stretched far past the icons.

**What changed.** On a top or bottom panel the frame is as thick as the
panel,
with the row centred inside it. The icons keep their size, so the panel
grows
for the frame as it does for a decoration: a panel of 76 px with icons of
52 px
becomes about 125 px. The live icons are told how small their places are
inside a frame; on Arch Dock's own bars they were drawn at full size over
smaller places.

Found by the tests afterwards: a panel looked over before its dock had told
how thick the new theme needs it stayed as thick as it was, also when the
theme then needed less (a theme tried on a thicker panel). It is now placed
again once the dock has told.

**Verified.** New tests for the frame's thickness, the row inside it, the
preview and a theme tried and taken back; they fail on the code before.

## 28. Very wide screens

### Report 1

The owner's choice of 8 December: its own piece. One bound of 4,096 px held
every size and the Offset, so on a wider screen an edge panel could not be
set
longer, grow longer with its icons, or stand further along. The length and
Offset now reach as far as the screen does, up to 16,384 px. What is asked
of
Plasma on smaller screens stays the same.

**Verified.** New tests on a made-up screen 7,680 px wide; on narrower
screens every value asked of Plasma is the one asked before.

## 29. A free panel follows its size again after a moment without room

### Report 1

**What was wrong.** Found by the preset test. Plasma's desktop makes a
widget
larger as it asks for more, but only one it holds a place for. A free panel
that asked for more than the desktop had free, when just made or while a
preset was tried on it, was left at the size it had, and Plasma followed it
no
more, also when it then asked for less.

**What changed.** Shortly after its size changes such a panel asks Plasma
to
place it again, as Plasma does itself for the widgets it holds. A panel
Plasma
holds, one that is large enough, and one being moved in Plasma's edit mode
are
left alone.

**Verified.** New tests for the size asked again, and for the three cases
left alone. The preset test on the private desktop, which found it, passes.

## 30. Plasma no longer crashes when a panel with stands is removed

### Report 1

**What was wrong.** Found by the tests. When a panel with stands, holograms
or
growing icons was switched off, Plasma sometimes crashed and started again.
The
dock of such a panel is drawn in a clear window over the panel, and that
window
was hidden in the very moment Plasma was still taking the panel apart. The
half-gone panel noticed that and let go of the same memory twice (Plasma
6.8.4). Removing the panel with Plasma's own menu took the same way.

**What changed.** The clear window is now hidden a moment later, when
Plasma is
done with the panel.

**Verified.** The crash's memory picture names the window and the panel.
The
old code crashed on the private desktop; with the change none of 8 runs
did.
In the whole run on the finished code, 6 more runs of the longest desktop
test, Plasma did not crash either.

## 31. The river shows on a theme's own platform with every graphics driver

### Report 1

**What was wrong.** Found by the tests. On a 3D panel whose platform comes
from
a theme file, the river could be drawn as plain sky, without its bed and
the
icons' mirror images. It depends on the graphics driver: seen with software
drawing, not on the owner's graphics card.

**What changed.** The water on such a platform is calculated without the
piece
of data the theme file does not have. Arch Dock's own shapes are unchanged.

**Verified.** The two checks of the mirror images, which found it, pass
with software drawing with both theme platforms. On the owner's graphics
card the river's pixels were checked with both, at every quality, and pass.

**The three tests that did not pass.** The run through folders and panels
on a private desktop stopped in 3 of 6 runs, each time at another step. Two
of those steps did not wait long enough and now do. The third is Plasma's
own: about one time in ten it keeps the room of a panel that hides, because
it sends the change to KWin without finishing it, until the pointer comes
back. The test no longer takes that for Arch Dock's fault. The run along
the panels' paths measured the Star against its old notches; the test was
wrong. The two glow checks failed only with software drawing: light round a
clear picture turned into white clouds. That was a real fault on some
graphics drivers and is described in LOOKS-AND-LIGHT-2026-12.md. The result
of the last full run, on the finished program, is in BUG-SCAN-2026-12.md.
