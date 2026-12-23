# Arch Dock breakage fixes, November 2026

The owner's request of 25 November 2026, after the read-only breakage audit
(`/mnt/F/Arch_Dock_BREAKAGE_REPORT_2026-11-25.md`, every finding in
`/mnt/F/archdock-audit-2026-10-08/evidence/BREAKAGE-2026-11-25/findings.md`):
"proceed with the plan, and follow the rules". The plan has six steps. On the
owner's choice Step 6 (clean up `main`) goes first, then Steps 1 to 5 in
order. The owner's other answers: the AI "Modelled" 3D icons stay as a
choice per panel, off by default; the free panel deleted on 31 October is
not rebuilt (the owner makes a new one).

Each step: implement, focused tests, the complete suite once (serially),
Report 1 here, one commit on `main` and push, a fresh-clone recheck built
with one job, Report 2 here. Evidence (logs, pictures, measurements) is in
`/mnt/F/archdock-audit-2026-10-08/evidence/BREAKAGE-FIX-S<n>/`.

## Step 6: the unfinished 30 October work leaves `main`

### Report 1

**What changed.** The four commits made after the published 0.1.1-54
(`812081d`) are taken off `main` with one revert commit; no history is
rewritten. They are kept whole on the branch `widgets-3d-wip` (at
`6619984`), to be finished and tested later:

- `b4d4a3e` A bar's icon and status widgets are drawn as its icons
- `2db8255` A bar's widgets drawn as its icons: 3D, holographic and animated;
  faces as holograms
- `ba0225e` A bar's widget faces as 3D icons; the dock keeps its widget
  drawings
- `6619984` Arch Dock commit after sub ended (unfinished: a diagnostic timer
  writing to the log every 3 s from every dock, every face widget
  photographed and saved as a picture each second, Plasma's own panel
  widgets hidden while the dock draws them)

After the revert the source tree is the published 0.1.1-54 byte for byte
(`git diff --cached 812081d` was empty before this report and the state note
were added). None of this work ever reached the owner's PC, which runs
0.1.1-53.

**Why first.** The audit's findings 20, 24, 26, 30, 31, 34, 41, 43, 45, 65
and 70 are this code: constant load (log lines every 3 s, a picture and a
picture file per face widget every second, the AI icon maker run again for
every status icon) that would have distorted every measurement of Step 2,
in bar files that Steps 2 and 4 change.

**Checks.**

- Tree identity with the published 0.1.1-54: `git diff --cached 812081d`
  empty.
- Build: `build-codex-adrep/build` rebuilt from this tree (the system update
  of 25 November had replaced Qt's files, so every part was rebuilt).
- Complete suite, one test at a time, the test Python first on PATH:
  135 of 136 passed in 3464 s (`evidence/BREAKAGE-FIX-S6/suite.log`). The one
  failure is `path-travel-smoke`, the Star layout check that has failed since
  26 October: the same assertion ("star: an entry left the outline between
  slots"), at 15.8 this time against 13.8 on 27 and 28 October, on the same
  source; the distance it measures depends on frame timing. This run is also
  the baseline for Steps 1 to 5 on the updated system (Mesa 26.3.1, KWin
  6.8.3, Qt 6.12.0).

**Open points.** The widget drawing work on `widgets-3d-wip` comes back only
when it is finished and tested. The audit lists what it needs: no diagnostic
timer, face pictures taken only when a face changes, and Plasma's widgets
hidden only while their drawing is on screen.

### Report 2

Fresh clone of `origin/main` at `de4ca02`, built with one job (2110 s), the
step's tests one at a time: 11 of 11 passed in 256 s (bar-host-smoke,
bar-view-test, barlayout-test, barwidgets-test, icon-solid-test,
panel-scene-test, icon-scene-test, dock-entry-test, rendering-import-smoke,
decoration-3d-smoke, source-exporter-test). All 990 committed files are the
same in the clone and the workspace. Logs:
`evidence/BREAKAGE-FIX-S6/recheck/`.

## Step 1: panels are not lost, removed panels are kept, no silent "off"

### Report 1

**What changed.**

- A report from Plasma that a panel's widget is gone no longer deletes the
  panel within seconds. It counts only when Plasma has loaded its desktops
  and the widget is still missing at two looks at least 30 seconds apart;
  the report stays until the panel is really gone from Arch Dock too (a
  failed step is tried again about 30 seconds later), and a report not
  confirmed and carried out within 10 minutes is dropped. A report from a
  second copy of a panel's widget speaks only for that copy, and a report
  never passes to a newer panel that took the same number.
- Right after Plasma starts (at login or after an update; the owner's
  panel was lost 40 seconds after one on 31 October), a report is not taken
  for the owner's removal: the widget is watched the same way, and if it is
  really gone it is put back. Arch Dock starting by itself next to a Plasma
  that has run for a while takes reports as they come (still only after
  two looks). When only Arch Dock's widget is taken off an edge panel, the
  widget is put back. The built-in Bottom, Top and Side panels are hidden,
  never deleted.
- Before a panel is deleted (Remove Panel, a removal in Plasma, or a
  record left without its widget) its settings are kept, the newest ten,
  in `removed-panels.json`. Panel Studio's page for a new panel lists them
  under "Removed panels" with Bring back, which makes the panel again with
  its settings, where it stood. A removal that is refused leaves the list
  as it was.
- Remove Panel removes every copy of a panel, and says why when it cannot:
  Plasma refused or did not answer, Arch Dock is stopped, the widget is a
  leftover of another panel, or Arch Dock no longer has the panel.
- Ended from System Monitor or with `pkill` (TERM or INT), Arch Dock is
  stopped only for now: it starts again as soon as a panel, a window change
  or the application menu asks for it. Quit still keeps it stopped until
  Start, the application menu or the next login. Every stop writes one
  plain line to the log, and old "stopped by a signal" records are
  ignored.
- A free panel says "Arch Dock is stopped" with a Start button (over its
  icons after 3 seconds), as does an edge panel with nothing on it (its
  sign; the words on hover; a click starts it). While Arch Dock is
  stopped, every panel's menu has Start Arch Dock.

**Why.** The audit's findings on panels lost after Plasma restarts (the
owner's free panel deleted on 31 October, also on 22 and 23 October, with
no copy kept), on a TERM that silently kept Arch Dock off for the whole
login, and on Remove Panel doing nothing when a panel had two copies.

**Checks.**

- Focused tests: `removed-panel-store-test`, `intentional-stop-test`,
  `panel-registry-test`, `configuration-backup-test`,
  `session-startup-runtime-test` and `panel-window-capability-test`
  (including the new `removalReportsAndRefusals`, which also checks that
  a waiting report is dropped when its time is up) passed.
  `barsFollowTheirRecords` had failed once on its own setup (the built-in
  Plasma Bottom panel stood on the bar's edge, where Bring back follows
  Panel Studio's rule); it now checks both cases.
- Private test desktops with the owner's 29 October free panel (icons and
  empty), the same steps as on 0.1.1-54 (`evidence/BREAKAGE-FIX-S1/`,
  before/after sheets in `sheets/`; final run `after-icons-final3`):

  | | 0.1.1-54 | Step 1 |
  |---|---|---|
  | Ended with TERM | stop kept, still off 10 s later | no stop kept, back within 10 s |
  | Quit, free panel with icons | says nothing | "Arch Dock is stopped" + Start over the icons |
  | Quit, empty panel | "Arch Dock service is unavailable" + Retry | "Arch Dock is stopped" + Start |
  | Two copies, Remove Panel | returns nothing, both stay | both go, settings kept |
  | Panel Studio, new panel page | nothing kept | "Removed panels" + Bring back; Bring back works |
  | Plasma restarted (as an update does), the widget removed with Plasma 20 s old | record gone within 5 s, nothing kept | record kept; widget put back within 120 s |
  | The widget removed with Plasma 171 s old | record gone within 5 s, nothing kept | record still there at 30 s, gone at 45 s, settings kept |

- Two more private desktops on the final code: an edge panel
  (`edge-steps-final`) whose whole Plasma panel Plasma removed soon after
  the start keeps its record and gets a new Plasma panel within 120 s, and
  with only Arch Dock's widget taken off it the widget is back within 10 s;
  and Arch Dock restarted next to a Plasma that had run for 3 minutes
  (`restart-next-to-old-plasma`) takes a removal 10 s later as the owner's
  (record gone after the two looks, settings kept), not as a start-up loss.
- `tests/run-plasma-lifecycle.sh` (not in CTest) passed in full on the
  final code (run 17, `evidence/BREAKAGE-FIX-S1/tests/lifecycle-17.log`)
  with `ARCHDOCK_LIFECYCLE_SKIP_OUTPUT_CHANGE=1`, including the new phases (a
  lost widget put back, Remove Panel with two copies, Bring back). It had
  not run in full since October: two checks were out of date since
  `36ce959` (Empty panels) and the template phases raced the built-in
  Bottom panel's start-up recovery; a build of the code before this step
  (`2d70771`) failed the same way, and the test now follows the current
  behaviour. Its "unsupported floating refusal" geometry check fails
  often: in 8 of the 14 runs that reached it on 25 and 26 November,
  including 2 of the 3 runs of the code before this step.
- Reviews (read-only): the first found four points beyond the bar test,
  the second four wording points, the third (the C++ logic of the
  follow-ups) three points (a start-up report given one early look only,
  no pause between retries of a failed step, a report outliving its panel)
  and one colour point (the stopped sign on an empty edge panel drawn
  white; sheet `S1-4-edge-panel-sign.png`), the fourth six points (the
  edge panels' recovery restarted by every look while a report waited; an
  edge panel that lost only Arch Dock's widget held for 10 minutes; a
  removal that itself starts Arch Dock taken for a start-up loss; a test
  that could leave a folder behind; and two claims of this report), the
  fifth four points (an unanswered Plasma query taken for "only the
  widget was removed"; a table row resting on a Plasma just under two
  minutes old, now done after a real Plasma restart; two wordings); all
  fixed. Of the 20 earlier findings about this step, 16 were fixed by
  then; the rest are covered above or listed below.
- Complete suite, one test at a time, on the final code but for the last
  small change (the "unanswered query" fix): 136 of 137 passed in 2953 s
  (`evidence/BREAKAGE-FIX-S1/suite-4.log`); the one failure is the known
  `path-travel-smoke` (the Star layout check, failing since 26 October, at
  13.84 as then). After that change the whole `panel-window-capability-test`
  (`tests/capability-final.log`), the focused tests, both private-desktop
  runs and the lifecycle test passed again. (An earlier full run had
  `wayland-hardening-scale125-test` fail with "containment-missing", as on
  28 October; it passed alone and in the final run.)

**Open points.**

- The lifecycle test's screen-off phase crashes the private test session's
  plasmashell 6.8.3 (segmentation fault in `KConfigGroup` under its script
  engine) with the code before this step as well (three core dumps on
  25 November). It needs its own look, since a screen going away on the
  owner's desktop may meet the same crash; the owner chose to have it
  looked into with Step 3.
- Panel numbers are given out again (lowest free number first): a widget
  left over from a removed panel can no longer remove a newer panel with
  the same number, but it shows that panel's icons until it is removed in
  Plasma's edit mode. Numbers that are never reused end this; the owner
  chose to have that done before the package (it touches profiles, so it
  comes with its own tests). Done on 29 November for panels made from then
  on: see "Panel numbers are never given out again" below, which also says
  what still holds for edge panels.
- An edge panel that keeps its icons while Arch Dock is stopped shows no
  notice over them; its menu has Start Arch Dock.
- The two looks 30 s apart and the put-back after a start are checked on
  the private desktops (free and edge panels), which are not part of the
  suite; the lifecycle test checks that the next Arch Dock puts back a
  widget whose removal report was lost when Arch Dock was stopped; the
  10-minute limit has a quick test with a shortened limit.
- On the test desktop only, Panel Studio showed "Panel settings could not
  be loaded (panel-not-found)" after the last panel was removed: that
  desktop's panel list has no built-in panels, which the owner's has.

### Report 2

Fresh clone of `origin/main` at `9b7e55f`, built with one job (1794 s),
the step's tests one at a time: 6 of 6 passed in 581 s
(`removed-panel-store-test`, `intentional-stop-test`, `panel-registry-test`,
`configuration-backup-test`, `panel-window-capability-test` with the new
`removalReportsAndRefusals`, `session-startup-runtime-test`). All 993
committed files are the same in the clone and the workspace. Logs:
`evidence/BREAKAGE-FIX-S1/recheck/`.

## Step 2: light again

### Report 1

**What changed.**

- AI-made "Modelled" 3D icons are a choice again, off by default. 3D icons
  are made at once from their picture (Auto), as before 0.1.1-53;
  Modelled is offered per panel as "Modelled (AI, made in the
  background)". Panels saved by 0.1.1-53 or -54 go back to Auto and to
  Medium quality once: the panel, both saved copies of the flat look it
  remembers, and saved profiles (after a backup). If a backup cannot be
  taken, the panels load as saved instead of not at all; if an interrupted
  profile apply waits at the first start, this happens once it is put
  right. Chosen again later, Modelled or High stays.
- The AI maker runs apart from Plasma, in a place of its own under the
  user's background group, at the lowest priority and within a memory
  limit the system itself keeps, so running out of memory ends the maker
  and never Plasma. It waits for another time when less than 4.5 GB is
  free, stops at its first failure of its own instead of trying every
  icon, and removes a picture it cannot read only when it is the dock's
  own copy.
- Holograms and panel decorations move on one shared clock: 15 steps a
  second while the pointer is away from every panel, 30 while it is over
  one (the owner's choice, "Calmer when idle"; it was 30 always). Each decoration
  keeps its own running clock on it, so a new speed changes only its pace.
- Holograms rest while their panel cannot be seen: covered by windows (a
  free panel by solid windows on the desktop in use that hold all of it,
  windows side by side and Plasma's own panels included; an edge panel or
  a bar only by a full-screen window in front), auto-hidden, or in a bar
  of Arch Dock's own that has hidden itself. A see-through or minimised
  window, one on another desktop, and Show Desktop cover nothing. Only the
  motion rests: the panel stays drawn and answers at once, and folders
  and previews stay as they are. After KWin restarts, its windows are read
  anew.
- A 3D panel works out where its icons are drawn only when something
  moved (and once a second to be safe), not after every frame. Opening or
  closing a window builds only that window's icon; the flat and 3D icons
  share one list.
- Panel Studio reads the status readings only while a page or the preview
  shows them, never reloads its settings for a reading, and no longer
  writes over what is being typed; its own readings never make the docks
  refresh, and its preview still follows applications started, closed or
  pinned.
- 3D icons on flat panels use two samples a pixel instead of four.

**Why.** The audit's findings on the lag since 0.1.1-53: every 3D icon an
AI object made with all cores, holograms and decorations redrawing 30
times a second even when hidden or covered, every icon rebuilt on any
window change, 3D panels supersampled by default, and Panel Studio waking
Arch Dock every 2 seconds.

**Measured** (private test desktop, the owner's 29 October ring with three
icons, the pointer away; same day, same steps; one core = 100 %):

| | before Step 2 | Step 2 |
|---|---|---|
| Plasma idle | 13.8 %, 757 MB | **6.5 %**, 773 MB |
| Panel Studio open | Plasma 14.7 % + Arch Dock 12.3 % | **6.5 % + 0.0 %** |
| Five windows opened and closed | 5.0 s of processor time | **2.38 s** |
| Arch Dock with Studio open | 661 MB | 645 MB |
| Ring covered by a maximised window | (as idle) | **1.6 %** |
| Under Show Desktop / covered again / uncovered | | 6.4 % / 1.5 % / 6.4 % |
| Ring without holograms (earlier today) | | 1.2 % |

(Yesterday evening's "before" read 20.6 % and 692 MB on the same steps:
the computer was in another state then, so only same-day pairs are
compared.)

**Pictures.** `evidence/BREAKAGE-FIX-S2/calmer-rate-clips/
calmer-rate-before-after.webm` (holograms, 30 against 15 steps a second,
TEST VIEW) and `sheets/quality-before-after.png` (the owner's ring as saved, high
against medium quality, enlarged: the same look; fine lines inside the
surface a touch less smooth). Covered and Show Desktop: `cover-pause-final/`.

**Checks.**

- An independent review (six readers by area, each finding checked by a
  sceptic told to refute it): 20 findings, 18 confirmed, all fixed but one
  older one (below); `evidence/BREAKAGE-FIX-S2/review/review-outcome.md`.
- Focused tests, new and changed: window covering (focus, side by side,
  Plasma's panels, Show Desktop), holograms resting, moved and doubled
  entries keeping their delegates and 3D nodes, the light defaults (panels,
  both flat-look copies, profiles, once only, waiting for recovery), the
  AI maker's pictures and memory floor, Studio status sampling, status
  readings over the preview.
- The complete suite, serially (2911 s): 136 of 138 passed.
  `path-travel-smoke` failed as it has since October (the Star layout's
  travel check: an entry leaves the outline between slots, 11.9 against
  the 2.5 allowed; Step 1 reported the same). `configuration-upgrade-test`
  failed: the saved profiles' once-only step wrote its mark into a
  configuration Arch Dock could not read (a newer version's), which must
  stay byte for byte as it was. Fixed (that step does not run while the
  saved panels cannot be read); it, `profile-manager-test`,
  `panel-registry-test`, `panel-window-capability-test` and the start-up
  tests passed again (`suite-1.log`, `suite-1-rerun.log`).

**Not done in Step 2, and why.**

- With holograms showing, Plasma idles at 6.5 %, above the 5 % aim. The
  rest is drawing the 3D ring 15 times a second for them (about 0.5 ms of
  script a step; the rest is the drawing). Two ways under it: 10 steps a
  second while the pointer is away (a look change, the owner's call), or cheaper
  drawing per frame in the memory and graphics task the owner gave on 26
  November.
- One drawing per 3D icon on flat panels: measured on the owner's panel drawn
  flat, each 3D icon's own view costs about 14 MB and 0.2 % of a core
  (675 against 633 MB for three icons). It is mostly memory, so it moves
  to the memory and graphics task.
- A shared display copy of AI-made icons for the graphics card: matters
  only when Modelled is chosen; also in that task.
- Older, not part of this plan: moving a hologram Speed slider makes the
  holograms jump to another phase while it moves.
- Known limits: a window a program makes see-through itself (KWin does not
  tell) counts as solid; the owner's own saved panel presets and profiles
  exported earlier keep High until saved again; Modelled needs about
  4.5 GB free to start.

### Report 2

Fresh clone of `origin/main` at `3598b1b`, built with one job (1772 s),
the step's tests one at a time: 16 of 16 passed in 765 s
(`icon-model-test`, `system-status-test`, `profile-store-test`,
`profile-manager-test`, `panel-registry-test`, `window-preview-model-test`,
`panel-window-capability-test`, `studio-scroll-test`, `panel-scene-test`,
`icon-scene-test`, `dock-entry-test`, `rendering-import-smoke` with the 3D
checks under a private KWin, `settings-editor-model-test`,
`configuration-upgrade-test`, `core-accessibility-test`,
`icon-helper-pictures-test`). All 995 committed files are the same in the
clone and the workspace. The new check that 3D icons follow their rows
(moved and doubled entries) was also run alone with the private KWin's
graphics and passed (`rows-rhi/`). Logs: `evidence/BREAKAGE-FIX-S2/recheck/`.

## Step 3: stop the crashes

### Report 1

**What was wrong, now proven.**

- **Plasma's four stops on the owner's desktop** (23 and 28 October, each
  on returning from the second account). When a screen comes back, Plasma
  makes new windows for its desktop and panels, and Arch Dock's 3D views
  went along into them. Qt Quick 3D numbers a scene's parts per window and
  keeps a part's old number when it happens to match the new window's
  count, then reads past the end of a list. A new test does exactly this on
  purpose. On the old code it stops Plasma's way in five seconds, with the
  same stack as the owner's four crash records, down to the same places in
  Qt (`evidence/BREAKAGE-FIX-S3/carried-before`). On the new code it passes
  at all 31 counts tried (`carried-after`).
- **Arch Dock's crash in Panel Studio's tests** (once on the owner's desktop,
  8 October): a 3D texture drawn from a live picture went on refreshing the
  picture after it was freed. The Studio test run with freed memory
  overwritten crashed 3 times out of 3 on the old code.
- **Plasma 6.8.3 stopping when a screen is switched off** (on test desktops
  only, three times): with the screen gone, Plasma reads a panel's stored
  settings from nowhere and stops. Arch Dock's own scripts did that read
  while moving the panel to the other screen.

**What changed.**

- A 3D view never goes along into another window. The moment a panel's dock
  leaves its window (Plasma replacing its windows, or an edge panel's dock
  moving into Arch Dock's window over the panel), its 3D views go. They are
  made anew in the new window a moment later. A window that is only hidden
  and shown again keeps them.
- Switching 3D off lets go in two steps. The 3D scene first lets go of every
  live picture it draws from, and the flat look shows; the scene itself
  goes two frames later. Switched straight back on, it stays.
- When any 3D scene goes, every texture drawn from a live picture lets go of
  it first. Before, only the water mirror's and the icons' did.
- No picture is taken of an icon that is not finished, not in a shown window,
  or being taken apart, and a late answer is dropped. A bar's tone is not
  measured while its 3D lets go or changes window, or as it goes.
- Panel Studio and Icon Properties draw on Arch Dock's own thread.
- A flat 3D hologram icon's glow stands beside its solid, not inside it,
  with the same picture. A test now catches a return of the old way, and
  also a 3D file that no longer loads (an extra brace once removed every
  flat 3D icon for five days).
- Before Arch Dock reads or changes one of a Plasma panel's stored settings,
  it asks whether the panel's screen is there, the way Plasma looks it up.
  A panel whose screen went away is first moved to the screen it falls back
  to, as before, but before anything stored is read. A panel is never moved
  to a screen Plasma does not have. With no screen to go to, nothing is read
  or changed, and the panel waits for its screen. Arch Dock writes one plain
  line to its log when it moves a panel off a screen that is gone.

**What looks different.**

- After login, a Plasma restart, a screen coming back or the return from the
  second account, a 3D panel shows its flat look for a moment while its 3D is
  made in the new window, and its 3D icons are made again. It already looks
  this way while 3D first loads.
- When Panel Studio changes Stands, Holograms or Visibility of an
  always-shown edge panel, its 3D shows flat for a moment while the dock
  moves.
- Nothing else is meant to change. The glow, before and after, is the same
  picture to the pixel (0 of 108,000 pixels differ):
  `evidence/BREAKAGE-FIX-S3/glow/glow-before-after.png` (TEST VIEW).

**Measured** (private test desktops; "freed memory overwritten" makes any use
of freed memory crash at once).

| | before Step 3 | Step 3 |
|---|---|---|
| A 3D scene carried into a new window (Plasma's stop) | stops at count 1 | 31 of 31 counts pass |
| A 3D view going along into a new window | yes | never |
| Studio test, freed memory overwritten | 3 of 3 crashed | 5 of 5 pass drawn on a separate thread (as Plasma draws); 2 of 2 drawn on the program's own thread (as Arch Dock now draws Studio) |
| Second screen switched off and on, owner's mix plus two edge panels | (not run: Plasma crashed first in the screen-off test) | 20 of 20 returns, no crash, Plasma's memory steady at about 900 MB |
| Plasma's screen-off test (lifecycle) | 3 of 3 crashed | 4 of 4 pass, no crash |
| An edge panel's dock moved 20 times (Holograms off and on) | survived 20 of 20 (25 Nov) | 20 of 20 |
| Panel Studio opened and closed 30 times, freed memory overwritten | | no crash, the same backend all along |
| Arch Dock's answers on the bus, Studio closed / open | | 7.5 / 7.4 ms (slowest 8.1 / 9.0 ms) |
| Qt drawing thread in Arch Dock with Studio open | yes | none |
| Plasma idle, the owner's ring as saved (old and new QML, same backend, three runs each, alternating) | 6.6 / 5.9 / 5.1 % of a core (mean 5.9), 763 MB | 6.9 / 5.7 / 5.9 % (mean 6.2), 755 MB: the same within run-to-run noise |
| Five windows opened and closed | 2.23 s of processor time (mean) | 2.25 s |
| Arch Dock with Studio open | 630-635 MB, 0.0 % of a core | 630-632 MB, 0.0 % |

**Checks.**

- An independent review (five readers by area, each area's findings checked
  by a sceptic told to refute them): 11 findings, 4 confirmed and fixed,
  7 refuted with reasons. A second check of the four fixes, with every
  Plasma script swept again, found nothing more
  (`evidence/BREAKAGE-FIX-S3/review/review-outcome.md`).
- New and changed tests: the glow and the 3D file loading; every live 3D
  texture asking for its window; 3D views made anew in a new window, never
  carried; the two-step let-go; the carried-scene reproducer; a flat 3D
  icon's view made anew in a new window, keeping its solid and picture; no
  picture of an icon going away; the screen check in every Plasma script
  that touches stored settings (and a scan of the sources for any that does
  not); moving a panel off a gone screen first; never to a screen Plasma
  lacks; visibility left alone while the screen is gone.
- The screen-off lifecycle test had a race of its own that failed its
  "unsupported floating" part on the old code too (two baseline runs, six
  of the runs in Step 1). The test now waits for Arch Dock to finish a
  panel's placement before stopping it.
- Complete suite, run once one test at a time: 138 of 139 passed in 52
  minutes. The one failure is the Star layout's travel check
  (`path-travel-smoke`, "an entry left the outline between slots", 14.1;
  it failed the same way before this step, 11.9 and 13.8)
  (`evidence/BREAKAGE-FIX-S3/suite-1.log`).

**Not done, and why.**

- The plan said 3D panels would use saved icon pictures instead of live
  layers. That would change how 3D panels look: their icons' tiles would no
  longer follow hover, press, active and urgent at once. The crash it was
  meant to stop no longer shows with the releases above (7 clean runs where
  3 of 3 crashed before). So the live pictures stay, and this is left to the
  owner (below).
- Known limits: a picture an icon is taking at the very moment its window
  changes is not taken again in the new window (an old gap, narrower now:
  on 3D panels the icons' pictures are taken afresh after a window change).
  Grabbing an icon that is being destroyed in the same few milliseconds is
  a race inside Qt that Arch Dock cannot close from QML; no crash record
  points to it.
- Plasma's own crash when a script reads a windowless panel's settings is a
  Plasma 6.8.3 bug; reporting it to KDE needs the owner's account.

**For the owner to decide.**

1. Saved icon pictures on 3D panels: keep the live pictures (no look change;
   the crash no longer shows), or switch to saved pictures and accept that
   the tiles follow hover and press a frame or two late? Recommended: keep
   them; switch only if a crash of this kind shows up again.
2. After 0.1.1-55: switch to the second account and back about 11 times with
   a 3D panel or 3D icons on, one switch after another on a quiet desktop,
   and say whether the desktop ever vanishes. No test desktop can switch
   accounts, so this is the real proof on the owner's machine.

**The owner's answer (26 November).** Question 1: keep the live pictures.
The icons on 3D panels stay drawn from the pictures as they are drawn now,
following hover, press, active and urgent at once. Nothing changes.

**Paused on the owner's word (26 November, evening).** The fresh-clone
recheck of `73254a5` had built with one job (1847 s) and passed 9 of its 13
tests one at a time (`profile-manager-test`, `preset-library-test`, both
`renderer-capability` tests, `panel-window-capability-test`,
`plasma-panel-adapter-test`, `panel-scene-test`, `icon-scene-test`,
`rendering-module-import-test`). The four private-session smokes
(`rendering-import-smoke`, `decoration-3d-smoke`, `window-move-3d-smoke`,
`studio-truth-matrix-smoke`) and the file comparison are left, then Report 2.

### Report 2

Fresh clone of `origin/main` at `73254a5`, built with one job (1847 s), the
step's tests one at a time: 13 of 13 passed (`profile-manager-test`,
`preset-library-test`, `renderer-capability-software-test`,
`renderer-capability-missing-module-test`, `panel-window-capability-test`,
`plasma-panel-adapter-test`, `panel-scene-test`, `icon-scene-test`,
`rendering-module-import-test`, `rendering-import-smoke` with the 3D checks
under a private KWin, `decoration-3d-smoke`, `window-move-3d-smoke` with the
carried-scene reproducer at 24 counts, 3D views made anew in a new window
and the two-step let-go with freed memory overwritten, and
`studio-truth-matrix-smoke`). The first nine ran before the pause (560 s);
the last four ran the next morning on the same build (696 s). The clone was
then brought to `7fc3a32` (a report-only commit), and all 996 committed
files are the same in the clone and the workspace. Logs:
`evidence/BREAKAGE-FIX-S3/recheck/`.

## Step 4: bars and edge panels

### Report 1

**The owner's choices (27 November).** Saved free-panel numbers are read the
new way, as places on the screen, with no one-time conversion. The window
over always-shown edge panels stays as it is. Three extras are in: a bar's
launcher icons are not drawn anew on hover, a hiding bar hides again, and
the far end of the holograms is not cut. Tooltips may open past what hangs
off a bar. So the plan's tooltip change and its conversion of saved numbers
are not done.

**What was wrong, now proven** (private test desktops, the same steps on the
previous commit, `4f897d1`, and on the new code; everything is in
`evidence/BREAKAGE-FIX-S4/`).

- **Clicks inside an always-shown bar with holograms were lost** (finding 8).
  The bar's dock was drawn in a second, full-width see-through window over
  the bar (1920x247 over a 720x76 bar), which took clicks meant for the bar.
  A click on Konsole inside the bar did nothing, and so did a click on the
  system tray's button.
- **Show Desktop took the dock out of such a bar**: KWin hid that second
  window, and only the clock's text stayed.
- **The popups of a hiding bar opened far from it**: the calendar at y 175,
  under a bar ending at y 84, past the hanging holograms.
- **A floating hiding bar stayed shown** after the screen's edge brought it
  back, until the pointer passed over it (finding 42). Its window did not
  reach the screen's edge, so the bar never saw the pointer come and go.
- **A free panel stood lower than asked under a top panel**: asked for y 210
  under an 82 px Plasma top panel (66 px and its floating gaps), it stood at
  y 292, and every Panel Studio Cancel, preview end or refused change moved
  it 82 px lower again (424, 506, 588, 670, 752).
- **The dock over an always-shown edge panel stayed where it first stood**
  when Plasma moved it inside its panel: with a clock before it, the dock
  was drawn over the clock, and stayed there as the clock grew.
- **That window was 24 px too shallow**: as deep as the dock's own place and
  its reach, not as the panel's window and the reach.

**What changed.**

- A dock in an Arch Dock bar is never drawn in a second window. Every bar
  whose dock has stands or holograms makes its own window that much deeper,
  hiding or always shown; past the bar, that window takes the pointer only
  where the dock shows something. Only an always-shown Plasma edge panel
  still draws its dock in Arch Dock's window over the panel.
- While a bar's window reaches past the bar, the popups of its widgets open
  at the bar itself: the widgets' own popups, and the system tray's (its
  icons' popups and the hidden icons). Tooltips are left as they are.
- A hiding bar with nothing between it and the screen's edge covers its own
  floating gap with its window: the bar stays where it was, and the gap
  takes the pointer with it.
- A bar's launcher icons are drawn once per widget, not each time the bar
  sends its list of widgets (on every hover).
- The window over an edge panel follows the dock wherever Plasma moves it in
  the panel, and is as deep as the panel's own window and the reach.
- A free panel's place is a place on the screen, as Plasma reports it. The
  widget takes it from where Plasma's widget area lies on the screen (below
  a top panel, beside a side one, also on a right-to-left desktop) and keeps
  it out of a panel's own room, as Plasma keeps its widgets. A command from
  an older Arch Dock keeps its old meaning.
- After asking a free panel to move, Arch Dock waits until Plasma shows the
  place asked for, or 400 ms, instead of three equal readings, which could
  come before the widget moved.

**What looks different.**

- Always-shown bars with holograms: clicks reach the bar, the bar stays
  whole under Show Desktop, and its popups open at the bar.
- Hiding bars: popups at the bar, and the bar hides again after the edge
  brought it back.
- Edge panels: the dock stays over its own place beside a widget that grows.
- Free panels stand where Panel Studio's numbers say, and stay there. Under
  a top panel, a free panel saved before this step moves up once by the top
  panel's depth, to those numbers; a place in the top panel's own room
  stops at the room's edge.
- Pictures, before above and after below (BEFORE marks the old code):
  `evidence/BREAKAGE-FIX-S4/pictures/` — `bar-B1-click-inside`,
  `bar-B4-show-desktop`, `bar-H2-hiding-clock-popup`,
  `bar-H4-after-edge-reveal-only`, `bar-P1-tray-popup`,
  `edge-W1-clock-before-dock-narrow`, `edge-W2-clock-before-dock-wide`.

**Measured** (private test desktops; load: three runs each, old and new
alternating, 60 s at idle after 20 s; % of one core).

| | before Step 4 | Step 4 |
|---|---|---|
| Clicks that reached their target on an always-shown bar with holograms (Konsole inside the bar, Konsole hanging past it, the clock, the system tray's button) | 2 of 4 | 4 of 4 |
| The bar program's windows over that bar | 2 (the bar, a 1920x247 window over it) | 1 (the bar, 247 px deep) |
| That bar under Show Desktop | the dock gone | whole |
| A hiding bar's calendar, from the bar's edge | 91 px away | at the edge |
| The system tray's popup on an always-shown bar with holograms | the click was lost | at the edge |
| A floating auto-hide bar after an edge reveal, the pointer gone | stays shown | hides |
| Free panel under an 82 px top panel, asked y 210 / 260 | 292 / 342 | 210 / 260 |
| ... after 1, 2, 3 Studio Cancels | 424, 506, 588 | 260, 260, 260 |
| ... after a preset preview ended / a refused Apply | 670 / 752 | 260 / 260 |
| ... asked y 10, in the top panel's room | 92 | 82, the room's edge |
| A free panel's Apply answered in | 402, 368 ms | 364, 370 ms (516 ms when kept out of a panel's room) |
| The dock over an edge panel, a clock before it growing | over the clock, stays | beside the clock, follows |
| The window over an always-shown edge panel | 243 px deep | 267 px (the panel's 92 and the reach) |
| Holograms off and on 20 times, always-shown bar with 3D icons | a window made and removed each time, no crash | no window made, no crash |
| ... 20 times, always-shown edge panel with 3D icons | no crash | no crash |
| Second screen off and on 20 times, an edge panel and a bar with holograms on it, freed memory overwritten | 20 of 20, no crash | 20 of 20, no crash |
| Idle, always-shown bar with holograms: bar program / KWin | 2.65 / 1.61 % (503 MB) | 2.73 / 1.58 % (491 MB) |
| Idle, always-shown edge panel with holograms: Plasma / KWin | 2.92 / 1.55 % | 2.87 / 1.52 % |
| Idle, the owner's ring as saved: Plasma | 6.70 % | 6.69 % |

The load is the same within run-to-run noise (the bar program's runs were
2.62-2.67 % before and 2.70-2.75 % after; Step 3's pairs varied about 1.5
points). After the first time the second screen came back, a check of the
edge panel's own Plasma window missed it, on the old code as on the new; the
dock and the bar were shown there (`screen-after-2/s4-screen-return-1.png`),
and from the second return on all three were back within 1 s.

**Checks.**

- An independent review: five readers by area and one for completeness,
  each finding checked by a sceptic told to refute it. 10 findings: 7
  confirmed, 3 refuted with reasons
  (`evidence/BREAKAGE-FIX-S4/review/review-findings.md`). Fixed: the system
  tray's popups, which the first version of this step still opened past the
  holograms on always-shown bars (`review/tray-popup-without-and-with-the-fix.png`);
  a free panel's place on right-to-left desktops; a free panel kept out of a
  panel's own room; two comments that named the old window over a bar. Two
  are older than this step and outside it (below).
- New and changed tests, each failing on the previous commit and passing
  now (`evidence/BREAKAGE-FIX-S4/tests-on-old-code/`): which window a dock is
  drawn in and how a free place is converted (`dock-window-policy-test`, run
  against the old rules); the window over an edge panel following the dock
  and as deep as the panel's window (`overflow-host-test`); the free-move
  wait (`free-geometry-settle-test`, against the old rule); a hiding bar's
  window over its gap (`bar-view-test`); a floating auto-hide bar hiding
  again after an edge reveal, in a private KWin (`bar-host-smoke`; on the
  old code the bar stays shown); the wiring of all this in the dock and the
  bar (`panel-window-capability-test`); a free panel exact under a 66 px top
  panel and kept out of its room (`runtime-ui-interaction-smoke`; on the old
  code 82 px low); a preview's end and a recovery exact under a top panel
  (`preset-audition-matrix-defaults`; on the old code put back 164 px low).
- Complete suite, run once one test at a time: 139 of 142 passed in 48
  minutes (`evidence/BREAKAGE-FIX-S4/suite-1.log`). The Star layout's travel
  check failed as before (`path-travel-smoke`, "an entry left the outline
  between slots", 13.8; before this step 11.9 to 14.1). The Wayland
  hardening tests at scales 100 and 200 failed on a race in the test
  itself: it asked Arch Dock to move the bottom panel once Plasma showed it,
  before Arch Dock had recorded it, and Arch Dock answered that it had no
  such panel ("containment-missing"). The other private-session tests wait
  for Arch Dock's record; this one now does too, and for Arch Dock's own
  placement of the panel. Then all six hardening tests passed
  (`suite-1-hardening-rerun.log`).

**Not done, and why.**

- Tooltips of a bar's widgets are not moved (the owner's choice): with
  stands or holograms they may open past what hangs off the bar.
- Saved free-panel numbers are not converted (the owner's choice).
- The window over an always-shown edge panel keeps its kind (the owner's
  choice): under Show Desktop and in Plasma's edit mode its dock stays shown,
  before and after (`bars-before/E1-edge-show-desktop.png`,
  `bars-after-2/E1-edge-show-desktop.png`, `sides2-after/S2-edit-mode.png`).
  With a Plasma panel on the left, the dock stays over its own place, before
  and after (`sides2-before`, `sides2-after`): the plan's question 6 does not
  arise.
- In Plasma's edit mode, a widget dragged across the dock slides for about
  0.1 s while the dock over the panel is already at its new place.
- Found by the review, older than this step and outside it:
  1. On a bar on the **left** edge without stands or holograms, a widget's
     popup and tooltip open over the bar, their left edge at the screen's
     edge (`pictures/question5-left-bar-popup.png`; the same before and
     after). Plasma places them against the bar window's input outline,
     which such a bar does not set. Top, bottom and right bars are not
     affected. This is the plan's question 5, now seen.
  2. The line that should stand where a bar popup meets its bar is never
     drawn: the bar's copy of Plasma's popup container names four margins
     that do not exist (KDE fixed the same in its own copy in 2024).

**For the owner to decide.**

1. Left bars: give every bar's window an outline of the bar itself, so that
   popups and tooltips open beside a left bar? Recommended: yes.
2. The missing line under bar popups: fix it as KDE did? Recommended: yes.

### Report 2

Fresh clone of `origin/main` at `e3c02db`, built with one job (1761 s), the
step's tests one at a time: 10 of 11 passed (`bar-host-smoke`,
`bar-view-test`, `panel-window-capability-test`, `free-entry-policy-test`,
`dock-window-policy-test`, `overflow-host-test`, `free-geometry-settle-test`,
`preset-audition-matrix-defaults`, and the Wayland hardening tests at scales
100 and 200). `runtime-ui-interaction-smoke` failed once at a later step,
the wheel turning a grown free ring, which had never failed before. The new
top-panel checks ran in the middle of that test and left the panel saved at
the screen's top edge, changing what the later steps start from (the
failure's own record shows the wheel never reached the panel, so the exact
way is not proven). The original free-place checks are back as they were,
and the top-panel checks run as their own block at the very end, putting
the panel back where it was saved (`f68b257`). On the previous commit that
test now fails earlier: asked to move a free panel, Arch Dock stopped waiting
before the panel had moved, and it was read half-way (the 400 ms wait of
this step is the fix; `tests-on-old-code/runtime-ui-on-4f897d1-2.log`). The
clone was brought to `f68b257`, where `runtime-ui-interaction-smoke` passed
2 of 2, and all 1001 committed files are the same in the clone and the
workspace. Logs: `evidence/BREAKAGE-FIX-S4/recheck/`.

### Follow-up: the owner's answers (27 November)

The owner chose to fix both things the review had found outside the step:
left bars' popups and tooltips, and the missing line under bar popups.

**What changed.**

- Every bar's window has an input outline, the whole window when nothing
  hangs past the bar. Plasma places the popups and tooltips of a bar's
  widgets against that outline's bounds; with none it put them at the
  window's corner, which on a bar along the left edge is over the bar.
- The line where a bar's popup meets the bar is drawn, as Plasma 6.8.3
  draws it on its own panels: placed by the popup's padding (the bar's copy
  named four margins that do not exist), with a pixel of room beside the
  content. The content keeps clear of the line on whichever edge the bar
  stands, also after the bar moves to another edge (the review found that
  Plasma's own copy sets this once; here it follows the edge).

**Before and after** (private test desktop; `evidence/BREAKAGE-FIX-S4/`
`popups2-before` = `4e0c003`, `popups2-after` and `popups3-after` = this
follow-up).

| | before | after |
|---|---|---|
| A left bar without stands or holograms: the clock's calendar | at x 0, over the bar | at x 76, beside it |
| ... the clock's tooltip | at x 0, over the bar | at x 76, beside it |
| The line where a popup meets its bar (top, bottom after a move, left) | not drawn | drawn (a 1 px line, the popup 1 px larger for it) |
| Top, right and bottom bars, the system tray's popup | at the bar | at the bar |

Pictures: `pictures/follow-up-left-bar-popup.png`,
`pictures/follow-up-left-bar-tooltip.png`, `pictures/follow-up-popup-line.png`
(eight times enlarged: the line is as faint as on Plasma's own panels).

**Checks.**

- An independent review of the follow-up (two readers, each finding checked
  by a sceptic): 2 confirmed, 1 refuted
  (`review/follow-up-review.md`). Fixed: the content's margin beside the line
  now follows the bar's edge. The other confirmed one is older than this
  follow-up and outside it (below).
- Tests: `bar-view-test` (a bar with nothing past it has the whole window as
  its outline, on all four edges; it fails on `4e0c003`), the line's
  placement pinned in `panel-window-capability-test`, `bar-host-smoke`.
- Complete suite on the follow-up before the owner's last answer: 141 of
  142 passed in 50 minutes, the Star layout's travel check failing as before
  (13.8) (`suite-2.log`). After the last change: 141 of 142 again in 52 minutes, the Star check failing as always (15.8; it varies from run to run, 11.9 to 15.8 so far) (`suite-3.log`).

**The owner's answer (27 November): take that over too.** Plasma 6.8.3's
own popup container turns off a closed popup's input (a workaround for a Qt
bug that counts a hidden window as active while its parent has the focus);
the bar's copy lacked it, so a keyboard shortcut in one bar popup could also
reach another, closed popup of the same bar. A bar popup now takes input
only while it is open, as Plasma's do. The popups still open, take clicks
and close with Escape (`popups4-after`); the line is pinned in
`panel-window-capability-test`.

**Report 2 of the follow-up.** Fresh clone of `origin/main` at `cc3bf1f`,
built with one job (1900 s), the follow-up's tests one at a time: 3 of 3
passed (`bar-view-test`, `bar-host-smoke`, `panel-window-capability-test`),
and all 1001 committed files are the same in the clone and the workspace.
Logs: `evidence/BREAKAGE-FIX-S4/follow-up/recheck/`.

## Step 5: the install route, and the Update button

### Report 1

**The owner's choices (27 November).**

- Updates come from a button: Panel Studio > Updates looks on GitHub for a
  newer Arch Dock, and Update Now installs it.
- Every update is signed with a key only the owner holds: a file on this PC,
  in a folder the owner chooses (no USB stick; "Arch Dock isn't that
  security heavy"). Arch Dock installs nothing that is not signed with it.
- Once a day Arch Dock looks by itself (a switch turns this off), and one
  quiet notice says when an update is ready.
- Panel Studio's QML uses only Qt's lasting parts, so a Qt update no longer
  stops Arch Dock from starting.
- Once a second account on the same PC runs 0.1.1-55 or newer, it is told
  after each later update to restart Arch Dock, with no password. For the
  one-time step from 0.1.1-53 to 0.1.1-55, that account logs out and in once
  instead.
- 0.1.1-53 has no button, so 0.1.1-55 is installed once by hand; from 55 on,
  the button.

**What was wrong** (the audit's findings 1, 12, 16, 33 and 46: section 5 of
`/mnt/F/Arch_Dock_BREAKAGE_REPORT_2026-11-25.md`, and Step 5 of its plan for
the Qt problem). 0.1.1-54 never reached this PC: the guide's line installed
from a web address, which pacman refuses without a signature file, and every
update meant typing a line by hand. The guide's update steps also restarted
Plasma's panels even when pacman had failed, and never restarted Arch Dock's
background program or its bars, so old and new code ran side by side. And
Arch Dock was built against parts of Qt that change with each Qt version,
while the package allowed any newer Qt, so a Qt update could stop it from
starting.

**What changed.**

- **Panel Studio > Updates** (a new last section): the version that runs,
  the daily-look switch, and one card at a time: not looked yet, looking, up
  to date, ready (with what the release fixes), updating (Download, Check,
  Install, Restart, with Stop until the password is accepted), stopping,
  restarting, restart needed, finish, done (with what it fixed), or one
  orange line for a problem, with Try Again (Check for Updates where the
  line asks for it) and, where there is more to tell, Copy Details.
- **Signed releases.** Each release carries `update-manifest.json` and its
  signature. Arch Dock first reads GitHub's short note about the newest
  release (its tag, whether it is a draft or a pre-release, the names and
  sizes of its files); that note alone can already say "up to date" or give
  a problem line. Only then does it download the manifest and its signature,
  and it checks the signature with the one key it was built with before it
  reads anything in the manifest. It offers no release that is not signed
  with that key, and the release notes it shows come only from the signed
  manifest. `tools/release-files.py` makes and checks these files; it
  refuses to sign with a key kept in any git work tree (this repository
  included), in a folder that is wiped, in or below the package recipe's
  folder or the output folder, or with any permission for its group or other
  accounts.
- **A copy of your settings first.** Update Now saves one copy of the
  settings per new version before the password window, and stops with a
  plain line if it cannot.
- **The install.** The system's password window ("Arch Dock needs your
  password to install its update.") starts a small root program. It checks
  the signature and the package again, refuses an older or the same version,
  and installs with pacman in a system scope of its own, so a logout cannot
  cut pacman off. A finisher then stops Arch Dock and its bars, restarts
  Plasma's panels and starts Arch Dock again, as the guide's update line
  does. If Plasma's panels do not come back, it first waits up to 20 s for
  something that can show its notice "Plasma did not come back", sends it
  once, and then starts Arch Dock.
- **Changes are refused during an update.** From Update Now (after unapplied
  changes are applied or discarded), or from Restart Arch Dock, until the
  restart (or until the update is stopped or fails), Arch Dock refuses every
  change to its panels, profiles and Studio's settings, whether it comes
  from Studio, a panel's menu, a widget, a profile shortcut or another
  program on the bus. What still goes through: the Updates page's own switch
  "Look for updates by itself"; which panel Panel Studio opens on (a
  Configure click still chooses it); what Arch Dock records by itself, with
  no person, to follow Plasma and the screens (a panel Plasma removed or
  lost, screens that changed, Plasma's panels put back after Plasma
  restarted); and a bar's Plasma widgets, whose own settings and Remove act
  in the bars' program (a widget removed from a bar during an update comes
  back after it). A panel Plasma lost during an update is made again only
  once the update has ended.
- **Quit.** Before the password is accepted, Quit stops the update first,
  then Arch Dock quits. During Update Now's second look on GitHub it waits
  until that look ends: the look asks GitHub up to three times, one after
  another, and gives up on a request only after 30 s in which no data
  arrives, so this can take more than 30 s (`arch-dock --quit` stops waiting
  after 10 s and says Arch Dock is still running, but Arch Dock still quits
  when the look ends). If the password turns out to be accepted just as Quit
  is pressed, before the update has stopped, the Quit is refused instead.
  Once the password is accepted, Quit is refused with a notice while the
  update installs and while Arch Dock restarts for it.
- **Qt.** Panel Studio's QML is no longer compiled against Qt's internal
  parts, and the package asks for at least the Qt it was built with. A
  pacman hook says, in at most one line, when the installed Arch Dock no
  longer fits the installed Qt or Plasma: after Qt, Plasma, layer-shell-qt
  or Arch Dock itself is installed or updated, it names a library one of
  Arch Dock's files needs and cannot find, or says Qt is now at another
  minor version than the one Arch Dock was built with. Arch Dock's bars hide
  only where this Qt has the window part they need; otherwise a bar's
  settings say so in one orange line where the hiding choice was.
- **The guide** (README, INSTALL.md) installs from a downloaded file, never
  from a web address. INSTALL.md quotes every line the Updates page and the
  pacman hook can show, with sample version numbers, and says what to do
  about each.
- **The daily look.** A look GitHub answered counts as the day's look,
  whatever it found; only a look that got no usable answer (GitHub could not
  be reached or answered with an error, or pacman or vercmp failed on this
  PC) is tried again at the next hourly check.
- **The release checklist** (`docs/RELEASE_CHECKLIST.md`, "Every release,
  from 0.1.1-55 on"): where the key and its backup live, how each release is
  made, signed, checked and published, and the list of things later releases
  must keep so that older buttons can still update.
- **Words new since the plan** (most came with the review's fixes; the owner
  has seen none of them yet): "Arch Dock could not check the release on this
  PC. Check that your home folder has free space, then try again." (before,
  this case said the release was not signed); "Arch Dock is restarting to
  finish its update. Quit again once it is back."; a notice titled "Arch
  Dock did not quit" when a Quit is refused; when Restart Arch Dock finds
  unapplied changes, "Apply them or discard them first: restarting Arch Dock
  closes Panel Studio."; the button "Show Titles", which turns the full
  notes back into their titles; and three lines of the pacman hook for a
  library that is missing: "Arch Dock cannot start with this system (… is
  missing). Ask for a rebuilt Arch Dock and install it by hand, as the
  releases page says.", "Arch Dock's Update button cannot install with this
  system (… is missing). Ask for a rebuilt Arch Dock and install it by hand,
  as the releases page says." and "Part of Arch Dock cannot start with this
  system (… is missing). Ask for a rebuilt Arch Dock; once it is published,
  Panel Studio > Updates installs it." (INSTALL.md explains all three.)
- **Changed from the plan's text** (for whoever reads the plan later): the
  finisher calls busctl with `--` before `call` (without it the notices
  never showed); its notice "Plasma did not come back" is sent once, only
  when something can show it (the plan's 20 s of tries could show it up to
  20 times), still before Arch Dock is started; while GitHub cannot be
  reached, the daily look is tried again every hour (the plan said at most
  once a day automatically); the updater keeps its own settings
  (`updates/…`) in Arch Dock's settings file itself, not through the panel
  settings, and never in profiles; the plan's two 30 s waits at the restart
  (for a change still under way, and for the finisher to stop Arch Dock)
  share one value written into the code, which the tests set shorter.

**What looks different.**

- Panel Studio's sidebar has a new last entry, Updates, with a dot while an
  update is ready, a restart is needed or Finish waits.
- While an update runs, Studio stays on Updates, and its other entries, OK
  and Apply do nothing when clicked. They do not look switched off: only the
  other entries' icons fade to grey (see Seen, not changed). Cancel still
  closes Studio. At the end Arch Dock, its bars and Plasma's panels blink,
  and Panel Studio closes for a moment and opens again on Updates.
- Whenever pacman installs or updates Qt, Plasma, layer-shell-qt or Arch
  Dock, its list of hooks shows "Checking that Arch Dock fits the installed
  Qt and Plasma...", and at most one more Arch Dock line when something does
  not fit.

Pictures (`evidence/BREAKAGE-FIX-S5/pictures/`, made-up version numbers, to
show each state): the sidebar before and after; the card in every state but
Stopping (Stopping is in the rehearsal's own pictures,
`r1b/refuse-term-8/01-stop-after-password-studio.png`); the "is ready" card
in the Classic, Alien Black and Alien Green themes; a bar's settings when
the bars can and cannot hide; and the "Arch Dock was updated" notice that an
account still on the old version gets after another account updated.

**Measured** (`evidence/BREAKAGE-FIX-S5/t8/summary.md`).

| | start commit (`de06356`) | with Change 2 only |
|---|---|---|
| Panel Studio opens: the average of three runs' medians, 20 openings each (Release builds, three alternating pairs) | 924 ms | 963 ms (+4 %; two runs of the same build differed by 42 ms) |
| Arch Dock's processor time from the start of each opening until 3 s after Studio showed, worked out the same way | 3437 ms | 3388 ms |
| Arch Dock idle, and with Studio open | 0.0 % | 0.0 % |

Change 2 is the one that compiles Panel Studio's QML to byte code only. As
the plan sets, this was measured on 27 November right after it, before any
of the updater was written; Studio's speed and idle use were not measured
again on the finished step, which also adds the Updates section. On the
finished code, in the rehearsal on a private test desktop, the new Arch Dock
had read the finisher's result and closed the update about 3.0 s after the
finisher started (earlier rounds 2.9 to 3.3 s; worked out from the files'
times in `r1b/update-8/`; the test's own clock, which starts only after its
"Restarting" picture, read 1.3 s). Nobody timed when the panels were drawn
again.

**Checks.**

- **An independent read-only review** in four parts (the root program, the
  signature and releases, the password window and the finisher, the backend
  and Studio), each finding checked by a sceptic told to refute it: 37
  findings, all confirmed, which are 34 different problems (two parts found
  the same restart problem, and three the same task code in one comment);
  the rehearsal found 3 more. A first check of the fixes (checkers, a reader
  looking for new problems, and sceptics) found 36 of the 40 fixed and 4
  only partly; after a second round of fixes, a second check (checkers and
  sceptics) found 3 of those 4 fixed. The fourth was missing tests for the
  root program's first steps: a third round made its signal test able to
  fail, and what still has no test is under Not proven here. The two checks
  also found 18 new problems in the fixes themselves; 17 are fixed, and the
  last (when Plasma's panels do not come back, the finisher waits about 20 s
  for its notice before it asks for Arch Dock) stays, as the plan sets (see
  Known, not changed). A further read-only check (34 agents) of the third
  round and of this report's first draft, made before the final runs, found
  one more in the code, now fixed: a bus call that previews a Plasma widget
  could still add it to a panel's list during an update. It also showed that
  two of the 18 had only been eased: when Plasma's panels did not come back,
  the finisher held Arch Dock's start back behind the notice (about 20 s, up
  to 2 minutes with a slow notice service) and could show the notice up to
  20 times. The notice is now sent once, so that wait is at most about 25 s.
  A last read-only check (17 agents) of the fixes that followed found that
  starting Arch Dock before the notice, as first tried, made the new Arch
  Dock say "Restarting…" and refuse Quit for those 20 s, so the finisher
  keeps the plan's order (the notice first, sent once, then Arch Dock); that
  the guide's network-use sentence left out the looks that Check for Updates
  and Try Again make; that a look which found a problem was repeated every
  hour although GitHub had answered; and some smaller test and comment
  points (`last-fixes-check-wf_b8062e7f-034.json`). All are fixed. A final
  read-only check (12 agents) of those fixes found that the hook would have
  sent someone whose Update button cannot install to the Update button (its
  installer now has its own line), two comments that said too much, and no
  test of the unreachable case; all fixed
  (`after-round7-check-wf_b070dec5-118.json`). It also found that Arch Dock
  is often back before the finisher asks for it (below, Known). The most
  serious ones (the owner would have met the first at every button update
  and the last on every visit to the Updates page; the other three only in
  rarer cases):
  - the restart after an install could never start on a real PC (the tool
    that starts it was not told which login it belongs to);
  - the finisher's notices never showed;
  - Quit during the download stopped the update but did not quit Arch Dock;
    the Quit stayed waiting, and Arch Dock quit unexpectedly later, when a
    later update was stopped or its password window was closed;
  - the root program's last check before pacman used an old reading of the
    installed version, so a newer one installed in between could be
    replaced;
  - the card's first line (what the card is doing, such as "Looking on
    GitHub…" or "Arch Dock X is ready", and Done's check mark) would never
    have shown in Panel Studio, because Studio builds the page while it is
    still hidden; even on a page built visible, it went for good after a
    problem, Restart needed or Finish.

  Records: `evidence/BREAKAGE-FIX-S5/review-wf_af54708a-627/`,
  `fix-verification-wf_2608c7a4-ac5/`, `round2-check-wf_15ef1b9e-799/`,
  `check-wf_43390a05-e85.json`.
- Besides the review, the tests and the rehearsal found problems while the
  step was built, all fixed: the root program's check-only mode could never
  find its folder, so the last check before signing would always have
  failed; the first release's lowest version, set too high, would have
  failed that check on this PC, which runs 0.1.1-53; a test package would
  have looked at the real GitHub after 5 minutes; the page never showed the
  Check step. The clean-root check's and the rehearsal's tools had a
  read-only review of their own before they ran: 39 of 46 findings
  confirmed, among them a clean-up step of the clean-root check that could
  have deleted files in this PC's own `/dev/shm`, which was fixed.
  `progress.md` names the main ones and their fixes; the full list was kept
  only in a temporary folder that is now gone.
- Focused tests, one at a time: update-manifest, release-source,
  update-download, update-package-check, update-installer, update-guard,
  studio-updates-page, update-helper, update-finisher, release-files,
  install-docs, qt-hook, and Studio's Updates section: all pass
  (`evidence/BREAKAGE-FIX-S5/focused-check-fixes-4/summary.txt`).
- Every new test against the code before this step (`de06356`): the guide
  check fails on the old README and INSTALL.md (9 failures and 7 errors);
  the Qt check finds 36 ahead-of-time imports and 4 of Qt's private ones;
  the release check fails 6 ways on the published 0.1.1-54; Studio's
  navigation test finds no Updates section; the source exporter's new case
  fails; the rest cannot build or run without the new code
  (`evidence/BREAKAGE-FIX-S5/tests-on-old-code/summary.md`). Of the last
  fixes' new tests, these fail on the code before their fixes and pass
  after: the finisher's cases for a slow and for a missing notice service,
  the guide's checks of the two restart lines and the hook's two lines, the
  guard check for the widget-preview bus call, and the daily-look test. The
  other new finisher cases guard what the old code already did right (the
  order, the result with a Quit record, where the options go) and pass on
  both (`tests-on-old-code/`, `tools/s5-old-code-c++.sh`).
- The release check (T6) refuses all four test packages: their root program
  trusts a test key, and 54.9 also names a Qt it was not built with
  (`final/t6.log`).
- Package smoke on the new test package, against the published 0.1.1-54: all
  562 files with their bytes and modes, removal that keeps the user's
  settings, the upgrade 0.1.1-54 to 54.1 with its settings recovery, and
  install, drawing, catalogs, optional 3D and uninstall pass
  (`final/smoke.log`, details in `smoke-final/`). An earlier smoke, on the
  first build of that test package, failed once in the installed folder
  check ("the dock could not be centred on the screen"); the same check
  passed in the build tree and in every later smoke, so it is taken for a
  one-off failure, not proven: its cause was not found, and the later smokes
  ran on rebuilt packages (`smoke-54.1/`).
- F1, a clean Arch root: the first install by the guide's line, the previous
  root program installing the next release, and the plan's 25 refusals, each
  with its code and reason: 42 of 42 checks (`final/f1.log`, each refusal's
  output in `f1-final/`).
- R1b, the button on private test desktops, every state and every failure
  run the plan lists (the card's other problem lines are left to the unit
  tests): 31 cases with 101 checks, all passed (`r1b/round-8.txt`, and
  `round-9.txt` for one case). In round 8 one case (stop-download) kept no
  records: the rehearsal's own teardown could stop before keeping them when
  a test process ended at the wrong moment. That tool is fixed, it now
  counts a case without checks as a failure, and the case passed 3 of 3 when
  run again. When Plasma's panels do not come back, the finisher sent one
  notice and then asked for Arch Dock (`r1b/plasma-not-back-8/`). The checks
  test what happened: no download or password window where none belongs,
  nothing installed, the version, the records and the bars unchanged, no
  program left running from a replaced file. The script reads no page's
  words: it checks words only in the bus answer to a profile change it sends
  during the download, in what `arch-dock --quit` prints when the Quit is
  refused, and in one finisher notice as the stand-in records it. Every case
  keeps a picture of its page, and for this round every one was looked at:
  22 cases are in the owner's sheets, and the other 9 cases' 12 pictures one
  by one. All but one show what the plan sets; for example, closing Studio
  while the password window waits ends the update, so Studio then opens on
  its usual page. The one that does not is "Stop just after the password":
  the page shows "Stopping the update…", then the ready card, where the plan
  sets Installing, then Found, because on a test desktop the stop cannot be
  refused (see Not proven here).
- R1a/R1c, the one-time update by hand from 0.1.1-53 to the new code, five
  runs: a bars-only account that logs out and in, also after 0.1.1-53 was
  stopped by a signal; the main account's line, also with a free panel; and
  a free panel and an edge panel through three Plasma restarts: 31 of 31
  checks passed (`r1-handover/round-final.txt`). In these runs the install
  is a switch of the files the test desktop sees (no pacman, no password),
  and the line's second half runs with stand-ins for pkill and systemctl.
  The real one-time line, with the signed file's checksum in it, is written
  at the package step and checked there as text only: no test runs it, so
  the owner's own run is its first.
- The final runs (round 8) ran before the last small changes: the hook's own
  line for the Update button's installer, two comments, and three test files
  (the unreachable case, the hook test's list of programs, the folder
  smoke's stand-in). Those are covered by the focused tests, the complete
  suite and the recheck on a fresh clone.
- Complete suite, one test at a time, on the final code: 154 of 156 passed
  in 54 minutes (`evidence/BREAKAGE-FIX-S5/suite-2.log`). The Star layout's
  travel check failed as in every step so far (`path-travel-smoke`, "an
  entry left the outline between slots", 13.8; from run to run 11.9 to
  15.8). `folder-interaction-smoke` failed once on a race in the test
  itself: its stand-in for the program that opens a folder wrote its note in
  two steps, so the test could read it half-written. The stand-in now writes
  the note whole; that smoke then passed twice, and `folder-anchor-smoke`,
  which uses the same stand-in, passed too (`suite-2-folder-*.log`). The
  five tests of this step that are not in the focused set
  (session-startup-metadata, qt-private-interface, source-exporter,
  qt-build-check, studio-navigation) passed in both complete runs. The first
  complete run, before the last fixes, had passed 155 of 156
  (`suite-1.log`).
- The rehearsal tools are not in the repository: they are in
  `/mnt/F/archdock-audit-2026-10-08/tools/update-rehearsal/`.
  `redo-final.sh` reruns the final runs in order and can resume at a step
  (the export, the four test packages, T6, the smoke, F1, the rehearsal, the
  bar pictures, the hand-over runs and the owner's pictures); it needs the
  Debug tree `build-codex-adrep/build` and
  `t/s5-verify/make-verification-packages.sh`, and a new full round needs
  the last round's outputs renamed first. `tools/s5-focused.sh` builds that
  tree and runs the focused tests. The release checklist asks for the
  rehearsal whenever the updater, the stop and start code or the restart
  part changes.

**Not proven here, and why.**

- The real password window, the root program running as root in its own
  system scope, the real signature check and the key the installed Arch Dock
  trusts can be shown only on the owner's PC, by the live check after
  0.1.1-55 is installed. That check is one harmless try: the root program
  checks everything, then refuses the version that is installed already, so
  pacman installs nothing, nothing restarts, and the finisher does not run.
  pacman's real install was shown in F1, in a clean Arch root without the
  system scope. The first real install through the button, with pacman in
  that scope and the finisher's real user unit, is the update from 0.1.1-55
  to the next release.
- The first half of the one-time line (the copy to a root-only folder, the
  checksum check, pacman on that copy and the removal) has never run: F1 ran
  the guide's plain install line, and the hand-over runs only the part after
  `&&`, with stand-ins. The line calls sudo, so no test can run it safely.
- Every package checked here is a test build: 0.1.1-54.1, 54.2, 54.3 and
  54.9, made from this code with made-up versions and a test key, never
  published, and never installed in this PC's own system, which still runs
  0.1.1-53 (pacman installed them only inside the smoke's and F1's throwaway
  roots). No package can pass the release check yet: there is no release key
  until the package step.
- On private test desktops the stop signal cannot be refused as a root
  process refuses it, so "Stop just after the password" shows "Stopping…"
  there; the unit test covers the real case (Installing, then Found).
- Some fixes have no test that would fail if they were undone, and were
  checked by reading the code: the root program resetting its priority (that
  needs real root to test) and clearing the setting that would end it
  together with the password program; its 10-second limit when it looks for
  a program holding pacman's lock; Arch Dock no longer crashing when the PC
  has run out of open files, processes or memory just as Arch Dock starts
  the password program (the page now says "The password window could not
  open"); Arch Dock no longer waiting up to 30 s to exit on a stop signal
  during the install (it still can in the few milliseconds after the
  password is accepted and before Arch Dock reads that it was); the memory
  given back after a stopped or failed update; and the order of the root
  program's last checks before pacman (it reads the installed version again
  only after pacman's check of the needs and its two trial runs). The root
  program's code 17 (not enough room) is run by no test either.
- The bars' "cannot hide" state is shown with a stand-in for the bars
  program that answers "cannot hide". No Qt without the bars' window part
  exists yet, so the bars' own check has only been seen answering "can
  hide".
- GitHub's source checks run four of the new tests, but only for a release
  tag, a pull request or by hand, never for a push to main; they first run
  on GitHub when the 0.1.1-55 tag is pushed, on Ubuntu rather than Arch.

**Known, not changed, and why.**

- If Plasma's panels do not come back after an update, the finisher waits up
  to 20 s for something that can show its notice "Plasma did not come back"
  (as the plan sets; at most about 25 s with the answer). Arch Dock is
  usually back already, because its window watcher in KWin starts it at the
  first window event, but while the finisher waits its Updates page says
  "Restarting Arch Dock and Plasma's panels…" and Quit is refused; then the
  card says that Plasma's panels did not come back. If Plasma comes back by
  itself meanwhile, the notice and the card still say it did not (the plan
  accepted this). Round 1 of the rehearsal showed the early start
  (`r1b/update-1/`); the plasma-not-back case cannot, because its stand-in
  closes no windows.
- In Finish (Plasma's panels still to restart), a newer release that can be
  installed takes the card's place. If that update is then stopped or fails,
  Finish does not come back on the card. It comes back at Arch Dock's next
  start only if the update ended before its copy of the settings was made;
  right after that copy, before a last look at pacman's lock and the
  password window, that update's own record replaces Finish's, nothing
  offers the restart again, and logging out and in finishes it. This needs
  an update whose restart was missed, then a newer release, then a failure;
  it is left as it is.
- What the key does not protect (accepted on 27 November): the signature
  stops anyone without the key file (someone who got into the GitHub account
  from elsewhere, or a file changed on its way) from getting the button to
  install anything the key did not sign. Whoever controls the GitHub account
  can still make every button offer an earlier signed release that is newer
  than that PC's version, or keep every button from offering updates;
  two-step sign-in guards against that. The signature does not stop a
  harmful program already running in the owner's account: it could read the
  key file and sign an update of its own, and with the GitHub sign-in kept
  on this PC put it out as the newest release, which every PC's button would
  then offer. The key cannot expire or be withdrawn: if it were lost or
  stolen, every PC would need one update by hand to a build with a new key.
  This PC has one disk, so a failed disk would lose the key and its backup
  unless a further copy is kept off the PC.
- The plan's other limits stand (plan, "risks"): a shutdown during an
  install asks pacman to stop at a safe point, and only a power cut or a
  forced kill can still leave its lock behind (the card's lock line points
  to Copy Details, which, like INSTALL.md, has the steps that clear it); the
  button asks GitHub in one fixed way, checked at each release; the button
  never goes back to an older version (INSTALL.md says how, by hand).

**Seen, not changed** (both older than this step).

- Panel Studio shows raw renderer names: the row under the preview reads
  "Renderer: procedural2d" on the new-panel page, and the same row stands
  under the preview on Overview, Icons, Icon Tiles and Pedestals; every
  preset card has a line such as "Renderer: skinned2d, falls back to
  procedural2d · Theme: …" and the bare name under its picture, as do the
  decoration cards on Panels > Appearance.
- Studio's switched-off buttons look like working ones: Apply with nothing
  to apply, and during an update OK, Apply and the other entries (only the
  entries' icons fade), look as usual.

**For the owner to decide.**

1. Remove these raw renderer names (against the rule of no raw diagnostic
   rows), as a small fix before the package? Recommended: yes.
2. Make Studio's switched-off buttons and entries look switched off?
   Recommended: yes.
3. When Plasma's panels do not come back after an update, show the card's
   line at once instead of "Restarting…" for up to about 25 s (the finisher
   writes nothing after that point, so Arch Dock can trust its result early;
   Quit and Restart would still wait until it ends)? Recommended: yes, as a
   small fix before the package.

**Next.** The commit, the fresh-clone recheck and Report 2. Then, before any
package, the panel-number piece. Then the 0.1.1-55 package, in the plan's
order: the owner chooses two folders, and the key and its one backup are
made there; the release commit and tag; the package built and checked with
the real key; the owner runs (or allows) the one signing command; the owner
installs 0.1.1-55 by hand with the line written for it; the live check;
then, each only with the owner's OK: the owner confirms two-step sign-in on
the GitHub account, and immutable releases are switched on for the
repository (a release published before that would stay changeable); only
then is the release published on GitHub, and a check confirms that it is
immutable; afterwards the notes of the old releases point to 0.1.1-55.

(30 November: 0.1.1-55 was installed by hand and never published; 0.1.1-56
became the first release published with the Update button, and the old
notes point to 56. The release checklist records how.)

### Report 2

Fresh clone of `origin/main` at `6a93781`, built with one job (1969 s),
the step's tests one at a time: 20 of 20 passed in 15 minutes (the update
tests, the guide, hook, Qt and Studio navigation tests,
`panel-window-capability-test` with Studio's Updates section, and the two
folder smokes whose stand-in changed). All 1132 committed files are the
same in the clone and the workspace. Logs:
`evidence/BREAKAGE-FIX-S5/recheck/`.

### Follow-up: the owner's answers (28 November)

The owner chose all three small fixes that Report 1 offered for before the
package.

**What changed.**

- **No renderer names in Panel Studio.** The row under the preview no
  longer shows "Renderer: …", nor the orange "Fallback: …" line with a raw
  code. On panel preset cards that line keeps only "Theme: …", on icon
  preset cards only whether reduced motion is supported, and the bare name
  under every preset card's and decoration card's picture is gone. A preset
  tried on the desktop in its safe fallback now says why in plain words
  ("Safe fallback: its 3D resources could not be loaded.") instead of a
  renderer's name and a code.
- **Switched-off buttons look switched off.** Studio gave the words of its
  controls one colour for every state, so switched-off ones looked like
  working ones. The colour is now set for working controls only, and
  switched-off words take the UI theme's faint colour, in all seven themes:
  Apply with nothing to apply, OK and Apply while an update runs, In use on
  UI Themes, and every other switched-off button, box and check box. While
  an update runs the other sections' names in the sidebar fade too, and a
  bar widget card that cannot be chosen fades. The edited panel's own place
  button keeps its look: it shows the current choice. Inside the settings
  form, which is switched off only while a profile is being applied, the
  switches, sliders, colour swatches and the decoration catalogue keep
  their look too (the owner asked about buttons and entries).
- **Plasma's line at once.** When Plasma's panels do not come back after an
  update, the Updates page shows "Plasma's panels did not come back after
  the Arch Dock update. Log out and in." as soon as the finisher has written
  it, instead of "Restarting Arch Dock and Plasma's panels…" for up to about
  25 s, and Studio opens on Updates then. Until the finisher's last step has
  ended, Restart Arch Dock is hidden and Quit is refused with a new line,
  "Arch Dock is still finishing its update. Quit again in half a minute."
  (INSTALL.md explains it); then the button appears. A result left by an
  earlier finisher in the same login is removed before the next finisher
  starts, so it can never answer for it.

**Before and after** (Panel Studio drawn offscreen, which leaves out icons;
`evidence/BREAKAGE-FIX-S5/followup/pictures/`):

- `followup-renderer-names.png`: the row under the preview, a panel preset
  card, an icon preset card and a decoration card.
- `followup-switched-off-classic.png`, `followup-switched-off-alien-white.png`
  (the light theme): the sidebar and the footer while an update runs, the
  footer with nothing to apply, In use and a working Use this theme.
- `followup-plasma-line.png`: the Updates card just after Plasma's panels
  did not come back, and once the finisher has ended (made-up version
  numbers).

**Checks.**

- A read-only design check before the change (four agents:
  `followup-design-wf_023ebd53-559.json`) and a read-only review of the
  change, each finding checked by two sceptics (32 agents): 11 confirmed,
  3 refuted (`followup/review-wf_b1b86228-1fc.json`). The two that mattered:
  the preview bar's new plain-words line had no test, and the contract's
  check of the bar could not fail for it; the bar now has its own test and
  its own check. The rest were small: a test name, a moved comment, two
  comments, the guide's wording for the new Quit line, two CHANGELOG lines
  that said more than was done, and the preset-card test now also reads
  every word a card shows.
- Tests: the preview contract now forbids renderer names on the preview,
  the cards and the preview bar; the preset browser test checks the card
  lines without them; the theme test checks that faint words stay readable
  on buttons, boxes and the sidebar; a new capability test checks the
  switched-off and working colours in all seven themes and the sidebar
  during an update; the next start's table, two new installer cases (the
  line while the finisher ends; an old result), the Quit test with Plasma's
  line, and the Updates page test pin the third fix. On the code before the
  follow-up these tests fail, except the theme test (no colour changed) and
  the installer cases, which cannot build there
  (`followup/old-code-summary.txt`, `followup/old-code-review-*.log`).
- The follow-up's tests one at a time: 16 of 16 passed
  (`followup/tests-2/summary.txt`). Complete suite, one test at a time: 155
  of 156 passed in 54 minutes; the Star layout's travel check failed as in
  every step (13.8) (`evidence/BREAKAGE-FIX-S5/suite-3.log`).

**Seen, not changed.** When an imported decoration package is refused, the
Decoration package row on Panels > Appearance shows the package check's own
message, which can name a renderer (for example "true3d requires a declared
mesh asset"). That is the error text of a refused import, older than this
step.

**Report 2 of the follow-up.** Fresh clone of `origin/main` at `5961348`,
built with one job (2064 s), the follow-up's tests one at a time: 16 of 16
passed in 13 minutes, and all 1132 committed files are the same in the clone
and the workspace. Logs: `evidence/BREAKAGE-FIX-S5/followup/recheck/`.

## Panel numbers are never given out again (29 November)

The owner chose this part of audit finding 72 for before the package (26
November) and, on 29 November, answered its one question: a saved profile
keeps its panels' numbers. It answers Step 1's open point about numbers
that are given out again.

Every panel Arch Dock makes has a hidden number: free-1, free-2 and so on
for free panels, panel-1, panel-2 and so on for edge panels and bars.
Panel Studio shows the panels' own names, such as "Circle 2", not these
numbers; Bottom, Top and Side, and the panels that a preset's trial or an
imported profile brings, have fixed marks that carry no number.

### Report 1

**What was wrong.** A new panel got the lowest number no panel had at that
moment, so a number came back as soon as its panel was gone. A widget that
a removed panel left behind in Plasma (one Plasma kept, or one that came
back with Plasma's Undo) then carried the number of a newer panel: it
showed that panel, and on a screen edge its Remove Panel removed it (Step
1's check against this covers free panels only: an edge panel's widget
carries no hidden mark of its own panel). Bring back of a removed panel
also took the lowest free number, often the removed panel's own, so the
widget the removal left behind showed the panel brought back. On private
desktops with the owner's own Arch Dock data, the code before this piece
gave a new free panel free-2 three times running, and a new edge panel
panel-1 three times, each after the one before had been removed.

**What changed.**

- A new panel's number is one past the highest number of its kind that
  Arch Dock has ever given out or can still find. Free panels count on
  their own; edge panels and bars share one count.
- The highest number given out is written down before the panel itself is
  saved, in a file of its own (panel-numbers.json in Arch Dock's data
  folder). It is outside the settings file and outside the configuration
  backups, so restoring a backup cannot lower it (Plasma's widgets do not
  go back with a restore). If a shortcut to another file is put in its
  place, Arch Dock does not follow it: it reads nothing from it and writes
  a real file instead.
- The file alone is not trusted. Every new number is also above every
  number still written in Arch Dock's saved files (the removed panels, the
  notes Arch Dock keeps while it applies a profile or tries a preset, the
  saved profiles, the backups' settings and profiles, the theme folders,
  the old panel list) and above every number Plasma still shows on an Arch
  Dock panel or widget. Plasma is asked once, read only, just before each
  new panel. A lost, damaged or edited file therefore cannot bring back a
  number that is still written in those files or shown by Plasma. The
  first panel made after the update already skips them all: with the
  owner's data, the first new free panel was free-24, because free-23 is
  still written in one of their configuration backups.
- A panel whose making fails after its number was written down keeps that
  number used up; gaps in the numbers do no harm.
- New: no panel is made while its number cannot be written down (Arch
  Dock's data folder cannot be written), and Bring back is refused then
  too; before, that stopped nothing. While Arch Dock cannot read its saved
  panels, edge panels and bars are now refused as well, as free panels
  already were; before, they were made without being saved, and after the
  next start Arch Dock no longer knew their Plasma panel.
- Profiles are unchanged: applying a profile puts its own panels back under
  their own numbers, and no new panel takes a number a saved profile holds.
  Bring back still makes a new panel the usual way, so it now gets a number
  never used before (before, that was often the removed panel's own).

**Checks.**

- A read-only design check before the change (four reports and the plan,
  `evidence/PANEL-NUMBERS/design-wf_a58cae5e-362.json`), a read-only
  review of the change (four reviewers, a sceptic for each area's findings
  and a completeness critic, 8 agents,
  `evidence/PANEL-NUMBERS/review-wf_c991ffdc-460.json`) and a read-only
  check of this report (3 agents,
  `evidence/PANEL-NUMBERS/report-check-wf_757e6ae0-653.json`). The review
  had 6 findings: 4 confirmed, 2 refuted; the critic found nothing missing.
  Fixed after it: the new CHANGELOG line and Step 1's older one beside it
  (which said a leftover widget cannot remove another panel, true for free
  panels only), a preset's trial free panel in the tests, and the lifecycle
  test, which now checks each place where Plasma can show a number on its
  own. The report check found wrong figures and paths, claims that went
  too far and developer words; this report is the corrected one. Left as
  it is: see "Seen, not changed".
- New tests. For the numbers file and the search: what counts as a number
  (fixed marks, the hidden marks of free panels' widgets, "free-0",
  "free-007", ten digits), the saved numbers (missing, good, a shortcut to
  another file, a folder, too big, unreadable, broken, negative, a
  fraction, too high), raising never lowers and keeps the other count, a
  shortcut is replaced and never written through, every saved place is
  found on its own, a backup's themes and presets are not read, shortcuts,
  files over 8 MB and unreadable files are skipped and named, and at most
  4,096 files are read. For the panel list: never again, also after a
  restart; one count for edge panels and bars; each saved place on its own
  with the numbers file gone; a saved number lowered by hand, broken or
  higher; panels without a number; the highest number; saved panels that
  cannot be read; profiles (a saved one, one put back, an imported one);
  Plasma's numbers; a restore. Changed tests: a panel given up or refused
  while being made keeps its number used up; a removed free panel's number
  is not given out again, also after a restart; Bring back of a bar gets a
  new number and a profile saved before the removal stays as it was; a
  made-up number for a panel that does not exist ("panel-404", which would
  one day exist) became one that can never be a number. The lifecycle test
  on a private desktop: a widget left behind by a removed free panel does
  not stop Bring back and never shows the panel brought back; numbers stay
  used over Arch Dock's restart; and Plasma's numbers are skipped, each
  place on its own (a free panel's widget on the desktop with free-9, then
  free-10; an edge panel's widget on the desktop with panel-11, then
  panel-12; a Plasma panel's own Arch Dock mark with panel-26, then
  panel-27; a dock widget in that panel with panel-46, then panel-47). The
  profile test on a private desktop: applying the same profile again keeps
  every number and widget, and a widget left behind with a profile panel's
  number, marked as another panel's widget, stops the apply before
  anything changes (this had no test).
- On the old rule (this piece's files with the numbering put back to the
  lowest free number, nothing written down): 11 of the 12 new or changed
  panel list cases fail; the one that passes checks that panels without a
  number, such as Bottom or a trial panel, do not push the count up, which
  was already so before. The Studio backend's test fails at the Bring back
  check (`evidence/PANEL-NUMBERS/old-rule/`), and the lifecycle test stops
  where the number should have been written down
  (`evidence/PANEL-NUMBERS/lifecycle/old-rule-1.log`). The profile test's
  two new steps pass on the old rule as well: they guard what this piece
  must not change.
- The piece's tests one at a time: 8 of 8 passed
  (`evidence/PANEL-NUMBERS/tests-1/`), and the panel list's test again
  after the review's fixes (`tests-2/`). The lifecycle test passed in full
  twice: before the review's fixes (219 s), and in its final form with the
  four places above (226 s) (`evidence/PANEL-NUMBERS/lifecycle/`). The
  profile tests passed (`evidence/PANEL-NUMBERS/profile-matrix/`).
- Speed, on private desktops with the owner's Arch Dock settings and data,
  the code before this piece against this piece, three alternating pairs,
  each adding and removing a free panel and an empty edge panel three times
  (`evidence/PANEL-NUMBERS/speed/summary.txt`). Adding a free panel took
  480 ms before and 511 ms now (average of the second and third rounds; the
  first round takes about 1.6 to 1.7 s with either code, 1.69 s before and
  1.60 s now). Adding an edge panel took 707 ms before and 729 ms now
  (average of all nine rounds; 692 and 741 ms over the second and third
  rounds alone). So a new panel takes a few hundredths of a second longer
  (about 0.02 to 0.05 s): the question to Plasma, the search of the saved
  files and the one written file. The owner's data folder holds about a
  dozen such files (about 1.3 MB together); searching 4,096 small test
  files, the most it reads, takes under a fifth of a second, writing them
  included (`evidence/PANEL-NUMBERS/worst-case-search.txt`). The owner's
  own files were unchanged after every run.
- Complete suite, one test at a time: 156 of 157 passed in 55 minutes; the
  Star layout's travel check failed as in every step (by 16.4 this time;
  earlier runs measured from about 12 to 16)
  (`evidence/PANEL-NUMBERS/suite-1.log`).

**Seen, not changed.**

- When Bring back of a free panel fails before Plasma is asked to add it
  (no number can be written down, every number is taken, or the saved
  panels cannot be read), Panel Studio says "Plasma did not add the panel
  to the desktop. Try again." That wording is older than this piece (it
  already showed when the saved panels could not be written), and this
  piece leaves Bring back's own code as it was. Edge panels and bars say
  "The panel could not be added. Try again."

**What remains of finding 72.** From now on no number is given to a second
panel, so a widget left behind by a panel removed from now on does not
take a newer panel for its own (but see the first two risks). A leftover
widget still shows an empty panel (on an edge, the shared launchers and
open applications), does not say it is left over, and stays until it is
removed in Plasma's edit mode (its own Remove Panel says to do that).
While it carries a number a saved profile holds, applying that profile is
refused with "Profile action failed (profile-foreign-host-conflict)." (now
tested). Fixing those is parts 2 and 3 of the audit's plan, which were not
chosen.

**Risks.**

- A widget left over from before this update that already carries the
  number of a panel made since (the old rule gave that number out again)
  still shows that panel, and on a screen edge its Remove Panel still
  removes it: an edge panel's widget has no hidden mark of its own panel
  to check (part 2 of the audit's plan). This piece only stops new cases.
  On the owner's PC no panel has a number now (only Bottom, Top and Side),
  so none of their leftovers shares one.
- A leftover widget whose number Arch Dock has forgotten (one from before
  this update, or one whose number only a lost numbers file remembered)
  can still meet one new panel with its number, if Plasma does not list
  the widget at that moment (Plasma not answering, or the widget waiting
  in Plasma's Undo).
- Profiles saved before this change can hold a number that was later given
  to another panel under the old rule; applying them still takes that panel
  for the profile's own. This piece only stops new cases.
- Numbers only grow: Arch Dock's log shows free-37 rather than free-1. At
  999,999,999 no more panels are made, which only a file or widget
  carrying such a number on purpose could cause.

### Report 2

Fresh clone of `origin/main` at `b3df165`, built with one job (1896 s), the
piece's tests one at a time: 10 of 10 passed in 11 minutes, and all 1135
committed files are the same in the clone and the workspace. The lifecycle
test passed in full on the clone as well (225 s). Logs:
`evidence/PANEL-NUMBERS/recheck/`, `evidence/PANEL-NUMBERS/lifecycle/recheck-1.log`.
