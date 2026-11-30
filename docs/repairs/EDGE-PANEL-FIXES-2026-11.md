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
