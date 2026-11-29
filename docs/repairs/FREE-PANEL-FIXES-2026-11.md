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
