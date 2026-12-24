# Profile and Panel Studio fixes (December 2026)

On 1 December the owner reported four faults with profiles, to be done after
the 45 edge-panel faults. Two small Panel Studio faults found on the way are
below them. The faults were traced in the code and the program's own log of 1
December; the owner's profiles and panels were never touched.

## 1. The Profiles page acted on another profile than the one it showed

"I saved the current look as a new profile and named it. When I clicked it, it
disappeared and an old profile showed instead." And: "I made a new free panel
and applied the old profile, and it was the new one under the old one's name."

**What was wrong.** After every action the page reads its list of profiles
again, and the box at the top then went back to the first profile by name,
while Apply, Save, Rename and Delete still acted on the one chosen before. So
a profile was applied, or saved over, under another one's name. A new profile
was not chosen either.

**What changed.** The box always shows the profile the buttons act on, and a
profile just made, duplicated or imported is the one chosen.

## 2. Applying a profile gave an error after its panel was removed

**What was wrong.** Two things. Arch Dock made the free panel again and then
demanded the standard size a new widget starts with, though the panel had
already grown to hold its icons. And a panel just removed from the desktop
still counted as standing there until Plasma had deleted it for good.

**What changed.** A free panel is only moved, and keeps the size it grows to.
A panel being removed counts as gone for saving and applying a profile, and a
profile that holds it makes it again.

## 3. A removed panel came back after Arch Dock restarted

**What was wrong.** A panel removed in Plasma can be brought back with Undo
for a while, so Arch Dock waits until Plasma has deleted it for good. It kept
that wait in memory only. Stopped in that time, it took the panel for one
Plasma had lost, and put it back.

**What changed.** The wait is written down and taken up again at the next
start. When Plasma itself restarts in that time, the panel is put back as
before, because Plasma can really lose panels then.

## 4. The warning in the log when Panel Studio opens

The panel's name in Panel Studio read the draft before the chosen panel, which
made Qt report a loop each time the window opened. The order is right now.

## 5. Alignment on a left or right edge

The owner's ruling of 8 December: only the words change. Panel Studio said
Start and End there, and for a panel Plasma holds the start of a side edge is
its bottom, so End put the panel at the top. It says Top and Bottom now, as
Plasma's own panel settings do. Nothing moves.

## 6. A change undone in Panel Studio left the panel on Studio's draft

A panel that had never been given some of the newer look settings went on
being drawn from Panel Studio's draft after its changes were undone, until
Studio was closed. It looked the same. Now the desktop draws the saved panel
again.

## Noted, not changed

- The number of free panels a profile says it will make can be out of date.
- Two profiles can have the same name.
- Some error messages of profiles are still worded for programmers.

## Verified

New tests cover each fault. On the code before the fixes they fail the way the
owner described: the box shows another profile after an action (1), the free
panel is made again at the wrong size (2), and a panel being removed is put
back after a restart (3); the window opened without a panel warns there (4).

On a private desktop with a real Plasma, nothing of the owner's on it, a
profile was saved, changed, applied, and applied again after its panel was
removed, and Arch Dock and Plasma were restarted in between: each time the
look that was saved came, on the one panel, and a removed panel stayed away.
One check did not come out as written: with the smaller look applied, the
widget's clear area stayed as large as the bigger look had made it. It cannot
be seen, the panel in it is drawn at the saved size, and the distance between
panels goes by what is drawn; it is left as it is.

The whole test run on the finished code is in
`EDGE-PANEL-FIXES-2026-11.md`, section 17.
