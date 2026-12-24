# Bug scan before the update after 0.1.1-56 — December 2026

Every part of Arch Dock was read for faults in fourteen areas, on the state
of 23 December 2026 (commit 2146450). Each finding was then checked in the
source by a second reading that tried to refute it. 82 findings came in; 81
were real and one was refuted. All 81 are corrected, with two more met on
the way. Most were in the released version too.

One finding was refuted: on a segmented 3D edge panel with the Twin Plasma
Blade, icons on the shorter blade were said to come out ahead of their
light. They do not.

## In short

| Reading | What was read | Corrected |
| --- | --- | --- |
| 1 | Every part of the program, in fourteen areas | 83 |
| 2 | The corrected program and the new plasma look, in full | 22 |
| 3 | What a person does: settings, dock, bars, saving | 28 |
| 4 | The order in which things happen, extreme numbers, installs | 19 |
| 5 | What the documents and messages promise, bad input, rare pairs | 52 |
| 6 | The way from 0.1.1-56, everyday use, long runs | 17 |
| 7 | The corrections, Panel Studio's states, every layout | 28 |
| 8 | The corrections, the first hour with the update, folders | 14 |
| 9 | The corrections of the eighth round | 4 |
| Pictures | Every flat and 3D shape next to 0.1.1-56 | 6 |
| 10 | The corrections since the ninth reading, twice | 5 |
| 11 | The last corrections once more, and every folder opening as drawn | 12 |

The numbers are those of the entries below, 290 in all. No serious fault
turned up after the third reading. The last ones a user is likely to have
met, in opened folders, were found by measuring them as drawn and not by
reading; none is known to be left.

The whole test set ran on the released program (23b9afa) on 24 December,
shared between three test machines that draw in software: all 167 tests
passed at the first try, 32 of them on a private desktop of their own. The
3D checks also ran on the owner's graphics card while the looks were being
corrected. The package was checked against 0.1.1-56 in a system of its own;
that check stopped five times at faults of the tests themselves, corrected
there, and then passed whole. The program was not changed for it.

## Places of panels

### A spot dragged in Plasma is saved wrongly for a panel that stands after a grown one

What happened: The saved Offset is counted from a usual place that uses A's
set length: 566 - (8+300+8) = 250 instead of 50. The placement counts A by
the length it shows, so B is then put at 8+500+8+250 = 766, 200 px from
where the user left it. docs/KNOWN_LIMITATIONS.md says the length counted
is the one the earlier panel shows. Panel Studio's Offset range uses the
same wrong usual place: its lower limit is -316 where -516 is needed to
reach the corner. The test plasmaEditsOfTwoPanelsOnOneEdgeAreKept only
covers panels that have not grown.

Correction: planEdge (src/PanelPlacement.cpp/.h) now also gives each
panel's usual place (EdgePlanEntry::usual).
PanelWindow::usualNativePanelOffset reads it from nativeEdgePlan, so a
dragged spot and the Offset range are counted from the length the earlier
panels show, not their saved length. After Plasma's edit mode closes,
takePlasmaPanelEdits waits until the earlier panels show their settled
length again: new earlierPanelsSettled, tries every 100 ms, at most 1 s.
After such a wait the edge is planned again.

Note: The placed panel's own Offset is counted as 0 when its usual place is
worked out, so that place does not move with the Offset itself. Without a
known screen the old edgeOffset is still used.

Checks: tests/PanelPlacementTest.cpp edgePlanTellsEachPanelsUsualPlace;
tests/PanelWindowCapabilityTest.cpp aSpotDraggedPastAGrownPanelIsKept (2
rows) and a new row in plasmaPanelsStandPastEarlierOnesAtTheirEnd_data;
both capability tests run in panel-grows-test (CMakeLists.txt, TIMEOUT 300
-> 600).

### What a panel needs with a look or icon size picked in Panel Studio is not planned again after Apply

What happened: Plasma's panel is not made thicker after Apply, so the
decoration stays drawn smaller than it should be. In the same way, larger
icons or spacing do not make a later panel at that corner move on, or a
panel that must move back into free room do so. It lasts until some dock
report or Plasma panel window changes. The comment at
PanelWindowNativePlacement.cpp:645 expects the panels to be placed again
once the editing is taken; no code does that for a Studio draft.

Correction: src/panel/PanelWindowSettings.cpp starts m_edgePlanTimer after
m_studioDraftHost is dropped in commitPanelSettingsDraft (Studio's Apply).
The same is done in clearPanelSettingsPreview (Cancel, or closing Studio).
An edge left unplanned while the draft was shown is planned right after.

Checks: tests/PanelWindowCapabilityTest.cpp: extended
aTallDecorationMakesItsPlasmaPanelThicker (Apply) and
plasmaPanelsMoveOnWhenAnEarlierOneGrows (Cancel).

### After a Plasma restart a panel's own new window counts as something in its way

What happened: The dock report kept from before the restart still names the
old window id. The panel is taken as matched to its window, so its new
window is counted as another panel standing on its edge. The plan then
moves the panel out of its own way. Trying the plan's middle branch as a
small function for a centred 720 px panel on a 1920 px screen gave offset
1192, then 464, then 1192 again, without settling. Each step is written to
Plasma. It ends when the dock sends its first report. How long that gap
lasts was not measured; docs/KNOWN_LIMITATIONS.md says the panel shows
before its widgets have loaded.

Correction: PanelWindow::nativeEdgePlan
(src/panel/PanelWindowNativePlacement.cpp) counts a dock's reported window
as matched only if KWin still knows that window. After a Plasma or KWin
restart, a panel's own new window is therefore no longer taken for a
foreign panel standing in its way.

Checks: tests/PanelWindowCapabilityTest.cpp
aPanelsNewWindowIsNotInItsOwnWay, in panel-grows-test.

### With several screens a panel can be put on a different screen than the one chosen

What happened: Arch Dock writes the screen's index in Qt's list,
QGuiApplication::screens(), into Plasma's panel.screen. Plasma numbers its
screens in its own output order, primary first. When the two orders differ
the panel goes to the other screen. Reading panel.screen back gives the
same number, so no error is shown, and the edge plan then uses the wrong
screen's size. The Arch Dock side is confirmed in the source. For the
Plasma side, the installed plasmashell contains OutputOrderWatcher while
Qt's Wayland client library contains no kde_output_order_v1; Plasma's
source was not available here and no two-screen run was made.
docs/PLATFORM_MATRIX.md:243 already notes that KScreen's order differed
from Qt's.

Correction: New PlasmaPanelAdapter::screenShowing asks Plasma which of its
screens covers a given area. PanelWindow::plasmaScreenNumber and
screenIndexFromPlasma (src/panel/PanelWindowScreens.cpp) translate between
Qt's and Plasma's screen numbers. They are used where a panel is placed, in
askPlasmasOwnPanelEdges and occupiedScreenEdges, and for free panels'
hosts. With one screen nothing is asked.

Note: The forward direction needed it too, in createConfiguredFreePanelHost
(desktopForScreen). It passes Qt's number to Plasma as well, so it is
translated there too; otherwise the check on the way back would fail.

Checks: tests/PlasmaPanelAdapterTest.cpp aScreenIsFoundInPlasmasOwnOrder
runs the script in Qt's script engine with swapped screens. The same script
gave the right answer in node. No test covers the whole path with two
screens.

### The last recovery pass is lost when an earlier one is still waiting for Plasma

What happened: The timer marks the recovery as no longer due and returns
because a pass is active. Nothing starts it again. Only this last pass may
make a missing panel again, put a lost dock widget back, or make a new
installation's first panel, and only it emits nativePanelRecoveryFinished.
These stay undone until the next change that schedules a recovery.

Correction: The body of the recovery timers moved to
PanelWindow::attemptNativePanelRecovery (src/panel/PanelWindowScreens.cpp).
If the last pass falls due while an earlier one still waits on Plasma, it
tries again every 200 ms instead of being dropped. m_nativePanelRecoveryDue
stays set until that last pass really begins, and
nativePanelRecoveryFinished always follows it.

Checks: tests/PanelWindowCapabilityTest.cpp
theLastRecoveryPassWaitsForASlowPlasma, with a new beforeAnswering hook in
the stand-in shell; added to plasma-own-edge-test in CMakeLists.txt. It
checks that the last pass runs, not that a missing widget is put back. It
takes about 7 s.

### A panel move that falls due during an update is not made up when the update stops without a restart

What happened: The move is dropped. The panel's icons stay squeezed, or the
neighbour is not moved, until the next changed dock report or Plasma panel
window. The other cases that only delay the plan start the timer again;
this one does not. decideEdgeRoomAgain drops its decision in the same way.

Correction: The PanelWindow constructor (src/panel/PanelWindow.cpp)
connects ArchDockUpdates::changed to a lambda that remembers whether
UpdateHold was on. When the hold ends without a restart it starts
m_edgePlanTimer and m_edgeRoomTimer. The comment in planEdgesAgain now says
so.

Checks: tests/PanelWindowCapabilityTest.cpp
plasmaPanelsMoveOnWhenAnEarlierOneGrows, extended: the first panel grows
while an update holds changes, and the second moves on once the hold ends.
The room decision after an update has no test of its own.

### The room decision wakes Arch Dock every 0.7 s while a profile recovery waits for the user

What happened: decideEdgeRoomAgain starts its 700 ms timer again each time
for as long as profiles are busy, which has no end until the user acts.
planEdgesAgain simply returns in this state and is started again when
profiles settle. The case is rare and the cost is small, but it is a
wake-up without end while idle.

Correction: PanelWindow::decideEdgeRoomAgain
(src/panel/PanelWindowNativePlacement.cpp) returns without starting its
timer while profileBusy(). m_edgeRoomTimer is started beside
m_edgePlanTimer once profiles settle (src/panel/PanelWindow.cpp).
edgeRoomDueForTesting was added to PanelWindow.h for the test.

Note: The profileBusy() check stands before the restart condition, not
after it. An ended Plasma edit also waits for profiles and is part of that
condition, so checking later would leave the timer running on without end
in that case.

Checks: tests/PanelWindowCapabilityTest.cpp
plasmaIsAskedAgainWhichPanelKeepsTheEdgesRoom, extended with a blocked
profile recovery. The interrupted-apply record moved from
plasmaEditsWaitForProfilesNotForUpdates into the shared helper
writeCutShortProfileApply.


## Plasma panels and settings

### A panel brought back from Removed panels keeps parts of the preset chosen for new panels

What happened: The panel does not come back as it was. Settings that a
record holds only when they are set (rendererTier, completeThemeId,
panelThemeId, the 3D, stand and hologram settings, offset, lengthMode, the
icon style, the preset origin and others) are missing from the kept record
of a plain panel, so the preset's values stay. A plain panel comes back
wearing the energy frame theme, or with the preset's 3D look. The call
still reports success and deletes the kept copy, so the original settings
are lost.

Correction: A panel brought back no longer gets the default preset's values
over its own. In src/panel/PanelWindowNativePanels.cpp and
src/panel/PanelWindowBars.cpp the slots createNativePanel and createBar now
call the private addNativePanel and addBar; bringBackRemovedPanel uses
these with the saved screen, and then no preset defaults are applied.
createFreePanelTransaction (src/panel/PanelWindowFreePanels.cpp) got a
private parameter for the same purpose. Commit 58d8756, shared with
plasma-2.

Checks: tests/PanelWindowCapabilityTest.cpp:
presetDefaultsDoNotRewriteExistingInstances extended (a plain bar brought
back with a default preset set has its old settings).

### Bring back puts an edge panel or bar on the first screen, not the one it stood on, and checks the wrong screen for room

What happened: The panel's own screen setting is dropped without a word and
the kept copy is deleted, so the setting is lost. Or Bring back is refused
because of a panel on another screen, although the edge the panel stood on
is free. The room check uses the old global monitorIndex while the panel is
always made on screen 0, so where monitorIndex is not 0 the check and the
creation look at different screens. A free panel brought back does keep its
screen.

Correction: bringBackRemovedPanel (src/panel/PanelWindowNativePanels.cpp)
finds the saved screen by its own id with screenAreaFor. It checks for
occupied edges on that screen and writes screen and screenId to the record
before Plasma makes the panel. A free panel is made on the screen found the
same way. A bar or edge panel whose screen is away keeps that screen's id.
Commit 58d8756.

Note: A free panel whose screen is away gets the id of the screen its
widget really stands on, because the free panel controller sets it so.

Checks: tests/PanelWindowCapabilityTest.cpp: barsFollowTheirRecords
extended (the id of a screen that is away is kept); new
removedPanelsComeBackToTheirOwnScreen. It needs two screens, so there is a
new ctest entry two-screens-test (same test program) and
tests/data/offscreen-two-screens.json. For free panels on two screens there
is no test.

### If Plasma goes away while a panel is being made, that panel can never be shown again

What happened: The record is saved with nativeRecoveryError
'candidate-rollback-failed', and from then on every attempt to make the
panel is refused, also after restarts of Plasma, Arch Dock and the
computer, and also when the user switches the panel on themselves. Nothing
ever looks whether the leftover panel still exists, and its token was only
in memory, so it cannot be found later either. The three built-in panels
cannot be removed and made new, so such a panel stays unusable unless a
profile or backup is put back. docs/plasma-lifecycle.md says another
automatic candidate is held back, but not that this never ends or that it
also refuses the user.

Correction: PanelRegistry::recordNativePanelRecoveryFailure
(src/PanelRegistry.cpp and .h) can keep the ownership token of a half-made
Plasma panel, so the next recovery pass finds that panel again. For records
without a token, src/panel/PanelWindowNativePanels.cpp asks Plasma, once
its desktops are loaded, how many panels name this panel id. It makes a new
one only when the answer is certainly 0. Commit 6a9aeae.

Checks: tests/PanelRegistryTest.cpp: persistsNativePanelRecoveryOutcomes
extended. tests/PanelWindowCapabilityTest.cpp: new
aPanelLeftHalfMadeIsShownAgain, in the ctest entry switched-off-panel-test.

### D-Bus addKdeWidget, setNativePanelType and createNativeKdePanel put a switched-off panel on the desktop, which is deleted again about 5 seconds later with the widget just added

What happened: A Plasma panel appears although the panel is switched off,
the widget is put on it and the call answers true. The recovery's last pass
then removes the whole Plasma panel with the widget, while the record's
kdeWidgets still lists it. In the last release the switched-off panel was
only hidden and kept the widget.

Correction: The slot createNativeKdePanel refuses a panel that is switched
off and has no Plasma panel; its old body is the private ensureNativePanel,
which addNativePanel and the recovery use. addKdeWidget returns false for
such a panel. setNativePanelType saves the type and returns true without
making a Plasma panel. Files: src/panel/PanelWindowNativePanels.cpp,
PanelWindowNativePlacement.cpp, PanelWindow.h. Commit abb172b.

Checks: tests/PanelWindowCapabilityTest.cpp: new
noCallMakesASwitchedOffPanel, in the ctest entry switched-off-panel-test.

### The Lava heats Ember, Blaze and Molten are offered but can never be chosen: the schema turns them back into Magma

What happened: The value becomes "original" while the draft is made. The
desktop never shows the picked heat, Apply reports success, and Magma is
what is saved. The same happens to the stands' Lava row.
docs/CURRENT_STATE.md (piece 6) and docs/repairs/OWNER-LIST-PIECE-6.md
describe the three heats as working, and the textures and the renderer's
palette list for them exist. The last release v0.1.1-56 has the same fault:
its schema does not contain "ember" either.

Correction: "ember", "blaze" and "molten" are now in the choice lists of
panelLookColour and pedestalLookColour in
src/model/PanelSettingsSchema.cpp, so the picked heat is no longer turned
into the default. Commit 0df9c54.

Checks: tests/PanelWindowCapabilityTest.cpp: new
everyLookColourOfferedIsKept (every palette Panel Studio offers survives
the schema).

### Any Panel Studio change ties a panel for good to the screen it only stands on for now, or gives a profile's panel another screen

What happened: Studio sends its whole draft, in which "screen" is the
stored index although the user did not touch Display. The code then always
replaces the panel's stable screen id by the id of the screen at that
index. In case 1 the panel no longer returns to screen C. In case 2 the
profile now puts the panel on screen A. If the profile panel's stored index
is past the screens present now, every edit of that panel is refused with
"screen-out-of-range". The preset path does it right:
src/panel/PanelWindowPresets.cpp:898-901 replaces the id only when it is
empty or the index changed.

Correction: In src/panel/PanelWindowSettings.cpp
preparePanelSettingsDraftOn finds the screen the panel stands on now by its
own id. If the draft names that same screen, the panel keeps its screen id;
another screen picked is taken as before. panelSettingsEditorValues gives
the screen number found by the id, so the snapshot, the projection and a
profile's Display row show the right screen. Commit 5c5c74b.

Note: The found index is put into panelSettingsEditorValues rather than
only into panelSettingsEditorSnapshotOf, so the projection and preset cards
agree with the snapshot.

Checks: tests/PanelWindowCapabilityTest.cpp: new editsKeepAPanelsOwnScreen
(a panel whose screen is away; profile panels saved with number 0 and with
5; another screen picked), in the ctest entry two-screens-test.

### Making an edge panel thicker or thinner in Panel Studio does not take its icons along, although it is meant to

What happened: The icons stay at 52 px. On the 120 px panel they stay
small; on the 48 px panel they are larger than the 40 px band and stick out
of it. The rule that scales the icons is skipped whenever the request
contains iconSize, and Panel Studio's request always contains it,
unchanged. The rule therefore works only for changes taken from Plasma's
edit mode or for calls naming the thickness alone (the way the test at
tests/PanelWindowCapabilityTest.cpp:14559 calls it).
docs/repairs/OWNER-LIST-PIECE-9.md:1126-1128 and
docs/repairs/EDGE-PANEL-FIXES-2026-11.md:1307 and 2526 say the icons follow
the thickness, the last one naming Panel Studio's Size page.

Correction: In qml/runtime/SettingsEditorModel.js transactionPanelCandidate
leaves iconSize out unless the user set it, so the existing backend rule
scales the icons with the thickness. withProjection keeps the icon size the
backend answers with in the new session field followingValues, which
panelValue and panelCandidate show until the user sets a size; cancel
clears it. changedValue keeps the saved icon size as a real choice when it
is picked beside a changed width or height. The backend rule is unchanged,
so a direct caller can still name both. Commit 154ccdc.

Checks: tests/tst_SettingsEditorModel.qml: new
test_iconsFollowTheThicknessUntilTheirSizeIsSet. Run with node on a copy of
the script: it passes on the new code and fails on the old. 24 of the
file's 28 functions passed; the other 4 use QML helpers that my node run
did not have.

### A free panel is left at a draft's place after Cancel when its position passes through the saved value

What happened: In step 3 a new "where it stood first" is read from Plasma
while the panel still stands at 101, the first draft's place. The queued
restore then runs although a new draft is shown and moves the panel to 100
while Studio says 102; the code still believes it stands at 102, so the
preview stays wrong until the next change of place. Cancel puts the panel
back at 101, not at the saved 100. The widget saves its layout, so it stays
there, while the saved record and Studio's X say 100. The queued restore is
not dropped by Apply either, so an Apply inside the same 400 ms is followed
by a move back to the old place.

Correction: In src/panel/PanelWindowSettings.cpp the new private
takeStudioDraftRestore takes a panel's waiting entry out of
m_studioDraftRestores. previewPanelSettingsEditorDraft and
showStudioDraftHost use that entry again instead of reading the draft's
place as the first one. commitPanelSettingsDraft takes the entry out before
the panel is moved and puts it back in the queue if the commit fails.
Commit ef6c3a6.

Note: Two differences. The waiting entry is dropped on commit only when the
commit changes a free panel's place; otherwise another setting applied
within the 400 ms would leave the panel at the draft's place. And when an
Apply leaves the place as saved while an earlier draft step still shows
another, the panel is queued to be put back (a free panel with its present
size); without this, taking the entry over would have left it there.

Checks: tests/PanelWindowCapabilityTest.cpp: new
draftsLeaveAFreePanelsOwnPlace (three cases), in the ctest entry
free-panel-profile-test. The commit failing and the edge-panel side have no
test.

### An Apply reported as "could not be saved" can still be written to the settings file later

What happened: The refused values are written after all: the shared
(dock/...) values, and the panel records unless another panel save happens
first. After the next start the panel or the shared settings have the
change the user was told had failed. The program's memory and the file
disagree until then. The sister function saveChecked guards against exactly
this and says why ("QSettings retains failed writes for a later
sync/destructor"); persistPanelState, which Panel Studio's Apply uses, does
not.

Correction: PanelRegistry::persistPanelState (src/PanelRegistry.cpp)
remembers dock/panels and every dock/ key it is about to write. On each
failure after the write it sets them back, or removes those that were not
there. Commit 64635ca.

Note: The four old freePanel keys that writeTransaction always removes are
not restored: nothing in src reads them.

Checks: tests/PanelRegistryTest.cpp: new
refusedSettingsTransactionLeavesNothingToWriteLater (settings file
read-only during the write, then a later write of another key).

### Editing a saved profile's panel offers Edge, Length and Alignment by the panels on the desktop, not by the profile's own

What happened: Fill is not offered for the profile's panel, although
nothing else stands on that edge once the profile is applied (a panel the
profile leaves out does not stay). In the reverse case Fill, or an edge
another panel of the profile fills, is offered although the profile's own
panels then stand on each other. The "already saved" value that keeps a
choice offered is also read from the desktop panel with the same id, so a
profile panel saved with Fill, changed to Custom in the draft, loses Fill
from the list.

Correction: A new struct ProfilePanelContext (the profile's saved settings
of the panel and the profile's edge panels in order, screens found by id)
goes as an optional last parameter through panelSettingsEditorFields,
preparePanelSettingsDraftOn, panelSettingsEditorSnapshotOf and
panelSettingsEditorProjection. The three profile functions fill it; the
desktop's records are used otherwise. anotherPanelOnEdge,
panelBeforeAtCorner and usualNativePanelOffset now take the list of panels.
EdgePanel (src/PanelPlacement.h) got `fills`, and ProfileManager got
profilePanelDefinitions. Commit ef59970.

Note: The length choice is a flag in EdgePanel instead of a separate list.
The Offset range now uses the screen found by the panel's id instead of the
raw stored number, which can be out of date in a profile.

Checks: tests/PanelWindowCapabilityTest.cpp: new
profilePanelsAreOfferedTheRoomOfTheirProfile (Fill, Fit content and Edge
for a profile unlike the desktop, and saved Fill kept). The Alignment list
and the Offset range for profiles have no test of their own.


## Profiles, presets, themes and backups

### A custom panel preset saved from a trial loses the user's own icon motion, icon shape and tile choices when it is used again

What happened: The new panel gets the recommended icon preset's motion,
icon shape and tile values instead of the ones the user saved.
docs/PRESET_PACKAGE.md:241 promises that Save as Custom Preset saves a
complete normalized panel/icon snapshot. The saved file holds the user's
motion and icon shape, but they are overwritten at every such use. Changed
tile values are not written to the file at all, because valueGroups() has
no keys for them.

Correction: src/panel/PanelWindowPresets.cpp (presetAuditionOperations,
saveCustom): when the trial's icons are not those of the recommended icon
preset, they are saved as an icon preset of the same name, and the saved
panel preset recommends that one. The icon copy is removed again if saving
the panel preset fails. src/presets/PresetApplication.{h,cpp}: new helper
hasIconsOf(); iconSnapshot() starts from empty icon adjustments, so a draft
without any does not take over the source preset's. preparePresetPreview()
uses the preset's fallback icon preset when the recommended one no longer
exists.

Note: Two additions: the fallback to the preset's own fallback icon preset,
because the saved icon copy can be deleted separately, and the removal of
the icon copy when the panel preset cannot be saved.

Checks: tests/PresetPreviewSessionTest.cpp:
aCopyOfAPanelsIconsGivesThemBack. tests/PanelWindowCapabilityTest.cpp:
savedPanelPresetsBringTheirIconsBack.

### An exported profile leaves out the imported pictures of panels and stands, and keeps file paths of this PC

What happened: Theme artwork and custom glyphs are copied into
<file>.assets, but the pictures are not. The export reports success, and
the exported JSON holds file:///home/<user>/.local/share/... addresses. The
import also reports success without checking or copying them. The applied
panel is set to look 'picture' with a file that does not exist, and the
fallback to the panel's normal look only happens when the address is empty,
so the picture is simply missing. docs/PROFILE_PACKAGE.md says transfers
reject absolute references; these pass through unnoticed.

Correction: src/persistence/ProfileStore.cpp: new helper forEachPicture()
visits the picture of the panel, its stands and its folder stands, and the
same three in previousFlatLook. transferAssets() uses it to copy the
pictures on export and import, and importProfile's clean-up uses it in its
'adopted' check. A picture whose file is gone is exported as none, and an
address that is not 'profile-asset:' is dropped on import.
src/model/PanelSettingsSchema.cpp: PictureUrl also keeps 'profile-asset:'
values.

Checks: tests/ProfileStoreTest.cpp: new
picturesOfAPanelAndItsStandsTravelWithTheProfile (all six references,
missing file, absolute address, escaping path);
importCleanupFailureAndAdoptedResourcesAreExplicit has a new row
another-durable-owner-of-a-picture. The tests use small SVG files, not PNGs
as the program stores them.

### No icon preset can be tried or applied on a panel whose saved tile form is 'bubble'

What happened: The trial is refused with 'icon-only-violation' for every
icon preset whose form differs, which includes every one that names no
form. The user cannot repair it in Studio, because the form's row is no
longer offered. An icon preset set as default for new panels fails the same
way when it carries 'bubble'.

Correction: src/presets/PresetApplication.cpp, iconOnlyChange(): the tiles'
form is left out of the comparison like the other tile settings. Icon
presets can be tried and applied again on panels stored with bubble tiles.

Checks: tests/PresetPreviewSessionTest.cpp:
iconParameterPreparationAndSnapshotsStayInScope extended with the tile form
in both directions.

### After the screens change their order, a profile is refused for creating too many free panels although it would create none

What happened: Every free panel counts as 'to create', so Apply Profile is
refused with 'profile-creates-too-many-free-panels' and the page tells the
user to remove panels. The profiles list shows the same wrong number. The
apply itself would find the screen by its lasting id and keep all panels.

Correction: src/panel/ProfileManager.cpp, freePanelsToCreate(): screens are
compared by their lasting id when both records have one, and by their index
otherwise. The profile list and applyProfile() both use this count.

Checks: tests/ProfileManagerTest.cpp: screensAreToldApartByTheirId.

### Deleting the user preset that is the default for new panels leaves a dead default, which also stops the default icon preset

What happened: defaults.json still names the deleted preset. Each new panel
is made without any default: the panel default cannot be found, and the
function returns before the still valid icon default is applied. Only a
warning in the log tells of it. Remove default is refused for the deleted
preset ('invalid-default-preset'), so the only way out in Studio is to set
another panel preset as default first.

Correction: src/presets/PresetLibrary.cpp, removePreset(): after a
deletion, the default for new panels is cleared when it names the deleted
preset. src/panel/PanelWindowFreePanels.cpp,
applyPresetDefaultsToNewPanel(): a default whose preset is missing is left
out with a warning, and the other default still applies. CMakeLists.txt:
PresetDefaultStore added to the existing target preset-library-test.

Checks: tests/PresetLibraryTest.cpp: userPresetActionsNeverTouchABuiltIn
extended. tests/PanelWindowCapabilityTest.cpp:
aMissingDefaultPresetLeavesTheOther.

### Artwork imported from a USB stick or Windows drive makes every later update stop with "could not save a copy of your settings"

What happened: The update ends with line L13 (could not save a copy of the
settings, check for free space). The real reason is not shown: the error
text is dropped and no details are passed. It happens on every try until
the file's mode is changed by hand or the file is gone. Every other step
that needs this backup fails the same way: applying a profile is refused
with backup-executable-data, and a load-time panel migration that needs a
backup sets m_persistenceBlocked and stops loading.

Correction: src/persistence/ConfigurationBackup.cpp: collect() and
capture() no longer refuse data files marked executable and store them
without that mark; validate()'s check and the symlink refusal are
unchanged. src/themes/ThemePackage.cpp materialize() and the old-theme
migration in src/PanelRegistry.cpp give copied artwork owner read and write
only. src/updates/ArchDockUpdates.{h,cpp}: backup() hands over its error
code, shown as the details of message L13.

Note: There are three executable bits. ExeUser is masked as well, because
QFileInfo reports it separately and setting it makes the owner's bit.

Checks: tests/ConfigurationBackupTest.cpp:
executableDataIsKeptWithoutItsMark, and the older refusal test renamed to
symlinkAndOversizeDataAreRefused. tests/ThemePackageTest.cpp:
managedArtworkIsNotExecutable. tests/PanelRegistryTest.cpp:
migratesLegacyThemeSource extended. tests/UpdateInstallerTest.cpp:
oneBackupPerVersion extended.

### A picture in a folder reached through a symbolic link cannot be imported as panel artwork

What happened: The import is refused with unsafe-path, "theme manifest is
outside the package root", although the picture is fine. The package root
is resolved to the real folder, but the path of the missing manifest stays
unresolved, so it looks as if it lies outside. The same picture imports
when it is chosen through its real path.

Correction: src/PanelRegistry.cpp, importTheme(): loadBytes() is called
with the source folder only, without a manifest path that does not exist. A
picture in a folder reached through a link can now be imported. The
constant themePackageManifestName was no longer used and is removed.

Checks: tests/PanelRegistryTest.cpp: importsPicturesThroughALinkedFolder.

### The battery reading can show a wireless mouse's or keyboard's battery as the computer's

What happened: Arch Dock reports "Battery" as available on a PC that has
none and shows the mouse's charge as the computer's. Panels whose status
segment is automatic show it unasked. On a laptop, a device whose name
sorts before the laptop's own battery would replace it.

Correction: src/SystemStatus.cpp, readSample(): batteries whose 'scope'
file reads Device are skipped. The battery of a wireless mouse or keyboard
is no longer shown as the computer's.

Checks: tests/SystemStatusTest.cpp: deviceBatteriesAreNotTheComputers.


## Free panels, icons and applications

### A free panel moved by hand on the desktop is never recorded at its new place, so it later jumps back to an old one

What happened: The panel goes to the recorded x and y (240, 180 or the last
place typed in Panel Studio), not to where it stood. Several free panels
never placed in Panel Studio all go to the same spot. Saving a profile and
applying it at once already moves every free panel that was dragged by
hand. Panel Studio's overview also shows the wrong place ('Free, at 240,
180'). moveFreePanelToSavedPlace says 'Where it stood', and
docs/CURRENT_STATE.md describes the lost panel as coming back at the same
place. The comment at PanelWindowSettings.cpp:3030 confirms that 'a move by
hand changes and the saved settings do not'.

Correction: New public slot PanelWindow::freePanelMoved(panelId)
(src/panel/PanelWindow.h, PanelWindowFreePanels.cpp) reads the panel's
place from Plasma with presetFreeHostGeometry and stores it with the
existing saveFreePanelPosition. It does nothing while an update is held, a
profile is busy, or a Panel Studio draft or preset trial of that panel is
showing. The widget's main.qml marks a move by hand (placeToSave) and calls
the slot once the panel has come to rest, after any push away from another
panel. A comment in PanelWindowSettings.cpp showStudioDraftHost was
corrected. Commit 9953150.

Checks: PanelWindowCapabilityTest::aFreePanelMovedByHandKeepsItsPlace
(declared, in init()'s private-bus list and in the ctest command of
free-panel-profile-test); FakePlasmaDesktop::move() added; source checks of
main.qml in dockWindowsAndBarPopupsFollowTheirRules.

### A running application whose desktop file has a capital letter in its name loses its name, its New window entry and its Pin entry

What happened: While it runs, the icon is labelled with its first window's
title instead of the application's name. New window and the desktop file's
actions are missing from its menu. An application that is not pinned gets
canPin = false, so it cannot be pinned from the dock, and addPanelEntries
cannot add it to a panel holding its own icons.

Correction: src/DockModel.cpp/.h: new desktopFileNameForWindow() finds a
running application's desktop file by its real name: the pinned file, then
the name KWin gives with .desktop and its capitals, then the StartupWMClass
file, and only then the small-letter id. desktopIdForResourceClass became
desktopFileForResourceClass and remembers the file path.
desktopFileForApplication's fallback adds the .desktop ending. Application
ids are unchanged. Commit dcd5a24.

Checks: DockModelTest::capitalLettersInADesktopFileNameKeepTheApplication.

### Icons of open applications that are not pinned stand in a random order that changes with every start of Arch Dock

What happened: A newly opened application's icon appears somewhere in the
middle of the open ones instead of at the end. After a login or a restart
of Arch Dock the same open applications stand in a different order.

Correction: DockModel::rebuild() (src/DockModel.cpp) keeps the open
applications' ids in the order their windows came and appends from that
list instead of walking the hash, whose order differs in every process.
Commit 074071b.

Checks: DockModelTest::openApplicationsStandInTheOrderTheyWereOpened.

### A file or application dropped on a decoration's launcher seat does not sit there on an Empty edge panel or bar

What happened: The saved panelDecorationSeat names an entry the panel does
not have. The icon appears in the row and not in the seat, and an icon that
sat there before is thrown out of the seat too. The existing test covers
only a free panel (tests/PanelWindowCapabilityTest.cpp:1839-1857).

Correction: PanelWindow::seatPanelUrl (src/panel/PanelWindowEntries.cpp)
picks the seated entry's id by definition->holdsOwnEntries() instead of by
the host kind, so Empty edge panels and bars seat a dropped item by the id
under which they hold it. Commit 664d15b.

Checks: PanelWindowCapabilityTest::decorationSeatTakesAnIcon extended with
an Empty edge panel and an Empty bar.

### One unanswered question to Plasma ends the watch over a lost free panel, so it is not put back

What happened: Nothing looks for the panel again until something unrelated
calls updateDesktopSuite (a screen change, an edge panel change) or Plasma
restarts. The lost panel stays off the desktop for the session although it
should have been put back after about a minute and a half.

Correction: PanelWindow::synchronizeFreePanels
(src/panel/PanelWindowFreePanels.cpp) now handles
FreePanelLifecycleOutcome::QueryFailed on its own: it logs a warning, keeps
the note that the panel was missing, and looks again later as long as
plasmashell is on the bus. In CMakeLists.txt the time limit of
free-panel-profile-test went from 300 to 420 s. Commits 9315e64 and 17c33c0
(the second only re-wraps a CMake comment, because a hook blocked
amending).

Checks:
PanelWindowCapabilityTest::aLostFreePanelIsPutBackThoughPlasmaMissedAQuestion
(declared, in the private-bus list and the ctest command); the stand-in
Plasma shell got findsFreePanels and unanswered. It takes about 40-60 s and
depends on timing: exactly one question may go unanswered.

### A window that gets its application name only after it appeared never shows in the dock

What happened: The open application has no icon on Tasks and Hybrid panels,
its pinned icon is not shown as running, and a click on the pinned icon
starts it a second time. The window also does not count for 'Hide for
maximized windows' or for bars that keep out of windows' way. This lasts
until Arch Dock or KWin restarts.

Correction: Same fault as widget-6, fixed once in commit 77621a3.
WindowWatcher (src/WindowWatcher.cpp/.h) remembers open windows that had no
name yet in m_namelessWindows and adds one through windowAdded as soon as
windowUpdated brings a name. The note is dropped in windowRemoved and
kwinChanged. kwin-script/contents/code/main.js also reports
windowClassChanged.

Note: Uses widget-6's mechanism: only a window noted as open and nameless
is added on an update. The extra guard on window.deleted in the KWin script
that was suggested first is therefore not needed, because a late report
about a closed window adds nothing.

Checks: PanelWindowCapabilityTest::aWindowNamedAfterItAppearedIsShown,
including that a closed window is never added and that the script connects
the signal. The script passed node --check.

### Folder preview pictures are kept on disk forever

What happened: The cache folder 'folder-previews' only grows. For a folder
whose files change often (downloads, screenshots, recordings) old pictures
pile up without limit. No code in the repository removes any of them.

Correction: src/panel/PanelWindowEntries.cpp: new helpers
folderPreviewsFolder() and dropOldFolderPreviews(). requestFolderPreviews
now makes the folder and keeps only the newest 1000 *.png files in it
before asking for new previews. Commit 63d9aaa.

Checks: PanelWindowCapabilityTest::oldFolderPreviewsAreDropped. It clears
the folder-previews directory in the test's cache location.

### After Arch Dock restarts, a tilted 3D free panel's reduced icon room is never reported again

What happened: Until the panel's tilt or size changes, or Plasma restarts,
the backend counts the full track for that panel. It accepts more icons
than fit as the panel is drawn. Panel Studio lets the panel be made
smaller, or its icons larger, than they fit. The 'panel is full' and
'panel-too-small' refusals do not come when they should.

Correction: In plasma-dock-widget/contents/ui/main.qml the dockService
handler onRegisteredChanged sets representation.reportedSeen = 0 before
restarting the area report, so a newly started Arch Dock is told the room
of a 3D free panel's icons again. Commit d396564.

Checks: Source check in
PanelWindowCapabilityTest::dockWindowsAndBarPopupsFollowTheirRules; the
behaviour needs a live widget and service, so there is no behaviour test.

### An icon dropped between icons is never taken by the nearest icon: nearestEntry() only sees itself

What happened: The move is lost without a message whenever the icon is not
let go exactly over another icon's cell. This is the fault commit cf439ec
('An icon let go moves before the icon nearest the pointer') was meant to
remove. That code never takes effect in a real panel. The test
tst_DockEntry test_pointerReorder puts both entries directly in one parent,
so it does not show this.

Correction: DockEntry.qml has two new properties, panelEntries (the panel's
icons) and overSeat, filled in main.qml from panelScene and the seat's drop
area, so nearestEntry() finds the other icons although each stands in a
place of its own. On release the seat is tried first, then the icon's own
cell (nothing happens), then the nearest icon takes the move; the old drop
is used only when no icon is near. Commit 4d4980e.

Note: Over the seat, setSeat is called directly instead of through the
seat's DropArea. nearestEntry also counts the dragged icon itself, so an
icon let go nearest its own place stays there. Without that, a small drag
at the end of the row would swap it with its neighbour.

Checks: tst_DockEntry.qml test_iconLetGoBetweenIcons (5 rows: gap, above an
icon, own place, just beside it, seat); source checks in
PanelWindowCapabilityTest::dockWindowsAndBarPopupsFollowTheirRules. qmllint
shows no errors.

### Spacing 0 on an edge panel gives larger icons and wider gaps than Spacing 1

What happened: With icon size 52, Spacing 1 draws icons in cells of 56 with
a 1 px gap, 57 px per icon. Spacing 0 draws them in cells of 60 with no
gap, 60 px per icon. Going from 1 to 0 makes the icons jump larger and the
row longer, the opposite of what was asked. The magnification and animation
room computed from baseCellSize is also too large. The Studio preview has
the same mistake.

Correction: Spacing 0 is taken as 0 instead of the default 8:
configuration.spacing === undefined ? 8 : Number(configuration.spacing) in
plasma-dock-widget/contents/ui/main.qml, and the same in
qml/ArchDock/Rendering/previews/LivePanelPreview.qml and
tests/TruthMatrixPanel.qml, which mirrors the widget. Commit 9ab3701.

Checks: tst_LivePanelPreview.qml test_edgePanelPictureTakesEverySpacing.
qmllint shows no errors.

### After a profile or a cancelled preview leaves a free panel where it stood, the next move by hand does not keep it apart from other panels

What happened: The panel stays too close to, or over, the other free panel
after that drag instead of being pushed to the minimum distance. The report
after the drag clears the flag, so the next drag works again. Anything that
redraws the panel's outline in between also clears it.

Correction: In plasma-dock-widget/contents/ui/main.qml the dock
representation got reportSoon(), and auditionGeometryMove.onTriggered calls
it first. A move Arch Dock asked for therefore ends with the next report
even when nothing moved, and your next move counts as yours again. Commit
b97fb29.

Note: The plan asked for the report at the end and on every early return.
It is called once at the start instead; the report timer fires 400 ms
later, so every path is covered with one line.

Checks: Source checks in
PanelWindowCapabilityTest::dockWindowsAndBarPopupsFollowTheirRules; the
behaviour needs a live Plasma desktop.

### A window list opened with 'Windows…' stays at the old icon when another icon's list replaces it

What happened: B's windows are listed in a popup still standing beside icon
A. FolderExpansionHost.qml:145-151 describes the same Plasma behaviour and
works around it for folders on edge panels. The window list has no such
step.

Correction: WindowPreviewHost.qml openPreview(): when the list is already
visible and has an anchorItem, visualParent is switched to the other
existing item (anchor point or edge line) and then bound again as before.
Plasma then places the open list at the new icon without hiding it. Commit
a4c3daf.

Checks: tst_WindowPreviewPopup.qml
test_openListIsAttachedAnewForAnotherIcon, for all four edges and two free
layouts: attached anew, stays open, binding restored. The real screen
position is not checked. qmllint shows no errors.

### A window that gets its class only after it appears never shows up in the dock

What happened: The running application has no icon, running mark or window
list in the dock, and its window is not counted as covering a panel, until
the KWin script is loaded again (an Arch Dock or KWin restart).

Correction: Same fault and same commit (77621a3) as free-panels-entries-6:
WindowWatcher keeps the ids of open windows without a name
(m_namelessWindows) and adds such a window when an update names it.
kwin-script/contents/code/main.js connects windowClassChanged, so the name
is reported when it arrives.

Checks: PanelWindowCapabilityTest::aWindowNamedAfterItAppearedIsShown.


## Bars

### A hiding bar with a glow comes up when the pointer touches the screen edge beside it, and then stays up over the windows

What happened: The host still believes the bar is hidden (m_concealed stays
true), and setConcealWanted(true) does nothing in that state. The bar stays
on top of the windows until the user moves the pointer onto it and off
again. Its dock also still counts it as hidden: motion rests, and a
lightsaber or plasma blade bar shows only its hilt, without the blade and
its icons. The end rooms are new since 0.1.1-56. The smoke test covers the
floating gap, where the window does take the pointer, but not the glow
rooms.

Correction: plasma-bar-shell/contents/views/Bar.qml: when
edgeGapTakesPointer is set (a hiding bar whose window reaches the screen's
edge), the input shape gets an extra 2 px deep strip along the window's
outer side over each glow room past the bar's ends. The pointer that
triggers KWin's edge there now gives the bar its Enter and, on leaving, its
Leave, so the bar hides again. The glow is unchanged, and always-shown bars
still let the pointer through there.

Note: The smoke test was not extended for this. In the private KWin no
backend runs, so the dock has no glow and there are no glow rooms to push
against.

Checks: tests/tst_BarView.qml: new
test_aHidingBarTakesThePointerAlongItsGlowAtTheEdge on all four edges.
test_theGlowPastTheEndsLetsThePointerThrough now sets
edgeGapTakesPointer=false (an always-shown bar) and checks the number of
rects.

### Once anything on a bar was dragged, Move left/right (up/down) on Panel Studio's Widgets page no longer moves it on the bar

What happened: The backend changes the record's order and the Studio's list
shows the new order, but the bar on the screen does not change. It draws in
the order of Arrangement, which already names every widget, and only the
names missing from it follow the record. From then on the Studio's order
buttons do nothing on that bar, and its list and the bar disagree.

Correction: Fixed on the host side. BarCorona::followWidgets compares the
kept AppletOrder/Arrangement/AppletGaps with the record's new order, and
calls the new pure functions movedInOrder and reorderedArrangement
(src/bars/BarWidgets.cpp) when the same widgets come in another order that
is not the bar's own move. Arrangement is rebuilt from the record, with the
dock's groups together in the dock's place, and what moved loses its free
room. Moves asked for from the bar itself (BarCorona::moveWidget, and the
move after a drop) are remembered with expectMove, so they never cause a
rebuild.

Note: The plan put this in the containment's QML (applyPlan /
onAppletOrderChanged). It is in the bar host instead, because the host
knows exactly which moves the bar asked for. That includes the move that
follows a dropped widget, which a check in QML would take for a Studio move
and so lose groups arranged apart. It also covers an order changed while
the bar host was not running, and the logic can be unit-tested.

Checks: tests/BarWidgetsTest.cpp: new aMovedWidgetStandsWhereItWasPut and
anArrangedBarFollowsANewOrder (data-driven: same order, two widgets
swapped, past the dock, the dock itself, all moved, widget added, widget
removed). The host wiring itself has no automatic test.

### Applying a profile without a bar and then going back loses the settings of the Plasma widgets in that bar, and their places

What happened: The bar comes back with the same widgets, but each has its
default settings, and the arrangement and free room from dragging are gone.
The widgets' settings live only in the bar host's own layout file, and the
host deletes the containment for good as soon as the bar is missing from
the list. The profile and the removed-panel record hold only the widgets'
keys and plugin ids, plus barWidgetSettings, which is written only when a
Plasma panel is turned into a bar. KNOWN_LIMITATIONS says a profile brings
each edge panel back as it was saved and does not name this loss.

Correction: BarCorona::removeBar now calls keepBar
(src/bars/BarCorona.cpp), which copies each widget's config tree by its
key, plus the order, arrangement and free room by widget keys, into a
[KeptBars][<bar id>] group of the bar host's own file. When a bar with that
id is made again, followWidgets restores the widgets' settings from there
instead of the record's, keptArrangement maps the places to the new applet
ids (renamedArrangement in BarWidgets.cpp), and the kept group is deleted.
At most 100 bars are kept, the oldest going first.

Note: Any widget with X-Plasma-ContainmentType (the system tray and the
grouping widget) is left out, not only the tray. The arrangement is
restored only when the record lists the same widgets as when the bar left;
otherwise the bar follows the record's order, so a widget is not drawn at a
wrong place. Bars with no widgets and no arrangement (for example preset
trials) are not kept.

Checks: tests/BarWidgetsTest.cpp: new anArrangementOutlivesItsWidgetsIds.
tests/run-bar-host-smoke.sh: a bar whose clock has showDate=false is taken
off the list, its settings are found under KeptBars, and listed again
without settings the clock has showDate=false and the kept copy is gone.
This fails on the old code.

### A widget installed while Arch Dock runs cannot be dropped on a bar: the backend checks an old list of installed widgets

What happened: addBarWidget refuses because the plugin is not in the kept
list, and the bar host only logs "could not add the widget". The dropped
widget does not appear, and a double-clicked one is taken straight out of
the bar again. It stays so until Studio's Add widget... list is opened (the
only place that reads the list again) or Arch Dock restarts.

Correction: PanelWindow::addBarWidget (src/panel/PanelWindowBars.cpp) reads
the installed widgets again when the plugin is not in the kept list, after
the profile-busy and bar checks, and only then refuses. The comment in
PanelWindow.h says so.

Checks: tests/PanelWindowCapabilityTest.cpp,
barWidgetsFollowTheirOperations: the list is read while Qt has no plugin
folders (so without the clock), the folders are restored, and addBarWidget
must then accept the clock. This fails on the old code.

### Undo after removing a widget from a bar brings it back only until the bars' list next changes

What happened: The widget the user got back disappears by itself with its
settings, because the record no longer lists it and followWidgets destroys
it. This time there is no Undo. The appletAdded handler ignores the
returning widget whenever the bar's widget window is not open, so the
record never gets its key back.

Correction: BarCorona's appletAdded handler now recognises a widget that
still carries its archDockWidget key as an undone removal, keeps it safe
from followWidgets while it waits (m_returning), and emits
widgetRestoredByUser. BarHost::addWidget (formerly addDroppedWidget) asks
the backend to add it, and keepRestoredWidget writes the returned key into
the widget's config. The widget is then moved back to the place in the
record it had before the removal (m_removedPlaces).

Note: Beyond the plan, the widget also goes back to its old place in the
record rather than to the end, and one removed again before the backend
answers is taken out of the record.

Checks: None. It needs Plasma's own removal notification and a running
backend, which neither the unit tests nor the bar host smoke have.

### The tray's hidden-icons button on a bar's end keeps its first size when the bar's thickness or look changes

What happened: The end piece's place (endCap) follows the new size, but the
button's width and height were set once from the old endCap.width and
nothing sets them again. A bar made thicker keeps a button that is too
small, and one made much thinner a button larger than its place, until the
bar host starts again or the tray is taken out and put back.

Correction: plasma-bar-containment/contents/ui/main.qml: new
resizeTrayExpander() calls the existing seatTrayExpander() while the tray
is on the bar and the end piece has a size. It runs from endCap's
onWidthChanged and from a Connections on the tray button's iconSize.

Note: Also guarded by endCap.width > 0, so a look change that removes the
end piece cannot shrink the button to nothing just before it goes back to
the tray.

Checks: tests/PanelWindowCapabilityTest.cpp: source checks that both
handlers are there, beside the existing CompactApplet.qml checks. The
containment cannot be loaded outside Plasma, so there is no behaviour test.

### Widgets marked for uninstalling in a bar's widget window are never uninstalled once the window is closed

What happened: The Loader's source is emptied as soon as the window closes,
which destroys WidgetWindow with its timer and the list of marked widgets.
The uninstall never happens and nothing says so. In Plasma's own widget
window the timer lives in the desktop view and still uninstalls them. The
code in WidgetWindow.uninstall() for a window already closed can never run.

Correction: plasma-bar-containment/contents/ui/WidgetWindow.qml: when the
window hides, the pending timer is stopped and the marked widgets are
uninstalled at once, before closed() is emitted and the window is unloaded.
The branch in uninstall() that destroyed the explorer while hidden, and
could never run, is removed.

Note: With that branch gone, uninstall() itself is called on closing
instead of repeating its loop.

Checks: tests/tst_BarView.qml: new
test_theWidgetWindowUninstallsAsItCloses, with a stand-in explorer. It
fails on the old code.

### A bar host that cannot start at all is started again every 16 seconds without end

What happened: The limit of 5 starts within 60 seconds is never reached.
With 16 seconds between starts, and older ones dropped after 60 seconds,
there are never more than 4 in the list. So the idle computer starts a
failing program every 16 seconds for the whole session. The class says such
starts are held to a few and then wait for the bars to change.

Correction: src/panel/BarHostSupervisor.cpp: StartWindowMs is now two
minutes, longer than five starts of 16 s each, so the sixth start (at 80 s)
is refused until the bars change. The warning says "times within two
minutes".

Checks: No run-time test, since the class needs a session bus name and
minutes of waiting. A static_assert in BarHostSupervisor.cpp now fails the
build if the window is ever too short for the allowed starts; it would have
failed with the old 60 s.

### Widgets that show Plasma's default icon on a bar lack their badge and do not open when something is dragged over them

What happened: The bar shell's copy of Plasma's default widget face comes
from an older Plasma. It has neither the badge nor the area that opens the
widget while something is dragged over it, which the installed Plasma 6.8
file has. The same widget on a Plasma panel shows its badge and opens on a
drag; on an Arch Dock bar it does neither.

Correction:
plasma-bar-shell/contents/applet/DefaultCompactRepresentation.qml is now
the installed Plasma 6.8.4 file, licence header kept: it opens the widget
when something is dragged over it, and shows the badge.

Note: It is a plain copy of the whole file, so its small changes to the
mouse handler came with it. The import org.kde.plasma.workspace.components
belongs to plasma-workspace, which PKGBUILD already depends on.

Checks: tests/PanelWindowCapabilityTest.cpp: source checks for the
expandedOnDragHover and badgeText parts, beside the CompactApplet.qml
checks. No behaviour test, as the file needs a running Plasma widget.


## Decorations and motion

### With Icon relief "Modelled", an icon whose picture changes to one without a made object disappears

What happened: The icon is invisible. solidMesh is not null, so the flat
picture is hidden, while the object drawn in its place has no geometry. It
stays so until the helper has made the new object. If the helper fails or
cannot make it, it stays so until something else refreshes the solid,
because objectFailed() only emits makingChanged. The intended behaviour is
that the picture's own cut relief stands in until the object is made. The
same code is in v0.1.1-56. It was found by reading, not by running; the
order of handler before binding follows from how Qt connects and calls QML
notifiers.

Correction: qml/ArchDock/Rendering/IconScene.qml, refreshSolid(): it now
asks `solidRelief === "modelled" && solidModel.ready` directly instead of
the solidModelled binding, which is still stale when modelled() arrives.
When the model has no object, solidMesh is set to null at once, so the flat
picture stands in until the picture's own relief is cut. onCut is
unchanged.

Checks: tests/IconModelTest.cpp: new aPictureWithoutAnObjectKeepsItsRelief.
It loads the real IconScene with the stand-in helper and checks that the
solid is never one without triangles. For this, CMakeLists.txt now links
icon-model-test to Qt6::Quick, makes it depend on
archdock-rendering-module, defines ARCHDOCK_RENDERING_IMPORT_ROOT and adds
QT_QUICK_BACKEND=software to its environment.

### A decoration bake of the old settings that arrives just after a change is recorded as made for the new settings

What happened: Until the next bake arrives, the panel's wanted thickness,
row shift and reach are worked out from the old decoration's or old box's
measurements while counting as true for the new one. thicknessWanted gives
a number where it should say -1 (not known yet), so a Plasma-held panel can
be resized for the wrong decoration and then again. The comment at
PanelDecoration2D.qml:200-204 describes this as the case to avoid. It is a
short timing window and it corrects itself with the next bake.

Correction: src/decorations/DecorationBaker.cpp and .h: new private
takeNewSettings(), which starts on changed settings at once when the 0 ms
delay is still pending. acceptFrame() and acceptSolid() call it before the
generation check, so a result of the old settings is dropped. The same
settings set again keep the result.

Note: The planned logic, put in one small private function instead of
written out twice.

Checks: tests/tst_PanelDecoration2D.qml: new
test_theLastDecorationsPicturesAreNotTheNewOnes, for flat pictures and for
a 3D solid. It holds the main thread for 3 s and then 5 s so that the old
result is queued when the decoration changes.

### On a top or right Arch Dock bar, the widgets' side margins inside a leaning decoration are swapped

What happened: barWidgetRoom decides which long side is 'into the screen'
from placementEdge. For any edge panel or bar that value is only ever
'bottom' (horizontal) or 'left' (vertical). So on a top bar outFirst is
true and on a right bar it is false, the opposite of what is needed.
sideStart and sideEnd are exchanged: the widgets get the small margin on
the side where the decoration is shallow and the large margin where it is
deep. They are pushed toward the screen edge and partly off the drawn
panel. measureSurfaceTone samples the same wrong strip, so the light or
dark text choice can be measured beside the panel. Bottom and left bars are
right.

Correction: qml/ArchDock/Rendering/PanelScene.qml, barWidgetRoom: outFirst
is decided from screenEdge instead of placementEdge. The widgets' margins
and the measured strip are now on the right sides on top and right bars.

Checks: tests/tst_PanelScene.qml: new
test_barWidgetsStandInsideALeaningDecoration for bottom, top, left and
right with raptor-hull. Top and right fail on the old code.

### A bar's widget text stays light or dark after the decoration's colours or the panel's picture change

What happened: How light the bar is drawn is measured again only when
surfaceToneKey changes. The key holds the renderer tier, theme id,
decoration id, rendererStyle, box size, widget room and two ready flags. It
does not hold decorationChoices, the picture file, the picture's own
settings or the look's palette. The bar is redrawn in the new colours, but
surfaceLightness keeps the old value. The widgets keep, for example, light
text on a now light panel until something else in the key changes (another
size, look or decoration) or the bar restarts.

Correction: qml/ArchDock/Rendering/PanelScene.qml: surfaceToneKey now also
holds decorationChoices, the picture and all its settings, and the look's
palette and background. A new Connections on the decoration's baker
restarts surfaceToneTimer on baked.

Note: The palette and background are read as surfaceLoader.lookPalette and
surfaceLoader.lightningBackground, the resolved values of panelLookColour
and panelLookBackground.

Checks: tests/tst_PanelScene.qml: new
test_barLightnessFollowsTheLooksOwnColours. It measures a dark and then a
light starship-hull, and checks that each picture and look setting changes
the key.

### Wave with the Click or Launch trigger never plays on the 15th and later icons, and is cut short on earlier ones

What happened: Wave's track starts 45 ms later for each place along the
panel. A click keeps the animation alive for a fixed 600 ms because the
profile loops for ever (totalDuration is -1), and the per-place delay is
not counted. From index 14 on (14 x 45 = 630 ms) the event ends before the
motion begins, so nothing moves. The icon at index 9 moves for only about
195 of the 600 ms. The animation speed does not help, since it scales both
times alike.

Correction: qml/ArchDock/Rendering/IconMotionController.qml,
pulseLifetime(): each matching profile's time now gets the largest start
delay of its tracks added before dividing by speed. That delay is phase x
entryIndex, plus the track's own delay only for endless profiles.

Checks: tests/tst_AnimationProfileRuntime.qml: new
test_aStaggeredPulseLastsUntilItsPlaceHasPlayed. It checks the calculated
times and that the icon at place 21 really moves after a click.

### Twin Plasma Blade on a set-length bar: the hilt stays in the middle of the icons after the icon that forced it there is gone

What happened: placeBarHilt looks for free room using the groups' present
lengths. While the row is parted, that length already includes the wide gap
held for the hilt (about 110 px more). The free room therefore looks too
small, although it is exactly as large as before the application opened.
The hilt stays between the icons and the row stays parted until about one
more icon is removed or Plasma restarts. The same bar is drawn in two ways
depending on its history. With 48 px icons, 8 px gaps and a 1000 px bar: 15
icons coming from fewer give 158 px of free room (117 px needed), and 15
icons coming from 16 give 49 px, so the row stays parted.

Correction: qml/ArchDock/Rendering/PanelScene.qml, placeBarHilt(): a parted
row closes up once and is placed again when what it was parted for has
changed and the icons leave enough room in total. New: barHiltContent,
barHiltPartedFor, barHiltTriedLength and barSetLength.
plasma-dock-widget/contents/ui/main.qml passes the bar's set length and
what each widget asks for; plasma-bar-containment/contents/ui/main.qml adds
`asks` to each widget's place.

Note: Four differences from the plan. (1) It uses the length each widget
asks for, not its present length: an expanding spacer or a squeezed widget
changes length when the row parts, which could loop for ever. (2) The set
length had to be passed in by the dock, because the scene sees only a
length that can grow with the gap. (3) A longer bar than any tried so far
also gives one retry, because the bar's window can resize after the setting
arrives. (4) There is no retry when the icons could not leave room anyway,
so a truly full bar does not flicker.

Checks: tests/tst_PanelScene.qml: new
test_aBarsIconsCloseUpOnceTheHiltHasRoom (8/9/8 icons twice, a longer bar,
and a centred group that must not go back and forth). The steps were also
run as a small node model using the real freePlace: the old way stays
parted, the new one closes up, and neither the set-length, the centred nor
the fit-content case loops.

### A click on a free panel during a wheel turn can make the panel swing nearly all the way round

What happened: endDragMotion always calls restTurn, also while a wheel step
is still easing. restTurn moves wheelRotationAngle and wheelRotationTarget
by whole turns but not turnStepFrom, where the running step began. The next
frame then eases from the old start to the shifted target. Example: start
0, target -15, now at -8. restTurn makes them 352 and 345, and the next
frames ease from 0 towards 345, so the panel jumps back by up to a full
turn and spins round before it stops at the right angle.

Correction: qml/ArchDock/Rendering/PanelScene.qml, endDragMotion():
restTurn() is called only when no wheel step is running; the running step
calls it itself at its end.

Checks: tests/tst_SceneRotation.qml: new
test_aClickDuringAWheelTurnLeavesTheTurn.

### Changing a hidden panel's resting state makes its dock believe it is on screen again

What happened: The presentation controller is reset to a plain open or
collapsed state, which counts as visible on the host. The fact that the
host has hidden the panel is lost, because it is handed over only when
hostConcealed changes, and it does not change. Until the panel is next
shown and hidden, the scene is no longer concealed: animated looks,
decorations and holograms start their timers on a panel nobody can see, and
the backend is told hostPhase 'revealed'.

Correction: plasma-dock-widget/contents/ui/main.qml, onRestingStateChanged:
after reset(), a panel its host still holds hidden is told so again with
applyHostVisibility(false).

Checks: tests/tst_PanelSurfaceIntegration.qml: new
test_aHiddenPanelStaysHiddenAsItsRestingStateChanges; its test panel copies
the widget's wiring, so it cannot itself fail on the old main.qml.
tests/PanelWindowCapabilityTest.cpp: the new line was added to the existing
list of code main.qml must contain, and that check does fail on the old
code.

### A free panel's continuous turning and travel run slower than the set speed whenever frames come slower than every 16 ms

What happened: Each tick moves the panel by a fixed 16 ms worth of its
speed, whatever time has really passed. A Qt Quick Timer fires at most once
per animation frame, so late or missed ticks are lost. On a 30 Hz screen a
panel set to 12 degrees a second turns at about 6, and the travel speed in
icons per second is about halved too. The shared MotionClock used by the
other endless motions measures the real time and does not have this fault.

Correction: qml/ArchDock/Rendering/SceneRotationController.qml: the 16 ms
Timer stays, but each step advances by the time that really passed, held
between 0 and 250 ms. The clock is taken anew whenever the Timer starts or
stops.

Note: lastStep is set in the Timer's own onRunningChanged, so it covers the
turn and the travel together, not only `running`.

Checks: tests/tst_SceneRotation.qml: new test_slowFramesKeepTheSetSpeed,
which allows at most one frame every 0.1 s.


## Layouts and folders

### On a Radial panel the Twin Plasma Blade's hilt is drawn over the first icon, and the free gap is left on the opposite side

What happened: The hilt is painted under or over the first icon, and an
empty hole the size of the hilt stays on the other side of the arc. The
pure functions were run (LayoutEngine, then DecorationJob.sceneText).
Radius 150 with 8 icons: hilt centre at 74,126 and the first icon's middle
at 66,121, 10 px apart. Radius 190, where the ends are not joined, is
correct: the nearest icon is 92 px away. Every other 'middle' part, such as
the Raptor Hull's launcher seat, moves to the arc's start in the same way.
The parting of the row was added in d34742d, after 0.1.1-56, so the empty
hole on the wrong side is new.

Correction: qml/ArchDock/Rendering/DecorationJob.js, extended(): when the
two ends of an open path are joined, the closed path now starts at the open
path's middle (path.middleAt if given, else half its length). The points
are ordered middle, second half, bridge, first half, and the icons' slots
are carried round with them. Parts, edge features and the launcher seat
that stand in the middle therefore stay in the arc's middle.
ContourFrames.js is unchanged. Commit 0ae306c. Measured with node, 8 icons
of 52 px: at radius 100/150/183 the hilt was 9/6/5 px from icon 0 and is
now 85/90/92 px from the nearest icon. Radius 190 is unchanged at 92 px,
and the icon points stay on the icons.

Checks: tests/tst_DecorationScene.qml: new
test_aRadialPanelsMiddleStaysTheMiddle with helper onRadial (radius 100,
150, 190; twin blade hilt and Raptor Hull seat). It imports
DecorationJob.js by relative path. Run in node with a small stand-in for
QtTest: fails on the old code, passes on the new.

### On a ring or other closed panel with Spacing below 8, a travelling icon jumps across the gap instead of moving round

What happened: The formula places slot count at margin + count * pitch and
slot 0 at margin, which are 2 * margin apart on the ring. The icon
disappears at one side of the gap and appears at the other in one frame, at
every wheel notch and again and again with continuous motion. The function
was tried with radius 190 and 52 px icons, in steps of a twentieth of a
slot. Spacing 2 with 6 icons gives a jump of 374 px, where spacing 8 never
moves more than 10 px. The newer hiltPlacement carries the icon through the
same gap correctly, and the tests only try spacing 8. The fault was already
in 0.1.1-56.

Correction: qml/ArchDock/Rendering/LayoutEngine.js, closed branch of
trackPlacement(): past the last slot an entry crosses the whole remaining
gap to the first slot, the same rule hiltPlacement uses. Whole slots stay
where they are. Commit 83e6037. Measured with node on a ring of radius 190
with 6 icons, largest move per twentieth of a slot: spacing 2 was 374 px
and is now 37 px, spacing 0 was 276 px and is now 47 px, spacing 8 is
unchanged at 10 px.

Checks: tests/tst_DockGeometry.qml: new
test_closedUpEntriesTravelOverTheGap (ring, ellipse, hexagon; spacing 0, 2,
8). In node it fails on the old code and passes on the new.

### Icons on a 3D Möbius strip jump from behind the band to the front after every lap

What happened: pathWindow reports a loop of `count` slots for the Möbius
strip, and both the continuous travel and the resting wheel subtract that
loop. surfaceProgress then falls by exactly 1 in one frame (icon 0 of 6
goes from 1.13 to 0.13 at the same x and y). The 3D scene turns the stand
by half a turn and changes depthPush, so all icons and stands flip from
behind the band to in front of it at once. The gradual coming round the
edge that the code describes happens only half the time. The fault was
already in 0.1.1-56.

Correction: qml/ArchDock/Rendering/LayoutEngine.js, pathWindow(): the loop
of the Möbius layout is twice the entry count, because only a second lap
brings an icon back to its own side of the band. Commit 68bb2da. Measured
with node, 6 icons: the loop was 6 and is now 12; surfaceProgress at travel
0 and at the loop is now 0.125 both times, where it was 0.125 and 1.125.

Checks: tests/tst_DockGeometry.qml:
test_mobiusPanelHoldsItsIconsOnBothLoops extended with a lap and a whole
loop. In node it fails on the old code and passes on the new.

### With an icon in a decoration's launcher seat, all icons on a travelling free panel jump one place at every round

What happened: The loop is worked out with entryCount, but the row's icons
are placed with rowEntryCount (one less). When the travel is brought back
by entryCount, the row, whose own loop is one slot shorter, is moved by one
place in a single frame. Tried with 7 icons, 6 of them in the row: the
first icon stands at 375,115 at travel 7 and at 210,20 after the cut back
to 0. Continuous motion shows the jump on every round, the wheel when it
comes to rest after that many notches. The fault was already in 0.1.1-56.

Correction: qml/ArchDock/Rendering/PanelScene.qml: trackWindow calls
LayoutEngine.pathWindow with rowEntryCount instead of entryCount. The baked
branch is unchanged. Commit 6520f9c. Measured with node, 7 icons with one
seated: icon 0 jumped 190 px at the end of a round at radius 190 and now
jumps 0 px.

Note: With two icons, one of them seated, the single icon left in the row
no longer travels. This matches a panel with only one icon.

Checks: tests/tst_PanelDecoration2D.qml: new
test_theRowTravelsWithoutTheSeatedEntry (loop, places after a whole loop,
pitch and drag, with entry 0, 1 and 4 seated). It needs the baker and a
window, so it has NOT been run; only checked with qmllint.

### Dragging the icons round did nothing with one of the first two icons in a decoration's launcher seat

Correction: qml/ArchDock/Rendering/PanelScene.qml, travelPitch: it measures
the first two entries that are in the row, skipping seatedIndex, and needs
rowEntryCount of at least 2. It is in the same commit as layout-folders-4
(6520f9c), as the two belong together. Measured with node on a ring of
radius 190 with 6 icons in the row and the first icon seated: 70 px and 0
degrees before, 190 px and 60 degrees now.

Checks: Covered by test_theRowTravelsWithoutTheSeatedEntry in
tests/tst_PanelDecoration2D.qml (travelPitch and dragMotion). NOT run, see
layout-folders-4.

### On a Star panel the Twin Plasma Blade's hilt gets no room of its own, so icons stand on it

What happened: hiltPlacement computes the hilt's room as max(length /
count, min(hilt, length - (count - 1) * size)). With size 1 the second part
is 0 or less, so the hilt gets only the even pitch. Tried at radius 190:
the first icon should stand 94 px from the hilt's middle. It stands 82 px
away with 8 icons, 55 px with 12 and 41 px with 16, while half the hilt is
64 px long. With 12 icons the two nearest icons stand on the hilt. A ring
or a hexagon keeps the room. New since 0.1.1-56 (d34742d); the test covers
no star.

Correction: qml/ArchDock/Rendering/LayoutEngine.js, trackPlacement(): an
icon size below 1 is accepted, as the star counts its outline as length 1.
Commit eaca7a1. Measured with node at radius 190: the nearest icon to the
hilt's middle with 8/12/16 icons was 82/55/41 px and is now 94 px each
time. Positions on a star without a hilt are the same.

Checks: tests/tst_DockGeometry.qml: test_aHiltPartsTheRow now also checks
the star with 2, 8, 12 and 16 icons, and that nothing changes without a
hilt. In node it fails on the old code and passes on the new.

### On Spiral, Grid and Floating panels the Twin Plasma Blade's hilt still lies under icons

What happened: An icon stands on the hilt, although the changelog for this
change says that a panel's icons all stand on the light and icons no longer
stand on a hilt. Tried at radius 150 with 52 px icons: on a spiral with 5
icons the middle icon is 2 px from the hilt's centre, and with 6 icons 24
px. On a grid and a floating panel with 6 icons the first icon is 13 and 10
px from it. Half the hilt is 64 px long. The documents name no exception
for these layouts.

Correction: qml/ArchDock/Rendering/DecorationScene.js: new
partsRoundHilt(layout) and wornOn(decoration, layout), which reuses
withoutRoundParts. PanelScene.qml: middleHilt is false on Spiral, Grid and
Floating, so hiltRoomAt is 0 there. renderers/PanelDecoration2D.qml: hands
wornOn(...) to the baker as decorationData, so the light is drawn without
the hilt; the other decorations and layouts get null and are drawn as
before. Commit 598d16c.

Note: PanelDecoration3D.qml is not changed. These three layouts have no
generated 3D platform (PlatformGeometry.shapeForLayout returns null and
PanelRegistry::genericScene3D does not list them), so a free panel never
draws a 3D decoration on them, and an edge panel's scene is always
horizontal or vertical (SceneDefinition.js).

Checks: tests/tst_DecorationScene.qml: new
test_aHiltIsLeftOutWhereIconsCannotPart, passes in node (the functions it
calls do not exist in the old code). tests/tst_PanelDecoration2D.qml: new
test_aGridWearsTheTwinBladeWithoutItsHilt, NOT run, only checked with
qmllint.


## Icons and looks

### A 3D icon keeps its old outline, size and place when icon size, tile options or icon style change

What happened: Flat panel: the solid keeps the picture and the shape taken
earlier, so the changed icon size or offset has no effect. After enlarging
the icons, the small picture taken at the old size is stretched and looks
blurred. 3D panel: the picture on the solid is live and changes, but the
solid under it does not. A larger picture is cut at the old outline, and a
smaller one leaves the solid's outer part empty. It stays so until the
icon's source, the relief or the 3D switch changes, or the program
restarts.

Correction: qml/ArchDock/Rendering/IconScene.qml: new string property
solidLayout describes how the icon's picture lies in the glyph layer at
rest: logicalSize, glyph width and height, tile on or off, tile icon scale
and offsets, tint, mask, and the style's own reflection layer. When it
changes while a solid is wanted, a 120 ms timer (solidLayoutSettle) calls
refreshSolid(). refreshSolid() records the layout it used in
solidLayoutTaken, so nothing is retaken twice. Hover and press scaling are
left out on purpose. Committed together with icons-renderers-6 (3d3c1cf).

Note: A short restarting timer replaces Qt.callLater. Studio sliders write
a value on every mouse move, so callLater would still cut a solid, encode a
PNG and leave a file for each step. The key also holds the icon style's own
reflection layer, because that layer lies inside the picture and follows
the Reflections switch.

Checks: tests/tst_IconScene.qml: test_solidFollowsItsPicturesLayout (new)

### Moving stands on flat panels never rest while the panel is covered or hidden

What happened: The stands' motion runs on unseen: the shared clock keeps
stepping 30 times a second, and Spin, Float and Wobble request canvas
paints as they turn, for as long as the panel is covered. Holograms, moving
looks, decorations and the same stands on a 3D panel all stop then.

Correction: IconScene.qml: the stands' SteadyPhase now runs only while
pedestalMotionActive && shown && windowShown. pedestalMotionActive itself
is unchanged, so a stand keeps its pose while the panel is covered and goes
on from there.

Checks: tests/tst_IconScene.qml: test_standRestsWhileItsPanelIsNotSeen
(new)

### Moving light of Plasma, Circuit, River and Magma leaves out one side of square, triangular and polygon panels

What happened: The moving light is drawn on every side but the last: three
of a square's four sides, two of a triangle's three. The side closing the
shape stays without it. Because each side is a single piece, the light also
jumps from whole side to whole side instead of sliding.

Correction: qml/ArchDock/Rendering/renderers/PanelProcedural2D.qml: new
function lightTrack() returns the track for the moving light. It goes back
to the first point on a closed shape, and long sides are cut into short
stretches (about 72 round the track, as on a ring). paintFlowingLight()
(River, Magma) and the energy canvas's loop (Plasma, Circuit) both draw
along it. LayoutEngine.surface() is unchanged.

Checks: tests/tst_PanelMaterials.qml: test_movingLightRunsRoundEverySide (4
looks, 5 closed shapes and an arc) and test_gleamShowsOnTheClosingSide (a
pixel check), both new. lightTrack() was also run against LayoutEngine.js
in node for 8 layouts: closed shapes end at their first point, and open
ones end at their own last point as before.

### River, Magma and Picture looks draw a halo on edge panels and bars, where the band is meant to have none

What happened: A dark blurred shade 8 to 14 pixels wide is drawn round the
band. The band leaves only about 4 pixels at its sides, so on a bar the
shade is cut off straight at the bar's edge. The code's own comment and
docs/CURRENT_STATE.md (about line 374, 'PanelProcedural2D draws no halo on
a band') say a band has none.

Correction: PanelProcedural2D.qml, paintPicture(): the halo pass is skipped
when geometry.bandWidth > 0, the same rule onPaint uses for the other
looks. Free panels keep their halo.

Checks: tests/PanelWindowCapabilityTest.cpp,
edgeBandsOfferNoNeonOrAuroraGlow: added a check of the source line. It is
not a pixel test because, as tst_PanelScene.qml says, the offscreen grab
draws no Canvas shadow.

### The Reflections switch paints a tiny upside-down copy of the icon over the icon's foot instead of a reflection under it

What happened: Nothing is reflected below the icon. A squashed copy, about
11 pixels wide and 3 high for a 52 pixel icon, is drawn upside down at 16 %
strength on the icon's own lower part. It grows with the icon size. It is
also part of the picture that holograms, 3D icons and 3D panels take from
this layer.

Correction: IconScene.qml: the second Kirigami.Icon in the glyph layer (the
squashed upside-down copy) is removed. The style's own reflection layer
(styleReflection) stays.

Checks: tests/tst_IconScene.qml: test_flatIconHoldsItsPictureOnce (new)

### Different programs and panels write different 3D icon pictures to the same file

What happened: The second picture has replaced the first in the shared
runtime folder. When the first panel's 3D view is made anew it loads that
file and wears the other panel's or an unapplied draft's picture, larger,
smaller or shifted, on its own unchanged solid. The file is also written in
place, so another program can read it half written.

Correction: IconScene.qml, refreshSolidPicture(): the saved picture's file
name is now made from the program's name, the icon, the pixel size,
solidLayout, and the glyph scale, glyph opacity and reflection opacity in
force when the picture is asked for. Different pictures, and different
programs, no longer share a file. Committed together with icons-renderers-1
(3d3c1cf).

Note: The state's own scale and opacity are in the name too, so a picture
taken during a hover or of a minimised application cannot replace the
normal one. Gathering is done by the timer described under
icons-renderers-1, not by Qt.callLater.

Checks: tests/tst_IconScene.qml: test_solidFollowsItsPicturesLayout also
checks that two layouts give two files and the same layout gives one. The
program's name in the file name is not tested.

### The attention pulse runs on where no running indicator can be seen

What happened: An endless animation runs on an item that is not drawn. A
running animation keeps the panel's window producing frames, so the idle
computer stays awake for it until the application is looked at.

Correction: RunningIndicator.qml: new property seen (default true); the
pulse runs only while pulseEnabled && visible && seen. IconScene passes
seen: root.shown && root.windowShown. pulseEnabled is unchanged.

Checks: tests/tst_IconScene.qml: test_attentionPulseRestsWhileItIsNotSeen
(new)

### The running mark grows past its icon with many windows

What happened: The mark is 4 pixels long for each window without a limit:
80 pixels for 20 windows, longer than the icon. From about 17 windows it
reaches under the neighbouring icons at the usual 8 pixel gap. When the
application becomes active, the mark shrinks to its short fixed length.

Correction: RunningIndicator.qml: new property maximumLength (default
Infinity) bounds only the part that grows with the window count. IconScene
passes logicalSize * 0.72. A length set by a style and the active
application's length are not bounded.

Checks: tests/tst_IconScene.qml: test_runningMarkStaysUnderItsIcon (new,
horizontal and vertical)

### A river or magma panel in 3D jumps each time its flow loop starts over

What happened: The first layer moves exactly one whole texture repeat per
loop, so it closes. The second layer moves 0.6 repeats along the band and
0.2 across it, so at the wrap it is suddenly in another place. On the river
half of the ripples, and with them the refraction, the sky and the glitter,
jump. On magma the ripples and the second lava layer under the crust jump.
The shader's own comment (lines 53-54) says nothing should jump at the
loop, and the documentation asks for a 'regular looped flow'. The same line
also stretches the second layer by 1.7. On a closed ring the texture has a
whole number of repeats so that it closes without a seam, and 1.7 times
that number is usually not whole, so the second layer has a standing seam
where the ring closes. The last release had the same line.

Correction: qml/ArchDock/Rendering/optional3d/flowing-surface.frag: the
second layer is now vec2(flowUv.x * 2.0 - flowOffset, flowUv.y * 1.7), so
it drifts one whole repeat per loop and has whole repeats round a closed
shape. The lava's shimmer uses flowUv.x * 12.566371 instead of 12.0, two
whole waves per repeat.

Checks: tests/RendererCapabilityTest.cpp,
realScenePixelsQualityAndFallback: with Magma, the picture at flowOffset 1
must match the one at 0 (less than a tenth of the difference at 0.5). It
runs only with the real graphics backend. River uses the same shader line
but is not measured, because its ripples show too faintly on that theme
mesh. The shimmer's step at the seam has no test.

### Stand animation Float jumps back on 3D panels for hexagon, crystal and star stands

What happened: Every stand turns slowly by 90 degrees in 4 s (divided by
the animation speed) and then snaps back to 0 degrees. A quarter turn looks
the same only on round, four-sided and eight-sided plain stands. A hexagon
or crystal repeats every 60 degrees, so it snaps by a visible 30 degrees. A
five-pointed star snaps by 18 degrees, and a texture on a round stand snaps
by the full 90. This repeats for as long as the panel is shown. The same
fault was already corrected for flat panels (IconScene.qml:188-197, commit
a380e40, 'a whole turn never jumps back'), but not in the 3D scene.

Correction: qml/ArchDock/Rendering/optional3d/PanelScene3D.qml: new
pedestalLoops (4 for Float, otherwise 1) multiplies both the stands' phase
and the SteadyPhase duration, as IconScene does. Float now ends in a whole
turn before the phase starts over; the pace is unchanged.

Checks: tests/RendererCapabilityTest.cpp, edgeStandsStandUnderTheirIcons: a
floating hexagon stand must turn past 100 degrees; the old code never
passed 90. It runs only in the private 3D edge session
(ARCHDOCK_TEST_EDGE_3D).


## Panel Studio

### Panel Studio's preview and Segments list do not follow applications that start, close or are pinned

What happened: The preview in Studio keeps drawing the old set of icons,
and the Segments rows keep listing the old applications, until something
else replaces the session. withLiveEntries() writes the new entries into
the same field object that the current session holds, so the comparison
made afterwards finds no difference and the new session is never assigned.
Checked by running the real function in node: after an entry was added,
drawnEntriesKey(old session) equals drawnEntriesKey(new session), and both
sessions share the same field object. Panels that use previewEntries work;
the only test covers just those.

Correction: qml/runtime/SettingsEditorModel.js, withLiveEntries(): the
segments field is replaced by a merged copy in a new panelFields array,
instead of being written into. The session it was given keeps its old
entries, so liveEntriesTimer in SettingsPopup.qml sees different keys and
assigns the new session.

Note: The field is matched by its key ('segments') instead of by object
identity. The effect is the same, and it does not depend on array elements
keeping their identity.

Checks: tests/tst_SettingsEditorModel.qml,
test_previewEntriesWhereSegmentsAreNotOffered: extended with a session that
has a segments field. The test's JavaScript was run in node: it passes on
the new code and fails on the old.

### Switching 3D on is refused while a flat-only setting is changed but not applied

What happened: The backend refuses the whole draft, because the changed
field is not offered on a 3D panel. The switch shows On, the panel on the
desktop stays flat, and the footer reports that draft validation failed
because the field is unavailable. Apply fails for the same reason until the
switch is turned off again or the draft is cancelled. Studio already drops
refused fields in this way, but only when settings change outside
(SettingsPopup.qml:507-513).

Correction: qml/runtime/SettingsPopup.qml, refreshProjection(): when the
backend refuses with errorCode unavailable-panel-field and errorField is
one of the pending panelChanges, that change is set back to its baseline
and the draft is projected again. Each try removes one change, so the tries
end. The repair loop in queueEditorReload() is replaced by a plain
refreshProjection() call, and the property projectionRefusedField is
removed.

Note: The tries are bounded by the number of pending changes instead of a
fixed count. The outside-change path now uses the same code, so it also
reacts to that one error code only; the backend sets errorField for no
other code.

Checks: tests/PanelWindowCapabilityTest.cpp,
rendererSwitchRetainsOnlyUnchangedInactiveFields: a Studio with an
unapplied panelpaper switches Platform presentation on (no error, true3d)
and off again (the panelpaper is back). It runs only in builds with Quick
3D.

### Removing an imported picture gives Glass instead of the look the panel had

What happened: The panel becomes Glass (stands fall back to "panel"), not
Neon again. docs/repairs/OWNER-LIST-PIECE-5.md:47-52 promises that a Neon
panel is Neon again. The import row is shown only while "Imported picture"
is already the chosen look, so the code that remembers the earlier look
always sees "picture" and stores nothing. The test passes because it calls
usePicture() directly on a Neon panel.

Correction: qml/runtime/SettingsPopup.qml, setFieldValue(): when a look is
changed to 'picture' from something else, the earlier look is stored in
lookBeforePicture under the key that takeOffPicture() reads.

Checks: tests/PanelWindowCapabilityTest.cpp, studioPicturesComeAndGo: with
a picture imported, the look is set to aurora and then to Imported picture
through setFieldValue; removing the picture must give aurora (the old code
gives neon). The first-time path that opens the file chooser is not driven,
so that no real file dialog opens in a test; it runs the same new line.

### After Discard with the window staying open, Studio keeps the discarded draft's rows and theme

What happened: The changes are gone, but the pages still show the settings
the discarded draft offered, settings that the saved panel does offer stay
missing, and the preview can still use the discarded theme. It corrects
itself only at the next edit or reload. Checked by running the real
functions in node: after load, setPanelValue, withProjection and cancel,
panelFields, the baseline (a field that vanished in the draft is missing
from it) and themeDefinition are still the draft's.

Correction: qml/runtime/SettingsPopup.qml, unappliedChangesDialog: after
Discard, discardStudioChanges() is followed by loadEditor(selectedPanelId),
then by the switch that was asked for.

Note: The reload runs for every Discard, not only for the targets 'new:',
'update' and 'restart'. While an update holds the settings,
continueSwitch() opens the Updates page for any target and the window stays
on this panel, a case the listed targets miss. The cost is one extra load
when the window then goes to another panel.

Checks: tests/PanelWindowCapabilityTest.cpp, studioEditsOnePanelAtATime: a
stand shape is drafted, Add panel asks, the dialog's Discard signal is
sent, and the stand look must no longer be offered. Needs the new include
QQmlExpression.

### An open colour or picture chooser changes a different panel after Studio switches panels

What happened: The colour or picture chosen for panel A goes into panel B's
draft and is shown on B at once; Apply saves it there. In the second case,
cancelling the chooser sets panel A's earlier look on panel B. The
decoration package dialog guards against this with themeTargetPanelId (line
4041); the colour and picture choosers do not.

Correction: qml/runtime/SettingsPopup.qml: new helper dropChoosers() sets
colorField, pictureRow and pictureFallback to null and then closes
colorDialog and pictureDialog. It is called in selectPanel,
editProfilePanel, leaveProfileMode, the external branch of
onSelectedPanelIdChanged, and discardStudioChanges.

Note: discardStudioChanges() calls the whole helper, so an open chooser
also closes there instead of staying open with an answer that is ignored.

Checks: tests/PanelWindowCapabilityTest.cpp, studioEditsOnePanelAtATime:
the three waiting values are set and must be gone after editPanel, after
selectedPanelId is set from outside, and after discardStudioChanges. The
test does not open real choosers.

### An Edge draft mixes old and new sizes when the panel's size changes outside Studio

What happened: Only the size whose saved value changed is taken again,
unswapped, and the other keeps its old swapped value. Checked by running
the real functions in node: a thickness change from 56 to 70 gives a left
panel 56 wide and 70 high, so 70 px long instead of 800. A length change
from 800 to 900 gives a left panel 900 wide and 800 high. Not confirmed in
the running program: that the backend saves these two sizes unchanged. That
part is from reading.

Correction: qml/runtime/SettingsEditorModel.js, rebase(): when a kept Edge
change turns the panel across and the saved width or height changed
outside, a changed height becomes the drafted width and a changed width
becomes the drafted height. The other size keeps the draft's own value.
Saved sizes that were never turned are left alone.

Checks: tests/tst_SettingsEditorModel.qml,
test_edgeMovedAcrossTurnsWidthAndHeight: six cases, including a length and
a thickness typed in the draft. Run in node: passes on the new code, fails
on the old.

### Clicking the section or place that is already chosen removes its highlight

What happened: The open section looks unselected, although its page is
still shown, until another section is chosen. On the new panel page the
chosen place looks unchosen while "Add to desktop" still uses it.

Correction: qml/runtime/SettingsPopup.qml: the section buttons in the side
list and the place buttons on the new panel page restore their checked
binding with Qt.binding() after each click.

Checks: tests/PanelWindowCapabilityTest.cpp: studioEditsOnePanelAtATime
clicks the place already chosen; the test function that checks the Studio's
text colours in every theme clicks the Overview section twice and checks
the lit text colour. Both use real mouse clicks.

### Profiles stayed highlighted after Keep editing

Correction: Same lines and same commit as studio-7: clicking Profiles while
a profile's panel has unapplied changes restores the binding, so only the
section still open is lit after Keep editing.

Checks: tests/PanelWindowCapabilityTest.cpp, studioEditsAProfilesPanel:
clicks Profiles with a pending change and compares the text colours of the
sections while the question is open.

### "Browse themes" opens the Presets page, which has no themes

What happened: Studio goes to Presets, where no theme is listed. The
platform decorations the row speaks of are on the Appearance page the user
just left. For a panel of a profile, the Presets page is not offered, so
the button leads to General instead.

Correction: qml/runtime/SettingsPopup.qml: removed
scene3DUnavailableRows(), its two calls (Appearance and the 3D page) and
the action 'browse-3d-themes'. The 'Platform decorations' cards on the same
Appearance page stay as they are.

Note: No hint was put in its place. An existing test states that a session
or panel without 3D gets no note about it.

Checks: tests/PanelWindowCapabilityTest.cpp,
studioPlainSurfaceOffers3DWhereItWorks: the check for subTabIndex 6 is
replaced by one with the arc layout (no Browse themes action, Platform
decorations present). It can fail on the old code only in the private
native session with a 3D renderer, because the row never appeared without
one.

### The "Placement detail" line never names the setting Plasma refused

What happened: The warning shows only the general error code. The parts
naming the field, the requested value and the observed value are left out.
The two lists come from C++ as QVariantList, and diagnostics() accepts only
values that pass Array.isArray(). The project's own notes say such lists do
not pass it (docs/CURRENT_STATE.md:6859). Read only: that these nested
lists arrive in the script in that form is taken from those notes.

Correction: qml/runtime/PlacementStatus.js, diagnostics(): accepts any
object with a whole-number length instead of requiring Array.isArray(), so
the lists from C++ are read.

Checks: tests/tst_PlacementStatus.qml, new
test_listsThatAreNoScriptArraysAreRead: a list<var> property and a
list-like object that is no script array. Its JavaScript was run in node:
passes on the new code, fails on the old through the list-like object. The
native list<var> itself needs a real QML run.

# The second reading

The corrected program (commit 6e4fb21) and the new plasma look were read in
full once more, in the same way. 21 findings came in and all were real; two
of them were each found twice, which leaves 19. All are corrected, and
three more that were met on the way.

### Bars

#### A removed bar that is brought back still loses its widgets' settings, places and free room

What happened: The widgets come back with default settings, or with the
older ones held in the record, and the arrangement and free room are gone.
This is one of the two cases the correction was written for. BarCorona.h
says of removeBar that it serves a removed panel brought back too. The kept
data stays under the old number as dead data until 100 later removals push
it out. The correction works only for a profile, whose panels keep their
numbers.

Correction: src/bars/BarCorona.cpp: the new helper keptBarFor() picks the
kept source once when a bar's containment is newly made. It takes the
record's own id if that is kept, else the newest kept bar whose Order or
Widgets holds one of the record's non-dock widget keys. barContainment
passes that id through followRecord and followWidgets for the kept widget
settings and the arrangement, then lets the copy go once the bar stands
under its own id. The bar list also names the id a bar had before it was
removed (BarRecord::formerId), which is asked for before the widgets' keys.
src/bars/BarHost.cpp applyRecords now keeps every containment that is no
longer listed (new public BarCorona::keepForLater) before any bar is made.

Note: removeBar() no longer keeps the bar itself; keepForLater() is the
only place that does. It would otherwise have kept the old bar again after
the new one had taken it. BarHost::applyRecords is removeBar's only caller
and always keeps first. The window deletion and the removeBar loop stay
where they were.

Checks: tests/run-bar-host-smoke.sh, extended. A bar with another clock key
gets nothing and the kept copy stays. The same clock under a new id while
other bars stay gets its settings, and the kept copy is let go. The same
clock under another new id after a bar host restart gets its settings,
places and free room, including a group's. The host start and stop became
the functions start_host and stop_host.

#### Free room before a dragged group of dock icons on a bar is saved but never read back

What happened: The group moves back against its neighbour instead of
staying where it was dropped. The next drag on that bar writes the gaps
without that value, so it is lost for good. The new C++ code in
src/bars/BarWidgets.cpp (reorderedArrangement, renamedArrangement) splits
at the last ':' and carries the value correctly, but the bar still ignores
it. This is an old fault.

Correction: plasma-bar-containment/contents/ui/main.qml, appletGaps: each
saved entry is split at its last ':', so 'group:<id>:<pixels>' is read. The
writer (applyPlan), removeSlot, and the C++ code in BarWidgets.cpp were
checked and needed no change.

Checks: tests/PanelWindowCapabilityTest.cpp,
dockWindowsAndBarPopupsFollowTheirRules: takes the appletGaps code from
main.qml and runs it on '12:30;group:main:140;14:0' (new include
QJSEngine). In node the new code returns both gaps and the old code drops
the group's, so the test fails on the old code.

#### The bar program also keeps outdated screen numbers for windows after a screen change

What happened: The bar compares its new screen number with the windows' old
ones. It stays shown over a window it should hide for, or hides for a
window on another screen, until the backend next reports a window change.

Correction: src/bars/BarHost.cpp: the search for the screen a window mostly
lies on moved out of applyWindows into the helper screenIndexOf().
evaluateBars calls it for every window with the current screen list before
it decides on any bar. It already runs after every layout, so it follows
each screen change.

Checks: None. BarHost has no unit test, and the bar host smoke test runs
with one screen; a test needs a second private screen that is switched off.
The existing hiding steps of tests/run-bar-host-smoke.sh cover the moved
code on one screen.


### Panels, screens and profiles

#### The Reflections switch is hidden on a flat panel although one of its icons has a style that draws a reflection

What happened: The Reflections row is not shown, although switching it
would change what this panel draws. The new rule looks only at the panel's
own icon style and never at the styles given to single icons.

Correction: src/panel/PanelWindowSettings.cpp,
PanelWindow::panelSettingsEditorFields: a new local check,
entryStyleReflects, tells whether an icon with a style of its own draws
that style's reflection: its tile is on and no custom tile replaces the
style. The showReflections row is now also offered in that case. Each
referenced style is resolved once, and only when nothing else already shows
the row.

Checks: tests/PanelWindowCapabilityTest.cpp,
reflectionsShowWhereSomethingMirrors extended: one icon with neon-green (no
row), dark-orb (row), custom tile (no row), that icon's tile off (no row).

#### A profile whose pictures add up to more than 32 MiB can no longer be exported at all

What happened: The whole export is refused with the bare code
profile-assets-limit-exceeded. Before the correction the same profile was
exported, without its pictures. The new code itself calls a picture an
extra whose loss leaves the panel its normal look, but it applies that only
to a missing file.

Correction: src/persistence/ProfileStore.cpp, transferAssets: the limit for
all of a profile's pictures together is now
ThemePackage::MaximumPackageAssetBytes (256 MiB) instead of 32 MiB; the
limits of 256 files and 64 MiB per file stay.
qml/runtime/SettingsPopup.qml, performProfileAction: the error
profile-assets-limit-exceeded is now shown as a plain sentence naming both
limits, for export and import.

Checks: tests/ProfileStoreTest.cpp, largePhotosTravelWithTheProfile (3 x 12
MiB, export and import); tests/PanelWindowCapabilityTest.cpp,
studioSaysWhyAProfilesPicturesAreTooMany (257 icon pictures). The 256 MiB
limit itself is not tested, as that would write too much data.

#### A Quit from the command line refused because of a profile still leaves Arch Dock recorded as quit

What happened: The record of the refused Quit is still there, so D-Bus
activation is refused with 'Arch Dock was quit for this login and does not
start on its own'. The panels stay without their backend until you start
Arch Dock by hand. README and docs/CURRENT_STATE.md say that only an
accepted Quit keeps it stopped. The comment at PanelWindow.cpp:624 says a
refused Quit leaves nothing behind. The same happens when the D-Bus call
itself ends in an error or its 30 s timeout. 0.1.1-56 has the same fault.

Correction: src/panel/PanelWindow.cpp, quit(): when it refuses because a
profile is being applied or waits to be recovered, it now clears the
recorded intentional stop. src/main.cpp, quitArchDock: when Quit is
answered with an error, the record is cleared if Arch Dock's service is
still registered on the bus.

Note: quit() clears the record directly instead of using refuseQuit,
because that helper also sends the update's notice, which would be wrong
here.

Checks: tests/PanelWindowCapabilityTest.cpp,
quitRefusedForAProfileLeavesNothingBehind. The main.cpp part has no unit
test, because no existing test covers the command line's error reply.

#### A panel Plasma lost while an update or an unrecovered profile held changes is not put back when that hold ends

What happened: The recovery passes do nothing during the hold and are not
repeated afterwards. The missing edge panel stays missing until something
else starts a recovery (a screen change, a change to a panel, another
restart of Plasma or Arch Dock). In case 2 the check of lost free panels,
the settling of hiding and placement, and a blocked preset trial are left
undone as well. In case 1 this also contradicts src/updates/UpdateHold.h,
which lists 'Plasma's panels put back after Plasma restarted' as not held.

Correction: src/panel/PanelWindow.h and PanelWindowScreens.cpp:
recoverNativePanels now remembers (m_nativePanelRecoveryHeld) that a pass
was skipped for a busy profile, or that the last pass could not remake a
panel during an update. The new resumeHeldPanelRecovery() schedules the
usual recovery passes once neither holds any more. PanelWindow.cpp calls it
from the existing handlers for profile changes and for the end of an
update.

Note: The comment in src/updates/UpdateHold.h is corrected as well, because
it said something that is not so.

Checks: tests/PanelWindowCapabilityTest.cpp,
aLostPanelIsPutBackOnceNothingHoldsItUp, for both the profile and the
update case. It is declared, listed in privateBusTests and added to
plasma-own-edge-test in CMakeLists.txt.

#### After screens are plugged in or out, Arch Dock compares windows and panels by outdated screen numbers

What happened: That window keeps its old screen number, so the panel on the
same screen no longer counts it: a panel that should hide stays shown over
a maximized window. A window can also be counted for a panel on another
screen. It lasts until that window is moved, activated or renamed, or the
virtual desktop or activity changes.

Correction: src/WindowItem.h keeps the screen's name (outputName), and
src/WindowWatcher has a new static screenIndexOfOutput() that finds its
number among the screens of now. PanelWindow::nativePanelVisibilityDecision
(PanelWindowNativePlacement.cpp) uses that number and falls back to the
reported one. WindowModel::updateWindow also notices a changed name.
src/bars/BarHost.cpp had the same fault: a window's screen number is now
worked out in evaluateBars instead of applyWindows.

Note: BarHost.cpp is corrected as well, because bars had the same fault;
its calculation is moved, not changed.

Checks: tests/PanelWindowCapabilityTest.cpp,
windowsAreFoundOnTheScreenTheyNameNotItsOldNumber, added to
two-screens-test in CMakeLists.txt. BarHost has no unit test; only smoke
scripts exist for it.

#### A free panel's own screen is overwritten with the stand-in screen while its screen is unplugged

What happened: The record's saved screen id is replaced by the id of the
remaining screen, so Arch Dock forgets which screen the panel belongs to.
It is put right only if the screen comes back and the panel is found there.
A profile saved meanwhile, or a panel removed or whose widget is made again
meanwhile, keeps the wrong screen.

Correction: src/panel/FreePanelController.cpp, synchronize() and remove():
when Plasma shows the panel's desktop on no screen (discovery screen -1),
the record keeps its own screenId instead of taking the id of the stand-in
screen that has its number. A record without an id still gets one from its
number.

Checks: tests/PanelRegistryTest.cpp: recoversFreePanelHostLifecycle
extended (screen away, and an empty id), and
removesFreePanelHostLifecycleSafely has a new case (removal refused while
the screen is away).

#### The remembered edges of Plasma's own panels are kept by screen number and not cleared when the screens change

What happened: The Edge list is worked out from another screen's panels: a
free edge is missing from it, or an edge where a Plasma panel stands is
offered.

Correction: src/panel/PanelWindowScreens.cpp, handleScreensChanged(): the
remembered edges of Plasma's own panels, kept by screen number, are cleared
when screens change. This happens before the return for a busy profile, so
it is never skipped.

Checks: tests/PanelWindowCapabilityTest.cpp,
noPanelIsPutOnAnEdgeOfPlasmasOwnPanel extended: the edges offered are asked
anew after a screen change with no report from KWin.


### Layouts

#### In an Arch Dock bar the Twin Plasma Blade's hilt is drawn over an icon when the parted group has an odd number of icons

What happened: The hilt is centred on the middle of the first-to-last icon
extent. With an odd number, the row puts one icon more before the gap than
after it, so the gap's middle lies half a slot further on. Worked out with
the real LayoutEngine functions in node (icon 52, spacing 8, hilt 128.5
wide): with 9 icons the hilt covers 266.0-394.5, but the icon before the
gap ends at 292 and the next one starts at 428.5. So 26 px, half an icon,
lie under the hilt, and 34 px stay empty on the other side. With 3 icons it
is the same 26 px. With 8 icons it is right. This breaks the documented
rule that app icons never stand on a blade of light's hilt. The same line
was already in 2146450; the first scan's correction rewrote the function
around it and left it. The existing tests only check that the group parts,
not where the hilt then stands.

Correction: qml/ArchDock/Rendering/PanelScene.qml: a new helper barGroup(),
used by barGroups, gives the group parted for the hilt two more values.
hiltAt is the middle between the two icons either side of the gap, measured
from the group's start; hiltExtra is how much longer the hilt makes the
group. A group of one icon gets the hilt's whole room after its icon and is
that much longer; placeBarHilt parts the group first and then puts the hilt
at place + hiltAt, and its close-up check uses hiltExtra.
qml/ArchDock/Rendering/LayoutEngine.js covers the two other layouts:
metrics() lets a full Vertical curve with a middle hilt grow as long as its
row, as the horizontal curve does, and lobeTravel()/entryGeometry() move
the icons beside a flat Moebius strip's hilt off it while the others of
their loop close up.

Note: The gap is taken from the drawn icon places instead of a slot
formula, so a segment with its own spacing is right too. The Moebius strip
in 3D wears no decoration, so PanelScene.middleHilt is now false there and
its icons do not move. On a Moebius strip at its smallest radius a complete
clearance is only possible from 6 icons (4 icons are clear too, 5 are about
5 px short, 1 to 3 have no room for it); leaving the hilt out there would
have changed panels that have no problem.

Checks: tests/tst_PanelScene.qml: test_aPartedGroupStandsClearOfTheHilt (9,
8, 3 and 1 icons, and a segment with its own spacing).
tests/tst_DockGeometry.qml: test_aFullVerticalCurveKeepsTheHiltClear and
test_aFullMobiusStripKeepsTheHiltClear. The two geometry tests fail on the
old LayoutEngine.js.

#### A free panel moved in Panel Studio too close to another is pushed away, but the place it ends up at is never saved

What happened: The correction for free-panels-entries-1 is incomplete. The
comment at line 1404 says the place is saved with the report after the
push, but savePlace() returns at once: placeToSave is only set by your own
drag, and the push itself runs with movingItself = true, so it does not set
it either. The panel's record keeps the asked place, not the one where the
panel stands. Studio then shows the wrong X/Y. When Arch Dock puts a lost
panel back, or a profile saved from this record is applied, the panel goes
to the place that was too close, and those moves do not push it apart
again.

Correction: plasma-dock-widget/contents/ui/main.qml, keepApart(): where the
panel really moves itself away it now sets movingItself = placeToSave =
true. The report 400 ms after that move calls savePlace(), which clears
placeToSave and calls freePanelMoved, so the record gets the place where
the panel stands. The comment above the properties says so too.

Checks: tests/PanelWindowCapabilityTest.cpp,
dockWindowsAndBarPopupsFollowTheirRules: one more required piece of
main.qml's text (movingItself = placeToSave = true directly before the
container is moved). It is a text check; there is no behaviour test of this
part of the widget.

#### An icon size put back to its saved value beside a new thickness is lost when the panel's settings change outside Studio

What happened: rebase()'s keep() replays the changes in key order into an
empty map. iconSize comes first and equals the saved value, and the map
does not hold the new thickness yet, so changedValue drops it. Only height
is left. The candidate sent to the backend then has no iconSize, and the
backend scales the icons with the new thickness although 52 was chosen.
Checked in node with the real functions: before the rebase { iconSize: 52,
height: 100 }, after it { height: 100 }, and transactionPanelCandidate has
no iconSize.

Correction: qml/runtime/SettingsEditorModel.js, rebase(): keep() replays
iconSize after all other keys, so the saved icon size chosen beside a new
thickness is kept whichever was edited first. Where an outside change of
the Edge takes the turned width and height away, iconSize goes through
changedValue() again and is dropped if it equals the saved one.

Note: The key list is built with iconSize appended at the end instead of
sorted, so the order of the other keys does not depend on the sort being
stable.

Checks: tests/tst_SettingsEditorModel.qml,
test_iconsFollowTheThicknessUntilTheirSizeIsSet extended: iconSize 60,
height 100, iconSize 52, then rebase; the other order; an outside change of
the thickness; an outside change of the Edge with the saved icon size and
with one of its own. It fails on the old file.

#### A free panel in the Spiral layout loses its last icon at some layout scales (rounding error)

What happened: The last icon is not drawn and cannot be clicked, though the
spiral has room for all of them. The remaining icons are spread over one
place fewer. The missing icon appears only when the wheel moves the icons
round, and then another one is missing. Adding or removing an icon, or one
step of scale, brings it back, so it looks random.

Correction: qml/ArchDock/Rendering/LayoutEngine.js, trackPlacement(): an
open track counts as too short only when its pitch is smaller than the icon
by more than rounding (size * (1 - 1e-9)). The spiral, whose length is
exactly its icons side by side, now shows every icon at every layout scale.

Note: The one other bare comparison of this kind (hiltPlacement, pitch <
size) is unchanged: a spiral has no hilt room, and an arc's length with a
hilt is not derived from the icon size, so there is no exact equality to
lose.

Checks: tests/tst_DockGeometry.qml: test_aSpiralShowsEveryIconAtEveryScale
(icon sizes 16, 32, 52, 72, scales 0.5 to 2.5 in steps of 0.05, 2 to 20
icons). It fails on the old file. A wider run of the functions gave 260
faulty combinations of 9430 before and 0 after.


### Looks

#### Twin Plasma Blade in 3D: the gas column runs through the middle hilt and is thicker than it, so the dark metal hilt is wrapped in red gas

What happened: The column's radius is 1.25 x 0.4 = 0.5 of the band's half
width, its middle at height 0. The hilt's middle box (h 0.95) reaches 0.475
to the side and 0.45 up. Along that box (about 2.1 half widths, everything
between the two rubber rings) the column's front therefore lies in front of
the metal and passes the depth test. The shader works out the light's way
through the whole column as if no hilt were in it, so the hilt is covered
by up to 80 percent of glowing gas. This brings back in 3D the fault the
changelog says is corrected ("The twin blade's hilt is dark metal. It was
drawn through by the red light it should cover"). While the blades are
still in the hilt (bladesOut 0) the light level is 0 but the cover is not,
so the hilt has a dark film over it. Worked out with the scene function at
half width 26: one line of plasma from 0 to 700 with radius 10.4 (13 after
widening) through the box from 303 to 397, which is 12.35 to each side and
11.7 high.

Correction: qml/ArchDock/Rendering/DecorationScene.js: scene() now cuts the
plasma's centre lines at a hilt that stands in the middle, 0.45 of a half
width inside the hilt's mouths, using the new function clearOfHilt(). It
cuts only when the contour still has a middle part shaded as a cylinder, so
a stand's piece stays whole. A bar gives two open lines, a closed band one
open line. src/decorations/DecorationTubes.cpp addPlasma(): an open line's
threads are measured on from the line before it, so the two blades do not
show the same threads; the half-ball ends and rounded tips are the existing
code.

Note: framesAlong needed no change: it already works line by line, and
addPlasma only needed the running length. The opening sweep (bladesBack in
plasma-column.vert) also needed none, as it moves only points past the
mouths.

Checks: Added tst_DecorationScene.qml test_plasmaStaysOutOfAMiddleHilt
(bar, given hilt place, ring, stand's piece). Extended
DecorationLightingTest::plasmaIsARoundColumn (two blades, gap, thread
measure). RendererCapabilityTest::decorationsStandAsSolids has a
twin-plasma-blade row and a check that the hilt is not red. Corrected
test_aStandsPieceHasNoRoundParts: a twin blade's stand piece is gas alone
and has no elements.

#### The new plasma follows Panels > Glow, a setting Panel Studio hides on every panel wearing a decoration

What happened: The blade is drawn with halo = 1: its threads are added up
to one bright, near-white light and the panel stands' plasma discs are 70
percent brighter, instead of the approved look of clear threads in
see-through gas. No setting is seen that could change it back. The other
way round, without a saved glow you can never choose the bright form the
code was written for. The amount also depends on the look of the hidden
platform (glowFitsLook(textureMaterial)), which is not seen either. On a
holographic panel, where Glow is hidden too, the lit plasma discs still
take the saved value.

Correction: PanelScene3D.qml: panelGlowAmount and panelGlowing count only
while no decoration is shown. The new plasmaGlowAmount (0 on a hologram or
without plasma, otherwise the panelGlow setting, default 0) feeds
PanelDecoration3D and through it the stands, and litPanelReach follows it.
PanelWindowSettings.cpp panelGlowDrawn() offers glow and reach on a
non-holographic 3D panel wearing a decoration, never the glow colour.
SettingsPopup.qml panelGlowApplies() hides the rows on Appearance and
Overview unless the decoration is plasma, which it learns from the new
DecorationScene.hasPlasma() through colourControls().plasma.
PanelScene.panelGlows is true for a plasma decoration with a glow. The
hidden glow no longer widens every glowing decoration's halo either.

Note: The Glow colour row is hidden in C++ for every decorated panel
instead of in Panel Studio, because no decoration uses that colour. The
Glow section has its own description on plasma.

Checks: PanelWindowCapabilityTest::panelGlowIsOfferedWhereItIsDrawn (3D
plasma, other decoration, hologram, flat, and the Studio rows).
tst_PanelScene.qml test_panelGlowCountsAsReachingPast (3 new rows).
RendererCapabilityTest::edgePanelGlowAgreesWithTheView (plasma and hull).
tst_DecorationScene.qml test_eachDecorationOffersTheColoursItHas (plasma
flag).

#### The plasma discs' own time depends on where the stand is now, so on a turning panel their threads race, stop and run backwards

What happened: ownTime = time + dot(stand's place in the scene, (1.1, 0.7,
0.4)) / stand's size. It is meant to make each disc different, but the
place is read anew in every frame. On a ring of radius 150 pixels with
stands reaching 25 pixels, a full turn swings ownTime by about 8 units to
each side, while the clock gives 1 unit a second. At a moderate turning
speed the discs' threads flicker several times too fast on one half of the
way round and run backwards on the other. With the decoration's animation
switched off, where the panel's own gas stands still, the discs still
flicker as long as the ring turns.

Correction: plasma-stand.vert no longer uses the stand's place: ownTime =
time + threadSeed. PlasmaStand.qml has the new property threadSeed. In
PanelScene3D.qml each entry has its own PlasmaStand (standPlasma,
threadSeed = index * 7.3) that copies its looks from StandDecoration3D's
`disc`, and both stand nodes wear it through standDecorationMaterial.
StandDecoration3D's `material` is now always the ordinary surface.

Note: The uniform is called threadSeed, not seed, because plasma-stand.frag
has a function parameter named seed. Cost: one more small material object
per icon and a few property updates per frame per stand on a plasma panel.
No extra pass: the shader is the same and each stand is drawn by itself
already. On other panels the object exists but is never used. A folder's
stands are flat pieces (StandPiece2D) and never had this fault, so nothing
changed there.

Checks: RendererCapabilityTest::decorationsStandAsSolids, plasma-blade-blue
row: all six stands wear a disc in the plasma's colour, each with a
different threadSeed. The steady pace while turning is not measured by a
test.

#### A holographic plasma blade no longer shows the Rainbow light finish

What happened: The blade and the stands are drawn in one plain colour, the
blade's designed one or the chosen light colour. Before the gas column, the
hologram read the decoration's picture, in which the rainbow is painted,
and Panel Studio still offers the finish for the holographic panel. On the
same panel without the hologram the rainbow is drawn.

Correction: HologramSurface.qml has `rainbow` (0) and `rainbowSpan` (64),
and hologram-surface.frag uses the same colour wheel as the plasma shaders
in place of ownColour when no picture is used. PanelDecoration3D's
hologramPlasma binds them to the plasma's finish and its closed length (or
64). StandDecoration3D's hologram uses span 0, which means by angle round
the middle. decoration-stand-hologram.vert hands over the place on the
stand when there is no picture.

Checks: New row rainbow-plasma in
RendererCapabilityTest::hologramsDrawAsLight: the column's material has the
rainbow, and at least 4 of 6 hues are seen between the icons. The
holographic stands' rainbow has no test of its own.

#### White or grey chosen as Light colour turns a plasma blade (and every coloured light) red

What happened: The gas comes out red. A colour without a hue has hue 0 and
strength 0 in hexToHsl, and recolourLight then takes hue 0 (red) with at
least 80 percent of the old light's strength. With #808080 the red blade's
gas #ff2a1f becomes #e93535, and a blue one becomes red in the same way.
The setting's own words are "The colour of its lights". It is the same flat
and in 3D, and older than the plasma look, but the new gas takes its colour
from it.

Correction: DecorationScene.js: the new function colourless() tells a
white, grey or black by the difference of its strongest and weakest part
(below 0.06). recolourLight() then returns a colour without saturation, as
light as the lighter of the old light and the chosen colour, with the old
alpha. scene() leaves a flame's own hue alone for such a colour.

Note: For dark grey and black the lighter of the two is used too, not the
chosen lightness. Someone who picks grey expects a light without colour
that still shines: a dark blue already gives a bright blue light, and black
must not put the lights out. So #808080, #202020 and #000000 all give a
mid-grey light.

Checks: tst_DecorationScene.qml test_aColourlessLightIsNotRed: #ffffff,
#fffefe, #f4f6ff, #808080, #202020 and #000000, on blue and red blades,
plus alpha kept, a real hue still moved, and candle flames.

### Found while the corrections were read once more

#### Icons of a free panel turned with Layout angle stood beside it

What happened: On a straight, curved or grid panel with a Layout angle the
icons were laid out in the box as it is after turning and then turned
again. They stood off the panel, up to 222 px at 90 degrees.

Correction: `LayoutEngine.metrics` also gives the size before turning
(`plainWidth`, `plainHeight`), and icons and surface are laid out in that
box (`unturnedBox`) before they are turned.

Checks: tests/tst_DockGeometry.qml `test_aTurnedRowStaysInItsBox`. The
numbers of all 15 layouts at angle 0 are the same as before.

#### On a 3D ring the Twin Plasma Blade's hilt stood a quarter turn from the gap between the icons

What happened: The icons part at the top of the ring, while the
decoration's middle, where the hilt is, stood at the right.

Correction: `PanelScene3D.hiltAtTop` starts the ring's centre line at the
top for a decoration with a middle hilt.

Checks: tests/RendererCapabilityTest.cpp `decorationsStandAsSolids`, row
twin-plasma-blade.

#### A profile larger than the backup could hold could be imported but not applied

What happened: Applying a profile takes a backup first. With a profile of
up to 256 MiB the backup could pass its own limit of 256 MiB, and the
profile was refused.

Correction: `ConfigurationBackup::MaximumBytes` is 512 MiB. The pictures of
a deleted profile stay in the store and count too;
docs/KNOWN_LIMITATIONS.md says so.

# The third reading

The program with the second round of corrections (commit 4199ec2) was read
a third time, now by what a person does with it: every setting from end to
end, using the dock, the bars, and everything that is saved and brought
back. 27 findings came in and all were real. They are corrected, with three
more met on the way and three small leftovers.

### Bars: places and hiding

#### Bars on two edges that meet at a corner cover each other, and a side bar covers Plasma's own top or bottom panel

What happened: Both windows take the same corner of the screen, on the same
layer. The upper one hides the other's first or last icons and takes their
clicks. Over Plasma's own bottom panel, a left bar covers the application
launcher and a right bar covers the clock end. A top or bottom bar does
step aside for Plasma's own tall side panels, so only half of the case is
handled.

Correction: BarHost::layoutBars (src/bars/BarHost.cpp) lays out the top and
bottom edges first and remembers each always-shown bar's rectangle,
together with Plasma's wide panels. A new pure function, takenAtCorners in
src/bars/BarLayout, works out how much of a side edge these take at its top
and bottom, counting only what reaches into the side bars' own depth.
placeOnEdge now takes those two ends (TakenEnds) in place of its unused
margin argument, and Fill means the room left between them. Offsets and the
middle are still measured on the whole edge, so a side bar that is already
clear stays exactly where it was.

Found by the second reader and corrected too: With two Plasma panels along
the same screen edge, one on top of the other, a side bar could still cover
the inner one. A panel was ignored when it stood at least its own depth
away from the screen's edge.

Checks: tests/BarLayoutTest.cpp: added takenEndsMoveOnlyBarsThatReachThem
and whatReachesACornerTakesItFromTheSideEdge;
barsStandSideBySideFromTheirEnds uses the new argument.
tests/run-bar-host-smoke.sh: a filling left bar between a Plasma panel
above and a bottom bar, then with the bottom bar hiding (two new checks).

#### A hidden bar brought back by a file drag or a touch swipe stays up and still counts as hidden

What happened: The bar stays over the windows until a mouse pointer happens
to enter and leave it. While it is on screen the dock still treats it as
hidden: its motion rests, and a plasma blade stays drawn back into its
hilt, so a file cannot be aimed at its icons properly.

Correction: BarWindow::event (src/bars/BarWindow.cpp and .h) passes every
event type to a new followPointer. DragEnter counts as inside, DragLeave
and Drop as outside; TouchBegin counts as inside, TouchEnd and TouchCancel
as outside. Mouse, drag and touch are three separate flags, and
pointerInside() is true while any of them is set. The usual 400 ms delay
then hides the bar and arms KWin's edge again.

#### Bars keep clear of a widget window that is gone when its bar is removed while the window is open

What happened: The widget window goes with its bar, but the others still
make room for it. Top and bottom bars stay pushed aside or shortened by its
width, and a bar on the left edge stands that far off the edge. This lasts
until another widget window is opened and closed, or the bars are started
again.

Correction: BarCorona::setWidgetWindow now also takes the bar's containment
and remembers whose widget window is open;
plasma-bar-containment/contents/ui/main.qml passes Plasmoid.
BarCorona::removeBar clears the area when the removed bar is that one, and
the existing widgetWindowChanged signal clears BarHost's copy and lays the
bars out again. One bar's window closing no longer clears the area of
another bar's window.

Checks: BarCorona has no unit test, and the smoke starts the bar host from
a records file, where widgetWindowChanged is not connected.

#### On a second display the bar's widget window opens on the first one, while the bars move aside on the second

What happened: The widget list appears on the first display, as tall as the
bar's own display. On the bar's display the bars are pushed aside or
shortened for a window that is not there. The report for this piece lists a
second screen only under 'Not checked'.

Correction: New invokable BarCorona::putOnBarScreen(widgetWindow,
barWindow) sets both the window's QWindow screen and its layer-shell screen
to the screen of the bar's window. WidgetWindow.qml calls it in
Component.onCompleted before the window is shown, and main.qml passes the
bar's window as barWindow.

Checks: tests/tst_BarView.qml: added
test_theWidgetWindowOpensOnItsBarsScreen, which checks that the corona is
asked once, with the dialog and the bar's window, before the dialog shows.
The C++ part, setting the screen, has no test.

### Bars: widgets

#### A bar's widget loses its settings when two profiles share the bar but not the widget

What happened: The widget comes back with Plasma's default settings, and it
loses its dragged place because it gets a new applet id. The correction
that keeps widget settings across a profile change works only when the
whole bar leaves the list. A bar that stays while its widget list changes
keeps nothing.

Correction: src/bars/BarCorona.cpp: the KeptBars store now also takes
single widgets. New keepWidget() copies a keyed widget's settings under
KeptBars/<bar>/Widgets/<key>. followWidgets calls it before it destroys a
widget whose key the record no longer lists, and a destroyedChanged(true)
handler in rememberWidget calls it when the user removes a widget with
Plasma's own menu. keepBar no longer wipes a bar's entry: it replaces only
the arrangement and the widgets standing on the bar. After a bar is made,
forgetKeptArrangement drops only its arrangement, and a widget's copy goes
when it is used, so copies of widgets that are not on the bar survive the
bar leaving and coming back. followWidgets looks under the bar's own id
when the bar stayed. It also maps the widget's former applet id (kept in
the 'Ids' group) to the new one, so its place and free room return. Limits:
100 bars as before, 100 widgets per bar, oldest dropped first
(forgetKeptWidget, listKeptBar).

Found by the second reader and corrected too: Correction needed by the
shortcut fix above: after Undo the destroyedChanged handler was connected a
second time, so a second removal kept the widget twice. That did no harm
before, but once the first call frees the shortcut the second would
overwrite the copy without it.

Checks: Two clocks alternate on a bar that stays, with a restart of the bar
host in between; a new key inherits nothing; settings and dragged place
return; the bar itself goes while it holds the other clock and comes back.
The hand-arranging script became the function arrange_bar. Removal with
Plasma's menu and Undo have no automatic test.

#### Move up and Move down for segments do nothing on a bar where anything was ever dragged

What happened: The groups of icons stay in their old order on the bar for
good, although the setting is saved and Panel Studio shows the new order.
The same fault was corrected for the Widgets page's Move left and Move
right, but not for segments.

Correction: PanelWindow::barHostRecordsJson (src/panel/PanelWindowBars.cpp)
now lists each bar's segment ids in their saved order as 'groups', read
from the panel registry; a panel that is only on trial uses its own
definition. BarRecord and parseBarRecords read the list. The bar host keeps
the last order it followed in a new containment setting GroupOrder
(plasma-bar-containment/contents/config/main.xml, BarArrangement::groups)
and in the kept bars. New reorderedGroups() in src/bars/BarWidgets.cpp,
called at the end of BarCorona::followWidgets, rewrites only the group
places of the arrangement, in the slots groups already hold, and drops the
free room of the moved group. The shared helpers sharedNames and movedNames
were taken out of reorderedArrangement.

Checks: tests/BarWidgetsTest.cpp: anArrangedBarFollowsItsSegments (with
data), aSegmentAddedToAnArrangedBarMoves, and additions to
anArrangedBarFollowsANewOrder and anArrangementOutlivesItsWidgetsIds.
tests/BarRecordTest.cpp: groupsAreReadInTheirOrder.
tests/PanelWindowCapabilityTest.cpp: barsFollowTheirRecords checks saved
order, draft and Cancel. The bar-host smoke checks that groups follow new
records on an arranged bar.

#### A widget's keyboard shortcut is not kept when its bar goes and comes back

What happened: The widget returns with its settings and place but without
its shortcut, although the change notes say widgets in a bar keep their
settings.

Correction: src/bars/BarCorona.cpp: keepWidget writes the widget's
globalShortcut as portable text to KeptBars/<bar>/Shortcuts under the
widget's key, and followWidgets sets it on the widget made again unless a
live widget on any bar already has it (shortcutTaken). releaseShortcut
frees the shortcut of widgets about to go, in keepForLater and before
followWidgets destroys a widget, so one made in the same pass can take it.
Because it sits in keepWidget it also covers widgets taken out of a bar
that stays.

Found by the second reader and corrected too: A widget removed with
Plasma's own menu kept its keyboard shortcut registered while its Undo
notification showed. A widget made again from the kept copy in that time
could not get the shortcut. The kept copy is dropped on use, so the
shortcut was lost for good.

### Panel Studio and looks

#### Icon Tiles > Glow is not offered for the default tile, although that tile is drawn and its glow works

What happened: The user cannot give the ordinary tile a glow, unless the
tile mode is switched to custom. A glow already stored (for example set in
custom mode, then switched back) keeps shining with no row to turn it off.

Correction: PanelWindow::panelSettingsEditorFields in
src/panel/PanelWindowSettings.cpp decides the three tile Glow rows
(iconTileGlow and the two that follow it) by what the tile draws: tiles
drawn, not bare on a decoration, and no texture or a texture that glows.
The tile material test is gone, so an ordinary tile offers Glow.

Checks: tests/PanelWindowCapabilityTest.cpp,
tileSettingsFollowTheBareIconsOnADecoration (extended).

#### A tile glow keeps shining after choosing a tile texture that takes no glow, with no row to switch it off

What happened: The Glow rows disappear, but on a flat panel the glow is
still drawn round the tile and cannot be turned off until another texture
is chosen.

Correction: qml/ArchDock/Rendering/IconScene.qml has a new property
tileTextureLook, and tileGlowActive also needs no texture or a texture that
LayoutEngine.glowFitsLook accepts. The drawing and the Studio rows now
follow the same rule.

Checks: tests/qml/tst_IconScene.qml,
test_tileGlowsOnlyRoundATextureThatShines (new).

#### On a 3D panel the tile Glow rows vanished while the glow was drawn

Correction: In the same rule in src/panel/PanelWindowSettings.cpp, the
texture test is skipped when the panel is drawn in 3D, because the 3D glass
tiles do not wear the flat tile's texture. The Glow rows therefore stay on
3D panels whatever flat texture is stored.

Checks: tests/PanelWindowCapabilityTest.cpp,
tileSettingsFollowTheBareIconsOnADecoration (extended).

#### Flow speed is hidden for River and Magma although it sets how fast they flow

What happened: The flow of River and Magma cannot be set, although
CHANGELOG.md:1588 ("Motion speed sets the flow") and
docs/repairs/OWNER-LIST-PIECE-6.md:56 promise it. A speed set earlier on
another look stays in force, unseen and unchangeable. The same happens to
stands that wear Lightning on a 3D panel whose own look is not animated.

Correction: The Lightning capability block in
src/panel/PanelWindowSettings.cpp counts River and Magma among the looks
that flow, and lightning stands on a 3D panel among the things that strike.
The row is called Flow speed or Strike rate accordingly. The comment in
src/model/PanelSettingsSchema.cpp was updated to match.

Checks: tests/PanelWindowCapabilityTest.cpp,
edgePanelIn3DWearsItsOwnPanelpaper (extended, one stale comment corrected).

#### Magnification reach 2.4 cannot be kept: it is saved as 1.0

What happened: The value becomes 1.0, so only the icon under the pointer
grows, and the row for the fall-off disappears. 2.3 and 2.5 work.

Correction: PanelDefinition::fromLegacyMap (src/model/PanelDefinition.cpp)
reads a reach of 2.4 as the old default 1.0 only when the record lacks the
mark magnificationReachChosen, and toLegacyMap always writes that mark.
PanelSettingsSchema.cpp knows the mark as a protected field.
PanelPresetDefinition.cpp, IconPresetDefinition.{h,cpp} and
src/presets/PresetApplication.cpp carry it through user presets.

Found by the second reader and corrected too: The flat look a 3D panel
remembers holds every editor setting, magnificationRadius included. A look
remembered before the default changed holds the old default 2.4. The fix
converted only the record's own reach, not the one in the remembered look.
The start commit still turned it into 1.0 when 3D was switched off, so this
fix added the fault.

Checks: tests/PanelModelTest.cpp,
oldDefaultMagnificationReachFollowsTheNewDefault (extended);
tests/PanelSettingsTransactionTest.cpp,
everyOfferedMagnificationReachIsKept (new);
tests/PresetPreviewSessionTest.cpp,
aChosenMagnificationReachStaysInUserPresets (new).

#### Stands in an opened folder do not take the panel's stand glow colour, look palette and look background

What happened: The folder's stands glow in their look's own colour, wear
the default palette and the default background 0.5, while the panel's
stands beside them wear the chosen ones. This was written down as 'Noticed,
not fixed' in docs/repairs/EDGE-PANEL-FIXES-2026-11.md:736 and is still so;
docs/KNOWN_LIMITATIONS.md does not list it.

Correction: folderPedestalSettings in
plasma-dock-widget/contents/ui/main.qml also copies pedestalGlowColor,
pedestalLookColour and pedestalLookBackground from the panel when the
folder's stands do not have their own style. Folder stands with their own
settings keep theirs.

Checks: tests/PanelWindowCapabilityTest.cpp,
edgeFolderPopupsTakeTheirSettings (extended; it evaluates the binding
itself).

#### Switching 3D off can put back icons too large for an edge panel that was made thinner meanwhile

What happened: The remembered icon size 96 is put back on a panel 60 px
thick, so the icons stand out past the panel. The Size row's own limit then
rises to 96 as well, since it never goes below the present size.

Correction: platformOff in qml/runtime/SettingsEditorModel.js caps the icon
size it puts back at the panel's thickness less 8 px (never under 24) on
edge panels, counting values still in the draft. themeCandidateForTheme in
src/PanelRegistry.cpp applies the same cap when a flat theme is loaded over
a 3D panel.

Checks: tests/qml/tst_SettingsEditorModel.qml,
test_platformOffKeepsIconsWithinAThinnerEdgePanel (new);
tests/PanelRegistryTest.cpp, resolvesThemeCandidatesWithoutMutation
(extended).

#### Removing a picture in a profile's copy of a panel can bring back the desktop panel's earlier look

What happened: The profile's panel gets Glass, the look the desktop panel
had, not one that belongs to the profile. The same goes between two
profiles that hold the same panel.

Correction: qml/runtime/SettingsPopup.qml has a new function lookBeforeKey
that names the remembered look by profile, panel and setting.
setFieldValue, putOnPicture and takeOffPicture use it, so removing a
picture in a profile's copy no longer brings back the desktop panel's look.

Checks: tests/PanelWindowCapabilityTest.cpp, studioPicturesComeAndGo
(extended with a profile that has a picture).

### Using the dock

#### A file or application dropped from outside on a decoration's launcher seat never sits there: the panel's own drop area takes it first

What happened: The item is added to the end of the row like any other drop,
and the seat stays empty. CHANGELOG line 59 promises 'An item dropped on
the free seat of an Empty edge panel or bar now sits there', so that
correction does not reach a real drop. Only the panel's own icons can be
put in the seat by dragging. The C++ tests call seatPanelUrl directly and
so do not see it.

Correction: plasma-dock-widget/contents/ui/main.qml has a new function
seatDroppedUrl(url), which calls the existing seatPanelUrl. Both the seat's
own drop area and panelDropArea.onDropped use it. A drop over the
decoration's launcher seat now seats the first file and pins any others.
The drop is accepted when either succeeds.

Checks: tests/PanelWindowCapabilityTest.cpp,
dockWindowsAndBarPopupsFollowTheirRules: two source-text checks on
main.qml. No test makes a real drop, because the applet's drop handling
only runs inside Plasma.

#### An icon let go in a gap goes before the nearest icon, not into the gap, and can never be dragged to the last place

What happened: Case 1: A is asked to go before B, where it already is, so
nothing moves. Case 2: D lands before A, not between A and B. Case 3: A
lands before D; no drop makes it the last one (farther than two icon sizes
from D there is no target at all, and the drop does nothing). CHANGELOG
line 58 says 'An icon let go between two icons moves there', which holds
only in the half of the gap nearer the following icon. The backend can move
an entry to the end (empty beforeEntryId), but the panel never asks for it.
The existing test (tst_DockEntry.qml test_iconLetGoBetweenIcons) lets go at
x=206, 6 px past the middle of the gap, so it only sees the half that
works.

Correction: FreeEntryPolicy.js has a new pure function placeBefore(row,
movedId, targetId, point, closed). It picks the place before or after the
nearest icon from where both its neighbours are drawn, and it goes round on
closed paths. DockEntry.qml (rowPlaces, nearestEntry, onReleased, new
property rowClosed) uses it, and main.qml sets rowClosed from the scene's
track.

Found by the second reader and corrected too: The side of the nearest icon
was worked out from the two neighbours' directions with equal weight. That
fails where the next icon in order stands on the other side: at the end of
a grid's row, and on an open path (arc, fan, curve) whose wheel travel
shows the last icons before the first.

Checks: tests/tst_FreeEntryPolicy.qml: test_iconLandsWhereItIsLetGo,
test_iconLandsBetweenNeighboursOfARing,
test_iconMovesAmongThoseItMayStandBeside. tests/tst_DockEntry.qml:
test_iconLetGoBetweenIcons has five more rows, and test_pointerReorder has
a new expected result. One source-text check in
PanelWindowCapabilityTest.cpp.

#### The hovered place is a bare number that does not follow its icon when icons before it come or go, and stays set when the hovered icon itself goes away

What happened: Case 1: hoveredIndex still holds the old number, so the
neighbour is magnified instead of the icon under the pointer, and an open
window list closes after 250 ms because its icon no longer counts as
hovered. This lasts until the pointer leaves the icon and comes back. Case
2: hoveredIndex keeps the number of the icon that is gone, so the icon that
takes its place is drawn magnified with no pointer on it, and the panel
counts as hovered: one that turns 'while hovered' keeps turning after the
pointer left, until another icon is entered and left.

Correction: In plasma-dock-widget/contents/ui/DockEntry.qml the hovered
index follows an icon whose place in the row changes while the pointer is
on it. It is cleared when that icon goes away. The new property holdsHover
and function dropHover() are used in onExited, onInputEnabledChanged and
Component.onDestruction.

Found by the second reader and corrected too: An icon whose input is off
could take the hover again. containsMouse can stay true after input is
switched off, until the next pointer event.

Checks: tests/tst_DockEntry.qml: test_hoverFollowsItsIconToANewPlace,
test_hoverEndsWithItsIcon, test_iconLetGoAtItsOwnPlaceStaysHovered.

#### An icon left late took the next icon's hover away

Correction: dropHover() sets hoveredIndex to -1 only when it is still this
entry's own index. A leave that arrives after the next icon's enter no
longer clears the next icon's hover.

Checks: tests/tst_DockEntry.qml: test_lateLeaveKeepsTheNextIconsHover.

#### On a free 3D panel, pointing at an icon drawn outside the widget's box does not count as being on the panel

What happened: The icon itself is hovered and its window list opens, but
the panel's own hover handler does not see the pointer, so the list closes
again after 250 ms. A panel that rests collapsed is asked to close while
the pointer is still on one of its icons, and the backend is told the
pointer is not inside. CHANGELOG lines 1829-1835 say the pointer reaches
the drawing out there. The same fault was corrected for edge panels only.

Correction: In plasma-dock-widget/contents/ui/main.qml dockContent's
containmentMask is drawnArea on a free panel and shownPastArea on edge
panels and bars. The pointer on an icon drawn past a free panel's box now
counts as being on the panel.

Checks: tests/PanelWindowCapabilityTest.cpp,
dockWindowsAndBarPopupsFollowTheirRules: two source-text strings corrected.
No pointer test, because that part exists only inside the Plasma applet.

#### A second folder opened while the first one is open or still closing starts scrolled where the first one was

What happened: The second folder opens scrolled by the first one's amount
instead of at its first items, so its first items are out of view. The
code's own rule is 'Every opening starts at its first children'. The popup
openings (FolderExpansionHost.qml:149) behave the same way.

Correction: FolderTrack.qml and FolderExpansion.qml have a function
toStart(), which goes to the first children without the glide.
FolderTrackHost.qml and FolderExpansionHost.qml remember the last opened
folder (openedAppId) and call toStart() from openFolder() when another
folder is opened.

Checks: tests/tst_FolderExpansion.qml:
test_anotherFolderStartsAtItsFirstChildren (4 rows).

#### The window list goes back to its top and rebuilds every row whenever any of the application's windows changes

What happened: The list jumps back to its first row, so the person has to
scroll down again after each window handled. All rows and their thumbnails
are made anew each time, so they flicker, and a press on a row's button at
that moment is lost.

Correction: In qml/ArchDock/Rendering/previews/WindowPreviewPopup.qml the
list shows a ListModel of window ids. synchronizeRows() updates it in
place, and each row looks its window up by id. A changed title or thumbnail
no longer rebuilds the rows or moves the scrolling. The list height comes
from the row count (52 px each, at most 320).

Found by the second reader and corrected too: The in-place update also ran
when the list changes to another application's windows, and nothing took
the list back to its top. The plain array model had reset the position by
itself. This is the same kind of fault as using-the-dock-5.

Checks: tests/tst_WindowPreviewPopup.qml:
test_changedWindowsKeepTheListAndItsRows.

#### Picking the Sort By or Icon Size that is already chosen removes its tick from the folder's menu

What happened: No size is ticked any more, although Large still applies.
The same happens in Sort By. The tick comes back only when the panel's
entries change for another reason.

Correction: The Sort By and Icon Size entries of a folder's menu in
plasma-dock-widget/contents/ui/DockEntry.qml have autoExclusive: true, so
picking the value in use again keeps its tick. Object names were added to
the two menus and their entries for the test.

Checks: tests/tst_DockEntry.qml: test_folderViewPickedAgainKeepsItsTick
(data-driven, both menus).

#### On edge panels and Arch Dock bars, Icons > Spacing makes the icons larger, past the panel's thickness

What happened: The icon's cell grows from 60 to 100 px and the icon and its
tile are sized from the cell, so the icons grow and pass the 60 px panel,
besides standing further apart. Spacing therefore gets round the limit that
Icons > Size has on these panels (thickness less 8, which only counts the
default spacing). Between 0 and 4 Spacing does not change the icon size at
all. On a free panel the icons stay 52 px at every spacing.

Correction: qml/ArchDock/Rendering/LayoutEngine.js has a new shared
function edgeCellSize(iconSize), which returns iconSize + 8, the sum the
C++ size limit already uses. main.qml (baseCellSize), LivePanelPreview.qml
(dockRow) and tests/TruthMatrixPanel.qml use it. Spacing now only sets the
gap between cells. The spacing property nothing used any more was removed
from main.qml.

Checks: tests/tst_LivePanelPreview.qml,
test_edgePanelPictureTakesEverySpacing: the cell stays 60 at every spacing
and only the gap changes. tests/TruthMatrixPanel.qml follows the applet.
Every line of it marked '// applet' was checked against main.qml.

#### A Flatpak application's icon on a free panel loses its own icon settings when the application is updated

What happened: The icon goes back to the panel's look: its own picture,
label, style, tile and folder view are no longer found, and the old
settings stay behind in the record under a key nothing uses. It happens at
every update. Any entry reached through a link whose target changes with
the version is hit the same way.

Correction: src/model/IconEntryIdentity.cpp forFreeUrl hashes the path as
added, with links left unresolved. The new formerForEntry gives the
identity older records used. src/panel/IconOverrideTransaction.cpp has a
new helper formerIdentity(panel, entry). resolve reads the override under
the old identity only when the new one has none, and prepare moves it on a
change and removes it on a reset. PanelRegistry::resolveIconEntryOverride
and PanelWindow::commitIconOverrideTransaction pass it on.

Checks: tests/IconEntryIdentityTest.cpp:
linkKeepsItsIdentityWhenItsTargetChanges.
tests/IconOverrideTransactionTest.cpp:
overrideOfAnOlderRecordIsFoundMovedAndRemoved.
tests/PanelWindowCapabilityTest.cpp: linkedLauncherKeepsItsIconSettings
(all declared in their classes).

### Trying presets

#### Removing a panel while a preset trial or desktop 3D edit runs on it blocks trials, Panel Studio and edge-panel recovery for good

What happened: The rollback finds no panel record (or, for a built-in edge
panel, a record without its Plasma ids) and the trial's journal is saved as
BLOCKED. Each later Cancel, and each recovery at a new start, fails on the
same test, so the state never ends. From then on: every new preset or 3D
trial answers preview-blocked. Panel Studio refuses to close and refuses to
switch to another panel, make a new panel or run profile actions.
recoverNativePanels returns early in every pass, so an edge panel lost by
Plasma is not put back. Only deleting preset-preview-journal.json by hand
ends it, and INSTALL.md says not to remove recovery journals.

Correction: src/panel/PanelWindowPresets.cpp has a new
endPresetTrialOf(panelId), which cancels a trial running on that panel and
retries the recovery once if the cancel was cut short; removePanel
(PanelWindowNativePanels.cpp) calls it before it removes anything and
refuses with preset-audition-active and a sentence if the trial cannot be
ended. checkRequestedRemovals (PanelWindowFreePanels.cpp) ends the trial of
a panel removed in Plasma, or before it puts the panel back.
recoverPresetPreviewHost accepts that a panel is gone (new
presetPreviewHostGone, or no record left while the registry is readable)
and ends the trial instead of blocking every later preview; for a panel
that is still there it compares host kind and token and uses the panel's
current widget or Plasma panel numbers. removePanelOfWidget lets a new
trial panel without a record through, so Remove Panel ends that trial.

Found by the second reader and corrected too: The panel was looked for
first and Plasma's layout was asked about second. If the layout loads
between the two questions, a panel that is still there counts as gone.

Checks: tests/PanelWindowCapabilityTest.cpp: new
anEdgePanelsTrialEndsWithThePanel (rows menu, edit mode, cancel, start) and
aFreePanelsTrialEndsWithThePanel (menu, in Plasma);
presetTrialsOnANewPanelAreBars extended. Both new functions are in
privateBusTests and in CMakeLists.txt (switched-off-panel-test, timeout 300
to 420; free-panel-profile-test, 420 to 540).

#### Adding, removing or reordering icons on a panel during its trial makes the trial impossible to apply and the first Cancel fail

What happened: The change is written to the stored record at once, so the
record no longer equals the one the trial began with. Further changes and
Apply are refused as a revision conflict. A refused Apply or a Cancel then
rolls back, which also refuses because the record differs from the snapshot
in more than its revision, so the trial becomes BLOCKED and its customised
draft is lost. Only a second Cancel ends it. For a free panel that second
Cancel only verifies the widget and does not put back its geometry, so the
widget can stay at the place or size the trial gave it.

Correction: New PanelWindow::presetTrialRefusal(panelId) in
src/panel/PanelWindowEntries.cpp guards commitPanelContentTransaction (add,
remove, move, order), commitIconOverrideTransaction (error code
preset-audition-active with a message), setPanelDecorationSeat and
seatPanelUrl (before anything is pinned); panelIconRoom reports the reason
as changeRefusal. plasma-dock-widget/contents/ui/main.qml shows that reason
on the panel for a few seconds after a refused drop, removal, reorder, seat
change or folder view change. recoverPresetPreviewHost
(PanelWindowPresets.cpp) puts a free panel's widget back to the place and
size it had before the trial, when the trial can only be ended by recovery.

Checks: tests/PanelWindowCapabilityTest.cpp: new
aPanelsIconsStayAsTheyAreDuringATrial (all refusals, other panels
unaffected, Apply works, changes work afterwards, source check that the
applet shows the reason) and
aTrialThatCannotBeTakenBackLeavesAFreePanelWhereItStood (private bus; in
privateBusTests and in CMakeLists.txt free-panel-profile-test). The
applet's notices have no behaviour test.

#### With an interrupted profile change waiting for recovery, the messages say to wait for a run that will never finish

What happened: The refusal itself is intended (a test covers it), but the
text says "A profile is being applied. Quit Arch Dock again when it has
finished." No profile is being applied, so waiting never helps; the change
has to be recovered on Panel Studio's Profiles page, which no message
mentions.

Correction: New PanelWindow::profileRecoveryWaits() and
profileBusyMessage() in src/panel/PanelWindowPresets.cpp give the present
sentence while a profile runs, and 'An earlier profile change was
interrupted. Open Profiles in Panel Studio and press Recover Interrupted
Apply first.' while one waits for recovery. quit() (PanelWindow.cpp),
removePanel and bringBackRemovedPanel (PanelWindowNativePanels.cpp) use it
with unchanged error codes. The updater has a new hook profileRecovery
(ArchDockUpdates.h) and line L37 with the same sentence, chosen in
guardsAllow (ArchDockUpdates.cpp) instead of L29.

Found by the second reader and corrected too: The comment on lineCode still
gave the range as L1-L36, but the fix adds L37.

Checks: tests/PanelWindowCapabilityTest.cpp
quitRefusedForAProfileLeavesNothingBehind now checks the message of quit,
removePanel and bringBackRemovedPanel; tests/UpdateInstallerTest.cpp
theGuardsComeBeforeTheNetwork checks L37 beside L29.

### Small leftovers, corrected besides

- A widget removed from a bar left its number in the bar's saved places.
After
  a restart Plasma could give that number to a new widget, which then stood
at
  the old one's place. `arrangementWithReturned` (src/bars/BarWidgets.cpp)
lets
  go of it; tests/BarWidgetsTest.cpp `widgetsMadeOnABarTakeTheirOwnPlaces`.
- An icon dragged out of a decoration's launcher seat into the row stayed
in
  the seat. It now leaves it; tests/tst_DockEntry.qml
  `test_iconLetGoBetweenIcons`, row out-of-the-seat.
- Adding, moving or removing a widget of a bar while a preset was tried on
it
  made the trial's Apply fail. Those changes are now refused while it runs;
  tests/PanelWindowCapabilityTest.cpp
`aPanelsIconsStayAsTheyAreDuringATrial`.

# The fourth reading

The program with the third round of corrections was read a fourth time, by
the order in which things happen, by looks changed while they are shown, by
installs and updates, and by extreme numbers. 19 findings came in and all
were real; none was serious. They are corrected.

### Bars

#### Two bar widgets that come back after a restart can swap places: a returned widget's new applet id is taken for one that was already standing

What happened: The clock stands where the notes were, with the free room
the notes had, and the notes stand where the clock was. This is saved in
the bar's Arrangement. With only one of two removed widgets coming back, it
can take the other one's old place, and its id is then in the Arrangement
twice. The third round corrected this only for widgets that were kept
nowhere (`fresh`), not for returned ones that get an old id.

Correction: arrangementWithReturned in src/bars/BarWidgets.cpp now treats
the new id of every widget just made as left over from an earlier holder,
for returned widgets as well as fresh ones. Such a name is translated
through `returned` or dropped. The comment in BarWidgets.h says so.

Checks: tests/BarWidgetsTest.cpp, widgetsMadeOnABarTakeTheirOwnPlaces:
added the case of two widgets that swapped ids, and the case of one widget
back with the id of the one still away.

#### While a preset is tried on a bar, a refused remove or move still changes the bar: the widget loses its place or stays where it was dragged

What happened: Remove: the widget stays, but its place and the free room
before it are already deleted, so it jumps behind everything else on the
bar and stays there after the trial, also after Cancel. Move: the bar keeps
the dragged order while the record keeps the old one. Panel Studio's
Widgets page then shows another order than the bar, and the next change of
order there puts the dragged widget back. No reason is shown on the bar.
The header (PanelWindow.h:204) says the widgets stay as they are during a
trial.

Correction: Remove: removeSlot in
plasma-bar-containment/contents/ui/main.qml only asks the corona and no
longer touches Arrangement or AppletGaps. Move: applyPlan passes the
Arrangement and AppletGaps from before the drag to BarCorona::moveWidget,
which keeps them with the arrangement the drag left in m_ownMoves (new
private struct OwnMove). BarHost now watches the answer to moveBarWidget.
On false or an error it calls the new BarCorona::takeBackMove, which uses
the new pure function arrangementWithoutMove (BarWidgets).

Checks: tests/BarWidgetsTest.cpp: new aRefusedMoveGivesTheBarItsPlacesBack.
tests/PanelWindowCapabilityTest.cpp: a new block after the appletGaps check
runs the real removeSlot and applyPlan from main.qml in a script engine.

#### A bar widget removed with its own menu during a trial makes Apply fail, and the tried look is lost

What happened: The saved record gets a new revision, but the trial still
holds the settings from before. Apply then always fails with
"stale-revision", the trial is rolled back and what the user tuned in it is
gone. A trial change that reaches the bar host lists the removed widget
again, so it reappears on the bar until the trial ends. Plasma's Undo is
refused during the trial: the widget is shown again but is in no record,
and goes when the trial ends. This is the failure the trial refusal was
added to prevent for the other three calls.

Correction: During a trial PanelWindow::barWidgetRemoved notes the key in
the new m_widgetsRemovedInTrials (per panel) and returns true without
changing the record. barHostRecordsJson and barWidgetList leave noted keys
out. The new takeOutWidgetsRemovedInTrials removes them from the record
through barWidgetRemoved once no trial runs on that panel. It is called
from publishBarRecords, from removePanel (before the panel's settings are
kept) and from stopIntentionally (after the trial is cancelled).

Checks: tests/PanelWindowCapabilityTest.cpp: new
aBarWidgetRemovedDuringATrialLeavesTheRecordAfterIt, instead of a step in
aPanelsIconsStayAsTheyAreDuringATrial. It covers a change in the trial,
Apply, a second preset in the first one's place, Cancel, and the bar
removed during its trial. Needs no session bus.

#### The bars program keeps running without any bar when the last bar goes while that program is still starting

What happened: Nothing asks it to quit again: the handler for the name
appearing only asks whether bars can hide. An idle arch-dock-bars process
stays with no bars until a bar is added and the last one removed again, or
Arch Dock quits. CURRENT_STATE.md:2438 says it is asked to quit when the
last bar goes. Quitting Arch Dock in that same moment (stop()) leaves the
process behind for the session too.

Correction: In BarHostSupervisor::askCanHide the answer handler calls
askToQuit() and returns when the supervisor is stopped, or when no bars are
wanted and that is known (m_autostartKnown). It stands after the
UnknownObject retry and before the early return for an unchanged answer.

Checks: tests/PanelWindowCapabilityTest.cpp: new
aBarHostThatComesUpAfterTheLastBarIsAskedToQuit with a new class
StandInBarHost. It is named in the private-bus list in init() and in
plasma-own-edge-test in CMakeLists.txt.

#### A start that cannot load the saved panels deletes Arch Dock's login entry, so bars stay gone after the cause is fixed

What happened: 'The panels could not be read' is treated as 'the user has
no bars'. The saved panels are correctly kept, but the login entry is
deleted. At the next login nothing starts Arch Dock and no bar appears,
although the panels would load again. The bars return only when the user
opens Arch Dock from the application menu, which writes the entry again.
docs/KNOWN_LIMITATIONS.md (line 67) describes a missing start at login only
for 'every panel switched off', not for this case.

Correction: PanelWindow::publishBarRecords returns at once while
PanelRegistry::persistenceBlocked(), so the supervisor is never told that
no bars are wanted and the login entry stays.

Checks: tests/PanelWindowCapabilityTest.cpp: new
theBarsStayWhileTheSavedPanelsCannotBeRead, also in plasma-own-edge-test in
CMakeLists.txt. tests/BarRecordTest.cpp: the empty string is reported as an
error.

### Panels and Panel Studio

#### A free panel dragged on the desktop while Panel Studio shows an unapplied change of it: after Apply it stays where it was dropped, but the new place is never saved

What happened: The panel stays at the new place, but its record keeps the
old x/y. Panel Studio's position fields show the old place, a profile
created now stores the old place and later moves the panel back there, and
a lost panel is put back at the old place. It lasts until the panel is
dragged again. CURRENT_STATE.md:15 says a panel moved by hand is saved
where it comes to rest, and CHANGELOG.md:1732 expects a hand move while
Studio shows changes. The existing test
(aFreePanelMovedByHandKeepsItsPlace) covers only a draft of x that is then
dropped, not Apply. On Cancel the panel goes back to its place before the
draft, which matches the documentation and is not reported.

Correction: PanelWindow.h: StudioDraftHost has a new field movedByHand.
PanelWindow::freePanelMoved (PanelWindowFreePanels.cpp) sets it when the
shown draft of that panel is the only reason not to save. The studioApply
branch of commitPanelSettingsDraft (PanelWindowSettings.cpp) reads it
before m_studioDraftHost is cleared. If the change has no new x/y and
nothing is put back, it calls freePanelMoved after
notifyPanelSettingsTransactionAdopted and followSwitchedPanel, and reads
outcome.revision again from the registry.

Checks: tests/PanelWindowCapabilityTest.cpp,
aFreePanelMovedByHandKeepsItsPlace, extended. A hand move during a draft of
the opacity is saved by Apply, the returned revision is the registry's, and
the panel stays there. A dropped draft still takes the panel back. By
reading, the old code fails the check of the saved place after Apply.

#### A profile applied by its keyboard shortcut while Panel Studio shows an unapplied change of a free panel: Cancel then moves the panel back to where it stood before the profile

What happened: 400 ms later the panel is put at G0, its place and size
before the profile, while its record, and so Studio and new profiles, hold
the profile's place. The desktop and the saved settings disagree until the
panel is moved or the profile is applied again. Cancel should show the
saved panel, which is now the profile's.

Correction: ProfileApplyTransaction has a new optional operation `applied`,
called just before the state becomes APPLIED, both in apply() and when
recover() finishes a committed profile. PanelWindow::profileOperations uses
it to clear m_studioDraftHost and m_studioDraftRestores.
restoreStudioDraftHosts now stops while profileBusy(). The
ProfileManager::changed handler in PanelWindow.cpp starts it again 400 ms
after the profile has ended, if a restore still waits.

Checks: New aProfileAppliedDuringADraftKeepsItsPlace in
tests/PanelWindowCapabilityTest.cpp: a draft shown again after the profile
and then cancelled, and a draft dropped just before the profile. It is
declared in the class, listed in privateBusTests, and named under
free-panel-profile-test in CMakeLists.txt.
tests/ProfileApplyTransactionTest.cpp:
appliesOneVerifiedSetAndBacksUpBeforeMutation checks that `applied` comes
once and last; failedCommitRemovesCandidatesAndRecreatesRemovedOwnedHosts
checks that it never comes on a rollback.

#### In a bar's edit mode an icon can be dragged out of the decoration's seat but not into it

What happened: The seat never takes the icon. If a row icon is within twice
an icon's size, the dragged icon is moved to another place in the row
beside it instead of sitting in the seat. If the seat is occupied and no
row icon is that near, the seated icon's own drop area takes the drop, and
the dragged icon is moved in front of the seated icon's hidden place in the
order. The third round made dragging out of the seat work here (setSeat("")
in DockEntry.onReleased), so the drag now works in one direction only. The
menu's 'Sit in the decoration's seat' is off in edit mode too, so the icon
can only go back after edit mode is closed.

Correction: plasma-dock-widget/contents/ui/main.qml: seatDropArea.enabled
now asks (!root.plasmaEditMode || root.reordersInEditMode), so
representation.overSeat is true over the seat in a bar's edit mode too. The
branch of its onDropped that takes files asks !root.plasmaEditMode, so
files stay refused in edit mode.

Checks: tests/PanelWindowCapabilityTest.cpp,
dockWindowsAndBarPopupsFollowTheirRules: two more lines of main.qml that
must be there, the way that file is already checked. No test drags with a
pointer on a real bar in edit mode.

#### A folder's Sort By or Icon Size choice that is refused keeps its tick, and the setting in use shows none

What happened: Date is ticked and Name is not, although the folder is still
sorted by name. The same happens with Icon Size, Descending, Folders First
and Show Previews. It stays wrong until something else in the panel's
entries changes, such as a window title. The third round added
autoExclusive, so the setting really in use now loses its tick as well, and
it handles the refusal here without putting the tick back.

Correction: plasma-dock-widget/contents/ui/DockEntry.qml: iconsMenu counts
its openings (onAboutToShow). The `checked` bindings of Sort By, Icon Size,
Descending, Folders First and Show Previews read that counter, so every
tick is set from the folder's held view each time the menu opens. The menu
also got the objectName folderIconsMenu for the test.

Checks: New test_refusedFolderViewIsNotTicked in tests/tst_DockEntry.qml,
with rows for sort, size, descending, folders first and previews: a click
whose answer changes nothing, then the Icons menu opened again. By reading,
it fails on the old code.

### How looks are drawn

#### A decorated 3D panel keeps the hidden look moving and redraws its whole 3D scene about 30 times a second

What happened: The decoration is drawn in the look's place and the look's
platform is hidden, but its flow, breathing and lightning go on. Each step
changes textures and materials in the 3D view, so the whole scene is drawn
again about 30 times a second (at the screen's rate with the pointer over
it) with nothing visibly changing. Studio hides the look's own settings
while a decoration is worn, so the user cannot stop it there.

Correction: qml/ArchDock/Rendering/optional3d/PanelScene3D.qml: the old
condition is now `lookAnimated`; new `panelLookSeen` says whether the
panel's own look is still seen; `materialAnimationActive` is both together
and drives `flow`. `breath` also runs when stands wear their own neon,
plasma, aurora, futuristic or magma look. `lightningInScene` counts the
panel's own look only while `panelLookSeen`; the two stand terms stay as
they were.

Checks: RendererCapabilityTest::standsWearThePanelsDecoration extended:
plasma under a decoration does not move, neon stands go on breathing,
lightning strikes only on stands that wear it, and the panelpaper moves
again once the decoration is off. It runs only in the private 3D session
(ARCHDOCK_TEST_DECORATIONS).

#### A 3D panel wearing a decoration goes on animating the hidden panelpaper, so it redraws all the time at rest

What happened: Nothing visible moves, but the hidden look's motion never
stops. The phases flow and breath hold the shared MotionClock (33 ms
steps), or Lightning's timer and fade run. Each step works out
platformMaterial again and moves positionU of the material textures, which
marks the 3D view as changed. So the computer is kept awake and the 3D
scene is drawn about 30 times a second for a picture that does not change.
A flat panel does not do this: there the look is made invisible and its
timers read `visible`. Panel Studio also treats the look as covered and
hides its speed setting (src/panel/PanelWindowSettings.cpp:1816-1822).

Correction: The same as for the finding above. `waterReflections` in
PanelScene3D.qml also asks `!decorationShown`, so the icons' mirror images
are no longer drawn for hidden water.

Checks: RendererCapabilityTest::standsWearThePanelsDecoration also checks
that a river under a decoration mirrors nothing and mirrors again once the
decoration is off.

#### Five decorations without any light keep a light animation running, and Studio offers Animation settings for them that do nothing

What happened: Each has a 'pulse' animation of its lights, but no part that
gives light. On a 3D panel the whole scene is drawn again about 15 times a
second (30 with the pointer over it) with no visible change; on a flat
panel the shared clock only wakes the program for nothing. Studio's
Animation and Animation speed change nothing for these five. Checked with a
script over every decoration that has a light animation, on a row and on a
ring: only these five have no light that the animation reaches.

Correction: DecorationScene.js: new `lightsReached`, `lightGroups`,
`animationShows` and `standsLit`; `lightLevel` uses the same table of which
animation reaches which light group, and `colourControls` shares the new
`sampleScene`. PanelDecoration2D.qml and PanelDecoration3D.qml: `playing`
counts light animations only through the new `lightsAnimated`, from the
baked `layers` and in 3D also the plasma. SettingsPopup.qml:
`decorationAnimationShows`, worked out once per decoration, body material
and flat or 3D, decides Studio's two rows.

Checks: tst_DecorationScene:
test_anAnimationShowsWhereItHasSomethingToMove,
test_standsMayHaveALightTheRingHasNot. tst_PanelDecoration2D:
test_aDecorationWithNoLightRests.
PanelWindowCapabilityTest::panelGlowIsOfferedWhereItIsDrawn counts the two
Studio rows. RendererCapabilityTest::standsWearThePanelsDecoration checks
Castle Battlement rests in 3D.

#### A flat Aurora panel keeps repainting an energy layer that draws nothing

What happened: A timer clears and repaints the energy canvas 8 times a
second (up to 24 at the highest motion speed), and the painting returns
before drawing anything. The panel's glow or hologram layer, where on, is
made again each time as well. Nothing on the screen changes.

Correction: qml/ArchDock/Rendering/renderers/PanelProcedural2D.qml: the
moving light's timer also asks for a look without a clear ground and
`lookGlow > 0`; the lightning timer also asks for `lookGlow > 0`. The
energy canvas repaints on `onLookGlowChanged`, so the last wave is cleared
when the glow goes to 0.

Checks: tst_PanelMaterials: test_movingLightRestsWhileItDrawsNothing
(plasma at glow 0 and 1, aurora, lightning at glow 0, river and magma
running on).

#### A flat panel keeps showing the old imported picture after another picture of the same proportions is imported

What happened: shadedData keeps the pixels of the previous picture, and the
panel's canvas draws shadedData whenever relief is on. So the panel, and
Panel Studio's preview, go on showing the old picture until a relief
setting or the icon size changes, the picture is removed, or Plasma
restarts. With other proportions it works, because tileWidth changes as
well and asks for a second refresh, by which time the picture counts as
loaded.

Correction: PanelProcedural2D.qml: `embossTile.refresh()` goes on to paint
when `loadImage` made the picture ready at once from the engine's cache,
and `onMaterialSourceChanged` refreshes the relief tile when the picture
itself changes.

Checks: tst_PanelMaterials:
test_anotherPictureOfTheSameShapeIsWornInRelief, with a new small picture
tests/fixtures/pictures/green-yellow.png of the same size as red-blue.png.
It changes the picture, goes back to the first and changes again.

#### A bar's widgets keep the old text colour when the bar is made holographic, or plain again

What happened: The lightness is not measured again, so the widgets keep
light text on a light bar, or dark text on a dark one, until something else
in the key changes or Plasma restarts. The measurement is meant to follow
whatever is drawn (the comment above surfaceLightness), and the picture it
takes does include the hologram's effect.

Correction: qml/ArchDock/Rendering/PanelScene.qml: `surfaceToneKey` also
lists `surfaceLoader.panelHologramDrawn` and
`surfaceLoader.panelHologramColours`, so turning the hologram on or off or
changing its colours measures the bar's lightness again.

Checks: tst_PanelScene::test_barLightnessFollowsTheLooksOwnColours:
`hologramPanel` and `hologramPanelColours` added to its list of settings.

### Rows, segments and stars

#### A free row split into segments keeps its look moving while the panel is hidden or covered by windows

What happened: Each segment's surface believes it is seen. Its timer goes
on repainting the light canvas about 8 times a second (or the lightning
timer goes on striking) for every segment, for as long as the panel is
covered. An unsegmented panel rests then, and the changelog and
docs/CURRENT_STATE.md describe that rest as the rule for motion that cannot
be seen.

Correction: qml/ArchDock/Rendering/PanelSegment.qml has a new property
`resting` and gives its PanelSurfaceLoader sceneConcealed: root.concealed
and sceneResting: root.resting. Its IconMotionController's sceneVisible
also needs !root.resting, as the icons already do. The segment delegate in
PanelScene.qml sets resting: root.sceneResting. Resting stays apart from
`concealed`, so a covered segment still takes input.

Checks: tests/tst_PanelScene.qml: new
test_freeSegmentsWearTheLooksOwnSettingsAndRest. It checks that a strip's
materialAnimationActive goes off with sceneResting and with sceneConcealed
and comes back, and that the segment is not concealed while resting.

#### The panelpaper's palette, dark sky, speed and glow settings do nothing on a free row split into segments

What happened: The strips fall back to the look's original colours, no dark
sky (0 instead of 0.5) and speed and glow 1. The panel changes its look the
moment it is split, and the offered settings change nothing.
KNOWN_LIMITATIONS names only the decoration, the glow, the holographic
panel and the picture as not drawn on such strips, not these settings.

Correction: PanelSegment.qml has new properties glowIntensity (1),
lightningBackground (0), lookMotionSpeed (1) and lookPalette ("") and
passes them to its PanelSurfaceLoader. The segment delegate in
PanelScene.qml binds them to the same properties of surfaceLoader, so the
values and their limits are worked out in one place.

Found by the second reader and corrected too: Sparkle intensity (Crystal
and Plasma) was still not passed to the segments. It is the same fault as
the palette, sky, speed and glow: the look changes when the row is split,
and the setting does nothing. The first report named this but left it.

Checks: tests/tst_PanelScene.qml:
test_freeSegmentsWearTheLooksOwnSettingsAndRest compares a strip's
materialSource, lightningBackground, motionPace and lookGlow with those of
the same panel unsplit (Lightning, crimson, speed 1.5, glow 0.4), then
changes Lightning background live.

#### A panel decoration disappears on a flat straight panel that holds exactly one icon

What happened: The decoration draws nothing and the plain look that would
stand in for it stays hidden, so only a bare icon is left with no panel
under it. The launcher seat is gone too. Tried with node: a path of length
0 gives 0 elements for yellow-gold-filigree, raptor-hull, neon-grid,
racing-broom and river-pebbles; a path of 0.5 or 1 px gives 73, 89, 4, 137
and 1 elements with proper bounds.

Correction: renderers/PanelDecoration2D.qml: surfacePath now passes
LayoutEngine.surface() through a new function withLength(). For an open
path whose summed length is under 1 px it returns straightPath() with half
a pixel either side of that spot. PanelScene.qml: segmentedDecorationLine
is likewise made 1 px long when a segmented edge panel holds one icon,
because that line does not go through LayoutEngine.surface.
LayoutEngine.surface itself is unchanged.

Found by the second reader and corrected too: On a segmented Plasma-held
edge panel wearing Twin Plasma Blade (the only decoration with its hilt in
the middle), the hilt is drawn on top of the icon when the segment it parts
holds only one icon. The first fix made this visible for a panel with one
icon in all, which until then drew no decoration. A panel with more icons,
where the last segment holds a lone icon, had it before.

Checks: tests/tst_PanelDecoration2D.qml: new
test_aRowOfOneIconWearsItsDecoration (horizontal, vertical, diagonal,
turned 30 degrees; also that a longer row keeps its own path) and
test_aSegmentedEdgePanelOfOneIconWearsItsDecoration.

#### The number of icons a Star panel may hold is counted for the old star shape and for the hidden 'Polygon sides'

What happened: The drawn star always has 6 points with its notches at 0.577
of the radius, but the count uses the saved Polygon sides and notches at
0.46. At radius 150 and 52 px icons the true number is 15; the count says
11 with 3 sides, 17 with the default 6, 21 with 8 and 30 with 12. So the
panel is either called full too early, or takes icons until they overlap:
17 icons leave 30.6 px between the closest two 52 px icons. Studio's
smallest radius and largest icon size come from the same wrong count.

Correction: src/model/PanelIconCapacity.cpp, trackFor(): a star is always
counted with 6 points and its notches at 1/sqrt(3) of the radius, whatever
polygonSides is saved, and the comment is corrected. Every caller (adding
icons, the panel-full notice, Studio's radius and icon size limits,
presets) goes through trackFor.

Checks: tests/PanelContentTransactionTest.cpp:
capacityFollowsTheShapeAndTheIconSize now checks stars with 3, 5, 6, 8 and
12 saved sides (15 icons, least radius 148, largest icon 53).
addStopsWhenTheShapeIsFull also checks that a star holding 10 icons with
room for 6 keeps them, takes no more and still lets one be removed.

### Left as they are

- Panel Studio's Widgets page can go on listing a widget that was removed
on
  the bar during a trial, until the trial ends or the page is opened again.
- Two refused drags of a bar's widget within a few milliseconds leave the
order
  of the first.
- A free panel that a change under trial made larger keeps that size when a
  profile is applied by its shortcut meanwhile; its place is the profile's.
- Grey Gold Frame and Platinum Edge keep their clock on a closed 3D panel
  whose stands do not wear them.

# The fifth reading

The program with the fourth round of corrections was read a fifth time: by
what CHANGELOG, README and INSTALL promise, by everything Arch Dock says,
by rare pairs of settings, by bad input from outside, and by what is done
around Arch Dock in Plasma. 52 findings came in and 51 were real; none was
serious, nine were of medium weight. They are corrected, and with them the
grey icons in Panel Studio's preview, found while taking pictures.

### How looks and rows are drawn

#### In an Arch Dock bar the icon in a decoration's seat stands beside the seat, not in it

What happened: The seat's place is given in the surface loader's pixels but
used as the scene's pixels. The seated icon, and the area that takes a drop
on the seat, stand too far along the bar by surfaceSpanBefore +
surfaceLineInset (about 50 px at the default sizes, more when widgets stand
before the dock). They are also off across the bar when the bar is deeper
than the scene. The hull's head stays empty and the icon stands on the band
or over a widget or another icon.

Correction: qml/ArchDock/Rendering/PanelScene.qml: `decorationSeat` now
adds `surfaceBox.x` and `surfaceBox.y` to the seat's place, so it is given
in the scene's own coordinates. On a bar the seated icon and the seat's
drop area (plasma-dock-widget main.qml reads the same property) now stand
on the drawn seat. Off a bar surfaceBox is 0, 0 and nothing changes.

Checks: tests/tst_PanelDecoration2D.qml test_theSeatOnABar (rows: bar's
start, bar's end, side bar; it also fails on a binding loop warning).

#### A bar counts the icon in the decoration's seat as part of its row of icons

What happened: The group is measured from the first icon of the row to the
seat, wherever the seat is. It becomes much longer than the row, so the bar
keeps empty room between the row and its middle and pushes the widgets
away; a bar that fits its content becomes longer. If the seat lies before
the row, the group's start is taken from the seat and the whole row is
shifted.

Correction: qml/ArchDock/Rendering/PanelScene.qml: a new `rowRects` holds
the places of the icons in the row and leaves out the seated one;
`entryRects` is the same list with the seated icon's own place put in.
`barGroups`, `barGroupsStart` and `barEmptyEnd` now read `rowRects`, so the
seated icon no longer lengthens or shifts the room the bar keeps for the
dock. When only the seated icon is left, the row keeps one icon's length.

Checks: tests/tst_PanelDecoration2D.qml test_theSeatOnABar (group length
and start, no binding loop).

#### A panel split into segments keeps an empty place for the icon that sits in the decoration's seat

What happened: The seated icon should leave the row
(docs/CURRENT_STATE.md:2634), and does on a panel without segments. With
segments its cell stays: there is a gap in the row, and the panel is one
icon longer than needed. If it was the first or last icon, the decoration's
line leaves it out and ends one cell before the end of the segments, so the
hull stands off the middle of the row.

Correction: qml/ArchDock/Rendering/LayoutEngine.js: `segmentGeometry` takes
a `skip` index and gives that entry no place in its segment. The three
calls in PanelScene.qml (`edgeLookLengthAt`, `segmentLayout`, `barGroups`)
pass `seatedIndex`, so a segmented row closes up round the seated icon. The
segment's `entryHovered` now goes by the hovered entry's segment id, so a
closed segment that was hovered open stays open under its seated icon.

Checks: tests/tst_DockGeometry.qml
test_segmentGeometryLeavesOutAnEntryStandingElsewhere;
tests/tst_PanelDecoration2D.qml
test_aSegmentedPanelKeepsNoPlaceForTheSeatedIcon.

#### A free row split into segments still behaves as if it wore the decoration it does not draw

What happened: Only the drawing is switched off. With the Raptor Hull an
icon in the seat leaves its place in the row and stands enlarged at a head
that is not there, and an invisible seat goes on taking dropped icons and
files. With the Twin Plasma Blade the row keeps a wide gap in its middle
for a hilt that is not drawn. With any decoration the icons lose their
tiles, and Panel Studio hides the Appearance list although the strips are
drawn in that look.

Correction: qml/ArchDock/Rendering/PanelScene.qml: `panelDecoration` is
empty on a free row split into segments, which draws no decoration, so its
icons, stands and seat no longer behave as if one were worn.
src/panel/PanelWindowSettings.cpp: a new helper `drawnAsStrips` is used by
`panelWearsDecoration`, `panelGlowDrawn` and the Panel picture row, so
Panel Studio offers Appearance there and hides the decoration's own
settings. qml/runtime/SettingsPopup.qml `panelAppearanceRows`: the
Panelpaper heading also shows when Appearance is offered.

Found by the second reader and corrected too: The fix hides the Imported
picture row on a free panel split into segments, but the picture's relief
rows (Relief depth, Raised parts, Relief level, contrast, smoothing) stayed
offered there. They change nothing and no longer have the row they belong
to.

Checks: tests/PanelWindowCapabilityTest.cpp
panelGlowIsOfferedWhereItIsDrawn (extended);
tests/tst_PanelDecoration2D.qml test_aFreeRowInSegmentsWearsNoDecoration.

#### After a folder was opened Along the dock on a 3D panel, other opening shapes place names and stands by the old dock position

What happened: The new shape is laid out with the dock's middle and height
from the earlier opening. Children above that old line get their names
above the icon instead of below it, and on a Fan, Arc or Ring their icons
and stands are shifted up or down by up to the stand's height, off the band
drawn for them. The same shape opened in a fresh session looks right. It
lasts until Plasma restarts or the folder is opened Along the dock again.

Correction: plasma-dock-widget/contents/ui/FolderTrackHost.qml
`openFolder()`: when a folder opens in a shape other than Along the dock,
`screenDockMiddle` and `screenDockHalf` are cleared too. The opening is no
longer placed by the dock's middle left over from an earlier Along the dock
opening.

Checks: tests/tst_FolderExpansion.qml
test_aShapeForgetsWhereAlongTheDockHadTheDock.

#### A free 3D panel with a decoration and few or no icons is cut off when scaled up

What happened: The view grows only as far as the icons, their stands and
the platform reach, and the platform does not count while a decoration is
drawn. With no icons nothing is measured and the view stays the size of the
panel's own box, so the larger decoration is cut in straight lines at that
box. With one or two icons it is cut on the sides where no icon stands.
While the handles are shown the view is larger, so the cut appears once
editing ends. docs/KNOWN_LIMITATIONS.md:460 already says that a free 3D
panel's view does not measure its decoration, but only expects 'a very tall
one' to be cut; here any decoration is.

Correction: qml/ArchDock/Rendering/optional3d/PanelScene3D.qml: the
decoration's outline points as seen on screen come from a new
`decorationPointsSeen()`, taken out of `folderKeepOut()`.
`updateOverflow()` now measures them for a free panel, so a scaled-up
decoration with few or no icons is no longer cut at the view's edge. The
view is measured again once the decoration is baked and when it is shown or
hidden.

Found by the second reader and corrected too: The decoration is measured by
about 600 sampled vertices of its mesh (every n-th one), with a fixed 4 px
added for what lies between them. The gap between two samples grows with
the panel's scale and the 4 px did not, so a narrow tip could still be cut
at a large scale.

Checks: tests/RendererCapabilityTest.cpp decorationsStandAsSolids, row
starship-red-core extended (scale 2, no icons: the view holds the
decoration, its margin is bounded, and it settles). It runs only in the
graphics decorations session (ARCHDOCK_TEST_RHI with
ARCHDOCK_TEST_DECORATIONS).

#### Icons that take no clicks turned grey

What happened: Kirigami draws an icon grey and faint when it, or anything
it stands in, is disabled. Panel Studio's preview, a panel in Plasma's edit
mode and icons fading at the end of an open path are disabled so that they
take no clicks.

Correction: qml/ArchDock/Rendering/PanelScene.qml: the item that holds an
icon is no longer disabled when the icon takes no input, so KDE's icon item
draws it in colour; the delegate still gets the state through
`sceneInputEnabled`. plasma-dock-widget/contents/ui/DockEntry.qml: only the
pointer area is switched off, through a small item `pointerLayer` that
holds it, so a press or drag under way still ends when input goes off.
Keyboard, screen reader press, drop area, menus and tab focus were already
guarded by `inputEnabled`. The folder openings switch off only their
pointer areas and did not have the fault.

Found by the second reader and corrected too: The desktop smoke reads
`item.enabled` of the item that holds an icon to learn whether the icon
takes input. After the fix that item is always enabled, so the smoke's
`assert not item["e"]` for an entry off the path would always fail.

Checks: tests/tst_DockEntry.qml
test_iconWithoutInputDoesNothingAndKeepsItsColours;
tests/tst_LivePanelPreview.qml test_iconsKeepTheirColoursWithoutInput
(which also checks that an entry's own disabled state still dims it);
tests/tst_PanelScene.qml test_hostEntryDelegateReceivesSceneContext
extended. tests/tst_SceneRotation.qml and tests/tst_GeometryHitRegion.qml
now read `sceneInputEnabled` where they read the item's `enabled`.

### Panels in Plasma and on bars

#### A bar widget brought back with Plasma's Undo while a preset is being tried on that bar is taken off again for good

What happened: The restored widget is removed again without a word to the
user, and it also leaves the bar's saved record when the trial ends.
CHANGELOG.md (line 171) and docs/CURRENT_STATE.md (line 23) say that a
widget brought back with Undo stays on its bar and goes back into the
record. No document names a trial as an exception for Undo. The fourth
round's m_widgetsRemovedInTrials covers the removal during a trial, but
nothing takes a key out of that list when the removal is undone. This is an
incomplete correction, not a new loss: the widget was lost before the
fourth round too.

Correction: addBarWidget in src/panel/PanelWindowBars.cpp takes a third
argument, returningKey (default empty). During a trial, a key noted in
m_widgetsRemovedInTrials for that bar is taken off that list and given
back, so the record keeps the widget under its old key; every other
addition during a trial is still refused. BarHost::addWidget in
src/bars/BarHost.cpp sends the former key with the widget that Plasma's
Undo brought back.

Checks: tests/PanelWindowCapabilityTest.cpp,
aBarWidgetRemovedDuringATrialLeavesTheRecordAfterIt extended.

#### A full free panel counts the icon in the decoration's seat as one standing in the row

What happened: The panel refuses the new icon as full, although the row has
a free place, or although the dropped file would sit in the seat and take
no place in the row. The panel holds one icon fewer than fits, and the
limits for radius and icon size in Panel Studio are one icon too strict.

Correction: panelIconCount and panelIconRoomRefusal in
src/model/PanelIconCapacity.cpp leave out the icon standing in the seat of
a flat free panel's decoration. New decorationHasSeat(id) names the
decorations that have a seat. PanelContentTransaction (forSeat) and
addOwnEntries in src/panel/PanelWindowEntries.cpp use the same count, and
setPanelDecorationSeat grows a full ring when its seated icon goes back to
the row.

Checks: tests/PanelContentTransactionTest.cpp addStopsWhenTheShapeIsFull
and tests/PanelWindowCapabilityTest.cpp decorationSeatTakesAnIcon extended.

#### An Arch Dock widget added by hand to one of the user's own Plasma panels takes away that panel's background and its drops

What happened: The user's whole Plasma panel loses its theme background
(Plasma draws none behind any of its widgets) for as long as the widget
stands there, although the widget draws no panel look of its own. Outside
edit mode the panel also refuses every drop of its own, such as an
application dropped on the taskbar to make a launcher. The code's comments
justify both only for a panel whose look the dock draws. KNOWN_LIMITATIONS
does not mention it. The same happens with a leftover widget whose panel
Arch Dock no longer has. With two Arch Dock widgets in one panel the saved
background is also mixed up: the second widget saves "no background" as the
original and can leave the panel without one after both are gone.

Correction: In plasma-dock-widget/contents/ui/main.qml, plasmaPanel is now
null while the widget has no panelId. A widget added by hand from Plasma's
list therefore no longer turns off the background of the Plasma panel it
stands in, nor its drops. Both holds follow plasmaPanel's own change
handlers, so a widget that gets its panel later takes hold then, and lets
go when the id is taken away.

Checks: tests/PanelWindowCapabilityTest.cpp
dockWindowsAndBarPopupsFollowTheirRules: the plasmaPanel line and its two
change handlers are now checked. This is a source-text check; the behaviour
in Plasma itself is not tested.

#### Remove Panel and "Make it an Arch Dock bar" in the menu of a cloned edge panel act on the original panel

What happened: Arch Dock removes the original Plasma panel and its record,
and the clone the user pointed at stays, now belonging to no panel. For
Bottom, Top and Side the original is switched off, or the request is
refused with "Plasma did not remove this panel. Try again." when the clone
also carries the ownership group. "Make it an Arch Dock bar" turns the
original into a bar in the same way. removePanelOfWidget promises that a
widget which is not the panel's own cannot remove the panel, but it checks
this only for free panels. The removal report from Plasma does check the
widget's number for edge panels too (panelRemovalReported). Not fully
certain: that Clone Panel copies the widget's settings is known Plasma
behaviour, but Plasma's C++ source is not installed here to confirm it.

Correction: removePanelOfWidget and moveEdgePanelIntoBar take a last
argument appletId (default -1), and both menu actions in
plasma-dock-widget/contents/ui/main.qml send Number(Plasmoid.id). A new
private helper isWidgetOfPanelCopy in src/panel/PanelWindowNativePanels.cpp
compares it with the stored widget number of an edge panel Plasma holds.
When they differ, Remove Panel is refused with not-this-panels-widget and
plain words the panel shows, and Make it an Arch Dock bar returns false and
writes a log line.

Found by the second reader and corrected too: The check only refused when a
widget number was stored. A panel that is switched off has none (-1), so
the copy's menu still acted on the original.

Checks: tests/PanelWindowCapabilityTest.cpp
anEdgePanelsTrialEndsWithThePanel, menu row: widget 99 is refused for both
actions with the panel and its trial untouched, then the panel's own widget
42 removes it. dockWindowsAndBarPopupsFollowTheirRules checks both calls in
main.qml.

#### A second Arch Dock widget added by hand to an Arch Dock edge panel stops the panel from being switched off, removed, made a bar or given its own widget back

What happened: Discovery and removal count every org.archdock.dock widget
in the panel, not only those that name this panel. Switching off returns
false and nothing changes. A Visibility change for the panel is not applied
either. Remove Panel fails with "Plasma refused to remove this panel. Try
again", although Plasma was never asked and trying again cannot help. Make
it an Arch Dock bar does nothing and says nothing. If the panel's own
widget is deleted it is not put back ("Refusing to attach another Arch Dock
visual applet"), so the panel is left with only the widget that says it has
no panel. The state lasts until the user finds and removes the added
widget. verifiedNativeDockAppletId already ignores widgets that name
another panel or none.

Correction: New docksNamingPanelScript(panelId) in
src/panel/PanelWindowNativePanels.cpp is used by the scripts of
discoverNativePanel, attachNativeDockApplet and removeNativePanelHost, so
only Arch Dock widgets that name this panel count. Two widgets naming the
same panel stay a conflict. In moveEdgePanelIntoBar (PanelWindowBars.cpp)
only the panel's own dock becomes the bar's dock.

Checks: tests/PanelWindowCapabilityTest.cpp
switchedOffPanelsGiveTheirEdgeBack got a row with a widget added by hand;
StandInPlasmaShell now runs the real scripts on its docks.

#### A bar set to dodge windows stays hidden while Show Desktop is on

What happened: The desktop is bare, but the bar goes on hiding from windows
that are not shown. It appears only when the pointer hits the screen edge.
Plasma's own dodging panels come out then, because their Panel.qml counts
no window as touching while the desktop is shown. The backend already knows
the state (m_showingDesktop, heard from KWin) and uses it for resting
holograms, but it neither uses it in the window list it gives the bar host
nor tells the bar host when it changes.

Correction: barHostWindowsJson in src/panel/PanelWindowBars.cpp lists no
application windows while the desktop is shown; the entries for Plasma's
own panels stay. setShowingDesktop in src/panel/PanelWindowScreens.cpp also
calls scheduleBarWindowsUpdate, so the bar host hears of both changes.

Checks: tests/PanelWindowCapabilityTest.cpp showDesktopUncoversPanels
extended: the window leaves the list and returns, and the change is told
twice.

### Panel Studio

#### THE CODE DOES NOT DO IT: Panel Studio's Visibility list does not use the names the changelog, INSTALL and Panel Studio's own warning give

What happened: The list shows 'Always', 'Auto hide', 'Dodge' and 'Cover'.
There is no 'Hide for maximized windows', 'Dodge windows' or 'Always
visible', the names used in CHANGELOG.md:486, 692, 729 and 924 and
docs/INSTALL.md:164-166. 'Cover' does not say what it does. The built-in
preset cards describe the same mode a third way, 'windows can cover',
although the panel hides from a maximized window.

Correction: The label table in panelSettingsEditorFields
(src/panel/PanelWindowSettings.cpp) names the four visibility modes Always
visible, Auto-hide, Dodge windows and Hide for maximized windows.
PresetCard.qml describes the cover mode as "hides for maximized windows".
VisibilityStatus.js has a new modeName(), which problemText uses instead of
the raw mode id.

Checks: tests/PanelWindowCapabilityTest.cpp: the existing cover-panel test
now checks all four option labels. tests/tst_CoreAccessibility.qml checks
the preset card line; the expected text in tests/tst_VisibilityStatus.qml
is corrected.

#### Escape in the preset rename field closes Panel Studio and drops the unsaved changes instead of cancelling the rename

What happened: The whole window closes. A running desktop preview is
cancelled and every change not yet applied is discarded. The Escape
handlers written for the field and for the bar never run in the real
window.

Correction: PresetBrowser.qml (rename field) and PresetAuditionBar.qml
(whole bar, only while a preview is active or blocked) accept Escape in
Keys.onShortcutOverride. Their own Escape handlers therefore run instead of
Panel Studio's window shortcut. No other Escape handler in qml/runtime was
shadowed this way.

Checks: tests/tst_PresetBrowser.qml: the rename test now runs inside a
window with an Escape shortcut. tests/tst_PresetAudition.qml: new
test_escapeInTheBarLeavesTheWindowOpen.

#### With an interrupted profile change waiting, Panel Studio's Apply and other actions give an internal code or nothing, not the way out

What happened: Apply says "Settings transaction failed: failed
(profile-recovery-or-apply-active)". Adding a free panel says "Could not
create the free panel (profile-recovery-or-apply-active)." A preset says
"Desktop preview action refused (profile-recovery-or-apply-active)." Icon
Properties says only that the override could not be saved. A drop on a free
panel is refused in silence. Nothing names Recover Interrupted Apply on the
Profiles page. The changelog promises exactly that hint, but only Quit,
Remove Panel, Bring back and the updater give it. While the refused draft
is pending, the Recover button is also switched off.

Correction: PanelWindow has a new invokable profileRefusal() and a private
profileRefusedChange() (PanelWindowPresets.cpp), built on the existing
profileBusyMessage. They are used by createFreePanel,
createFreePanelFromTemplate, adoptFreePanelApplet,
commitIconOverrideTransaction, panelIconRoom, commitPanelSettingsDraft and
bringBackRemovedPanel. SettingsPopup.qml shows that text when adding an
edge panel or starting a preview is refused. While recovery waits, a
warning line with an "Open Profiles" button stands above the switched-off
settings pages and on Widgets.

Found by the second reader and corrected too: One refusal in the finding's
family was still silent. A folder's view chosen in the folder icon's menu
goes through commitIconOverrideTransaction, which now returns the words.
The panel showed them only for the code preset-audition-active, not for
profile-recovery-or-apply-active.

Checks: tests/PanelWindowCapabilityTest.cpp:
quitRefusedForAProfileLeavesNothingBehind extended with the refusal texts,
the warning line and its button.

#### The notice "Saved a reusable custom preset. The desktop preview is still active." stays after the preview has ended

What happened: The page goes on saying that the desktop preview is still
active, although it was applied or cancelled. Also, saving from the preview
bar on a page other than a preset page shows no confirmation at all,
because the notice exists only in the preset browser and is cleared when
that page is entered.

Correction: SettingsPopup.qml clears presetNoticeText and
presetNoticeIsError in onAuditionBusyChanged when a preview ends in any
way. A new message line "studio-preset-notice" under the preview bar shows
the notice on pages without the preset list.

Checks: tests/PanelWindowCapabilityTest.cpp: new function
studioSaysWhatATrialIsWhileItLasts, declared in the class; it needs no
private bus.

#### Switched-off buttons and fields in Icon Properties look like working ones

What happened: Their words keep the full text colour, so they look
pressable and do nothing when pressed. This is the fault already corrected
in Panel Studio's own window; this window with the same palette was left
out.

Correction: IconPropertiesWindow.qml sets windowText, text and buttonText
for the active and inactive palette groups only, as Panel Studio's own
window does. Switched-off controls therefore take the theme's faint colour.

Checks: tests/PanelWindowCapabilityTest.cpp:
studioSwitchedOffControlsLookSwitchedOff now also checks Reset and Apply in
Icon Properties in three themes.

#### The preview card's status line is false during a desktop preview and on the new-panel page

What happened: (a) The card shows the draft being tried under the title
"Desktop preview active — saved settings unchanged", with "Saved settings"
beneath it, although what it shows is not saved. (b) It says "Saved
settings" for a panel that does not exist yet.

Correction: The status line of the preview card in SettingsPopup.qml has
two new cases: "On the desktop. Not saved until Apply as Active" during a
preview, and "New panel, not on the desktop yet" for a panel not added. A
preset only selected in the list still says that no panel is changed. The
new cases use the same colour as other pending states.

Checks: tests/PanelWindowCapabilityTest.cpp: second half of
studioSaysWhatATrialIsWhileItLasts.

#### Overview shows the flat panelpaper and colour of a 3D panel, not the ones it wears

What happened: Under "Settings currently applied to the selected panel" the
row Panelpaper still names the flat look, for example Glass, and Color says
Default or the flat colour. The row Panelpaper on Appearance says Neon.

Correction: overviewPanelRows in SettingsPopup.qml names the 3D Panelpaper
and 3D colour of a panel drawn in 3D when Appearance offers them. The flat
look is read from editorSession.flatLookValues only where the 3D Panelpaper
is Default. Flat panels are listed as before.

Checks: tests/PanelWindowCapabilityTest.cpp:
studioEdgePanelIn3DShowsItsPanelpaper extended with the Overview rows.

#### The colour chooser is always titled "Choose panel color"

What happened: The dialog says it chooses the panel's colour, while it sets
another part's.

Correction: The ColorDialog in SettingsPopup.qml takes its title from the
label of the setting it was opened for (colorField.label), and "Choose a
colour" when there is none. It also got an objectName so that a test can
find it.

Checks: tests/PanelWindowCapabilityTest.cpp: studioEditsOnePanelAtATime
checks the title for two settings.

#### Notices on the Widgets and Profiles pages stay when another panel or profile is shown

What happened: "The bar's widgets could not be changed just now. Try again
in a moment." stands on a bar where nothing was tried, until some widget
change succeeds. On Profiles the "Not applied: this profile ..." text stays
while another profile is the selected one, so "this profile" names the
wrong one.

Correction: SettingsPopup.qml clears barWidgetsNotice when another panel is
edited (onSelectedPanelIdChanged and selectPanel) and when the Widgets page
is entered or left. A new clearProfileNotice() clears the profile notice
and its error mark when another profile is selected or the Profiles pages
are entered or left.

Checks: tests/PanelWindowCapabilityTest.cpp: the Widgets page test (after
its digital clock check, so skipped where that widget is missing) and
studioPicksTheProfileJustMade are extended.

#### A number or text typed in Panel Studio leaves Apply switched off until the field is left

What happened: Apply is still switched off, so the click does nothing,
takes no focus from the field, and the typed value is not taken over.
"Pending changes" is not shown either. OK works, because it is enabled and
takes the focus. A user who then closes the window with Escape or Cancel
gets no hint that the value was never applied.

Correction: StudioForm.qml knows whether the box being typed in holds text
that is not taken over yet (holdsTypedText, noteTypedText, forgetTypedBox)
and can drop it (dropTypedText). In SettingsPopup.qml Apply and "Pending
changes" also go by holdsTypedText.

Checks: tests/tst_CoreAccessibility.qml: new
test_studioFieldsSayWhatIsTypedAndNotEntered, and parseFieldValue added to
its stand-in. tests/PanelWindowCapabilityTest.cpp: the icon style test now
types a number, clicks Apply once, then types again and presses Escape.

#### A number typed with its unit but without the space is thrown away silently

What happened: The box goes back to 52 px without a word; "60" and "60 px"
work.

Correction: parseFieldValue in SettingsPopup.qml compares and cuts the unit
without its leading space. "60px", "60 px" and "60" all give 60, and
unusable text still keeps the old value.

Checks: tests/PanelWindowCapabilityTest.cpp: the icon style test types
"7px", "5 px" and "6" into Outline thickness.

### Names, pictures and files from outside

#### A window whose app id differs from its desktop file's name is never matched by StartupWMClass

What happened: The running application stands as a second icon beside its
own pinned launcher, with the window's title as its name and no icon or
actions from its desktop file. It cannot be pinned from there, and the
launcher never shows that it runs. Plasma's own task manager uses
StartupWMClass in this case.

Correction: src/DockModel.cpp/.h: new desktopFileNamedByWindow() gives the
one name both applicationIdForWindow() and desktopFileNameForWindow() use.
It is the window's own id when a desktop file (also in small letters) or a
pinned application has it, else the file whose StartupWMClass names the
window class, else the own id as before. The static cache in
desktopFileForResourceClass() is now the member
m_desktopFileByResourceClass, emptied when KSycoca::databaseChanged() is
sent.

Checks: tests/DockModelTest.cpp:
windowClassFindsTheDesktopFileAnUnknownAppIdHides (pinned and unpinned, own
file comes before class, installed later). It sends databaseChanged itself;
no real service database rebuild is tested.

#### One icon with a missing, linked or .svgz custom picture makes the whole profile impossible to export

What happened: The export stops with "profile-asset-not-regular" or
"unsafe-profile-svg", nothing is written, and the message does not say
which icon is to blame. A panel's or stand's missing picture is treated as
an extra and left out, as docs/PROFILE_PACKAGE.md says; an icon's picture
is not.

Correction: src/persistence/ProfileStore.cpp, transferAssets(): on export
an icon's picture goes through the new exportGlyph(). A link is resolved to
its real file. A picture that is gone, unreadable, an .svgz, an unsafe SVG,
too large, badly named or not on this computer is cleared, and an override
left empty is removed. The SVG check now comes before the file is counted,
so the same refused picture is refused again for a second icon. The saved
profile is not changed.

Checks: tests/ProfileStoreTest.cpp: iconPicturesThatCannotTravelAreLeftOut.

#### A damaged managed copy stops the same picture or theme from ever being imported again

What happened: The import is refused every time ("existing derivative
directory failed revalidation", or "managed theme destination conflicts
with different content" for a package). The good source file cannot replace
the damaged copy; only deleting the hidden folder by hand helps.

Correction: New header src/themes/ManagedDirectory.h with
isReplaceableDirectory() and publishDirectory().
ThemeAssetProcessor::process() and ThemePackage::materialize() now build
the fresh copy when the kept one fails its check. The damaged folder is
moved aside in the same root, put back if the new one cannot take its
place, and deleted once it has.

Checks: tests/ThemeAssetProcessorTest.cpp: rejectsTamperedPublishedOutput
became replacesDamagedPublishedOutput (changed file, lost metadata, nothing
left behind, link untouched). tests/ThemePackageTest.cpp:
managedCopyIsAtomicAndReusable extended. The put-back after a failed rename
has no test.

#### Importing a long strip or a tall narrow picture as a theme builds a huge picture in memory first

What happened: The scaled picture is 1920 x 122880 (about 0.9 GB) in the
first example and 92160 x 1440 (about 0.5 GB) in the second, and grows with
the square of the screen's scale (about 3.8 GB at scale 2 for the first).
It is made on the backend's main thread, so all panels stop answering
meanwhile; when the memory cannot be had, the panel gets an empty skin that
is reported as ready. The limits of 16 megapixels are checked for the
source and the result, not for this step.

Correction: src/themes/ThemeAssetProcessor.cpp: new coveringPart() works
out the middle part that is seen, with a pixel more on either side.
fittedImage() cuts that part out before scaling it for 'cover'.

Checks: tests/ThemeAssetProcessorTest.cpp:
coverShowsTheMiddleWithoutScalingTheWholePicture compares five sizes with
the old way within about one pixel, and a 2 x 8192 strip on 4096 x 32.

#### Names are still read as rich text in Icon Properties and Panel Studio

What happened: The label has Qt's automatic text format, so the name is
drawn as formatted text instead of as typed, and an image tag makes the
window fetch that picture, also from the network. This is the fault
CHANGELOG.md (about line 2342) lists as corrected for the dock's tooltips
and menus; these labels were left out.

Correction: textFormat: Text.PlainText on labels that show names,
descriptions or messages from records, files, packages or profiles:
IconProperties.qml (2), PresetBrowser.qml (1), PresetCard.qml (4),
ProfilePage.qml (2), StudioForm.qml (2), StudioWidgetsPage.qml (4) and
SettingsPopup.qml (5, textFormat lines only: title, profile editing line,
removed panels, preview title, footer message).

Found by the second reader and corrected too: The fix left out labels that
still guessed the text format. They show an imported decoration package's
own name and a segment's id, so markup in those names was drawn as rich
text and could fetch a picture from the network. The PresetBrowser label is
only defensive: in production its row list is empty.

Checks: tests/tst_IconProperties.qml: test_aNameWithMarkupIsShownAsTyped.
tests/tst_PresetBrowser.qml: test_cardsShowNamesAsTyped.
tests/tst_ProfilePage.qml checks the notice label. No test for the
SettingsPopup, StudioForm and StudioWidgetsPage labels.

#### A file or folder whose name ends in a space joins a free or Empty panel but never appears

What happened: The drop is accepted and saved, but the entry names a file
that does not exist, so no icon appears. The entry still counts among the
panel's icons (panelIconCount) and cannot be removed, because it is not
shown. When a file of the same name without the space exists, that one is
shown instead. The saved addresses are trimmed in the same way at every
load.

Correction: New PanelContent::trimmedAddress() in
src/model/PanelDefinition.cpp/.h: trims as before, but writes spaces that
end a file: address or an absolute path as %20 (line ends are still
dropped). Used by addPanelEntries, pinDockUrls and seatPanelUrl
(src/panel/PanelWindowEntries.cpp), urlEntryId, urlFromEntryId, and
normalizedStringList for addresses (src/model/PanelSettingsSchema.cpp).

Checks: tests/PanelContentTransactionTest.cpp:
canonicalOrderCoversEveryEntryExactlyOnce extended.
tests/PanelWindowCapabilityTest.cpp:
freePanelContentFollowsItsRecordAndOrdersItsOwnEntries extended (dropped as
address and as path, reload, shared launchers).

#### An "&" in a profile's name is missing in the list of profiles

What happened: The open list shows "Work Play": the rows are buttons, in
which "&" marks a shortcut letter and is not drawn. The closed box shows
the name whole, so the two differ, and two profiles that differ only by "&"
look the same in the list.

Correction: qml/runtime/ProfilePage.qml: the profile box has its own
delegate, an ItemDelegate with the same bindings as the default one, whose
contentItem is a plain-text Label with the profile's name. Accessible.name
is the plain name.

Checks: tests/tst_ProfilePage.qml: test_theListShowsNamesAsTyped opens the
list, checks three names and picks one.

#### A window whose app id begins with "status:" empties every panel that shows open applications

What happened: The function that forms the groups refuses the whole list
because of this one entry, so these panels lose all their icons, pinned
ones too, until that window is closed. Ids beginning with "status:" are
kept for Arch Dock's own readings, but nothing keeps a window from having
one.

Correction: src/DockModel.cpp: withoutStatusPrefix() puts 'window:' before
an id that begins with 'status:', used in normalizedDesktopId() and for ids
made from the window class or resource name.
src/panel/PanelContentTransaction.cpp: segmentEntries() leaves out only the
bad entry when it is not strict; strict still refuses the whole list.

Checks: tests/DockModelTest.cpp: windowIdsNeverLookLikeReadings.
tests/PanelContentTransactionTest.cpp: statusEntriesRemainInTheirOwnSegment
changed and extended.

### Texts, notices and documents

#### THE CODE DOES NOT DO IT (text shown on the desktop): the hint of a widget without a panel sends the user to a panel list that no longer exists

What happened: Panel Studio has no panel list. A new panel is made on the
new-panel page, by picking the place button 'Free panel' and pressing the
add button. The hint's first way cannot be followed.
docs/INSTALL.md:153-155 and 169-171 repeat it ('Panel Studio's panel list',
'the button beside the list'); those sentences are wrong the same way.

Correction: The empty-panel hint in plasma-dock-widget/contents/ui/main.qml
(emptyHint.message) names steps that exist: Arch Dock from the application
menu, Free panel, Add to desktop, or the desktop's Add Panel entry. In
docs/INSTALL.md the passages on creating edge and free panels were
rewritten. In docs/KNOWN_LIMITATIONS.md and the unreleased part of
CHANGELOG.md the 'panel list' wording became Removed panels / Bring back.

Checks: tests/PanelWindowCapabilityTest.cpp:
anEmptyPanelInvitesOnlyTheDropsItTakes (new) covers the hint words.

#### THE SENTENCE IS WRONG: the changelog says bars are only drawn flat and also promises them four 3D things

What happened: CHANGELOG.md:643-645 says a bar is no longer offered 3D and
one set to 3D is drawn flat. But :460 says 'The same for Arch Dock's own
bars in 3D', :550 '3D edge panels and bars keep their Panelpaper list',
:567-568 'On a 3D edge panel or bar, Pedestals > 3D offers Pedestal height'
and :573 'A 3D edge panel's or bar's 3D page offers Render quality'.
docs/INSTALL.md:125-126 also gives a bar a Pedestal height up to 1.2. None
of this can be reached on a bar. The code follows the 'flat' entry.

Correction: CHANGELOG.md (unreleased) no longer says that Arch Dock's bars
can be drawn in 3D. docs/INSTALL.md no longer names a bar in the pedestal
height passage.

#### THE SENTENCE IS WRONG: the changelog says Panel Studio does not offer Fill yet and that a Fill chosen in Plasma is put back; a later entry of the same update says the opposite

What happened: CHANGELOG.md:789-790 lists among the things put back when
the editing ends 'Plasma's Fill, which Panel Studio does not offer yet'.
CHANGELOG.md:867-878 says the Size page offers Fill and that the panel now
takes a Fill chosen in Plasma's edit mode. The code and
docs/KNOWN_LIMITATIONS.md agree with the second.

Correction: CHANGELOG.md (unreleased): 'Plasma's Fill, which Panel Studio
does not offer yet' was removed from the list of what is put back after an
editing.

#### THE SENTENCE IS TOO BROAD: removing an imported picture gives the earlier look back only while the same Panel Studio window is open

What happened: The panel becomes Glass (a 3D panel Default, a stand 'the
panel's own'), not Neon. CHANGELOG.md:213-214 promises 'the look it had
before it' without a limit, and :239-240 the same for a panel in a saved
profile. The limit is a recorded decision
(docs/repairs/OWNER-LIST-PIECE-5.md:288), so the text needs correcting.

Correction: CHANGELOG.md (unreleased): the two entries about removing a
picture now promise the earlier look only while Panel Studio is still open.
Later the panel gets the plain look: Glass, Default on a 3D panel, Same as
the panel for a stand.

Found by the second reader and corrected too: The corrected sentence said
the plain look after removing a picture is 'Default on a 3D panel'. That is
true only for a free panel drawn in 3D. A 3D edge panel uses the flat Look
setting and gets Glass.

#### THE SENTENCES ARE WRONG: README's and INSTALL's numbers of decorations, looks and tile textures

What happened: README.md:59-60 says '261 panel decorations'. The catalogue
has 160 decorations; the other 101 entries are materials, and 261 is the
two added together. docs/CURRENT_STATE.md:2640 also says 160. README.md:57
says 'Nineteen looks'; the Panelpaper list has 18, the picture included.
README.md:75 says tiles have 'thirteen textures', docs/INSTALL.md:197 'None
and the thirteen panel materials' and :214 'one of thirteen textured
materials'; the tile list has 17 besides None.

Correction: README.md now says eighteen looks, 160 panel decorations and
seventeen tile textures. docs/INSTALL.md has the matching tile count. The
numbers were counted from the lists in the source.

#### THE SENTENCE IS WRONG: a configuration backup may be 512 MiB, not 256 MiB

What happened: INSTALL says 'Copies are bounded to 256 MiB and 4096 files'.
The program allows 512 MiB.

Correction:

#### THE SENTENCE IS WRONG: a hidden Bottom, Top or Side panel comes back as the Plasma panel it was, not as a bar

What happened: INSTALL says Panel Studio 'brings a hidden Bottom, Top or
Side panel back as one' (an Arch Dock bar). It comes back as a Plasma
panel, as CHANGELOG.md:919 says ('as the Plasma panel it was, no longer' as
a bar). Only a panel that was never shown in Plasma becomes a bar.

Correction: docs/INSTALL.md, section on bars: a Bottom, Top or Side that
has never been a Plasma panel is shown as a bar, and a switched-off or
removed one comes back as it was.

#### THE SENTENCE IS WRONG: INSTALL says 3D belongs to free panels only

What happened: INSTALL.md:166-168 says an edge panel draws the flat looks
and horizontal skins and that '3D ... belong to free panels'. A Plasma-held
edge panel without a skin is offered 3D with Tilt and Render quality.
INSTALL contradicts itself: its Pedestals section (:125-137) describes
stands on a 3D edge panel.

Correction: docs/INSTALL.md: an edge panel held by Plasma can be drawn in
3D as a tilted plate when it wears no skin, horizontal skins work on a top
or bottom edge, and a bar is always flat.

#### THE SENTENCES ARE WRONG: INSTALL names settings, headings and buttons that Panel Studio no longer has or has elsewhere

What happened: (a) :178-181 'Desktop widget: Missing' with 'Put back on the
desktop' and 'Remove panel': General shows 'Not on the desktop' or 'Not on
the desktop yet' and has no buttons; a removed panel returns through
'Removed panels > Bring back' on the new-panel page, so removing does not
discard it for good. (b) :208 'Panel Themes / Skins', 'Flat looks',
'Platform looks': now 'Flat decorations' and 'Platform decorations'. (c)
:214 'Appearance > Theme': the list is called Panelpaper. (d) :218-220
Platform colour, Material, Texture and Reset material on Panels > 3D: they
are on Appearance under Panelpaper, and Texture is not shown there. (e)
:183-191 Shape beside Style on Icons > Appearance, and Pedestal there:
Shape is on Icon Tiles, and the pedestal settings are on Pedestals. (f)
:900-902 the folder layout 'Arc' is no longer offered, while Möbius Strip,
which is, is missing. README.md:78 also names 'arc'.

Correction: docs/INSTALL.md now uses the page, button and setting names
Panel Studio has, in the passages on lost and removed panels, icon style,
pedestal, tiles, panel appearance, platform decorations and folder
openings. README.md and docs/KNOWN_LIMITATIONS.md were corrected where they
had the same old names (Arc, Put back on the desktop, Panel Themes /
Skins).

#### "Quit Arch Dock" in the application menu does nothing, without a word, while an interrupted profile change waits

What happened: Arch Dock keeps running and shows nothing. The explanation
is only printed to the standard error of a command started without a
terminal. For an update the same function sends a notice, and its own
comment says why: the menu's Quit has no window. This branch does not. It
repeats at every login until the profile is recovered.

Correction: ArchDockUpdates::tellQuitRefused() takes the message to show,
and the refuseQuit lambda in PanelWindow::quit() is now used for the
busy-profile case too. A Quit from the menu refused because of a profile
therefore gives the notice 'Arch Dock did not quit' with the reason. The
name and comment of QuitRefused in data/arch-dock.notifyrc cover both
causes.

Checks: tests/PanelWindowCapabilityTest.cpp:
quitRefusedForAProfileLeavesNothingBehind also checks the notice.

#### "This panel is full" and "Remove one to add another" are shown on a panel that still has room

What happened: The drop is refused as a whole, and the panel says "This
panel is full: 12 icons fit as it is now", or for the edge panel "holds at
most 20 icons; this one has 18. Remove one to add another." Both are false:
3 and 2 more would fit. The real reason, that all the dropped items do not
fit together, is not said, so the user removes an icon or enlarges the
panel for nothing.

Correction: explainRefusedDrop() in plasma-dock-widget/contents/ui/main.qml
has a text for a drop that fits only in part. It says how many more icons
fit and that none of the dropped ones was added.

Checks: tests/PanelWindowCapabilityTest.cpp:
aDropThatFitsInPartSaysHowManyFit (new).

#### A dock widget without a panel sends the user to a place in Panel Studio that no longer exists

What happened: It says "Create one in Panel Studio: Panels, then New free
panel at the end of the panel list". Panel Studio has no panel list any
more: it edits one panel, and new ones come from its Add panel page, with a
Free panel choice and Add to desktop. The user looks for something that is
not there. docs/INSTALL.md:169-172 repeats the old words.

Correction: The hint of a widget without a panel (emptyHint.message in
plasma-dock-widget/contents/ui/main.qml) no longer names 'New free panel at
the end of the panel list'. It says to open Arch Dock from the application
menu, pick Free panel and press Add to desktop, or to use the desktop's Add
Panel entry.

Checks: tests/PanelWindowCapabilityTest.cpp:
anEmptyPanelInvitesOnlyTheDropsItTakes (new).

#### An empty panel invites drops that it refuses without a word

What happened: The panel shows the plus sign and "Drop applications or
folders here, from the application menu or a file manager", but such a drop
is refused and nothing says why.

Correction: New property emptyHint.takesDrops in
plasma-dock-widget/contents/ui/main.qml follows the same condition as the
drop area. An empty Tasks panel says 'No open applications', and any other
panel with Accept drops off says it takes no drops and where to turn that
on. The list-add sign stands only where drops are taken; otherwise it is
the information sign.

Checks: tests/PanelWindowCapabilityTest.cpp:
anEmptyPanelInvitesOnlyTheDropsItTakes (new).

#### "Make it an Arch Dock bar" in the panel's menu ends silently when it is refused

What happened: Nothing happens and nothing is said. The same action in
Panel Studio reports that the panel could not be made a bar, and Remove
Panel in the same menu shows its refusal on the panel.

Correction: The 'Make it an Arch Dock bar' action in
plasma-dock-widget/contents/ui/main.qml handles the reply of
moveEdgePanelIntoBar. When it answers false, or Arch Dock does not answer
or is stopped, the panel says so through showRefusal().

Checks: tests/PanelWindowCapabilityTest.cpp:
aPanelThatCannotBecomeABarSaysSo (new); it accepts further arguments in the
call.

#### The Updates page says "Not looked for updates yet." after Arch Dock has looked, and an update found the day before is not shown after a new login

What happened: The page says "Not looked for updates yet.", although Arch
Dock looked within the last day and kept that time. The update found is not
shown, the sidebar dot is gone, and the notice for that version is not
repeated. The page does not look again by itself until the day is over.

Correction: ArchDockUpdates::pageOpened() looks whenever nothing is known
since the start and the daily look is on, however new the last answer is.
StudioUpdatesPage.qml shows 'Last looked: ...' instead of 'Not looked for
updates yet.' when an earlier look is recorded. A comment in
SettingsPopup.qml was corrected.

Checks: tests/UpdateInstallerTest.cpp: theFirstOpeningOfThePageLooks (new),
anAnswerFromTheFutureCountsAsOld (changed).
tests/tst_StudioUpdatesPage.qml: test_notLookedSaysWhenItLastLooked (new).

#### The notice says "Arch Dock was not updated" when the update is installed and only its restart was held back

What happened: A second notice is titled "Arch Dock was not updated", with
the text "Arch Dock 0.1.1-57 is installed. Finish the preview, the profile
or the panel change first". The title contradicts both its own text and the
notice before it. For an interrupted profile the text also says to finish
the profile, instead of naming Recover Interrupted Apply, although
guardsAllow had just chosen the line L37 that does.

Correction: New ArchDockUpdates::restartHeldBack() is used by
restartArchDock() and at the end of the wait in startFinisher(). The notice
is titled 'Arch Dock was not restarted', L37 is kept for an interrupted
profile change, and L30 stands for everything else.

Checks: tests/UpdateInstallerTest.cpp: restartArchDockNeedsNoPassword
extended with the title, L37 and a wait that ends in vain.

#### The updater's line tells the user to press Update Now where only Try Again is shown

What happened: The card says "Another program is installing software right
now. Press Update Now again when it has finished.", but the only button is
Try Again; there is no Update Now. The copied steps for the leftover lock
(L15) also end with "before pressing Update Now again". For the lines that
name Check for Updates the page was made to show the button by its name;
these two were left out.

Correction: Line L14 and step 3 of lockSteps() in
src/updates/ArchDockUpdates.cpp name the buttons in the order they appear:
Try Again, then Update Now. The two matching places in docs/INSTALL.md were
changed with them.

Checks: tests/UpdateInstallerTest.cpp: theLockStopsBeforeThePasswordWindow
extended. tests/test_install_docs.py covers the guide.

#### The update notice says "and 1 more fixes"

What happened: The desktop notice reads "<first title> and 1 more fixes."

Correction: ArchDockUpdates::lookedAt() writes 'and 1 more fix.' when a
release has exactly two titles.

Checks: tests/UpdateInstallerTest.cpp: theReadyNoticeCountsTheFixes (new),
for one, two and three titles.

#### The Updates dot in the sidebar tells a screen reader "An update is ready" when the update is already installed

What happened: The dot is announced as "An update is ready", although
nothing is left to install and a restart is needed.

Correction: The accessible name of the studio-updates-dot in
qml/runtime/SettingsPopup.qml follows the state: 'An update is ready' when
one was found, otherwise 'Arch Dock needs a restart'.

Checks: tests/PanelWindowCapabilityTest.cpp: studioUpdatesFollowTheUpdater
extended, reading the name through QAccessible.

#### The switch "Look for updates by itself" has no accessible name

What happened: The switch is announced without saying what it switches. Its
words stand in a separate Label that is not linked to it. The switches on
the other pages all carry a name.

Correction: The switch for the daily look in
qml/runtime/StudioUpdatesPage.qml has the accessible name 'Look for updates
by itself'.

Checks: tests/tst_StudioUpdatesPage.qml: test_theSwitchSaysWhatItSwitches
(new).

# The sixth reading

The program with the fifth round of corrections was read a sixth time: by
the way from version 0.1.1-56 to this one, by everyday use step by step, by
a computer that runs for weeks, and by what is done in two places that must
agree. 17 findings of 15 faults came in and all were real; none was
serious, three faults were of medium weight. The way from 0.1.1-56 showed
none. They are corrected.

### Panel Studio, updates and package documents

#### After a preset trial that did not end through Panel Studio's own successful Apply, Cancel or Revert, trying a preset on another panel runs on the earlier panel

What happened: The preset is tried on, or applied to, panel A although
Panel Studio shows panel B. If panel A was removed, a new panel is made
instead of changing B. It stays so until a trial ends well through Panel
Studio's own buttons or the window is closed.

Correction: qml/runtime/SettingsPopup.qml now records whether the editor
holds a trial's draft (auditionDraftLoaded). When a trial ends by itself,
endAudition() loads the panel's saved settings again through
showSavedPanel(), the same path that Apply, Cancel and Revert now use. If
the panel no longer exists, the active panel is shown. A refused Apply or a
rolled-back draft change also reloads the saved settings before its reason
is written, so the reason stays visible.

Checks: tests/PanelWindowCapabilityTest.cpp: new
aTrialOverGivesStudioTheSavedPanel (self-ended trial followed by an
accepted change, one preset replacing another, refused Apply with its
reason kept, new-panel trial, removed panel).

#### Panel Studio keeps showing the draft of a preset trial or desktop 3D edit that has already been undone, and refuses every later change

What happened: The pages and the preview still show the undone trial's
values as the saved ones. A change made then is refused as out of date
('This panel changed outside Panel Studio. Cancel and reopen it before
applying'), because the window holds the trial's revision number and not
the saved one. For a trial on a new panel, the window holds a panel that no
longer exists. It lasts until something else changes that panel's saved
record while Studio has no changes waiting, or until the window is closed
and opened again.

Correction: qml/runtime/SettingsPopup.qml: onAuditionBusyChanged clears
auditionOriginalPanelId and auditionCustomizations as soon as any trial is
over, and showSavedPanel() clears them too. The next preset is therefore
tried on the panel Panel Studio shows, without values left from an earlier
trial.

Found by the second reader and corrected too: When a trial ended by itself,
a picture chooser opened on the trial's draft stayed open together with its
remembered look. Cancelling it later put the draft's look on the saved
panel as a change nobody asked for.

Checks: tests/PanelWindowCapabilityTest.cpp:
aTrialOverGivesStudioTheSavedPanel also starts the next trial on another
panel and checks which panel it takes.

#### The profile and preset name fields accept names the stores refuse, because the fields count characters and the stores count bytes

What happened: The field takes the whole name, but the store refuses it and
nothing is saved. The profile notice is only "Profile action failed
(invalid-profile-identity)." and the preset notice only "The preset store
was not changed (limit-exceeded)." or another error code; neither says the
name is too long. Only very long names are affected.

Correction: qml/runtime/SettingsEditorModel.js has a new nameTooLong() that
counts the UTF-8 bytes of the trimmed name against the limit of 256 the
stores set. SettingsPopup.qml asks it before a profile is created, renamed
or duplicated, before a preset is duplicated or renamed, and before a trial
is saved as a custom preset. A name over the limit gives "This name is too
long. Use a shorter one." in that page's usual message line.

Checks: tests/tst_SettingsEditorModel.qml: new
test_nameLengthIsCountedInBytes with data rows.
tests/PanelWindowCapabilityTest.cpp: checks added to
studioSaysWhatATrialIsWhileItLasts,
studioPresetPagesBrowseWithoutChangingAnyPanel and the profile page test.

#### After an update made with the Update button, a later update through pacman is not noticed when the automatic look is off

What happened: Arch Dock goes on saying that the older version 'is
installed and running' and neither offers the restart nor sends the 'Arch
Dock was updated' notice, until you look for updates by hand or Arch Dock
restarts. An Arch Dock that was started in the ordinary way does notice it
in the same situation.

Correction: src/updates/ArchDockUpdates.cpp, checkRestartNeeded(): the
state "done" no longer ends the check. After an update made with the Update
button, an Arch Dock installed later by hand is noticed and the restart
card appears. The states "finish" and "restarting" still end the check.

Checks: tests/UpdateInstallerTest.cpp: new aLaterInstallShowsAfterDone.

#### The restart card keeps naming the first of two versions installed one after the other

What happened: The notice names B, but the card still says that A is
installed until something else sets its line anew. The restart itself is
not affected.

Correction: src/updates/ArchDockUpdates.cpp, checkRestartNeeded(): the
restart line is written again when the installed version differs from the
one it named. For the same version the line is left alone, because it may
say what a restart is waiting for.

Found by the second reader and corrected too: The new version comparison
wiped the reason a restart was held back when the restart itself was the
first to see the installed version. The old code kept that reason, so the
fix had made this case worse.

Checks: tests/UpdateInstallerTest.cpp: new
theRestartLineNamesTheLastInstall, which also checks that the line of a
waiting restart stays for the same version.

#### The package documents leave out members and values that the code accepts and writes

What happened: THEME_PACKAGE_V2.md does not list the top-level member
"contour" nor the layout "mobius", both of which the parser accepts, so an
author cannot learn of them and believes a Mobius theme is refused.
PRESET_PACKAGE.md leaves panelMotionTarget, panelTravelSpeed and
scrollSensitivity out of panel.layout, and speaks of "24 appearance fields"
and "all 24 values" where the code has 25 (iconTileForm is missing).
ICON_STYLE_PACKAGE.md:134 says thirteen panel materials for the tile
texture; the schema has 17.

Correction: docs/THEME_PACKAGE_V2.md now lists the contour member (noting
that only built-in decorations are drawn), the mobius layout, maskAsset,
the input masks' id and default threshold, and the scene3D error codes.
docs/PRESET_PACKAGE.md now lists panelMotionTarget, panelTravelSpeed,
scrollSensitivity and iconTileForm, and says 25 appearance fields instead
of 24. docs/ICON_STYLE_PACKAGE.md now says seventeen tile materials instead
of thirteen and names the tile form. The changed names and counts were read
in the parsers and the settings schema.

Found by the second reader and corrected too: The changed row said a panel
theme or skin is edited on Panels > Presets, which is not true. The Icon
style row also named an Icons > Style page that does not exist.

Found by the second reader and corrected too: The new text said 3D panels
offer the tile form (flat or bubble), and it kept the older claims that
they offer bevel and material and draw a solid tile.

### Applications, folders and copies

#### A pinned application keeps the icon it had when it was pinned, even after its desktop file names another one

What happened: While the application is closed its pinned icon stays the
old one, or a missing icon, for ever; only unpinning and pinning again
helps. A running application also keeps the old icon until Arch Dock
restarts, because the name found per window class is kept in a second list
that is not emptied when applications change. After that restart the same
application shows one icon while running and another while closed. Its
name, in contrast, is read anew from the desktop file each time.

Correction: DockModel::hydrateDesktopEntry (src/DockModel.cpp) takes the
icon from the application's desktop file as it takes the name; the icon
stored when it was pinned is only the fallback, and icons chosen by hand
still win. On KSycoca::databaseChanged the model is rebuilt once, 200 ms
after the last signal (new timer m_applicationsTimer, rebuild(bool
onlyIfChanged)), and tells the panels only when an application, name or
icon is another one. WindowWatcher (src/WindowWatcher.cpp) empties its list
of known window icons on the same signal, so new windows get the present
icon and an empty answer is not kept for good; the list of open windows is
not walked.

Found by the second reader and corrected too: The change made by KDE's menu
editor, which the finding names, was not followed for a launcher pinned by
its installed file. For a running application the fix also made it worse
than before.

Checks: tests/DockModelTest.cpp: pinnedIconsFollowTheirDesktopFiles
(changed icon, file gone, file without an icon, icon chosen by hand, one
publication for three signals, none when nothing changed).
tests/PanelWindowCapabilityTest.cpp:
windowIconsFollowTheInstalledApplications.

#### A pinned application that is not running keeps the icon it had when it was pinned, also after its desktop file names another one

What happened: The launcher shows the old icon, or none that can be found
if the old one is gone, for good. Its name does follow the desktop file.
While the application runs, the window's icon is shown, so the icon changes
back and forth between running and not running. Only unpinning and pinning
again, or choosing an icon by hand, cures it.

Correction: Pinned files and folders have no desktop file and keep their
stored icon.

Checks: tests/DockModelTest.cpp: pinnedIconsFollowTheirDesktopFiles, which
also checks that the open application shows the same icon as the closed
one.

#### With two launchers of the same StartupWMClass, a window may not join the pinned one

What happened: The running application appears as a second icon under the
other launcher's name and picture, and the pinned launcher is not marked as
running. Which file wins depends on the folder's unsorted order.
CHANGELOG.md says the windows of an application join its launcher when they
carry the name the application gives for them.

Correction: DockModel::desktopFileNamedByWindow (src/DockModel.cpp) asks
the pinned launchers first, on every call, by the StartupWMClass of their
desktop file; that value is kept with the other cached fields
(DesktopEntryFields::windowClass). The folder search in
desktopFileForResourceClass stays the fallback. It takes a file with
NoDisplay only when no shown file names the class.

Checks: tests/DockModelTest.cpp:
aPinnedApplicationTakesTheWindowsOfItsClass (two files of one class, each
pinned in turn; a hidden file in the user's folder beside a shown one in
the system's; a class only a hidden file names).

#### Remove Panel in a cloned panel still removes the original when the original has become an Arch Dock bar

What happened: The bar is removed and the copy stays. The copy should be
refused with "This panel is a copy of another one", as it is while the
original is a Plasma panel or is switched off. CHANGELOG.md and
docs/KNOWN_LIMITATIONS.md both say Remove Panel is refused in a copy. A bar
made from a built-in panel is switched off; any other bar goes to Removed
panels, from which it can be brought back.

Correction: The Remove Panel action in
plasma-dock-widget/contents/ui/main.qml sends -1 as the widget number when
the dock draws a bar, else its number. PanelWindow::isWidgetOfPanelCopy
(src/panel/PanelWindowNativePanels.cpp) no longer returns early for a bar
and answers true for one when a number is given, because a bar has no
Plasma panel. The comments in src/panel/PanelWindow.h follow.

Checks: tests/PanelWindowCapabilityTest.cpp: barsFollowTheirRecords has a
new case (number 99 on a bar is refused as not-this-panels-widget and the
bar stays, without a number it goes); the source-text check in
dockWindowsAndBarPopupsFollowTheirRules follows the new argument.

#### After the computer's clock is set back, a free panel moved by hand is no longer saved and no longer kept apart from its neighbours

What happened: The test 'more than 3 seconds since the first report' is
negative, so it stays false until the clock has caught up again (as many
hours as it was set back) or Plasma restarts. In that time no move is sent
to Arch Dock, so its record keeps the old place: a profile saved then,
Panel Studio, and a panel put back after Plasma lost it all use the old
place. A panel dropped on or too near another free panel is not pushed away
either.

Correction: In plasma-dock-widget/contents/ui/main.qml a one-shot 3-second
timer (settleTimer), started by the panel's first area report, sets
settledSinceStart; placeChanged() uses that instead of the wall clock and
reportedSince is gone. Two other places had a real effect and are
corrected. IconMotionController.qml (pulseExpiry): an event motion under
way when the clock is set back stayed live for hours, so an endless one
kept playing and the next click showed none. PanelScene.qml (stepShare): a
wheel step under way stood still and kept the panel drawing every frame
until the clock caught up.

Checks: tests/PanelWindowCapabilityTest.cpp
dockWindowsAndBarPopupsFollowTheirRules (three source-text checks for the
timer), tests/tst_AnimationProfileRuntime.qml
test_aPulseEndsAlsoAfterTheClockWasSetBack, tests/tst_SceneRotation.qml
test_aStepEndsAlsoAfterTheClockWasSetBack.

#### A folder thumbnail written while the disk is full stays a broken picture

What happened: The damaged file counts as a finished preview because it
exists, so the opening shows an empty or cut picture instead of the file's
icon, and it is never made again. This lasts until the file itself changes
or a thousand newer previews push it out.

Correction: A new helper folderPreviewMade() counts an empty file as
missing in panelFolderSnapshot and requestFolderPreviews, so previews left
empty earlier are made again. The clean-up of old previews is unchanged.

Checks: tests/PanelWindowCapabilityTest.cpp: anEmptyFolderPreviewIsNone (an
empty file is no preview and stays pending, a real picture is one, plus a
source-text check of the QSaveFile write, because the thumbnail job itself
needs KIO's thumbnailers).

### Shapes, decorations and stands

#### An Ellipse panel counts its room for icons on a circle, so a full Ellipse panel shows icons lying over each other

What happened: Each icon should have its size plus 16 px (68 px here).
Running the real LayoutEngine.entryGeometry at the counted limit gives
nearest neighbours 45.0 px apart at radius 150 (13 icons 52 px wide,
overlapping by about 7 px) and 42.4 px at radius 250 (23 icons, 12
overlapping pairs). The drawn ellipse is about 5.15 radii round, not 6.28,
so by the outline rule it holds 11 at radius 150. Because the angle steps
are equal, the neighbours at the two ends are closer still: 8 icons is the
last count that leaves 68 px everywhere (79 px; 9 icons give 65 px).

Correction: An ellipse now has one height ratio (0.62) and one outline
length, used by the renderer and by the icon count. In
qml/ArchDock/Rendering/LayoutEngine.js the icons of an ellipse stand at
equal distances along its outline (ellipseSamples, ellipseLength,
ellipsePoint, with the along-the-line lookup shared with the Moebius strip
as alongSamples), and curvedTrack reports the outline's real length. In
src/model/PanelIconCapacity.cpp the ellipse has a branch of its own,
counted on the flattened outline instead of a full circle. In
PanelScene3D.qml seenTrackFactor takes the track's radius and aspect from
the generated shape, so the room reported by a 3D ellipse panel no longer
depends on where the first icon stands.

Checks: tests/PanelContentTransactionTest.cpp
capacityFollowsTheShapeAndTheIconSize (ellipse table, least radius, largest
size); tests/tst_DockGeometry.qml test_fullEllipseKeepsItsIconsApart with
data; tests/RendererCapabilityTest.cpp seenTrackFactorFollowsTheTilt
(ellipse part, runs only with real 3D graphics).

#### The room a free 3D panel keeps for its decoration ignores Bend, so a bent decoration is measured lying flat and can be cut at its top

What happened: The far half's height on the screen is about r*cos(bend -
tilt), but r*cos(tilt) is measured: with the numbers above roughly the
whole radius instead of 0.57 of it. By a hand calculation the ring's top
then ends some tens of pixels outside the 3D view and is cut off in a
straight line. This was calculated from the source, not drawn. Icons
standing on the bent half enlarge the room, so a panel with icons all round
it mostly hides the fault. The outline an opened folder keeps clear of
(folderKeepOut) uses the same flat points, so it does not follow the bent
half either. Without a decoration the bent platform is measured correctly.

Correction: Drawn and measured at tilts from 45 to 85 degrees, the top was
not cut: the near half, larger in the view, makes room enough on both
sides. The outline an opened folder keeps clear of was wrong. In
qml/ArchDock/Rendering/optional3d/PanelScene3D.qml, decorationPointsSeen()
folds each point of the decoration with PlatformGeometry.foldPoint and the
platform's fold before it is projected. The room of a bent 3D decoration is
thus measured on the shape that is drawn. An unbent platform gives the same
points as before.

Checks: tests/RendererCapabilityTest.cpp decorationsStandAsSolids: a
decoration bent upright is measured where it stands, and the view holds it
with its glow.

#### An icon set to Modelled 3D stays without its object until Plasma restarts when the helper once lacked memory or disk space

What happened: The program that asked (plasmashell, the bars or Panel
Studio) notes every picture of that batch as failed for the rest of its
life, so none is asked for again and these icons keep the substitute relief
until Plasma restarts, possibly weeks later. The helper's 'tried again
later' never happens in that program. docs/CURRENT_STATE.md and
IconModelTest failedPicturesStayWithout describe a picture that fails; this
is the other case, where the helper itself could not work and no picture
was tried or at fault.

Correction: In src/decorations/IconModel.cpp the queue that has icon
objects made (Making) now tells a refusal from a real failure. When the
helper ends for lack of memory (exit code 5), fails without marking the
picture, or the picture cannot be written, the icons are kept and asked for
again after ten minutes. Lack of memory is retried without limit, any other
cause at most three times. A picture marked as failed stays without an
object as before, and IconModel::objectRetried(name) was added for the
tests (declared in src/decorations/IconModel.h).

Checks: tests/IconModelTest.cpp: new refusedPicturesComeLater and
retriesEnd, using the stand-in helper and the environment variable
ARCHDOCK_ICON_OBJECT_RETRY_MS for a short wait.

#### "Same as the panel" stands ignore the panel's look colour on a flat panel, and on a 3D panel the stands' look colour and background settings do nothing

What happened: Flat: the panel is Ember, its Same-as-the-panel stands are
in the default Magma colours, and a panel's changed lightning background is
not followed either. The documented rule is that such stands are the
panel's look. 3D: the stands do follow the panel's palette, so the stands'
own colour and background rows are offered but change nothing. The two
renderers read different settings for the same choice.

Correction: In qml/ArchDock/Rendering/IconScene.qml the flat stand
(pedestalLayer) has a condition wearsPanelsLook; when it holds and the
stand's own colour or background is at its default, the stand is drawn with
the panel's look colour and look background. In
plasma-dock-widget/contents/ui/main.qml, folderPedestalSettings hands the
panel's picture, look colour and look background to an opened folder's
stands. In src/panel/PanelWindowSettings.cpp the first choice of the
stand's look colour is named 'Same as the panel' when the stand wears the
panel's look. With the panel's look colour and background at their defaults
the drawing is unchanged.

Checks: tests/tst_IconScene.qml: new
test_standInThePanelsLookWearsItsPalette;
tests/PanelWindowCapabilityTest.cpp: the folder stand settings test now
also expects the panel's picture, look colour and look background, and
standsOfferALooksRowsWhereTheyAct checks the name of the first choice.

#### Panel Studio offers a look's colour and background for stands that wear the panel's decoration, where they change nothing

What happened: The rows "Lightning background" and "Lightning colour" (or
the hidden look's own rows) are shown for the stands and take changes, but
the stands wear the decoration and nothing on the desktop changes. The
stands' Colour and Opacity, and the panel's own look rows, are hidden in
the same state.

Correction: In src/panel/PanelWindowSettings.cpp a new helper
standLookDrawn() says which look a stand's picture is really drawn in, and
the settings case for look colour and look background uses it for all stand
rows. The rows are hidden for stands wearing the panel's decoration, for a
3D panel's stands in the panel's look, and for stands without a texture.
They stay for stands with a look or texture of their own, and for an opened
folder's flat stands that follow the panel's stands. A Projector in the
panel's look offers its metal finish on flat panels and in 3D.

Found by the second reader and corrected too: The second half of the new
test expects a panel really drawn in 3D and had no guard for a build
without Qt Quick 3D. Other backend tests that need a 3D panel have one.

Checks: tests/PanelWindowCapabilityTest.cpp: new
standsOfferALooksRowsWhereTheyAct (declared in the class; needs no private
bus) covering flat, decorated, 3D, projector, own look, own texture, and
folder stands following or not.

# The seventh reading

The program with the sixth round of corrections was read a seventh time:
the corrections themselves, Panel Studio as a table of states and events,
the bars, every layout with numbers from none to more icons than fit,
updating from start to end, and starting and recovering. 28 findings of 27
faults came in and all were real; none was serious, ten were of medium
weight. 25 are corrected in the program, three in what the documents
promise.

### Panel Studio and updates

#### Panel Studio stays on a panel that has been removed: every page is empty, or its draft can never be applied

What happened: With no unapplied changes, Studio shows "Panel settings
could not be loaded (panel-not-found)." and all its pages are empty. It
stays so until Configure is chosen on another panel or the window is
closed. With unapplied changes, the draft of the removed panel stays shown
as if the panel were there, and Apply and OK can only fail with
panel-not-found. Had the window not assigned selectedPanelId before, it
would have moved to the active panel. The case of a panel removed during a
trial is already handled that way (showSavedPanel, tested with "Its panel
removed, the window shows the active one").

Correction: qml/runtime/SettingsPopup.qml: queueEditorReload now notices,
outside profile mode, that the edited panel is no longer in
panelRegistry.panelIds and goes on to the active panel through
showSavedPanel. The new dropRemovedPanelDraft discards the removed panel's
changes, typed text and pending artwork, and closes an open 'Changes not
applied' question about it. onSelectedPanelIdChanged uses the same
function, so a window that still follows the active panel does not ask
about a panel that is gone. continueSwitch stays where it is if the panel
asked for was removed while the question was open.

Checks: tests/PanelWindowCapabilityTest.cpp: new aRemovedPanelLeavesStudio
(six cases: after a trial or following the active panel, each without a
change, with one, and with the question open). studioEditsAProfilesPanel
extended: the desktop panel is removed while the profile's copy is edited.

#### On the Profiles page, Cancel saves a panel name that was typed but not entered

What happened: Pressing Cancel takes the focus out of the box, and the box
saves the typed name into the profile. The window then closes, so the
notice that it was renamed is not seen. CHANGELOG.md:277-278 says that
Cancel and Escape drop text that is typed but not applied. The boxes of the
settings pages do so, by StudioForm's dropsTypedText; this box has no such
guard.

Correction: qml/runtime/SettingsPopup.qml: the Cancel button and the X in
the title strip have focusPolicy Qt.TabFocus, so a click no longer takes
the keyboard from the box being typed in. discardStudioChanges also calls
the new ProfilePage.dropTypedText (qml/runtime/ProfilePage.qml), which puts
the saved panel names back in all name boxes. This covers Cancel, the X and
Escape. Leaving the box any other way still renames.

Checks: tests/tst_ProfilePage.qml: new test_aDroppedPanelNameIsNotSaved.
tests/PanelWindowCapabilityTest.cpp: studioEditsAProfilesPanel types a
name, clicks Cancel and checks the stored profile. The settings boxes keep
their own dropTypedText; their tests in tst_CoreAccessibility.qml were read
and need no change.

#### A picture chosen for one icon goes into another icon's Icon Properties

What happened: The one Icon Properties window has moved to icon B, and the
picture chosen for A becomes B's custom icon in the draft. Apply then saves
it for B, and A gets nothing. Panel Studio's own colour, picture and theme
choosers were given a guard against exactly this (dropChoosers,
themeTargetPanelId); this dialog has none.

Correction: qml/runtime/IconProperties.qml: acceptSnapshot closes the image
chooser first. It runs when another icon's settings arrive and when the
draft is dropped (Cancel or closing the window). The dialog got an
objectName for the test. Icon Properties has no other chooser window.

Checks: tests/tst_IconProperties.qml: new
test_theImageChooserClosesWithItsIcon. It opens the file dialog offscreen.

#### A failed settings copy before the update always advises "free space", also where free space never helps; accounts on 0.1.1-56 with artwork marked executable cannot get this update by the button and nothing tells them the way out

What happened: The only advice given cannot work, so the button refuses
every update for good while pointing to disk space. INSTALL.md repeats only
that sentence for this message. The working way, installing the package
file by hand, is not named there or on the page. The new version adds only
a raw code under Copy Details.

Correction: src/updates/ArchDockUpdates.cpp: the line for a failed settings
copy (L13) now ends with 'If it has enough, install the update by hand from
the releases page.' qml/runtime/StudioUpdatesPage.qml shows See It on
GitHub for L13 as for L4 and L7; it opens the page of the release that was
found.

Checks: tests/tst_StudioUpdatesPage.qml: new row 'settings not copied' in
test_eachStateShowsOnlyItsControls. tests/UpdateInstallerTest.cpp:
oneBackupPerVersion checks the end of the line and the releases page.

#### Changes typed in the Icon Properties window and not applied are lost by the update's restart, without a question

What happened: The unapplied icon changes are lost. The person was told to
try again when the update has finished, but by then the window and its
contents no longer exist. UpdateHold.h promises that "the restart cuts off
nothing a person is changing", and INSTALL.md says unapplied changes are
asked about before an update. Both hold only for Panel Studio's own draft.

Correction: qml/runtime/IconPropertiesWindow.qml exposes hasPendingChanges.
The new PanelWindow::changesNotApplied (src/panel/PanelWindow.h and .cpp)
says whether Panel Studio or Icon Properties is open with changes not
applied, and the updater's studioDraft hook uses it, so the restart waits
for both. The line of a restart held back (L30,
src/updates/ArchDockUpdates.cpp) now also names the icon change.

Checks: tests/PanelWindowCapabilityTest.cpp:
iconPropertiesPublicInteractionIsTransactional checks changesNotApplied
before typing, after typing and after Apply. The waiting itself is covered
by the existing draft tests in UpdateInstallerTest.cpp.

#### When openssl cannot run, a properly signed release is called "not signed with the Arch Dock key"

What happened: The page says "The newest release on GitHub is not signed
with the Arch Dock key, so it is not offered.", or after the password "This
update is not signed with the Arch Dock key". INSTALL.md adds "Never
install such a release by hand either". That is false for a good release
and warns the person off the one way that would work. The daily look also
counts as answered, so Arch Dock does not look again by itself for a day.

Correction: src/updates/UpdateCore.cpp and .h: signatureVerifies now gives
the reason when nothing could be checked: the files could not be written,
openssl did not start, or it ended with neither 0 nor 1.
readVerifiedManifest then answers CouldNotCheck with that reason instead of
NotSigned. In src/updates/ArchDockUpdates.cpp, L34 no longer blames free
space alone ('... and that no system update is running') and, like L1 and
L2, does not count as the day's look. The check itself is not weakened:
only exit 0 with 'Verified OK' passes.

Checks: tests/UpdateCoreTest.cpp: theManifestIsReadOnlyAfterItsSignature
with a stand-in openssl (not started, 127, crash, 127 with 'Verified OK',
1, and 0 without text). tests/ReleaseSourceTest.cpp:
aCheckThatCouldNotRunIsNoBadSignature without a tool.
tests/UpdateInstallerTest.cpp: anAnsweredLookIsTheDaysLook.
tests/test_update_helper.py:
test_an_openssl_that_cannot_run_is_no_bad_signature.

#### When the saved panels cannot be read or a first save fails, every panel is empty and nobody is told why

What happened: The registry is blocked with no panels. The panels on the
desktop show no icons, 'Configure Arch Dock' on a panel does nothing, and
in Panel Studio adding a panel only says 'Could not create the free panel
(...)' or 'Could not add a panel on the screen's bottom edge'. The reason
is stored in migrationDiagnostic, which no window, notice or panel shows.
In the backup-failed, theme-migration and first-save-failed cases it is not
even written to the log. A user cannot learn that the settings are still
there and only need a repair, a matching version or a backup restored.

Correction: src/PanelRegistry.cpp logs 'Panel registry load blocked:
<reason>' at the three silent places, and persistenceBlocked is now a
property (src/PanelRegistry.h). The new savedPanelsProblem in
qml/runtime/CapabilityModel.js turns the reason into plain words with what
to do next. Panel Studio (qml/runtime/SettingsPopup.qml) shows it once in
its existing message line, in the warning colour, while the registry is
blocked; adding or bringing back a panel gives the same reason in the error
colour instead of the general sentence. PanelWindow::showPanelSettings
opens Panel Studio in that state instead of returning silently.

Checks: tests/tst_CapabilityModel.qml: new
test_savedPanelsProblemSaysWhyAndWhatToDo. tests/PanelRegistryTest.cpp: new
saysWhyWhenNoBackupCanBeTaken; refusesMigrationWhenLegacyBackupConflicts
and migratesLegacyThemeSource expect the log line.
tests/PanelWindowCapabilityTest.cpp: new
studioSaysWhyTheSavedPanelsAreNotShown.

### Bars

#### A segment with no icons counts as a bar's first or last place, so the real first or last item loses its room at the look's end

What happened: The empty segment's place is hidden, so the row gives it no
room and drops its margins. endSlot() still picks it as firstSlot or
lastSlot. The last thing really shown (icons, clock or tray) then gets no
room at the bar's end. In a bar that fits its content, the last icon stands
on the bar's very end. In an arranged bar whose tray stands last, the tray
or its neighbour runs under the tray's hidden-icons button on the end
piece. At the start, the icons get one icon gap instead of the dock's own
room, while the dock draws them where that room would put them, so a
group's place and its icons no longer agree. launcherSlot has the same
fault: an empty segment standing first takes the application menu off the
look's start piece. docs/repairs/OWNER-LIST-PIECE-9.md states that the
first and last groups keep clear of the look's ends whether the bar fits
its content or not.

Correction: In plasma-bar-containment/contents/ui/main.qml each place along
a bar has a new read-only property takesNoRoom: true for a group with no
icons and for a place about to be destroyed. launcherSlot and endSlot()
skip such places, and the place's own visible uses the same property. The
last item really shown gets the room at the look's end again, and an
application menu standing after an empty group stays on the start piece.

Checks: tests/PanelWindowCapabilityTest.cpp,
dockWindowsAndBarPopupsFollowTheirRules: runs the real launcherSlot and
endSlot code from the file on bars with empty and departing groups.

#### A segment with no icons is still laid out one icon cell long in the bar's scene, so the look runs past the bar's end and a Solid one shows a coloured block

What happened: The bar gives the empty segment no place, but the scene lays
it out after the last placed segment, one icon cell plus padding long. The
scene then becomes longer than the bar. Its end is cut to no less than the
scene itself, so the look is drawn past the bar's end, and its round end,
skin end piece or decoration end is cut off by the window. With three 48 px
icons and 20 px padding, the function gives a scene 296 px wide instead of
200 px. A Solid empty segment also paints its 88 px coloured box there,
under the clock or whatever widget stands after the icons.

Correction: segmentGeometry in qml/ArchDock/Rendering/LayoutEngine.js gives
a segment without icons no length, and does not let it lengthen or deepen
the scene, when the bar has named at least one place and at least one
segment has icons. The segment delegate in
qml/ArchDock/Rendering/PanelScene.qml draws a segment only when it has a
width and a height. The case from the finding is 200 px wide instead of 296
px.

#### The place of a refused widget drop is remembered, and a later widget of the same kind jumps there

What happened: The second widget first stands at the bar's end, as asked.
0.6 seconds later it moves to where the refused one had been let go. The
bar's arrangement is rewritten, and the bar's record is changed to match.

Correction: In plasma-bar-containment/contents/ui/main.qml a one-shot timer
of 10 s (dropForgotten) starts with each widget dropped on the bar and
clears the remembered place (droppedAt). place() stops it when the dropped
widget arrives and the bar starts to settle it.

Checks: tests/PanelWindowCapabilityTest.cpp,
dockWindowsAndBarPopupsFollowTheirRules: runs the real place() for a widget
of the dropped kind and for another kind, and checks in the source that the
timer is started with the drop and clears the place.

#### A bar made while the bars are in edit mode offers "Enter Edit Mode" where that entry leaves it

What happened: The new bar's own entry keeps the text Plasma gave it, not
"Exit Edit Mode", although choosing it ends edit mode on all bars. The text
stays wrong until edit mode has been switched once.

Correction: src/bars/BarHost.cpp has one small helper, nameEditModeEntry,
that gives a menu entry its edit mode text. The editModeChanged handler
uses it for every bar, and applyRecords calls it for a bar just made while
edit mode is on.

Checks: tests/PanelWindowCapabilityTest.cpp,
dockWindowsAndBarPopupsFollowTheirRules: checks the source for both calls
and their order. The bar host smoke has no way to enter edit mode, so the
real menu is not tested.

#### The application menu on the bar's start piece cannot be dragged outside edit mode, unlike every other widget

What happened: Nothing moves. CHANGELOG.md says "Everything on a bar moves.
Widgets are dragged to any free place, in edit mode or not", and the header
of this file says the same. A launcher dragged onto the start piece outside
edit mode can only be taken off it again in edit mode.

Correction: The start piece (startCap) in
plasma-bar-containment/contents/ui/main.qml has a DragHandler like the one
of every place in the row, active outside edit mode while the application
menu stands on it. It remembers the place it began with and passes that to
beginMove, dragMove and endMove. The handler sits on the menu widget's
parent with the same grab rules as the row's own, so a click stays the
menu's and the bar takes over only once the pointer has moved.

Checks: tests/PanelWindowCapabilityTest.cpp,
dockWindowsAndBarPopupsFollowTheirRules: checks that the start piece has
the handler with the same settings as the row's and passes the remembered
place on. No real drag is tested; the bar's page needs Plasma to load.

#### Making a Plasma panel an Arch Dock bar deletes the Plasma panel before the widgets and their settings are saved

What happened: The Plasma panel with its widgets is gone and the only copy
of the widgets and their settings was in memory. The record still says
'Plasma panel', so the next recovery makes an empty Plasma panel holding
only Arch Dock's dock. The user's other widgets and their settings are
lost. The message asks to try again, but a second try finds nothing left to
take along.

Correction: moveEdgePanelIntoBar in src/panel/PanelWindowBars.cpp saves
barWidgets and barWidgetSettings before it removes the Plasma panel, and
stops if that save fails. If the removal is not confirmed, it asks once
more: when the panel is gone and Plasma has loaded its desktops, it
finishes the bar; when there is no answer, the widgets stay saved. A later
try takes the saved widgets along when the panel made anew holds only the
dock. The last write sets the bar, clears the Plasma panel's numbers and
drops the note described under deviation.

Found by the second reader and corrected too: The fix now changes the
panel's record before Plasma is asked to remove the panel, but a preset
being tried on that panel was not ended first, as Remove Panel does with
endPresetTrialOf. A refused change then left the trial unable to be
cancelled at the first press. Older fault on the same path: after a
successful change the trial went on, and its preview definition (edgeHost
still 'plasma') kept the new bar out of the list for the bar host.

Checks: tests/PanelWindowCapabilityTest.cpp, new
aPanelsWidgetsOutliveItsWayIntoABar with four rows: one question
unanswered; gone and made anew; not removed; no answer and not removed. The
stand-in Plasma there now answers the script that reads a panel's widgets.
The test is declared in the class, listed among the private bus tests and
added to switched-off-panel-test in CMakeLists.txt.

### Shapes and room for icons

#### 3D polygon and star panels report too little room once the wheel has moved the first icon off a corner

What happened: The reported room falls although the panel looks the same.
Worked out from the layout functions: triangle with 6 icons, one notch:
x0.5; triangle with 4 icons: x0.66; square with 6 icons: x0.745 (0.707 at
the middle of a side); hexagon at the middle of a side: x0.866; star after
one notch: x0.577. Drops are refused as "panel full" though the icons fit,
and the limits offered for Radius and Icon size are wrong, until the icons
are scrolled back and the room is reported again. The ellipse correction
covered only aspect < 1. v0.1.1-56 has the same fault.

Correction: In qml/ArchDock/Rendering/optional3d/PanelScene3D.qml,
seenTrackFactor() now always measures with the platform's own radius
(entryTrackRadius) instead of the first icon's distance from the middle.
The reported room therefore stays the same on polygons, stars and ellipses
wherever the wheel, a drag or motion has moved the icons, and also at rest
with a small Spacing.

Checks: tests/RendererCapabilityTest.cpp, seenTrackFactorFollowsTheTilt:
triangle and star at travel 0 and 1.

#### Twin Plasma Blade on an Arc, Semicircle or Fan hides icons that the icon limit says fit

What happened: The handle takes 188.5 px of the path, but the icon limit
does not count it. Fan: limit 5; 4 icons are all shown, adding the 5th
leaves only 2 shown, so 3 disappear. Fan at radius 190, icon 48: 6 are
shown, adding the 7th leaves 4. Arc: limit 6, only 4 shown with 5 or 6
icons. Semicircle: limit 7, only 6 shown. No notice says the panel is full;
the missing icons come only by turning the wheel. This is new since
v0.1.1-56 and KNOWN_LIMITATIONS.md does not mention it.

Correction: In LayoutEngine.js, hiltPlacement() closes the icons beside a
middle hilt up until they touch before it hides any, and on a path shorter
than the hilt they stand at its two ends instead of on it. In
src/model/PanelIconCapacity.cpp the icon limit, the least radius and the
largest icon size of a panel take the hilt's room off an open path with the
same count per side (new trackOf, hiltRoom, placesOn, lengthFor). The
hilt's length comes from decorationHiltReach(), beside the existing
decorationHasSeat() table, because the C++ side has no access to the
catalogue. At radius 150 and icon size 52, Fan now holds 4, Arc 4,
Semicircle 6 and Radial 12.

Found by the second reader and corrected too: Choosing the Twin Plasma
Blade was not refused, and a preset did not grow the panel, where the hilt
costs one place. With a hilt, spaceOf() counted one place more than it does
without one, so the room did not seem to shrink.

Found by the second reader and corrected too: The hilt's room was taken
unstretched off a stretched path. The layout parts the row unstretched and
the 3D panel then stretches the row and the hilt together. A 3D panel
scaled down was therefore given too little room, even 0, and refused its
first icon. One scaled up was given more places than its layout shows.

#### A Vertical curve panel does not grow with its icons, so they pile onto each other

What happened: The box stays 2 x radius + icon high however many icons
there are. Neighbours stand 50 px apart with 7 icons, 43 px with 8, 33 px
with 10, 27 px with 12 and 16 px with 20, for icons 52 px wide, so they
overlap. Horizontal curve keeps 60 px. No limit stops it (PanelIconCapacity
returns none, its header says rows grow), Spacing has no effect, and Radius
is not offered for this layout, so only smaller icons help. v0.1.1-56 has
the same fault.

Correction: In LayoutEngine.js, metrics() lengthens every Vertical curve to
count x (icon + spacing) where its row would not fit, not only one with a
hilt. Panels with room enough keep their box; at radius 150, icon size 52
and spacing 8 the panel grows from 7 icons on.

Checks: tests/tst_DockGeometry.qml:
test_aFullVerticalCurveKeepsTheHiltClear now checks the box, the gaps and
the last icon without a hilt as well.

#### A Spiral panel is said to grow with its icons but keeps its size, so they overlap

What happened: The nearest icons stand 50.5 px apart with 12 icons, 37 px
with 16 (12 overlapping pairs) and 29 px with 20 (19 pairs), for icons 52
px wide. No limit is applied, because PanelIconCapacity.h:16-17 and
CURRENT_STATE.md say the spiral grows with its icons; its box is always 2 x
radius + icon. The user can raise Radius by hand.

Correction: In LayoutEngine.js, metrics() raises a Spiral's radius to the
least at which its two nearest icons stand one icon apart, and uses it for
the box, the icons and the drawn line. The new spiralNearest() works the
least distance out once for each count and keeps it. The spiral's turn and
reach are now named once and shared by entryGeometry() and surface().

Found by the second reader and corrected too: The existing picture test
would very likely fail. The spiral of 24 icons (icon size 40, radius 120)
is now 561 px high, but the test window was 380 px high, and grabImage cuts
a picture off at the window. That last point is from my knowledge of Qt's
code; the test could not be run.

Checks: tests/tst_DockGeometry.qml: new test_aFullSpiralGrowsWithItsIcons
(sizes, scales, 1 to 30 icons, resting and half a slot on).

#### Icon size is offered up to 128 on small panels where the sizes in between are refused

What happened: The change is refused although the field offered it, and the
text says the icons need "icons of 512 or less", which 100 already is.
Refused ranges found: Square with 4 icons: 52-263 at radius 48, 69-263 at
60, 75-263 at 64, 83-263 at 70. Hexagon with 4 icons: 57-127 at 48, 81-127
at 64. Star with 5 icons: 51-407 at 48, 73-407 at 64. Ring with 4 icons and
Semicircle with 3: 60-89 at 48, 79-89 at 60.

Correction: In src/model/PanelIconCapacity.cpp the largest icon size is now
searched upwards from 1 and ends before the first size that does not fit,
so Panel Studio no longer offers sizes that are then refused. A Square with
4 icons at radius 64 now stops at 74, and the refusal text names that size.

Checks: tests/PanelContentTransactionTest.cpp,
capacityFollowsTheShapeAndTheIconSize: Square at 64 and 48, Hexagon, Star,
Ring and Semicircle.

#### Grid and Floating panels keep empty rows below the icons when more rows are set than the icons fill

What happened: The panel is drawn as high as all the rows set, but the
icons fill only the upper ones. With icon 52, spacing 8, padding 18: 1 icon
with 2 rows: 60 px empty below; 4 icons with 3 rows: 60 px; 5 or 6 icons
with 4 rows: 60 px; 6 icons with 8 rows: 120 px; 3 icons with 8 rows: 300
px. The icons stand at the top instead of in the middle.

Correction: In LayoutEngine.js, metrics() makes a Grid or Floating panel as
high as the rows its icons really fill, not as high as all the rows set.
The set number of rows is still returned, so the columns and every icon's
place in its row stay the same.

Checks: tests/tst_DockGeometry.qml: new test_aGridIsAsHighAsItsFilledRows.

### Starting, recovering and applications

#### The last recovery pass takes a Plasma that has not loaded its layout yet for a Plasma that lost the panel, and makes a second one

What happened: The empty answer is read as 'the panel is gone'. The panel's
ownership token is erased from the record and saved, and a new Plasma panel
is made; if Plasma refuses it at that moment, the next pass of a later
start makes it. When Plasma then loads its layout, the old panel is there
too. Two docks show the same panel, the old one with any Plasma widgets the
user put in it, and Arch Dock no longer owns the old one. On a very first
start the same empty answer says that Plasma has no panel of its own at the
bottom, so the first panel is settled at the bottom for good and lands on
Plasma's own panel. Free panels wait 90 seconds. The removal check, the
leftover check and presetPreviewHostGone all ask plasmaDesktopsLoaded()
first. This path does not. That Plasma waits for the activity manager there
is known from the code's own guards against it.

Correction: recoverNativePanels() (src/panel/PanelWindowScreens.cpp) asks
plasmaDesktopsLoaded() before a pass that may treat an edge panel as lost.
While Plasma is still loading its layout, the pass runs as an ordinary one:
nothing is detached, remade or settled as a first panel.
attemptNativePanelRecovery() then repeats the last pass, every 5 seconds
for the first minute and once a minute after that.
nativePanelRecoveryFinished is sent only after the real last pass.

Checks: tests/PanelWindowCapabilityTest.cpp: new
noPanelIsTakenForLostWhilePlasmaLoads, extended
theFirstPanelIsMadeOnAnEdgeWithoutPlasmasPanel. The stand-in Plasma now
answers "one desktop" by default. The new test is named in init() and
CMakeLists.txt.

#### A new edge panel's ownership mark is written down only after Plasma has made the panel, so a crash or a late answer in between leaves an unowned duplicate

What happened: Case 1: the record holds no token and no number for the
panel, so the next start finds nothing, makes a second Plasma panel, and
the first stays beside it, unowned. Case 2: the missing answer is reported
as 'host-creation-failed' and the failure is saved with an empty token, so
the next pass again makes a second panel. For a panel the user was adding,
the record is deleted and an ownerless Arch Dock panel stays in Plasma.
Free panels do not have this: they save the reserved token before Plasma is
asked and treat a missing answer as undecided. The leftover check in
ensureNativePanel runs only for 'candidate-rollback-failed', which neither
case sets.

Correction: If Plasma gives no answer the token stays and recovery passes
are scheduled, so the panel is found by its token instead of being made a
second time. If the script itself says no panel was made, the token is
cleared. addNativePanel() keeps a record left this way, and
removeNativePanelHost() looks a record with a token but no id up in Plasma
before it removes it.

Found by the second reader and corrected too: When the unanswered creation
happens inside the last recovery pass, nothing looked for the panel again.
lookAgain() does nothing while m_nativePanelRecoveryActive is set, and no
further pass was scheduled. The last pass is the only one that makes
missing panels, so this is the usual way case 2 of the finding happens.

Found by the second reader and corrected too: The new tests wait for many
passes of 5 seconds each, and my added case lengthens the run further.

Checks: tests/PanelWindowCapabilityTest.cpp: new
aPanelMadeWithoutAWordIsFound, with the stand-in option
losesCreationAnswer; named in init() and in CMakeLists.txt.

#### An interrupted change of an edge panel's content type leaves the panel in a conflict that is never repaired

What happened: The record says the new type and the widget the old one. At
every later pass the search for the panel answers 'conflict' for this one
difference, though the panel, its token and its single dock are all found.
The panel goes on showing the old content. It cannot be switched off, and
Remove Panel is refused with 'Plasma refused to remove this panel'. No
recovery pass writes the type again; it is put right only if the user
happens to choose yet another type. The recovery of a preset's trial does
write the type back for this same situation; the ordinary recovery does
not.

Correction: discoverNativePanel() (src/panel/PanelWindowNativePanels.cpp)
accepts the one dock that names the panel whatever type it shows, and
reports a differing type as dockShowsOtherType.
synchronizeNativePanelVisibility()
(src/panel/PanelWindowNativePlacement.cpp) then calls
attachNativeDockApplet(), which writes the saved type into the widget. A
type change cut short is so carried out by the next recovery pass.

Checks: tests/PanelWindowCapabilityTest.cpp: new
aTypeChangeCutShortIsCarriedOut; the stand-in runs the scripts on its docks
and reads the type back. Named in init() and CMakeLists.txt.

#### One preset trial that cannot be put back after a crash holds up the recovery of every other panel

What happened: The trial cannot be put back while the panel's screen is
gone, so every recovery pass ends before it looks at any panel. Edge panels
Plasma lost are not made again, panels are not brought to their saved
hiding and place, a first panel is not placed, and this pass does not look
for free panels whose widget is missing. This lasts until the display comes
back or the user finds Cancel in Panel Studio, which fails too while the
display is away. The same holds for good when the trial's record itself is
damaged: it is kept, and Cancel can never clear it. Only a log line is
written.

Correction: recoverNativePanels() (src/panel/PanelWindowScreens.cpp) no
longer stops when an interrupted preset trial cannot be put back. It notes
the trial's panel, skips only that one in its loop, and passes it to
synchronizeFreePanels(leftAlone) in src/panel/PanelWindowFreePanels.cpp.
All other edge and free panels are recovered as usual. A trial record that
cannot be read names no panel, so then every panel is recovered.

Checks: tests/PanelWindowCapabilityTest.cpp: new data-driven
aTrialThatCannotBeTakenBackHoldsUpNoOtherPanel, with the rows screen gone
and record unreadable. Named in init() and CMakeLists.txt.

#### A pinned application shows the menu editor's name and icon but still starts the old command

What happened: The name and icon are those of the edited entry, but the
click, New Window and the menu's actions still use the installed file, so
the old command runs without the user's change. The same application pinned
from a running window (stored by file name only) finds the user's copy and
starts the new command, so two ways of pinning behave differently. The
correction 'A pinned application shows what KDE's menu editor changed'
covers only what is shown.

Correction: The helper withUsersCopy() is now a public static function of
DockModel (src/DockModel.h, src/DockModel.cpp), and launchableService()
builds the service from it. A click, New Window and the menu's own actions
therefore start the copy that KDE's menu editor wrote, the same file the
name and icon are read from. A copy marked Hidden=true is passed over in
favour of the installed file, so the pinned entry stays usable. The stored
address and the result of desktopFileForApplication() stay the installed
file's.

Checks: tests/DockModelTest.cpp:
aPinnedApplicationShowsWhatTheMenuEditorChanged extended with a changed
command, an action, a Flatpak folder, an address that already is the copy,
a file outside the application folders and a hidden copy.

#### Applications on free panels and Empty panels do not follow the menu editor, and free launcher panels are not told of an update

What happened: After a menu editor change these panels keep the old name
and icon for good, also after a restart, while the same application pinned
to an ordinary edge panel or bar shows the new ones. The CHANGELOG promises
the present icon for 'a pinned application' without this exception. After
an application's update, a free panel with Empty or launcher content keeps
the old icon until its settings change or Arch Dock or Plasma restarts,
because nothing tells it to read its entries again.

Correction: freeUrlEntry() (src/panel/PanelWindowEntries.cpp) reads name,
icon and actions from the user's copy. DockModel sends the new signal
applicationsChanged() once for a burst of KSycoca signals. PanelWindow
answers it with one notifyDockRevision(), only if a panel holding its own
entries has a desktop file among them (new holdsOwnDesktopFile()). The
stored address, entry id and identity stay as they are.

Checks: tests/PanelWindowCapabilityTest.cpp: new
ownEntriesFollowTheInstalledApplications (free panel and Empty edge panel).
tests/DockModelTest.cpp: pinnedIconsFollowTheirDesktopFiles counts
applicationsChanged. tests/tst_FreeEntryPolicy.qml: new test_openedUrl.

### Corrected in the documents

#### Windows do not join the pinned one of two applications with the same window class when it is pinned on a free panel

What happened: The window is given to whichever of the two files is found
first. If that is the other version, the free panel's launcher stays
without its running mark and a second icon for the other version appears
beside it. This round corrected this for the applications pinned to the
shared dock only; the CHANGELOG says without exception that 'the windows
join the one you pinned'.

Correction: docs/KNOWN_LIMITATIONS.md and CHANGELOG.md say where such a
window joins the launcher (edge panels and bars) and where it stands beside
it (a free panel that shows open applications). Joining by the class alone
would also draw in the windows that name the other application exactly.

#### The icon limit of Star and Triangle panels lets icons overlap at the corners

What happened: The limit is the outline's length / (icon + 16 px), but
icons on both sides of a sharp corner are much nearer to each other in a
straight line. Star, radius 150: limit 15, where the nearest icons stand 30
px apart (0.58 of an icon) and 5 pairs overlap; 14 icons 0.82, 13 icons
0.77. Star, radius 200: 19 icons 0.70, 20 icons 0.77 with 8 pairs.
Triangle, radius 150: limit 11, nearest 0.79, and 0.51 while the wheel
moves them. The documented rule is the outline's length and a test expects
15 for this star, so the count follows its rule; the overlap is still seen.

Correction: docs/KNOWN_LIMITATIONS.md says it: the limit counts the
outline's length, so icons beside a sharp corner can overlap a little on a
full panel. No lower limit removes it at every radius, and icons that
travel pass the corner in any case.

#### "Make it an Arch Dock bar" loses the keyboard shortcuts of the panel's Plasma widgets

What happened: The widget comes to the bar with its settings but without
its shortcut, and nothing says so. docs/KNOWN_LIMITATIONS.md says the
widgets move "and their settings with it" and names only the system tray's
choices as lost. A widget that leaves a bar and comes back does keep its
shortcut.

Correction: docs/KNOWN_LIMITATIONS.md says that the shortcuts have to be
set again after the move. Plasma's shell holds the old widget's key until
it is gone, so the new one cannot take it over in the same step.

# The eighth reading

The program with the seventh round of corrections was read once more: those
corrections themselves, the first hour with the update, hiding and
displays, folders and dropping, profiles and presets, and what a drawn
scene goes through and keeps. 15 findings came in and 14 were real; none
was serious, three were of medium weight, all about pinned folders. One
showed that a correction of the seventh round was not complete; none came
from those corrections otherwise. All 14 are corrected.

### Folders, dropping and network drives

#### A folder with more than 48 items shows an arbitrary 48, and Sort By sorts only those

What happened: The opening holds the first 48 names in the directory's own
unsorted storage order, and only those are sorted. The newest file is often
missing, and Sort By Name is not the start of the alphabet either. The
popup's line "Showing the first 48 items." is not true for the chosen
order. On a free panel's opening (FolderTrack) no notice is shown at all,
so the folder seems complete. After files are added or removed while it is
open, a child that is shown can also be refused with child-not-listed,
because the click takes a new set of 48. The limit of 48 and sorting only
that page were written down for an early task, before Sort By existed.

Correction: FolderContentModel::snapshot takes an order (new struct
FolderOrder: sort, descending, folders first). It reads all names with only
the facts that order needs, sorts them, and builds full entries for the
first 48 only. PanelWindow::panelFolderSnapshot and requestFolderPreviews
pass the folder's own Sort By, and the second sort in
PanelWindowEntries.cpp is gone, so there is one order; DockModel keeps the
default (name, folders first). resolveChild checks the one child by its own
address instead of searching a new page of 48. FolderTrack now shows
'Showing the first 48 items.' as well; FolderTrackHost.noticePlace puts it
beside the contents, clear of other panels, and the window grows to hold
it.

Checks: tests/FolderContentModelTest.cpp:
aLongFolderShowsTheFirstInItsOrder. tests/PanelWindowCapabilityTest.cpp:
aLongFolderFollowsItsSortBy. tests/tst_FolderExpansion.qml:
test_aLongFolderSaysSoBesideItsContents (along the dock and fan).

#### Documents and pictures on NTFS or exFAT drives are greyed out and cannot be opened from a pinned folder

What happened: Every plain file is marked executable-entry, drawn disabled,
does nothing when clicked and never gets a preview. Only subfolders can be
opened. The same cause was already corrected for artwork files
(CHANGELOG.md:367), but not here. Blocking programs is intended
(docs/shared-renderer.md:843, and tests/FolderContentModelTest.cpp asserts
it for a .txt with the bit set), but here ordinary documents are blocked.

Correction: In src/model/FolderContentModel.cpp a file with the executable
bit is blocked only when it is a program or script, by
KIO::OpenUrlJob::isExecutableFile and its MIME type (name first, then
content). Files ending in .desktop and .exe stay blocked always. The
preview loop and the click follow, because they use the same entry.
folder-content-model-test now also links Qt6::Gui and KF6::KIOGui.

Checks: tests/FolderContentModelTest.cpp: new
documentsWithTheExecutableBitOpen;
blocksUnsafeChildrenAndRevalidatesReplacements now uses a script instead of
a .txt with the bit.

#### An icon dragged from one free panel onto another panel's decoration seat empties that seat

What happened: B stores the id of an icon it does not have as its seated
icon. The icon that sat there goes back to B's row (the ring may grow to
hold it), the seat stays empty, and the dragged icon does not arrive. In
the same way, dropped on one of B's icons, it is taken as a reorder of B:
if B has an entry of the same address, that entry moves.

Correction: In plasma-dock-widget/contents/ui/DockEntry.qml an icon let go
near none of its own panel's icons, and not on its seat, now cancels the
drag instead of dropping it on whatever lies below.
PanelWindow::setPanelDecorationSeat refuses an id that is not among the
entries the panel shows.

Checks: tests/tst_DockEntry.qml:
test_iconLetGoOnAnotherPanelChangesNothing.
tests/PanelWindowCapabilityTest.cpp: decorationSeatTakesAnIcon extended
with ids the panel does not have.

#### While an update is installed, icon changes on the panel are refused without a word

What happened: Nothing happens and nothing is said: the icon goes back or
the choice does not take. docs/INSTALL.md:753 says "Arch Dock is being
updated. Try again when it has finished." is shown when settings cannot be
changed during an update; Icon Properties was given this, the panel itself
was not.

Correction: PanelWindow::panelIconRoom also returns updateRefusal while an
update holds the settings. The applet's explainRefusedDrop
(plasma-dock-widget/contents/ui/main.qml) shows it first, for panels with
shared icons too. setFolderView now also shows the update's refusal, whose
text is in message.

Checks: tests/PanelWindowCapabilityTest.cpp: updateGuardHoldsEveryChange
and aDropThatFitsInPartSaysHowManyFit extended; the applet text expected in
quitRefusedForAProfileLeavesNothingBehind corrected.

#### With Show Previews on, an open folder's icons are all rebuilt up to three times, losing a press or hover

What happened: About 1.5, 3 and 4.5 seconds after every opening the
contents are asked for again and put in place even when nothing changed.
All children are destroyed and made anew: a press begun just before is
lost, the hover and its name go, and in the edge panels' popup all icons
rise into their places again. A file without a thumbnail keeps the pending
count above zero, so this repeats at every opening, not just the first.

Correction: In FolderExpansion.qml and FolderTrack.qml the children are now
made from the list of child ids, which changes only when the ids or their
order change. Each child reads its data from the current entries, so a new
thumbnail changes the icon and the child stays. Another folder still gets
new children and its rise.

Checks: tests/tst_FolderExpansion.qml: test_newPicturesKeepTheChildren, for
the popup and Along the dock (a press survives new pictures, then fewer and
other children).

#### A pinned folder on a network drive that no longer answers stops every panel and Panel Studio

What happened: The backend waits in the file system call until the mount
answers or times out, which for a hard NFS mount can be without end. It has
one thread, so meanwhile no panel gets its entries, clicks are not answered
and Panel Studio does not react. Judged from the source only; not tried
with a real dead mount.

Correction: New class NetworkDrives (src/model/NetworkDrives.h and .cpp)
finds network drives from the text of /proc/self/mountinfo and asks such a
drive in a detached thread, waiting at most one second. One that does not
answer counts as away without another wait until it does; then
answeredAgain raises the panels' revision once. The question now stands
before the file calls in freePanelEntries, holdsOwnApplication and
addOwnEntries. It also guards FolderContentModel (snapshot and
resolveChild) and DockModel (folder check, pinning, desktop files,
launching, opening an address). Panel Studio's preview goes through the
same entries.

Found by the second reader and corrected too: The drive was asked with
statx for STATX_TYPE alone. The question would then not reach the server.

Checks: tests/FolderContentModelTest.cpp: onlyNetworkDrivesAreAsked,
aSilentDriveIsAwayUntilItAnswers, aSilentDriveHoldsUpNoEnd,
aFolderOnASilentDriveIsUnavailable. tests/PanelWindowCapabilityTest.cpp:
iconsOnASilentNetworkDriveKeepTheirPlace. All use a stand-in drive.

### Hiding, displays and presets

#### A bar set to Dodge windows hides for a window KWin keeps out of sight

What happened: The list sent to the bars still contains the hidden window,
because only minimized windows, windows on another virtual desktop and
windows with an invalid frame are left out. The bar hides, or stays hidden,
although nothing visible lies over it, until that application is active
again and its window is moved, or the window is closed. The rest of Arch
Dock treats such a window as covering nothing: the comment in WindowItem.h
says so, WindowModel.cpp's windowHides() skips it, and the 'outOfSight'
cases at tests/PanelWindowCapabilityTest.cpp:8580 test it for free and edge
panels. barHostWindowsJson has no such test.

Correction: PanelWindow::barHostWindowsJson (src/panel/PanelWindowBars.cpp)
now also leaves out windows KWin keeps hidden, as it already did for
minimized windows and those on another virtual desktop. A bar set to Dodge
windows therefore no longer hides for a tool window of a background
application that nobody can see.

Checks: tests/PanelWindowCapabilityTest.cpp, showDesktopUncoversPanels: a
hidden tool window is added to the window list and must not appear in what
the bars are told.

#### With several screens, a dodging bar stays over a window that lies mostly on the neighbouring screen

What happened: The bar stays shown on top of the part of the window that
lies over it. The rule written for Dodge windows
(docs/repairs/OWNER-LIST-PIECE-9.md:228-230) is that a bar hides 'while any
window lies over it'. Each window is counted on one screen only, the one
holding most of its area, and a window counted on another screen is skipped
before the overlap is tested. The frames and the bar's rectangle are in the
same global coordinates, so the overlap test alone would give the right
answer. PanelVisibilityTest::barsDodgeAnyWindowOverThem checks that a
window given another screen's number does not count, but it uses made-up
numbers for a window with the bar's own geometry; it does not cover a
window lying on both screens.

Correction: A new pure function windowsDodgedByBar
(src/PanelVisibility.h/.cpp) counts a window that lies over the bar on the
bar's own screen, also when most of it is on the neighbouring one.
BarHost::evaluateBars (src/bars/BarHost.cpp) uses it only for Dodge
windows. Hide for maximized windows still counts each window on one screen,
and decidePanelVisibility is unchanged.

Checks: tests/PanelVisibilityTest.cpp, barsDodgeAnyWindowOverThem: a window
across the border (mostly on the next screen) makes the bar hide, one
wholly beside the bar does not.

#### A recovery pass can save 'Always visible' over a panel's own Visibility when one Plasma script fails

What happened: The first applyVisibility fails with ownershipVerified still
true. The code then runs its fallback, which sets the panel to no hiding
and saves visibilityMode 'always' and visible true in the panel's settings,
although nobody asked for a change. The panel's own Visibility is lost for
good; later passes read the saved 'always'. If the panel was switched off
and Plasma could not remove it yet, it is also saved as switched on. The
same loss was corrected for changes of the windows (parameter
followingWindows, whose comment at :1851-1857 says such a failure is 'never
saved as Always visible in its place'; CHANGELOG.md:866-868; test
coverPanelKeepsItsSettingWhenPlasmaRefusesAHiding), but the recovery passes
do not set that parameter. It needs a single failed script followed by
answered ones, so it is rare.

Correction: PanelWindow::synchronizeNativePanelVisibility
(src/panel/PanelWindowNativePlacement.cpp) now tells
reconcileNativePanelVisibility when nobody asked for a change, that is when
it was called without a mode and without values to save. A hiding Plasma
does not take in a recovery pass is then only reported; the panel's
Visibility and its on/off switch stay as saved. The comments on
followingWindows in PanelWindow.h and in the function say so.

Checks: tests/PanelWindowCapabilityTest.cpp,
coverPanelKeepsItsSettingWhenPlasmaRefusesAHiding (already listed in
cover-hiding-test): Plasma starts again and refuses the first hiding the
last pass sets; the panel must keep Hide for maximized windows and stay
switched on.

#### Removing the active panel makes "bottom" the active panel even when no such panel exists (after an imported profile was applied)

What happened: The active panel becomes "bottom", which has no record. An
open Panel Studio, which since round 7 goes on to the active panel when its
panel is removed, loads "bottom" and shows "Panel settings could not be
loaded (panel-not-found)", although other panels exist. After an Arch Dock
restart the active panel is still the missing "bottom": load() rejects the
saved id only by keeping the default, which is also "bottom". A Studio
opened on the new-panel page or the Updates page then also starts on the
missing panel. It lasts until the user opens Configure on an existing
panel. The correction studio-states-1 of the seventh round is incomplete
here; its test aRemovedPanelLeavesStudio always has the built-in "bottom"
record.

Correction: PanelRegistry has a new private helper fallbackActivePanelId:
Bottom if it is there, else the first panel shown, else the first there is.
discardFreePanelCreation, removeDetachedFreePanel and removePanel use it
when the active panel goes, and load() uses it when the saved active panel
is no longer there. Panel Studio therefore goes on to a panel that exists.

Checks: tests/PanelRegistryTest.cpp, new function
theActivePanelIsOneThatIsThere: a panel set without the built-in panels,
then a detached free panel, a given-up new free panel and a bar removed,
each also read back after a restart. The existing tests that expect Bottom
are unchanged.

#### A preset trial can be neither kept nor cancelled at once when another screen is plugged in or out and the trial panel's screen number changes

What happened: The panel's stored record is changed in the middle of the
trial (new screen number, new settings revision), while the trial can only
be changed, kept or taken back on the record it began with. Changing a
setting fails with "preview-revision-conflict". Apply is refused, and its
roll back fails with the same error, so the trial ends as BLOCKED and the
chosen preset is lost. The first Cancel fails and leaves BLOCKED too; only
a second Cancel (recovery) puts the panel back. For an icon preset the roll
back works, but Apply is refused all the same. handleScreensChanged ends a
trial only when the trial panel's own screen is gone.

Correction: PanelWindow::handleScreensChanged
(src/panel/PanelWindowScreens.cpp) remembers the stored settings of the
panel on trial before synchronizeScreenAssignments. If that step changed
them, it ends the trial with the existing endPresetTrialOf, which cancels
and, where the cancel stops, recovers from the panel's present settings on
its new screen number. This covers free panels, edge panels, bars, icon
presets and the 3D edit on the desktop. A trial on a new panel has no
stored settings and is not affected.

Found by the second reader and corrected too: The new check ends a trial on
any change of the panel's stored settings, not only on a new screen number.
A new bar or a new Plasma panel made by createBar or createNativePanel has
no screen name (screenId) stored until the next screen change or start.
synchronizeScreenAssignments fills it in, and that alone ended the trial.

Checks: tests/PanelWindowCapabilityTest.cpp, two new functions.
aTrialEndsWhenItsScreenGetsAnotherNumber (two-screens-test) tries a panel
and an icon preset on a bar; the trial goes on while the number stays, ends
when it changes, and a later one can be applied.
anEdgePanelsTrialEndsWhenItsScreenGetsAnotherNumber
(switched-off-panel-test, private bus) checks that a Plasma-held panel is
put back in Plasma. Both are listed in CMakeLists.txt, the second also in
the private-bus list in init().

### The drawn scene and the Profiles page

#### Profiles page: after a new panel name is typed, the first click on Edit, Remove or Hide in the panel list is lost

What happened: The press saves the new name, but the clicked button does
nothing: the panel's editor does not open and the question about removing
does not appear. The user has to click a second time. The other buttons of
the page (Apply Profile, Save Current to Profile and so on) are outside the
list and are not affected.

Correction: In qml/runtime/ProfilePage.qml the list "Panels in this
profile" now uses the number of panels as its Repeater model. Each row
reads its panel from selectedPanels[index]. When the list is read again
after a rename, the rows and the pressed button stay alive, so the same
click also opens the editor or asks about removing. Every name box is set
to the saved name again whenever its row's panel is read anew.
dropTypedText() works as before.

Checks: tests/tst_ProfilePage.qml: new
test_aClickThatLeavesATypedNameCounts. Its stand-in service changes its
list on a rename. It checks one click on Edit in the same row and in
another row, dropTypedText after a rename, and a switch to another profile.

#### A 3D panel keeps the room and the blur passes of the tile glow when no tile is shown

What happened: No tile and no tile light is drawn, but the scene still
counts as glowing. If nothing else glows, the view uses glowEnvironment
with its blur passes on every drawn frame instead of plainEnvironment, and
is enlarged by the halo's room (12 * 2^(1+4*0.75) = 192 px at the default
reach, before the 32 px steps, on each side). The extra work and texture
memory stay until the glow is set to 0, and the setting that would do that
is hidden. The flat drawing does ask whether a tile is shown.

Correction: qml/ArchDock/Rendering/optional3d/PanelScene3D.qml has a new
property tilesShown, true when at least one entry's meshVisualItem has
tileRenderingEnabled. tileGlowAmount is 0 while no tile is shown. The blur
environment, the glow's reach, the room round the view and the glow shells
all follow from it. The saved setting is not touched, and the glow comes
back at once with the tiles.

Checks: tests/RendererCapabilityTest.cpp,
tileBubblesPlacementAndOrbitRenderUnderRhi extended: with Icon Tiles > Glow
on, tiles off gives bloomWanted false, glowRoom 0 and a smaller margin;
tiles on again gives the same room and the shell back. The case of one icon
with its own tile on a decoration is not tested.

#### Clicks and folder openings use old places for all icons once one icon is behind the camera

What happened: The projection of all icons is thrown away because of the
one that cannot be projected. The visible icons keep the rectangles they
had before the change, or, if the panel starts in this state, their flat
layout rectangles. The rectangles that the scene uses for input and folder
openings then do not match the drawn icons. projectionStale also stays
true, so the whole projection is tried again on every drawn frame.

Correction: In PanelScene3D.qml updateProjection() gives an icon that
reaches behind the camera a stand-in rectangle without size, far away, and
goes on with the others. It returns false only while the scene or an icon
is not ready. folderKeepOut() leaves the stand-ins out, so the panel's
measured box does not grow. seenTrackFactor() measures on the first icon
that is before the camera. In PanelScene.qml a new helper
entryBehindCamera() is used by four functions: popup anchors take the
icon's place in the panel's own layout, folderObstacles() skips such icons,
and folderTrackSamples() and folderPlane() give nothing for a folder behind
the camera.

Checks: tests/RendererCapabilityTest.cpp: new
iconsBehindTheCameraLeaveTheOthersTheirPlaces (60 degree tilt, Scale 8, the
first icon once before and once behind the camera). It checks the places of
the drawn icons, folderKeepOut, popup anchors and seenTrackFactor.

# The ninth reading

The eighth round of corrections was read once more on its own, in two
halves (the program and what is drawn), and the corrections of the last
rounds together where two or more of them changed the same functions. 4
findings came in and all were real: one of medium weight, three small ones,
all in the eighth round. The corrections of the different rounds fit
together. All 4 are corrected.

#### A network drive that answers, but later than it is waited for, made the panels redraw without end

What happened: The drive was waited for one second, counted as away, and
answered a little later. That answer was thrown away and the panels were
told to draw again, which asked the drive anew and waited again. As long as
every answer took more than a second, its icons never appeared and Arch
Dock was held up most of the time.

Correction: After a late answer the drive is asked once more in the same
thread. One that only had to wake up is quick then: its answer is kept
(`NetworkDrives::cameBack`) and the panels draw once more, with the icons.
One that is slow each time stays away and causes no drawing, as the panels
would wait that long for every file on it (docs/KNOWN_LIMITATIONS.md).

Checks: tests/FolderContentModelTest.cpp, aSilentDriveIsAwayUntilItAnswers
(after the late answer the drive can be used without another question) and
aSlowDriveIsBackOnceItIsQuick.

#### An automounted network folder out of reach started a new mount about every 15 seconds

What happened: Asking an automount point makes the system try to mount the
drive. A drive that says no was asked again every 15 seconds for as long as
Arch Dock ran, for example on a laptop away from home.

Correction: The pause doubles after each no, from 15 seconds up to 5
minutes. After a long absence the icons can therefore take up to five
minutes to come back (docs/KNOWN_LIMITATIONS.md).

Checks: tests/FolderContentModelTest.cpp, aDriveThatSaysNoIsAskedLessOften.

#### An item dropped on the launcher seat of a panel that shows open applications only was pinned unseen

What happened: The item was added first and only then refused by the seat,
as such a panel does not show it. On an edge panel or bar it then appeared
on the other panels, which share their launchers. An application that was
open was refused too on a free panel.

Correction: `PanelWindow::seatPanelUrl` adds nothing on such a panel. An
open application is seated by the id the panel shows it by; anything else
is refused with nothing changed, and the panel says that it shows open
applications only.

Checks: tests/PanelWindowCapabilityTest.cpp, decorationSeatTakesAnIcon: a
folder and then an open application, each on a free and on an edge panel of
open applications; aDropThatFitsInPartSaysHowManyFit for the words.

#### A name of two lines could run into the line "Showing the first 48 items."

What happened: The line's place beside an opened folder was measured with
the names shown first. After the wheel was turned, a longer name could
stand where a short one had been and reach into the line.

Correction: `FolderTrack.drawnBounds` counts the tallest name of the folder
for every place. The window's size follows from the same measure.

Checks: tests/tst_FolderExpansion.qml,
test_theRoomHoldsTheNamesTheWheelBrings.

These four corrections were then read once more by two readers. The first
form of the first one still used a slow drive for a minute without asking,
and the seat gave "This panel is full" as the reason on some panels; both
are corrected as described above. One test did not show the fault it was
written for and one had no room for a slow computer; both were rewritten,
and the first was seen to fail on the old code.

# Seen in the pictures

The shapes the rounds before had changed were drawn once more next to the
released version, and every flat shape in every look. Four faults showed
there which reading had not brought up, all of them in the released version
too. The same shapes as 3D panels were clean; a fifth, small fault showed
in the program's messages.

#### A Spiral panel's band was a row of straight pieces with small teeth

What happened: A Spiral's line had 72 points however often it went round,
so with 16 icons each piece turned by 15 degrees and the band looked cut
from straight strips. Its texture was laid piece by piece with an overlap
that grew with the length of the line, up to 10 px on a long Spiral; the
corners of those pieces stood out past the bend. Growing with its icons
made a long Spiral's pieces longer still.

Correction: `LayoutEngine.surface` gives a Spiral as many points as a ring
has for the same turn. The pieces of the texture overlap only as far as the
bend between them needs (`PanelProcedural2D.paintWrappedMaterial`).

Checks: tests/tst_DockGeometry.qml, test_aSpiralsLineIsAsFineAsARings;
tests/tst_PanelScene.qml, test_aSpiralsTextureStaysInsideItsLine. Both fail
on the old code.

#### Corners and open ends of a flat look were plain spots

What happened: On Square, Triangle, Hexagon, Star and Grid panels, and at
the two ends of an Arc, Fan, Radial or curve, the look's texture stopped
where the straight piece did. The round of the corner showed the look's
plain colour: bright dots on Crystal, grey patches on Pedestal.

Correction: The texture is cut along the middle of a corner on its inner
side, as a picture frame is, and turns with the line on its outer side, in
steps as fine as a ring's. At an open end it runs straight on into the
round.

Checks: tests/tst_PanelScene.qml, test_theTextureGoesRoundCornersAndEnds,
which fails on the old code.

#### The light on a Magma or River panel looked like a row of beads

What happened: The light was drawn in short strokes with round ends which
lie over each other. Where two of them did, the light was twice as strong,
so every round end showed.

Correction: `PanelProcedural2D.paintFlowingLight` works out how strong the
light is along and across the line and draws it in passes, the widest
first, each in place of what it covers. Its colour and strength are as
before. Drawing it costs more: 5.5 instead of 2.5 percent of one processor
core for a magma ring 400 px wide while its light moves.

Checks: tests/tst_PanelScene.qml, test_lightRunsSmoothlyAlongAFlatLook
(magma, river), which fails on the old code.

#### An Aurora on a curve had fine stripes across it

What happened: Its texture is clear in places. The pieces it is laid in
overlap a little, and showed twice as strong there.

Correction: A piece takes the place of what it overlaps, and the dark sky
is drawn behind them afterwards. Lightning is drawn the same way.

Checks: tests/tst_PanelScene.qml, test_lightRunsSmoothlyAlongAFlatLook
(aurora), which fails on the old code.

#### A 3D Möbius panel changed to another shape wrote an error for every icon

What happened: The strip's body was gone a moment before its icons stopped
reckoning which side of it they ride on. Each wrote an error into the log.
Nothing was seen of it: the icons took their places on the new shape at
once.

Correction: `PanelScene3D.qml`, depthPush: without a body the icons are
placed as on any other panel.

Checks: tests/RendererCapabilityTest.cpp,
aMobiusStripChangesItsShapeQuietly (on the graphics card), which fails on
the old code.

#### Spacing was shown on Star and Spiral panels, where it does nothing

What happened: Since the third reading Spacing no longer changes the size
of the icons, which was a fault. On a Star or a Spiral that size had been
its only effect: the shape itself places the icons. Panel Studio still
showed the slider. The check of every setting in Panel Studio on a full
test machine brought it up.

Correction: `PanelWindow::panelSettingsEditorFields` names Spacing as
drawing nothing there, so it is hidden, except on a Star wearing a blade
whose hilt the icons stand clear of.

Checks: tests/PanelWindowCapabilityTest.cpp,
spacingIsHiddenWhereItMovesNothing, which fails on the old code;
studio-truth-matrix-smoke.

# The tenth reading

What the ninth round and the pictures had changed was read once more by two
readers, and a third checked what they found in the source. 5 findings came
in and all were real, each of them rare: three about network drives that no
longer answer, two about corners and tight curves in the new drawing. Their
corrections were read again in the same way before they were kept; what
that brought up is part of the entries below. All are corrected.

#### A network drive without an answer, mounted inside an opened folder, still stopped the panels

What happened: Arch Dock asked whether the opened folder's own drive
answers. A drive mounted at one of the folder's entries was not asked
about; reading that entry's size, date or type then waited for its server,
and every panel with it.

Correction: `FolderContentModel` asks for each entry before it reads
anything of it (`NetworkDrives::entry`), and for all drives in the folder
at once, so several without an answer take no longer than one. One whose
drive does not answer is listed as a folder that cannot be opened, among
the others; while the folder is open its contents are asked for again for
15 seconds, as a drive may only be waking up. An automount point is neither
asked, as asking starts its mount, nor looked at, as that waits for a mount
under way: it is listed as a folder and asked when it is opened.

Checks: tests/FolderContentModelTest.cpp,
silentDrivesInsideAFolderAreEntriesOfIt and
anAutomountedFolderIsReadAsMounted.

#### A drive taken off by force and mounted again at the same place stayed away

What happened: The first question can wait for the old mount for good. Arch
Dock went on waiting for that answer, though the drive mounted there
meanwhile was a new one that worked.

Correction: `NetworkDrives` keeps the mount's number from the system's
table. With another number the drive is asked anew, and the panels are told
when it answers.

Checks: tests/FolderContentModelTest.cpp, aDriveMountedAnewIsAskedAgain.

#### One mount that holds the shares of many servers answered for all of them

What happened: An automounter's folder of all servers (/net) and the folder
in which GNOME's programs show what they have open are one mount each, and
always answer. A share in them whose server was gone was therefore taken
for one that answers.

Correction: There the share's own folder is asked about, each by itself.

Checks: tests/FolderContentModelTest.cpp, eachShareAnswersForItself.

#### At some sizes one corner of a flat shape was not cut like the others

What happened: The texture runs from the start to half the way round and
back. On a Square, Hexagon, Octagon, Star or Grid that half falls on a
corner. Rounding in the sum could put it a hair before or after, and that
one corner was then laid as a straight end.

Correction: `PanelProcedural2D.paintWrappedMaterial` compares with a small
allowance.

Checks: tests/tst_PanelScene.qml, test_theTextureGoesRoundTheCornerHalfway.

#### A tight curve left thin wedges between the pieces of its texture

What happened: The overlap of two pieces was held to two points of the
texture, which on a short, sharply bent line (a Horizontal curve with two
or three icons, a small Ellipse) is less than the bend between them opens
on its outer side.

Correction: The overlap is as wide as the bend needs, and as much of the
picture is kept free at its two ends, so the overlap is whole there too. On
a small ring with large icons those two places had kept a gap.

Checks: tests/tst_PanelScene.qml, test_aTightCurveHasNoGapsInItsTexture (a
curve and a small ring).

# The last look: opened folders and network drives

The corrections of the tenth reading were read again: nothing in the
drawing, two small points about network drives. The owner then asked whether
opened folders had been looked at as the panels had been. They had been read
but not measured: every layout was now laid out with 17 named items, flat and
at two tilts, with icons of 48 to 96 pixels, with and without stands, and the
parts really drawn were compared with each other.

### Folder openings

#### The two circles of a Ring opening covered each other

What happened: The room between the circles was a cell's room along the
path, though the items of the two circles can also stand above each other.
On a 3D panel's plane the cells were made smaller with their distance, but
the names under them keep their size and the icons kept theirs too. On a
panel tilted by about 45 degrees icons covered each other by up to 39 pixels
and names by up to 34; flat, 96 pixel icons were covered by names by 15. In
0.1.1-56 as well.

Correction: `folderCircleGap` gives the circles the distance two cells need
in every direction. On a plane the ring is sized by the items as drawn, at
the place where it ends up, and grows until none covers another
(`childrenApart`, `grow`). Behind the middle the second circle's names stand
above their icons, out of the first circle's way (`ringNameAbove`). The
first version of this took up to two seconds to find a place on steeply
tilted panels with large icons: a direction is now given up as soon as the
ring cannot fit there. That takes less work than in 0.1.1-56 up to about 45
degrees of tilt and more on steeper ones, mostly well under a fifth of a
second and with 96 pixel icons up to about 0.4. Where a
flat panel's screen is short, the second circle comes nearer again as far as
the items allow (`nearerCircle`).

Checks: tests/tst_FolderExpansion.qml,
test_openedChildrenKeepClearOfEachOther (40 cases),
test_aRingWithoutRoomIsGivenUpSoon and
test_aFlatRingsSecondCircleComesNearer, and tests/tst_DockGeometry.qml,
test_edgeRingKeepsToItsPopupsRoom.

#### Names on the Möbius band ran over icons

What happened: The band was as long as its items need in a straight line;
round the ends of its loops, and where the plane is seen flat, they stand
closer.

Correction: It grows on the plane until the items as drawn keep clear, and
holds as many as then fit.

Checks: the same test, its mobius cases.

#### On a steeply tilted panel the names of a Grid covered each other

What happened: The rows and columns were spaced by the size the items are
drawn at, but names keep their size: far away on a steep plane one ran into
the next, by up to 20 pixels.

Correction: The grid widens until the items as drawn keep clear.

Checks: the same test, its steep grid cases.

#### A click on a name closed the folder or opened the item beside it

What happened: On a tilted panel the names on the far side stand above their
icons, and all far names are wider than their icons' room, which gets smaller
with the distance. Only that room answered the pointer: a click on a name
above its icon, or on the first or last letters of a far one, closed the
folder. The room beside an icon could also lie over the end of a neighbour's
name and took the click meant for that, in flat rings and in edge panels'
rings too.

Correction: An item answers on its icon, its stand and the whole of its name,
and in the empty room beside the icon only where no other item stands
(`onFolderChild`, `childHeldAt`).

Checks: tests/tst_FolderExpansion.qml, test_everyPartOfAChildIsPressed and
test_aPopupsNamesAreTheirChildrens.

#### Far names could stand past the screen's edge or over the panel's icons

What happened: Whether an opening on a tilted panel fits the screen and keeps
off the panel was judged by rooms that get smaller with the distance. The
names keep their size: with a panel tilted by 65 degrees or more near the
edge a long name lost its first letters, and one could lie over an icon of
the panel by up to 8 pixels.

Correction: The names count at the size they are drawn (`cell`); they may
only reach into the margin kept at the screen's edge.

Checks: tests/tst_FolderExpansion.qml, test_farNamesStayOnTheScreen.

#### A folder at the screen's edge opened sideways or with fewer items

What happened: The folder's own icon counted as part of what has to fit. With
a panel at the very edge nothing ever fitted, and the way that left the
screen least was taken though others fitted whole.

Correction: Only what opens has to fit.

Checks: tests/tst_FolderExpansion.qml,
test_aFolderAtTheScreensEdgeOpensAsAnyOther.

#### With another panel about, an opening whose items covered each other was kept

What happened: With other free panels near, a Möbius or Ring opening is worked
out on both sides of the dock and the better one is taken. Where one side has
no way to hold the items apart, the least bad way is used, and it was said to
fit: the other side, with room for them, was then not looked at. About one in
3,000 such places; not in 0.1.1-56.

Correction: Such a way says that it does not fit (`folderShapePlanned`).

Checks: tests/tst_FolderExpansion.qml,
test_aBandWhoseChildrenCoverEachOtherDoesNotFit.

#### Along the dock, names ran over the next icon with large icons

What happened: The spacing allowed for a name beside a name. Beside a round
dock a name comes to stand beside the next icon; with 64 pixel icons it
covered it by up to 21 pixels, with 96 by 34. The spacing of a folder opened
before was kept, too.

Correction: The spacing starts anew for each folder and widens in small
steps, only while two items cover each other.

Checks: tests/tst_FolderExpansion.qml,
test_alongTheDockNamesKeepOffTheIcons.

#### Items at the far side of a tilted opening were drawn full size

What happened: The item's cell got smaller with its distance, the icon, tile
and stand in it did not: they are drawn at the panel's icon size.

Correction: They are drawn at that size and made smaller as a whole, about
the middle of the icon.

Checks: tests/tst_FolderExpansion.qml,
test_trackWordsAreTheDesktopsAndClearTheirIcons.

#### Tiles touched at the corners in an edge panel's Fan without names

What happened: On a curve two square tiles turn their corners to each other.
The spacing without names allowed 6 pixels between them whatever their size.

Correction: Above 48 pixels the spacing grows with the icon
(`folderCurvePitch`), for edge panels as for free ones.

Checks: tests/tst_DockGeometry.qml,
test_folderContentsFollowAnExactHalfCircle.

### Network drives

#### A silent drive taken off its automount folder left the folder closed

What happened: `NetworkDrives::entry` told an automount folder by the last
answer known for it. After a drive without an answer was taken off, that
was still the drive's, and the folder could not be opened to mount it anew.

Correction: The answer counts only for the mount it was given for.

Checks: tests/FolderContentModelTest.cpp,
aDriveTakenOffItsAutomountPointCanBeOpened.

#### Silent shares in GNOME's folder were waited for one after another

What happened: `askInside` asked the drives mounted in a folder together,
but not the shares inside one mount that holds many.

Correction: It asks those together as well, by their names alone.

Checks: tests/FolderContentModelTest.cpp,
silentSharesOfOneMountAreWaitedForTogether.

# Seen and left as they are

Small points the readings brought up which were not changed, because they
are rare, come from Plasma or Qt, or cost more than they give. What a user
is likely to meet is in `docs/KNOWN_LIMITATIONS.md`.

- Looks: a flat glowing look's halo is cut very faintly at its panel's box;
full Star and Triangle panels, an Ellipse with two or three icons at its
least radius and a Spiral's tile corners may touch; the decorations that
start on the right of a 3D ring keep doing so; candle flames stay orange
under white light; 3D stands in the panel's look use that look's plain
picture; a third-party icon style with a fixed tile shows no glow on River.
- Panels: a panel created while Plasma does not answer for minutes may be
made late; a free panel is looked for every 15 seconds while Plasma hangs;
a panel's hand-set size is lost in rare cases when it is changed from
outside at the same moment. A free panel moved by a profile or a preview
within a split second of a move before it may be taken for one moved by
hand: it then keeps its distance from the panels beside it, and the place it
stands at is saved. A change asked for from outside that Plasma refuses at
that same moment is reported as not put back.
- Icons and files: a link that leads into a drive without an answer, and
pictures chosen for a panel or an icon that lie on such a drive, are still
looked up while the panels wait. An application whose own menu entry was
hidden cannot be started from a pin that was made by name. On a computer
without an icon cache (`gtk-update-icon-cache`, which GTK programs bring with
them) Qt searches for every icon file by file and Panel Studio opens many
seconds later.
- Panel Studio and profiles: some messages show a short internal name;
Reset in the tile options keeps the tile's form; two profiles may have the
same name; the list of widgets can name one that was removed during a trial
until the trial ends.
- Tests: the message `Cannot set FocusScope` in a test's log is harmless.

A network drive that really stops answering was not tried: the tests stand
in for one.
