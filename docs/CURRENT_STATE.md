# Arch Dock current state

## Release 0.1.1-61 — 29 December 2026

Everything below marked "after 0.1.1-60" is in it. The code was read for bugs in
twenty-five rounds before it; the last found nothing. Its tests ran on the
owner's PC at the tagged commit (9d7a8ab) and on three slower machines that draw
in software. All passed but two, both by the test and put right since: one drew
an icon's menu inside a window too low for the rows of the style Panel Studio
brings along, one looked at a button before it was drawn, with an icon that is
not there without an icon theme. Updated from 0.1.1-60 on a private desktop and
started twice, every panel stood where it had stood. Tag v0.1.1-61, signed with
arch-dock-update-1, latest and immutable on GitHub; checks in the audit folder's
`evidence/PACKAGE-61/`.

## The icons' size in their places — 2026-12-28 (after 0.1.1-60)

- **"Icon size in its place"** (Icons > Appearance, `iconLogoSize`, 25–120 %) makes
  the icons larger or smaller while the panel stays as it is. It was "Logo size"
  (55–100 %), whose name and place told nobody so. It stands right after "Size",
  and both say what they do: `iconSize` is the room each icon has.
- **As it comes nothing changes**: 95 % of a tile's inside, or of what one would
  hold, 42 px of a size of 52. 120 % fills the whole room, never more
  (`IconStyleResolver.resolve`). In 3D the glass bubble widens with an icon over
  100 % (`PanelScene3D.bubbleFit`).

## Bug scan before 0.1.1-61 — 2026-12-28

The changes since 0.1.1-60 and the parts earlier scans had read least were read
for bugs, each finding traced a second time. Round one, corrected:

- **A click puts the list of windows away**, before it opens or after, until the
  pointer leaves the icon (`DockEntry.tipsPressedAway`). As a tooltip it no
  longer went by itself when the window came up.
- **A list opened from the menu stays the keyboard's** when the pointer comes to
  rest on its icon (`showWindowPreview`).
- **The list's scroll bar stands beside its tiles** at the left and right edges
  (`WindowPreviewPopup.barWidth`); it lay over their Close buttons.
- **With all animations off** an icon animation that ran for as long as the panel
  is there leaves no steady glow on every icon (`AnimationProfileRuntime.compose`),
  a mark that was pulsing is whole at once (`RunningIndicator.pulse`), and a saved
  profile's panel stands still in Panel Studio too (`desktopDrawnGlobals`).
- **Laser Gate's body colour colours nothing on a 3D panel**, its stands neither;
  Panel Studio offers it on flat panels only (`PanelScene.decorationChoices`).

Round two and three, corrected:

- **A widget that asks to be hidden takes no room on a bar**
  (`Plasmoid.status`, `asksToHide`), as on Plasma's panels: the Global Menu left
  a dead button on its own bubble beside every window without a menu. While the
  bar is edited it is seen. See round four for its place in the row.
- **A free panel's window list leaves its icon free** where the screen ends too
  soon for it: it opens on the icon's other side (`WindowPreviewHost.roomOnlyBehind`).
- **A cancelled preset trial that had moved a panel to another edge** leaves it
  no longer out of the edge's planning (`planEdgesAgain`).
- **With all animations off** the looks' samples of a saved profile stand still
  (`ThemeSampleCard`).
- **The Update button says what is wrong** when Arch Dock's data folder holds more
  than a copy of the settings may (512 MiB, 4096 files); it asked for free space.

Round four, corrected:

- **A hidden widget keeps its place on a bar.** It stays in the row, 0 long, with
  the free room before it (`rowRoom`, `leastRoom`, `seenGaps`): only its own length
  comes and goes at a window switch, and the bar's depth stays. What is seen is
  planned as if it were not there, and it is then put back between the same two
  (`planMove`, `withPieces`), so nothing moved meanwhile takes its room.
- **A window that gives nothing but its class** joins the application whose file
  is called the same (`DockModel::desktopFileNamedByWindow`), after the files that
  name the class themselves.
- **An application hidden in the menus** by a copy with `Hidden=true` keeps its
  name, icon and start in the dock: `desktopFilePath` passes over such a copy
  where an installed file is behind it.
- **With all animations off** Panel Studio still offers the stands' Animation while
  it is Glow, which stays lit, and no longer the 3D panel's Motion or a hologram's
  flicker, float and turning.
- **"Add panel…"** shows the new panel, not the preset that was being looked at.

Round five, corrected:

- **A hidden widget that comes first on a bar with a hilt or a deep end** pushed
  the others along, and each later move added to it (`rowRoom` gives it no fixed
  room now, and counts that of the next from the last one seen). It comes back
  where it was when the one before it went elsewhere (`planMove`, `freeRoom`), and
  one let go in a bar that is full keeps its side of it (`spansBefore`: Qt's sort
  does not keep the order of equals).
- **Quick scrolling in an opened folder** counts every notch, and a touchpad's
  travel is followed at once (`ScrollInput.verticalFrom`, `FolderExpansion`): each
  event started again from where the glide had got to.
- **A decoration on a turning flat ring** is not drawn anew while it turns, where
  an icon stands just between two half pixels (`decorationIconCentres`).
- **A whole copy with `Hidden=true`** is passed over too where a pin or a window's
  class leads to it by its own path.

Round six, corrected:

- **A panel with four or more groups of icons** drew them in another order than
  Panel Studio's list, four as 3, 2, 0, 1 (`LayoutEngine.segmentGeometry`): where
  a bar gives no places all counted as equal, and Qt's sort moves equals about.
- **A widget moved in front of a hidden one that comes first** was placed as if
  that one had no fixed room before it (a hilt, a look's end), so it could end
  up behind it, or the hidden one came back elsewhere (`planMove`).
- **The bell's number after the PC's clock was set back** left out what came
  until the old time was reached again (round seven made it right).
- INSTALL.md and KNOWN_LIMITATIONS.md no longer name what is gone: the stack
  opening, a panel's "Missing" note with its own buttons, the old bounds of
  scale and pitch, and "reduced motion", which is **Turn off all animations** now.

Round seven, corrected:

- **An application on a free or Empty panel** stays there when its file goes to
  another applications folder under the same name (a copy the menu editor made is
  taken back, a Flatpak instead of a package), and is shown and started from the
  installed file when its own copy is hidden, as the shared pins are
  (`DockModel::withUsersCopy`, `shownFile`).
- **The bell** tells read notifications from new ones by marking them, not by
  the clock, which may be set back: read ones had come back as unread.
- KNOWN_LIMITATIONS.md and INSTALL.md say that a lost free panel is put back once
  for each start of Plasma.

Round eight, corrected:

- **Unread counts and progress** (`OverlayModel`) no longer go after five minutes:
  a program tells its number only when that changes. They go with the program,
  and of two that tell of one application the last counts.
- **An opened folder covered its own panel**: on large rings a fan lay over icons,
  and in 3D fans, rings and Möbius strips lay over the panel. They are planned
  clear of both, nearest first (`LayoutEngine.arcClearance`, `clearOutFrom`),
  three to five times faster. Where a large 3D panel leaves no such place on the
  screen they keep clear of the icons alone, as before.
- **A free panel dragged while Panel Studio shows a change** stays where it was let
  go when the setting is put back by hand (`showStudioDraft`); it went back.
- **An application taken off the PC** leaves the panels that hold it also when a
  hidden copy of its file is left (`DockModel::withUsersCopy`, `shownFileThere`).
- **Pictures whose names hold `%` or `:`** were refused at import, or lost by an
  exported profile (`ThemePackage::pictureAssetName`); a panel's packed
  `.svgz` is refused by its own name, with what to do.
- **Limits that the program's own files could pass**: the journal of a preset trial
  (64 KiB; 4 MiB now, and what it cannot hold leaves nothing blocked), and a
  widget's long text in a profile (16 KiB; 1 MiB now).
- **Drawn in software**, without shaders, an item with a glow, a hologram, a mask
  or a tint was not drawn at all, nor a flat panel's 3D icon. Each is drawn
  without its effect (`shaded`).
- **A modelled 3D icon** took a new picture of itself at each hover, and its
  hologram was weaker on a scaled screen (`IconSolidView.finerPixels`).
- **The letters and signs on a bar** follow the look's lightness when the panel's
  opacity changes (`surfaceToneKey`).
- The size of a widened blade's buttons, which round seven had changed, is what it
  was: the owner wants them as large as the blade.

Round nine, corrected:

- **A ring or Möbius strip of a flat round panel** opened over the clicked folder's
  own icon where that was not the outermost, and children smaller than the panel's
  icons over those (`FolderTrackHost.openFolder`: the clicked icon is an obstacle,
  each as large as the panel's icons are).
- **A fan on a large round 3D panel** opened slowly since round eight: a way with
  fewer children stops where the same way with more has given the answer
  (`LayoutEngine.folderShapePlanned`, `triedFrom`).
- **What a program told that ended at once** (a script calling `gdbus`) stayed for
  ever since round eight, and 128 of them shut out every other: the bus is asked
  whether a new program still runs, and otherwise its values go after five minutes
  (`OverlayModel.keepForAWhile`).
- **A free panel dragged during a draft that was put back by hand**, then given an X
  or Y in the next draft within 0.4 s: Cancel kept and saved that place
  (`StudioDraftHost.staysWhereMoved`).
- **`arch-dock --toggle-auto-hide`** acts on the panel edited last, or the first one
  on an edge, instead of the bottom one even where that is off
  (`PanelWindow::toggleAutoHide`).
- **Panel Studio's 3D preview and theme cards** are lit as the desktop is
  (`SettingsEditorModel.panelLights`); an edge panel's were a fifth brighter.
- **The colour dialog** opens on the colour a decoration has by design
  (`openColorEditor`), not on a dark blue.
- **The white ring of the 3D handles** faces the viewer from every angle; it lay
  across the panel's own Z, a line seen from the side.

Left as it is: a flat free panel's band is narrower than its icons, so that a
straight row of a single icon shows the icon alone.

Round ten, corrected:

- **A folder opened beside a large 3D panel**: its fan could lie over the panel's
  icons (`LayoutEngine.folderShape` now gives up the platform first and the icons
  last), and an opening on the panel's own plane could run off the screen; the flat
  shape is taken there (`cutOff`, `FolderTrackHost.nearerShape`).
- **Along the dock** children larger than the panel's icons lay on the clicked
  folder; they stand as much further out.
- **The words of an empty folder** were cut off beside a panel at the screen's edge
  (`FolderTrackHost.emptyNoticePlace`).
- **Looks cut into a piece for each icon** lost the pieces under icons of 24 px or
  less on a widened body: the gap was as wide as the icons' distance. It leaves
  more than half of each piece standing (`ContourFrames.runsOf`). Bolts and lines
  of a piece shorter than its shaped ends hung beside it (`overShortPiece`); they
  keep to it, or are left out where it cannot hold them.
- **A script that tells its progress with one call each** lost the bar after five
  minutes: that a bar shows was dropped on its own while its progress still came.
  All that such programs told of an application goes together, counted from the last
  (`OverlayModel::expire`).
- **An application's own picture on a drive mounted later** is shown when the drive
  comes (`localDrivesChanged`). A panel's own picture is copied when it is chosen.
- **Arch Dock did not start** where its data folder, or one above it, is a link to
  another place. That matters only while an interrupted restore waits to be put
  back (`ConfigurationBackup::recover`).

Left as it is: a Möbius strip opened on a 3D panel lies flat on its plane, as the
approved pictures show it.

Round eleven, corrected:

- **Along the dock** no child stands off the screen. At the screen's edge the part
  of the curve that is on it holds the children, the rest scroll in
  (`FolderTrackHost.partOf`); where no part holds three the folder opens as a fan
  (`openedLayout`). On a 3D panel, points of the curve off the screen no longer
  push the ones on it away from the dock.
- **A ring or Möbius strip in a corner of the screen** was cut off: the ways
  between a side and the way back are tried too, and the place nearest to the
  folder is taken (`folderShapePlanned`).
- **A folder of an edge panel or bar** was cut off at its popup's edge while its
  motion swung past its place. The popup has room for the swing
  (`FolderExpansionHost.roomForTheSwing`), and where the screen has none the
  contents swing less (`FolderExpansion.swingShare`). A press in that room closes
  the folder.
- **The arrow keys in an opened folder** go the way they point, in a grid up and
  down by a row (`LayoutEngine.folderKeyTarget`).
- **Ring size: Same as panel**, kept from a round layout, made a huge ring on a
  straight row in 3D; it is small there.
- **A locked screen covers every panel**: animations stop as they do under a
  window over the whole screen (`sessionLockedChanged`).
- **A Plasma that does not answer** held Arch Dock up for up to 25 seconds at every
  change of the windows, with a panel set to Hide for maximized windows. The answer
  is waited for two seconds and asked for again five seconds later.
- **Arch Dock's profiles** were refused where the data folder is a link to another
  place, with nothing waiting to be put back (`ProfileApplyTransaction::readJournal`).

Left as it is: a 3D icon's kept model files are not cleaned up; they are small and
used again.

Round twelve, corrected:

- **Screens shown larger than 100 %**: a canvas hands out its pixels as the
  screen's own, more than its size says. A theme drawn as a skin or a baked
  platform fell back to the plain look (`AlphaHitMask.qml`), a panelpaper's relief
  was the enlarged corner of its picture, and a moving stand was drawn too large and
  cut off from its second turn on (`IconScene.qml`). Between a panelpaper's repeats
  a thin line of the panel's colour showed; they are laid in whole pixels of the
  screen (`PanelProcedural2D.paintPicture`).
- **Flat stands in Metallic, Plate and the glass looks** showed four quarters: the
  corners of a texture that does not meet itself lay on the stand's middle. The
  texture's middle lies there now, as on a 3D stand (`fillTexture`).
- **A data folder that is a link** is followed wherever Arch Dock checks that a file
  lies inside it: profiles, presets, backups and kept pictures
  (`src/persistence/FollowedPath.h`).
- **Damaged artwork** chosen as a theme was put on the panel as an empty picture; it
  is refused and the theme on the panel stays (`PanelRegistry::importTheme`).
- **A picture that is refused** in Panel Studio left the panel without the one it had.
- **A small drawing (SVG)** is read at the size it is used at, not at its own few
  pixels (`ThemeAssetProcessingRequest::decodeSize`).
- **A list of tasks on a bar that fits its content** was as short as one icon. What
  fills a bar asks for its own length there (`fillsAsk`, `Bar.fittingLength`).
- **A hiding bar** went away under the pointer while it was edited, or while one of
  its widgets' windows was open (`BarCorona::widgetWindowIsFor`).
- **A short panel at the edge of a screen** was taken for one at another edge, so a
  second panel could be offered its place: Plasma's own answer counts first
  (`occupiedEdgesOfScreen`).
- **A panel Plasma moves to another screen** is brought back to its own, asked once
  for each place (`onAnotherScreen`).
- **More files dropped on a small panel than fit** went without a word; the notice
  stands beside the panel, and says how many more fit and that none was added.
- **The names in an opened folder** stay on the screen.

Round thirteen, corrected:

- **Icons larger than 100 % on their tiles, or moved there**, were cut off square
  on 3D panels, as 3D icons and as holograms: they were drawn into a layer as large
  as the icon. The layer now has room for what the settings and the icon style can
  make of the glyph (`IconScene.glyphRoom`); at 100 % nothing changes.
- **A glass bubble wider than its icon's place** counts in a 3D view's room, so that
  large bubbles are whole at the panel's sides (`PanelScene3D.updateOverflow`).
- **An imported picture one or two pixels wide** no longer keeps the relief of the
  picture before it.
- **An own preset saved from a panel with an imported picture** keeps the rest of
  the look. The picture belongs to its panel, and the notice says that it stays there.
- **Icon Properties** sends a change once more with the panel's new revision when
  something else on the panel changed meanwhile; it was refused until the window
  was closed. A change to the same icon from elsewhere is still not overwritten.
- **Files and folders whose names begin with ":"** open. Qt read such a name as one
  of its own resources.

Round fourteen, corrected:

- **A 3D icon moved on its tile keeps its shape and thickness.** It is cut from a
  square round its picture (`IconScene.solidSquare`), laid where the picture stands
  (`IconCutter.frame`), and moves with the slider without being cut again. Moved in
  the moment its picture is taken, the picture is taken again.
- **The picture a flat panel's 3D icon wears** is written whole
  (`ItemPicture::save`): panels of one program share the file.
- **An icon's 3D object whose file is damaged** is made again (`IconModel`).
- **A copy made with Plasma's Clone Panel** no longer moves the panel it was made
  from, lets go of its open menus or takes its requests: a dock names itself in what
  it reports (`appletId`, `PanelWindow::reportedByPanelCopy`).
- **With every screen off or asleep** Arch Dock's bars and its start at login stay.
  Qt shows a screen without a size then, on which no bar can be placed; it was taken
  for "no bars" (`barHostRecordsJson`). New test: `no-screen-test`.
- **An imported look with a viewing angle of its own** is seen from it on the
  desktop, as in Panel Studio (`panelRendererConfiguration`).
- **Panel Studio** offers Magnification's size, reach and falloff only while
  Magnification is on, and Clear only with imported artwork.
- **A right press that slides a little** opens the icon's menu instead of taking the
  icon along (`DockEntry`).
- **The Arch Dock Control button** says "Start Arch Dock to configure it" while Arch
  Dock does not run (`ControlButton.qml`; new test `control-button-test`).

Round fifteen, corrected:

- **Arch Dock's bars come back with the screen** also when the program that shows
  them started while no screen was on (`publishBarRecords`).
- **Grey Gold Frame's and Platinum Edge's lights stand still** on a closed panel
  without stands: they run along the stands only, yet kept the panel drawing itself
  anew. A stand's light counts itself at the decoration it follows
  (`LightFollower.qml`).
- **Settings from a widget's own settings page** save only what was changed there. A
  setting for all panels, changed elsewhere while the page was open, was set back
  (`globalCandidate`).
- **Decoration package > Import with a picture** makes it the panel's Imported
  picture. It was stored, and nothing showed it. A look cut into a piece for each icon has no
  room for one, and the notice says so (`SettingsPopup.importDecoration`).
- **Artwork fit and Re-render** are no longer offered: neither changed anything. A
  theme's picture is laid out by the theme itself.
- **Panel Studio's list of presets keeps its place** when a preset is saved, renamed
  or removed; it jumped to its top (`PresetBrowser.showItems`).
- **The buttons for a 3D panel's side** offer only sides its Turn may take.
- **Pictures whose names begin with "_", "." or "-"**, as cameras give them
  (`_DSC1234.JPG`), are imported (`processorAssetId`).
- **The notice beside a small panel** is no wider than its window.
- **The depth arrow of a 3D panel's handles** follows the mouse evenly. It measured
  from where the handles stood just then, so that the panel trembled
  (`PanelScene3D.beginGizmoDrag`).
- **A new free panel whose making Plasma did not confirm** leaves nothing behind.
  Its widget was taken away, but the panel stayed in the list: Plasma takes a widget
  away only after the script that removes it, where Arch Dock still found it
  (`removeOwnedFreePanelHostByIdentity`).

Round sixteen, corrected:

- **On screens shown larger than 100 %** the built-in skins (Energy Frame, Sci-fi
  Chassis) and platforms drawn from a picture showed only the upper left part of
  their artwork, enlarged: Qt reads a drawing (SVG) larger by the screen's scale,
  and the layers cut their pieces from it by its own size
  (`PanelSkinLayer2D.rasterSource`). Until round twelve such a panel fell back to
  the plain look there, so this never showed before.
- **A platform drawn from a picture of pixels** (PNG, in a package of the user's own)
  is whole at every size: Qt only ever makes such a picture smaller, and both ways alike.
- **A closed folder with stands in the panel's look** no longer keeps Grey Gold
  Frame's or Platinum Edge's lights running (`FolderTrackHost`).
- **A panel that closes by splitting its skin in two** takes a look that cannot split:
  it closes along its length then. The new look was refused with a message about
  "presentation-mechanism-unavailable" (`preparePanelSettingsDraftOn`).
- **A picture imported on a 3D panel that wears a decoration** takes the decoration's
  place and leaves the panel in 3D.
- **The list of presets keeps its place** also when a gap or a heading stands at its
  upper edge.
- **The bars' bell follows Plasma's history settings** at once, its list as well as its
  count (`BellSource`).
- **Where KWin switches the virtual desktops of each screen by themselves** a window
  counts as visible by the desktop of its own screen (`kwin-script`), so that bars hide
  for the right windows.

Round seventeen, corrected:

- **A look without the panel's way of closing** is offered on Appearance and imported
  as a package too, not only set: the theme cards were missing without a word
  (`otherWaysToClose`, `PanelRegistry::themeCandidateForTheme`, `importTheme`). A package
  is also judged by its own renderer, no longer by that of the look it replaces.
- **Load on a theme's card** follows what is changed in Panel Studio and not applied yet,
  as the cards do (`panelThemeCandidate`).
- **A folder opened as a grid** beside a large 3D panel in a corner of the screen covered
  some of the panel's icons; it opens where none is under it now. A ring or Möbius strip
  opened beside the screen's edge took a third of a second to find its place; the ways
  that leave the screen are given up at once.
- **Folders on a 3D panel stretched one way** open from its edge as it is drawn.
- **A panel turned by the wheel** stands straight again once "Motion moves" says only the
  icons.
- **Icons still inside a resting blade's hilt** take no clicks.
- **With all animations off** the light of stands in a glowing look rests as after a start.
- **On screens shown larger than 100 %** the glass and the letters of a bar's widgets
  follow what lies under them, no longer another part of the bar
  (`ItemPicture::tones` takes parts of the picture); a holographic panel's or stand's
  outlines are as strong as at 100 %; and panelpapers, tiles and stands are painted anew
  when the scale changes.
- **Overview names the decoration** a panel wears, in place of the panelpaper and colour
  it does not show.
- **Display** is offered only for panels it moves: a free panel is dragged to another
  screen.
- **A preset that fits its content** ends Fill for good; the next preset with a length of
  its own brought it back.

Round eighteen, corrected:

- **A see-through flat panel in a look that moves slowly** (nebulas, banners, vines)
  no longer throbs. Two frames of its loop lie over each other while the one goes over
  into the other, and together they let less through than one: at 90 % the body went up
  to 99 % and back with every frame. The lower one is drawn weaker now by just as much
  (`PanelDecoration2D.keptShare`).
- **The glow of a tile larger than its icon's place** (a circle, a hexagon, a large
  picture, a tile in motion) is whole; it and the tile were cut off straight
  (`IconScene.tileGlowRoom`).
- **A decoration package imported on a panel that wears a blade** leaves the blade its
  closing (`takeWaysOfTheHilt`, `PanelRegistry.cpp`).

Round nineteen, corrected:

- **A picture or an older decoration package** imported on a panel that closes in a way
  of its own leaves it that closing too (`PanelRegistry::importTheme`).
- **Renaming a profile** keeps it chosen on the Profiles page. Another one could be
  chosen after it, and Save would have written over that one.
- **Stands that spin or wobble** are painted whole: their top and foot were cut off at
  their picture's edge (`PlatformGeometry.pedestalTurnRoom`).
- **A look's own glow, turned up,** fades out round the panel; it ended at a straight
  line (`LayoutEngine.lookGlow`, `PanelProcedural2D.haloRoom`).
- **The tiles' glow on 3D panels** takes the tile border's colour where that was
  changed, as on flat panels (`PanelScene3D.tileGlowRgb`).
- **A start menu drawn by the dock** has its stand on the bar and as large as those
  beside it.
- **Panel Studio's previews** show running marks only while the desktop does, and place
  them as the desktop does on a free panel that stands upright.

Round twenty, corrected:

- **A free panel dragged in Plasma's edit mode** was saved in the wrong place: Plasma
  shows the desktop smaller there and tells its widgets' places as they are shown. The
  widget reports and saves its place once the edit mode is over; a profile saved
  meanwhile keeps the place from before (`editedInPlasma`). While it is held it is not
  pushed away from other panels (`heldByFrame`), and a change of the screen's size
  pushes nothing at all.
- **Dragged onto another screen,** a free panel gets another container from Plasma. The
  widget follows it, and `saveFreePanelPlace` finds the panel on its new desktop.
- **A panel on no screen** (another activity, a screen unplugged) says that it stands in
  nobody's way: an empty area in `reportFreePanelArea` takes its entry out.
- **The last bar switched off in the bars' edit mode** ends that mode. Profiles and
  presets were refused after it, as no bar was left to end it.
- **A theme chosen after a package was picked for import** is what the panel wears; Apply
  imported the package over it. A package that is refused is dropped from the draft; one
  that only could not be saved stays there for another try.
- **A link on the desktop** (Home, Trash, a page) can be pinned to every panel. Edge
  panels refused it, as it starts no application.
- **A holographic panel** and one with `Panel glow` show the look's own halo whole
  (`procedural-surface-layer`), and that halo's room is whole pixels of the screen, so
  that a panelpaper's repeats show no lines on a scaled one.

Round twenty-one, corrected:

- **A bar whose icons are longer than its edge** draws them smaller, as an edge panel in
  Plasma does; the clock, the tray and the power button were pushed off the screen
  before. The bar is told how much room its edge has (`BarWindow::setMostLong`, its
  second number), its row works out how much smaller the icons have to be
  (`iconFit` in `plasma-bar-containment`) and the dock takes that as `barLengthFit`.
- **A free panel on another activity's desktop** is placed right and keeps its saved
  place. Plasma keeps that desktop a screen's width to the left and tells its widgets'
  places as they are there (`presetFreeHostGeometry`, `auditionGeometryMove`).
- **A free panel dragged to another screen** while a preset is tried on it, its icons'
  look too, or while Panel Studio holds a draft of it: the trial or draft ends as usual
  and the panel stays where it was dragged to (`followFreePanel`,
  `recoverPresetPreviewHost`). The trial could never be ended before.
- **With another screen made the main one,** free panels belong to the screen their
  desktop shows on then (`saveFreePanelPlace`, `reportFreePanelArea`). Two that stand on
  neighbouring screens no longer push each other away.
- **A monitor plugged in at another connector** keeps its panels, also those of a saved
  profile. Wayland tells no serial number, so a monitor is known by its connector; its
  make and model are kept beside that now (`monitorsMoved`, `screens/seen`), so two that
  exchange their connectors are told apart too. Of two alike none can be told from the
  other, and nothing is moved then.
- **Panel Studio:** Escape at "Delete preset?" closes the question and not the whole
  window. The reason a package was refused stays to be read. The large preview rests
  while it is scrolled out of sight.
- **An imported look with an angle of its own** can be changed for another look; the
  draft was refused. Its turn and its field of view are used too, not only its pitch
  (`followedKeys`, `seenAs`). A package whose folder has `#` or `?` in its name shows
  its artwork (`ThemeStateSelection.assetUrl`).
- **A pinned link** whose file is called as an application's no longer shares that one's
  own icon settings, name and badge (`hydrateDesktopEntry`, `entryOverlay`).
- **The right mouse button** pressed while an icon is dragged gives the drag up; the icon
  stayed in the hand. A press on an item of a folder that is still opening no longer
  closes the folder.

Round twenty-two, corrected:

- **A trial or draft whose free panel was dragged** to another screen goes on there: a
  change, `Apply as Active` and Panel Studio's `Apply` work on the panel where it stands
  now (`PresetPreviewSession::followHost`, `PanelWindow::followDraftedFreePanel`). They
  were refused until the trial was cancelled.
- **A free panel on a desktop no screen shows** (another activity's) saves no place from
  there, however far Plasma has pushed that desktop aside; its place is read once it is
  shown again (`m_placesOutOfSight`).
- **A link on a free or Empty panel** called as an application's file no longer takes
  that application over: its windows, badge and progress show on an icon of its own
  (`startsApplication`).
- **Two monitors that exchanged their connectors** keep their panels, and a panel saved
  for a monitor that is not there stays with it (`monitorsMoved`, `settleMonitors`).
- **A bar's icons keep their size in edit mode** where the bar has free room, and a full
  bar with widgets among its icons comes to rest (`roomSpare`, `takeIconFit`).
- **An angle can be set back** to the one the look before had while another look is tried
  in Panel Studio (`SettingsEditorModel.dropPanelChange`).
- **`Reset` in Icon Properties** keeps how a folder opens: its order, icon size and
  previews are set in its menu (`IconProperties.keptOverride`).
- **No new bar beside one that fills its edge**, and none brought back there: it got no
  room and showed as nothing. A bar switched on beside a filling one gets its length, the
  filling one what is left (`BarRequest::fills`).
- **A removed bar brought back** stands in its old place in the row of bars
  (`RemovedPanelStore::Entry::followedBy`, `PanelRegistry::listPanelBefore`).
- **`arch-dock --toggle-auto-hide`** twice gives a panel its own way of hiding back:
  `dodge` and `cover` came back as `always` (`keepModeBeforeAutoHide`).
- **3D icons and icons on a decoration's seat** follow the accent colour and the colour
  scheme at once, as flat ones do (`IconThemeWatch::coloursChanged`, `themeIconColours`).
- **The buttons on a preset's card** stay on the card on a desktop with a large font.
- **A profile's shortcut that another program took** while Arch Dock was not running no
  longer switches the other profiles' shortcuts off. It waits, the Profiles page names
  the conflict, and the others can be changed (`ProfileShortcutManager::m_wanted`).
- **Long names in an opened folder** take the two lines kept for them. The room was
  measured a pixel or two short, so every long name was cut to one line
  (`FolderExpansion.nameLineHeight`); names in Chinese, Japanese or Thai letters need
  more and get it.
- **A default panel preset made for the other kind of panel** no longer keeps the default
  icons from a new panel (`applyPresetDefaultsToNewPanel`).
- **"Make it an Arch Dock bar"** says why the panel stays as it is: an update, a profile
  waiting to be put right, a panel of Plasma's on that edge, or a copy
  (`moveEdgePanelIntoBar` answers `{success, message}`).

Round twenty-three, corrected:

- **A long bar with few icons keeps their size in edit mode**, whether its `+` stands
  outside or on it, and its last widget stays on it: the free room gives way first, from
  the bar's end, and only then the icons (`rowLaid`, `roomSpare`, `heldBack`).
- **An icon dragged across a widget** in a bar whose icons are parted by widgets lands
  where it was let go. The step that notes the drag called `Object.fromEntries`, which
  Qt's script engine does not have (`iconsStand`); a test now looks for such calls in
  every script (`scriptsCallOnlyWhatQtsEngineHas`).
- **Names of two lines** keep both on every way of opening a folder, and the window list
  keeps two lines for a long title in Chinese, Japanese or Thai letters too
  (`FolderExpansion.nameLabel`, `WindowPreviewPopup.titleLineHeight`).
- **A bar whose `Offset` is larger than its edge has room for** stands at the end of the
  edge with its length; it became a strip of a pixel, or nothing (`placeOnEdge`).
- **A free panel's motions go at the speed of `Duration` and `Speed`** together, as an
  edge panel's do (`MotionChannels.profileSpeed`), and its icons' places grow with its
  `Layout scale`, so what they reach past them is not cut off (`baseCellSize`).
- **Whole turns stay whole** at every `Motion intensity`: an icon that spins or turns at
  rest ended askew. The setting is not offered for those motions
  (`MotionChannels.turnsWhole`).
- **`Modelled` 3D icons** follow the accent colour and the colour scheme, a moment after
  the change (`IconModel::followIconTheme`).
- **A removed panel brought back** goes to its monitor also where that is at another
  connector by then.
- **A preset tried after another one** whose free panel was dragged to another screen is
  tried there; it was refused once (`PresetPreviewSession::beginPreview`). A place drafted
  in Panel Studio is shown on the screen the panel was dragged to, and `Cancel` puts the
  panel where it was dropped there (`StudioDraftHost::hostElsewhere`).
- **`arch-dock --toggle-auto-hide`** turns the hiding of a panel off also when it hid from
  windows and was set to rest collapsed meanwhile.
- **A folder pinned to the dock from a drive** that is mounted later opens as a folder
  again as soon as the drive is there (`DockModel::pinnedFiles`).
- **Imported artwork in a home folder that moved** (another user name, another computer)
  is found in the data folder of now, by panels, profiles and removed panels; the panels
  lost it for good (`followMovedData`).

Round twenty-four, corrected:

- **Icons over stands or holograms** keep their room on a free panel with a larger
  `Layout scale`: the icons' places had grown with it, the room over them had not
  (`PanelScene.drawnIconSize`).
- **A place drafted in Panel Studio** is shown also while the panel edited before is still
  on its way back after `Cancel`; it was left out until the next change
  (`showStudioDraftHost`).
- **A free panel dragged to another screen** while Panel Studio shows a draft of it goes
  back to where it was dropped there also when a panel is added or removed meanwhile
  (`StudioDraftHost::followTo`).

## Laser Gate in any colour, and rainbows without a seam — 2026-12-28 (after 0.1.1-60)

- **Laser Gate's beams take the chosen colour in 3D.** `Light colour` and
  `Light finish` were offered there, but every colour came out white: the beams'
  sRGB colours, taken as the scene's linear light and more than once as bright
  as white, filled all three channels. For a look with `lightsTakeColour`
  (`DecorationCatalogue.js`; only this one) the lights are wholly of the chosen
  colour (`wholeLight`), and their map has it in linear light, held so far down
  that it is right with the bloom laid over it (`holdColour`,
  `DecorationLighting.cpp`). Its stands follow. As designed, in a white and on a
  flat panel nothing changed: the owner prefers the white beams as they were.
- **Its body's colour is offered on flat panels only.** A pane that covers less
  than half makes no solid, so `Main colour` and `Finish` drew nothing on a 3D
  panel (`DecorationScene.colourControls(decoration, solid)`).
- **A rainbow round a closed panel closes.** It ran 1.1 times through the
  colours, on lights and bodies, flat and in 3D, and stepped from orange back to
  red where it began. Round a closed band it goes through them once
  (`BandPath::rainbow`); along an open one as before.

## Plasma Arc and Force Field — 2026-12-28 (after 0.1.1-60)

- **Plasma Arc is one even cord of arcs.** Its bolts each ran from end to end
  on their own, with forks: thick on one side of a ring, thin on the other,
  and a seam where they ended. They are woven now (`weave` on a "lightning"
  line, `ContourFrames.js`): they share the band's width among them, change
  places every so many half-widths, run into themselves round a closed panel
  and spring from the domes on an open one. Its glow is about a third of what it
  was (`halo`, how much of its glow a line of light spreads).
- **In 3D the two looks show their colours.** A light's map there holds what is
  over 1, for the bloom, and lines of nearly white light over one another came to
  three times what a picture can show: more than half of either look was plain
  white. A look with `lightsAsDrawn` keeps the light its flat picture has
  (`decorationSurface`); only these two have it, and their stands with them.
- **Force Field's honeycomb is whole in 3D.** Only dots of it were left: its pane
  is see-through and so made no solid, and its thin lines were smoothed away as
  notches of an edge. Its pane is solid in a 3D scene (`DecorationScene.scene`),
  and that smoothing is left out for such a look. Round a closed panel the net
  has a whole number of cells, so it has no seam there, flat or in 3D.

## Arch Dock's movement is switched in Panel Studio — 2026-12-28 (after 0.1.1-60)

- **"Turn off all animations"** heads Panels > Animations. It is the global
  setting `reducedMotion`, which every scene kept to already but nothing in
  Panel Studio offered. With it on, looks, icons, stands, holograms, buttons
  and folders stand still or change at once, on every panel, and the settings
  that only say how something moves are not shown
  (`SettingsPopup.movementKeys`).
- **Plasma's animation speed changes nothing on Arch Dock's panels.** A bar's
  launcher and power button, their glass bubbles, a widget's popup button and
  the bell took their times from it (`Kirigami.Units`). They have Arch Dock's
  own now, at the bar's `ButtonSpeed`, and none where all animations are off
  (`movementsOff` in the containment). The window with the buttons' settings is
  made of Plasma's controls and keeps to Plasma's.

## What the pointer shows on an application — 2026-12-28 (after 0.1.1-60)

- **The list of an application's windows shows their pictures**, as large and
  laid out as in Plasma's own task manager (`WindowPreviewPopup.qml`,
  [shared-renderer.md](shared-renderer.md#window-interaction-and-entry-lifetime)).
  Before, a picture was 72 by 40 pixels beside the title. Titles go without the
  application's name, which stands over them once.
- **It leaves the keyboard alone.** Opened by the pointer it was an
  `AppletPopup`, which KWin gives the keyboard: typing in the active window
  stopped as the pointer rested on an icon, and the window counted as not
  active any more. It is a `Tooltip` now, as Plasma's list is; opened from the
  menu or with the keyboard it still takes the keys (`WindowPreviewHost.type`).
- **An icon's running mark stays while the pointer is on it** or presses it
  (`IconStyleResolver.resolve`, [ICON_STYLE_PACKAGE.md](ICON_STYLE_PACKAGE.md)),
  and on the panel when the icon grows under the pointer
  (`DockEntry.markInset`).

## Release 0.1.1-60 — 28 December 2026

Everything below marked "after 0.1.1-59" is in it. The code was read for bugs
in fifteen rounds before it; the last found nothing in what is new. All 174
tests passed on the owner's PC at the tagged commit (dcf22cb). On three slower
machines that draw in software, five of them passed only on a repeat: they
measured time, not Arch Dock, and wait longer since. Updated from 0.1.1-59 on a
private desktop, every panel stood where it had stood. Tag v0.1.1-60, signed with
arch-dock-update-1, latest and immutable on GitHub; checks in the audit
folder's `evidence/PACKAGE-60/`.

## Release 0.1.1-59 — 27 December 2026

Everything below marked "after 0.1.1-58" is in it. The code was read for bugs
thirty-four times before it; the last readings found only small ones, all
corrected. The whole test set passed at the first try on the released commit
(039e1c0), on three machines that draw in software. Tag v0.1.1-59, signed with
arch-dock-update-1, latest and immutable on GitHub; checks in the audit
folder's `evidence/PACKAGE-59/`. An update from 58 with four bars and two free
panels kept every place, look and widget.

## A bar's look in depth — 2026-12-28 (after 0.1.1-59)

Arch Dock's own bars have a 3D page in Panel Studio (Panels > 3D). A bar is
seen from straight in front, where a tilted scene looks the same as the flat
drawing, so it has no 3D switch; the page has what makes a difference there,
and nothing changes until it is set. With a decoration it has three sliders, 1
as designed:

- **Relief depth** (`barRelief`, 0 to 2): how deep the materials' relief and
  what is carved into the body are. **Body thickness** (`barBodyThickness`, 0.3
  to 2): how far the body stands out, its edges as much broader; metal rims grow
  no thicker than designed. Both go with the scene
  (`DecorationScene.scene`: `relief`, `thickness`) to
  `DecorationLighting.cpp::buildField`.
- **Body width** (`barBodyWidth`, 1 to 2): how many times as wide the band is.
  The bar grows for it (`PanelScene.barThicknessWanted`, `widerBy` in Bar.qml,
  `BarLayout::grownThickness`: its limit is as many times as high), whether it
  grows for its widgets or not. What stands on it keeps the size it has on the
  usual band (`DecorationReach.usualFit`, `PanelScene.barUsualFit`), and the
  shoots icons hang from come out of the wider wood as they did
  (`barForm.rise`). A blade's launcher and power button are part of the blade:
  they grow with it. The bar trims two or three pixels of their round edge at
  the widest, which is accepted.

`DecorationScene.depthControls` says on which decorations, and in which
materials, relief and thickness are seen; Studio shows a row nowhere else.
`decoration-lighting-test` draws all of them with each slider at its ends and
fails where a list and the drawing disagree: a mean difference of 3 of 255 is
"seen". `ARCHDOCK_DEPTH_LIST=1` prints what each has; a new decoration goes on
the lists by it. Blades of light are measured where they are lit.

Without a decoration it is the panelpaper that stands out, 0 (flat) until set:
**Relief depth** (`barPaperRelief`, 0 to 1) lights the look's own pattern from
the relief map that belongs to its texture, **Body thickness**
(`barPaperThickness`, 0 to 1) rounds the body towards its edges. Both are drawn
by `shaders/paper-depth.frag`, a layer over the look inside
`PanelProcedural2D.qml` that is only there while one of them is set, with the
light from the top left. `LayoutEngine.depthOfLook` says on which looks each is
seen: relief on magma, metallic, organic, pedestal and platform (light, water and
smooth plates look as flat with it as without), a body on all but lightning and
aurora. `test_aBarsPaperStandsOut` prints and checks on the graphics card that
what is offered changes the bar by more than 3 of 255. How wide a plain bar is,
its own thickness already sets.

## What stands on a bar, and where — 2026-12-27 (after 0.1.1-59)

- **Five empty panels** in Plasma's Add Panel menu (`plasma-layout-template-*`:
  bottom, top, left, right, free). Each makes a small Plasma panel that only
  carries the order (`bootstrapAction`) to the backend
  (`BootstrapCoordinator.qml`, `PanelWindow::addEmptyBar`); the backend takes it
  away and makes a panel of its own. A panel without a record, or one Plasma
  has taken over, is removed from its own menu as any other.
- **The application menu and the power button have a place at the ends of every
  bar** (`PanelButtons.onBand` where the look has none of its own,
  `PanelScene.onPlainBand`), and nothing else stands there. Without a
  decoration they are drawn as glass (`GlassButtons.qml`), the menu as an icon
  of the dock's. The power button is one, and the others come out of it.
- **A widget or a spacer between two icons** parts the dock's row there: the
  bar's own config has `group:<segment>~<icon>` in its `Arrangement`, "before
  that icon" (`FreeEntryPolicy.partHeads`, `LayoutEngine.partedRow`). While
  that icon is gone, by another profile for instance, the next one takes its
  place, and the config keeps which it was (`HeadsAway`); with none left the
  widget stands at the group's end.
- **An empty dock among a bar's widgets takes no room** (`barEmptyRoom`), and a
  group of icons that rests closed stays open where its look draws no band to
  open it by.

## What a click on a bar opens — 2026-12-28 (after 0.1.1-59)

The backend opens everything: it knows the entry, "Open With…" and what to say
when it fails. On Wayland KDE lets a window come to the front only with a token
that the clicked window itself has asked for, and that window is the bar's. So
the dock widget asks for it (`ClickToken`, `callDockToOpen`) and hands it over
in a call of its own, `giveActivationToken`, right before the one that opens;
the backend uses it for the next program it starts within two seconds
(`DockModel::startWithDialogs`, KIO's startup id). Opened by the bar's own
program KDE asks which application to use ("Choose Application"); opened by the
backend without the token a running program only asks for attention. An older
backend does not know the call and opens as it did.

## The bars' own bell — 2026-12-27 (after 0.1.1-59)

Plasma's notifications widget works only in the program that receives the
notifications, which is Plasma's desktop: in the bars' program it is crossed
out. `plasma-bar-bell/` is a widget with the same name for that program alone
(`src/bars/main.cpp` puts its folder first), so bars and trays need nothing
else. `BellSource.qml` listens as Plasma lets other programs do
(`WatchedNotificationsModel`, one for each program and never made twice), and
keeps what that model does not know (`known`): what came while popups were held
back, and what a notification can do once the model has let go of its buttons.
`BellChoice.cpp` decides whose bell the bars load: Arch Dock's while Plasma's
desktop holds the notifications, Plasma's own where nobody else does; when that
changes the bars start again once. What it cannot do is in
KNOWN_LIMITATIONS.md.

## Bug scan before 0.1.1-60 — 2026-12-28 (after 0.1.1-59)

Fifteen rounds of reading, each finding checked by a second reader, corrected and
given a test. The first five are in the sections above; what the later ones
changed that is good to know:

- **A bar's row of icons has two names.** One plain row is "main"; with a
  neighbour or a look of its own it goes by its segment's name. The bar's
  settings (`Arrangement`, `AppletGaps`, `HeadsAway`) may hold either:
  `segmentWas`/`nameNow` in the bar's `main.qml` read what was arranged under
  the other name, `Bars::reorderedGroups` writes the segment's name before the
  segments change. What a segment that is gone left behind is never taken for
  the row; which segment the row is, the dock tells (`barRowSegment`).
- **Two bars on one edge**: each is told how long it can be beside the others
  (`Bars::longestOnEdge`, `mostLong`), so the free room on it gives way before
  its last widget is past its end.
- **A spacer's length by its handle** is shown while it is dragged and set when
  it is let go: a bar as long as what it holds moved away under the pointer.
- **Plasma still loading its layout** answers scripts but has no panels and no
  desktops yet: `nativePanelExistence` and `discoverNativePanel` tell that from
  a lost panel, and a free panel is not removed meanwhile.
- **Local drives** put on or taken off later: `NetworkDrives::watchLocalDrives`
  waits for the kernel's own notice (`/proc/self/mountinfo`), and the panels
  whose own icons lie there are told.
- **A segment that holds an application that is gone** can be changed all the
  same (`PanelContentTransaction::segmentEntries`, `held`).
- **Stands wearing a picture** share what the triangle limit leaves
  (`standTopAllowance`, 0.95 of it), so a 3D panel with many icons stays 3D.
- **A movement without an end** answering a click or a start plays whole turns
  (`IconMotionController.pulseLifetime`, `pulseEnd`), so it stops where it rests.
- **Names an older version gave** ("Dock panel", "Panel 2") are put right once
  (`migrations/panelNames`); typed later they stay.
- **The bell opens files and links through Arch Dock** (`openDockUrl`): from the
  bars' program KDE would ask which application to use. **Profiles > Delete**
  asks first.
- **Where a new free panel stands.** Plasma chooses the place and the widget tells
  of moves only once it has stood 3 s, so a panel never moved by hand kept the
  made-up (240, 180) in its record. `createFreePanelTransaction` reads the place
  4 s later (again every 4 s while a draft, a trial, a profile or an update has
  the panel), a trial that is applied half a second later, and a profile that is
  made or saved reads every free panel's first (`saveFreePanelPlaces`). A panel
  that grew and was placed again by Plasma (`takeRoom` in the dock widget) tells
  of its new place too.
- **`OverflowHost` belongs to the screen it was shown on**: when the panel's
  screen has another name it is hidden and shown again a turn later
  (`moveOver`), and closed by the compositor with its screen it comes back
  while its panel is on one. Plasma hides a panel, moves it and shows it again
  in one go: the window is still shown then, and on the old screen (`enter`).
- **A trial that cannot be taken back** (BLOCKED: its screen is gone) no longer
  keeps Panel Studio open: `leavesTrial`. While a preset is tried on a panel its
  theme cards are made from the tried panel (`resolvedThemeDefinitions`).
- **A panel that rests closed** and was about to close when Plasma hid it comes
  back closed (`applyHostVisibility`).
- **An empty saved panel list** (every panel removed after an imported profile
  took the built-in records' place) makes the three built-in panels switched
  off, and never touches the copy of a v1 list. Old panel names, like the light
  3D defaults, are never a reason to load no panels.
- **`addPanel` and `removePanel` answer whether the change was saved**; not
  saved, the panels are as they were.
- **Settings an older version kept under `extensions`** are settings again in one
  reading (`PanelDefinition::fromLegacyMap`).
- **A launcher's file that is gone** is looked for by its name among the
  installed applications (`desktopFilePath`), and a name alone is never taken
  for a file in the home folder.
- **With every panel removed while Arch Dock runs**, applying a profile first puts
  the built-in ones back, switched off (`PanelRegistry::refillEmptyList`): an
  apply needs panels to go back to.
- **A flat folder shape in a corner of the screen** is searched for a second time
  where nothing fits: only the children at rest count then, it may turn up to
  165 degrees either way, and a wide fan opens narrower (`folderShapePlanned`,
  `restOnly`, `widest`). A shape that fits is where it was.
- **`as` is a word of its own in Qt's JavaScript** (`x as Type`), also at the
  start of a line: a test helper of that name was never called. Not to be used
  as a name.

## Glass bubbles and symbol styles on a bar — 2026-12-26 (after 0.1.1-58)

The clock, the tray and Plasma's other widgets on Arch Dock's own bars stand on
bubbles of glass, and their letters and symbols can be drawn in a style of
their own. Both belong to the bar alone (`bar-widgets` in
PanelSettingsSchema.cpp, `barShowsWidgets` in PanelWindowSettings.cpp,
`barWidgetRows` in SettingsPopup, on Panels > Widgets under the list of the
bar's widgets): a bar with nothing but its launcher and icons does not offer
them. A profile's copy of a bar has them there too, without the list.

**The glass** (`barGlass…`)

- The bar's `main.qml` says where the bubbles are (`glassPlaces`: one round
  widgets side by side or one for each, their contents in the middle),
  `PanelScene` what they are like, and `renderers/WidgetGlass.qml` with
  `shaders/glass.frag` draws them into the panel's own picture, which they blur
  and bend; they lie in the look, not over it.
- `barGlass` is "together" (the tray, the bell and the tray's arrow have one
  each beside the others'), "one" (all that stand side by side share one, and
  the arrow stays in it), "each" or "off". The application menu and the power
  button keep their own places and are in none of them.
- **The tray's symbols are dragged into an order of the viewer's** along the
  bar, whichever bubbles it has. Plasma has no setting for that order: the
  containment draws each symbol in another's place (`trayParts`, `partTray`;
  `TrayOrder.js` holds the rules) and keeps the order in its own config
  (`TrayOrder`). A new symbol stands where Plasma has it, one that is hidden
  for a while comes back to its place. Drawn out past the tray's ends, a symbol
  takes the whole tray with it. The clock cannot stand between two of them.
- `WidgetGlass.js` holds the rules: how strong a veil each kind has, whether
  the letters on it are light or dark, and how much more of a veil it takes for
  them to be read. `ItemPicture.tones` measures what lies under a bubble.
- **Like the panel**: `lampOf` takes the colour of the look's lights or trim,
  `outline` the bubble's ends after the look's, and `marks` what else it has
  (studs, rivets, ticks, beads, leaves, water, stars, facets, embers, frost,
  panes, parchment), by the kind of look and for some looks by name. A new look
  gets its kind's.

**A bar grows** where its look has too little room across (`barGrows`).
`DecorationReach`'s sixth number is how deep a look's band is at its narrowest,
in half-widths, the smaller of a short and a long bar: a hull runs thin towards
its ends. Out of it `barDepth` tells how deep the bar has to be
(`PanelScene.barThicknessWanted`), and the host makes it so, at most 1.7 times
what was set, or 120 px (135 down a side) where that is more
(`BarLayout::grownThickness`). `DecorationJob.bandAcross` measures
the band as drawn, at its narrowest stretch too, and the bubbles reach no
farther past their widgets than the band does (`barWidgetRoom.air`).
A branch, a vine, a trunk or moss that the icons hang from (nine looks) asks
for depth without widgets too: they hang beside it
(`DecorationReach.hanging`), and its wood is never thinner than `leastWood` of
one of them, so that it looks able to carry them. There the setting is offered
on a bar without widgets too (`decorationHangsIcons`).

**The styles** (`barSymbol…`)

- Thirty fonts in `qml/ArchDock/Rendering/fonts/`, drawn by
  `tools/symbol-styles/` (`build.py`; `check.py` looks for faults, `show.py`
  and `large.py` make sheets of them) and read nowhere else. `table.py` writes
  their colours and lights and the symbols' letters into `SymbolLooks.js`:
  change a style there, never in that file. The same sources give the same
  files.
- `SymbolStyles.js` tells which symbol an icon's name is (`symbolFor`), what a
  style looks like with the colours picked (`dress`) and on light or dark
  ground, where its colours are moved until they can be read (`worn`,
  `readable`), and which style and colours go with a look (`styleLike`,
  `lookLike`).
- `renderers/SymbolDresser.qml` walks the widgets' items and dresses each label
  and icon it knows (`SymbolDress.qml`): a label gets the style's font and is
  lit as a solid body by a layer effect (`SolidText.qml`, `symbol.frag`); an
  icon is drawn over by its own symbol in such an effect (`SymbolSign.qml`),
  for Kirigami's icon ignores how clear its colour is. All of it is taken back
  when the style is Plasma's own again. Icons it has no symbol for, and those
  with a badge, stay as they are.
- Small letters are lit flatter and made fuller than large ones (`large` in the
  shader): at the size of a date a style's shade and shine are as wide as its
  strokes.
- Drawn in software the letters have the style's shape in one colour, and the
  symbols are Plasma's.

## Every look has its own place for the menu and the power button — 2026-12-25 (after 0.1.1-58)

On Arch Dock's own bars the application menu and the power widget's one button
are parts of whatever the bar wears, as they are on a lightsaber's handle
(below), in that look's own nature: buttons hung from a branch where a leaf
would be, pieces broken off a shard, plates on a machine, pearls, coins and
crests, the heads of the raptor hull, plates on the end pieces of the chassis
and energy-frame skins. Without either widget a look is as it was, its leaf on
the branch.

- `qml/ArchDock/Rendering/PanelButtons.js` holds all of it: how one button of
  each nature is drawn (`shapes`), which look has which and where (`looks` by
  its name, `families` by its kind), how it grows with the bar's edge
  (`growth`: up into the screen on a bottom bar, down on a top one), and the
  parts put into the decoration (`put`, `onSkin`, `comingOut`).
  `DecorationScene` only hands over to it (`buttonsOn`, `buttonPlaces`,
  `buttonsOut`).
- One at each end or side by side (`panelDecorationButtons`: designed,
  together, both), and which end is the launcher's
  (`panelDecorationHandleSide`). Both are offered only where they do something:
  `barHolds` in PanelWindowSettings.cpp, `buttonRows` in SettingsPopup, which
  names the one there is where only one is on the bar (`barButtons` of the
  field; a power button alone is at the other end than the setting says). They
  are slid along the bar as a hilt is.
- **On their way** along the panel, and a single blade's hilt on its own, they
  move in one of three ways of the look (`panelDecorationSlide`: first, second,
  third; Panel Studio names them, "Slides like"). `ButtonSlides.js` has the ways
  (`ways`: how the panel gives way, how they move, what they leave, which lights)
  and which look has which (`own`, else `natures`). `PanelScene.hiltShare` is
  where they are between the two ends: with the pointer while held, rolling to
  `hiltHome` when let go or set another way. The look is made anew for the other
  end meanwhile, as before (`madeShare` in PanelDecoration2D tells which end the
  picture shown is for). `renderers/ButtonSlide.qml` is there only while
  something moves: it moves the buttons' pictures (`standing`), bends the
  panel's (`DecorationLayer.bend`, a net of triangles, not on the software
  renderer) and draws the lights and marks; icons and widgets make room
  (`besideHilt`). On a single blade they go with its light instead
  (`ButtonSlides.bladeOn`, `rideOn`): into the hilt as that slides over them;
  once the bar changes ends the light goes in, the hilt turns round in 0.6 s
  and the light comes out the other way with the row turned round on it. With
  light on both sides ("Along its light") they come out again behind the hilt,
  and the row turns round when the hilt is there (`slideTurned`). There, and
  with "Off and on again", the hilt does not turn: it is drawn as a twin
  blade's on its way (`twinBent`), a part of its grip on either side of its
  buttons (`slidingBlade.grip` is how long that is), and changes back within
  half its own length of either end. `barRide`
  tells a bar's widgets and their glass where they are then, and while a blade
  opens or closes: the dock's own icons are smaller at the hilt's mouth, what
  stands on glass keeps its size and goes in like a drawer, cut off there
  (`whole`, `cut`, `ButtonSlides.tucked`). Only on a panel that runs straight, and not with reduced
  motion, on a closed bar, or for what comes with another look or a panel's
  saved settings (`hiltAtOnce`). They stay round and seen on every way.
- A raptor's hull grows into the heads at its ends (`neck` of a contour,
  `ContourFrames.neckEdge`, `bentToHeads`). `PanelButtons.hullAtRest` hands its
  edges with and without them to `ButtonSlides.headsBent`, which grows it round
  them wherever they are, and in front of the third head in its middle
  (`crest`), which stays as it is drawn.
- No button is much larger than the bar's icons, on trunks, moss and skins
  either (`largestByIcon`, `largestOf`;
  `path.icon` tells the job how large those are), nor are the bar's widgets much
  larger on a look far wider than its icons (`barWidgetRoom`).
- `PanelScene.barLauncherPlace` says where they stand and how large they are
  (`places`, `size`, `handle`, `both`, `conjures`); the bar puts the widgets'
  items there and keeps its row clear of them (`barWidgetRoom`, `barEndCaps`).
- **A wand makes them**: nothing stands on the bar but the light at the wand's
  tip, a small star; a click there brings the launcher and the power button out
  (`HiltButtons`, `conjurer`), the power button the rest. The application menu
  is opened a moment after they are gone, for Plasma closes a menu whenever
  another window takes the keyboard. Panel Studio says where they are, and so
  does the light's tooltip. In edit mode each is a dark orb beside the tip, to
  be moved or removed like any widget.
- **Skins** (complete themes, `skinned2d`) have plates on their end pieces,
  drawn by `HiltButtons2D` over the skin (`skin-button-0`, `-1`).
- **Icons of one's own**: a picture is as large as the button itself and gives
  light of its own, so its colours are those it has on the desktop; lit like
  the panel's metal it lost nearly all of its bright ones. Behind a dark one
  the plate shines, and a round one (`isDisc`) lies on the plate up to its rim.
- **While they are out** Qt tells an open popup of a press beside it before the
  window under it, and then of all the pointer's moves, that window of none. So
  `HiltButtons` closes itself at that press, or sliding the launcher then would
  do nothing. Only an item lying under the point is told of it, however far
  outside the window; a pointer handler's margin is not enough.
- The leaves are photographs (materials/CREDITS.md), cut out by
  `tools/generate-material-textures.py`.

**What stands on a bar stands inside its look**, and grows with the bar:

- `qml/ArchDock/Rendering/DecorationReach.js` holds, for every decoration, how
  far all it draws reaches from its line either way, how large an icon stands
  inside it and how far off its line, and how far along an icon's own arch
  reaches, measured by `tests/tst_DecorationReach.qml`, which prints the line
  to write when a look has changed. `barFit` works out of it,
  before anything is drawn: how wide the band is, how far beside the bar's
  middle its line runs (`toEdge`: a look that rises farther into the screen
  uses the whole depth so, drawn up to half as large again), how large the
  icons are and where they stand. `PanelScene.barFit` hands it on: `lookIconFit`
  (how large the icons are), `rowShift` (the row, which the host
  places the scene by), `surfaceBox` (round the bar's middle all the same) and
  `barDecorationWindow.toEdge` (the line). The band is still asked for round
  icons as large as set (`bandIcon`): it must not shrink with them.
- On a look meant to be thinner than what stands on it (a branch, a wand, a
  blade of light) the icons keep their size (`leastIconShare`).
- **An arch, step or tooth is an icon's own**: there are as many as icons
  (`anchor: "icons"`; "between" is for notches and for ornaments such as a
  starship's lamps), and each icon stands in the middle of its own, between
  its top and the band's other side; under a point as near to that as leaves
  it nearly as large as it can be. On a bar the icons stand off the line for
  it (`iconToEdge`) and a group of icons at a bar's end starts where the first
  arch is whole (`iconStart`, `iconEnd` of `barWidgetRoom`); on every other
  panel, flat or 3D, the band is laid to the inner side of the icons' line
  (`DecorationJob.leaning`), and its ends run on until the first and last
  arch are whole. A closed frame hardly wider than the band (a grid of one row,
  one icon) stays on the line, for its two sides would meet; and with an icon on
  a sharp corner (a star, a triangle) all go in a little less. Each arch is
  opposite its icon on the side moved in, which is shorter than it was; only
  from a sharp corner on do they share the side out, for they would crowd there.
  A line that bends more tightly than it would be moved (a small spiral's outer
  end) stays where it is.
- **Widgets** stand in the band itself (`DecorationJob.bandAcross`: a narrow
  place of its body, away from icons and ends, clear of its rim, and inside a
  line of light that runs round within a level band, `lineInside`), not as high
  as its arches or curls reach, and end where it comes to a point (`clearStart`,
  `clearEnd`); on a thin look as high as they can still be read
  (`leastWidgetRoom`). The clock fills that; the system tray's icons grow with
  it (`BarCorona::growTrayIcons` turns on Plasma's own setting for it, once for
  each tray, so that whoever turns it off keeps it off). The tray's arrow on
  the bar's end is no higher than the band and stands where that is as high as
  elsewhere (`trayCapMiddle`).
- The buttons' holds are whole pixels, kept until they are out by more than one
  (`buttonHolds`): a look drawn anew round icons a tenth of a pixel away held
  them a tenth of a pixel differently, and the bar drew itself for ever.
- **A bar that fits what it holds comes to rest**: the room a look needs at its
  ends depends on where its waves and curls lie, so on the bar's length, and
  that on the room. `DecorationBaker::keepRoom` gives the larger one as long as
  the bar is about as long as it was then and holds the same (`holds`, set from
  `PanelScene.barOrder`; `DecorationJob.alongABar` names the look). A bar being
  edited has a strip beside everything on it: `holds` says so, and what it needs
  then is kept apart. (Measured anew whenever a bar had been at rest, it looked
  for its length all over each time a clock or a tray grew.)
- **Free room on a bar gives way**, the last first, before the bar is longer
  than it was set to be or can be there (`mostLong`, set by the bar host;
  `rowRoom` in the bar's `main.qml`): another look may need more room at its
  ends, and a widget may have grown. What becomes a part of the look (a power
  widget among the others) leaves the free room before it to the next in the
  row; one that is the bar's last keeps its own for when the look goes. What
  gave way is still saved (`savedGaps`, `heldBack`), each with its own, also
  when something is moved meanwhile: the bar is shorter while the widget window
  stands beside it, and edit mode needs more room at a wand's light. Two buttons
  that change places leave the free room where it is (`pieceGaps`).
- **A button the look has a place for keeps its own on the bar** for when the
  look goes, whatever is moved or comes meanwhile (`withPieces`): it is a place in
  the row's free room, some way past what it stands behind, and what is moved
  goes before it or behind it, so the buttons never change places among each
  other. One right against the moved one goes with it where that passes none of
  them, and what ends the bar still does, also on a bar filled in edit mode,
  whose strips count. Where the others make room, each keeps its own free room
  (`ownGaps`), as without a look. `BarRowModel.js` tries this on made-up bars,
  full and with room to spare. Of two launchers (`buttonKind`) the first in the
  bar's order is the button, so `withPieces` keeps it before the other. With
  every move the bar's record is put in the order along the bar, the dock where
  its first icons stand, or the next move in Panel Studio would arrange the bar by
  another order; it takes as few moves as that needs, which Arch Dock may hear of
  one by one or all at once (`applyPlan`, `m_ownMoves`, `movesDone`).
- **The buttons in a look's middle, slid along a bar**, go with the pointer
  (`PanelDecoration2D.buttonSlide`), and the look is made anew on the way as
  often as one is ready: one asked for while another was being made took its
  place, and none was ever shown.
- **On a side panel what rises over a button points along the bar** (a crown,
  a flame, a cork): the room kept at the end is as large as that, too.

Tests: tst_PanelButtons (every look: places, nothing cut off, edges, one at
each end or together, wands, the buttons coming out), tst_DecorationReach,
`test_aBarThatFitsComesToRest`, `test_aBarGivesRoomBack` (tst_PanelButtons),
`test_aBarGivesItsEditingRoomBack`, `test_aBarFollowsWhatGrowsOnIt`,
`test_whatRisesOverThemHasRoom`,
`test_eachIsAsLargeAsItIsDrawn` (tst_PanelButtons),
`test_aNarrowFrameStaysWhole`, `test_anIconOnATipStaysInItsArch`,
`test_anIconOfAGridStandsInItsArch`, `test_noSideOfALineRunsBackwards`
(tst_DecorationReach), `test_buttonsInTheMiddleGoWithThePointer`
(tst_PanelDecoration2D),
`test_noArchStandsBetweenIcons`, `test_eachIconHasItsOwnArch`,
`test_aBarsIconsStandInsideItsLook`, `test_iconsOnAThinLookKeepTheirSize`,
`test_barWidgetsStandInsideTheBandItself`, `test_barWidgetsEndBeforeAPointedEnd`,
`test_aBarsIconsAndButtonsComeToRest` (tst_PanelScene), the tray's check in
`bar-host-smoke`,
`test_aBarsButtonsAreItsEnds`, `test_barSkinHoldsTheButtonsOnItsEnds`
(tst_PanelScene), `aBarsButtonsHaveTheirPlaces`, `whatABarsRowSavesComesBack`
(PanelWindowCapabilityTest; the row of a bar in `tests/BarRowModel.js`),
`whatAnIconsPictureShows` (IconModelTest).

## The power button on a lightsaber's handle — 2026-12-25 (after 0.1.1-58)

On an Arch Dock bar wearing a blade of light, Plasma's power widget
(Lock/Logout) and its user switcher stand on the hilt with the application
launcher, next to each other as round pieces that are its end (on the twin
blade its middle); the hilt is longer by a step for each past the first. They
stand there wherever they are in the bar's order, which only says which comes
first, and nothing else ever does. The power widget is one button there: a
click lets its others come out of it, in a line into the screen.

- **Which stand there**: `pieceSlots` in the bar's `main.qml`, by the bar's
  order: the first launcher, power widget and user switcher. Each such widget
  has a piece of its own (`startPiece`) that takes its clicks and its drag. In
  edit mode one is dragged to another's place (`planPiece`), nowhere else.
- **How they are drawn**: the bar tells the dock (`barWidgetPlaces`: `cap`,
  `piece`, `button`), the dock tells the scene (`PanelScene.hiltPieces`), and
  `DecorationScene.withPieces` makes the hilt so much longer. How an icon
  becomes a piece is told by `IconPicture`'s `launcherPieceOf` and
  `hiltPieceOf`: itself, cut round (a photo), or on a light or dark plate.
  `barLauncherPlace.places` says where each stands, in the bar's pixels, with
  the few the band starts in from the bar's end (`barMargin`): without them the
  launcher's clickable spot lay 4 pixels beside the drawn one. How large each is
  is told with it (`look.stand[].size`; `pieceSize` in the bar's `main.qml`): a
  broom's in its handle's end is larger than the one on its brush.
- **What comes out**: `SessionButtons.qml` reads the widget's buttons and
  presses them; `HiltButtons.qml` is the window they come out in, drawn by
  `HiltButtons2D` (`DecorationScene.buttonsOut`). KWin moves any ordinary
  window, and Plasma's popups, out of the strip a panel reserves, so this one
  is a popup of the bar's window that asks for no adjustment
  (`_q_waylandPopupConstraintAdjustment`). It feels the pointer only over the
  buttons (`WindowInputShape`), which also puts their names beside the line and
  not over the next button. The pointer and the arrow keys share one choice,
  that of whichever moved last: the lit one is the one Enter starts.
- **Icons of one's own** for them: from the right-click menu, kept with the
  widget's settings (`BarCorona::ownIcons`, group `ArchDockIcons`).
- **Colours of one's own, their order and how they move**, on every look:
  "Colours, Order and Movement of the Buttons…" in the right-click menu of any
  of them opens `ButtonSettings.qml`. A button's colour and its symbol's are
  kept with the widget's settings (`BarCorona::buttonColours`, group
  `ArchDockColours`) and drawn by `DecorationScene.colourButtons`: a button
  keeps its metal rim and its light and shade. A picture of one's own keeps its
  colours (`takesSymbolColour`): tinted, an application menu's logo was a plain
  disc. Nor does it take the panel's light finish. On a hilt one that is the
  button itself is laid on a plate of the chosen colour, which shows round it
  (`pieceParts`). Where a colour for the symbol changes nothing (`signs` of
  `buttonPictures`) the window does not offer it. The window's themes are
  nothing but such colours, one pair a button.
  Sliding a row there writes the power widget's own order (`actionsOrder`), or
  the bar's for the launcher and the power button (`movePiece`; their ends,
  where they stand one at each). How they move is the bar's own setting
  (`ButtonHover`, `ButtonClick`, `ButtonOpening`, `ButtonSpeed`), kept with
  the arrangement of a bar taken away (`BarCorona::keepBar`), and with Arch
  Dock's animations off in Panel Studio nothing moves (Plasma's own animation
  speed changes nothing here). "Coming out" is offered only where one
  button comes out of another (`comesOut`). An empty `ButtonHover` is the
  look's own: those that hang from a twig swing, any other grows
  (`ButtonPictures.hangs`; `HangingSwing` is the pendulum, the bar's icons have
  it too on a look they hang from, `PanelScene.iconsSwing`: only what is drawn
  turns, never where the pointer finds it). A widget made again on a bar that
  stands gets its icons and colours after it was taken in:
  `BarCorona::widgetSettingsReturned` has them read again.
- **They follow the panel's own colours.** What of a button is made of the
  look's own material is a piece of the panel (`PanelButtons.ofPanel`): a stone
  broken off it, a raptor's head, the shoot a tree's hangs from take its Main
  colour, Finish and Made of; a console's key takes its colour of the Palette
  (`swatch`), a symbol laid in metal the Metal of the trims. A button's own
  colour goes before that and is the one its symbol lies on (`buttonFace`).
  Where the look's own symbol could then not be told from that, it is dark on
  what is light and light on what is dark (`keepSymbolsSeen`); for a material
  that is judged by the mean colour of its picture
  (`DecorationCatalogue.textureColours`, held to the pictures by a test). Grey
  and nearly black materials take a chosen colour in full (`movedTo` in
  `DecorationLighting.cpp`); red on concrete was grey. A button's own colour,
  or its symbol's, also goes before a rainbow finish.
- **They always have room.** On a bar without icons a hilt or hull in the
  middle stands over the sign of the empty dock, or the bar grows for it as for
  one icon (`PanelScene.placeBarHilt`). Beside a deep bar on a low screen the row that comes out
  is drawn smaller until it fits (`fit` in the bar's `HiltButtons.qml`), and
  its window has room for a hologram's halo.
- **Each is a picture of its own** (`DecorationScene.buttonsApart`,
  `DecorationBaker::buttonPictures`, drawn by `ButtonPictures.qml` over the
  panel's), lit apart from the panel. Without that one could not grow or turn
  under the pointer without the whole panel being drawn again; it also keeps
  the panel's lines, ropes and honeycomb from running across the symbols. Not
  on a solid (3D) panel or a relief, where they are part of the body. On a
  holographic panel they are light as it is, those that come out too
  (`PanelScene.buttonHologram`).
- **A tree's buttons hang on shoots that grew out of it** (`PanelButtons.shootOf`):
  a limb with twigs and leaves, its root in the wood where that is as thick as
  it gets (`fullFrom`). The two are lit as one piece (`grown`,
  DecorationLighting.cpp): the higher of their surfaces shows, and one runs into
  the other where they meet. A bar too thin for that shows them past its edge:
  `PanelDecoration2D.buttonsPast` makes its window reach that far
  (`BarWindow`, `reachesPastPanel`), and the pointer is taken there only over the
  buttons (`shownPastRects`).
- **A scroll grows with the buttons** that come out under it, one line from the
  panel to its curl. The half of it over the power button is a picture of its
  own in the bar (`hilt.scroll`, `buttonPictures` after the buttons); the
  buttons' window bakes the same scroll at its tallest
  (`PanelButtons.scrollOut`), and `GrowingScroll.qml` draws that picture in both
  windows, each as far as it reaches: below the place where the line runs
  straight it stands still, above it it moves. It is baked at the panel's own
  part of a pixel (`HiltButtons2D.phase`), so closed the two are the same, and
  the two windows meet at a whole pixel (`PanelDecoration2D.buttonsToEdge`).
  A light that chases along the panel goes through both halves: `levels`
  (`PanelDecoration2D.ownLevels`, `DecorationScene.chasing`) says how bright
  each is, for the buttons that come out too.
- **What they are joined by starts at a button's real edge** (`DecorationScene.rimsOf`,
  `HiltButtons2D.edge`), not at a circle round it: a shield is no circle.
- **Seen through as one**: with the panel's opacity below 1 the panel's drawing,
  and the buttons that come out, are laid down as one picture (`layer.enabled`),
  or the panel would show through the buttons on it.
- **A line of light in waves** (a vine on a leaf) draws together where the
  panel runs to a point and ends in its tip (`ContourFrames.linesOf`). It is
  drawn in up to 36 frames (`DecorationScene.motionFrames`), shown one after
  another (`PanelDecoration2D.stepped`): two of twelve laid over each other
  showed it twice. Such a light `streams`: it leaves the panel's own picture as
  it is, so that is lit once for the loop (`DecorationStill`), and a light's
  picture is cut to where it is seen. A cut-out photo has a clear frame round
  it, or its one side shows at the other, and a bar's shadow is gone before its
  window's edge.
- **The bar and the buttons' window meet at the bar's side** on a whole pixel.
  The widget centres its scene across the bar, and Qt counts an odd size as one
  more there (`alignWhenCentered`), so the bar's side is half a pixel from
  where halving the sizes puts it: `PanelScene.barSide` and `barNear` reckon as
  Qt does, and the surface's box, the buttons' places and
  `PanelDecoration2D.buttonsToEdge` go by them. The scroll's halo goes out at
  the bar's end in both windows (`toEnd`, the baker's `clip`).
- **What joins them** (`ButtonNecks.qml`) is drawn by the bar under its own
  button and by their window from there on, no farther in the bar than to where
  the first of them starts (`necksFrom`): seen through, that would show it.
- **On a broom** they stand on its brush (`look.far` in PanelButtons.js), at the
  panel's other end; with one at each end the gold cap of the handle grows
  round the other (nature "pommel"). With none there nothing else stands on
  that cap either, at whichever end of the panel it is (`hilt.cap` and
  `hilt.turned` for DecorationJob's `clearStart` and `clearEnd`).
- **What is on a button can be read**: a picture of one's own is solid however
  see-through the panel is (glass, a holo rail), and nothing that gives light
  itself lies right under a sign.
- **Lines follow the band's ends** (`ContourFrames.linesOf`): beside the middle
  they turn round an end as far from its edge as along the band
  (`turnedRound`), an engraved field runs up to them, beads and links are laid
  out from end to end, and none runs past the edge or under a clasp. A rod
  whose end lies under a coin or a cap runs on there as it is
  (DecorationLighting.cpp, `roundHeights`).
- **On a panel with sharp corners** (a triangle, a star, a grid) what runs beside
  the path on the inner side of a corner ends where the two sides meet
  (`ContourFrames.insideCorner`): each ran on over the other side, and where
  both lay the band had a hole. A line that is not everywhere as far from the
  path goes on from the one side to the other at once (`withoutSpurs`), an edge
  that is wider on one side where the two cross first (`edgeRoundCorners`), and
  the outer side goes round the corner as a curve (`cornerTurns`). What has a
  shape of its own (gems, candles, gauges, branches, tendrils, runes) keeps it
  there (`besideWhole`); of a row's gems and beads that the corner folds onto
  each other one stands in it, if it has the room (`rowRoundCorners`), and the
  console's screens, vents and a map's rooms leave it free (`clearOfCorners`).
  A light or a plate across the corner goes round it with the path
  (`bentRoundCorners`), and a light line round a piece of the band has its outer
  and its inner side folded each for itself (`loopRoundCorners`). What waves
  (vines, woven strands, waves of light) lies beside the path with its corners
  rounded, nearer to it on the inner side, the same in every picture of a loop:
  the waves glide through and are as far apart there as elsewhere
  (`roundCorners`, `wavingAlong`); what stands on such a line follows it
  (`standingOn`), and what grows on a strand sways with it (`plaitTurned`). A
  grid of one row or column has no opening in its middle: the band's sides reach
  over each other there (`openInside`, as the band lies at rest, or the opening
  would come and go as it sways), and nothing lies along an inner edge
  (`run.shut`). Where two corners are nearer to each other than the band is wide,
  the outline of a piece laps over itself and loses the lap (`coveredOnce`). An
  edge that moves rests on the inner side near a corner (`movedBy`), or the
  corner's end would jump. A line once round the frame begins and ends in the same
  corner (`withoutSpurs`' `round`): it is no loop in it. A line that turns round a
  band's ends still needs its points between them, for a path that bends. After a
  change here compare the length and the longest stroke of every look's lines with
  the last release, on straight, bent and closed paths. A body or a blade of
  plasma that is round all round is swept along the path as it is (`across`), not
  along the shortened edges.
- **A look runs on past the last icons** (`DecorationJob.extended`) straight, but
  at a spiral's inner end in its own curve, where straight on is its next turn
  (`runOn`). The ends of an arc nearly round are joined; a spiral's never are:
  they lie side by side (`endsMeet`).
- **A material laid along the panel** (`grain: "along"`, element `frieze`) runs
  along it on every edge, as a frieze does; it lay across an upright one. Each
  piece of the path paints as far as the middle of the turn to the next one,
  and what lies nearest comes last (`drawAlongBand`): on a triangle, a star, a
  spiral, a Möbius strip or a ring of up to six icons later pieces painted
  over other sides, whose picture and grain jumped there. The pieces are worked
  out once for a picture (`BandPath::cut`), and only those that are seen on a
  shape are painted. The path comes to it with all its digits: a turned row of
  two icons has a line so short that rounded ends gave it another direction.
- **Finer pictures** (`DecorationBaker.finer`): a flat look is lit at twice the
  size it is shown and averaged (`ArchDock::averaged`), below a scale of 1.5. A
  small one at once; a larger one is shown plain first and replaced when the
  finer one is there (`refining`); a loop of more than 16 million pixels stays
  as it is.
- **Right-click on a bar's widget** opened the dock's menu on every Arch Dock
  bar: Plasma opens that of the first widget it finds under the pointer, and
  the dock lies under the whole bar. It now has a mask with the other widgets
  left out (`dockMask`), those that are buttons on the panel too.
- **The window of the buttons' colours** keeps the bar shown like a popup, but
  is no menu (`barSettingsOpen`, `menuOpen` in the dock's `main.qml`): Panel
  Studio's profiles do not wait for it to be closed.
- The buttons that have come out go when the bar moves the one they belong to
  (`HiltButtons.leaveBehind`).
- **Testing**: Plasma's session module acts on the real session over the system
  bus, even from a private desktop. The buttons are only ever clicked with a
  stand-in for it, on a desktop without a system bus.

Tests: `test_whatStandsOnAHiltIsAPartOfIt`,
`test_theHiltIsLongerForAnotherPiece`, `test_buttonsComeOutOfAHilt`
(tst_DecorationScene), `test_iconsStayOffAHilt` (tst_PanelScene),
`test_thePowerButtonOpensTheOthers`, `test_aSinglePowerButtonIsItself`,
`test_powerButtonsTakeIconsOfOnesOwn`, `test_powerButtonsTakeAnotherOrder`,
`test_powerButtonsTakeColoursOfOnesOwn`, `test_theButtonsWindow`
(tst_BarView), `test_theyTakeColoursOfOnesOwn`,
`test_eachIsAPictureOfItsOwn`, `test_oneMovesUnderThePointer`,
`test_theyComeOutAsChosen`, `test_aShootGrowsOutOfTheWood`,
`test_theScrollGrowsWithThem`, `test_theGrownScrollIsWhole`,
`test_theOneTheyComeOutOfStaysFree`, `test_theGrownScrollGoesWithTheLight`,
`test_theWindowsMeetOnAPixel`, `test_theFirstHidesNoBar`, `test_someHoldToNothing`,
`test_aBroomHasThemOnItsBrush`, `test_onlyATreesReachPastTheBar`,
`test_seenThroughAsOne`, `test_picturesStaySolid`,
`test_noLightLiesUnderASign` (tst_PanelButtons), `test_aWaveEndsInTheTip`
(tst_DecorationScene), `test_aWaveIsSeenOnce`, `test_plainFirstThenFiner`
(tst_PanelDecoration2D), all of tst_ContourLines, `aFriezeRunsAlongThePanel`,
`aThickBandShowsNoLineInItsPicture`, `aRodRunsOnWhereItsEndIsHidden`,
`test_theyGoWhenTheirButtonIsMoved`, `test_theKeyboardLetsGoOfThem`
(tst_BarView), `test_aBladesButtonsAreDrawnOnce` (tst_PanelDecoration2D),
`averagedPicturesStayWhereTheyAre`,
`aCutOutPictureEndsAtItsSides`, `lightRunsOverWhatStaysAsItIs`,
`aShadowIsGoneBeforeTheWindowEnds` (DecorationLightingTest),
`aShootIsOnePieceWithItsTrunk` (DecorationLightingTest), `whatAnIconsPictureShows`
(IconModelTest), `dockWindowsAndBarPopupsFollowTheirRules`
(PanelWindowCapabilityTest).

## Bug scan of the changes since 0.1.1-57 — 2026-12-25

The changes since the release were read four times more for faults, part by
part, each finding checked by a second reader. The first time 37 were real, the
second time, with the corrections in, 17, the third time 13 and the last time
4, none of them common; all but one are corrected (the slower saving path of a
saved profile's panels waits). Two crashes were found and corrected besides.
The bars' rows were then read five times more, with further corrections, some
of faults older than the release; the last reading found nothing.
The whole test set, 168 tests, passed at the first try on the released code
(dd87e02; the tagged commit 3e152ee adds only the change list), on three
machines that draw in software. Released as 0.1.1-58 on 25 December 2026 (tag
v0.1.1-58), signed with arch-dock-update-1, latest and immutable on GitHub;
checks in the audit folder's `evidence/PACKAGE-58/`.
Worth knowing when changing this code:

- **Resting collapsed.** A panel that rests collapsed hides from windows only,
  so its record says `dodge` whatever was saved with it
  (`PanelDefinition::fromLegacyMap`); Panel Studio shows that without storing
  it (`SettingsEditorModel.settledValues`), so going back to Open gives the
  panel's own hiding back. A lightsaber can be taken off a panel that rests as
  its hilt, or one that only tried a blade in 3D: a look with no hilt that
  cannot collapse there opens the panel in the same step
  (`preparePanelSettingsDraft`, `opened`). `toggleAutoHide` turns such a
  panel's `dodge` on and off.
- **The icon theme.** `ArchDock::IconThemeWatch` tells when the system's icon
  theme changed; a launcher drawn on a hilt and a modelled icon are made anew
  then, as their name stays the same, and so is every icon cut into a solid
  (`IconCutter.iconThemes`, `IconScene`), whose saved picture is named by it.
  A launcher's icon that cannot be read is drawn as the start menu's own.
- **A flat decoration's loop.** Each frame of the loop is a job of its own, so
  other panels' decorations and 3D icons come between them, and is uploaded to
  the graphics card once: even and odd frames have a layer each. Of the body
  the present frame is drawn whole and the next one over it as it comes in;
  see-through bodies jumped otherwise. On a panel that is itself see-through the
  present one goes meanwhile, so that both together cover as much as one.
- **A hilt on a curved row** is found from the path as it is drawn now and
  turns with it (`DecorationScene.hiltOnPath`); on a closed row nothing of the
  band runs out past its ends, on an open one 2.5 half widths, on a bar none.
  Only a layout with two ends offers another side (`PanelScene.hasTwoEnds`).
- **A bar's row** (`plasma-bar-containment/contents/ui/main.qml`): the room
  everything needs is worked out in one go along the bar (`rowRoom`), never
  slot by slot: while the order changes, Qt keeps the old answer of some and a
  hole stays, and is then saved. What fills the free room gets whole pixels in
  proportion to the least it asks for (`fillLengths`). A move is reckoned from
  where the layout will draw everything, broken pixels and all (`planMove`,
  `freeRooms`), and what the plan leaves out, a group without icons, goes back
  behind what it stood behind (`withPieces`). Play any change here through with
  random drags before it goes in: that found faults which reading had missed.
- **A bar with a lightsaber**: everything in the row stands past the hilt
  (`leadOf`), and a spacer counts the room what follows it needs for that
  (`rowRoom`'s `pastHilt`). A launcher that would come first stands on the
  look's start piece, and the others stay where they are (`atStart`). In edit
  mode a bar that rests closed is open; a widget dragged holds it open
  (`barWidgetMoving`).
- **Nothing moves at rest**: a blade drawn in keeps no clock running, nor do
  the icons and stands in its hilt (`entriesInHilt`, `entriesMoving`), nor the
  stands of a panel that has none (`standsSeen`).
- **A holographic panel lies behind its icons** (`underStandsBias`), except on
  a Möbius strip, whose icons ride behind the band as well. Holographic stands
  are in the solid stands' colour, theirs where one is set, and beat with the
  Glow motion (`standHologramShine`).
- A 3D edge panel resting as its lightsaber's hilt drew itself sixty times a
  second for nothing: an icon's place was measured where its ride into the
  hilt had taken it, and the ride is worked out from that place, so the two
  never settled. Its place is now where it stands with the light out
  (PanelScene3D `restsAt`); at rest nothing is drawn.
- A bar whose icons stand last ended its look past the bar's end, where the
  window cut it off: the room the dock keeps after its last icon was counted
  as bar. `PanelScene.barRoomAtEnd` tells how much that is (also the empty
  place a parted odd group leaves, the former `barEmptyEnd`).
- Theme packages may carry the parts a launcher makes of a hilt (`launcher`,
  `opens`, the kind `icon`); the built-in lightsabers were refused by the
  package checks.
- **Textures and materials in 3D.** A material that reads a texture must be
  inside the `View3D`, also while nothing wears it. Qt Quick 3D counts the
  users of a texture: one outside the scene is never counted when it takes the
  texture and is counted off when it lets go, so the texture is freed under
  the others wearing it, and the next picture crashes
  (`changedLooksKeepTheirTextures`). A material given as a property's value
  counts as outside until a model wears it for the first time, so one whose
  texture changes is a child of its model instead (`IconStyle3D.bodyMaterial`,
  `standsMadeOfLightKeepThePanelsTexture`).
- **Pictures of items are taken with `ItemPicture.take`**, not with QML's
  `grabToImage`: that frees its answer at once, and when the item goes in the
  moment between the asking and the next frame, the drawing thread still looks
  at it (`aPictureOfAnItemThatGoes`). `ItemPicture.lightness` reads how light a
  bar's look is, in place of a hidden Canvas.
- **Looking for memory faults.** With
  `GLIBC_TUNABLES=glibc.malloc.perturb=165:glibc.malloc.tcache_count=0` freed
  memory is filled, so a use of it fails at once instead of now and then. The
  3D checks of `run-rendering-import-smoke.sh` run so.
- **What moves rests when it cannot be seen**: `PanelScene.entriesMoving` is
  false also while a closed panel's clip shows none of its icons, and the icons'
  own motions follow it (`sceneVisible`); a closed segment's look, a faded out
  panel's hologram and lights, and a 3D look without its texture rest too.

## A hologram keeps its look: colours, pattern, relief, motion — 2026-12-25 (after 0.1.1-57)

A holographic panel, its decoration and holographic stands are their look made
light. In Original colours, the default, each part is as coloured and as light
or dark as on the solid panel; its relief is raised and lit; what moves on the
solid panel (river, magma, lightning, plasma, a decoration's lights) moves on
the hologram. Another colour set (Hologram > Colours) tints the same pattern.

- One material for both. `LookMaterial` is the base of every surface the 3D
  scene draws itself (`FlowingSurface`, `PictureRelief`, `DecorationSurface`,
  `DecorationTube`, `PlasmaColumn`, `PlasmaStand`). With a `LookLight` (the
  colours, clock, flicker and glow of a holographic panel or of holographic
  stands) its shader works the surface out as it always does and hands the
  result to `asLight`. `HologramLookSurface` does the same for looks that a
  `PrincipledMaterial` draws (`IconStyle3D.values`).
- `optional3d/as-light.glsl` holds `asLight`, once. A custom material's shader
  cannot include a file, so CMake writes it into every shader that asks for it
  (`@ARCHDOCK_AS_LIGHT@`, `ARCHDOCK_LIGHT_SHADERS`); the installed module comes
  from the build folder for that reason.
- The light hides 84 % of what lies behind it (`lightCover`), so colours stay
  on a light desktop; the bodies drawn behind the light for that are gone, and
  so are the second copies of a decoration.
- Flat panels, bars and stands: `HologramEffect.keep` does it for an item's
  picture. Icons, a light of their own, are drawn as before
  (`HologramSurface`, `HologramSolid`, `HologramObject`, `keep` 0).

Tests: `hologramsKeepTheirLook` (solid and hologram compared square by square,
and moving), `hologramsKeepTheirColourOnALightDesktop`, `hologramsDrawAsLight`.

## A lightsaber's hilt slides along its panel — 2026-12-25 (after 0.1.1-57)

The viewer takes hold of a blade's hilt on the desktop as it is and slides it:
a twin blade's along the row, its two blades growing and shrinking; a single
one's from one end of the panel to the other. The same is in Panel Studio:
Panel decorations > Handle side (`panelDecorationHandleSide`: start, end) and
Handle place (`panelDecorationHandlePlace`: 0 to 1 along the panel).

- `PanelScene`: `hiltSide` and `hiltPlace` as set, or as the hilt is held
  (`hiltSlid`): `holdHilt`, `slideHilt`, `dropHilt`. Let go, `hiltPlaced` goes
  to the backend (`setPanelDecorationHandle`), whose
  `panelDecorationHandleSet` makes Panel Studio drop a place it holds
  unapplied: the hand did it last. On the dock `hiltGrip` takes the
  pointer; on a bar its own `hiltGrip`, the launcher in the hilt and a spacer
  lying over it (`takeHilt`).
- The other end: `DecorationScene.turned` swaps the decoration's start and end.
  The panel starts at its hilt, so with that at the end the whole panel runs
  back from there: `PanelScene.runsBack` lays the icons out from the last place
  (`segmentGeometry`'s `back`), each entry keeping its index, and a bar
  (`flipped`) counts everything from there (`along`, `nearEnd`) and turns only
  what is drawn into its own coordinates (`drawnAt`). Which places are left,
  right, top or bottom is `DecorationScene.lineEnds`.
- Along the row: a twin hilt parts the row after `hiltBefore` icons
  (`LayoutEngine.rowAlong`'s `before`). Along a bar
  `DecorationScene.hiltPlaceOnBar` puts it on free room, between two icons, or
  under widgets only where the bar has no room for its icons to part
  (`barRoomToPart`).
- Icons never stand on a hilt; of a bar's widgets only its launcher, and since
  0.1.1-58 the power widget and the user switcher (see the section on them).
- The sides are offered for a single blade on a layout with two ends, the place
  for a twin one on a straight row.
- Panel Studio's picture of a bar (`LivePanelPreview`: `barHiltRoom`,
  `barGroupPlaces`) leaves the hilt its room as the bar does: before the icons,
  after them, or between them.
- That picture is as thick as the bar grows (`drawnThickness`, `barWanted`,
  `barHoldsWidgets`; the host's rule is `BarLayout::grownThickness`). Test:
  `test_barPictureGrowsAsTheBarDoes`.

Tests: `test_aHiltAtThePanelsOtherEnd`, `test_theEndsOfALine`,
`test_whereAHiltLies`, `test_aHiltSlidAlongABar` (tst_DecorationScene),
`test_aRowPartedRoundASlidHilt`, `test_segmentsRunningBack` (tst_DockGeometry),
`test_aHiltSlidThroughARow`, `test_aHiltSlidToTheOtherEnd`,
`test_aBarRunsFromItsHilt`, `test_aHiltSlidAlongABar` (tst_PanelScene),
`test_barPictureKeepsItsIconsOffAHilt` (tst_LivePanelPreview),
`aHiltStandsWhereItIsSlid` (PanelWindowCapabilityTest).

## 3D holograms keep their colour on a light desktop — 2026-12-25 (after 0.1.1-57)

A hologram's light is added to what lies behind it. On a bright desktop the
holographic stands, a holographic 3D panel and its decoration burnt to plain
white, whatever their colour. Icons had been given a body for that
(`HologramInside`); now the others have one too, hiding 85 % of what lies behind
them, so their colours, lines and edges are seen on any desktop. On a dark one
they look as they did.

How: see the section above; every surface made light hides most of what lies
behind it.

Test: `hologramsKeepTheirColourOnALightDesktop`.

## The application launcher is a part of a lightsaber's hilt — 2026-12-25 (after 0.1.1-57)

On an Arch Dock bar wearing a blade of light, the application launcher's icon
is the hilt's end piece, or its middle on the twin blade, made as solid as the
rest of the hilt. Without a launcher there the hilt is as it was. Free panels
and those Plasma holds have no launcher.

- `DecorationCatalogue`: `hilt.launcher` (`at`, `size`) says where; parts
  marked `launcher` (`true`, `"whole"`, `"plate"`, `false`) are drawn with a
  launcher, with one whose icon holds together, with one in loose pieces, or
  without one only (`DecorationScene.withPieces`, `partsFor`). A part marked
  `opens` leaves nothing of what lies under it.
- `choices.hiltPieces` carries the icon to `DecorationBaker`, which reads it on
  the decorations' thread (`IconPicture`, shared with `IconModel`), puts one
  in loose pieces on a plate (`isOnePiece`; dark under a light icon,
  `lightnessOf`) and hands it to `bakeDecoration`: an element's `icon`
  "picture" has its outline and colours, "shape" (a symbolic icon) its outline
  alone, in the hilt's metal.
- `PanelScene.hiltPieces` comes from the dock; only the bar's own surface gets
  it (`surfaceDecorationChoices`), not its stands. `barLauncherPlace` tells the
  bar where the button stands. A middle hilt keeps no room for a menu at the
  bar's start. In edit mode a spacer over it shows only the bar's own
  see-through mark, not the full block Plasma's spacer draws.
- `DecorationJob.prepare` measures the decoration as without a launcher: its
  icon is higher than the hilt and would make the clock and the tray larger.

Fault, since bars rest collapsed: one with a spacer or a tray on it stayed
open once it had opened. The bar asked its widgets whether one is expanded, and
those shown whole in the bar always say so. `BarHost` knows which windows are
open and tells the bar (`BarWindow::setPopupOpen`, Bar.qml `popupOpen`).

The glow's outermost light ended at the 3D view's border with a step of 3.3 of
255 at full strength; `glow.frag` takes a trace (0.0004) off it: 2.0 (0.1.1-57:
2.3).

Tests: `test_whatStandsOnAHiltIsAPartOfIt`, `test_iconsStayOffAHilt`,
`aPartTakesAnIconsShapeAndColours`, `anOpeningClearsWhatLiesUnderIt`,
`whatAnIconsPictureShows`, `panelGlowShinesRoundThePanelNotThroughIt`.

## A round lightsaber on 3D edge panels — 2026-12-24 (after 0.1.1-57)

A 3D panel Plasma holds presses all it wears to a quarter of its depth
(`edgePlateThickness`) and tilts it, so a blade of light and its hilt look
flat there. Panel decorations > Shape (`panelDecorationShape`, flat or round,
flat unless chosen) offers the round one beside it.

- Offered on a 3D edge panel wearing a blade that comes out of a hilt
  (`wearsBlade` in PanelWindowSettings.cpp, `decorationHasHilt`); a flat panel
  and a free 3D one draw theirs as before.
- Round (`PanelScene3D.decorationRound`): drawn at its whole depth
  (`decorationThickness`) and without a tilt, which nobody would see on
  something round. Tilt is not shown for it (`edgeTilt` is 0).
- The hilt's parts are turned on a lathe: `ContourFrames.placedParts` gives a
  part shaded as a cylinder its middle line (`axis`), and the "lathe" profile
  in DecorationLighting.cpp makes it as high as it is thick, its two ends'
  edges rounded.
- An edge panel is looked at from very near, where a deep part far along it
  shows a long end wall. A round blade is looked at from five panel lengths
  farther (`cameraDistance`), the near plane moved with it (`clipNear`).

Tests: `latheTurnsAPartRound`, `test_aRoundBladesHiltIsTurnedOnALathe`,
`roundBladeIsOfferedWhereItShows`, `roundBladeTakesNoTilt` (decoration-3d-smoke).

## The 3D looks, animations and holograms cost less — 2026-12-24 (after 0.1.1-57)

A free 3D panel with a decoration slowed the whole desktop: every drawing of
it, 15 to 45 a second, held the graphics card for tens of milliseconds, and
KWin had to wait for it. Measured on a Radeon 610M in Release builds on a
private desktop, 0.1.1-57 and now; a window beside the panel draws 60 pictures
a second:

| | 0.1.1-57 | now |
| --- | --- | --- |
| Collective hull ring, card kept at 200 MHz: longest gap of that window | 50 ms | 18 ms (one picture) |
| Hull ring with holographic icons on holographic, turning stands: card busy | 47 % | 26 % |
| The same: processor | 26 % of a core | 18 % |
| The same: drawings a second | 45 | 30 |
| One drawing: hull / nebula / dragon scale | 8.5 / 6.8 / 7.7 ms | 4.2 / 3.5 / 4.6 ms |
| One drawing at High quality: hull / plasma blade / holographic panel | 12.8 / 12.8 / 11.8 ms | 7.0 / 6.1 / 8.0 ms |
| A collective hull made / a starship hull made | 1.9 / 0.4 s | 1.0 / 0.25 s |

- A decoration's solid had a triangle or more for every pixel it covers
  (100,000), and a card colours each triangle in blocks of two by two pixels.
  `lighten` (LightMesh.h, meshoptimizer) leaves 4,000 to 19,000:
  `DecorationBaker` `makeLighter`, no point further off than half a screen
  pixel, its outline kept within an eighth of that. The fold line and a
  blade's way into its hilt are kept as lines no triangle spans.
  `solidPoints` come from the solid as it was worked out (`ReliefMesh.places`).
- `decoration-surface.frag`: the shadow's steps end above the highest point
  (`reliefTop`), a wall's colours are read every second step.
- `PanelGlow`: each halving adds itself and all wider ones to the one before
  it, so the last pass reads one picture. An effect's pass may name only
  pictures declared before it: Qt 6.12 keeps the empty name of a buffer that
  has none yet, and the glow then has no halo.
- `plasma-column.frag` and `plasma-stand.frag` read their random numbers from
  `plasma-noise.png` instead of working out each.
- `HologramClock` moves on with a step of `MotionClock` while that runs
  (`carried`, `carry`): a panel with holograms and endless motions is drawn
  once for both. A panel without icons no longer ticks for icons' or stands'
  motions (`PanelScene3D.entriesSeen`).
- Making a decoration: the blurs and the distance transform in
  DecorationLighting.cpp go through memory a row at a time (`convolve`,
  `boxFilter`, `distanceInside`), to the bit the same as before.
- Fault, since holograms' solids glow: an icon drawn as a hologram burned
  white while its back was turned. Its glow's shell stood a little behind it in
  the icon's own frame, so in front of it once turned round. `HologramHalo`
  moves it along the line of sight now (`behind`, hologram-halo.vert), which
  also lays the glow evenly round the icon.

Tests: `lighterSolidLooksTheSame`, `test_hologramsStepWithTheEndlessMotions`,
`hologramGlowRisesWithItsSetting` (icons turned round, light past the icon).

## A changed setting is shown at once — 2026-12-24 (after 0.1.1-57)

One change in Panel Studio held its window for 0.35 to 0.9 s and a bar for as
long again; Apply took up to 1.5 s. Measured in Release builds on a private
desktop with one bar, before and now:

| | 0.1.1-57 | now |
| --- | --- | --- |
| Opacity on Panels > Appearance, Studio held | 0.90 s | 0.05-0.10 s |
| Apply there | 1.5 s | 0.13 s |
| Panels > Appearance opened | 1.1-1.35 s | 0.6 s |
| Icon size, one click, Studio held | 0.34 s | 0.18-0.20 s |
| Icon size, the bar's processor time | 1.05 s | 0.21 s |
| Studio with Appearance open and nothing done | 30-40 % of a core | 2 % |

- `SettingsRecord` (module ArchDock.Input) keeps a panel's settings so that
  each tells of its own change. `PanelScene`, the dock widget and Studio's
  picture read through it, so one new value works out again only what is drawn
  from it. The settings stand in a QML object with a property for each name
  (`SettingsKeeper`), which Qt finds at once; a `QQmlPropertyMap` goes through
  all of its names at every read. When more than 12 settings change together,
  the whole object is replaced and every reader is asked once.
- Studio's answers came with all 16 themes and their meshes, 1.35 of 1.4 MB.
  The text answers (`panelSettingsEditorSnapshotText`,
  `previewPanelSettingsEditorDraftText`) hold the worn theme alone
  (`themesOnRequest`); the sample cards ask for the rest once
  (`resolvedThemeDefinitionsText`) and are kept while the page is open.
- Studio stores one session for one change. The desktop panel gets it first;
  the picture in the window follows after 40 ms (`picture`, `drawPicture`).
- What Studio's windows mark `asynchronous` is made between frames now: the
  engine had no incubation controller, so all of it was made at once.
- A bare panel's places hold no icon item. The theme cards had three unseen
  icons each, whose hover motion never stopped. A card out of sight rests
  (`LivePanelPreview.resting`).

Tests: `settings-record-test`, `studioShowsAChangeOnceWhole`,
`textAnswersLeaveNothingEmpty`, `themeCardsResolveEachThemesOwnRenderer`,
`test_barePanelHasNoIconsToDraw`, `test_previewOutOfSightRests`.

## A blade of light rests as its hilt; bars feel the pointer on their icons — 2026-12-24 (after 0.1.1-57)

- Bars lost the pointer over their icons (since 0.1.1-54): the empty place an
  icon group has in the bar (`org.archdock.bar` main.qml, `slotHover`) had its
  own HoverHandler, and Qt gives hover to the topmost item with one and its
  ancestors only, never to an item lying under it. A bar resting collapsed
  closed as soon as the pointer reached an icon, and icons did not grow or show
  their names. The handler is off on groups; the bar tells the dock
  `barPointerInside` (Bar.qml `barHover`, round everything it holds) and
  `barWidgetOpen`. `tst_BarView` `test_theBarFeelsThePointerOnItsWidgetsAndInItsGap`.
- A panel that opens at a touch takes the pointer between it and the screen's
  edge too: a bar through its window (`wantsEdgePointer`, BarHost
  `coversGap`), a floating Plasma panel through `edgeGapHover`. With no Closing
  delay set, a panel that rests collapsed closes 300 ms after the pointer left
  (`closeGrace`).
- A decoration with a hilt (`hilt` in DecorationCatalogue.js, C++
  `decorationHasHilt`) closes into it: `PanelScene.bladeCollapses` keeps the
  surface's own motion open and draws the blade back (`bladeClosed`,
  `openBlades`), so at rest the hilt is seen whole, where it stands on the open
  panel, with the widgets and start menu that stand on it. The light comes out
  once the hilt has been seen for 160 ms. This is offered in 3D as well:
  `ThemeCapabilityProfile::decorationMechanisms`. The choice of a mechanism, an
  axis and a reveal handle is not shown for these decorations.
- `DecorationLayer` ends the hilt's shadow softly at the mouth while the blade
  is in (`shadowEndOf`); it was cut there with the picture.
- A panel resting collapsed is seen while no window is over it: Auto-hide is
  not offered beside it, and becomes Dodge windows on Apply (`restsInSight`).
  `aPanelRestingCollapsedIsSeenAtRest`.

## Bug scan: more than 270 faults corrected — 2026-12-24

Every area of the program was read for faults and each finding proved in the
source before it was changed; the corrected program was then read a second
time in full (21 more) and a third time by what a person does with it (27
more), a fourth by the order of events, live changes of looks, installing and
extreme numbers (19 more), a fifth by what the documents promise, the texts,
rare pairs of settings, bad input and what is done around Arch Dock in Plasma
(51 more), a sixth by the way from the released version, everyday use,
running for weeks and what is done in two places (15 more), a seventh by
Panel Studio's states, bars, every layout's numbers, updating and what
happens when a start or a change is cut short (27 more), and an eighth by
those last corrections, the first hour, hiding and displays, folders and
drops, profiles and presets, and what a scene keeps (14 more); a ninth, of
that round's corrections alone, found 4. Pictures of every shape in every look
showed 4 more, and a tenth reading, of the last corrections, 5 rare ones.
Looking at opened folders with every layout then showed 10 more, some of them
seen in everyday use, and the reading before them 2 rare ones. The list with
each cause and check is `docs/repairs/BUG-SCAN-2026-12.md`. The
whole test set, 167 tests, passed at the first try on the released commit
(23b9afa), on three machines that draw in software. Released as 0.1.1-57 on
24 December 2026 (tag v0.1.1-57), signed with arch-dock-update-1, latest and
immutable on GitHub; checks in the audit folder's `evidence/PACKAGE-57/`. The
package smoke against 0.1.1-56 stopped five times at faults of the tests
before it passed: a staged icon theme with a cache older than any folder in it
makes Qt look up every icon file by file, and Panel Studio then takes 14 s to
open instead of 1-2 (`run-plasma-lifecycle.sh` renews it each time);
Plasma ends its edit mode when it hears that the windows are back, which may
still be the word of the edit mode before; and after a change of theme an icon
can be pressed for a moment where the new platform's front then covers it
(both `visibility-window.py`). What later work needs to know:

- Placement and Plasma: a Plasma candidate that cannot be rolled back keeps
  its token (`candidate-rollback-failed`), and the next pass finds it by that
  token; a record without one is made again only once Plasma says no panel
  names it. Records keep the screen's name beside its number. A new panel's
  token is saved before Plasma is asked (`host-creation-unanswered`), nothing
  is taken for lost while Plasma loads its desktops (the last pass comes
  again), a dock showing another content type is given the saved one, and a
  trial that cannot be put back holds up only its own panel.
- Free panels: a panel moved by hand is saved where it comes to rest, after
  any push (widget -> `freePanelMoved`), so profiles, a panel put back and
  Panel Studio use that place. The folder preview cache keeps the newest 1000.
- Popups: a window list still open is attached anew when another icon opens
  it; it keeps an attachment throughout, as it would hide without one.
- Bars: an order changed in Panel Studio or by a profile also rewrites the
  bar's Arrangement (`reorderedArrangement`), moves on the bar itself do not;
  a widget brought back with Plasma's Undo is added to the record again
  (`widgetRestoredByUser`).
- Scene: a parted group closes up once whenever the icons, the widgets'
  wanted lengths or the bar's set length change (`barHiltContent`,
  `barSetLength`) and is placed again. A hilt does not part spiral, grid and
  floating rows (`DecorationScene.partsRoundHilt`): the decoration is drawn
  without its hilt there (`wornOn`). A Radial band whose ends are joined
  starts at the arc's middle (`DecorationJob.extended`).
- Decorations: a bake that arrives after a setting changed is dropped.
  `surfaceLightness` is measured again when the decoration's colours, the
  panel's picture or the look's palette change, and after each bake.
- 3D icons: a flat panel's solid is taken anew when the picture's resting
  layout changes (`solidLayout`: icon size, tile icon size and offsets, style
  insets, tint) and has stood still for 120 ms; hover and press scaling do
  not retake it. Its saved picture is named by that layout and by the program,
  so panels, bars and Panel Studio never write over each other's. A picture
  without a made object shows the flat picture, then its own cut relief
  (`refreshSolid` asks the model itself, not a binding).
- Rest: flat panels' stands (`SteadyPhase`) and the attention pulse
  (`RunningIndicator.seen`) rest while the panel is hidden or covered.
- `SceneRotationController` advances by the time that has passed. The flat
  looks' moving light runs along `lightTrack()`, closed on closed shapes, a
  polygon's sides cut into about 72 short stretches in all. In
  `flowing-surface.frag` the second layer has two whole repeats per repeat of
  the first and drifts one per loop.
- A panel lost while an update or a profile change holds Arch Dock still is
  remembered (`m_nativePanelRecoveryHeld`) and put back when that ends
  (`resumeHeldPanelRecovery`).
- Screens: windows and bars are matched by the screen's name
  (`WindowItem::outputName`, `WindowWatcher::screenIndexOfOutput`,
  `BarHost::screenIndexOf`), as Qt numbers the screens anew when one goes.
  `handleScreensChanged` asks Plasma again which edges its own panels hold,
  and ends a trial (`endPresetTrialOf`) when `synchronizeScreenAssignments`
  changed the stored settings of the panel it runs on.
- Folders: `FolderContentModel::snapshot` reads and sorts all names in the
  order asked for (`FolderOrder`) and describes only the first 48;
  `resolveChild` looks at the one child itself. `FolderExpansion` and
  `FolderTrack` make their children from the list of ids, so new pictures
  alone keep them. `FolderTrackHost.noticePlace` puts the line of a long
  folder beside its contents, or leaves it out where there is no room.
- Folder openings are measured as they are drawn, not by a cell shrunk with
  its distance: on a 3D panel's plane an item's icon, tile and stand get
  smaller farther away (the child's `IconScene` is scaled as a whole), its
  name does not. `childrenApart` says whether two items cover each other,
  `restingPlaces` where they rest; `folderShapePlanned` sizes the Möbius band,
  the ring (`grow`, `besideFolder`) and the grid (`gridAt`) by them at the
  place where the shape ends up. `folderCircleGap` is the distance of a ring's
  two circles; a flat ring short of room, and an edge panel's, bring the
  second one as near as the items allow (`nearerCircle`). Behind the middle of
  a tilted ring the second circle's names stand above their icons
  (`ringNameAbove`, `ringMiddleY`). A child answers the pointer on its icon,
  stand and name (`onFolderChild`), and in the empty room beside its icon only
  where no neighbour stands. What must be on the screen and off the panel
  counts names at their full size too (`cell`, `heldByScreen`); the folder
  itself does not count (`restBounds`).
  Along the dock the spacing starts anew for each folder and widens only while
  items cover each other (`FolderTrackHost.layAlong`).
- On a plane the search for a way out of the folder runs twice (`haste` in
  `folderShapePlanned`): first each way is given up as soon as it cannot fit
  the screen, and only if none fits is every way worked out to its end, where
  the items may cover each other a little rather than leave the screen
  (`apart`). The desktop waits for this, so the 3D view is asked as little as possible.
  Panel Studio does not offer the layout `arc`: a saved one opens Along the
  dock on a free panel with a curve, else as a fan.
- Network drives: whatever asks the file system for an address the user chose
  asks `NetworkDrives::answers` (or `pathExists`) first. A path on no network
  drive is told by its text; a drive is asked in a thread of its own for about
  a second, then counts as away until `answeredAgain`. After a late yes it is
  asked once more: one that had to wake up is quick then and is back, one that
  is slow each time stays away. A drive that stays away is asked again after
  15 s, then half as often each time, down to once in 5 minutes.
  A drive mounted anew at the same place is asked anew at once where the
  mount has another number, else at the thread's next try. Where one mount
  holds the shares of many servers (an indirect automount, gvfs) each share is
  asked about by itself. An opened folder asks for every entry before it reads
  anything of it (`NetworkDrives::entry`), all its drives and gvfs shares at
  once (`askInside`). An automount point is neither asked, which
  would mount it, nor looked at, which waits for a mount under way, until it
  is opened. While a drive in an open folder is away the opening asks for its
  contents again for 15 s (`folderRefresh` in the applet).
  The pictures of icons and panels are not asked this way yet.
- When the active panel is gone, `PanelRegistry::fallbackActivePanelId` picks
  Bottom if it is there, else the first panel shown, else the first there is.
- An icon that reaches behind a 3D panel's camera has a rectangle without a
  size, far from every point (`unseenEntryRect`, `entryBehindCamera`); the
  others keep their places.
- `PanelWindow::quit` takes the stop record back when a profile change makes
  it refuse, else Arch Dock would not start at the next login.
- Sizes: a profile's pictures up to `ThemePackage::MaximumPackageAssetBytes`
  (256 MiB) in all; `ConfigurationBackup::MaximumBytes` (512 MiB) must stay
  above it, since a profile is applied only with a backup taken.
- Layouts: the size of a turned layout is that of the turned box, so icons
  and surface are laid out in the box as it was before turning
  (`LayoutEngine.unturnedBox`, `plainWidth`, `plainHeight`). Panel Studio's
  drafts replay the icon size last, after a thickness that changes it too.
- An edge panel's or a bar's cell is `LayoutEngine.edgeCellSize(iconSize)`,
  the icon and 8 px; Spacing is the gap between cells alone.
- The dock knows its hovered icon by its number: `DockEntry.holdsHover` gives
  it anew when the icon's number changes, and only the icon that has the hover
  ends it (`dropHover`). `FreeEntryPolicy.placeBefore` finds the place of an
  icon let go from the neighbours' directions, each by its nearness.
- A pinned file's own icon settings are kept by its path with links left as
  they are (`IconEntryIdentity::forFreeUrl`); those older records keep under
  the link's target are found (`formerForEntry`) and move with the next change.
- Saved records carry `magnificationReachChosen`; without it a reach of 2.4 is
  the old default and becomes 1.
- A panel that goes while a trial runs on it ends the trial
  (`presetPreviewHostGone`), also at the next recovery. While one runs, the
  panel's own icons, seat and bar widgets are refused (`presetTrialRefusal`).
  `PresetApplication::preparePanel` takes a worn `panelDecoration` off, unless
  the trial's own changes choose one, and the theme where the preset has none.
  A preset without a renderer tier brings its preview's where its theme cannot
  be drawn the panel's way. A refused field is named in
  `updateDraft`'s answer (`errorField`), and a way to close that the look does
  not have as `presentation-mechanism-unavailable`; Panel Studio drops those
  changes (`refusedChanges`) and tries the others again.
- What stands on a bar and the record agree again after a refusal: a refused
  drag is taken back (`BarCorona::takeBackMove`), and a widget removed with
  its own menu during a trial leaves the record once the trial is over
  (`m_widgetsRemovedInTrials`), unless Undo brought it back in that trial.
- `heldPlasmaPanel` holds only for a widget that has a panel, so an Arch Dock
  widget added by hand leaves the Plasma panel it stands in alone.
  `removePanelOfWidget` and `moveEdgePanelIntoBar` take the asking widget's
  number and refuse a widget other than the stored one
  (`isWidgetOfPanelCopy`: a panel made with Clone Panel). A bar's own dock
  sends -1; a numbered widget naming a bar is a copy.
- `SettingsPopup.endAudition` loads the panel's saved settings whenever a trial
  is over and the editor still holds its draft (`auditionDraftLoaded`).
- `DockModel::hydrateDesktopEntry` takes name and icon from the desktop file
  (the user's own copy of it first); the stored icon stands in only where that
  names none. `KSycoca::databaseChanged` rebuilds once, 200 ms after the last
  signal, and publishes only a change. `DockModel::withUsersCopy` gives the
  user's own copy of an installed desktop file (not one with Hidden=true);
  what is started and what free and Empty panels show go through it
  (`openedUrl`), stored addresses stay. `applicationsChanged` comes once per
  burst, and `PanelWindow` raises `dockRevision` once when a panel with its
  own entries holds a desktop file.
- `moveEdgePanelIntoBar` saves the widgets and their settings in the record
  before the Plasma panel is removed, with that panel's token under the key
  "dock" of `barWidgetSettings` until the bar is made; a later try takes them
  along when the panel made anew holds the dock alone.
- While the registry is blocked Panel Studio shows
  `CapabilityModel.savedPanelsProblem`, `showPanelSettings` opens it although
  no panel is known, and every blocked load is logged.
- `segmentGeometry` gives a segment without icons no length once the bar has
  named its places and any segment has icons; a place without room is neither
  a bar's first nor its last (`takesNoRoom`).
- An ellipse's icons stand at equal lengths along its outline
  (`ellipseSamples` in LayoutEngine.js, `ellipseHeight` 0.62 there and in
  PanelIconCapacity.cpp).
- `standLookDrawn` (PanelWindowSettings.cpp) says which look a stand's picture
  is really drawn in; a stand's look colour and background are offered only
  where that look reads them. Flat stands in the panel's look use
  `panelLookColour` and `panelLookBackground` while their own are at their
  defaults.
- On a free flat panel `panelIconCount` leaves the seated icon out while the
  worn decoration has a seat (`decorationHasSeat`, kept in step with
  DecorationCatalogue.js by the test `decorationSeatTakesAnIcon`); taking the
  icon out of the seat of a full ring lets the ring grow.
- `explainRefusedDrop` also says how many more items fit. The `QuitRefused`
  notice is sent for a profile being applied, or an interrupted one waiting,
  as well as for an update.
- While the saved panels cannot be read (`PanelRegistry::persistenceBlocked`)
  nothing is published about bars: `barHostRecordsJson` answers an empty
  string, not `[]`, and the login entry stays.
- `freePanelMoved` notes a hand move made while Panel Studio's draft of the
  panel shows (`StudioDraftHost::movedByHand`); Apply saves the place.
  `ProfileApplyTransaction::Operations::applied`, not called when a profile is
  taken back, drops what a draft had stored of the panels' places.
- Under a decoration a 3D panel's own look rests
  (`PanelScene3D.panelLookSeen`), unless a theme's entry parts or stands of
  another look still wear its texture. A decoration's clock runs only while
  its loop plays or its light animation reaches a light it has
  (`lightsAnimated`, `DecorationScene.standsLit`); Panel Studio's two rows
  follow `DecorationScene.animationShows`.
- Panel Studio offers Reflections only where something mirrors: a 3D panel,
  3D icons, or an icon style's own reflection layer, the panel's or that of
  one icon (`GlobalRenderer` in `PanelWindowSettings`).
- Tests: `two-screens-test` is new; `free-panel-profile-test`,
  `switched-off-panel-test`, `panel-window-capability-test`,
  `tst_DecorationScene`, `tst_PanelDecoration2D`, `tst_PanelScene`,
  `tst_IconScene` and `tst_SettingsEditorModel` each gained the faults' own
  checks.

## 3D decorations' side walls — 2026-12-23

- `reliefMesh` gives a wall's foot its own map coordinate, as far inside the
  outline as the wall is high (`roomInside`, less where the band is thin), so
  the surface maps run on down the wall as if folded over the edge. With
  `wallsTurnBack` (`DecorationScene.scene`: a part "between" or at the
  "icons", or a line of widgets) a wall has a middle row and its foot is back
  at the edge.
- A wall's `edgeRound` is 1 plus how much of it wears the folded maps; a
  part too thin for them keeps the evened-out colour of its edge.
  `decoration-surface.frag` reads the maps sharp there and on the flat
  underside, with the relief's grain and the lights.
- Stands: `decoration-stand.vert` folds the piece over the stand's edge
  (`standFold`: top's height, depth over width, how far in a side may read).
- Tests: `DecorationLightingTest::mapsRunOnDownTheWalls`,
  `tst_DecorationScene::test_wallsTurnBackUnderOrnaments`.

## Reflections switch, hologram glow, projector light — 2026-12-23

- `showReflections` (Icons > Appearance, "Reflections") reaches the 3D scene
  as `reflections` (`PanelScene` scene parameters, `PanelSurfaceLoader`) and
  is the only thing that decides whether something is mirrored. In
  `PanelScene3D` every material passes through `mirroring()`: off takes the
  mirror light away and makes metals fully rough (kept metals, so they stay
  dark); on keeps the roughness at `mirrorRoughness` or more, so that a lamp
  is a soft patch and never a dot. The water's mirrors need it as well.
- Our shaded materials (`straight-on-surface`, `icon-surface`,
  `picture-relief`, `flowing-surface`, `decoration-surface`,
  `decoration-tube`) take `reflections` 0 or 1 and finish in
  `POST_PROCESS()`: on, their light stays at or below white unless the
  surface shines by itself, so a glow never spreads a mirrored lamp; off,
  only the matt light is kept. `SPECULAR_AMOUNT = 0` alone does not do that:
  Qt 6.12's custom materials still add the lamps' mirror light.
- A holographic icon is drawn in this order at every angle (`depthBias`):
  its solid's back, nearly black (`HologramInside`), its light, and its glow
  behind it (`HologramHalo` in a slightly larger shell of the solid, as
  bright as Glow intensity says). The glow so shines round the shape and not
  through it, and the drawing stays visible. The flat card's glow is shown
  only until the icon's solid is cut.
- Medium quality draws with MSAA, which reads a shader's inputs a little
  outside the triangle at its edge. `pow()` of a value just below nought is
  not a number, which the glow turned into a black line: `hologram-light`
  and `hologram-beam` clamp their height, `hologram-object`, `-solid` and
  `-surface` their rim. `hologram-light` reads its rays twice across each
  pixel.
- Tests (`RendererCapabilityTest`, edge-panel-3d-smoke):
  `reflectionsAreOnOrOff`, `projectorLightOnlyAddsLight`,
  `hologramGlowRisesWithItsSetting`.

## Plasma as a gas in 3D — 2026-12-23

- `DecorationCatalogue` marks the middle layers of the five blades
  `plasma: true` (a theme file may too, `ThemePackage`). In a solid scene
  `DecorationScene.scene` takes those strips out of the surface and gives
  their centre lines as `plasma` (`colour`, `core`, `finish`, `lines`); a
  blade with nothing but plasma then has no surface maps. Flat panels draw
  the strips as before.
- `DecorationTubes::addPlasma` makes one round tube along each line, 1.25
  times as thick as the blade, closed ones without a seam
  (`DecorationSolid`, part `plasma`). Its vertices carry the place along the
  tube in radii and the round section's axes.
- `PlasmaColumn` (`plasma-column.frag`) works out each pixel's line of sight
  through the round section and how near it comes to five threads, lines
  whose place in the section changes by smooth noise along the tube and in
  time (Max, "Optical Models for Direct Volume Rendering", 1995; hashes by
  Dave Hoskins, MIT). It covers what is behind it by its depth and is
  blended with its alpha multiplied in. `PlasmaStand` draws the same on the
  round stands.
- `halo` is Panels > Glow, 0 to 1: from the brightest thread alone to all of
  them added up, above 1, which the view's glow spreads.
- As a hologram the column wears `hologram-surface`, as every other part.
- Tests: `DecorationLightingTest::plasmaIsARoundColumn`,
  `tst_DecorationScene`, `ThemePackageTest`,
  `RendererCapabilityTest::decorationsStandAsSolids`.

## Plasma blades: opening and hilt — 2026-12-23

- `DecorationCatalogue`: `hilt` (`at` start or middle, `mouth`, `cap`) on the
  five blades. `DecorationScene.blades` tells where each blade leaves its
  hilt; `bladeRide` moves and sizes an icon or a bar's widget riding one.
- `PanelScene.hiddenAway` is set by the host (`DockWindowPolicy`, the
  window's `concealed`, a bar's own hiding); `bladesOut` runs 0 to 1 after a
  pause of 160 ms, in 380 ms. `DecorationLayer` cuts the blade's piece at
  the mouth and slides it out; in 3D `decoration-surface.vert` does the same
  to the blade's vertices.
- A middle hilt parts the row: `LayoutEngine.metrics` (`hiltRoom`) and
  `segmentGeometry` (`hilt`), as long as `hiltRoomAt`. In a bar
  `placeBarHilt` looks for free room (`DecorationScene.freePlace`), then
  under the widgets, and parts the nearest group of icons only in a full
  bar: `barGroup` tells with `hiltAt` and `hiltExtra` where the group opens
  and by how much, so that the hilt stands in the middle of the opening with
  any number of icons. On an open path (Arc, Semicircle, Fan, Radial) the
  icons close up beside the hilt until they touch before any is hidden, and
  PanelIconCapacity (`decorationHiltReach`) counts the same places. A vertical
  curve grows with its icons, and by the hilt's length where there is one, a
  flat Möbius strip's lobes start past it (`lobeTravel`; five icons or fewer
  on a very small strip may still touch it), and a 3D ring's centre line
  starts at the top (`hiltAtTop`), where the icons part. The plasma's lines
  stop at the hilt (`clearOfHilt`). A bar starts its first icons after a hilt
  at its start
  (`barHiltSpan`), and its menu cap is as long as the hilt's end piece.
- `covers` on a decoration's part keeps the light from shining through it.
- `measureSurfaceTone` waits until the blades are out and leaves the hilt
  out of the measure.
- An item whose `Kirigami.Theme.inherit` changes while it runs gets black
  text from Plasma's theme: the dock and bar keep it false and set
  `textColor` themselves.
- Tests: `tst_DecorationScene`, `tst_DockGeometry` (`test_aHiltPartsTheRow`,
  `test_aHiltPartsOneSegment`, `test_aFullVerticalCurveKeepsTheHiltClear`,
  `test_aFullMobiusStripKeepsTheHiltClear`, `test_aTurnedRowStaysInItsBox`),
  `tst_DockWindowPolicy::test_onSpan`,
  `tst_PanelScene` (`test_iconsStayOffAHilt`,
  `test_aPartedGroupStandsClearOfTheHilt`), `tst_PanelDecoration2D`
  (`test_aBladeComesOutOfItsHilt`,
  `test_aHiddenPanelsBladeOpensAsItShows`).

## Lighter Arch Dock after 0.1.1-56 — 2026-12-23

- Glow: `PanelGlow` (an `Effect` on a plain `SceneEnvironment`) in place of
  `ExtendedSceneEnvironment`'s, after its method: the same Gaussian weights,
  threshold and B-spline upscale. Only the halvings that Glow reach asks for
  are drawn (3 to 7, two passes each); they are added up from the widest down
  (since 2026-12-24), and the last pass reads one picture. Per frame on a
  Radeon 610M: the ring with three
  stands 17 -> 13.5 million cycles, a holographic ring at full reach
  67 -> 24. Against the old glow at one moment of the clock, pictures differ
  by a mean of at most 0.015 of 255 steps.
  All its passes are one shader (`glow.frag`, `part`): Qt 6.12's
  `QSSGRhiContextPrivate` files finished pipelines by the address of their
  shader and never drops one whose shader is gone, and an effect's shaders go
  each time a view has no effect left. With a shader for each pass, a glow
  switched on again was drawn with another pass's in up to half of the views
  (`RendererCapabilityTest::aGlowSwitchedOnAgainIsItself`).

- Icons' solids: `IconCutter` (ArchDock.Decorations) runs `IconSolid.js`
  through `IconJob.js` on the decorations' thread, ahead of the decorations
  waiting there (`DecorationWorker::Soon`), and keeps the last 48 by
  picture, relief and globe. `IconCutSolid` and `IconModel` are both an
  `IconSolidSource`; `IconModelGeometry` draws either. With Icon relief
  Modelled nothing is cut while the made object is still being looked for.
- Meshes worked out in QML reach the graphics card as packed numbers:
  `MeshShape.qml` over `MeshGeometry` (ArchDock.Decorations3D) in place of
  Qt's `ProceduralMesh`, which took a JavaScript object for every vector.
  `PanelScene3D` gives one shape to all stands (`standShape`), one to their
  light shells (`standShellShape`) and one to alike bubbles
  (`bubbleShape`). Qt 6.12's `ProceduralMesh` hands tangent and binormal
  over the other way round; `MeshShape` keeps that, so reliefs are lit as
  they were. Pictures before and after are the same to the pixel, apart
  from the looks that move with time.

- Docks: `main.qml` takes an answer to `panelRendererConfiguration` and
  `dockEntriesForPanel` over only when it differs (`sameAnswer`).
  `PanelWindow::announceRevisions` sends every revision;
  `notifyDockAndEntriesRevision` sends the two that belong together in one
  message, which a dock answers with one refresh.

- The 3D scene's Loader (`PanelSurfaceLoader`) is asynchronous once the
  panel has been on screen for a second in its window (`seen`); one just put
  up, or still in the built-in look, builds it at once.
- `PlatformGeometry.platformFor(key)` keeps the last four platforms by shape
  and recolours them (`recoloured`); `PanelScene3D.platformMeasured` measures
  a platform's corners again only for another shape.
- `SteadyPhase` is a motion that never ends; all run on `MotionClock` (33 ms
  steps while `HologramClock.pointedAt` is 0, else each frame): the 3D
  looks' flow and breathing, both stands' motions, the float, a skin's
  overlay and a baked platform's glow.
- `DecorationBaker::makeSolid` works out the solid's levels on the worker
  and empties the surface's `cover`, `rise` and edge maps once its mesh is
  cut.
- Fifteen seconds after the last job or mesh `DecorationWorker` lets its
  scripts and the materials' pictures (`forgetMaterialPictures`, by
  `whenTidied`) go and hands the freed memory back (`malloc_trim`, 4 to 5 ms in
  plasmashell, on the worker's thread). Only the 3D edit's handles are
  pickable: for every pickable mesh Qt keeps a tree of its triangles (12 MB
  for a decoration), and nothing else asks Qt what lies under a point.

## Profile fixes after 0.1.1-56 — 2026-12-23

The owner's four profile faults of 1 December. Piece 28: `ProfilePage.qml`'s
box follows `selectedIndex`; Qt's `ComboBox.setModel` sends the box to its
first row after the page's own index binding has already run, so the binding
is made again in `onModelChanged`. `SettingsPopup.performProfileAction` sets
`profilePage.selectedId` to the profile a create, duplicate or import made.
Tests: `tst_ProfilePage::test_theBoxShowsTheProfileTheButtonsActOn`,
`PanelWindowCapabilityTest::studioPicksTheProfileJustMade`.
Piece 29: `setPresetFreeHostGeometry` takes a `FreePanelSize`
(`FreeGeometrySettle.h`). `ItsOwn`, the default, takes the size the widget
grew to once the geometry holds still, 400 ms after the command at the
earliest; `Kept`, for a panel put back as it stood (a failed preview or
profile, a Studio draft), waits for the size it had and accepts another only
at the end of the wait. `ProfileApplyTransaction::Operations` has two
optional operations: `leaving` (a panel whose owner has removed its widget
or Plasma panel, `PanelWindow::removalUnderWay`: a removal report that is
not one to put back and names the record's own token) and `place` (free
panels placed again once a free panel the profile leaves out is gone, as
Plasma keeps two widgets off one place). A leaving panel's host is neither
captured, reused, restored nor removed; `ProfileManager::withoutLeaving`
leaves it out of Create, Save and the count of free panels to make (a
built-in edge panel is kept hidden), and one the profile leaves out has its
settings kept to bring back. `tests/FakePlasmaDesktop.h` plays Plasma's
desktop: Arch Dock's own scripts run in a `QJSEngine` against widgets that
grow, keep off each other and outlive their removal. Tests: ctest
`free-panel-profile-test` (`aProfilePutsItsFreePanelBackAsItStood`,
`aFreePanelBeingRemovedIsGoneForProfiles`), `FreeGeometrySettleTest`,
`ProfileApplyTransactionTest`, `ProfileManagerTest`.
Piece 30: the removals waited for outlive a stop of Arch Dock
(`PendingRemovalStore`; see "Panels are not lost" below). Tests:
`pending-removal-store-test`,
`PanelWindowCapabilityTest::aRemovalOutlivesAStopOfArchDock`.
Piece 31: `SettingsPopup.editedPanelName` reads `selectedPanelId` before the
draft. As the window opens, that property's own binding is first worked out
from here, and its change handler loads the draft (`loadEditor` sets
`editorSession`); read after the draft, it changed what the name had just
been read from. Test: `closedStudioIsReleased` fails on a binding loop.

## Panel Studio after 0.1.1-56 — 2026-12-23

Piece 32, side-edge alignment names: `panelSettingsEditorFields` names the
alignment options of a panel on a left or right edge by `edgeEnd`, Top or
Bottom, for the drafted edge, and lists them from the top down; the values
stay `start`, `center` and `end`. A panel Plasma holds starts at the bottom
there, a bar at the top. Test: `sideEdgeAlignmentsNameTheirPlace`.
Piece 33, drafts undone: `previewPanelSettingsEditorDraft` drops Studio's
draft when `draftKeepsPanel` says it leaves the panel as saved. Studio sends
every setting it shows, also those the record does not hold, at their
defaults; the old comparison took those for changes. They are now written
into a copy of the record first. Test: `draftsUndoneLeaveTheDesktop`.
Piece 34, very wide screens: `kNativePanelMaximumDimension`
(`PanelPlacement.h`), now 16384, is the one bound for a panel's width,
height, thickness, length limits and offset, in the schema
(`LongestSide`), the placement, an edge's plan and what is taken from
Plasma. The longer limit of a panel that fits its content stays 4096
(`kNativePanelFitLimit`), so Plasma's panels are not written again, and is
the screen's side where that is longer. Panel Studio's settings: a length
goes up to the screen's side as before; a thickness, a free panel's sizes
and a bar's offset go to 4096, or to the screen's side where that is longer.
Tests (ctest `wide-screen-placement-test`, one screen 6000 px wide):
`plasmaPanelsOnAWideScreenAreAskedForTheirOwnSpot`,
`aWideScreensPanelsReachItsWholeSide`.

## Edge-panel fixes after 0.1.1-56 — 2026-11-30

The owner's list of 30 November: all 45 faults of
docs/repairs/EDGE-PANEL-CHECK-2026-11.md, in twelve pieces (report:
docs/repairs/EDGE-PANEL-FIXES-2026-11.md). Piece 1 (fault 1): while the dock
holds a Plasma panel's background off (`heldPlasmaPanel` in
plasma-dock-widget main.qml), a `WindowInputShape` (ArchDock.Input) gives the
panel window the whole window as its mask, applied again on every size
change; Plasma 6.8's `PanelView::updateMask` reads `geometry()` right after
the asynchronous `setDesiredSize` and, with no background, never measures
again. New `WindowInputShape.clearsWhenReleased` (default true, as bars and
OverflowHost use it); the dock sets it false so letting go leaves the
whole-window mask for Plasma to replace (libplasma places popups by
`mask().boundingRect()`), and `releasePlasmaPanelBackground` lets go before it
restores the hints. Tests: the "Growth fixture" step of
window-interaction-smoke (fails on the old widget),
`RendererCapabilityTest::windowInputShapeLetsGoAsAsked`.
Piece 2 (faults 2, 9, 10, 25, 37), PanelScene3D edge branches: stands are
slanted along the row (`edgeRowSlant`, per entry `edgeSlope`/`edgeSlant`,
`PlatformGeometry.slantParts`/`eulerDegrees`; `mesh-stand-panel-N` and
`mesh-stand-frame-N` take turn and stretch, the inner node the other turn),
fitted to the plate (`edgeStandFit` -> `pedestalShownSize`), the lying axis
from the plate's real face (`pedestalAxis`), icons on stands placed away
from the screen edge (`edgeOnStand`, `edgeStandMiddle`, `edgeAway`,
`PlatformGeometry.pedestalExtentsToward`), the lens as drawn
(`edgeLensDrawn`, `edgeLensSeen`, `edgeOnSight` clamped by `edgeAhead`).
Icon bodies sit in `mesh-icon-straight-on-N`/`-turn-N` (shear about
`restSpot.z`, `PlatformGeometry.straightOnTurns`; free panels too since
2026-12-23); `StraightOnSurface` (optional3d, shaded CustomMaterial) is the
bubble glass and the 3D icon's `litMaterial`; `straightOnSlide` undoes the
shear's normals in it and in IconSurface/HologramSolid/HologramObject
shaders.
Pictures in the scene's own materials (measured on OpenGL and Vulkan,
2026-12-23): Qt Quick 3D turns a picture taken from an item the right way
up, and divides its colours by its opacity, for its built-in materials
alone, so our shaders do both themselves (`straight-on-surface.frag`,
`hologram-surface.vert`, `hologram-solid.vert` with `fromItem`, false for a
flat panel's saved picture). Smaller versions (mipmaps) of an item's picture
exist only when the item makes them (`mipmap: true`; the Texture's
`generateMipmaps` does nothing there), and custom materials read them only
when the Texture says `generateMipmaps` and `mipFilter` too (`glyphTexture`).
That division gives "not a number" where the picture is fully clear. A
see-through built-in material keeps it on some drivers (llvmpipe; not on a
Radeon), a solid one on all tried, and a bloom spreads one such pixel over
the whole panel in white. So flat icons and tile cards are `PictureCard`
(`StraightOnSurface` with `seeThrough`, and `unlit` for icons), the sky of
`LookComposite` is never below 1/255, and `glow.frag` reads the scene
through `sound()`. Tests: `edgeIconMaterialsMatchTheBuiltInLook`,
`clearPicturePartsDoNotGlow`. Hover: the seven
`!edgePanel` gates of f2eeb96 lifted; `edgeAlongPadding` caps the glow room
along long edge views at the texture limit. Tests: ctest
`edge-panel-3d-smoke` (RendererCapabilityTest
`edgePanelIconsKeepThePointerAsTheyMove`, `edgeStandsStandUnderTheirIcons`,
`edgeIconsAreSeenStraightOn`, `edgeIconMaterialsMatchTheBuiltInLook`), five
helper checks in tst_PlatformGeometry, free-ring guards in
`tileBubblesPlacementAndOrbitRenderUnderRhi`.

Piece 3 (faults 3, 4): `src/model/PanelEdgeSize.h` (header only:
`isSideEdge`, `isTopOrBottomEdge`, `edgeTurnsAcross`, `sizesNeverTurned`,
`keepThicknessAcrossEdges`) turns width and height when the edge changes
between top/bottom and left/right: a size left out or sent as stored is
carried (width := stored height, height := stored width), one set to
another value is kept, and a change giving both sizes with either set anew
keeps both; a stored record whose thickness is over 256 and more than its
length (never turned, from before) is left as it is, so moving it back
heals it, except on Plasma's own edits (`sizesForNewEdge`): Plasma lets a
panel be as thick as half the screen across it, so there the sizes Plasma
shows are kept and the old thickness is read on the edge left, as for any
panel. Called first in `PanelWindow::preparePanelSettingsDraftOn` (the
Fit-content and icon-size rules then read keys on the new edge; a carried
length does not end Fit content; a healing move reads the old thickness on
the new edge), in `applyNativePanelPlacementDraft`,
`PresetApplication::preparePanel` (the preset's own values against the
trial's Edge), `syncRegistryFromLegacySettings` and the first-run legacy
import in `PanelRegistry::load`. Panel Studio turns its own full draft
(`SettingsEditorModel.setPanelEdge` from `SettingsPopup.setFieldValue`,
with the same never-turned check on the saved baseline; `rebase` drops
sizes turned with an Edge change a newer one replaced). Fault 4:
`DockWindowPolicy.overlayWanted` takes the panel's Visible
(`configuration.visible`; undefined counts as on), so a switched-off
Plasma-held panel draws its dock in its Plasma panel for as long as it still
has one (piece 18 removes it at once; it stays, hidden, only where Plasma
refuses that).
Tests: PanelSettingsTransactionTest `movesAcrossKeepThicknessAndLength`,
PresetPreviewSessionTest `anEdgeChangedInATrialTurnsThePresetsSize`,
tst_SettingsEditorModel `test_edgeMovedAcrossTurnsWidthAndHeight`,
PanelWindowCapabilityTest `edgeMovesKeepThicknessAndLength`,
`studioEdgeMoveKeepsTheThickness` and the switched-off block of
`dockWindowsAndBarPopupsFollowTheirRules`, PanelRegistryTest
`migratesLegacyBottomPanelSettings` (sizes), tst_DockWindowPolicy
`test_aSwitchedOffPanelDrawsInItsPanel`, and visibility-window.py
`switched_off_panel_gives_its_edge_back` (end of the content matrix in
folder-interaction-smoke). studioTruthMatrix's side-edge base now has the
bottom panel's sizes turned. Noticed, not fixed: a preset trial moves an
existing panel to the preset's own edge.

Piece 4 (faults 5, 7, 19, 29), one rule for what reaches past an edge panel
(plasma-dock-widget main.qml): `reachesPastPanel = standsOrHolograms ||
growthReachesPast || panelGlowsPast`, the last two under `pastPanelAllowed`
(settings answered, a bar, or a Plasma panel on its saved edge per
`Plasmoid.location` and not baked2.5d). `growthReachesPast` uses
`DockWindowPolicy.iconReachPast` on `gateThickness` (held in Plasma's edit
mode) with the widest tile (`tileReach` from the delegates' `restReach`),
Magnification, `MotionChannels.maximumScale` x `maximumTurnReach` and the
hop. It feeds `overlayWanted` (see-through window, `OverflowHost`) and
`barReachWanted`. Where no window reaches past (`growthKeptInPanel`), DockEntry
caps the hovered icon (`growthRoom`, `MotionChannels.magnificationWithin`
with `IconScene.restReach`), limits its hop across the panel
(`heldHopRoom`), and PanelScene measures hops against the panel's band
(`motionKeptInPanel`); 3D edge entries use the flat cell's allowance.
`OverflowHost.dockLayer` clips along the panel only when growth alone
reaches past (`clipsAlong`); a right-button MouseArea in the dock content
(only while hosted) calls the panel's `ContainmentItem.openContextMenu`.
Fault 19: `PanelScene.panelGlows` (settings only, mirroring PanelScene3D's
material/texture rule; hologram panel; segmented edge panels too, since
piece 7; not segmented free rows),
`PanelSurfaceLoader.glowHalo/glowScale` (the effects' 8-64 px blur, from the
looks' own drawn conditions), `edgeGlowBounds` united into `drawnBounds`
(round the decoration when one is drawn), `roomPastPanel` and
`hostWindowRect` from main.qml, `edgeGlowFade` + the loader's
`glowFadeHolder` (procedural look and decoration layer moved into it) with
`shaders/window-fade.frag`: a 3 px fade before Plasma's window's inner edge
on a hiding flat panel. Fault 29: `PanelScene.edgeIconRoom`
(`pedestalHeadroom` round `contentBounds`) in `drawnBounds` for Plasma-held
edge panels. Fault 5: `VisibilityStatus.plasmaCut`, SettingsPopup
`plasmaCut`, `plasmaCutRows` (Behavior, Pedestals, Icons > Hologram),
action "move-into-bar" -> `moveEdgePanelIntoBar`. `BarHostSupervisor` starts
from `canHideByQt()` (QtBuildCheck) until a bar host answers. Tests:
tst_PanelScene, tst_DockWindowPolicy, tst_MotionChannels, tst_IconScene,
tst_DockEntry, tst_OverflowHost, tst_VisibilityStatus; PanelWindowCapabilityTest
`studioSaysWhatPlasmaCutsOnAHidingPanel` and wiring pins; RendererCapabilityTest
`edgeGlowFadesWhereNoWindowReaches`, `edgePanelGlowAgreesWithTheView`, the
hop-disc-bottom-25 row; visibility-window.py `grown_icons_past_the_panel`,
`glowing_panel_reaches_past` (content matrix), `native_point` telling a
see-through strip's edge by its long side; window-interaction-smoke's
fault-1 step runs with Magnification off.

Piece 5 (faults 6, 8, 12, 13, 44), the edge popup (FolderExpansionHost +
FolderExpansion, laid out by `LayoutEngine.expansionGeometry`); free panels'
openings unchanged. Fault 6: `folderCurvePitch`, `smallRingSteps`,
`smallRingRadius`, `ringChordFit` shared with `folderShapePlanned` (moved
unchanged); `expansionRing` (the free small ring at the first size fitting the
popup's room, giving way for very large items) and the ring branch of
`expansionGeometry` (box = cells unless the ring is windowed;
`geometry.ring`); FolderExpansion `roomHeight`, `ring`/`travels`/`ringTrack`
(`folderTrackLayout`, travel `-pathOffset`) and an opacity read from the point
alone. Fault 13: `fanAtSmallest` (shared), `fanHold`, `fanRadius`, the
`fanOpening`/`fanClearance` options (`pathOpening`, `pathAcrossCentre`) sized
to `roomHeight`, `expansionPath` shrinking a short view's fan about the
folder, `acrossCentre` in `expansionPathPoint`; the host's `fanOpening` and
`fanClearance` from `dockReaches` (`panelScene.pedestalHeadroom`);
PanelWindowSettings offers Fan opening on edge panels and bars (inactive with
Grid, Ring, Möbius). Fault 12: cells hold `standAbove`/`standBelow`/
`standWidth` plus the stand's motion (`PlatformGeometry.pedestalMotionReach`,
whose `pedestalMotionAmount` IconScene's stand layer now reads); the popup's
IconScene takes `tileSettings`/`standAppearance`, its icon at
`standLayout.above`, the name under the stand as drawn, no opening rise on
stands; main.qml passes `folderStandsSeenAt(panelScene.standSeenAngle)` and
`panelScene.appearance`. Fault 8: `FolderExpansion.layOut()` before
`attach()` and a shown popup's `visualParent` set again (`edgeHeld`). Fault
44: WindowPreviewHost `anchorItem` and a line along the edge as its
`visualParent` (a screen's longer side either way, the point across).
Tests: tst_DockGeometry, tst_FolderExpansion, tst_WindowPreviewPopup (live
Wayland rows in rendering-import-smoke), tst_PlatformGeometry;
PanelWindowCapabilityTest `studioFolderShapeRows` (edge part),
`edgeFolderPopupsTakeTheirSettings`, the truth matrix; RendererCapabilityTest
`standSeenAngle` guard; visibility-window.py folder steps (top-panel Fan with
stands, stands on every edge, side placement, Ring), window list step,
piece 4's moved-panel step counting the dock leaving the see-through window;
window-interaction-smoke TIMEOUT 180.

Piece 6 (faults 16, 18, 31, 32, 33, 34, 35, 39), what Panel Studio offers on
edge panels and bars; free panels' rows unchanged unless named.
`PanelWindow::panelSettingsEditorFields`: fault 16 counts every Empty panel
as taking drops (`droppedContent`), so its drop and folder rows (and piece
5's Fan opening) are offered, native dialog and profiles too; fault 31
offers Notifications and Launch feedback on an Empty panel (free too) while
`holdsOwnApplication` (PanelWindowEntries: a desktop entry file that is
there, or an application id the model knows) and Indicators on edge
Launcher content (`applicationContent`, not free, not Empty); fault 18
offers ProceduralSurface `appearance` on a 3D edge plate
(`!freeHost && generatedPlatform`), keeps Lightning's rows on Appearance
there (the `panels-3d` section move only for free 3D), and SettingsPopup's
`reset-3d-material` skips settings the panel is not offered; fault 32 hides
`glowIntensity` for Neon and Aurora on a flat edge band (`bandWithoutLight`:
PanelProcedural2D draws no halo on a band, Aurora's light is its curtains);
faults 34 and 35 widen the edge 3D set to `scene3DCameraPitch`,
`scene3DQuality`, `scene3DIconElevation` (SettingsPopup's edge 3D page picks
Tilt and Render quality; Pedestal height on Pedestals > 3D while Auto, its
maximum 1.2 on edges); fault 33 drops `!isNativePanel()` from
`previewShowsHoverAnimation`; fault 39 reads hiding choices from the
candidate's own record (`nativeVisibilityCapabilities(definition)`),
`ProfileManager::profilePanels` lists `edgeHost`, and SettingsPopup's
`profilePanelBar` and the trial's `auditionStatus.temporary` decide the
bars-cannot-hide line; the "Visibility detail" and "Placement detail" notices
are left out in profile mode (the empty results kept there read as problems).
A refused draft names its field (`PanelSettingsTransactionOutcome::errorField`,
in the map only when set); `SettingsPopup.refreshProjection()` drops a pending
change refused with `unavailable-panel-field` and projects the rest again, so
neither a setting an outside change took away nor a flat setting still pending
when 3D is switched on blocks Apply.
`holdsOwnApplication` counts desktop entries of `Type=Application` only. Found with fault 34: under an edge panel's near camera
a stand reaching toward the viewer was seen larger than its outline and
covered its icon (Auto columns, and columns at a great Thickness):
`PlatformGeometry.pedestalReachSeen` takes the outline through that camera
(the row's slant as `edgeOnSight`; NaN for a stand within a tenth of the
camera's distance, which keeps `standFootLift`), measured at the stand's
motion's extreme so the icon stays still while the stand moves, the entry's
`edgeStandLift` the larger of it and `standFootLift`, and
`PanelScene3D.autoColumnHeight` holds an edge panel's Auto column at 1.2
(taller it is seen as a spike off the screen). Tests: PanelWindowCapabilityTest
`studioFolderShapeRows`, `emptyFreePanelShowsItsBehaviorPage` (edge part),
`emptyPanelsOfferNotificationsWhileHoldingApplications`,
`launcherEdgePanelsAndBarsOfferIndicators`, `edgePanelIn3DOffersItsOwnSettings`
(was `edgePanelIn3DOffersItsTiltAlone`), `edgePanelIn3DWearsItsOwnPanelpaper`,
`studioEdgePanelIn3DShowsItsPanelpaper` and `edgeAutoStandsIn3DOfferPedestalHeight`
(also natively in runtime-ui-interaction-smoke), `edgeBandsOfferNoNeonOrAuroraGlow`,
`studioPreviewPlaysHoverAnimations`, `studioEdgePreviewPlaysTheHoveredIconsAnimation`,
`studioEdge3DPreviewPlaysHoverAnimations` and `studioEdge3DPageOffersRenderQuality`
(real graphics, edge-panel-3d-smoke), `profilePanelsOfferTheirOwnVisibilityModes`,
`newPanelTrialsOfferTheirBarsVisibilityModes`, `studioEdgePagePictures`
(pictures only); RendererCapabilityTest `edgeStandsStandUnderTheirIcons` step G,
`edgePanelDrawsAtItsRenderQuality`, `edgePlateWearsItsPanelpaper`;
tst_PanelScene `test_edgeBandDrawsNoLookGlowForNeonOrAurora`; tst_PlatformGeometry
`test_edgeStandReachSeenThroughTheNearCamera`; the truth matrix's `forbidden.edge`
no longer lists the three edge 3D settings.

Piece 7 (faults 17, 20), Panel Studio's preview of edge panels and segmented
edge panels. `LivePanelPreview.edgeHost` ("plasma" or "bar", from SettingsPopup's
`editedPanelIsBar`) draws an edge panel or bar as the applet does: the
record's `screenEdge`, its thickness (`panelThickness`, a bar's
`surfaceSpanThickness`, `barVertical`), the dock's row (`dockRow`: cell,
padding with Magnification and motion room, scale 1, angle 0), a flat
picture fitted to `edgeShownArea` (`sceneShiftX/Y`), and `naturalHeight` for
SettingsPopup's `previewCardHeight`; `previewMode` is read from the candidate.
`PanelWindow::contentEntries` (holds own entries: `freePanelEntries`, else the
shared dock's) feeds the Segments field (`studioSegmentEntries`), Apply's
ownership check and the preset audition; `addStudioPreviewEntries` puts
`previewEntries` in Studio snapshots and projections of an Empty edge panel or
bar without a Segments field (3D, skinned) that holds items, which
SettingsEditorModel's `rendererCandidate` draws. PanelScene: `edgePanelBand`
includes segmented scenes, `lookAlongPanel` (bar or band) keeps the surface
and the glow, segments get `panelLookUnder` (PanelSegment draws only a Solid
background then), and `segmentedDecorationLine` (first to last icon middle, or the middle of an
empty end segment with no background of its own)
reaches PanelDecoration2D as `geometry.decorationLine` (`straightPath`).
SettingsPopup `plasmaHeldPanel()` offers "Surface motion on hover" only for
Solid segments on Plasma-held edge panels. Tests: PanelWindowCapabilityTest
`studioPreviewDrawsEdgePanelsAsTheyAre`, `studioPreviewFollowsTheDraftedEdge`,
`studioPreviewDrawsProfileAndTrialPanelsOnTheirEdges`,
`studioEdge3DPreviewStandsOnItsOwnEdge` (real graphics, rendering-import-smoke),
`emptyEdgePanelSegmentsHoldTheirOwnItems` (with a source guard),
`studioSegmentsListAnEmptyEdgePanelsOwnItems`,
`studioPreviewDrawsAnEmptyEdgePanelsOwnItems`,
`studioPreviewOfASkinnedOr3DEmptyEdgePanelDrawsItsItems`,
`studioSegmentMotionOnlyWithABackgroundOfItsOwn`, `studioEdgePreviewPictures`
(pictures only); tst_LivePanelPreview's edge picture tests; tst_SettingsEditorModel
`test_previewEntriesWhereSegmentsAreNotOffered`; tst_PanelScene's segmented edge
tests and glow rows; tst_PanelDecoration2D
`test_aSegmentedEdgePanelWearsItsDecorationFromItsFirstIconToItsLast`;
folder-interaction-smoke `segmented_panel_draws_its_whole_look`.

Piece 8, fault 41: `panelSettingsEditorFields` stops an edge panel's or a
bar's `iconSize` at the candidate's thickness less 8 (its band; never below
the size it has), as free panels stop at `panelMaximumIconSize`; SettingsPopup
gives the row a plain description on edge panels and bars. Test:
PanelWindowCapabilityTest `edgeIconSizeStopsWhereThePanelHoldsIt`.

Piece 8, part 2 (fault 40): the dock widget's `fillsPlasmaPanel` (a Plasma
panel, `configuration.dynamic === false`) sets `Layout.fillWidth/fillHeight`
and a minimum of a square, while its implicit length stays its row's own
(scene less `edgeLengthExtra`), so Plasma's panel keeps the length set for
it. The scene's `panelLength` is the representation's length less
`madeDecorationAlong`, taken on the next event after a size change
(`settledLength`). PanelScene `edgeLengthSet`, `edgeLengthFit` (the row's
scale where it would not fit, linear in the scale, measured with
`fitPadding`, the padding taken on the next event) and `edgeLengthExtra`
(the flat surface runs the length, `contentX/Y` half the extra; segments,
the seat's fallback and `segmentedDecorationLine` take the offset).
`madeDecorationAlong` is the decoration's room as last made (PanelDecoration2D
measures `reach` against `madeWidth/madeHeight`, the box it was made for). The
widget's `tileReach` is `tileReachNow` taken on the next event: whether icons
reach past the panel decides their room, which their tiles read (a circle
since piece 4 that fault 40's changes made fire). LivePanelPreview passes
the draft's Width (Height on a side) less the decoration's room while Fit
content is off. Tests: tst_PanelScene `test_edgePanelSetToALengthRunsItsLookAlongIt`,
`test_edgePanelSetToALengthDrawsALongRowSmaller`, `test_aLengthActsOnPlasmaEdgePanelsAlone`;
tst_LivePanelPreview `test_edgePanelPictureRunsASetLength`,
`test_decoratedEdgePanelPictureRunsASetLength`; folder-interaction-smoke
`length_set_panel_is_the_dock_all_along`.

Piece 9, part 1 (faults 36, 45): PanelProcedural2D `bandRunsDown` (a band,
`layout === "vertical"`) draws a side band in its own frame, a bottom band
turned a quarter clockwise: the polished edge moved to the band's right, the
slab depth to its left, and `paintPicture`'s repeats (pictures, River,
Magma) laid in the turned frame. Horizontal bands and free panels draw the
same commands as before. Tests: tst_PanelScene
`test_sidePanelPictureRunsAlongTheBand`, `test_sidePanelLookIsTheBottomPanelsTurned`,
`test_onlyASideBandIsTurned`.

Piece 9, part 2 (faults 11, 14): PanelScene `flatStandsWearDecoration` no
longer leaves out edge panels and bars (the piece at the decoration's own
half-width, as on free panels); PanelWindowSettings `standsWearDecoration`
hides the stands' Colour and Opacity there (`freeHost || (!folder &&
!threeD)`: an opened folder's stands and a 3D edge panel's keep theirs);
main.qml gives a bar's widget icons the bar scene's `standPiece`.
PanelRegistry: a bar has no generated platform, so it is not offered 3D and
`true3d` resolves to its flat look. Tests: PanelWindowCapabilityTest
`edgeStandsWearingTheDecorationHideColourAndOpacity`, `barsAreNotOffered3D`;
tst_PanelDecoration2D `test_flatEdgeStandsWearThePanelsDecoration`.

Piece 10, part 1 (faults 24, 25a, 25b): PanelScene's entries carry
`scenePanelDecorated` (`decorationDrawn`); DockEntry passes `panelDecorated`
to its IconScene, set by main.qml on edge panels and bars (and on a bar's
widget icons) and by LivePanelPreview off free panels. main.qml's
`dockContent` takes a `containmentMask`: on a free panel the area drawn past
its box (`drawnArea`), on edge panels and bars
(DockWindowPolicy `pointOnDock`: the box, or the overflow's shown
rectangles while `collapseProgress` is 0), so `panelHover` holds over a
hanging hologram. PanelScene `entryShownRects` on a 3D edge panel joins the
projected icon with the entry's place in the row (`baseEntryGeometryAt`)
instead of a copy moved by the flat raise. Tests: tst_DockEntry
`test_iconOnADecorationStandsBare`; tst_PanelDecoration2D
`test_entriesAreToldThePanelWearsADecoration`; tst_DockWindowPolicy
`test_pointOnDock`, `test_pointingAtWhatHangsPastThePanelStaysOnTheDock`;
RendererCapabilityTest `edgeHologramsFloatAwayFromTheEdge` (shown
rectangles); PanelWindowCapabilityTest `dockWindowsAndBarPopupsFollowTheirRules`
(the main.qml lines).

Piece 10, part 2 (fault 23): PanelScene `normalEdge` (`freeHost ?
placementEdge : screenEdge`) goes to LayoutEngine's `entryGeometry` and
`segmentGeometry` in place of `placementEdge`, so an edge panel's entries
take their outward normal from the panel's real screen edge: Jump hops into
the screen and window lists are anchored on the desktop side on top and
right panels (the dock still lays the row out as a bottom or left one, so
no icon moves; folder openings place themselves by `screenEdge` already).
IconScene moves the running mark to the top on a top panel and to the right
on a right one by its anchors' margins (no anchor is switched on an edge
change). Tests: tst_PanelScene
`test_edgeEntriesPointAwayFromTheirScreenEdge`,
`test_freePanelEntriesKeepTheirOwnOutwardSide`; tst_IconScene
`test_runningMarkSitsAtTheScreenEdge`; RendererCapabilityTest
`edgePanelIconsKeepThePointerAsTheyMove` and visibility-window.py's window
lists now expect the real edge's outward side.

Piece 10, part 3 (fault 22): DockEntry `nameBesidePanel` (set by main.qml
off free panels) turns the in-scene `QQC2.ToolTip` off and, after
`Kirigami.Units.toolTipDelay` while the icon is hovered (not dragged, no
window list), loads `NameTipHost`: a `PlasmaCore.Dialog` of type Tooltip,
`outputOnly`, its location the panel's edge, attached to an
`EdgeAttachLine` through the icon's pointer area (the line along the edge
that keeps Plasma from moving a popup to the screen's middle, now shared
with `WindowPreviewHost`). Tests: tst_DockEntry
`test_nameStandsBesideAnEdgePanel`; tst_WindowPreviewPopup
`test_nameTipStandsOnItsEdge`; PanelWindowCapabilityTest
`dockWindowsAndBarPopupsFollowTheirRules` (the main.qml line).

Piece 11, part 1 (faults 38, 43): SettingsPopup's `desktopEditedPanelId`
(the selected panel while the Studio is shown, not in profile mode, on a new
panel's page or while an update holds the settings) calls PanelWindow
`setStudioEditedPanel`, cleared when the Studio closes; the backend
publishes `studioHoldsShown` in the panel's renderer configuration and
`heldShown` in the bar host's records. The dock widget
(`DockWindowPolicy.holdsPanelShown`: in a Plasma panel, switched on, the
backend running) raises its Plasmoid status to NeedsAttention while held,
since Plasma keeps a hiding panel shown while a widget asks for attention,
and gives the saved status back after and on destruction; when the backend
leaves the bus it forgets the hold it was given, so a backend coming back
holds nothing until it says so. BarHost locks a held bar shown
(`locks.editMode`) and lets every bar go when the backend leaves the bus
(also for bars read from a file, as in the tests). Outside Plasma's edit
mode and the panel's own settings (`userConfiguring`), the dock holds its
Plasma panel's `appletRequestsInhibitDnD` (found by
`DockWindowPolicy.panelDropSwitch` up the item's parents; held again after
Plasma's task manager lets it go; let go on leaving and on destruction, the
dock's own reference cleared first so it does not take it back), so the
panel ignores drags the dock does not take: Plasma checks it when a drag
enters. Tests: PanelWindowCapabilityTest `studioHoldsTheEditedPanelShown`
(another panel, a new panel's page, a profile's copy, an update's hold and
a closed Studio hold nothing; the bars' host is told of each change);
BarRecordTest `heldShownIsReadFromTheRecord`; tst_DockWindowPolicy
`test_holdsTheEditedPanelShownAndItsDropsOff`; bar-host-smoke (a held bar
stays shown; it hides when a stand-in for Arch Dock leaves the bus);
visibility-window.py (the auto-hiding panel "bottom", on the right edge in
that session, stays shown while the Studio edits it; a drop with Accept
drops off, the dock drawn in Plasma's own window (no Magnification, hover
animation, stands or glow) so that Plasma's panel lies under it, is refused
and adds no launcher; in Plasma's edit mode, with Add Widgets open
(`toggleWidgetExplorer`) and with the panel's own settings open
(`showConfigurationInterface`; Plasma 6.8 opens them inside its edit mode
and closes them when it ends, so no test here can tell `userConfiguring`
apart) the dock lets go of the panel's drop switch, read where Plasma
reads it; a stand-in widget beside the dock, `org.archdock.test.dropswitch`,
lets the switch go as Plasma's task manager does after its drags and finds
it taken back at once; no real drop is made in edit mode).
With it, the owner's mark on its picture: a Solid segment deeper than its
Plasma-held edge panel was cut flat at the panel's window and the screen's
edge. PanelScene's `segmentAcrossRoom` (where `edgePanelBand`) is twice the
distance from the scene's middle to the nearer side of `hostWindowRect`
across, at least `panelThickness`, and 0 (no limit) where no window is
known, as in Panel Studio's preview, which keeps drawing it whole at its
own depth; it is given to each PanelSegment as `acrossRoom`, which draws
its Solid background (`segment-own-background`) no deeper than that,
centred, and holds any segment's swell to `acrossRoom / drawnAcross`
(`shownScale`), so one that fills its room does not swell. The
dock widget now gives `hostWindowRect` wherever the dock is drawn, also
while OverflowHost hosts it: measured on `representation`
(`panelWindowRect`), which stays in Plasma's window, less the scene's place
in `dockContent`, the dock's item laid exactly over the widget, in the
panel or in OverflowHost's layer; the glow fade reads it only where no
window reaches past. Free panels and bars are given no room and draw as
before. Tests: tst_PanelScene
`test_solidSegmentDeeperThanItsEdgePanelIsDrawnWhole` (also the swell held
to a deeper window's room, a shallow segment's whole swell, and free and
bar scenes in a shallow window); tst_LivePanelPreview
`test_deepSolidSegmentPreviewDrawnWhole`; visibility-window.py (the
folder's deep segment in a hiding panel's own window and in the clear
window, the measured window checked against KWin's geometry of Plasma's
panel window).

Where the panel's window really stands along its edge: KWin centres a
layer-shell panel in the room the panels on the other edges leave, while Qt
keeps the place Plasma asked for (a right panel beside a bottom one: y 40
against 68). `WindowWatcher::nativePanelState` gives KWin's x and y in the
answer to `nativePanelHostState`; main.qml keeps the difference
(`nativeAlongShift`, by `DockWindowPolicy.alongShift`; reset on another
panel, edge or screen, asked again at every change of KWin's panel windows),
and `OverflowHost.alongShift` lays the dock, its layer and its input places
by it.

Piece 11, part 2 (fault 28): the Profiles guard (`operations.guard` in
`PanelWindow::profileOperations()`) counts only the entries of
`m_panelInteractionGuards` whose panel still has a
`runtimePanelDefinition`, and `PanelWindow::forgetPanelInteraction` drops a
panel's entry (announced through `visibilityRevision`, as a cleared report
is) when its record goes (`reportRemovedPanel`), when Bottom, Top or Side
is hidden because its Plasma panel was removed (`checkRequestedRemovals`),
and when a profile's panel set leaves the panel out (`operations.commit`),
so a panel brought back under its own number holds nothing it held
before. A report for a panel without a record was already refused. Test:
PanelWindowCapabilityTest `profilesWorkAfterABarIsRemovedInEditMode` (a
bar in edit mode holds Profiles; removed with Remove Panel it holds nothing
and a late report is refused; a record removed without Remove Panel holds
nothing; brought back by a panel-set transaction, the bar holds nothing;
the profiles and kept copies it makes are dropped again). No test checks
the calls in `checkRequestedRemovals` (run by no test) and
`operations.commit` (run by profile-matrix-apply, whose first apply leaves
Bottom, Top and Side out, without a check of what it forgets).

Piece 11, part 2 (fault 26): the constructor's window-change re-decision
calls `PanelWindow::decideCoverPanelHiding` (PanelWindowNativePlacement.cpp)
for each panel. A Plasma-held Hide-for-maximized panel whose interaction
guards are held is left as Plasma has it when the windows alone would hide
it (`nativePanelVisibilityDecision(..., withGuards = false)`); a reveal the
windows ask for still applies. `reportPanelInteractionGuards` calls
`panelLeftAlone` when a panel's guards all clear: the panel joins
`m_panelsLeftAlone`, and `m_panelLeftAloneTimer` (400 ms single shot, the
bars' `ConcealDelayMs`) runs `decidePanelsLeftAlone`, which waits again
while a recovery runs or a Panel Studio settings adoption is under way
(`m_nativePanelRecoveryActive`, `m_settingsTransactionAdoptionActive`), and
while `profileBusy()` leaves the set to the profile manager's `changed`
hook. `reconcileNativePanelVisibility` resolves with `coverController` set
(`supportedModes` stays as the watcher allows), so without the
`WindowWatcher` a cover panel is decided on the windows known and the saving
Always-visible fallback is not taken for it; called with `followingWindows`
(by `decideCoverPanelHiding`: a change of the windows, or a panel left
alone; and by `synchronizeNativePanelVisibility` when it is given neither a
mode nor values to save, as the recovery passes and `followSwitchedPanel`
call it), a failed apply is recorded and returns false instead of taking the
saving fallback; `setPanelVisible`, `applyNativePanelVisibilityMode` and
Panel Studio's visibility host step (`applyPanelSettingsHosts`) still take
it. `nativePanelVisibilityStatus`
sets the live `watcherAvailable` on a recorded result,
`WindowWatcher::availableChanged` bumps the revision Panel Studio reads, and
`VisibilityStatus.waitsForWindows` makes the wait an orange line, and Panel
Studio's `visibilityMode` choices (`panelSettingsEditorFields`) set
`coverController` when the candidate, or the panel a draft was made from
(`savedVisibilityMode`, passed by `panelSettingsEditorProjection` from
`draft.previousPanel`, so on the Profiles page too), is set to `cover`, so
such a panel keeps that choice while the watcher is away; a preset trial's
projection passes none. `WindowWatcher`'s constructor starts its reload
timer when the first load fails. Tests: PanelWindowCapabilityTest
`coverPanelInUseIsDecidedWhenItsGuardsClear`,
`coverPanelKeepsItsSettingWhileKWinIsAway`,
`coverPanelFollowsTheWindowsAgainAfterKWinIsBack`,
`coverPanelKeepsItsSettingWhenPlasmaRefusesAHiding` and
`windowScriptIsLoadedWhenKWinComesUpLate` in the new `cover-hiding-test`
(the same binary under dbus-run-session; the test process stands in for
Plasma's shell and KWin's scripting, with `tests/FakePlasmaHost.h` shared
with PlasmaPanelAdapterTest; `ARCHDOCK_TEST_PRIVATE_BUS` skips every other
test); tst_VisibilityStatus `test_coverWaitingForKWinIsReported`;
visibility-window.py `used_cover_panel_over_a_maximized_window` in
folder-interaction-smoke. A Visibility change that leaves Plasma's panel as
it is (cover to always while the windows show it, and back) was refused
(`uncommitted-visibility-fallback`) until piece 19: the state key
`reconcileNativePanelVisibility` remembers now names the mode too, so the
change is applied and reported again.

Piece 11, part 2 (fault 30): the widget reports Plasma's editing of its panel
as its `editMode` guard: `plasmaEditing` (main.qml,
`DockWindowPolicy.plasmaEditing`) is Plasma's edit mode or the Plasma panel's
own settings open (`plasmaPanel.userConfiguring`), and while it lasts the
dock no longer holds the panel's drops off (`holdsPanelDropsOff`). The dock
is drawn for the edge Plasma holds its panel at (`drawnEdge`: the
containment's location on a Plasma panel, else the record's edge): it is the
scene definition's `screenEdge` (`SceneDefinition.build` takes the host's,
then the record's), which turns stands, decorations and the icons' outward
side, the widget icons' `screenEdge`, the edge OverflowHost lies along, the
folder and window-list popups' `panelEdge` and the reveal strip's edge. So a
panel moved in Plasma's edit mode is drawn where it stands, its stands and
holograms as on its new edge, until Arch Dock follows the move. Drawn past
the panel in OverflowHost (always shown, with stands or holograms), its grown
icons and glow are drawn there with them; drawn in its own window, they stay
inside it meanwhile (`pastPanelAllowed` asks for the record's edge, as since
1 December). `reportPanelInteractionGuards` passes the guard to
`PanelWindow::notePlasmaPanelEditing` (PanelWindowNativePlacement.cpp), which
keeps an entry in `m_plasmaPanelEdits` for a Plasma-held edge panel (not a
bar or a free panel; also one whose removal waits, whose change then waits
for the removal). `takePlasmaPanelEdits` (`m_plasmaPanelEditTimer` at 0 ms,
again after 100 ms while a recovery pass or a Panel Studio settings adoption
runs, and from `resumePlasmaPanelEdits`: the profile manager's `changed` hook
once profiles settle, the preset session's `changed`,
`clearPanelSettingsPreview`, Panel Studio's Apply, a removal undone
(`panelRemovalReported`) and the end of `checkRequestedRemovals`) reads where
Plasma holds the panel when the editing is first seen
(`PlasmaPanelAdapter::readHostSettings`: edge, thickness and hiding, by
scripts that set nothing, then the screen where Plasma names it, -1
otherwise; Plasma 6.8's `Panel::hiding` names Windows go below "none", so its
hiding script also reads `panelVisibility` from the panel's PlasmaViews group
in plasmashellrc through the script engine's `ConfigFile`, which reads the
shell's own config in memory) and calls `followPlasmaPanelEdit` once it ends,
in the order the panels are listed (entries of panels no longer listed last),
unless Panel Studio's unsaved change holds the panel, a preset is tried on it,
its removal waits or a panel listed before it on its screen still has an entry
(`plasmaPanelEditWaits`: its usual place counts that panel as its editing
left it; `forgetPanelInteraction` dropping an entry runs the take again), and
nothing is taken while profiles are busy: then the entry stays until that
ends. A removal confirmed
meanwhile drops the entry through `forgetPanelInteraction` (a Bottom, Top or
Side hidden, any other panel through `reportRemovedPanel`; one Plasma lost
while starting, put back, too, so that the recovery can remake its Plasma
panel), and a removal check that finds only the panel's Arch Dock widget gone
puts it back at once (`putBackLostWidget`, through
`attachVerifiedNativeDockApplet`, the last recovery pass's attach, check and
record): an editing still open goes on (`widgetAwaited`; the panel's guards
become the edit mode alone; both set before the widget is put in, as inside a
recovery pass its first report can come while Plasma puts it in) until the
new widget's first report (`reportPanelInteractionGuards` clears it), or ends
after 10 s through `endLostWidgetReport` (followed, the guards dropped); with
none open, what the old widget reported is dropped before the widget is put
in; a widget Plasma refuses ends the editing at once, and
`followPlasmaPanelEdit` then asks for a recovery (`widgetLost`), which puts
the widget back. While a panel has an entry (`plasmaPanelEditPending`),
`handleScreensChanged`'s placement loop, `recoverNativePanels`,
`decideCoverPanelHiding`, Panel Studio's draft and its restore
(`showStudioDraftHost`, `restoreStudioDraftHosts`), the placement of an
applied change (`applyPanelSettingsHosts`) and a trial's restore
(`restorePresetPreviewHost` keeps Plasma's placement, putting back only the
dock's type) leave it as Plasma has it. Every hiding Arch Dock writes for it
that Plasma takes (`reconcileNativePanelVisibility`'s two writes, a profile's
apply and restore in `profileOperations`) replaces the hiding read at the
start (`notePlasmaPanelHidingSet`), and a committed change of the edge, the
thickness, the place along the edge or the length
(`commitPanelSettingsDraft`, Panel Studio's Apply or a kept trial, through
`notePlasmaPanelPlacementDecided`) replaces those with Plasma's reading at
that moment, so that only Plasma's own later change counts (the place and the
length: below). `followPlasmaPanelEdit` reads Plasma again, turns what
changed into settings with `settingsFromPlasmaEdit`
(src/integration/PlasmaPanelEdit.h: the edge, unless the screen changed, the
thickness, held to the schema's Width and Height range the caller passes,
under the new edge's size key, the Visibility for a Plasma hiding Arch Dock
offers, on a switched-on panel only, and the place and the length (below);
what the record already says is left out;
`panelVisibilityModeForPlasmaHiding` maps Plasma's hiding names) and applies
them with `applyPanelSettingsChange` (Panel Studio's path: sizes turned
across edges, icons following the thickness; it is
`applyPanelSettingsTransaction` without that function's update-hold check,
its draft made with `pastUpdateHold`, which
`PanelSettingsTransaction::prepare` lets through an update's hold, and the
follow holds a `ChangeUnderWay`; the update's restart waits for that and,
through the updater's `plasmaEditing` hook, while any entry is left, up to
its half-minute limit, then asks for Restart Arch Dock, L30); a refused
transaction (an edge the look has no layout for, say, which takes the
thickness set with it back too) is tried again with the Visibility alone. It
then puts the rest back from the record: the hiding through
`decideCoverPanelHiding` or `reconcileNativePanelVisibility` with
`followingWindows` (no saving Always-visible fallback; the hiding cache entry
is always dropped first, since a hiding set before the start was read shows
no change), and the placement through `synchronizeNativePanelPlacement` (the
record's alignment, offset, length choice and length, which hold what was
taken; the screen; the record's thickness).
Plasma's floating and opacity are never written. Nothing is taken for a panel
gone, no longer held by Plasma or being removed; a failed read when the
editing ends schedules a recovery, while one at its start takes nothing and
puts the change back; a new owner of Plasma's shell drops every entry
(`forgetPanelInteraction` drops one). Tests: PanelWindowCapabilityTest
`plasmaEditsOfAPanelAreKept` (also through the recovery passes, which reach
the panel: the stand-in shell answers a pass's search, dock, ownership and
switched-off scripts for the panel held; and a change Panel Studio's unsaved
draft waits for), `plasmaEditsArchDockDoesNotTakeArePutBack` (once the
recovery passes the round before started are over, as each of them would put
back what the next editing changes: icons chosen by hand on a panel made thinner
than 48, a move to an edge the look is not drawn along with a thickness set
with it, and a hiding set before the start was read),
`ownHidingIsNotTakenForAPlasmaEdit` (also Panel Studio switching the panel
off and on during the editing) and
`plasmaEditsWaitForStudioTrialsAndRemovals` (Panel Studio's change held off
the panel and cancelled after and during the editing, its Apply kept over
Plasma's thickness, a trial changed meanwhile and not kept, its dock's type
put back, a trial kept over Plasma's thickness, and a removal undone after
and during the editing, at once, and with the editing begun while the removal
waited), `plasmaEditsOutliveTheirWidgetNotPlasma` (the panel's widget deleted
by Plasma during the editing: put back at once, the panel then holding the
edit mode alone, not the pointer the old widget held, until the new widget
reports, and the editing going on through a screen change, the recovery
passes and the 10 s, then taken; a new widget that never reports: taken after
the 10 s; deleted while Panel Studio's draft holds the panel: put back at
once all the same; refused by Plasma in an editing that changed nothing, the
draft held past the recovery passes: once the draft is cancelled, the
recovery asked for the refused widget puts it back; a new widget reporting
the edit mode open while it is put in: the editing goes on past the 10 s;
Plasma restarted during the editing: put back, nothing taken afterwards) and
`plasmaEditsWaitForProfilesNotForUpdates` (the record of a cut-short profile
apply written during an editing whose start was read holds its change until
profiles are settled, the recovery there putting nothing right; an update's
hold does not, and the follow is counted as under way) in the new
`plasma-edit-test` (the capability test's program on a private bus of its
own, as `cover-hiding-test`; its stand-in shell also plays placement scripts,
a trial's reading and restore of the panel (the dock's type written back only
by a restore that writes it to the panel's own dock), and the panel's dock
going and being put back, refused, or reporting while it is put in, when a
test asks); UpdateInstallerTest `afterTheInstall` (the restart waits for
Plasma's own settings at work on a panel, then asks for Restart Arch Dock);
and the main.qml source checks in `dockWindowsAndBarPopupsFollowTheirRules`
(also the popups' and reveal strip's edge); PlasmaPanelAdapterTest
`readsWhatPlasmaHoldsWithoutChangingIt` (FakePlasmaHost names Windows go
below "none" unless a script reads the stored settings, as Plasma does; the
screen read after the edge, thickness and hiding and before the place and
length, ten scripts in all and none of them setting anything; -1 where Plasma
does not name it) and `takesWhatPlasmaEditsChanged` (also a move to another
screen); tst_DockWindowPolicy `test_plasmaEditing` and
`test_sceneDrawnForTheEdgePlasmaHolds`; visibility-window.py
`plasma_edits_of_the_panel_are_kept` in folder-interaction-smoke (also a
moved panel with stands: its dock drawn whole along its new edge during and
after the editing, judged once two reports in a row show it laid out for that
moment and the same (in Arch Dock's window along that edge, in Plasma's edit
mode or out of it as asked, the dock as long as the length it last read from
its place in the panel, the scene's `panelLength`, and that reading the
place's length now, the host report's `settledAlong`), across the edge but for
the side on the screen's edge, where its window ends with the screen, and
along it, where its window runs the screen's whole side, the dock itself on
the screen and what is drawn round it reaching past both its ends alike, and
where the window is shorter, all of it in the window; Windows go below; and a
side panel Plasma makes thicker than it is long and than 256 px, moved back to
a flat edge, keeping the thickness and the length Plasma shows there).
No test drives an editing that ends during a recovery pass, none a hiding
write Plasma refuses during an editing (noted only when Plasma took it: a
refused write is followed by a fallback or rollback write that is noted), and
none the entry dropped for a panel Plasma lost while starting (its Plasma
panel must be missing for half a minute). The `plasmaEditing` hook
PanelWindow gives the updater is read, not checked, as the one for Studio's
draft is.

Where along the edge and how long (fault 30, second part, 8 Dec).
`readHostSettings` reads after the screen, each only where Plasma can say it,
the alignment (decoded on the edge's direction: on a side edge Plasma's left,
its Top, is `end`), the offset as Plasma holds it, the length mode, the
length Plasma shows (`shownLengthScript`, Plasma 6.8's
`PanelView::preferredSize` from its own numbers: Fill the side; Fit content
max(thickness + gap, min(side, length + gap)); Custom length + gap held
between max(10, the lower limit) and max(that, min(the upper limit, side -
offset)); gap 16 when floating, Plasma's default theme) and Plasma's own
length limits, which, unlike the length shown, do not grow by the room
Plasma's edit mode adds for its configure button; `readShownLengthWithin`
asks the same sum with two limits given in place of Plasma's (the script's
`lowest` and `highest`), setting nothing. The offset and the limits
are read as any integer (`decodedAnyInteger`, also when a placement reads
them before writing), and every integer the adapter's scripts read that
Plasma holds among their failure answers (-1005 to -1000, where Plasma's
ruler can leave an offset or a limit) is answered as -1006.
`settingsFromPlasmaEdit` then takes, on the same screen: the place only when
both alignments are known and the editing moved the panel (its alignment
changed, or, not centred, Plasma's edge is another than the one the place was
read on, or both offsets are known and differ; a centred panel's offset moves
nothing, as Plasma does not use it): the alignment Plasma ends with where the
record differs, and at the start or end, where the offset is known, Plasma's
offset less Arch Dock's usual place on the edge the panel ends on, at the
corner Plasma's alignment names there (`usualNativePanelOffset`: `edgeOffset`
with the panel on that edge and screen at that corner), held to -16384..16384;
the length choice when Plasma's length mode changed (Fill as `lengthMode`
fill, Fit content as the switch on, Custom as the switch off or `lengthMode`
fixed after Fill), and Custom when a length was set (below) on a panel
fitting or filling, not on a move alone; in Custom, when the mode changed, a
length was set, or the edge (against the one the length was read on) changed
for a record not set to Fit content, the length shown: a length is set where
the length shown is known, the length was read along an edge of the same
orientation as the one Plasma ends on (Plasma keeps its limits apart for the
top and bottom and for the side edges and reads them back on a move across),
a known length limit changed, not as Plasma's ruler alone moves them
(`plasmaRulerMovedTheLimits`, from the limits alone, whatever the alignment:
each time its position handle takes the panel out of the middle of its edge
the ruler moves both halfway towards the panel's length in the edit mode, and
as far again away each time it brings the panel back, Plasma dropping the
fraction of a halved limit; the Alignment menu's own moves of the panel move
no limit, but after a drag its Centre for a panel at one end halves them and
leaves the panel there (chosen again it centres the panel and moves none;
after a further drag it halves them once more and moves the panel too); both
within a pixel of one or two such moves the same
way, towards or away from one length within the limits as they were, or both
within 2 px each of where they were, are the ruler's; one exactly where it
was, the other moved further, is a person's drag; limits read at one length,
Arch Dock's own, the ruler never moves, as Plasma holds the panel's length
between them; the person's length sets this takes for the ruler's (among them
the two limits moved by about the same amount, one alone by a few pixels
included, with one or two such moves the same way before or after it and the
length they take the limits towards or away from between the limits as they
were) and the ruler's own moves it takes for a person's (the
lower limit moved alone, the upper one brought in at the screen's end, and some
longer runs) are listed in KNOWN_LIMITATIONS), and Plasma, asked with the
limits as they were read (`shownWithin`, from `followPlasmaPanelEdit` through
`readShownLengthWithin`), would show another length or cannot say; the ruler's
own move is told without asking Plasma, as the length it moves the limits
towards is the panel's length in the edit mode, the room for Plasma's
configure button with it, so a lower limit near the content can change the
length shown once the edit mode closes; the length shown is held to the Width
and Height range and compared with the record's length on its own edge, under
the length key of the edge the panel ends on, and on a move across the
thickness with it (the one taken, else the record's), so that
`keepThicknessAcrossEdges`, told that the sizes are already for the new edge
(`sizesForNewEdge`, passed through `applyPanelSettingsChange` only for
Plasma's edits), keeps both as Plasma shows them, a thickness as large as the
old length included. The editing's entry notes the edge Plasma held the panel
on when the editing began (`startEdge`) and the edges the place and the length
were read on (`placeReadOn`, `lengthReadOn`);
`notePlasmaPanelPlacementDecided` also notes the place (the alignment, the
record's own offset) and the length (Fit content, the length) a committed
change sets, so Panel Studio's Apply or a kept trial wins over the editing's
earlier change of those alone, and a new edge also reads the place and the
length again where Plasma holds the panel on an edge other than the one
chosen, setting aside what they were read as before (`placeSetAside`,
`lengthSetAside`, where none is set aside), but for a part read, or set aside
as read, along the edge the editing began on while Plasma holds the panel
there, which goes on from that reading, what was set aside coming back; a
later new edge that is the one Plasma holds the panel on brings back what was
set aside too, and the place or the length decided in between drops it:
however many changes there are, the place and length along an edge Plasma
moved the panel to are taken only when the edge chosen last is that edge, a
drag, an alignment chosen or a length set along the edge the editing began on,
where Plasma holds the panel when the last edge is chosen, still is (but not
where the editing ends with a reading of that part made there after the
change, where that change is the last of that part (neither Plasma nor an
Apply or trial changes it again afterwards), read again by a later new edge
other than the one Plasma holds the panel on while Plasma held it there, as
where the part's reading before was made along another edge, Arch Dock's
settings having last decided it while Plasma held the panel there, and Plasma
holds the panel on the first edge when the editing ends; Plasma holding it on
another edge then, the rule for the edge Plasma moved the panel to decides),
and as the screen is never read again, a move to another screen is still put
back.
`normalizedNativePanelPlacement` writes the usual place, and for a panel
Plasma holds (not a bar) whose normalized alignment is the start or end, the
usual place plus its own offset (held to the schema's range first), held
between the corner and the side less the panel's length (where the screen is
not known, only kept from going past the corner);
`panelGeometryForVisibility` moves the panel's area by the offset only when
it is set to a length, as Plasma does, and none in the middle;
`nativePanelOffset` (the saved place's offset) reads the normalized placement
of the saved record, not of a draft or a preset shown meanwhile;
PanelDefinition keeps an offset only where it moves the panel (never 0, and
for a panel Plasma holds not in the middle, where Plasma reads it as 0 when
it loads the panel); `capturePresetPreviewHost` reads any integer offset and
length limits; the offset is one of `nativePlacementKeys`, and
`nativePlacementValues` writes it, so an Offset applied, drafted or put back
in Panel Studio places Plasma's panel at once. Panel Studio offers `offset`
for every edge panel; for one Plasma holds it is inactive while centred or
fitting its content, or as long as its edge (no room to move along it), and
its range runs from the corner (minus the usual place) to where the panel
still fits (side - length - usual place), within the schema's -16384..16384,
never shutting out the value the panel holds. Tests: PlasmaPanelAdapterTest
`readsWherePlasmaHoldsThePanelAlongItsEdge` (also the length limits, one
below zero, and the rest read without one Plasma cannot say),
`shownLengthIsPlasmasOwnSum` (also asked with two limits given, run in a
JavaScript engine against a panel with other limits),
`takesThePlaceAndLengthPlasmaShows` (also a
centred panel's offset, the edit mode's room with the limits unchanged, a
move across where Plasma shows the panel as long as it was thick, an offset
known with the alignment not, and Panel Studio's alignment before a position
or a snap back to the middle), `takesALengthOnlyWhereTheLimitsShowAnother`
(limits moved with the length as it was, another length, no answer, Fit
content ended by a length set and kept where none is set or the length shown
is not known, the limits asked with, an earlier limit not known, Plasma's
ruler leaving the middle of the edge and coming back, once and twice, alone,
with its rounding, near the panel's length and with a length set, both limits
moved towards a length outside them, one limit alone moved, a pixel or a few
less on Arch Dock's own length, both limits moved alike with a move out of the
middle after or before it and the ruler's moves written down as limits, and
moves across and along with and without Fit content),
`plasmaStandInFollowsPlasmasRuler` (the stand-in's steps of Plasma's ruler,
Alignment menu and setters played on their own, each leaving the panel where
Plasma 6.8.4's own ruler leaves it after the same steps, or not played: the
menu before a drag, the alignment the panel has, Start and End for a centred
panel after a drag, the other end, a drag out of the middle to either end, the
menu's Centre at one end after a drag and the ruler then out of step, where
the stand-in plays no step that would move the panel though Plasma gives each
a known answer (FakePlasmaHost's stepsNotFollowed), the middle reached with
the upper limit doubled to the screen's end, past it and out of the handle's
reach, a centred panel's snap, a script's offset past the upper limit's room
and limits set past each other, as Plasma's PanelView sets them, and edit
mode opened again, which makes Plasma's settings and their ruler anew),
`placesAPanelWhoseLowerLimitPlasmaTookBelowZero`,
`placesAPanelPlasmaHeldPastTheCorner` and
`readsAHeldValueAmongTheFailureAnswersAsAValue`; PanelModelTest
`anOffsetIsKeptOnlyWhereItMovesThePanel`; PanelWindowCapabilityTest
`plasmaPanelsAreAskedForTheirOwnSpot` (also a Start spelled otherwise and an
offset no screen holds), `plasmaPanelsOnAWideScreenAreAskedForTheirOwnSpot`
(in `wide-screen-placement-test`, on one offscreen screen 6000 px wide from
`tests/data/offscreen-wide-screen.json`: an own offset past the
room stands the panel 8 px short of the screen's far end, and the place saved
is the one asked for, the settings holding the offset as far as the schema's
range keeps it; the check runs only where `ARCHDOCK_WIDE_SCREEN_TEST` is set,
as that entry sets it, and there fails on any other screen) and
`studioOffersPlasmaPanelsTheirOwnOffset` (also as long as the edge and nearly
so), and in `plasma-edit-test` `plasmaEditsKeepTheSpotAndLength` (the stand-in
shell plays Plasma's alignment menu, position handle, length modes, limits and
moves, and its configure button's room while the edit mode is open, and a row
fails on a step of the ruler or menu it does not follow; rows 2, 11, 12, 18,
19, 24, 26, 28, 31, 35, 36, 37, 42, 50, 52 and 53 drag the panel to places
only a script sets, which no person's drag reaches, their limits there at one
length, which the drag does not move; row 13 centres, through the menu, a
panel that fitted its content, as Plasma's position handle cannot take it to
the middle;
rows 14 to 24 and 26 to 72 Panel Studio's decisions before and after an
editing's change, of the same part and of another (16 a preset kept; 28 and
29: the very edge Plasma moved the panel to; 30 to 32, 35 and 36: two edges
chosen in one editing, the last one Plasma's edge or a third, and Panel
Studio's length or offset set between them; 33, 34 and 39: Panel Studio's
length or offset set while Plasma held the panel on another edge, Plasma then
taking it back to the edge the editing began on and Panel Studio choosing a
third, in 39 after another; 37 and 38: Plasma taking the panel back there
after Panel Studio chose another edge, and a drag or a length set along it
before Panel Studio chooses a third; 40 and 41: the panel taken back there and
left as it was, and nothing of it taken, Panel Studio's length set there
before kept in 41; 42 and 43: Panel Studio's offset or length set while Plasma
held the panel on another edge and another edge chosen, then a drag or a
length set along Plasma's edge before Panel Studio chooses a third; 44, 47, 48
and 55: a length set after Panel Studio's Fit content or Width (44 the ruler
set back to the panel's own length, which ends Fit content all the same; 48 a
move across, which sets no length); 45 and 46: Plasma's limits moved with the
length shown as it was, after Panel Studio's Width (45 the position handle
leaving the middle, 46 the upper limit moved further out); 49 and 50: two
other edges chosen before Plasma's; 51: a move along, another edge, then
Plasma's; 52: the edge the editing began on chosen last; 53 and 54: Plasma
taking the panel away and back again after Panel Studio's other edge read the
part along the first edge; 56 to 58: a move after Panel Studio's Fit content,
which keeps Fit content and the panel's own length (56 to where Plasma keeps
other limits for the side edges, 57 to a side shorter than the panel, 58
along, Panel Studio's Width set before); 59 to 62: Plasma's ruler moving the
limits towards the panel's length in the edit mode, its lower limit near the
content, which sets no length, as the panel leaves the middle (59, and 60
after Panel Studio's Fit content) or comes back to it (61, and 62 where the
length was read once the panel had left the middle); 63: Panel Studio's Width,
a move along, another edge, then Plasma's, the length set aside along the
first edge coming back as read there, so that the length Plasma shows after
the move is taken; 64: a length set aside as read along the first edge coming
back as read there, the ruler's move of its limits along another edge told
from the limits; 65 to 72: Plasma's ruler moving the limits after Panel
Studio's Width or Fit content, told from the limits alone whatever alignment
the panel ends with (65 and 66 Plasma's Alignment menu before a position or a
snap back to the middle; 67 the menu's Centre after a position, which Plasma's
ruler turns into a second halving of the limits, the panel staying where it
was, and 71 the same with the panel then dragged to that place again; 68 to 70
a limit an odd distance from the panel's length, whose half loses its
fraction, out of the middle and back after Panel Studio's Width or Fit
content, and out only; 72 twice back to the middle, the menu's Start taking
the panel to the end between without moving a limit)), row 25 a move across
where Plasma shows the panel as long as it was thick, rows 73 and 74 a length
a few pixels, and a pixel or two, shorter set on Plasma's ruler from Arch
Dock's own length, both limits at it, which the ruler never moves, row 75
a move to a side edge with a thickness set as large as the length the panel
had, kept as Plasma gives it, and row 76 a side panel Plasma made thicker
than it is long moved back to the top, which keeps the sizes Plasma shows and
an icon size chosen by hand; every row ends with Plasma's panel on the screen
it began on)
and `studioOffsetReachesPlasmaAtOnce` (applied, drafted, the placement draft,
the saved place reported while a draft is drawn, and put back when another
part of the change fails; it too fails on a step of the ruler or menu the
stand-in does not follow).

Piece 12 (fault 42): SettingsPopup's `panelGeneralRows` offers the
`move-into-bar` action on a Plasma-held edge panel (`canBecomeBar`, piece 20:
not in profile mode, a trial or with pending changes), as the hiding-panel line
does; KNOWN_LIMITATIONS says Plasma widgets beside the dock stand on no
panel. Test: PanelWindowCapabilityTest `edgePanelsOfferTheBarForWidgetsBeside`.

Piece 14 (the usual place by length, the order the editings are taken in):
`ArchDock::edgeEnd` (PanelPlacement) names the corner a panel stands at from
its edge, its alignment as `normalizedAlignment` reads it, and whether it is
a bar: a Start is the first corner (left, or the top of a side edge) and an
End the last, except that Plasma stands a panel it holds on a side edge with
its start at the bottom (Start is written there as Plasma's "right", which
Plasma anchors at the bottom); centred or not known, neither. `edgePanels`
gives each `EdgePanel` its saved length along the edge (Height on a side
edge, else Width) and its corner, and `edgeOffset` counts the switched-on
panels listed before a panel at the same corner of its edge and screen by
their length and 8 px more (a centred panel's is 8); `usualNativePanelOffset`
takes the panel's alignment and whether it is a bar from the placement asked
for (`normalizedNativePanelPlacement`), Panel Studio's draft (the Offset's
range) or Plasma (`settingsFromPlasmaEdit`'s `usualOffsetOn` takes the edge
and the alignment Plasma ends with). `edgeReserve` still counts thickness.
`takePlasmaPanelEdits` takes the entries in registry order with
`plasmaPanelEditWaits` (above), so two panels edited at once are taken
earlier panel first, whatever order the hash keeps them in.
`tests/run-plasma-lifecycle.sh`'s `expected_native_panel_offset` follows the
same rule. Tests: PanelRegistryTest `reservesAndOffsetsOnlySameScreenPanels`
(corners, lengths, `edgeEnd`), PlasmaPanelAdapterTest
`takesThePlaceAndLengthPlasmaShows` (the corner Plasma ends with, not the
record's), PanelWindowCapabilityTest
`plasmaPanelsStandPastEarlierOnesAtTheirEnd` (the place asked for a panel
past one at the same start of the bottom edge, at its end, in the middle,
fitting its content or switched off, both at the start of a side edge, a bar
at the top of a side edge, and Panel Studio's Offset range there) and, in
`plasma-edit-test`, `plasmaEditsOfTwoPanelsOnOneEdgeAreKept` (the stand-in
shell plays a second Plasma panel, number 43; in one editing the first panel
is made thicker and longer and the second dragged along, the first's editing
ending later, or both at once with Qt's hash seeded so that it lists the
second panel first); `plasmaEditsKeepTheSpotAndLength`'s bar stands at the
start of the bottom edge, 76 px long; visibility-window.py
`plasma_panels_at_one_end_stand_side_by_side` in folder-interaction-smoke (a
second edge panel, added on a free edge with `createNativePanel` and moved to
the start of the bottom edge, 400 px long, past the bottom panel set 500 px
long there: Plasma holds it 516 px in and its window starts past the first
one's; the picture is taken before the checks; `removePanel` takes it away).

Piece 15 (Fill, Fit content and Custom; a length held to its screen's side):
`panelLengthChoice` (PanelEdgeSize.h) gives a panel's length choice, "fit",
"fill" or "fixed", from its Fit content switch (`dynamic`, which decides
fitting) and its `lengthMode` ("fill", or a length of its own); a record
saved before the choice came, with no `lengthMode`, has the one its switch
gives. The schema's `lengthMode` is Panel Studio's Length combo on Size
(fill, fit, fixed; capability dynamic-placement, so edge panels and bars
alone; forbidden on free panels in the truth matrix, probe `placement`);
`dynamic` stays an Editor field with no row of its own, in Studio's draft and
in step with the choice. `panelSettingsEditorFields` names the choices Fill,
Fit content and Custom; drops Fill while `anotherPanelOnEdge` finds another
switched-on edge panel or bar on the panel's edge and screen (kept while the
saved record or the candidate fills); drops from Edge each edge another
switched-on panel on that screen fills (the panel's own and saved edges
stay); gives the Length field the panel's screen size (`screenWidth`,
`screenHeight`); holds the length spin (Width on a top or bottom edge, Height
on a side edge) to the larger of the screen's side and the candidate's
length, within its range; and makes Offset and Alignment inactive under Fill,
on bars too. `panelSettingsEditorValues` gives Studio the effective choice.
`preparePanelSettingsDraftOn`: a length set by hand (not carried by a move)
sets `lengthMode` fixed where the panel fits or fills, unless the same change
carries a length choice or switches Fit content on; a `lengthMode` equal to
the stored choice is dropped as no change (Studio's whole draft carries it),
another one sets `dynamic` (on for fit, off for the others); `dynamic` alone,
changed, sets `lengthMode` fit or fixed. `normalizedNativePanelPlacement`
holds the length asked for to `screenLengthAlongEdge` (the saved length
stays), asks for the choice by `lengthMode` alone (a `dynamicLength` beside a
different mode is refused by `normalizeNativePanelPlacement`), writes the
held length as Plasma's two limits under Fill (the adapter writes the mode,
then the limits, which Plasma's Custom then shows), and gives a centred
Custom panel the usual offset, no more than half the room its side leaves:
Plasma 6.8.4's `geometryByDistance` (shell_panelview.cpp), by which Plasma
places popups and decides what a dodging panel gives way to, moves a centred
Custom panel by its offset, while KWin stands the panel in the very middle.
`followPlasmaPanelEdit` compares Plasma's length with the record's
held to the side (a held length is no length Plasma set),
`notePlasmaPanelPlacementDecided` counts a changed choice as a length
decided, `nativePanelPlacementIntent` carries `lengthMode`, and `lengthMode`
is a topology key in PanelRegistry. `settingsFromPlasmaEdit` takes Plasma's
Fill (`lengthMode` fill) and Custom after Fill (`lengthMode` fixed, and the
length shown where it changed); under Fill no length is taken. Studio shows
the length row under Custom alone, gives Length its description and sets the
draft's `dynamic` with a Length picked; `rendererCandidate` gives the preview
the screen size, and LivePanelPreview's `plasmaPanelLength` draws a filling
panel along its screen's side and one longer than the side as the side.
BarHost already lays a bar set to "fill" along its edge's free length. Tests:
PanelWindowCapabilityTest `studioOffersPlasmasThreeLengths`,
`plasmaPanelsAreAskedToFillOrToEndAtTheirSide`,
`lengthChoiceAndFitContentAgree`, `plasmaEditsKeepTheSpotAndLength` (rows 3
and 77 to 82) and `plasmaEditsOfAPanelAreKept` (Fill, then Custom, taken in
Plasma); PlasmaPanelAdapterTest `takesThePlaceAndLengthPlasmaShows` (six
rows); tst_LivePanelPreview `test_edgePanelPictureRunsTheEdgeItFillsOrEndsAt`;
tst_SettingsEditorModel `test_previewKnowsThePanelsScreen`; visibility-window.py
`fill_and_a_longer_length_end_at_the_screens_end` in folder-interaction-smoke
(Fill, also made thicker, runs the whole edge the private desktop's bottom
panel stands on then; a Custom length of 2000 px stays inside the screen, the
record keeping 2000; its folder session has 420 s, the smoke's CTest limit
600 s).

Piece 16 (a panel set to a length grows with its icons):
`ArchDock::planEdge` (PanelPlacement) works out, for the switched-on panels of
one edge of one screen in their listed order and the other panel windows KWin
shows across it (`EdgeWall`), each growing panel's corner, offset and Plasma's
two limits: the set length and the room ahead, 8 px clear of the side's far end
and of every other panel. A panel its icons make longer than the room ahead
moves back into the room behind it; a centred one that is blocked is asked for
at the first corner. `edgePlanPanel` and `planEdgesAgain`
(PanelWindowNativePlacement.cpp) feed it from the registry, the docks' reports
(`nativePanelHostState`: the window's bounds, the look's natural length and the
dock's slot) and `WindowWatcher`, on a 150 ms timer. `growsWithContent` on the
placement request makes PlasmaPanelAdapter write the longer limit before the
shorter and no raw length, which Plasma ties to the content then. The usual
place counts the length an earlier panel shows. Fit content is offered in
Studio only where no panel stands before the panel at its corner, and a fitting
panel is offered no such edge or corner. `settingsFromPlasmaEdit` takes a
growing panel's length from the shorter limit alone; a preset's trial leaves
its raw length to Plasma when it puts the panel back.

The dock (main.qml with DockWindowPolicy.js `edgeLengthAsked`) asks Plasma for
PanelScene's `edgeLookLength`, the row with its skin or baked platform at full
size whatever the panel's length, under Custom and Fit content. Shorter than
that, `edgeLengthFit` draws the whole look smaller until it fits: the smallest
place shrinks with it (`edgeSmallestPlace`, LayoutEngine's `smallest`), the
stands' and shown icons' room too, and main.qml's icons through the delegate's
`sceneRowFit`. For the moment Plasma takes to make room for an added icon (up to
400 ms, `growsNow`) the row keeps its size, and its place from the corner the
panel stands at (`growthShift`); a panel still too short then draws it to fit
(`heldShort`). LivePanelPreview's `plasmaPanelLength` grows
up to the screen's side less 16 px.

An edge panel holds at most 20 icons (`edgePanelIconLimit`, PanelIconCapacity):
the pinned items the edge panels share (`DockModel::pin`, `pinUrl`,
`hasRoomToPin`; a drop is taken whole or not at all) and an Empty panel's own
(PanelContentTransaction, `panel-full`). Widgets and open applications that are
not pinned do not count, and items past 20 from before stay. The dock says why
on the panel (`explainRefusedDrop`). Test:
`edgePanelsHoldTwentyIcons`.

A flat Plasma-held panel grows thicker for a decoration that rises past its
band. DecorationJob tells the reach as designed (`DecorationBaker.designedOut`,
`designedIn`, in half-widths of the band); PanelDecoration2D's
`thicknessWanted` is that reach with the band as wide as the thickness set
(`setThickness`) holds it, 0 where it needs less than a tenth more than set, -1
until the decoration is made, and `rowShift` stands the row off the panel's
middle by what the higher side needs once the panel is thick enough. The dock
reports it with Plasma's margins added as `thick`, and what the panel wears
as `wearing` (`nativePanelHostState`; DockWindowPolicy `plasmaMargin`,
`thicknessAsked`). `PanelWindow::thicknessForLook` caps it at half the
screen; the placement asks for the larger of it and the thickness set, and
`planEdgesAgain` asks again when it changes. While it is not known (a start,
another decoration) `NativePanelPlacement::thickerStays` leaves a thicker panel
as it is, and a panel placed then is placed again once the dock has told
(`NativeEdgeAsked::thickness` stays empty). `thicknessSetByDrag` reads a thickness dragged in Plasma's edit mode
as the one set. Bars fit their decoration instead. Tests: `panel-grows-test`
`aTallDecorationMakesItsPlasmaPanelThicker`, PlasmaPanelAdapterTest
`aThickerPanelStaysUntilItsDecorationIsKnown` and
`aThicknessDraggedOnAGrownPanelIsReadAsTheOneSet`, tst_PanelDecoration2D,
tst_LivePanelPreview, tst_DockWindowPolicy `test_thicknessAsked`.

In 3D the decoration keeps its designed half width whatever the thickness.
`DecorationBaker.solidBox` is the box the solid and its tubes fill, y up about
the line's middle; `PanelScene3D.edgeRises` reads the reach either side of the
icons' line from it, and `thicknessWanted`, `rowShift` follow by the flat
panel's own rules (`DecorationScene.edgeThickness`, `edgeRowShift`). The
platform's scale and the stands' fit follow `edgeBand`, the thickness set, so
growing changes neither and starts no new bake; the tilt's hinge and the camera
follow `edgeAcross`, the panel's real thickness (`PlatformGeometry.edgeFrame`,
the icons' line its middle). The decoration runs along `decorationLine`, the
flat panel's own line, its tall side into the screen (`edgeOutward`).
`edgeDecorationSeen` (`PlatformGeometry.edgeSeenBox`) is where the box is seen
at the present tilt: the view reaches that far (`updateOverflow`), and
`edgeDecorationReach` along the panel is the room PanelScene asks for its ends
(`decorationAlongRoom`; `madeDecorationRoom` keeps the last while the solid is
made). While the 3D scene is loading `thicknessWanted` is -1. Tests:
tst_PlatformGeometry `test_edgeFrameKeepsThePlateInItsPanel`,
tst_DecorationScene `test_anEdgePanelHoldsWhatRises`, tst_PanelDecoration2D
`test_aSolidTellsTheBoxItFills`, RendererCapabilityTest
`edgeDecorationsKeepTheirSize` (in `decoration-3d-smoke`'s session).

A skin on a top or bottom panel Plasma holds is exactly as thick as the panel
(PanelScene `skinFitsEdgePanel`, `skinScale`; a bar's, `skinSpansBar`, uses the
same scale), as long as its row and its ends. `skinSizeFor` takes its depth
from the panel there, not from the row's box, which holds the icons' room to
grow; that box stands centred on the content region and counts in
`drawnBounds` (`edgeIconRoom`). `lookIconFit` draws the icons small enough for
the content region less 2 px above and below, and `skinThicknessWanted` asks
for the thickness at which they keep their size (`thicknessWanted`, by
`DecorationScene.edgeThickness`), so the panel grows as for a decoration.
`rowFit` (`edgeLengthFit` times `lookIconFit`) is what the icons are told
(`sceneRowFit`) and what the room for stands and holograms counts with, in a
bar too. What the panel wears is one string, made by `PanelWindow::wornLook`
from its decoration and theme: the dock gets it with its settings
(`wornLook`) and tells it back with the thickness it needs (`wearing`,
`thicknessForLook`). Tests: tst_PanelScene
`test_edgeSkinIsDrawnWholeAsThickAsItsPanel`,
`test_skinAsksForRoomForItsIcons`, tst_LivePanelPreview
`test_skinnedEdgePanelPictureGrowsForItsIcons`, `panel-grows-test`
`aTallDecorationMakesItsPlasmaPanelThicker`.

Plasma 6.8 lets one Always visible panel per edge keep room (the thickest; a
tie goes by Plasma's own order) and asks a panel only 200 ms after that panel
moved or was resized. When another panel comes to keep the room, the one that
kept it is not asked: both do, and KWin stands one past the other's room, off
the edge. `shownFurtherIn` finds that from the dock's window bounds and KWin's
frame; still so after 700 ms (`m_edgeRoomTimer`), `decideEdgeRoomAgain` makes
Plasma decide again for that edge's Always visible Arch Dock panels
(`PlasmaPanelAdapter::decideRoomAgain`: another hiding and back in one script),
once until the panel is back at the edge.

Tests: PanelPlacementTest (planEdge), PlasmaPanelAdapterTest and `plasmaEditsKeepTheSpotAndLength` (growing rows),
`panel-grows-test`, PanelWindowCapabilityTest
`plasmaPanelsStandPastEarlierOnesAtTheirEnd` and
`studioOffersFitContentOnlyWhereNoPanelStandsBefore`; tst_DockGeometry
`test_theSmallestPlaceIsTheCallers`, tst_PanelScene, tst_PanelBaked25D
`test_anEdgePanelsPlatformFitsItsLength`, tst_LivePanelPreview
`test_edgePanelPictureGrowsWithItsIcons`; visibility-window.py
`panels_grow_with_their_icons` and, with a thicker later panel,
`plasma_panels_at_one_end_stand_side_by_side` in folder-interaction-smoke;
run-plasma-lifecycle.sh's `room` for the longer limit.

Piece 17 (no panel on an edge where a panel of Plasma's own stands):
`PlasmaPanelAdapter::edgesOfPlasmasOwnPanels` asks Plasma for the edges of a
screen that hold a Plasma panel without Arch Dock's mark (`panelId`,
`ownerToken` in its `ArchDock` group). `PanelWindow::plasmasPanelRefusal` turns
that into the one rule: a switched-on panel is refused an edge of a screen where
it does not stand already and Plasma's own panel does; no answer from Plasma
refuses nothing. It is asked by `applyPanelSettingsChange` (Panel Studio, a
script, and `followPlasmaPanelEdit`, which then puts the panel back),
`previewPanelSettingsEditorDraft` (`previewRefusal`),
`applyNativePanelPlacementDraft`, `setPanelVisible`, `createBar`,
`createNativePanel`, `showEdgePanelAsBar`, `moveEdgePanelIntoBar`, a preset
trial's `validateDraft` and a profile's `prepare`, before anything changes
(`plasma-panel-on-edge`; the profile's diagnostics name the edge and the panel,
for Panel Studio's sentence). `preparePresetPreview` moves a preset made for
such an edge to the panel's own edge, or to the opposite one for a new panel.
Panel Studio's Edge list uses `plasmasOwnPanelEdges`' kept answer, dropped when
KWin reports a change of a Plasma panel's window. Recovery passes and moves
after a screen change do not ask. Tests: `plasma-own-edge-test`
(`noPanelIsPutOnAnEdgeOfPlasmasOwnPanel`) and PlasmaPanelAdapterTest
`edgesOfPlasmasOwnPanelsLeaveOutArchDocks`; on the private desktop, the first
step of visibility-window.py's interaction matrix, which then removes Plasma's
own panel, and run-plasma-lifecycle.sh, whose fixture of Plasma's own stands on
the right edge and steps aside where a panel is put there.

Piece 18 (fault 27, a panel switched off is gone): the lifecycle answers
`RemoveHostPermanently` to a `Synchronize` of a switched-off record with an
owned, attached Plasma panel (`HideHost` is gone).
`synchronizeNativePanelVisibility` then removes the Plasma panel, whatever
widgets it holds, through `removeNativePanelHost` (the verified removal behind
`removeNativeKdePanel`), which in one write lets the record go of it and saves
`visible` off with `nativeRecoveryState` "detached" and `nativeRecoveryError`
"switched-off"; its visibility cache and guards are dropped, and the visibility
status reads "switched-off". Where Plasma does not remove it, it is hidden as
before (Auto-hide with `temporaryHidden`) and the recovery passes try again.
`setPanelVisible`, and so Remove Panel on Bottom, Top and Side, does this at
once; so does a settings change that switches a panel
(`followSwitchedPanel`, after the commit; its answer carries the record's
revision from after it; not while a preset trial is kept, which the recovery
passes follow). Switched on, `RecreateMissingHost` makes it again;
`createNativePanelCandidate` puts a new panel on its own edge in the script that
makes it. `showEdgePanelAsBar` makes a bar only of a panel that never was a
Plasma panel (`nativeRecoveryState` "idle"). A switched-off panel without a
Plasma panel holds Profiles up no longer by a last report of its widget
(`panelReportsGuards`), and a preset is not tried on it (`panel-switched-off`).
Tests: `switched-off-panel-test` (PanelWindowCapabilityTest
`switchedOffPanelsGiveTheirEdgeBack`, `aPanelPlasmaDoesNotRemoveIsHidden`,
`switchedOffPanelsHoldNothingUp`; its stand-in for Plasma removes and makes
panels), PanelRegistryTest `selectsNativeContainmentLifecycleIntent`,
tst_VisibilityStatus; on the private desktop run-plasma-lifecycle.sh
(`require_switched_off_panel_gone`, `switched_on_panel_record`) and
visibility-window.py `switched_off_panel_gives_its_edge_back`, whose
`visibility_discriminator` now hides the panel with Auto-hide.

Piece 19 (Visibility where Plasma's panel stays as it is): see the state key
under fault 26. Test: `cover-hiding-test`
`visibilityIsChangedWherePlasmasPanelStaysAsItIs`.

Piece 20 (Panel Studio rows that could not act): in `panelSettingsEditorFields`'s
Pedestals case the `folderPedestal*` fields are inactive on content that takes
no folders (Tasks), `folderPedestalViewAngle` also on a 3D panel (its
`standSeenAngle` is used) and the relief fields everywhere (an opened folder's
stands are `IconScene`'s flat ones); SettingsPopup's `folderStandsApplied`
keeps their section off Pedestals and the Overview then. `canBecomeBar`
decides both offers of `move-into-bar` and the action itself: a shown,
Plasma-held panel without pending changes, and a bar must be able to hide only
where the panel hides (`VisibilityStatus.hidesAtTimes`). Before it, General's
offer acted only while Plasma cut something (`plasmaCut`). Tests:
`folderStandSettingsShowOnlyWhereTheyAct`,
`edgePanelsOfferTheBarForWidgetsBeside`, tst_VisibilityStatus.

Piece 21 (preset trials on a panel that exists): `preparePresetPreview` puts a
native-edge preset on the panel's own edge before the draft is made, its sizes
turned (`keepThicknessAcrossEdges`), so restoring the preset in the trial keeps
the edge too; only a new panel takes the preset's edge, or the opposite one
where Plasma's own panel stands. `PresetPreviewRecord` takes an existing bar
without a `previewToken`, as nothing of it is in Plasma; every host step
already passes bars over (`isBar`). Tests: `presetTrialsLeaveAPanelOnItsEdge`,
`plasma-own-edge-test`, `recoveryJournalTakesABarWithoutAPlasmaMark`.

Piece 22 (glow): `PanelScene3D.litPanelReach` is a holographic panel's own
`hologramPanelGlowReach` while it glows, else Panels > Glow's, and
`litStandReach` the holographic stands' own; both feed `bloomReach` and
`glowReachBesidesMotion`, so the view's room follows. The view spreads only
light brighter than white, which no hologram was, so in 3D none of their glow
settings showed. The light comes from: `platformHologramRim`, the platform's
rim a hair larger, drawn evenly bright (`HologramHalo`, `gathering` 0);
`LookLight.glowStrength`, laid along the outline of a decoration drawn as
light; and for a stand a shell round it (`standHologramGlow`), whose inside
the stand's own light, which writes depth, keeps from shining through. What stands under the stands is then drawn
first (`underStandsBias`), so it still shows through them. Test:
`holographicGlowShinesRoundPanelsAndStands`, which measures the light on the
desktop round them (on the PC's graphics card; llvmpipe spreads none). A bar's
dock tells how far its glow passes the side at the screen's edge
(`DockWindowPolicy.glowPastEdgeSide` of `edgeGlowBounds`; `barEdgeReach`, the
containment's and `Bar.qml`'s `wantedEdgeReach`), and `BarHost::layoutBars`
has the window cover that much of the bar's own margin as `edgeGap`, with
`edgeGapTakesPointer` false: only a hiding bar's gap, and a strip 2 px deep at
the screen's edge along a bar that hides (by which the bar learns that KWin
has shown it), take the pointer. Past
the bar's two ends the same way (`glowPastEnds`, `barEndReach`,
`wantedEndReach`): `BarWindow::EndRoom` holds that room beside the edit
mode's, up to the screen's ends, and leaves it out of the window's input
shape and of `barGeometry`. In 3D the reach is read from the view's own
`drawnBounds` (`PanelScene.barGlowBounds`).
Studio's `panelGlowDrawn` mirrors `PanelScene.panelGlows` (hologram, segments
on a free panel, a decoration, in 3D the platform's texture) and offers Glow
for a 3D panel that wears a plasma blade, where it brightens the plasma
(`panelGlowApplies` in `SettingsPopup`); another decoration's panel keeps a
saved Glow without it widening the light. The stands' own rule
(`standGlowFits`) is unchanged. `glowFitsPanel` goes by the renderer in
use, not the one asked for. Tests: `panelGlowIsOfferedWhereItIsDrawn`,
`edgePanelGlowAgreesWithTheView`, tst_BarView, tst_DockWindowPolicy.

Round parts in 3D: `DecorationScene.solidScene` leaves out what the tubes draw
as a round body; an element without `spines` was taken for one and left out
though no tube draws it. It now stays in the solid. Test:
`test_everyRoundPartIsInTheSolidScene` (every decoration).
A stand's piece of the band goes without the round parts, which stand on the
panel in one place (`DecorationScene.withoutRoundParts`, given to
`StandDecoration3D`'s baker as `decorationData`): a hilt in it raised the icon
over every stand (`rise`). Test: `test_aStandsPieceHasNoRoundParts`. A round
trunk's piece is `laid` on the stand (`DecorationScene.standPiece`): on the
panel its body is a tube, and without it the stand had no surface to wear and
was drawn near black. Test: `test_aStandsPieceHasASurface`.

A solid decoration's maps are worn through `optional3d/DecorationTexture.qml`
(a `Texture` on a `DecorationMap`). Qt Quick 3D 6.12.1 makes a texture's
mipmaps only when it creates the texture (`QSSGBufferManager::setRhiTexture`),
and a new picture of the same size goes into the old texture, so a panel kept
the last decoration's colours. `DecorationMap::replaced` tells of such a
picture and the texture data is let go and taken again, which gives it a new
texture. Test: `aNewDecorationKeepsNothingOfTheLast` (panel, stands,
holographic panel; measured on the PC's graphics card: 0 apart from the
decoration picked first, before 5,205 of 5,205).

The first panel: a load without saved panels and without an old
`dock/position` marks `firstPanel/awaitsEdge`; the recovery pass that makes
missing panels asks Plasma once where its own panels stand and calls
`PanelRegistry::settleFirstPanel`, which shows the built-in panel of a free
edge (`top`, then `side` on the right, then on the left) with all of
`bottom`'s settings instead of `bottom`. The private-desktop tests write
`dock/position=bottom`, all but the start-up test, which checks the rule.
Tests: `aNewInstallationsFirstPanelTakesAFreeEdge`,
`onlyAFirstPanelNobodyPlacedIsMoved`, `plasma-own-edge-test`,
session-startup-smoke.

## Free-panel fixes after 0.1.1-55 — 2026-11-29

Released as 0.1.1-56 on 30 November 2026 (recipe 19f6ca2, tag v0.1.1-56):
the first release published with the Update button, latest and immutable
on GitHub, signed with arch-dock-update-1; checks in the audit folder's
`evidence/PACKAGE-56/` (smoke against 55, F1 42/42, the installed 55
helper accepts it, check-published).

The owner's list of 29 November for free panels (report:
docs/repairs/FREE-PANEL-FIXES-2026-11.md). Piece 1 done: Empty free panels
take dropped items (`droppedContent` in `PanelWindow::panelSettingsEditorFields`
counts `freeHost && type == "empty"`, as the widget's `takesDroppedItems`
does), so Panels > Behavior offers Accept drops and the folder rows; Panels
tab 3 (Behavior) is offered only while `panelBehaviorRows()` holds a row
besides its heading. Edge panels unchanged (an Empty edge panel still lacks
these rows). Test: `PanelWindowCapabilityTest::emptyFreePanelShowsItsBehaviorPage`.
Piece 2: on free 3D panels (`!edgePanel` in PanelScene3D) `pictureHits` tests
`mesh-icon-rest-picture-N` (a never-drawn node at the picture's resting square,
inside `mesh-stand-and-icon`), `mesh-icon-rest-N` no longer follows icon motion,
`mesh-icon-N` moves along `facingRight`/`facingUp`, the entry's
`iconGlowShown` lights the icon glow shells, and `PanelScene.iconMotionMayGlow`
(→ `PanelScene3D.iconMotionMayGlow`) keeps the glow pass on while the chosen
animation can glow; Studio `previewShowsHoverAnimation` shows a free panel's
preview icon hovered on Icons > Behavior. Tests:
`RendererCapabilityTest::freePanelIconsKeepThePointerAsTheyMove` (in
decoration-3d-smoke), `PanelWindowCapabilityTest::studioPreviewPlaysHoverAnimations`.
Piece 3: `hologramBeamGlow` (0-1.5, 1) and `hologramBeamGlowReach` (0-1, 0)
(Icons > Hologram > Projector light, shown with the light, the reach while it
glows): `HologramLook.settings` `beamGlow`/`beamGlowReach`; the 3D
`hologram-light.frag`/`hologram-opening.frag` and flat `shaders/hologram-beam.frag`/
`hologram-opening.frag` keep the part past their limit (0.7/0.3 in 3D,
0.75/0.45 flat) at `glow` of its strength; the reach widens the lens's soft
light and, in 3D, `bloomReach`. Test:
`RendererCapabilityTest::hologramLightGlowFollowsItsSetting`.
Piece 4: PanelScene3D `materialForLook` tints a stand look with
`paletteFromStyle(themeStyle(look)).top` (white for clear looks, own-colour
looks and pictures); a stand glow no longer replaces `emissiveThroughTexture`;
`pedestalGlowFits` mirrors Studio's `standGlowFits`; Same as the panel:
`DecorationScene.standFinish` (decoration body picture `deco-*.jpg`, tint,
metal capped at 0.5, roughness, light colour) when `decorationShown`, else
`pedestalPanelTexture` (the platform's look picture through the stand's own
Texture). IconScene: `glowFits`, `ownColours`. Studio: stand Look choices
drop platform/plate/pedestal unless current. Tests:
`RendererCapabilityTest::standsWearTheirLook`,
`tst_IconScene::test_standLooksKeepTheirColoursAndGlow`,
`PanelWindowCapabilityTest::standLooksLeaveOutPanelForms`.
Review fixes (section 5): each entry counts itself in `motionGlowCount` once
(`glowCounted`/`countGlow`); `bloomReach`/`bloomLevels` follow the lit
`motionGlowCount` (`iconMotionMayGlow`, a glow track or reduced motion, keeps
only the pass and the room), while the view's room (`glowRoomReach`, `glowRoom`,
`overflowPadding`) holds the icons' glow reach whenever the animation may
glow. The lens squares (`openingSpread`, flat `spread`) grow by
`1 + hologramBeamGlowReach`, `lens` shrinking to match, and both
hologram-opening shaders fade the soft light out before the square's edge.
Flat River/Magma stands take a chosen `pedestalColor` again.
Piece 4, Report 2 (Same as the panel = the whole decoration, approved by the
owner): `optional3d/StandDecoration3D.qml` (in PanelScene3D beside
`platformDecoration`, objectName `mesh-stand-decoration`) bakes one straight
relief piece (`DecorationBaker` relief, no icon places, ends 1.5, triangles
1000, the panel's id, choices, half width and picture scale; shrunk by `fit`
when the stand's reach passes 0.9 of the band) and gives its nine maps to one
`DecorationSurface` with `vertexShader: "decoration-stand.vert"` (objectName
`stand-decoration-surface`): planar map coordinates from the stand's own x/y
turned back by `standTurn` (the stands' `pedestalTurn`), `upperSurface` from
NORMAL.z, displacement by the shape map at `reliefLevel` round
`baker.reliefBase` (new C++ `reliefBase`/`reliefTop`: the most common and the
highest top height) times `uv1.x`, and the key light per vertex as the
`lightWay` varying (decoration-surface.vert now passes `lightInSolid` the
same way, so the panel is unchanged); levels from `platformDecoration.level`.
`PanelScene3D.standsWearDecoration` (pedestalLikePanel, decorationShown,
!edgePanel, not holographic, no picture relief) and `standDecorationShown`
(+ piece ready; the gate also needs `pedestalTextureLook === "panel"`) switch
`pedestalShownMesh` to `PlatformGeometry.topReliefMesh(pedestalMesh,
standTopAllowance)` (only the top cut, uv1.x 1 inside it, 0 on its outline,
elsewhere and below three rows; `standTopAllowance` = the largest of
8000/6000/4000/3000/2000/1000 within three quarters of what
`entryTriangleParts.others` (stands now counted under every entry, tiles or
not), the platform and parts leave under the index limit) and both stand models'
`reliefMaterial` (`wallLights: 0`, a new DecorationSurface uniform the panel
keeps at 1); `pedestalPanelTexture` is "" while the piece shows; entries add `pedestalReliefRise` to
`standFootLift` and the lens. Studio: `standsWearDecoration()` hides
`pedestalColor`/`pedestalOpacity` unless folder stands follow the panel's.
A decoration without a picture lends stands no texture (no `themeTexture`
fallback); `standHologramMaterial.ownColour` is the decoration's light colour. Tests: `RendererCapabilityTest::standsWearThePanelsDecoration`,
`tst_PlatformGeometry::test_pedestalTopsCutForADecoration`,
`PanelWindowCapabilityTest::standsWearingTheDecorationHideColourAndOpacity`.
Report 3 (everywhere, 30 Nov): DecorationBaker `outline` (rings in path px,
even-odd; flat only, not in a solid's input) cuts every flat picture with a
full-size mask and DestinationIn, crops it to the outline's box and drops
emptied light groups (`cutToOutline`). `renderers/StandPiece2D.qml` (flat
baker per window, `PlatformGeometry.pedestalTopOutline(kind, 16)`,
`pedestalIsRound`, `ready` only for the Shape it was cut for, `level(group)`
from `levels`) is owned by PanelScene (`flatStandsWearDecoration`: freeHost,
flat decoration, `standsWearPanelLook`) and FolderTrackHost
(`folderStandPiece`, fed by main.qml: decoration, choices, `decorationLevels`
= PanelScene's flat `decorationItem` or PanelScene3D `decorationLevels`,
`decorationHalfWidth`). IconScene `standPiece` (QtObject), `standAppearance`
(FolderTrack passes the panel's look for stands only), `wearsBody` (sides in
`standFinish`'s picture and tint, settings only) and `wearsPiece` (+ ready
and kind) with `pedestalTop` (DecorationLayer base + groups, affine top
mapping, turned only for faceted shapes), one `standBody` layer for the
hologram, Float's phase 0..4. Wired through DockEntry, main.qml's live
delegate, PanelScene's default delegate, LivePanelPreview and FolderTrack.
3D holographic stands: StandDecoration3D's own material as light (`light`,
LookMaterial). PanelDecoration2D
`level(group)`. Studio `standsWearDecoration(..., prefix)` on any tier that
can wear a decoration, folder rows too. `standFinish` tint adds the
material's own.
Piece 6 (an opened folder's names, 30 Nov): FolderTrack's names and notice,
FolderExpansion's heading, notices, names and selected name, and
PanelScene3D's `mesh-gizmo-hint` are the module's `DesktopLabel`
(Plasma ShadowedLabel's method without Plasma: QQC2.Label, white, plain
text, wrapping, `renderShadow`; `layer.effect` Qt5Compat `DropShadow`
radius 4, samples 9, spread 0.35, offset 1, black; a 0.45 black backing
under software drawing; PKGBUILD depends on qt6-5compat;
`wrapMode: Text.NoWrap` where they were one line), on whole pixels of their
window (FolderTrack: rounded with
`child.x/y`; FolderExpansion: against the viewport's content position; the
hint: a whole-pixel width). IconScene `restingReach` (half the icon's square,
or of its tile or style tile where larger); FolderTrack's child `iconRise`
(`restingIconRect.y - restingReach`) puts a name above its icon at
`min(-(h + 4), iconView.middleY + iconRise * drawnScale - h - 4)`, and
`drawnBounds()` the same. FolderTrackHost's planner (`boxes()`) still allows
for a name above at the cell's top. Tests:
`tst_FolderExpansion::test_trackWordsAreTheDesktopsAndClearTheirIcons`,
`test_popupWordsAreTheDesktops`; the hint's style and `renderShadow` in
`RendererCapabilityTest::gizmoEditsTheTransformWithTheMouse`;
`ValidateRenderingModule.cmake` lists DesktopLabel, FolderTrack and
FolderExpansion among the host-neutral sources.

## The Update button, and Arch Dock after Qt updates — 2026-11-27

Breakage fix step 5 (plan: evidence/BREAKAGE-FIX-S5/final-plan-v5-key-on-pc).
Implemented and checked (docs/repairs/BREAKAGE-FIX-2026-11.md, Step 5):
focused tests, a read-only review and four checks of its fixes, test
packages with the release check, the package smoke, the clean-root check
(F1), the rehearsal (R1b), the hand-over runs (R1a/R1c) and the complete
suite. The update key was made at the package step (29 November):
`data/update-keys.txt` lists `arch-dock-update-1`, so a release build of this
code offers updates; a development build has no release and offers none. Follow-up of 28 November (the owner's answers):
no renderer names under Studio's preview or on its cards; switched-off
controls show faint words (the palette's words are set for active and
inactive only); Plasma's line at once after an update. Panel numbers, 29
November (docs/repairs/BREAKAGE-FIX-2026-11.md, "Panel numbers are never
given out again"): a new free-N or panel-N is never given out again
(`PanelNumberStore`, see the panel numbers line below).

- Qt updates: `qt_add_qml_module(arch-dock ...)` compiles QML to bytecode only
  (`QT_QMLCACHEGEN_ARGUMENTS --only-bytecode`, `NO_GENERATE_AOT_VALIDATION`),
  which removes 36 ahead-of-time imports (4 `Qt_6_PRIVATE_API`). The bars'
  `QNativeInterface::Private::QWaylandWindow` is looked up at run time
  (`BarWindow::waylandWindowPartAvailable`); without it `canHide()` is false
  on `/Bars`, `BarHostSupervisor::canHide` follows it and Studio shows L33 in
  place of the hiding choice. `qt-private-interface-test` (readelf over every
  program and plugin) and its source guard keep it so. PKGBUILD writes
  `qt6-base>=X.Y` and `qt6-declarative>=X.Y` from `qt-build-version`.
- pacman hook `share/libalpm/hooks/arch-dock-qt.hook` and its script
  (`data/arch-dock-check-qt.in`): tools by full path, the loader with a
  cleared environment, at most one line, always exit 0 (`qt-hook-test`).
- Version and key: `cmake/ArchDockUpdateKeys.cmake` reads
  `data/update-keys.txt` (one ECDSA P-256 key; a release build refuses none
  or two) and gives the Update button's places (`archdock_update_places`: a
  rehearsal build points its tools, pacman's lock and GitHub into its own
  root). `src/ArchDockVersion.{h,cpp}` holds them; `arch-dock --version`.
- Release files: `tools/release-files.py` (make, verify, check-published,
  check-key-place); `update-manifest.json` format 1 plus `update-manifest.sig`;
  86 shared vectors that the C++ and Python readers judge alike (strict
  JSON: no raw control character inside a text).
- Root helper `lib/arch-dock/arch-dock-install-update` (src/updates/helper):
  pkexec, a system scope of its own, the signature before anything else,
  libarchive package rules, exit codes 0, 2, 10-22; `--check-only` and
  `--about` as the user. Polkit action `org.archdock.ArchDock.install-update`
  (auth_admin). Finisher `lib/arch-dock/arch-dock-finish-update` (POSIX sh,
  through `systemd-run --user`, which gets the session's `XDG_RUNTIME_DIR`
  and bus address through `CommandRunner::runInSession`; result file in
  `$XDG_RUNTIME_DIR`; its notices through `busctl --user -- call`). When
  Plasma's restart fails it waits up to 20 s for a notice service
  (`NameHasOwner`, which starts nothing), sends "Plasma did not come back"
  once (5 s for the answer), then asks for Arch Dock, as the plan orders.
  Arch Dock is often back already (its KWin window watcher starts it at the
  first window event) and shows "Restarting…" until the finisher ends; once
  the finisher has written plasma-not-back, its last word, Arch Dock shows
  L27 at once and opens Studio on Updates, and Quit (L36), Restart Arch Dock
  (hidden: `canRestart`) and the looks wait until the finisher has ended.
- Backend: `src/updates/ArchDockUpdates` (QML context object
  `archDockUpdates`, never on the bus) takes an `Environment`;
  `Environment::system()` gives the real places. `UpdateHold` refuses every
  change to panels, profiles and Studio's settings with `update-active`
  while an update runs (from Update Now, or Restart Arch Dock, until the
  restart); not held: the daily-look switch, which panel Studio opens on,
  what Arch Dock records by itself to follow Plasma and the screens, and a
  bar's Plasma widgets (their settings and Remove act in the bars'
  program). Changes under way are counted and waited for before the
  restart. A look GitHub answered is the day's look (`updates/lastAnswer`);
  one that ended in L1 or L2 (GitHub not reached or no usable answer, or
  pacman or vercmp failing here) is tried again at the hourly tick. Every end of an update before the
  restart goes through `endUpdate()`, which also lets a Quit that waited for
  the Stop go on; a Quit while the update installs is refused with a notice
  (`QuitRefused`). The verified release is kept in the state folder for the
  next start's Done, which shows what it fixed. `CommandRunner` refuses
  pkexec, systemd-run and `pacman -U`, and the network layer every request,
  in a build without a release and a key. Notices through KNotification
  (`data/arch-dock.notifyrc`).
- Studio: section 8, Updates (`qml/runtime/StudioUpdatesPage.qml`). While
  an update holds the settings, every way into another page leads to
  Updates; Restart Arch Dock asks about unapplied changes first, as Update
  Now does.
- Tests: update-manifest-test, release-source-test, update-download-test,
  update-package-check-test, update-helper-test, update-finisher-test,
  update-installer-test, update-guard-test, release-files-test,
  qt-hook-test, qt-build-check-test, qt-private-interface-test,
  install-docs-test, studio-updates-page-test; T3 and T5 extended.
  `tests/check-package-release.sh` (T6) runs in the package smoke.

## Bars and edge panels: one window per bar, popups at the bar, free places on the screen — 2026-11-27

- `plasma-dock-widget/contents/ui/DockWindowPolicy.js`: `overlayWanted`
  is true only for a dock in a Plasma panel (`plasmaPanel`, containment
  `org.kde.panel`, known from the first frame) that is always shown; only
  such a dock uses `OverflowHost`. `barReachWanted`: every bar whose dock
  has stands or holograms reaches past itself in its own window (`barReach`
  → the containment's `wantedReach` → `Bar.qml` → `BarWindow::place`),
  hiding or always shown. An always-shown bar's dock used to go into
  `OverflowHost`, a full-width layer-shell window over the bar, which took
  the bar's clicks (finding 8) and which KWin's Show Desktop hid (it spares
  only windows of the program owning the desktop window, plasmashell).
- `OverflowHost` shows itself at once but hides a turn later (`leave()`,
  `Qt.callLater`): when Plasma removes a panel, the placeholder loses its
  window while Plasma still takes the panel apart, and hiding the host window
  in the middle of that crashed plasmashell now and then (Plasma 6.8.4: the
  half-gone `PanelView` hears `visibleChanged`, and `restoreAutoHide()`
  disconnects a connection its destructor has already let go). Any other
  window that belongs to a panel must not be hidden from there either. Tests:
  `overflow-host-test`, `folder-interaction-smoke` (a panel with stands
  switched off).
- Bar popups: `plasma-bar-shell/contents/applet/CompactApplet.qml` finds
  its bar (`barItem`, the ancestor with `wantedReach`); while the bar
  reaches past itself its `AppletPopup` is `floating` with `visualParent:
  barAnchor`, an invisible item in the containment as long as the widget
  along the bar (`Kirigami.ScenePosition` differences) and as deep as the
  bar across. libplasma 6.8.3 `PopupPlasmaWindowPrivate::updatePosition`
  pads a non-floating popup's anchor to `window()->mask().boundingRect()`
  (the bar and the shown rects); a floating one anchors to its visual parent
  alone. The system tray is an embedded containment with its own popup
  (`objectName: "popupWindow"`, `visualParent: root`): the bar containment
  finds it in the tray's `data` (`findTrayPopup`, beside the expander
  search) and binds `floating` and `visualParent` (`trayAnchor`) while
  `wantedReach > 0` (`Binding.RestoreBindingOrValue`). Tooltips, placed the
  same way, are left as they are (the owner's choice).
- Every bar window has an input outline (`Bar.qml` `WindowInputShape`
  always enabled; the whole window when nothing reaches past the bar):
  libplasma places a non-floating popup's and a tooltip's anchor by the
  mask's bounding rect, and an empty mask gave `QRect()` at the window's
  corner, so a left bar's popups and tooltips opened over it. The bar
  shell's `CompactApplet.qml` separator anchors by the popup's padding
  (`-dialog.topPadding` …; the `*Margin` names it used do not exist), with
  `appletParent.extraWidth/extraHeight` and content margins, as Plasma
  6.8.3's own shell does; the content margins are bindings on the bar's
  current edge (`separatorShown`), cleared from content that leaves the
  popup (`contentBesideSeparator`), where Plasma sets them once. The popup's
  `appletParent` is `enabled: dialog.visible` (QTBUG-146992: a hidden window
  counts as active while its transient parent has the focus, so its
  shortcuts matched), as in Plasma's own container.
- A hiding bar covers its floating gap: `BarHost::layoutBars` passes the
  record's `floatingMargin` as `edgeGap` when the bar hides and nothing
  stands between it and the screen's edge (`beside == 0`);
  `BarWindow::place` takes the gap out of the margin (`m_gap`, at most the
  margin) and adds it to the window's depth, `barGeometry()` leaves it out,
  and `Bar.qml` keeps the containment off the edge by `edgeGap`, the gap in
  its input band. KWin's edge reveal leaves the pointer at the screen's
  edge, now inside the bar's window, so the bar sees it come and go
  (finding 42).
- A bar's launcher drawings (`barWidgetIconRepeater`) take the count of
  `barWidgetIcons` as their model, each delegate reading its entry by index:
  made anew only when widgets come or go, not each time the bar resends the
  list (every hover).
- `OverflowHost.qml`: `placeholderInPanel` comes from
  `Kirigami.ScenePosition`, which follows every ancestor's x and y
  (`placeChanged()` and its Connections are gone); `depth` is the panel
  window's depth across its edge plus the reach (Plasma's panel window
  includes its floating margins: 92 px round a 68 px widget). ScenePosition
  ignores transforms, so Plasma's short edit-mode reorder slide (a
  `Translate` on the applet's container) is not followed, only its end.
- Free panels: the backend's move command carries `space: "screen"`
  (`setPresetFreeHostGeometry`); the widget converts with
  `DockWindowPolicy.freeTarget(requested, container.layout.mapToItem(null,
  0, 0), space)`, the inverse of Plasma's scene read-back (right-to-left
  desktops too; off only during the desktop's 200 ms `LongDropBehavior`
  easing after a panel comes or goes), and keeps the place inside the
  widget area (`max(0, …)`, as Plasma keeps its widgets out of panels'
  room). A command without `space` keeps its widget-area meaning. Saved
  records are read as screen places, with no conversion (the owner's
  choice). `src/panel/FreeGeometrySettle.h`: when a command moves the
  panel, the read-back waits for the place asked for (±1 px) or 400 ms
  (`kFreeMoveSettleMs`), not just three equal samples.
- Plasma's desktop (6.8.4, `GridLayoutManager`) follows what a widget asks
  only while it holds a place for it: a free panel it had no room for at the
  size asked at one moment (when just made, or in a preview) stood at that
  size for good, also when it then asked for less. The widget now asks to be
  placed again 50 ms after its size changes (`DockWindowPolicy.takeDesktopRoom`
  with Plasma's own `itemIsManaged` and `positionItem`), only while Plasma
  does not hold it, it is smaller than it needs and is not in Plasma's edit
  mode. Test: `dock-window-policy-test` (Plasma's own module).
- Tests: `dock-window-policy-test`, `overflow-host-test` and
  `free-geometry-settle-test` (new); `bar-view-test` (the edge gap),
  `bar-host-smoke` (a floating auto-hide bar's window covers its gap and the
  bar hides again after an edge reveal), `panel-window-capability-test`
  `dockWindowsAndBarPopupsFollowTheirRules` (the wiring),
  `runtime-ui-interaction-smoke` (a free panel exact under a 66 px top panel
  and kept out of its room) and `preset-audition-matrix-defaults` S12 (a
  preview's end and a recovery exact under a top panel). Each new check
  fails on `4f897d1`: `evidence/BREAKAGE-FIX-S4/tests-on-old-code/`.
- `tests/run-wayland-hardening-matrix.sh` waits for Arch Dock's record of
  the bottom panel (`wait_for_panel_registry_value bottom nativePanelId`)
  and for its own placement (`wait_for_applied_native_placement`) before
  changing screens, as the profile, preset and session-startup matrices do:
  `wait_for_owned_panel` sees only Plasma's side, and a placement asked for
  in between failed with `containment-missing`.

## Crashes stopped: no 3D carried between windows, live textures let go, Plasma's screen-off reads — 2026-11-26

- Qt Quick 3D numbers a scene's nodes per window (`QSSGRenderNodeHandle`
  version and index, `QSSGGlobalRenderNodeData::reindex`) and keeps a node
  whose version equals the window's current count; a View3D carried into
  another window could then index past the end of `globalTransforms`
  (the stl_vector assert of Plasma's four aborts). `PanelSurfaceLoader`
  (`windowHeld`) and `IconScene` (`solidViewHeld`) drop their 3D Loaders in
  `Window.onWindowChanged`, which Qt emits post-order during
  `derefWindow()`, before `refWindow()` of the new window; a zero `Timer`
  rebuilds them in the new window. A window hidden and shown again keeps
  its 3D (no hidden-window rule). `QQuick3DViewport::itemChange` never
  emits `windowChanged`; tests find views by walking `childItems()`.
- 3D switched off in place (`true3DWanted` false while the window stays
  shown): `PanelScene3D.releasing` nulls every live `Texture.sourceItem`
  and the four scene `ShaderEffectSource`s and hides the View3D; the Loader
  (`active: true3DLoaded`) goes off after two `frameSwapped` (each followed
  by `update()`) or 250 ms. Its source and `Qt.binding` properties are set
  once (`synchronizeScene`); `setActive(false)` keeps them, so a scene made
  again follows its settings. `PanelScene3D`'s `Component.onDestruction`
  nulls all nine live sources; glyph and tile textures also follow
  `IconScene.goingAway`. Every `Texture.sourceItem` binding in
  `optional3d/` checks `Window.window` (RendererCapabilityTest
  `liveTexturesAskForTheirWindow`).
- `IconScene.grabGlyph` takes no picture while `goingAway`, before
  `Component.onCompleted` (`pictureTakingAllowed`) or without a shown
  window, and drops a late answer; `PanelScene.measureSurfaceTone` waits
  while the 3D lets go or changes window and drops answers once
  `sceneGoingAway`.
- The backend (`src/main.cpp`) sets `QSG_RENDER_LOOP=basic` before
  `QApplication` unless set, makes one `QQuickWindow` to fix the loop
  (`QSGRenderLoop::instance()`), then unsets it for the programs it starts.
- Plasma 6.8 `Panel::panelConfig()`/`panelConfigDefaults()` are invalid
  when `max(screen, 0) >= screenCount` (a windowless panel whose screen
  went away), and its getters and setters crash in `KConfigGroup`.
  `PlasmaPanelScreenGuard.h` (`plasmaPanelScreenGone`, -1005) guards every
  script touching alignment, offset, height, lengths, length mode, hiding,
  floating or opacity: the adapter's (`placementScript(..., needsScreen)`;
  edge and screen scripts are exempt), `nativePanelTemporarilyHidden`, the
  new-panel set-up (-7), the preset visibility snapshot, preview capture
  (`{screenUnavailable: true}`) and restore (-2), and the lifecycle test's
  snapshots. `PlasmaPanelAdapter::applyPlacement` moves a panel off a gone
  screen first (its screen field's mutation, then reads again from the
  start), once, and logs it ("stood on a screen that is gone: moved to
  screen N"); still without a screen every field fails with
  `ScreenUnavailable` before any other change. A screen mutation never goes
  to a screen Plasma lacks (`plasmaScreenMissing(<index>)`), nor does the
  preset preview restore. `PlasmaPanelAdapterTest
  everyPlasmaScriptAsksForTheScreen` scans `src/` for unguarded scripts.
  The lifecycle test waits for Arch Dock's own placement to finish
  (`wait_for_applied_native_placement`) before freezing Plasma for a
  fixture; stopping it mid-placement left a rollback queued for Plasma.
- The flat 3D icon's glow (`flat-icon-solid-glow`) is a sibling of the solid
  with its position, rotation and `scale * (1, 1, stretch)`.
- Tests: `window-move-3d-smoke` (private KWin: `threeDViewsNeverEnterANewWindow`,
  `threeDPanelLetsGoInTwoSteps` with freed memory overwritten, and
  `newWindowNeverReadsAnotherWindowsNodes` at counts 0 to
  `ARCHDOCK_RENDERING_CARRIED_COUNTS`, default 24). The smoke's default
  private session is 240 s.

## Light again: idle motion, covered panels, Studio readings — 2026-11-26

- 3D icon relief defaults to "auto" (made at once from the picture);
  "modelled" (TripoSR through `arch-dock-icon-object`) only when chosen.
  3D quality defaults to "medium" (MSAA) instead of "high" (SSAA).
  `SettingsMigration::lightenLegacy3DDefaults` turns a saved record's
  "modelled"/"high" (top level and both `previousFlatLook` copies) back
  once: `PanelRegistry::load` under `migrations/lightDefaults3D`, worked
  out before the stored-panels branch and skipped while
  `profile-apply-journal.json` exists (then given in the same run once the
  apply is put right: `PanelRegistry::applyDeferredLightDefaults`); its own
  backup failing gives it up instead of blocking the load, and the mark is
  set once decided. Saved profiles through
  `ProfileManager::lightenSavedProfilesOnce` (`migrations/
  lightDefaults3DProfiles`, one `backUpProfiles` capture, tried once).
- The icon helper: started by `IconModel` through `systemd-run --user
  --scope` in `background.slice` (`CPUWeight=idle`, `MemoryMax=5G`,
  `MemorySwapMax=0`) when the user manager runs, directly otherwise (and for
  `ARCHDOCK_ICON_OBJECT_HELPER`); `RLIMIT_DATA` 5 GiB, no core files, idle
  class and lowest priority; exits 5 with less than 4.5 GiB `MemAvailable`
  (`ARCHDOCK_ICON_OBJECT_MEMORY_MIN_MB`). ONNX Runtime without its CPU
  arena, memory pattern or pre-packing. With `--remove-unreadable` (the
  dock's own pictures) an unreadable picture is removed before the network
  loads; otherwise it is refused (exit 4). Any failure of the helper's own
  (memory, the network, the disk) ends the batch and writes no `.failed`
  marker; `IconModel` asks for those icons again ten minutes later, without
  limit when memory was short (exit 5) or the picture could not be written,
  and at most three times when the helper failed otherwise
  (`ARCHDOCK_ICON_OBJECT_RETRY_MS` shortens the wait for tests). `IconModel`
  writes pictures with `QSaveFile`.
- `HologramClock` (singleton): one 33 ms or 66 ms timer, 66 ms while
  `pointedAt` is 0 (`HologramPointer`, a `HoverHandler` in `PanelScene`,
  `FolderTrack` and `FolderExpansion`); runs only while held. Panel
  decorations (2D and 3D) step their own running clock by its steps times
  their speed (a step under a second; its restarts are no step).
  `IconScene.shown` (panel-level: `PanelScene.entriesAnimatable` through
  `entryLoader.scenePanelShown` and `DockEntry.panelShown`, never the
  entry's own `onTrack`) gates `hologramMoving`.
- Covering: `windowsCoverArea(windows, area, underWindows, panels)` and
  `windowCoverSignature` (WindowModel.h): solid (KWin opacity >= 0.99),
  shown, not minimised, current-desktop windows; rect subtraction over
  whole pixels, so windows side by side count; Plasma's shown panels hide
  what lies under them on the desktop; above-window panels only under a
  full-screen window KWin lifts above docks (active, or the active window
  off its screen, as `Window::isActiveFullScreen`).
  `PanelWindow::panelAreaCovered(area, underWindows)` adds Show Desktop,
  heard from KWin's `org.kde.KWin /KWin showingDesktopChanged` (KWin's
  scripts have no `workspace.showingDesktop`); `coverRevision` is published
  at most every 200 ms and only when the signature (windows, Show Desktop,
  Plasma's panels) changes. `WindowWatcher` watches `org.kde.KWin`: a KWin
  gone or back clears the window list and loads the script again. The widget
  asks from its authoritative representation with `panelScene.drawnBounds`
  mapped to global and clipped to its drawing window, and sets
  `PanelScene.sceneResting` (motion only: the 3D view stays drawn and takes
  input, `PanelScene3D.inputAllowed`). A bar reads `BarWindow.concealed` as
  `Window.window.concealed`.
- `PanelScene3D` recomputes its projection when `projectionStale` (camera,
  content and anchor transforms, entry count, node size/stand/position)
  and once a second, not every frame. Flat and 3D icons share
  `PanelScene.entryRowModel` (keys from `entryKeysOf`, unique); 3D nodes
  read `entryItemsByKey` / `entryGeometryByKey`, so an insert or removal
  builds only its own node.
- Status: `SystemStatus` samples while a panel shows a status segment
  (`runtimePanelDefinition`, drafts and auditions included) or Panel
  Studio shows readings (`setStudioStatusShown`); only a panel's need
  raises `contentRevision`. `overlayRevision` reloads the Studio's
  Notifications page; nothing reloads it for a reading; `dockEntriesRevision`
  lays fresh entries over the session (`withLiveEntries`, at most every
  300 ms, only when `drawnEntriesKey` changed). After a stale reading,
  `m_awaitingSample` keeps the found sources until the first new sample,
  which measures a fresh 250 ms CPU interval.

## Panels are not lost; removed panels are kept; no silent "off" — 2026-11-26

- Removal reports: the dock widget calls
  `panelRemovalReported(panelId, removing, appletId)`
  (`panelRemovalRequested` stays, forwarding applet -1). A report from an
  applet other than the record's own (`freeDockAppletId` /
  `nativeDockAppletId`) is ignored. Each report keeps the panel's ownership
  token (`panelOwnershipToken`) and is dropped if a newer panel took the id.
  A report in the first 90 s after Arch Dock or Plasma started, while
  plasmashell itself is under 120 s old (`plasmaShellAge()`, from its
  process start time; unknown counts as young), is a put-back report
  (`PendingRemoval.putBack`): looked at like any other (Plasma keeps a
  widget while its removal can be undone), and once the widget is
  confirmed gone it is put back (`restoreFreePanelHost`; an edge panel
  through the native recovery) instead of deleted. Arch Dock starting next
  to an older Plasma takes reports as they come.
  `checkRequestedRemovals` treats a panel as gone only after two looks at
  least 30 s apart (`PendingRemoval.missingSince`) while
  `plasmaDesktopsLoaded()`; a free panel is "missing" when
  `synchronize(panelId, false)` says Deferred, or Detached (an earlier try
  let go of it), an edge panel when its `nativePanelId` is gone. An edge
  panel with no Plasma panel recorded, or whose Plasma panel is there
  without its own dock widget (`nativeDockAppletPresent` answers no: only
  the widget was removed), ends its report, and the native recovery
  reattaches the widget; no answer from Plasma keeps it waiting. The report stays until the panel is gone from Arch Dock too: a
  failed hide, keep or delete step is tried again about 30 s later
  (`synchronizeFreePanels` and `recoverNativePanels` skip panels with a
  report). Reports expire after 10 minutes (`removalReportLifetime()`,
  `ARCHDOCK_REMOVAL_REPORT_LIFETIME_MS` for tests); the hash is copied and
  written back, never referenced across a Plasma call; the desktop is
  synchronized (`updateDesktopSuite`) only when a look changed something,
  so the native recovery's final attempt is not restarted every 5 s.
  Built-in panels are hidden.
- Reports outlive a stop of Arch Dock, not of Plasma: `PendingRemovalStore`
  (`pending-removals.json` in the app data folder: the panel, its widget and
  its ownership token, and `plasmaRun()`, which names one run of plasmashell
  by the boot, its process number and its start time). Written by
  `saveRemovalReports` whenever a report comes or ends
  (`endRemovalReport`), put-back reports left out; the file goes with the
  last one. `takeUpRemovalReports` reads it at the end of the constructor,
  before the first look for lost widgets, and drops the reports of another
  Plasma, of a panel that is gone and of one with another token. A report
  taken up waits its full 10 minutes anew.
- Kept settings: `RemovedPanelStore` (`removed-panels.json` in the app data
  folder; newest 10, at most 20 stored, 8 MB cap; no reading or writing
  through a symlink). The deletion paths here (confirmed removal, Detached
  free panels, Remove Panel) call `keepRemovedPanelSettings` first and
  delete only with a kept copy; a failed deletion forgets the copy again.
  `keep()` drops nothing: `trim()` runs from `reportRemovedPanel`, after a
  deletion went through, so a refused removal leaves the list as it was.
  Applying a profile is not one of these paths (it has its configuration
  backup). `removedPanels()` lists
  them; `bringBackRemovedPanel(key)` creates a panel of the same kind (free,
  bar, Plasma edge panel; an edge with a Plasma panel or another dock on it
  refuses, as Panel Studio's add page does), applies the record without its
  host keys (and without its name if another panel has it), puts a free
  panel at its saved place, and forgets the copy only once the settings are
  saved. Panel Studio's new-panel page lists them with Bring back.
- Panel numbers are never given out again: `PanelNumberStore`
  (`panel-numbers.json` in the app data folder, `{"free": N, "panel": M}`,
  outside the settings file and the configuration backups, so a restore
  cannot lower it; never read or written through a symlink). A new free
  panel gets `free-N`, a new edge panel or bar `panel-N`
  (`PanelRegistry::nextPanelId`), N one past the highest of its kind in:
  the saved number, the live panels, the old v1 list, a text search of the
  data folder's own `.json` files, `profiles/`, each backup's settings and
  profiles and the `themes/` folder names (`found()`: at most 4096 files;
  links, files over 8 MB and unreadable files are skipped and logged), and
  what Plasma shows (`PanelWindow::notePlasmaPanelNumbers`, one read-only
  script at the start of `createFreePanelTransaction` and just before
  `addPanel` in `createNativePanel` and `createBar`: every Plasma panel's
  `ArchDock` panelId and every dock and control widget's `General` panelId;
  no answer, one log line). The number
  is written down before the record, so a creation that fails later still
  uses it up; none is given while the saved panels cannot be read (edge
  panels and bars are refused then too, as free panels were), when it
  cannot be written, or past 999,999,999. Built-ins, trial (`free-x…`,
  `panel-x…`) and imported (`free-p…`, `panel-p…`) ids carry no number.
  Profiles keep their own panels' numbers; Bring back gets a new one.
- Remove Panel: `removePanel` returns `{success, errorCode, message}`; on a
  two-copies conflict `removeEveryOwnedFreePanelHost` removes every copy
  with the record's token (refused when Plasma's widgets are locked) and
  the record is finished directly. The widget calls
  `removePanelOfWidget(panelId, ownerToken)`, which refuses a free-panel
  widget whose token is not the record's and a panel id Arch Dock no longer
  has (`panel-not-found`; `removePanel` itself still answers success for an
  unknown id), and shows a refusal for 8 s, also when the D-Bus call fails
  (Arch Dock quit or not answering).
- Stops: TERM/INT record no stop (`IntentionalStop::active()` also drops
  old `reason: "signal"` records) and leave the KWin scripts loaded, so the
  next window change, a panel or the menu starts Arch Dock again; quit
  keeps a stop (on-demand activation refused; a direct start such as the
  menu entry runs) and releases the KWin scripts; each logs one plain line.
  `arch-dock --resume` clears the stop and asks the session bus to start
  the service. The dock widget shows "Arch Dock is stopped" + Start on a
  free panel (over its icons after 3 s, `backendStopped`) and on an edge
  panel with nothing on it (compact: the sign, words on hover; the sign in
  the panel's own colours, light only on the dark notice over icons); while
  stopped every panel's menu has Start Arch Dock (`startArchDockAction`);
  bars go with the bar host while Arch Dock is stopped.
- Tests: `RemovedPanelStoreTest`, `PanelNumberStoreTest` (what counts as a
  number, the saved numbers, the search), `PanelRegistryTest` (never again,
  over a restart, each place on its own, a lowered, broken or higher saved
  number, the highest number, blocked saved panels, profiles, Plasma's
  numbers, a restore), `IntentionalStopTest`,
  `PanelWindowCapabilityTest::barsFollowTheirRecords` (remove and bring back
  a bar, under a new number, a profile saved before the removal unchanged;
  refused while a Plasma panel stands on its edge; a widget's Remove
  Panel for an unknown panel), `removalReportsAndRefusals` (a second
  copy's report, a start-up report and its expiry, a leftover widget's
  token, Plasma not answering leaves the kept list as it was, settings that
  cannot be kept leave the panel), `run-session-startup-smoke.sh` (TERM
  recovers; Start starts it), `run-plasma-lifecycle.sh` (zero-match phase
  expects the put-back; final phase: two copies, Remove Panel, Bring back
  past a leftover widget with the removed panel's number, numbers kept over
  the restart, Plasma's numbers skipped in each of the four places),
  `run-profile-matrix.sh` (P1b: a second apply keeps every number and
  widget; P1c: a leftover widget with a profile panel's number refuses the
  apply with `profile-foreign-host-conflict`).
  The lifecycle test had not run in full since October: the template
  phases now start once the built-in Bottom panel is in Plasma (its
  start-up recovery 5 s after the last desktop change raced their
  panel-set comparison, failing the code before this step the same way),
  and its Empty checks follow 36ce959 (an Empty free panel shows its own
  entries; an Empty edge panel carries the dock widget). Its screen-off
  phase crashes the private plasmashell 6.8.3 (SIGSEGV in `KConfigGroup`
  under `evaluateScript`) with the code before this step too: open;
  `ARCHDOCK_LIFECYCLE_SKIP_OUTPUT_CHANGE=1` leaves that phase out, with a
  log line. Its "unsupported floating refusal" geometry check fails often
  (8 of 14 runs that reached it on 25-26 November, the code before this
  step included).
- Step 1 of `docs/repairs/BREAKAGE-FIX-2026-11.md` (closed: Reports 1 and 2).

## `main` is the published 0.1.1-54 again; unfinished widget work on a branch — 2026-11-25

- The four commits after 0.1.1-54 (`b4d4a3e`, `2db8255`, `ba0225e`,
  `6619984`: bar widgets drawn by the dock as 3D icons and holograms, faces
  photographed each second, a temporary diagnostic timer, Plasma panel
  widgets hidden while drawn) are reverted on `main` in one commit and kept
  on the branch `widgets-3d-wip`. The tree is 0.1.1-54's (`812081d`).
- First step of the breakage fixes of November 2026; the running report is
  `docs/repairs/BREAKAGE-FIX-2026-11.md`.

## The backend is a widgets application: KDE's file dialogs — 2026-10-30

- `src/main.cpp` makes the backend a `QApplication` (`Qt6::Widgets` found
  and linked into `arch-dock`). Plasma's platform theme gives Qt Quick
  Dialogs the native KDE helpers (file, message, colour) only in one
  (plasma-integration `KdePlatformTheme::usePlatformNativeDialog`,
  `qobject_cast<QApplication *>`); a `QGuiApplication` got Qt's non-native
  dialogs, whose file dialog lists no devices.
- Every `FileDialog` (`IconProperties.qml`, `ProfilePage.qml`, the two in
  `SettingsPopup.qml`) is now KDE's file window. The Studio's `ColorDialog`
  keeps the Qt Quick one (`ColorDialog.DontUseNativeDialog`). The two
  `MessageDialog`s (`unappliedChangesDialog`, the profile remove question)
  become KDE's boxes: Qt Quick Dialogs has no per-dialog switch for them
  (only `Qt::AA_DontUseNativeDialogs`, for every dialog).
- The Studio's pages import `QtQuick.Controls.Basic` and no Kirigami theme
  colours, so they look the same (compared pixel for pixel on the private
  desktop); the non-native dialogs' default style (KDE's) draws properly
  now that a widgets application backs it.
- From the owner's 0.1.1-53 picture 3 (30 Oct): "i can't access to my
  files none of my disks are there!". Pictures:
  `/mnt/F/archdock-audit-2026-10-08/evidence/P4-*`.

## Flat edge holograms from the middle of the bar; a hiding bar's window holds them — 2026-10-30

- `PlatformGeometry.hologramLayout` gives every panel one light. With no
  stand the lens lies in the middle of the icon's cell (`opening` 0) on an
  edge panel as on a free panel's path; the light reaches 0.95 x Light
  height (`lift`) and 0.42 of an icon into the icon's near part, half-width
  0.59 at its end, fade 1.6; the scene turns the frame by `standDirection`
  (top down, left right, right left, bottom up), the icons upright. The
  edge-only short light (`wraps`: lift 0.3, 1.05, 0.72, fade 0.9, 22
  streaks in `IconScene`) and the lens at the cell's edge side are gone;
  free panels' numbers are unchanged (compared for every stand shape).
- A bar that hides at times (dodge, cover, auto-hide) draws its dock in its
  own window, which KWin hides at its edge. The dock tells the bar how far
  its stands and holograms reach past it and where they show (`barReach`,
  `barShownRects`: what `OverflowHost` uses for an always-shown bar); the
  containment passes them on (`wantedReach`, `shownPastRects`); the bar
  shell's view (`plasma-bar-shell/contents/views/Bar.qml`) asks for that
  room (`wantedReach`), keeps the containment at the edge as deep as the
  bar (`barThickness`, set by the bar host; `reachPast` is what the window
  has beyond it) and gives the window an input outline of the bar and the
  shown rects (`WindowInputShape`); `BarWindow::place` makes the window
  that much deeper on its inner side. Dodging measures the bar alone
  (`BarWindow::barGeometry`). A hanging hologram is inside the outline, so
  it keeps an auto-hiding bar shown and takes clicks; the rest passes
  through. Plasma opens a widget's popup outside a window's input outline
  (libplasma `PopupPlasmaWindow`: `mask().boundingRect()`), so on such a
  bar the popups open under the hanging holograms. An always-shown bar
  keeps the see-through window (`OverflowHost`); Plasma's own panels that
  hide still draw inside Plasma's window.
- `IconScene`: a 3D icon on a flat panel whose glyph picture cannot be
  taken (`grabToImage` refuses while the item's window is not shown, as
  when the dock moves into `OverflowHost`) takes it again once the window
  shows (`glyphGrabWaiting`, `takeWaitingGrab`).
- Tests: `tst_PlatformGeometry` (edge light = free light, lens in the
  cell's middle), `tst_BarView` (new, `bar-view-test`), and
  `tst_IconScene::test_flatSolidPictureWaitsForItsWindow`. Pictures:
  `/mnt/F/archdock-audit-2026-10-08/evidence/P3-*`.
- From the owner's 0.1.1-53 picture 5 (30 Oct): "the hologram light should
  come from mid panel, so it kind of hangs of the panel, and gets cut off,
  is because of that invisible panel box"; "The lights should stay
  somewhere where the Lower line I draw".

## A bar's launchers drawn as the dock's icons; widgets keep their place with holograms — 2026-10-30

- The bar (`plasma-bar-containment/contents/ui/main.qml`) hands the dock
  `barWidgetPlaces`: every Plasma widget's place in the bar's coordinates
  (the dock's too: it fills the bar underneath), and for icon widgets
  (`iconWidgetPlugins` = the launchers: kickoff, kicker, kickerdash) the
  widget's `icon` (Plasma::Applet::icon, a chosen picture included), its
  title, whether it is open (`expanded`) and hovered, and the applet. It
  sends them a moment after any of that changes (`queueWidgetPlaces`).
  While the dock draws a widget's icon (`barDrawsWidgetIcons`), the widget's
  own item stays in its place at opacity 0, taking its clicks and its menu.
- The dock (`plasma-dock-widget/contents/ui/main.qml`) draws each with
  `IconScene` (ArchDock.Rendering) at the widget's place: the dock's icon
  size along the bar (the start piece's size there), its icon style, tile
  settings and holograms, and 3D icons as on a flat panel
  (`barWidgetIconSolid`, the scene's flat icon depth, relief, turn and
  lighting) on every bar (bars are drawn flat). A click on the icon where it hangs past the bar as a
  hologram emits the applet's `activated()` (as its global shortcut does);
  its shown rect joins the see-through window's input region. Inside the
  bar the bar's own window lies above the see-through window, so the
  widgets keep their clicks as before (measured with real clicks).
- The jump: in the see-through window (`OverflowHost`, holograms or stands
  on an always-shown bar) the dock set `surfaceSpanThickness` to 0, so its
  `PanelScene` was not `inBar`, `barGroups` was empty and the bar gave its
  icons no room: the widgets after them slid over them. The dock keeps the
  bar's span there (its content keeps the bar's size and place in that
  window).
- Checked on a private desktop (`tools/p2-widgets-steps.sh`,
  `p2-click-steps.sh`): a Plasma top panel with Application Launcher and
  Application Dashboard given pictures of their own by Plasma script, made a
  bar; real clicks with KWin's test pointer on the dashboard, the clock and
  the dashboard's hanging hologram. Pictures `evidence/P2-*`.
- From the owner's 0.1.1-53 pictures 4 and 5 (30 Oct): "When i put custom
  icon, it doesn't go to 3D"; "custom icons don't turn to holograms at all";
  "widgets that have icons, should behave more like icons, like they do in
  plasma"; on the jump: "That shouldn't even be possible for Arch dock".

## Edge panels in 3D: holograms away from the screen's edge, tilt both ways — 2026-10-30

- `PanelScene3D.edgeTilt` takes -60 to 60 (Panel Studio's Tilt for an edge
  panel likewise, `PanelWindowSettings.cpp`). Above 0 the plate turns about
  its outer edge, on the screen's edge, its far side into the screen; below
  0 `edgeFrame` makes the same turn about its inner edge (hinge and the
  near wall's move mirrored by `side`). `edgeContentPoint` undoes either.
- A hologram icon over its projector light on an edge panel in 3D
  (`entryNode.edgeHologram`): the light is a free panel's (`hologramLift`,
  0.95 x Light height; reaching 0.42 of an icon into the icon's near part,
  half-width 0.59, fade 1.6), leaving the lens along `edgeHologramWay`,
  `PlatformGeometry.standDirection` in the icons' frame (top down, left
  right, right left, bottom up). The icon's middle lies `hologramLift + 0.5`
  icons along it from the lens, it grows about its side nearest the light
  (`edgeHologramHold`), and the light strip is rolled to the way and leaned
  toward the viewer (Euler order Z, X, Y; the way is always straight along
  a screen axis). Free panels keep their own expressions: every edge
  branch acts only where `edgePanel` is true.
- Tests: `RendererCapabilityTest::edgeHologramsFloatAwayFromTheEdge` (top,
  bottom, left, right, run in `decoration-3d-smoke`'s session): each icon's
  middle lies away from its lens along the edge's way, the light ends in its
  near half, the icons lie inside the drawn scene; at +35 the lenses draw
  toward the screen's edge and at -35 toward the middle; -80 is held at
  -60. `PanelWindowCapabilityTest::edgePanelIn3DOffersItsTiltAlone` (since
  edge-panel fixes piece 6 `edgePanelIn3DOffersItsOwnSettings`): the
  range -60 to 60, -35 saved.
- From the owner's 0.1.1-53 pictures 1 and 2 (30 Oct): "all the holographic
  3D icons goes up, and i can't tilt negative". Pictures:
  `/mnt/F/archdock-audit-2026-10-08/evidence/P1-*`.

## Real 3D icons made into objects by TripoSR — 2026-10-29

- Icon relief `modelled` (the default; choices modelled, rounded, block; a
  saved `auto` reads as the default) makes the icon into an object with
  TripoSR (Tripo AI and Stability AI, MIT licence, "TripoSR: Fast 3D Object
  Reconstruction from a Single Image", 2024). Its front (the part in front
  of the widest slice) is kept and mirrored into its back: the owner's
  choice ("2 3D fronts ... with all the icons", 29 Oct), after TripoSR's own
  backs were mixed.
- The helper `arch-dock-icon-object` (`src/iconobject/`; built when ONNX
  Runtime is found, installed to bin) runs at nice 19, one helper at a time
  per user (`making.lock` in the objects' folder, QLockFile without an age
  limit), 4 threads (the network runs slower on a core's second thread).
  `IconObjectMaker`: the picture as TripoSR's run.py hands it over
  (resize_foreground 0.85, grey 0.5, antialiased bilinear to 512);
  `triposr-network.onnx` (picture to triplanes, weights stored in half
  precision, cast back on load) about 18 s on the owner's Ryzen 5 7520U;
  `triposr-field.onnx` (TripoSR's query_triplane with its decoder) asked
  only near the surface (`trackedField`: every fifth point first, then the
  cells where inside meets outside, following the surface across cell faces;
  Mescheder et al. 2019 and Bloomenthal 1994), about 1.5 s for 0.5-0.7
  million points instead of 16.7 million; marching cubes at TripoSR's own
  level 25 on its 256-point grid (`thirdparty/pymcubes`, BSD), points at the
  same place welded as trimesh does; colours from the field; the front
  (`widestSlice`, `frontOf`) made lighter to at most 20,000 triangles
  within 0.2 % (`thirdparty/meshoptimizer` 1.3, MIT,
  `meshopt_simplifyWithAttributes` with the colours, border locked), then
  mirrored (`twoFronts`; triangles lying in the cut are left out so no sheet
  shows through a hologram). The object is laid in the picture's square (100
  across, its front-on outline over the picture's opaque box) and each point
  is told where on the picture it lies as TripoSR's input camera saw it (1.9
  away, 40 degrees), laid over the same box. About 20 s an icon in all.
- Models: `tools/icon-objects/export-triposr.py` exports both from
  TripoSR's published weights (needs TripoSR's Python requirements, onnx and
  onnxscript); they are looked for in `$ARCHDOCK_ICON_OBJECT_MODELS` or
  `arch-dock/models` in the data folders. Measured against TripoSR's own
  PyTorch run: same meshes to under a tenth of a grid step (a sealed bubble
  inside Firefox's body, never seen, is left out).
- `IconModel` (ArchDock.Decorations) takes `iconSource` (a theme icon drawn
  at 512 on the GUI thread, or a file read on the decorations' worker) and
  `frame` (where the picture lies in the glyph layer), squares the picture,
  names it by its SHA-1 (with "triposr two fronts 1") and reads
  `~/.cache/arch-dock/icon-objects/<name>.adicon`, or saves `<name>.png` and
  asks the helper (one per program, given every waiting picture; objects
  another program's helper makes are seen by a QFileSystemWatcher; a picture
  marked as failed is not asked again, one the helper could not work on is,
  ten minutes later). It carries the names the JS
  solids use (`depth` = `reach`, `builtDepth` 0.3, `colour`, `kind`
  "modelled", `native`), `ready` and `making`. IconScene shows the picture's
  own relief (IconSolid.js, auto) till `ready`. `IconModelGeometry`
  (ArchDock.Decorations3D) draws it: place, normal, picture point (UV0),
  colour. `IconSurface` (`icon-surface.vert/.frag`) is each point's colour
  lit by the scene's lamps, with Icon lighting's own share. As a 3D
  hologram an object is drawn by `HologramObject` (`hologram-object.vert/.frag`):
  HologramSolid's light read from the object's own colours (not the glyph
  layer's picture, which holds the icon only as large as the panel draws it),
  its inner lines where those colours change from one screen pixel to the
  next (`fwidth` of their brightness, times 7), its rim `pow(1 - |facing|, 3)`
  and 26 scan lines (the owner ticked it against HologramSolid on a sheet,
  29 Oct: "now the difference is clearly noticable"); the reliefs keep
  HologramSolid.
- Tests: `tests/IconObjectTest.cpp` (the tracked field gives the whole
  grid's surface, closed balls, widest slice, two fronts closed and
  mirrored, the lighter front keeps its cut edge, files, model folders),
  `tests/IconModelTest.cpp` (a stand-in helper: made once, read from the
  cache, laid in the frame; a failed picture is left without),
  RendererCapabilityTest (no models: the modelled relief shows the picture's
  own kind).

<!-- LIST_PIECE_9_BEGIN -->
## The owner's list, piece 9: Arch Dock's own bars — 2026-10-21

Report `docs/repairs/OWNER-LIST-PIECE-9.md`; steps 1 to 4 of six: the bar
host, hiding, Panel Studio, profiles, presets and the start at login, and
Plasma widgets in bars.

- **`arch-dock-bars`** (`src/bars/`), a program beside the backend.
  `BarCorona`, a `Plasma::Corona` as plasma-sdk's plasmoidviewer hosts
  widgets: shell package `org.archdock.barshell` (`plasma-bar-shell/`),
  layout file `arch-dock-bars-appletsrc` (never Plasma's); one containment
  per bar (`org.archdock.bar`, `plasma-bar-containment/`), found again by
  its `archDockBar` key, holding `org.archdock.dock` configured with
  `General/panelId` and `panelType` (as the backend configures it in a
  Plasma panel) unless the bar is empty. The containment gives each widget
  a slot as long as the widget asks along the bar and as thick as the bar
  across it, as a Plasma panel does; the dock takes the spare length.
  `BarWindow`, a `PlasmaQuick::ContainmentView`: a LayerShellQt surface on
  the top layer, anchored to its edge and the edge's start with its start
  as margin, exclusive zone -1, keyboard on demand, not activated on show,
  moved to another screen by being shown again there. Its QWindow position
  is kept (`QT_WAYLAND_DISABLE_FIXED_POSITIONS` set while Qt starts, as
  plasmashell does) for the dock's popups and `OverflowHost`; a move asks
  for a frame, which carries the new place to the compositor.
  `BarHost::layoutBars` tells each containment its screen's number, which
  widgets ask for (a task manager that lists its own screen's windows).
  `ReservedStrip`: one see-through 1 px surface per screen edge on the
  bottom layer, taking no input, reserving the deepest reserving bar's
  thickness and margin (corner-anchored surfaces cannot reserve).
  `placeOnEdge` (`BarLayout`): start bars from the start, end bars from the
  end, the middle group centred and moved by its first bar's offset, all
  kept in the room the others leave, 8 px apart, nothing past the edge nor
  into its taken ends (`TakenEnds`): `takenAtCorners` works these out for a
  side edge from the always shown top and bottom bars, placed first, and from
  Plasma's panels; offsets and the middle are measured on the whole edge.
  `parseBarRecords` (`BarRecord`): the backend's JSON list, unknown values
  defaulted and numbers bounded. `BarHost`: the list from the backend
  (`barHostRecordsJson`, again on `barHostRecordsChanged` and whenever
  `org.archdock.ArchDock` appears) or from `ARCHDOCK_BARS_RECORDS_FILE`;
  without an answer the bars stay; a bar no longer listed goes with its
  containment, its widgets' settings, shortcuts and places kept in the layout
  file's KeptBars group (at most 100 bars, 100 widgets each; a widget taken
  out of a bar that stays is kept there too, by its key) before any new bar is
  made
  (`BarCorona::keepForLater`). A new bar takes them by its own id, by the id
  it had before it was removed (`BarRecord::formerId`), or by one of its
  widgets' keys (`keptBarFor`); the copy goes once the bar stands under its
  own id again. A widget that is not installed is a stand-in of Plasma's without
  a plugin's name: it stays as that widget, with its settings and its place,
  until it is installed again, and the bar's next change makes the real one
  from those (`followWidgets`). One per session: `org.archdock.ArchDock.Bars`, `/Bars`
  `quit()`.
- **Backend**: `PanelHost::edgeHost` ("plasma" or "bar"; protected schema
  key `edgeHost`), `PanelRegistry::addPanel(edge, type, edgeHost)`.
  `PanelWindow::createBar(edge, type)`. `barHostRecordsJson()` from
  `runtimePanelDefinition` (Studio's draft included) and
  `normalizedNativePanelPlacement`: id, type, screen, edge, alignment,
  order (the registry's order), offset, thickness, length mode and lengths,
  floating margin, visibility mode, `reservesSpace`, visible.
  `barHostRecordsChanged` follows the registry, the dock and placement
  revisions and the screens, compared on a zero-time timer. Every Plasma
  path passes bars by: native recovery, widget removal reports (a bar's
  widget going away removes nothing), type changes, removal (the record
  only), Plasma panel creation and removal, visibility (saved by
  `persistBarVisibility`), placement (validated, then saved; no containment
  or token). Profiles and preset trials take bars (step 3).
  `BarHostSupervisor` starts `arch-dock-bars` detached while there are
  bars (`ARCHDOCK_BARS_EXECUTABLE`, else beside the backend's real program
  file, else the PATH's), only from the process owning
  `org.archdock.ArchDock`; again after an unexpected stop or a start that
  never comes up on the bus within 15 s, at most five times in two minutes, and
  once more when the bars change after it gave up; asks it to quit when the
  last bar goes or Arch Dock is stopped. `WindowWatcher` passes the bar host's windows by
  (`arch-dock-bars`, `org.archdock.ArchDock.Bars`).
- **Panel Studio**: `offset` is an editor field on General, -4096 to 4096 px or, where that is
  longer, the length of its edge either way:
  for a bar from the corner for Start and End, from the middle for Center;
  for a panel Plasma holds past Arch Dock's usual place (fault 30, above).
- **Installed**: `arch-dock-bars`, `share/plasma/plasmoids/org.archdock.bar`,
  `share/plasma/shells/org.archdock.barshell` and the hidden entry
  `org.archdock.ArchDock.Bars.desktop` (Exec the installed program,
  `X-KDE-Wayland-Interfaces` as Plasma's `plasmawindowed`). PKGBUILD:
  libplasma 6.8, layer-shell-qt 6.8, kpackage, kconfig.
- **Tests**: `barlayout-test`, `barrecord-test`; `bar-host-smoke` (private
  KWin: three bars where their list puts them, the strips, a maximised
  window clear of them, the dock told its panel, the list changing, a
  deeper bar's strip, the host stopping on TERM); `PanelWindowCapabilityTest::barsFollowTheirRecords`;
  the bar host entry in `session-startup-metadata-test` and
  `session-startup-diagnostics-test`; the package test's files, licences
  and libraries.
- **Step 2, hiding**: bars hide as Plasma's panels do, by the rules of
  `decidePanelVisibility` (now `dodgeAnyWindow` for bars: any shown window
  over the bar, not only the active one). `ScreenEdgeManager` and
  `AutoHideEdge` (`src/bars/ScreenEdge.*`, client of
  `src/bars/protocols/kde-screen-edge-v1.xml`): a bar that hides gets KWin's
  auto-hide edge for its border once its surface has its layer-shell role
  (when it is exposed; never earlier, which KWin treats as a protocol
  error), dropped when it is hidden or loses its platform surface (public
  window events only, no Qt private symbol). `BarWindow::setConcealWanted`
  shows at once and hides 400 ms later; Enter and Leave, a drag's DragEnter,
  DragLeave and Drop, and a touch's begin and end mark the bar in use
  (`BarWindow::followPointer`); `BarHost` counts popups (visible windows whose transient parent chain
  reaches the bar, followed by an application event filter on Show/Hide),
  takes the windows from the backend (`barHostWindowsJson`,
  `barHostWindowsChanged`, at most every 50 ms and only while there are
  bars) or `ARCHDOCK_BARS_WINDOWS_FILE`, gives each window the screen it
  mostly lies on (for Dodge windows one that lies over the bar counts on the
  bar's own screen, `windowsDodgedByBar`), and decides each bar after every
  change. `barHostWindowsJson` leaves out windows KWin keeps hidden. The KWin script
  reports `onCurrentDesktop` (virtual desktop and activity) and resends every
  window when either changes; `WindowItem::onCurrentDesktop`,
  `WindowModel::OnCurrentDesktopRole`. `WindowWatcher` keeps Arch Dock's own
  windows and Spectacle's off the task list but in `untrackedWindows()`,
  which also cover bars; its report parsing is one helper (`windowItem`).
  Windows KWin keeps off the taskbar (`skipTaskbar`: KRunner and other
  overlays, tool windows) stay in `WindowModel`, as they may cover a panel;
  `DockModel::rebuild` leaves them out.
  `tests/eis-pointer.py` moves or pushes the pointer of a private test KWin
  through KWin's EIS input, checking first that the KWin is the test's own.
  Tests: `PanelVisibilityTest::barsDodgeAnyWindowOverThem`,
  `PanelWindowCapabilityTest::windowsOffTheTaskListStillCoverBars`,
  `bar-host-smoke` (its KWin keeps global shortcuts, without
  which KWin's screen edges never take the pointer).
- **Step 3, Panel Studio, profiles, presets, login**: Studio's new edge
  panel is a bar (`createBar(edge, "launcher")`), several to an edge; a
  built-in edge panel that never was a Plasma panel comes up as a bar, one
  switched off or removed as the Plasma panel it was
  (`showEdgePanelAsBar`). `occupiedScreenEdges` counts Plasma panels and
  other docks only. A preset tried on a new panel, or one needing another
  kind of panel, is tried on a bar (`preparePresetPreview`), listed to the
  bar host while the trial is active (`barHostRecordsJson`) and kept with
  nothing to convert (`convertPresetPreviewHost`;
  `PanelRegistry::adoptPreviewPanel` takes a bar with no Plasma panel or
  ownership mark); a preset changing a bar's type needs no new panel, the
  bar host adds or removes the dock. Profiles keep `edgeHost`
  (`ProfileDefinition::portablePanel` had dropped it, so bars came back as
  Plasma panels), and an apply never gives a profile's bar a Plasma panel of
  the same id (`ProfileApplyTransaction`). Bars have no Plasma side to
  capture, create, verify, restore or remove in profile and preset
  operations (`isBar`); their record is all of them. `BarAutostart`
  (`src/panel/BarAutostart.*`): while there are bars, the session's backend
  keeps `$XDG_CONFIG_HOME/autostart/org.archdock.ArchDock.Bars.autostart.desktop`
  (its own program, phase 2, hidden), written only when it differs and
  removed with the last bar (`BarHostSupervisor::syncAutostart`). The dock
  widget keeps its settings when the backend has none for its panel (one
  just removed, its bar or Plasma panel about to go) instead of drawing
  with empty ones, which filled the log with QML warnings. Tests:
  `bar-autostart-test`, `PanelWindowCapabilityTest::studioAddsBars` and
  `presetTrialsOnANewPanelAreBars`,
  `PanelRegistryTest::adoptsAPreviewBarWithNothingInPlasma`,
  `ProfileStoreTest::barsStayBarsInAProfile`,
  `ProfileApplyTransactionTest::aBarInTheProfileNeverTakesOverAPlasmaPanel`.
- **Step 4, Plasma widgets in bars**: a bar's
  `barWidgets` ("dock" and "<key>:<plugin id>", `src/bars/BarWidgets.*`) goes
  to the bar host in each record's `widgets`; `BarCorona` makes, removes and
  orders the widgets (the containment's `AppletOrder`, as Plasma's panels
  keep theirs), reports one removed through its own menu (`barWidgetRemoved`)
  and trims Plasma's menus of what Panel Studio does. Backend:
  `barWidgetList`, `availableBarWidgets`, `addBarWidget`, `removeBarWidget`,
  `moveBarWidget`. The dock draws one panel along the whole bar and as deep
  as it (`PanelScene.surfaceBox`, `bandWidth` in the flat renderer), its icons
  and the widgets inside. The bar shell holds plasma-desktop's widget
  settings window. The scene reports the panel's inside (`barWidgetRoom`),
  its ends (`barEndCaps`), the room a dock at an end keeps (`barDockRoom`)
  and how light it is drawn (`surfaceLightness`, measured from a grab); the
  bar containment keeps widgets inside, puts the application menu and the
  tray's hidden-icons button on the ends and sets the widgets' text colour.
  A skin along a bar is drawn whole (`skinSpansBar`, icons fitted by
  `lookIconFit`); a decoration's lean comes from the baker (`reachIn`,
  `reachOut`) and from `barFit`. Panel Studio's Widgets page (`StudioWidgetsPage.qml`, Panels
  tab 12, bars only). `moveEdgePanelIntoBar` makes an edge panel Plasma holds
  for Arch Dock a bar with its widgets and their settings
  (`barWidgetSettings`, given to the new widgets by `BarCorona`); the dock's
  right-click menu offers it. A bar set to a length is at least as long as
  what it holds.
<!-- LIST_PIECE_9_END -->

<!-- LIST_PIECE_8_BEGIN -->
## The owner's list, piece 8: panel decorations (Phase 5, part one) — 2026-10-20

Report `docs/repairs/OWNER-LIST-PIECE-8.md`; the checkpoint's handoff
(the design pipeline outside the repo, the approved renders)
`docs/repairs/OWNER-LIST-PIECE-8-HANDOFF.md`.

- `ArchDock.Decorations`, a C++ QML plugin in `src/decorations/`, built
  and installed like `ArchDock.Input` so plasmashell loads it.
  `DecorationLighting`: `bakeDecoration(scene, materialDirectory, scale,
  maximumPixels, cancelled)` lights a scene (`DecorationScene.scene`'s
  elements) into a `DecorationBake`: `base` and one picture per light
  group (`lights`, `stars`, `starsB`, `blinkA`, `blinkB`, `arcs`), each
  cropped to where its light reaches (`rects`). Heights are in pixels
  (an element's `height` × the half width); profiles come from the exact
  distance transform (Felzenszwalb-Huttenlocher), blurs are separable
  Gaussians or three box passes (Kovesi), cast shadows a monotonic-queue
  maximum filter, highlights Blinn-Phong normalised by (n + 8) / 8π with
  Schlick's Fresnel, bloom blurred from one downsampled copy; `gleam` (a
  light tent) brightens polished metal's reflections. `DecorationWorker`:
  one `QThread` for every panel with its own `QJSEngine`, which loads
  `.pragma library` files with their imports (`DecorationScripts::module`)
  and runs `DecorationJob.js` (`prepare(text)` → frames, loop, half
  width; `sceneText(text, phase, halfWidth)`). `DecorationBaker` (QML
  type): in `directory`, `decoration` (or `decorationData`), `path`,
  `halfWidth`, `iconPlaces`, `choices`, `animated`, `ends`, `fit`,
  `clip`, `scale`; out `busy`, `revision`, `bounds`, `layers`, `frames`,
  `frameCount`, `loop`, `drawnHalfWidth`, `launcher`, `error`. A newer
  setting drops the older bake (generation counter and a cancel check in
  the lighting); a frame is at most 1.2 Mpx, a still picture 3 Mpx; a
  frame's layer no different from the first frame's is the first's copy.
  `DecorationLayer` (QML type): one `picture` of one `frame`, its textures
  kept by image key.
- `renderers/PanelDecoration2D.qml` (`objectName: "panel-decoration"`):
  the path from `LayoutEngine.surface`, the half width the icon size /
  1.7 (its band fitted to an edge panel's thickness; a Plasma-held panel
  grows for what rises past the band, below), the icons' resting centres
  as slots (`DecorationScene.slotsOnPath`), end room 2.5 half widths.
  Light kinds (pulse, flicker, twinkle, blink, crackle) are the layers'
  opacity on a 33 ms clock; motion kinds (waves, drift, flow, sway, walk,
  spin, cycle, float) a loop of 12 lit frames (24 for spin), each
  crossfaded into the next. It plays only while shown, with Animation on
  and reduced motion off. `PanelSurfaceLoader` loads it in the flat
  surface's place when `panelDecoration` is set and the panel is neither
  true 3D nor baked (`decorationActive`), and passes its `decorationReach`
  and `decorationLauncher`; `PanelScene` grows its effect margins by the
  reach, and a native host by `decorationAlongRoom`; `IconScene`'s
  `panelDecorated` leaves the icons bare: no tile or bubble, no hover or
  active mark (a drag's drop mark stays), unless `tilePicked` (a custom
  tile, an icon style with a tile of its own, a texture or a thickness on a
  flat panel, the icon's own switch; a tile shape alone picks none, as
  panel presets set one). `PanelScene.wearsDecoration` (flat, or 3D's
  `decorationWanted`) sets it for the scene's own delegates, the dock's
  icons on every panel (`scenePanelDecorated`), a bar's widget icons and
  Panel Studio's preview. Panel Studio decides the same in
  `PanelWindowSettings` (`iconsBareOnDecoration`): the settings that need a
  tile are inactive, and `iconTileMode` carries `bareOnDecoration` for its
  description and the Overview's Icon Tiles page. An opened folder's items
  stand off the decoration and keep their tiles.
- Settings (all `surface.parameters3D.<key>`, editor section
  `panels-appearance`, capability `decoration` or `decoration-colours`):
  `panelDecoration` (id, "" none), `panelDecorationAnimation` (true),
  `panelDecorationSpeed` (1, 0.1 to 3), `panelDecorationLight`,
  `panelDecorationLightFinish` (solid, rainbow), `panelDecorationMain`,
  `panelDecorationFinish` (solid, chameleon, iridescent, rainbow,
  metallic-rainbow), `panelDecorationPalette` (colours separated by
  commas), `panelDecorationMetal` (designed or one of ten metals),
  `panelDecorationShape` (flat or round, a blade of light on a 3D edge
  panel),
  `panelDecorationMaterial` (a material id), `panelDecorationHue` (−180 to
  180), `panelDecorationStrength` (0 to 2), `panelDecorationBrightness`
  (0.2 to 2) and `panelDecorationSeat` (an entry id, set from the dock,
  not Studio). `PanelWindowSettings` offers a colour setting only when the
  worn decoration has it (`DecorationScene.colourControls`) and hides the
  flat look's settings while one is worn; a metal it does not offer is
  never kept. Studio: `StudioCatalogueTree.qml` (group → subgroup →
  picture cards drawn by `previews/DecorationThumbnail.qml`, open at the
  item worn), `SettingsPopup.decorationRows`.
- The launcher seat (`contour.launcher`): `PanelWindow::
  setPanelDecorationSeat(panelId, entryId)` and `seatPanelUrl(panelId,
  url)` (D-Bus slots); the dock entry's menu ("Sit in the decoration's
  seat", "Leave the decoration's seat") and a drop area over the seat in
  `plasma-dock-widget/contents/ui/main.qml`; the seated entry leaves the
  row (`rowEntryCount`) and sits at the seat's place and size.
- `DecorationScene.js` and `ContourFrames.js`: a motion `phase` for every
  moving kind, filigree scrolls, engraved grooves, enamel strips, round
  wires, pearls, cut stones (brilliant, princess, baguette, cabochon)
  with halos and twinkling glints, `gleam`, a chosen body material.
  `DecorationCatalogue.js`: 160 decorations (the 145 approved and fifteen
  pieces of jewellery under Precious Metals > Jewellery), the materials
  tree without the precious metals (each is a decoration).
- `ThemePackage::parseContour` checks the whole vocabulary (parts,
  layers, body, sway, launcher, every line kind, gems and cuts,
  materials, animations), refusing unknown members at their place.
- Tests: `decoration-lighting-test`, `decoration-scene-test`
  (`tests/tst_DecorationScene.qml`), `panel-decoration-test`
  (`tests/tst_PanelDecoration2D.qml`), `PanelWindowCapabilityTest`'s
  `decorationSettingsFollowTheDecoration`, `decorationSeatTakesAnIcon`
  and `studioDecorationPictures`, `ThemePackageTest`'s
  `builtInDecorationsPassThePackageChecks` and
  `contourMistakesAreRefused`, the truth matrix's `panelDecoration` row.
  The icon preset matrix counts the 25 settings an icon preset saves
  (with `iconTileForm`).
- **3D platform decorations** (`optional3d/PanelDecoration3D.qml`, a
  `PanelScene3D` child `mesh-platform-decoration-node`): on a true 3D panel
  with a generated platform (not a Möbius strip, not a theme's own mesh,
  `decorationWanted`) the decoration takes the platform's place along
  `PlatformGeometry.centreLine`, its icons standing on it
  (`decorationLift`). `DecorationBaker` with `relief: true`, `underside`
  (the platform's thickness) and `triangles` (120000) makes, on the worker:
  `decorationSurface` (the lit field as unlit maps: albedo, finish, shape
  with height, light face, coverage round about (a Gaussian, σ 3 map px)
  and own-light share, and each group's light), `fillSurfaceMargins`
  (half-covered pixels taken out of their mix with the dark; past the
  outline every map the nearest covered pixel's by a feature transform,
  lights only 2 px), `roundSurfaceEdges` when the scene's `roundEdges` is
  set (a soft body, `body.feather > 0`: `edgeAlong`, `edgeLevel`,
  `edgeDeep`), `reliefMesh` (`DecorationRelief.cpp`: a walled solid by
  marching squares with each crossing found on the coverage itself along
  the grid's edge, wall normals averaged along the outline; or the rounded
  solid by marching triangles sliced at eight equal turns of a quarter
  circle, `edgePoint` giving each point's heights, normals and how far in
  its maps are read) and `decorationTubes` (`DecorationTubes.cpp`: what is
  `solid: "round"`, a trunk and its branches, swept as tubes with bark).
  `ArchDock.Decorations3D` (`DecorationSolid3D.cpp`, built only with Quick
  3D): `DecorationSolid` (part `relief` or `tubes`) and `DecorationMap`.
  Shaders: `decoration-surface.vert/.frag` (`DecorationSurface.qml`: the
  studio mirrored in the camera's frame, relief grain and shadows, walls
  evened out along the edge and mixed with the dark as much as the
  coverage round about says, the own-light share, a lens lit under the
  pointer) and `decoration-tube.vert/.frag` (`DecorationTube.qml`).
  `DecorationScene.scene(..., {solids: true})` marks round bodies,
  `tubes`, `tubeMarks` (a knot hole's is `hollow` with its `lip`, a
  mushroom's `stands`: `DecorationTubes`' `addHollow` and `addShelf` make
  them, clear of the bark, which hid flat ones), `roundEdges`, and gives a picture strip (the space
  materials) `ownLight: 0.35`, no emission and no coat. The flat panel's
  `PanelDecoration2D` lights a lens under the pointer
  (`panel-decoration-light-spot-N`). Test: `decoration-3d-smoke`
  (`RendererCapabilityTest::decorationsStandAsSolids` in its own private
  KWin session, `ARCHDOCK_RENDERING_DECORATIONS=1`): four designs drawn by
  the real renderer, failing on any shader that does not build.
- **Panel Studio offers decorations on 3D panels** standing on a generated
  platform (`PanelRegistry::standsOnGeneratedPlatform`, not a Möbius strip;
  `PanelWindowSettings` `decorationFits`/`panelWearsDecoration`), hiding
  the look's own colour and glow there.
- **Holograms** (part two): `HologramLook.js` (colour sets `original`,
  `cyan`, `ice`, `emerald`, `amber`, `ruby`, `violet`, `rose`; `colours()`
  and `settings()` per part `Icon`/`Panel`/`Pedestal`), the `HologramClock`
  singleton (one 33 ms clock, held while a hologram moves, still under
  reduced motion), 38 settings in sections `icons-hologram`,
  `panels-hologram`, `pedestals-hologram` (capability `hologram`:
  `PanelWindowSettings` hides a part's settings while it is off, a glow's
  colour and reach while it does not glow, Turning on flat panels, the
  light's settings while it is off, the stands' switch where no stand is
  drawn). Studio tabs Panels > Hologram (11), Icons > Hologram (6),
  Pedestals > Appearance / Hologram (`StudioNavigation.js`,
  `SettingsPopup.hologramRows`). Flat: `renderers/HologramEffect.qml` (the
  glow a `MultiEffect`, the light `shaders/hologram.frag`; its `area` reads
  the item's own part of a layer's picture, which `MultiEffect` widens by
  its padding when it is a layer's effect, qgfxsourceproxy.cpp), the lens
  `hologram-opening.frag` and the light `hologram-beam.frag`, compiled to
  `.qsb` by CMake's qsb step (`qt6-shadertools` to build). IconScene draws
  an icon through `hologramSource`; the panel is drawn through its
  renderer's `layer.effect`, a decoration through `panel-decoration-layer`
  (an item covering the decoration's reach), a stand through its canvas's
  layer. 3D (`PanelScene3D`): `optional3d/HologramSurface.qml`
  (`hologram-surface.vert/.frag`, a Fresnel rim, screen-space scan lines:
  the icons), `LookMaterial.qml` (panels and stands), `HologramLight.qml`
  (`hologram-light.frag`, `mesh-hologram-light-N`), `HologramOpening.qml`
  (`mesh-hologram-opening-*-N`), and a 3D
  decoration's solid and tubes (`PanelDecoration3D.light`). A 3D icon (Icons >
  3D) as a hologram is its solid made of light, `optional3d/HologramSolid.qml`
  (`hologram-solid.vert/.frag`: drawn from both sides, the far side its
  outline only, a light from above the eye modelling the rounded parts,
  scan lines as slanted planes in the solid's own frame, the picture's
  inner lines and edge read from the picture, not the screen), on a 3D
  panel (`mesh-icon-solid-hologram-N`) and on a flat panel in the icon's
  own view (`IconSolidView`, `flat-icon-solid-hologram`, its glow
  `HologramHalo.qml`/`hologram-halo.frag`, the view 1.6 icons wide), where
  IconScene hides the flat hologram while the solid shows. Stands by screen edge:
  `PlatformGeometry.standDirection(edge)` turns IconScene's `standFrame`
  (bottom 0, top 180, left 90, right -90) and the icon is offset by its
  raise; `standsOnPanel` puts a stand on the panel and `standFit` (at most
  0.86 of the panel's thickness over the stand's height) fits it;
  `hologramLayout(values, size, onPath, edge)` (edge bars lift 0.3 of an
  icon in a short wrapping light, free panels 0.95). Flat stands lie level
  at View angle (0-90, default 20) for every facing; Stand facing is a 3D
  panel's. Projector stands `projector` and `projector-round`
  (`roundedLathe`, `pedestalFinish`, `pedestalOpening`). An edge bar whose
  stands or hologram icons reach past it (visibility always) is drawn in
  `plasma-dock-widget/contents/ui/OverflowHost.qml`, a LayerShellQt window
  anchored to the bar's edge (exclusion -1, scope `archdock-dock`) holding
  the widget's interface, its input region set by
  `ArchDock.Input.WindowInputShape`; DockEntry's `pointerReach` takes the
  pointer over a raised icon. Tests: `hologram-look-test`, platform
  geometry (3 new), icon scene (4 new), the schema's
  `hologramParametersRoundTripAndRespectBounds`, the capability test's
  `hologramSettingsFollowEachPart` and `studioHologramTabs`, and
  `decoration-3d-smoke` now also runs `hologramsDrawAsLight` (4 cases, a
  decorated panel among them) and `flatHologramsKeepTheirSize`, drawing
  icon-shaped pictures (`tests/data/truth-glyph-*.svg`).
- **A wheel spin keeps its place** (`PanelScene.wheelLatched`,
  `wheelLatchMs` 1000, `wheelLatchReach` 6): the scene's wheel input
  takes a notch within 6 pixels of the last one taken in the past second,
  though what was under the pointer moved on (a 3D panel turning as a
  whole), as Firefox's wheel transactions do; `lastWheelInput` now records
  where. A pointer that moved (into a ring's empty middle) is not held.
  Test: `tst_PanelScene.qml` `test_wheelSpinKeepsItsPlaceWhileThePointerStays`.
- **A turning 3D panel keeps its layout**: `PanelScene3D.standRise` (how
  far the stands rise, which sets `platformScale` when they would reach
  past the panel's top) is kept to a quarter of a pixel, so the turn's
  single-precision wobble in `iconFacing` no longer lays the scene out
  every frame. Check: `RendererCapabilityTest::turningPanelKeepsItsLayout`
  in `decoration-3d-smoke`.
<!-- LIST_PIECE_8_END -->

<!-- LIST_PIECE_7_BEGIN -->
## The owner's list, piece 7: real 3D icons (Phase 4) — 2026-10-19

Report `docs/repairs/OWNER-LIST-PIECE-7.md`.

Part two, the tiles as bubbles: `PlatformGeometry.tileOutline(shape)`
(the outline shared with `tile`) and `PlatformGeometry.bubble({shape,
height, diameter, rings})`: the outline risen as a dome toward the viewer
and the same dome away, a closed shell a quarter round in cross-section
each way (ten rings from the widest at the middle to one point at each
end), normals from the surface's slopes, uv its shadow.
`PanelScene3D.bubbleMeshFor` builds one for each entry's node when the tile settings'
`iconTileForm` is "bubble" (`bubbleWanted`), as wide and as high as
`bubbleFit` says: the width the larger of the tile's own (0.92 × the
style's diameter) and 1.08 × `PlatformGeometry.containingScale(shape,
halfSide, offsetX, offsetY)` (the smallest width of the shape round the
icon's square: 0.72 × Icon scale either way of the centre moved by the
icon offsets; `outlineReach` meets the outline along each corner's ray),
each half's height the larger of 0.6 and 0.15 + 1.25 × Icon depth × the
solid's `reach` × 0.0144 × Icon scale (the icon's frame is a hundred
units over 0.72 of the cell), and the middle (`middle`) at 0.02 + 0.02 ×
the solid's `depth` × Icon depth: the icon's own middle in the tile's
frame, where `mesh-tile-bubble-<n>` is placed (`bubbleMiddle`); under a
bubble the plate (`tileMeshes`) and the flat quad are not drawn, the
bubble takes the tile's place; the icon item's `bubbleTile` asks
`IconSolid.iconMesh` for `globe: false`, so a round picture inside a
bubble keeps a flat back. `bubbleMaterial` is
a pale tint of the tile's colour (62 % white) at roughness 0.06,
metalness 0 and opacity 0.4 × Icon tile opacity;
`mesh-tile-bubble-<n>` (an `IconStyle3D` placed like the solid tile, at
the tile's face) carries `mesh-tile-bubble-outline-<n>`, the same mesh
scaled by 1 + 2 × border width / size, unlit in the border colour at
0.85, front faces culled (the inverted hull, the classic drawn outline).
Setting `iconTileForm` ("flat" | "bubble", storage `iconStyle.tileForm`,
`tileForm` in the icon style struct) on the Icon Tiles page, 3D only
(`PanelWindowSettings` lists it with the 3D-only tile keys; the icon
preset keys carry it); truth matrix probe (bubble/flat on 3D rows);
renderer tiles test (the bubble and its outline shown, the picture
changed); geometry unit test (a dome over every shape).

- `qml/ArchDock/Rendering/IconSolid.js`: an icon's picture (RGBA bytes of
  a small picture of its glyph layer) to a solid: `maskFromImageData`
  (alpha over 96), `outlines` (every filled pixel's edges toward empty
  neighbours, wound clockwise round the pixel, linked into loops; outer
  loops have positive area, holes negative and are dropped, so a hole is
  filled), `simplify` (Douglas-Peucker on the closed loop), `triangulate`
  (ear clipping), `solidMesh` (caps at z ±50 and walls per edge in the
  glyph's hundred-unit frame, y up, uv = the picture's coordinates; the
  walls read the picture one unit inside the edge and off the corners,
  so they take the picture's own edge colours, not the clear outside
  blended in; the loops kept are those with at least 1 % of the filled
  area; caps at z ±25, so a block is half as thick as the frame at full
  Icon depth). That is the Block relief. The Rounded relief
  (`reliefMesh`): `colourParts` (region growing over the mask, a pixel
  joining its neighbour's part when within 90 of the part's first colour
  or within 30 of the neighbour itself, so a shaded part stays whole;
  touching parts of nearly the same mean colour merged; parts under 1 %
  folded into the neighbour they touch most), `partLayers` (parts at the
  rim or the picture's edge are the ground, their neighbours a step up,
  and so on inward), `distanceInside` (the 3-4 chamfer distance transform
  of Borgefors), `reliefHeights` (per part a half-circle profile over the
  distance to the part's own edge, peak = twice the part's radius, so a
  part is a full half round at Icon depth 0.5; plus 12 units per layer;
  plus a low cushion over the distance to the rim, peak 12 units) and the
  grid mesh over the pixels (corners at the mean
  height of the pixels round them, rim corners on the ground, uv nudged
  half a pixel inward at the rim, normals from the slopes, the back
  mirrored; `depth` = the top height, by which the scene lifts the
  volume so its back lies where the flat picture lay). `reliefKind`
  reads the outline: box fill (area over the bounding box) at least 0.84
  and hull fill (area over the convex hull, monotone chain) at least 0.88
  = a plate = "block", else "rounded"; `iconMesh(data, w, h, relief)` is
  the one entry point ("auto" asks `reliefKind`) and the mesh carries
  `kind`. The shapes (`iconShapes`): `colourParts` groups by the seed
  tolerance only (no neighbour chaining; touching groups merge when the
  mean contrast across their shared edge is at most 30, so shading
  merges and hard edges part); `thinRings` reads rings from the whole
  outline's thin strokes (what an opening by 4.5 % of the width takes
  away), in touching runs grouped greedily by a joint least-squares
  conic fit (`fitConic`, the normal equations of A x² + B x y + C y² +
  D x + E y = 1, the axes ordered by their directions, the angle kept
  within a quarter turn so the across direction points down the
  picture), kept when on the ellipse within the band's width, at least
  18 of 36 angle bins covered, and, when nearly closed, the hull no wider
  than the band's outer ellipse (so a rounded-square frame is no ring);
  the ring's pixels are the whole band along the ellipse, its hidden
  side the widest stretch of band without the ring's own edges
  (`ringFront` = the gap's opposite; no gap = the lower side);
  `bridgeRings` gives band pixels inside the other pixels' hull to the
  nearest part and clears the rest, merges touching parts of one colour
  and folds parts under 1 %; `partShapes` reads each part as "disc",
  "polygon" (3 to 6 corners at a tenth of its size) or "blob";
  `reliefHeights` gives a polygon a flat top with a bevel a quarter of
  its radius wide and the others the half round, and a round outline
  (hull fill at least 0.88, axes ratio at least 0.8, filled) a globe
  (the dome = the radius, the parts at half); `torusMesh` builds a ring
  (48 by 12) tilted by acos(b/a) about its longer axis toward its front
  side, uv by projection; the mesh carries `depth` (the body's top, by
  which the scene lifts it) and `reach` (with the rings). Unit test
  `tests/tst_IconSolid.qml` (icon-solid-test, 20 tests). The renderer
  test's icon is `tests/data/truth-glyph-logo.svg` (a triangle with a
  ring).
- `IconScene.qml`: `solidDepth` (from the 3D scene's `iconDepth` through
  `PanelScene.sceneIconDepth`), `solidWanted` while the mesh visual is
  active; `refreshSolid` grabs the glyph layer at 48 px
  (`grabToImage`) into a software `Canvas` (`renderTarget: Image`,
  `Immediate`), reads the pixels and sets `solidMesh`; taken anew when the
  icon changes, when its picture becomes ready and when the layer gets
  its size. A grabbed picture is already in the engine's cache, so the
  canvas loads it at once and no loaded signal follows: the paint is
  asked for right after the load.
- `PanelScene3D.qml`: `iconDepth` (0.3, `scene3DIconDepth`), `iconTurn`
  (15°, `scene3DIconTurn`), `iconRelief` ("auto" default | "rounded" |
  "block", `scene3DIconRelief`; not `iconShape`, which is the tile shape)
  and `iconLighting` (0.5, `scene3DIconLighting`: the solid's emissive =
  0.5 × (1 − lighting), roughness = 0.7 − 0.5 × lighting), all on the 3D
  page (`panels-3d`, capability `scene3d-quality`); in each entry's icon
  body a `Model`
  `mesh-icon-solid-<n>` (`ProceduralMesh` from the visual's `solidMesh`,
  `PrincipledMaterial` with the glyph texture as base colour and
  emissive map, the emissive and the roughness from Icon lighting (0.25
  and 0.45 at its default), alpha mask cut at 0.25, below the outline's own threshold,
  so see-through parts inside the picture stay see-through and the caps
  reach their walls, back faces culled), at the glyph's place with its
  back where the flat picture lay (z + half its depth), the glyph's
  motion turn plus Icon turn about the upright axis, scaled like the
  glyph with z = Icon depth. The flat glyph stays, drawn clear (opacity
  0) while the solid shows: the scene's hit tests, the icon's glow and
  the water's mirror images go by it, through its `pictureOpacity`.
  Settings: tuples/pairs in `PanelDefinition.cpp`, key lists in
  `PanelScene.qml` and `PanelSurfaceLoader.qml`, truth matrix entries
  (frame probes). The depth and the relief reach the icon items through
  every delegate: `PanelScene.qml`'s own, the Studio's live preview
  (`previews/LivePanelPreview.qml`) and the Plasma widget's
  (`plasma-dock-widget/contents/ui/main.qml` -> `DockEntry.qml`
  `solidDepth`/`solidRelief`), as the mesh flag does; the widget's was
  the desktop's missing link (the icon item's parent there is a wrapper,
  so `parent.sceneIconDepth` read as nothing). The renderer test's own
  scenes start flat (`scene3DIconDepth: 0`), its icon is the test data's
  drawn folder (`tests/data/truth-glyph-files.svg`), and the solid block
  switches the depth on, then the Block relief.
<!-- LIST_PIECE_7_END -->

<!-- LIST_PIECE_6_BEGIN -->
## The owner's list, piece 6: the river and the magma — 2026-10-19

Report `docs/repairs/OWNER-LIST-PIECE-6.md`.

- Looks "river" and "magma" in every look list (`PanelSettingsSchema`),
  with `LayoutEngine.themeStyle` entries (animated; `water: true` for the
  river, `lava: true` for the magma; `ownColours: true` for both, so a
  flat panel lays them through `paintPicture` at their natural size, 512
  px per repeat, untinted, the band showing a strip of the surface rather
  than a whole repeat squeezed into it) and palettes clear, deep, jade,
  sunset and ember, blaze,
  molten (`lookTexture`; the Colour row labels "Water" and "Lava" in
  `PanelWindowSettings`). Textures `materials/river*.png` and
  `materials/magma*.png` with their relief maps come from real texture
  sets, not drawn patterns (the owner, 2026-10-18: "real magma and real
  water"): the generator's `--real <folder>` stage composes them from
  ambientCG's CC0 sets (Lava003/002/005/004 for the magma and its heats,
  with Lava003's own relief map; Gravel021 and Gravel020 as river beds),
  see `materials/CREDITS.md`. The water is composed over the bed: ripples
  from a wind-driven wave spectrum (Tessendorf 2001, `ripples`), the bed
  seen through water of one depth that absorbs light with depth (the 3D
  shader lightens the banks itself, so the texture tiles any way round on
  a flat panel), the light the ripples focus (`surface_normals`'
  curvature), the sky mirrored where a ripple tilts, sun glitter
  (`water_rows`); `river-normal.png` is the ripples' normal map. The lava
  colour is the set's colour with its emission screened over it
  (`lava_rows`). Water glows no more than a picture (`glowFitsLook`);
  magma glows.
- 3D (`PanelScene3D`): `flowingSurface` (river or magma; `moltenFlow` for
  magma) swaps the band's material for `optional3d/FlowingSurface.qml`
  (`flowing-surface.vert` passes the band's uv and tangent frame, zero on a
  theme's own mesh, which carries none: `flowDirection()` keeps it zero, as
  normalizing it is undefined and turned the whole river into plain sky on
  Mesa's software drawing;
  `flowing-surface.frag`: two layers of the relief map flowing with
  `flowOffset` at different speeds bend the light; water: the bed sampled
  at its still uv, wobbled by the ripples (refraction), a sky colour
  mirrored by Schlick's Fresnel, roughness 0.05 for the lights' glitter;
  `molten`: the texture flowing, a heat mask from red over blue (grey
  crust, orange lava), a second layer of lava showing through the crust,
  the lava emissive with a slow shimmer (two per loop), the crust rough).
  No mesh displacement: the owner wants "regular looped flow", not waves,
  so there is no Wave height setting. The material reads its textures
  from file-backed `Texture` items (`flowSurfaceTexture`,
  `flowReliefTexture`), since a custom material gets nothing from the
  image-item textures the built-in materials share. `flowOffset` loops
  over 9 s (magma 26 s) / Motion speed. Stands and tiles of magma use
  `materialForLook`'s emissive-through-texture path with a white emissive
  colour. A look that takes no glow draws none: `LayoutEngine.glowFitsLook`
  mirrors the Studio rule (`PanelScene.glowFitsPanel` zeroes `panelGlow`,
  `PanelScene3D.panelGlowAmount` likewise).
- The water mirrors the icons (`PanelScene3D.waterReflections`, river in
  3D only): a plain item, the mirror sheet (`river-mirror-sheet`, as wide
  as the view, inside a 1 px clipped item so it is drawn into the water's
  texture only), holds one sprite per entry: a `ShaderEffect` with Qt's
  default shaders drawing the icon's own picture provider (the entry's
  `glyphTexture.sourceItem`, an offscreen `ShaderEffectSource` of no size,
  which a layer of it would render as nothing), placed where the icon's
  mirror point lies on the view (`reflectedPoint` through the band's
  plane: `mirrorNormal` = sceneContent's z axis in scene space,
  `mirrorPoint` = its origin lifted by `platformTop`; then
  `view.mapFrom3DScene`), sized by the mirror point's depth and the field
  of view, flipped upside down, bound to the glyph's position, scale and
  opacity and to the camera's angles, so scrolling, animations and turns
  move it at once. `FlowingSurface.reflectionMap`/`mirrored`: the
  fragment samples the sheet at the point's own projection
  (`VIEWPROJECTION_MATRIX * VAR_WORLD_POSITION`, rows from the top; the
  fragment's pixel coordinates run past the view's size under the high
  quality's supersampling), wobbled by the ripples, and blends it into the water, fainter and
  darker than the icon (`mirrorStrength` 0.5, colour 0.7). A second
  `View3D` in the scene was tried first and crashes the scene's teardown
  (any second view, even a bare one), so the sheet it is. The scene lets
  go of the sheet and the sprites' sources at destruction;
  `reflectionsAllowed` lets a test switch the mirrors off. Flat panels do
  not mirror: their icons lie on the band.
- Flat (`PanelProcedural2D`): the texture wrapped along the band as other
  looks, and `paintFlowingLight` on the energy canvas: the river's three
  pale gleams or the magma's two hot streaks (added with "lighter"),
  each lapping the band a whole number of times per round of
  `energyPhase`, so nothing jumps at the wrap.
<!-- LIST_PIECE_6_END -->

<!-- LIST_PIECE_5_BEGIN -->
## The owner's list, piece 5: Import picture for panels and stands (Phase 3) — 2026-10-15, closed 2026-10-18

Report `docs/repairs/OWNER-LIST-PIECE-5.md`; Panel Studio pictures from a
private KWin, desktop pictures from a private Plasma desktop with copies of
Arch Dock's own settings, a KDE wallpaper as the test picture.

- Settings: `panelPicture` (`surface.picture`), `pedestalPicture` and
  `folderPedestalPicture` (`surface.parameters3D`), normalized by
  `PictureUrl` (a local file URL with an absolute path, else empty);
  "picture" joins the choices of `appearance`, `scene3DTexture`,
  `pedestalTexture` and `folderPedestalTexture`; capability `panel-picture`
  on flat and 3D panels. Icon tiles take no picture (the owner, 2026-10-18;
  the tile picture built on the 15th was removed again).
- Import: `PanelRegistry::importPicture` copies a local picture through
  `ThemeAssetProcessor` into `AppDataLocation/pictures` (PNG, at most 2048
  pixels on the longest side, content-addressed; 64 MB, 16384 pixels and 16
  megapixels at most), returning the copy's URL or a message. A picture
  stored on its side is read upright (the processor expects its sides
  swapped), for theme artwork as well.
- Panel Studio: a picture row (preview, Import picture…, ×) on Panels >
  Appearance and Pedestals (with the folder item stands); importing gives a
  stand a shape, then puts each Look the picture is worn as on Picture
  (`pictureLooks`: a flat panel's Look, a 3D panel's Look, the stands' and
  folder item stands' Look) with its paired setting (`setLook`); × puts back the Look the part
  had before in that window, or a plain one. Picture is listed only for a
  part with a picture, and without one falls back to the look it stands
  for.
- Drawing: flat panels cover their shape with the picture once
  (`PanelProcedural2D.paintPicture`); 3D panels and stands wear it in its
  own colours, solid, without the look's tint, metal, glow or flow
  (`PanelScene3D.wearPicture`), a generated band repeating it at its own
  proportions; flat stands untinted (`IconScene`). Icons are never
  coloured; every other look draws as before.
- Relief, real geometry: a 3D platform wearing a picture is cut finely
  (`PlatformGeometry.reliefPlatform` for a generated band, `reliefMesh` for
  a theme's own mesh; uv1's x the movement allowed, `meshStep` the steps)
  and drawn with `optional3d/PictureRelief.qml`, a custom material whose
  vertex shader moves the surface by the picture's brightness, inward or
  outward, and whose fragment shader lights the finer grain and casts the
  relief's own shadows; Relief depth `panelPictureDepth`, Raised parts
  `panelPictureRise`, Relief direction `panelPictureDirection` (capability
  `picture-relief`, shown only on a 3D panel wearing a picture). A picture
  fits no glow and takes no colour: the glow rows, a flat panel's colour,
  the platform colour and a stand's colour are hidden while a picture is
  worn (`panelWearsPicture`,
  `standWearsOwnPicture` in `PanelWindowSettings.cpp`), and no glow is
  drawn. A 3D stand wearing a picture of its own is cut for a relief as
  well (`pedestalReliefMesh`, `reliefMesh` within 6000 triangles, drawn with
  a second `PictureRelief`, the picture laid on each face at 0.4 repeats
  per unit, a quarter of a unit deep at the full Relief depth) with
  `pedestalPictureDepth`, `pedestalPictureRise`, `pedestalPictureDirection`
  (Outward by default: a stand is a thin plate; Pedestals rows shown only for
  a 3D stand wearing its own picture). Their `folderPedestal` twins are kept
  but not offered: an opened folder's stands are drawn flat. On a mesh cut by
  `reliefMesh` each face's points carry in uv1's y the plane the picture is
  laid on that face from (`boxFace`), read by `picture-relief.vert`, so no
  face is torn between two sides.
- Names and places (the owner, 2026-10-18): a panel's surface is its
  panelpaper, its contours its decoration. Panels > Appearance
  (`panelAppearanceRows`) opens with a Panelpaper section (the flat
  `appearance` row and the 3D `scene3DMaterial` row are labelled
  "Panelpaper"; the choice "picture" reads "Imported picture" in every look
  list and is always listed, the 3D choice "theme" "Default"; the picture
  row, "Imported picture" with Import panelpaper…, is `available` only
  while the picture is the chosen look (`pictureChosen`), and choosing it
  with no picture opens the chooser, `pictureFallback` putting the previous
  choice back if it is cancelled), then the panel's rows, then a Panel
  decorations section with the `panelThemeRows` cards ("Flat decorations",
  "Platform decorations", the "Decoration package" actions), rendered by
  `StudioForm`'s `themeSamples` row kind: each `ThemeSampleCard` sits in a
  Loader (`studio-decoration-<id>`) made only near the visible part of the
  page (`scrollTo` brings one into view). The Presets page holds presets
  only (`themeRows: []`); a profile's panel has no Presets page. An unset
  colour reads "Default".
- Flat relief: `PanelProcedural2D.shadeHeights` turns one repeat of the
  picture (drawn in `embossTile`, a small software canvas: the panel's own
  canvas renders on the graphics card and `getImageData` reads nothing
  back there) into heights (Relief level and contrast), each pixel's Sobel
  slope (over Relief smoothing's reach) into a surface normal, and lights
  it from the top left with a shine toward the viewer, Relief depth
  scaling the slopes; a level stretch keeps its colour. The shaded pixels
  (`shadedData`, CanvasImageData) are what the panel's canvas repeats
  across the band. `pictureDepth` and
  `pictureRaisesDark` reaching it from `PanelScene` through
  `PanelSurfaceLoader`; the `picture-relief` rows are offered on a flat
  panel wearing a picture too, `panelPictureDirection` only in 3D.
- Relief regulators: `panelPictureLevel` (0.38, the brightness that is
  half height), `panelPictureContrast` (0.35; the height climbs through
  the level over a span of 1 - contrast, a smoothstep) and
  `panelPictureSmoothing` (0; more mip levels in the 3D shaders, a wider
  pixel comparison in the flat emboss), with `pedestalPicture*` and
  `folderPedestalPicture*` twins; `PictureRelief.qml` carries them as
  `reliefLevel`, `reliefContrast`, `reliefSmoothing` (the old fixed
  smoothstep(0.05, 0.7) is level 0.38 with contrast 0.35); the 3D method
  is Blender's Displace modifier (value minus midlevel, times strength,
  along the normal), the flat one the Sobel height-to-normal method of
  GIMP's normal map filter and BumpToNormalMap (MIT), formulas only. The stands'
  relief settings now reach the 3D scene (`PanelSurfaceLoader` passes
  `pedestalPicture*` numbers and the rise and direction strings).
- Test harness: `tests/run-plasma-lifecycle.sh` names its private KWin
  socket outright (`--socket`); KWin 6.8 no longer takes the name from
  WAYLAND_DISPLAY and the sixteen isolated-session tests timed out waiting
  for it. The rendering import smoke's private session allows 210 s.
<!-- LIST_PIECE_5_END -->

<!-- LIST_PIECE_4_BEGIN -->
## The owner's list, piece 4: shape names, one Polygon, the icon limit as drawn, Panel Studio UI themes — 2026-10-15

Report `docs/repairs/OWNER-LIST-PIECE-4.md`; Panel Studio pictures from a
private KWin, desktop pictures from a private Plasma desktop with copies of
Arch Dock's own settings.

- Names (`model/PanelNaming`): a free panel nobody named is called exactly as
  its shape is listed, "Ring", "Möbius Strip", "Star", numbered when taken
  ("Ring 2"); an edge panel "Top panel". Older automatic names ("Ring panel",
  "Free panel 3", "Dock panel") count as automatic and are renamed once on
  load; a given name stays.
- The Dock layout list shows `panelShapeName` for every layout, folds
  triangle to octagon into Polygon (`namedPolygonCorners`: a stored named
  polygon is read as "polygon" with that many corners, and its record is
  backed up and rewritten on load), and lists a free panel's adaptive layout
  as the Row it draws. Preset cards name layouts the same way.
- The icon limit counts a 3D panel at its size as drawn, however steeply it
  is tilted: the widget reports `seenTrackFactor(16, false)`, measured with
  the platform's own radius, so it stays the same as the icons travel.
- UI themes (`qml/runtime/StudioThemes.js`): Classic, Teal Glass, Teal HUD,
  Amber HUD, Alien White, Alien Black, Alien Green, chosen on the UI Themes
  side tab (`StudioThemesPage.qml`, previews `StudioThemePreview.qml`) and
  kept as `studio/theme` (`DockSettings::studioTheme`, ids checked on load
  and save). The Studio's pages use Qt's Basic controls, which follow the
  window palette set from the theme; frames are `StudioFrame` (rounded, or
  cut corners, and a neon glow); the alien themes add `StudioHoneycomb` and
  `StudioLightStrip`. Every theme's words meet 4.5 to 1 against their
  background (3 to 1 for faint small print), checked by `studio-themes-test`.
  KDE's wheel scrolling (`Kirigami.WheelHandler` on the three scroll views)
  and tooltip delay are kept; the place buttons shrink in a narrow window.
- A polygon or star given another number of corners starts its icons'
  wheel travel afresh, as a new layout does (`PanelScene`).
<!-- LIST_PIECE_4_END -->

<!-- LIST_PIECE_3_BEGIN -->
## The owner's list, piece 3: one Presets page, panel names, live desktop preview, editing profiles — 2026-10-14

Report `docs/repairs/OWNER-LIST-PIECE-3.md`; Panel Studio pictures from a
private KWin, desktop pictures from a private Plasma desktop with copies of
Arch Dock's own settings.

- Panels > Presets holds the panel presets made for the panel (built-in,
  then "My presets") and the looks; Panel Themes / Skins and the separate
  preset tabs are gone. Preset and look cards draw the bare panel
  (`LivePanelPreview.showBarePanel`), the look cards in `ThemeSampleCard.qml`.
- Panel names (`model/PanelNaming`): a panel nobody named goes by its shape
  or edge, "Ring panel", "Möbius strip panel", "Top panel", numbered when
  taken, and follows it (`PanelRegistry::followShapeName`, for transactions
  and direct updates alike); old "Free panel N" names are renamed once on
  load; Panels > General > Name keeps a given name. The name is not a value
  the desktop draws.
- Live desktop preview: each Studio change runs
  `PanelWindow::previewPanelSettingsEditorDraft`, the backend's full check of
  the draft, and the panel is drawn with that draft
  (`runtimePanelDefinition`) while the saved revision it was made on is
  current; shared settings are drawn with the draft's
  (`drawnGlobalSettings`). An edge panel's Plasma placement and a free
  panel's position follow 120 ms later; a free widget's place and size are
  noted before the first draft and put back by
  `clearPanelSettingsPreview` (Cancel, closing Panel Studio, quitting). Only
  the Studio's own Apply of that draft drops it as saved. A change Apply
  would refuse is not drawn (`previewRefusal`). Settings changed elsewhere
  while the Studio has changes are merged (`SettingsEditorModel.rebase`, the
  newer value of a setting changed on both sides stands).
- Profile editing: Profiles lists a profile's shown panels
  (`ProfileManager::profilePanels`) with rename, Edit… and Remove (a
  built-in edge panel is hidden); Edit opens Panel Studio in profile mode on
  the profile's copy (`profilePanelEditorSnapshot`,
  `resolveProfilePanelEditorDraft`, `applyProfilePanelSettings`), guarded by
  the profile's revision; presets, artwork, the desktop 3D handles and
  shared settings are not offered there.
<!-- LIST_PIECE_3_END -->

<!-- LIST_PIECE_2_BEGIN -->
## The owner's list, piece 2: a panel holds what its size has room for, the Möbius strip opening — 2026-10-14

Report `docs/repairs/OWNER-LIST-PIECE-2.md`; every runtime claim comes from
private sessions on a plain Plasma desktop with copies of Arch Dock's own
settings.

- Icon limit: each icon needs its own size and 16 pixels along the panel's
  track (the owner's top Plasma panel's gap), so bigger icons fit fewer. A
  ring or polygon holds its outline's length in such slots, an open arc one
  more; rows, grids and spirals have no limit (a spiral's radius,
  `LayoutEngine.spiralNearest`, and a vertical curve's height grow with the
  icons). A 3D panel's widget measures
  what of its track its icons get as seen and reports it to Arch Dock: the
  owner's free-2 (tilted 60 degrees, scaled 1.25) keeps 37 % (6 icons need
  radius 182, 13 need 386); free-1 (tilted 75 degrees) 10 %, so its 7 icons
  are more than the 1 that fits there, and it takes no more until it is made
  larger, its icons smaller or its tilt flatter.
- Refused past the limit: a drop (with a notice on the panel), Panel Studio's
  Radius and Icon size (their spin boxes stop there; Apply refuses with the
  sizes that would fit), the desktop's 3D scale handles; a preset that would
  overfill a panel grows its radius instead. A tilt is never refused.
- Möbius strip (approved by the owner on pictures, 2026-10-14): a folder
  opening on free panels and a free panel layout. The band follows an ∞
  (LayoutEngine `mobiusPoint`), one seamless shape; flat it is a plain ∞, in
  3D it has one half twist so its loops lean opposite ways (the folder opening
  is drawn flat on a true 3D panel's plane, without the twist's rise out of it,
  as the approved pictures show it: PanelScene.folderPlane). A 3D panel stands
  on a generated twisted platform (PlatformGeometry `mobius`); its icons
  ride the band's face round both apparent sides. An icon and its stand keep
  their usual pose (the stand on the face, the icon upright above it) and
  move only along the line of sight (PanelScene3D `depthPush`): in front of
  the band on the face turned toward the viewer, behind it on the face
  turned away, blended across the turn. Children and icons stand half on
  each loop, a slot's gap where the loops cross (`lobeProgress`).
- Ring-like openings choose the side of the panel with more free room and
  keep the nearer, fuller one.
<!-- LIST_PIECE_2_END -->

<!-- LIST_PIECE_1_BEGIN -->
## The owner's list, piece 1: folders open at once, the 3D star, panels that stay removed, one panel to a Studio window — 2026-10-13 late evening

Run the way the ADREP repairs ran (the owner chose "ADREP-style"): report
`docs/repairs/OWNER-LIST-PIECE-1.md`, commit, push, a fresh-clone recheck
built with one job. Every runtime claim below comes from a private session
on a plain Plasma desktop - the owner's Plasma layout is not read or copied
any more ("My current plasma layout don't touch, work only with Arch Dock").

- Folder opening (the owner: "super glitchy, opens with huge delay and
  freezes Arch Dock while it opens"). Measured: the first opening of a
  26-item folder held Plasma's main thread for 5.5 s - every child's stand
  glow was a Canvas `shadowBlur` (CPU) - and every frame repainted 26
  spinning stands (about 50 ms). A fan's outline blur took about 0.5 s at
  every opening. Now: the stand glows through `GlowEffect` (the icons' and
  tiles' MultiEffect halo) on the stand canvas; a moving stand repaints only
  when its step changes (120 a turn, half-degree wobble) and each step is
  painted once for every stand drawn alike (`StandFrames.js`, shared
  `CanvasImageData`); the outline's fill and line are two canvases and only
  the line glows, on the GPU. `PanelScene3D.folderTrackSamples` projects the
  track once per opening (`folderTrackMemo`) and `FolderTrackHost` maps the
  curve to the screen with one affine map (`screenMapping`). Measured in
  plasmashell: first frame 80 ms (was 5523 ms), each opening's path search
  37-48 ms (was 105), free-1's fan 18-44 ms (was 510-560).
- Folder stands in a glowing look (plasma, neon, futuristic) are drawn as
  light (`IconScene` `paintLight`): faces in the stand's colour, the look's
  texture screened over them. Multiplied in, the plasma texture turned the
  owner's green stars black - in the installed 0.1.1-24 as well.
- A star on a 3D panel (the owner's Layout picture: "Draft validation
  failed: validation-failed (no-safe-renderer-fallback)"): the generated
  platform has a star (`PlatformGeometry` `shapeForLayout("star")`,
  `starCorners`, mitred corners; `starInnerRadius` 0.46 as in
  `LayoutEngine.starPoint`), `PanelRegistry::genericScene3D` lists it, and
  the Layout page of a 3D panel offers only layouts its look can draw in 3D
  (`PanelRegistry::layoutsDrawnIn3D`, the renderer choice's own rule). A
  record set to 3D with a layout that has no 3D platform is drawn flat by
  its look's own renderer instead of being refused.
- Panels that are removed stay removed (the owner: the old off-desktop
  panels "are useless, it defeats the purpose of saving current panel in
  Profiles"; "right click on panel and select remove panel, that should
  remove panel entirely, except the ones saved in Profiles"). The widget
  reports Plasma's `destroyedChanged` (its own, or its Plasma panel's) as
  `panelRemovalRequested`; once Plasma has deleted it (after Undo is no
  longer possible) the record is removed - a built-in edge panel is hidden.
  Old detached records are removed at the first check. Put back
  (`rehostFreePanel`, `FreePanelController::rehost`,
  `PanelRegistry::beginFreePanelRehost`/`abandonFreePanelRehost`) and the
  orange "widget was removed" box are gone. Profiles are not touched.
- A free panel Plasma loses is put back (2026-10-14). After a login the
  owner's free-1 and free-2 were gone from Plasma (the owner: "No, both are
  gone"); the installed 0.1.1-24 had marked them detached at 08:40 after 90 s
  of not finding them, as after the Plasma restarts at 14:20 and 18:13 the
  day before - every one of the owner's 24 free records was detached that
  way. A private plain Plasma keeps the widget through a restart, with this
  build and with the installed one after Put back (`restart-test`,
  `restart-installed`), so the loss happens only on the owner's own desktop,
  whose layout is not read. A missing widget no longer removes or detaches
  a panel: after the grace (90 s from the backend's start or from Plasma's
  return on the bus) and 30 s of being missing, `FreePanelController::restore`
  makes a new widget with the panel's own token at its saved place and size,
  once per Plasma start, and never while a widget still shows the panel
  under any token (`freePanelWidgetCount`). Only the owner's removal
  (`panelRemovalRequested`) deletes a free panel. The 24 detached records go
  at the first start (the owner: "Delete all 24"). Replica `lost-panel`: the
  widget dropped from the private layout came back 91 s after Plasma's
  restart, same place, size and token; removed with Plasma's own removal, the
  panel stayed gone.
- Free panels keep apart (2026-10-14; the owner chose "Push it out" and
  "Room for an opening"). Each free panel's widget reports where it is seen
  on the screen - on a 3D panel the box round its platform and icons as
  drawn (`PanelScene.seenBounds`, from `folderKeepOut`; in Plasma's edit mode
  as it stands on the desktop, not in the smaller picture of it), which can stand
  away from the widget's box - and the room its folder's smallest opening
  needs there (one child's cell at its nearest icon's drawn size,
  `FolderTrackHost.childExtent` x `PanelScene.drawnIconScale`) with
  `reportFreePanelArea`; the backend keeps them in memory
  (`freePanelAreas`) and hands the others to every folder snapshot
  (`freePanelAreas` in `panelFolderSnapshot`). Every opening's children keep
  clear of them (`folderShape` `avoid`, Along the dock too); a ring tries the
  other side of the dock, a stack the next side. After its owner moved it -
  the widget's desktop container moved, or a Studio change of place
  (`setPresetFreeHostGeometry` `keepApart`), or its 3D place or scale
  changed in an edit now over (`editOver`: `sceneEditActive`,
  `studioHoldsShown`) - a panel standing closer to another than the larger room and 8
  pixels moves straight away from it, just far enough
  (`LayoutEngine.keepApart`), within the screen. A profile, a preview, a
  panel put back or the first seconds after starting move nothing. Replica
  `apart-4`: free-1 97 px from free-2 at the start (too close, untouched);
  moved by Studio to 10 px from free-2, it stood 157.2 px away (minimum
  157.1) half a second later.
- Panel Studio edits one panel (the owner: "one panel studio window that
  coresponds to one panel"): no panel list; Configure on another panel moves
  the window there (`editPanel`), asking Apply / Discard / Keep editing when
  the draft has unapplied changes; opened on its own (`showSettings`) or from
  a panel's "Add panel…" (`showNewPanelPage`) it shows the new panel page:
  Free panel, Top, Bottom, Left or Right edge, its bare preview, Add to
  desktop. The places are locked, showing the panel's own, while a panel is
  edited. One panel to an edge (the owner: "only on sides were there isn't
  any panel yet u could add it"): `PanelWindow::occupiedScreenEdges` (KWin's
  dock windows, Plasma's panels, Arch Dock's own) disables taken edges. A new
  edge panel is a dock (`launcher`): an edge panel of type "empty" is a plain
  Plasma panel and is not offered.
- Icons on a tilted 3D panel (the owner: "Icon tilt is not in sync with
  panels tilt in here", on free-2 with a folder open; then "the icons should
  allways face the user, so when panel is tilted, the icons should just
  appier as further ... no icon would be squeshed"). The panel's icons and a
  folder's items keep facing the viewer; perspective alone makes the far
  ones smaller (a folder item's size follows its depth, `folderTrackBase`).
  What was out of step were the folder's stands: drawn at the 20 degree View
  angle next to the ring's stars seen at about 60. They are now drawn at the
  angle the panel's own stands are seen at (`PanelScene.standSeenAngle`,
  whole degrees, passed as `pedestalSeenAngle` to
  `PlatformGeometry.pedestalLayout`). Icons lying in the panel's plane were
  tried first (the owner's answer to a question) and dropped after the
  picture: at the owner's tilts they were thin slivers.
- Folder openings on a 3D panel follow its tilt (the owner: "The tilt is
  still wrong, it's not in sync with panels tilt in both cases"). Along the
  dock lies on the panel's plane from the rim and keeps clear of the panel
  as drawn (`PanelScene3D.folderKeepOut`, `LayoutEngine.rectTouchesKeepOut`),
  spanning 90 to 270 degrees; the other openings are built on the plane
  (`folderPlane`, `folderShape` `project`, `alignedAt`). On the plane a path
  is measured at the size each child is drawn (`trackRun`, the track's
  `unscaled`), so neighbours are a pitch apart near or far, and each shape
  is as large as its smallest count needs that way: three named children on
  a fan, an arc or a stack, two rows of three in a grid, six on a ring. A
  shape holds fewer only where none fits the screen, then stands as close to
  the panel as it can. No child is drawn larger than the folder's icon
  (`largestScale`). The fan follows the rim round the folder, each point
  just clear of the panel (`hug`); a stack lies along the panel's side
  nearest the folder (`sideOut`, the side's length), up and down beside a
  side, left and right under or over the panel (the owner's "|0 ... bottom -
  right and left, sides up and down"); the grid lies on the plane with no
  border (the owner: "don't box it in") and moves a row at a time
  (`gridTrackLayout`). A ring with more children has a second circle
  (`ringedTrackLayout`), the two leaning 10 degrees opposite ways with 16
  pixels between their lines as drawn, and as far apart as their items and
  names need; where the screen is short its first circle holds four, then
  three, before it does without the second.
- Keyboard selection in an open folder holds while the pointer rests over
  it: Qt Quick delivers hover again when items move under a pointer that
  does not move, which handed the selection back to the item under the
  pointer after an arrow key had moved it. `FolderTrack` ignores hover with
  no pointer movement while keys select (`pointerAt`). A complete suite run
  showed it (`tst_FolderExpansion`, depending on where an earlier test left
  the pointer).
- Tests: `threeDPanelTakesEveryLayout`, `studioEditsOnePanelAtATime`,
  `removesFreePanelItsOwnerRemoved`, `restoresFreePanelPlasmaLost`,
  `tst_PlatformGeometry` stars (3 to 12 points closed, outward, within
  reach, every icon on the top) and the seen angle of a 3D panel's folder
  stands, `tst_FolderExpansion` `keysKeepTheirSelectionUnderAStillPointer`,
  `folderShapesLieOnATiltedPlane` (grid too), `ringCirclesLeanLikeAGimbal`
  (the gap all round), `planeShapesFollowThePanel`, `gridMovesRowByRow`.
<!-- LIST_PIECE_1_END -->

<!-- EVENING_2026_10_13_BEGIN -->
## Free turning and scaling (Phase 2), one Look per surface — 2026-10-13 evening

The owner's words (from the big request): "the rotation, tilting - i should
be able to do that freely in 360 every direction, and for scaling there
shouldn't be a limit, and i should be able to scale it also sideways or top
or down"; later, on the pictures: "I still should be able to tilt 3D panel
fully horizontal", "2D panels need no tilt", material and texture "are
exactly the same thing", position and scale "controls I don't really need,
since I can do it physically on my desktop", "no neons settings, no
lightning" on a 3D panel's Appearance page, "there should be Arch Dock
logo".

- Schema: `scene3DCameraPitch` -180..180 (was -60..60); `scene3DScale`
  0.05..20 (was 0.5..1.25); new `scene3DScaleX`, `scene3DScaleY`
  (`surface.parameters3D.scaleX/scaleY`, 0.05..20, default 1);
  `scene3DThickness` 0.05..20 (was 0.1..4). The scales carry the editor
  property `logarithmic`: the Studio's slider moves through the ratio, its
  value rounded to the row's decimals.
- `PanelScene3D`: the camera rig tilts (outer node, x) and then turns
  (inner node `mesh-camera-turn`, y): one node's Euler angles (ZXY) applied
  the turn after the tilt, so at 90 degrees the default 10 degree turn
  leaned the panel sideways. Pitch eases the short way round. The stretch is
  in the panel's own frame: `mesh-platform-motion` scales by it and every
  entry's stand point is stretched; folder tracks follow the ellipse. The
  scale arms turn with the panel; `gizmo-scale-all-tip` (white cube) scales
  all ways (`GizmoMath.uniformScaleRatio`: up or right doubles every 160
  px); x and y arms set `scaleX`/`scaleY`, z the thickness; the rotate ring
  and the body's orbit no longer clamp the tilt. `PanelSurfaceLoader` passes
  `scaleX`/`scaleY` and no longer clamps the pitch. A back key light
  (`mesh-back-light`). The stretch targets' change handlers run after the
  extent they feed (`Qt.callLater`), which had made a binding loop.
- Studio: the 3D page shows Pitch, Yaw and Roll (Orientation), Edit on
  desktop and Reset 3D transform; position and scale are set by hand. The
  3D look moved to Appearance (Look). `lookPairs` in SettingsPopup: the
  Look rows (`scene3DMaterial`, `pedestalMaterial`, `folderPedestalMaterial`,
  `iconTileTexture`) set their pairs (`scene3DTexture`, the stands'
  "material", `iconTileMaterial`), which are not shown. The title strip uses
  the `org.archdock.ArchDock` icon.
- Flat panels have no tilt control; baked 2.5D artwork keeps its own
  Perspective tilt on Layout.
- Tests: `panelTurnsAllTheWayAndStretchesEachWay` (drawn and placed at 90,
  150, 180 and -120 degrees, level at 90, sideways x2 twice as wide with the
  icons their own size, up and down x0.5 half as tall, x3 past the box),
  the gizmo arm stretches sideways, `GizmoMath` orbit and middle cube,
  schema ranges and round trips, the 3D page test and the truth matrix's
  homes. `studioPagePictures` (skipped unless asked) saves the real Studio's
  pages for design reviews.
<!-- EVENING_2026_10_13_END -->

<!-- AFTERNOON_2026_10_13_BEGIN -->
## No box, real glow, glowing looks — 2026-10-13 afternoon

The owner's report and its follow-ups: "the invisible box issue is still
unresolved", "there shouldn't be any edge, same as there isn't for KDE
native panels, the only edge is edge of the screen", "when I change panel
shapes, folder openings go crazy", "there are still some settings
unrelated to free docks, like presets", "the glow isn't really glow, it's
just intense color", then, looking at picture sheets: "make it better
quality", "settings on glow intensity and how far off the parent it goes",
"settings for each section", the plasma that "looks more like static
lightning", a lightning look "together with animations", "not some randomly
drawn zigzag lines", its background "totally transparent, or with option",
its colours "lightning naturally colors", an Aurora look, rainbow "where it
can practically be applied", lime that "should look like lime", metal's
"faint rainbow colors", and every setting that cannot apply kept unseen.

- No box: `PanelScene3D` measures after each frame in which something
  moved how far the drawn scene reaches out of the panel's box (platform
  and part corners, each picture and stand, the handles), grows the View3D
  by that much on opposite sides in 32 px steps (one to spare, given back
  only when two are free, at most the screen's size) and widens the
  camera's field of view by as much; `drawnBounds` reports the area.
  Projection and unprojection go through the camera's own frame; the
  camera's far plane moves by a hair with the view so Qt's picking renews
  its projection. `PanelScene.drawnBounds`, a free widget's
  `containmentMask` and its DropArea let the pointer, wheel and drops reach
  what is drawn out there; the widget's own size stays the box's.
  `LivePanelPreview` fits the whole drawing.
- Glow: a bloom only while something glows (since 2026-12-23 `PanelGlow`,
  until then `ExtendedSceneEnvironment`'s), levels 1 to 3-7 by Glow reach,
  bicubic; glow shells (a stand's and a
  tile's mesh a little larger seen from inside, the platform pushed out
  along its normals, an icon's picture behind it) in light brighter than
  white; flat items draw `GlowEffect` (MultiEffect shadow) as their layer.
  New settings: panelGlow/Reach/Color (Panels > Appearance), iconGlow/Reach
  with iconGlowColor (Icons > Appearance), iconTileGlow/Reach/Color (Icon
  Tiles), pedestalGlowReach/Color beside pedestalGlow (Pedestals), stored
  with the 3D parameters; capability `glow`, hidden on organic, pedestal
  and lime looks, reach and colour hidden while the intensity is 0.
- Looks: textures from `tools/generate-material-textures.py` without Qt
  (`--plasma`, `--lightning`, `--aurora`, `--lime`, `--rainbows`); plasma
  is domain-warped noise; lightning is midpoint-displaced bolts with forks
  on a clear ground (palettes storm, ice, crimson, toxic, solar, arcane,
  void, aurora, rainbow); aurora is ray-streaked curtains (borealis,
  emerald, australis, cosmic, solar, rainbow); neon and futuristic have a
  rainbow, metallic and plate a chameleon finish; lime is a peel. The old
  plasma painter's lines were kept briefly as the first lightning, then
  replaced. Settings: panelLookBackground, panelLookColour, lookMotionSpeed
  and the stand's pedestalLookBackground and pedestalLookColour,
  capability `lightning`; glowIntensity is named for the look (Lightning,
  Plasma, Neon, Circuit, Aurora glow) and offered on flat panels with such
  a look. Lightning strikes at random (flash past white, the bolts jumping
  along the band), flickers between, keeps still under reduced motion.
- Folders: the star is a curved layout (QML and backend); Along the dock on
  a shape with no curve opens as a fan in the track host; the popup no
  longer prints "This saved layout uses Fan."
- Panel Themes / Skins: a look's declared orientations must include the
  picked panel's (free, plus horizontal or vertical for a free panel laid
  out as a bar; the edge's own); a look naming none fits all.
- The desktop's icon delegate read `panelScene.pedestalOnPath` from outside
  the representation (a ReferenceError, so free panels' flat stands were
  placed as in a row); the scene now hands it over as
  `scenePedestalOnPath`. Found in the staged smoke's plasmashell log.
- Audit, first items: the icon's motion settings with Animation None; the
  icon glow colour while the icon glow shines. (Magnification with
  Magnification off: since 2026-12-29.) Next: the look's own glow on a skin
  without glow art.
- Seen on a private copy of the owner's desktop: a ring that fits its box
  with Panel glow on had its light cut in a straight line along the box
  (the margin grew only for a shape reaching out of the box), and the glow
  shell showed through the lightning look's clear ground (the band turned
  white). The margin now takes the glow's reach whenever something glows
  (none while nothing reaches out and nothing glows); shells blend after
  what they wrap, which is drawn first (`IconStyle3D.underGlow`: a depth
  bias and depth writes even where it is see-through). From 75 % up the
  panel glow lays its light over the platform's faces (a copy of the mesh
  without its rim faces, `panelGlowWash`, at 1.15 times white), white-hot
  at 100 % with the edge still showing; the owner ticked the levels.
- 3D icons are hit through the camera's own frame (`pictureHits`, each
  picture's quad against the ray, like the platform's), not
  `View3D.pickAll`, whose projection lags a view that changed shape until
  it renders again: the runtime smoke's wheel over a glowing (or turned)
  panel's icon did nothing, the cached answer kept. Qt's picking is left
  to the editing handles.
- Studio: the green (information) notes and the raw native placement and
  visibility results are gone (the owner: "these green things can be
  removed, they serve no purpose"); warnings stay (placement or visibility
  refused, a free panel's missing widget).
- KDE widgets in Arch Dock panels (the owner's question): an edge panel is
  a KDE panel, so KDE's Add Widgets puts the clock, the launcher or Panel
  Colorizer in it, sized to the panel, beside Arch Dock's own look on
  KDE's panel background; a free panel holds none (a widget dropped there
  is a separate desktop widget). Seen on the private desktop copy; a later
  phase is proposed. Also seen: an empty vertical edge panel's hint is
  wider than the panel (120 px minimum, 76 px panel).
- Tests: `sceneDrawsPastItsBoxWithoutMovingAnything`,
  `standGlowShinesRoundTheStand`, `lightningLookStrikesAndKeepsStill`,
  `panelGlowShinesRoundThePanelNotThroughIt` (the generated platform,
  glow 50 / 80 / 100 %: no step across the view's border, the look kept
  at the middle, white-hot at full), `wheelTurnsAPanelDrawnPastItsBox`
  (also straight after the view grows); the renderer tests project through
  the renderer and crop the view's picture to the panel's box; the travel
  check proves an entry out of the box is still drawn and answering (it
  used to count clipped entries as covered); the schema test covers every
  new setting; the look list test; the Studio tests find no green notes.
<!-- AFTERNOON_2026_10_13_END -->

<!-- MORNING_2026_10_13_BEGIN -->
## Panel Studio follows the picked panel — 2026-10-13 morning

The owner's report: "no matter which panel I click, it's always same free
panel, but if I click on free panel 20 or the horizontal panel then that
panel should appear", then "the button should also change to that panel",
"it should just show that panel's name", the preview's own controls "do
nothing", "an empty panel should be empty", "why isn't there continuous
color?", and a settings page that froze for a moment and jumped back to
its top, losing a change made low on the page.

Found on a private replica of the owner's desktop (the installed 0.1.1-20
with copies of the owner's files; audit `tools/studio-replica.sh`): moving
the Studio from Free panel 20 or 22 (true 3D, six folders) to the Top or
Side panel killed Arch Dock (SIGSEGV in `QSGRhiLayer::grab`). With Qt's
debug symbols: Qt Quick 3D's `QQuick3DTexture` refreshes a texture taken
from a texture provider after every sync (`afterSynchronizing`), guarded
only by its own source pointer. The Loader that drops the 3D scene turns
the scene's bindings off and deletes it a moment later; the icons leaving
the window in that moment release their `ShaderEffectSource` layers, whose
source nodes are freed, while the dead bindings never cleared the 3D
textures' sources. The next frame read the freed node.

- `PanelScene3D.qml`: each 3D entry clears its glyph and tile textures'
  sources in `Component.onDestruction`, which Qt announces while a Loader
  or repeater turns the bindings off, before deletion and before any frame.
- `RendererCapabilityTest::previewSwitchFromTrue3DToAnEdgePanel`: a 3D
  preview switched to an edge panel in every order the Studio's bindings
  may use, a 3D panel losing every entry, and a whole preview unloaded. The
  freed layer is only read, so it runs in its own pass of the rendering
  smoke with `MALLOC_PERTURB_` and glibc's per-thread cache off; without the
  fix it crashes at the same instruction as the owner-replica crash. The
  smoke's private session has 180 s (CTest 240 s).
- `SettingsPopup.qml`: the button beside the panel list carries the picked
  panel's name (`pickedPanelPresence`) and adds that panel to the desktop:
  `setPanelVisible` for a hidden edge panel, `rehost-free` for a detached
  free panel; a check mark when it is already there. New free panels come
  from General > Add free panel. A refused switch puts the list back on
  the kept panel. The preview card shows only the panel (orientation, icon
  state and open/collapsed controls removed); an edge panel with no
  entries is drawn bare (`LivePanelPreview.showBarePanel`: three empty,
  invisible places, so the track has a length). A slider's change goes
  into the draft at once and the backend's check of the draft
  (`resolvePanelSettingsEditorDraft`, about 0.1 s with 1.25 MB of theme
  data) runs once a drag pauses for 150 ms; Apply runs a pending check
  first.
- `StudioForm.qml`: the rows live in a `ListModel` keyed by what each row
  edits; a new list of rows updates the rows in place and builds or drops
  only the rows that come or go, so the page keeps its place and the
  control in use. A combo box gets a new option list only when its options
  change. Another page (`pageKey`) starts at its top.
- `PanelProcedural2D.qml`: the material runs once along the whole track
  (a closed track: round its first half and back, mirrored, round its
  second), a 2-texel margin keeping the pieces' overlap inside the picture.

Verification (audit folder): renderer capability with the GPU path
(`crash-probe-*`), `studio-quick-2.log` and `rendering-quick-1.log` (27
tests), `studio-window-2.log` (panel window capability, 346 s),
`rendering-smoke-21c.log` (rendering import smoke, 142 s),
`studio-truth-21.log` (Studio truth matrix, 344 s); replica pictures
`studio-replica-final` (no crash on any switch, one backend start).
The complete suite was not rerun. Packaged as 0.1.1-21.

Then, on the owner's next two remarks ("the option to add a panel should be
only in one place, above the preview"; "the remove panel button also should
be removed, since I can remove a panel with right click"): the panel list
ends with "New free panel" (`newFreePanelEntry`, `pickPanelEntry`). Picked,
it shows the bare new panel (`newFreePanelPreviewLoader`: the default
panel preset's look when one for free panels is set, else the circular
ring a new free panel gets) and hides the tabs and pages until the panel
exists; the button beside the list adds it (`create-free`).

Then the Studio was reorganized on the owner's remarks ("make sure there
aren't any duplicate settings", "icon settings belong to icons, same goes
for tiles and pedestals", "option to add and select panel belongs to the
panels section", "missing pedestals overview and icon tiles overview, but if
none of them are applied there shouldn't be any"): the panel list and its
button show in Panels only (`previewSection`, the preview in Overview,
Icons, Icon Tiles and Pedestals, and in Panels only for a new panel or a
preset); Overview has Panel, Icons, Icon Tiles (`tilesApplied`) and
Pedestals (`standsApplied`) summaries built from the settings offered on
the panel (`summaryRow`); `iconShape` is on Icon Tiles alone,
`showTooltips` on Icons > Behavior as "Show names on hover", the icon
style's pedestal and `scene3DIconElevation` on Pedestals. General lost its
button row and the add-applications file dialog (drops pin applications,
Behavior > Visible hides an edge panel). `studioShowsEachSettingOnce`
walks every page of a free and an edge panel and fails on a setting shown
twice; the truth matrix's homes moved with the settings and its scan covers
Pedestals for the page checks.

<!-- MORNING_2026_10_13_END -->

<!-- NIGHT_2026_10_12_BEGIN -->
## Stands that face the viewer — 2026-10-12 night

The owner's report with five screenshots of Free panel 22 (six folders on a
circular true-3D platform, plate stands, saucer folder stands): folders half
hidden "as if in another dimension", folder openings the same, a profile
showing "4 panels" for one, stands on every new panel, and too few stand
settings. Then, on the replica's pictures: "the pedestals, plates and other
stuff should be orientated properly, horizontal not flat from my
perspective, and items on them centered while floating on top of them",
"pedestals should be positioned right accordingly to panels position in 3D
and 2D space", and "the size is disproportionate to the panel size, that's
why I need those kind of settings".

Found with an owner-panel replica in the audit harness
(`ARCHDOCK_AUDIT_OWNER22`, pictures `pictures-owner22a`…): a 3D stand lay
flat on the platform, so seen face-on it was a full disc behind the icon's
lower half; the upright icon could lean into the platform where the camera
looked across it; a flat stand sat behind the icon's lower part and showed
through a see-through hover tile in a folder opening.

- `PlatformGeometry.js`: twenty stand shapes from one table
  (`pedestalSpecs`: turned, faceted (`facetedLathe`) and a star plate
  (`starPrism`)), each closed and wound outward; `pedestalOutline` (a
  stand's reach above and below its foot seen from a tilt) and
  `pedestalLayout` (a flat stand's measures).
- `PanelScene3D.qml`: the stand's foot's middle sits on the band at the
  icon's place; it is turned in the viewer's frame by `pedestalAxis`: the
  platform's normal as seen (lying on the panel, in step with its tilt and
  turn) or level at the View angle, by Stand facing. Auto, the default
  since 2026-12-23 (before that lying, `panel`, a word no longer stored:
  it reads as the default): level on a panel seen from 60° or more above its
  plane, lying on one seen from 40° or less, blended between; on an edge
  panel level at every tilt, its view from above times cos(Tilt), since the
  near camera makes a tilted plate look far flatter than it is. On panel
  (`on-panel`): always lying, as if the stands were one more layer on the
  panel, in pieces: the
  stand is then a child of
  its entry in the platform's frame (`mesh-stand-panel-N`), lying on the
  platform's top, turned with the path at its place, so the panel's tilt,
  turn, position, scale and rotation carry it and the icon alone moves
  toward the viewer when it must. Each such stand is also turned by the
  small angle between the camera's line to the panel's centre and its
  line to the stand (`panelStandRotation`, lifted by `panelStandTilt` so
  its rim stays on the platform): the owner's arrows on the replica showed
  the camera's perspective making each stand round the ring look tilted a
  little differently; corrected, every stand shows the ring's own
  orientation. A stand that is not lying (Auto on a panel seen from above,
  Viewer) is the viewer-frame stand (`mesh-stand-frame-N`), turned to its
  own line of sight the same way (`sightTurn`), so all lie equally level.
  An opened folder's stands stand level (`pedestalFacing` viewer).
  `PlatformGeometry.pedestalExtents` gives the turned stand's
  reach up the screen and toward the viewer, its top's middle and how far it
  would reach below the plane; the icon's body and input anchor float its
  Float height above the stand's top, centred over it. Seen from above,
  stand and icon move along the entry's line of sight (`clearPush` in
  `depthPush`, which keeps their place and size on the screen) until nothing
  of them, the magnified icon included, is below the platform's top or the
  top of the decoration it wears (`clearTop`); the icon moves on as far as a
  level stand reaches toward the viewer (`iconPush`,
  `mesh-icon-in-front-N`), so no neighbour's stand covers it. Seen from the
  platform's other side they move straight toward the viewer
  (`clearanceTravel`). `standRise` takes off the platform only what a tall stand
  would push out of the panel. Thickness, texture, opacity, glow and the
  Sway, Wobble, Glow and Float motions. `entryPointBehindPlatform` lets the
  renderer test prove no glyph is ever hidden in the platform.
- Flat free panels: `PanelScene.pedestalOnPath` stands the stand on the
  path, the icon above it, and `pedestalHeadroom` grows the scene's effect
  margins so the free panel's widget holds the raised icons; edge rows keep
  the pair centred in the row.
- `IconScene.qml`: the same shapes painted by projecting their faces, far
  ones first, shaded, then multiplied by the texture and colour inside the
  silhouette; an optional glow; the icon floats over the stand and grows
  about its foot. `FolderTrack.qml`: a folder item's cell makes room above
  and below for its stand, its name under the stand.
- Schema: `pedestalShape` defaults to `none` (Auto stays a column); wider
  `pedestalSize`/`pedestalLift`/`pedestalAnimationSpeed` ranges; new
  `pedestalThickness`, `pedestalTexture`, `pedestalOpacity`, `pedestalGlow`;
  folder item stands in their own section (`pedestals-folder`) with
  `folderPedestalOwnStyle` and their own size, thickness, float height,
  material, texture, colour, opacity, glow and motion.
- The 3D page's Pedestal height is unseen unless the shape is Auto. The
  Profiles page counts `shownPanelCount`, not the hidden built-in edge
  panels.

Verification (audit folder): `night-tests-7.log` 35 of 35 (schema,
geometry, icon scene, tiles, styles, folders, profiles, Studio, renderer
capability with the GPU path, panel window capability, rendering import,
folder interaction and anchor, runtime UI, profile apply matrix),
`night-tests-6.log` Studio truth matrix; replica pictures
`pictures-owner22e`…`pictures-owner22g` (final: stands on the band at
pitches 0 to 60, lying on the ring at 60, on the flat ring's line, folder
openings with saucer stands). The complete suite was not rerun.

<!-- NIGHT_2026_10_12_END -->

<!-- EVENING_2026_10_12_BEGIN -->
## Profiles on a desktop with panels — 2026-10-12 evening

The owner applied a profile and the free panel appeared for a second and
vanished. The backend's log showed the free host's geometry read-back
failing: the saved position (240, 180) was placed by Plasma at (240, 246),
under the owner's 66 px top panel, and the read-back demanded the exact
position for three stable samples, so the transaction rolled back. The
same check guards preset previews on a new panel and "Put back on the
desktop". Corrected:

- `PanelWindow::setPresetFreeHostGeometry` accepts the position Plasma
  settles the widget at when the size matches and the geometry holds
  still for three samples, and logs the difference at info level.
- The log of the same evening showed Free panel 21 detached three seconds
  after a shell restart, before plasmashell had restored its layout.
  `FreePanelController::synchronize` takes `allowDetach`; for the
  backend's first ninety seconds `PanelWindow::synchronizeFreePanels` asks
  for no detaching, reports `Deferred` and checks again after 15 s
  (`m_freeHostRetryTimer`).
- INSTALL.md's upgrade steps: stop the backend with `pkill -x arch-dock`
  and restart plasmashell; the panels' widgets start the backend again.
  `arch-dock --quit` refuses that activation until a manual start.

Verification: `PanelRegistryTest` covers the deferred synchronisation; on
the final tree the registry, profile store, profile apply transaction,
profile manager, free entry policy, session startup runtime, profile
apply matrix and preset audition (temporary panel) tests pass
(`evening-tests-1.log` in the audit folder); the complete suite ran the
same day on the tree before these two backend changes (116 of 120 with
all reruns green).

### One Apply created 13 free panels (0.1.1-19)

With the read-back tolerant, the owner's next Apply of the profile "Plasma
3D" created free panels one after another (the log of 21:14–21:15 shows
`free-1` … `free-11` and `free-x555391f9` placed by Plasma) until the owner
killed the backend. The profile, saved at 12:42, holds 24 panels: the three
built-in edges and 21 free panels, because `createProfile` and
`saveProfile` captured the registry's complete panel list, and the registry
held 22 free records that were all `detached` (their widgets removed from
the desktop over the day; a detached record stays for "Put back on the
desktop"). `ProfileApplyTransaction::apply` creates a host for every
profile panel without one, which is the wanted "put my saved arrangement
back" behaviour for one panel and a flood for 21. Corrected:

- `ProfileManager::panelsOnTheDesktop` filters the capture: native panels
  always, free panels only with a complete host association
  (`ProfileApplyTransaction::hosted`) in `freeHostState` `hosted-owned` or
  `hosted-stale` (a failed check; the widget is most likely still there).
- An apply replaces the registry's panel list with the profile's panels
  (`PanelRegistry::persistPanelSetTransaction`), so a profile saved with
  only the wanted panels on the desktop also drops the Missing records
  the profile does not hold when it is applied.
- `ProfileManager::freePanelsToCreate` counts the visible free panels of a
  profile that have no hosted record of the same id, kind, content type and
  screen (the transaction's own rule). `listProfiles` reports it as
  `freePanelsToCreate` with `freePanelCount` and `freePanelLimit`;
  `applyProfile` refuses with `profile-creates-too-many-free-panels` when
  the count exceeds `MaximumFreePanelsCreatedPerApply` (4), before the
  transaction starts.
- The Profiles page shows "Apply creates N free panels on the desktop" in
  the summary and a notice when the profile would exceed the limit; the
  Studio explains the refusal in plain words with the way out: put the
  wanted panels on the desktop, then Save Current to Profile.
- The interrupted apply left `profile-apply-journal.json` in state
  `APPLYING` with the 13 created hosts recorded. The transaction's existing
  recovery (`Recover Interrupted Apply` on the Profiles page) rolls it
  back: each created host is removed by its token and the journal cleared;
  nothing in that path changed.

Verification: `ProfileManagerTest::profilesHoldOnlyThePanelsOnTheDesktop`
and `applyRefusesToCreateMoreFreePanelsThanTheLimit`;
`tst_ProfilePage::test_freePanelsAnApplyWouldCreateAreAnnounced`. On the
final tree the profile store, profile apply transaction, profile manager,
profile page, panel registry, panel window capability and profile apply
matrix tests pass (`evening-tests-2.log`, page and manager again after the
last wording change in `evening-tests-3.log`), and the Studio scroll,
truth matrix, preview contract and navigation tests pass
(`evening-tests-4.log`).

On the owner's PC the Plasma layout held no Arch Dock widget from 21:17
(the extra panels were removed by hand), no backend was running, the
registry was unchanged since 20:48, and the interrupted apply's journal
was still pending. Recover Interrupted Apply removes an apply's created
widgets by their tokens and treats a widget that is already gone as
removed (`FreePanelRemovalOutcome::AlreadyAbsent`), so it is expected to
clear that journal; it has not been run on the owner's PC.
<!-- EVENING_2026_10_12_END -->

<!-- AFTERNOON_2026_10_12_BEGIN -->
## The owner's afternoon report — 2026-10-12

Six screenshots of Free panel 21 (futuristic look, true 3D at pitch 39,
disc stands in plasma tinted orange, ring folders, medium quality):

- **Pixelly platform, stands and colours:** `scene3DQuality` defaults to
  high; high draws at full size with supersampling (`SceneEnvironment.SSAA`,
  VeryHigh), medium at full size with multisampling, low at three quarters
  without; the icon glyph and tile textures are four times the icon's size
  (`IconScene` `glyphTexture`, up to 1024 px).
- **Icon spin in 3D:** `PanelScene3D` applies an icon's `rotate-z` motion
  (Spin, Idle rotate, Swing, Wobble, Wiggle, Shake, Shake tangent) as a turn
  about the vertical axis, like a stand's spin, for the icon body, the tile
  and the glyph; `rotate-y` keeps its meaning.
- **Stands under opened folder items:** `folderPedestalShape` (same, none,
  column, plate, disc, ring, saucer; default same) on the Pedestals page;
  the applet hands the panel's pedestal settings with that shape to
  `FolderTrackHost` and `FolderTrack`, whose child `IconScene`s draw them.
- **Stack placement and length:** a stack lies against the dock's side
  nearest the folder, upright beside its left or right side or level above
  or below it, centred on the dock, one cell out of the dock's icons' box,
  and no longer than that side (`FolderTrackHost`, `stackSpan`;
  `LayoutEngine.folderShape` centres the slots within it); more children
  scroll in; the opposite side is used where the chosen one would leave the
  screen.
- **Stands cut by a bent band:** Bend tilts the band's top across its
  width, so the rim on one side rises above the centre line where a
  stand's foot stood and cut into the stand; the foot now rises by the
  band's rise under the stand's footprint (`PanelScene3D` `bendRise`), so
  the stand and its icon sit on the highest point of the band beneath them.
- **Disc stands drawn as rings:** a turned stand's flat top and bottom now
  take the texture flat across them (`PlatformGeometry.lathe`); wound to a
  point, a swirling texture made a dark eye in the middle.
- **Ring placement:** `FolderTrackHost` opens a ring from the dock's rim on
  the side with more of the screen (right of a dock on the left half, left
  of one on the right half) and lowers or raises it to fit the screen.

Verification: the owner's Free panel 21 look rebuilt in private sessions
before and after (`36-owner21d..f.log`, `pictures-owner21d..f/` in the
audit folder): solid discs on the bent band, the ring to the right of a
dock on the left half, stacks level or upright beside the dock; complete
suite 116 of 120 in one serial run (`afternoon-suite-1.log`), the four
failures being two tests that assumed the old quality default and the
uncapped stack (corrected) and two private-session startups (passed
alone), with all ten reruns green on the final tree
(`afternoon-tests-2.log`: capability, geometry, materials, scene, folder
expansion, icon scene, renderer smoke, folder anchors, profile matrix,
preset audition).
<!-- AFTERNOON_2026_10_12_END -->

<!-- FLAT_TO_3D_2026_10_12_BEGIN -->
## Flat design kept in 3D — 2026-10-12

The owner designed a panel flat, switched 3D on, and saw "everything"
change. Pictures of three designs flat and then in true 3D
(`sheet-tier-switch.png` in the audit folder) showed what changed: the
colours, layout, tiles and opacity were kept, but the thin flat ring became
a wide, deep band with its texture dominating, under the default camera.
Corrected:

- Platform width (`scene3DBand`) defaults to 0, Auto: the generated
  platform's band is as wide as the flat look's line at the panel's own
  radius (`PanelScene3D.flatLineBand`), never narrower than a column
  stand's footprint or than `PlatformGeometry.minimumBand` (0.06, half the
  old default), and wider at a triangle's, square's or pentagon's mitred
  corners so every stand still lands on the top; the platform is as deep in
  proportion (`platformThickness`). A set width behaves as before.
- Theme material and texture on a generated platform are the flat look's
  own surface even when the look has a sampled palette (the palette only
  colours it).
- Studio's Panels > 3D page says what Auto means; the Pedestals section
  has its own icon in the side list.

Verification: private-session pictures of three designs flat and then in
true 3D before and after (`sheet-tier-switch.png`, `sheet-tier-switch-2.png`
in the audit folder); complete suite 120 of 120 in one serial run on the
final tree (2349 s, `flat3d-suite-2.log`), after a first run had found
three tests that assumed a centred glyph or the old band (the tile
offset and logo contrast tests now measure without a stand; the renderer
test's pedestal footprint and polygon corners set the Auto band's floors).
<!-- FLAT_TO_3D_2026_10_12_END -->

<!-- EDGE_2026_10_12_BEGIN -->
## Edge panels — 2026-10-12

The owner reported the horizontal and vertical (edge) panels "don't work".
The investigation (the "Edge panels" section of the
[audit record](audits/FULL_AUDIT_2026-10-11.md)) found the owner's three
edge records switched off and without a Plasma panel, and on the owner's
own layout a switched-on edge panel appearing as an empty "Drop applications
or folders here" box drawn over the owner's own panels on the same edges;
on the current code every edge draws, hovers, opens folders, takes skins,
stands and thickness, and refuses 3D, baked and ring layouts with a reason.
Corrected the same day:

- The reveal strip of a collapsed edge panel lies on the panel's own edge,
  the whole panel long and as thick as the Reveal zone setting
  (`plasma-dock-widget` `revealZone`). Before, it took the scene's own
  strip: the scene is thicker than the panel (magnification and motion
  headroom) and centred in it, so the strip lay outside the window on every
  edge and the Edge trigger could never reopen the panel (E-01).
- Panel Studio > Panels > General offers **Add applications…** on launcher
  and hybrid panels: desktop entries chosen in a file dialog are pinned
  through `pinPanelUrls`, the call a drop uses; edge panels of one content
  type share them, a free panel keeps its own. The empty panel's text names
  the action (E-08).
- Studio notes Plasma's same-edge rule under a shown edge panel's placement:
  over an Auto-hide or Dodge windows panel the new panel is drawn at the
  same edge, above an Always visible one it is stacked (E-09). INSTALL.md
  "Panels on the desktop" says the same and what an edge panel can draw.
- Documented as limits: the collapsed pill with its icons squeezed to a
  sliver (E-04), four fan children at once with names (E-03), shared
  entries per content type (E-05), the auto-hide reveal unverified in
  private sessions (E-02).

Verification: private-session runs on the working tree (`32-edge3..7.log`,
`33-control1.log` in the audit folder): with the Edge trigger a collapsed
panel opens on all four edges once the pointer is 3 px inside the panel
window's edge (before the fix: never); hover opens it on all four; the
replica of the owner's own layout (`34-replica-edges.log`) showed the
empty box over the owner's panels that the Studio action and the notice
address. Complete suite 119 of 120 in one serial run (2280 s,
`edge-suite.log`); the one failure, a wheel turn of a 3D free panel in
`runtime-ui-interaction-smoke`, passed alone (a render race of the
known B-01 class).
<!-- EDGE_2026_10_12_END -->

<!-- PEDESTALS_2026_10_12_BEGIN -->
## Pedestals — 2026-10-12

The owner asked for the stands under the icons to be their own thing: a
page in Panel Studio, shapes and forms, a texture separate from the panel's,
size, floating between panel and icon, with their own animations, in 2D and
3D. Implemented in the working tree:

- Seven panel settings, stored beside the 3D parameters and bounded by the
  schema (`PanelSettingsSchema`, editor section `pedestals`, capability
  `pedestals`): `pedestalShape` (auto, none, column, plate, disc, ring,
  saucer), `pedestalSize` 0.5–2, `pedestalLift` 0–1, `pedestalMaterial`
  (panel or one of the thirteen looks), `pedestalColor`, `pedestalAnimation`
  (none, bob, spin, pulse), `pedestalAnimationSpeed` 0.25–3. Auto is a
  column on flat and 3D panels alike (an icon style with its own pedestal
  keeps it), so every setting on the page draws something; with None the
  other settings are kept but not shown; the speed is shown only with an
  animation.
- Panel Studio: a **Pedestals** section after Icon Tiles (Profiles moves to
  the sixth section).
- 3D (`PlatformGeometry.lathe`/`pedestalShape`, `PanelScene3D`): the shapes
  are turned solids with texture coordinates and tangents; a column keeps
  its height from Lift (Auto keeps Panels > 3D > Pedestal height); a plate,
  disc, ring or saucer floats Lift icon-sizes above the platform with the
  icon on top; the material is the platform's or the chosen look's own
  texture and relief map; Bob, Spin and Pulse move each stand on the
  scene's phase.
- 2D (`IconScene`, layer `icon-layer-pedestal`): the stand is a horizontal
  platform seen a little from above, with a top face and a side, painted
  under the raised icon in the look's texture and tinted, so the icons
  stand on their pedestals even with the panel at no opacity; the icon's
  input bounds never move. Under a 3D scene the flat stand is not drawn.
- Motion: a stand travels with its icon along the path, at the same tempo;
  the icon's own animation moves the icon alone and the stand's animation
  moves the stand alone.
- Tests: `PanelSettingsSchemaTest::pedestalParametersRoundTripAndRespectBounds`,
  `tst_PlatformGeometry` (every shape closed, bounded, with tangents),
  `tst_IconScene` (the layer follows the settings), `tst_StudioNavigation`.
- Pictures: `sheet-pedestals-3d-3.png`, `sheet-pedestals-flat-4.png` in the
  audit folder (`/mnt/F/archdock-audit-2026-10-08/evidence`).

Verification: the complete suite, 120 of 120 in one serial run on the
working tree (2237 s, `ped-suite.log` in the audit folder), after the
renderer set (icon tiles, scene rotation, hit regions, materials, panel
scene, parity, icon scene, dock entry) and the schema test had passed on
their own; private-session pictures of every shape on a 3D platform and
on a flat panel, hovered, lifted, in their own materials and animated.

Not yet: theme packages cannot ship their own pedestal meshes (a "theme"
shape); the flat stand is a painted platform, not a rendered solid.
<!-- PEDESTALS_2026_10_12_END -->

<!-- AUDIT_2026_10_11_BEGIN -->
## Full audit corrections — 2026-10-11

The [full audit of 2026-10-11](audits/FULL_AUDIT_2026-10-11.md) (read-only, on
`fda8801` and the installed `0.1.1-13`) found that the owner's desktop hosted
no Arch Dock panel at all: all 17 free panel records were detached from
Plasma and the three edge panels were switched off, which explained every
complaint. The product itself created, drew and kept both kinds of panel on a
private copy of the owner's desktop. The corrections in the working tree:

- A detached free panel is shown as **Desktop widget: Missing** in Panel
  Studio and can be put back on the desktop with its saved settings and
  position (`PanelRegistry::beginFreePanelRehost`/`abandonFreePanelRehost`,
  `FreePanelController::rehost`, D-Bus `rehostFreePanel`); the backend warns
  when it notices a widget is gone; Studio notes an auto-hide edge panel; the
  widget-list entry explains where panels are created; INSTALL.md gains
  "Panels on the desktop"; the control widget's tooltip shows again.
- The dock widget declares no compact-switch sizes: Plasma built every dock
  below those sizes twice (compact and full representation, one invisible).
  One dock, one 3D scene and one set of textures per widget now.
- A 3D scene that has drawn once stays ready while a material or texture is
  replaced (no fallback to the flat renderer for the 140–340 ms load).
- "Along the dock" folder contents on a 3D panel follow the drawn ring (the
  projected icon track moved outward on screen); the curve widens round the
  dock while a shorter one would hold only some of the children.
- 3D hit tests are memoised and allocation-free; the 2D scene reuses each
  entry's geometry; the "frame rendered" flag no longer binds to render
  statistics.
- 2026-10-12, from the owner's screenshots: on a 3D panel a folder's fan
  opens from the platform's rim beside the folder, an arc and a ring are
  centred there, and a stack lies along the rim beside the folder
  (`PanelScene3D.folderOutwardRay` through `PanelScene` to
  `FolderTrackHost.outwardRay`, `LayoutEngine.folderShape` `fromEdge`); the
  fan's straight edges are no longer stroked. The thirteen material looks
  are 512 px raster textures that depict their names, generated
  deterministically by `tools/generate-material-textures.py --raster`; the
  texture wraps round the panel in 3D (`PlatformGeometry` texture
  coordinates round the band on every face, `textureRepeats`) and in 2D
  (`PanelProcedural2D.paintWrappedMaterial` paints it along the track);
  in 3D each look has a relief map lit as bumps (generated meshes carry
  tangents, `IconStyle3D` `surfaceNormalTexture`), energy looks glow through
  their texture (`emissiveThroughTexture`) and flow round the band
  (`flowOffset`); theme packages keep their vector surfaces by the
  provenance rule. The crash reports the
  owner saw on 2026-10-12 were KDE replaying old dumps of the audit's
  private test sessions at login, not the live Arch Dock.
- The audit's three 3D findings (a core at rest, vanishing in motion, a
  placeholder after a change) were withdrawn: they came from the harness's
  per-icon sampling timer and its capture hook, not from Arch Dock. Resting
  cost without that sampling: flat 2 %, Cyan Mesh 3D 3–4 %, Orange Arc 3D
  3–15 % of a core (Debug build).

Verification: The complete suite passed 120 of 120 tests serially on this tree on 2026-10-12 (2231 s); the run before it, without the relief maps, passed 119 of 120, its one failure being the rendering smoke test's energy-theme selection racing a settings revision, which passed alone (135 s). Targeted rendering, folder, theme and registry tests passed 19 of 19. Private picture runs: the complete picture matrix (92 captures: every flat look, icon style, baked and 3D case drawn, motion present, no crash), every material look photographed on a generated platform in 3D and flat (`sheet-materials-3d-relief.png`, `sheet-materials-flat.png` in the audit folder), and the folder shapes on flat, both themes and the generated platform with the panel mid-screen.

Open: the cause of the lost widgets (A-01), the suite's two render races and
one teardown timeout (B-01). The Pedestals page the owner asked for is the
section above. Package 0.1.1-14 was built from 6608544 (recipe 459fb47).
<!-- AUDIT_2026_10_11_END -->

<!-- ADREP_TASK_005_BEGIN -->
## ADREP-TASK-005 — Verified, installed and rechecked (2026-10-08)

Task 5 follows Task 4's closed and pushed recheck at `73cd1c3`. Its icon,
tile and preset implementation is complete, with passing focused native
checks. [Reports 1 and 2 and the final owner checklist](repairs/ADREP-TASK-005.md)
map OF-34 to OF-43 and all twelve acceptance criteria. The complete suite
passes 120/120 in 2332.19 s, serially; package/harness and owner installation
also pass. Source commit `3a40575f917d307f6d41e8f2c5baa3397697a870` is pushed
and its fresh-clone recheck passes in round 1, with no source follow-up.
The documentation-only recheck record is synced before Report 2 and the
ordered task-owned cleanup; actual sync/cleanup receipts are retained.

- Fresh clone: all 552 non-Markdown source pins and all 586 canonical source
  file bytes/Git executable intent match. Complete one-job Debug/Quick3D
  build passes in 1515.98 s. All 52/52 planned serial focused/native/regression
  checks pass in 2011.93 s; the dedicated native 3D tile/readability branch
  passes 1/1 in 25.30 s (`340-*`–`347-*`). Fresh native Studio, runtime UI/drop,
  profile/shortcuts, all fifteen icon-preset actions and actual startup pass.
  Two internal native-only Qt rows have passing counterparts in the dedicated
  native rendering gate. Source/package pins remain unchanged; both trees
  are clean and no running task/private session process remains (`350-*`,
  `351-*`). Disposable clone/prefix/exports/Python/native roots are removed
  after Report 2, with actual disk/removal/process results in `353-*`/`354-*`.

- All six built-in styles follow all six Shape choices and retain their
  signature defaults. Diameter, Logo size, outline/colours and supported
  pedestal options are saved beside the single Style selector. Dark Orb
  pedestal defaults off; Blue/Red Pedestal revision 2 explicitly enable it.
- Native real application glyph captures cover 108 style/shape/application
  cases (216 paired frames) at 52 px/default settings. Minimum inner glyph
  share is 0.936657; graphical RGB RMS contrast 0.333748, with strong-pixel
  share 0.571429. These are graphical measurements, not a WCAG text ratio or
  physical owner-display acceptance.
- Custom tiles preserve shape/fill/border/opacity, adding thirteen existing
  textures, thickness, glyph offsets/scale and seated upright orbit. Real
  3D depth/bevel/material/elevation, six contours, thirteen textures/materials
  and opacity were checked under native RHI.
- All fifteen presets passed the native action matrix: 105 captured actions
  and 45 exact pixel pairs. Actual Duplicate/reload/My cards and all fifteen
  UI action routes also pass. Complete icon/tile defaults are applied while
  panel geometry/content/size/spacing/ownership remain protected.
- Native Studio truth: 23 cases, 1137 field changes, zero failures/deferred
  changes; horizontal/vertical host rows are included. The recovery repair's
  full one-job Debug rebuild passed (`232-*`). Complete serial run `240-*`
  passed checks 1–93, then stopped at profile application; total 1432.26 s.
  Its native runtime gate passed in 64.78 s. Profile mutations correctly hit
  the existing lifecycle guard during background recovery; the harness now
  waits for the existing recovery-complete signal before independent actions.
  Production guards, assertions and deadlines remain unchanged. Rebuild and
  disposable install are in `248-*`/`249-*`; focused profile checks in `250-*`.
  Run `256-*` passed 119/120 in 2318.59 s, then failed installed startup.
  Tracing reproduces a three-second clock-panel fixture timeout. A short
  disk-backed path avoids native KIO socket errors, but is insufficient alone;
  configured run `270-*` still failed. Startup now waits for the existing native
  recovery-complete signal before the independent fixture mutation. The
  configured focused startup passes 1/1 in 42.43 s (`274-*`), preserving all
  original statements and deadlines (`280-*`). Production startup is unchanged.
  Run `281-*` passed 79 checks, then was stopped during check 80 after a
  deferred native-editor projection emitted an expired-context warning.
  Its private leftovers were stopped with logs retained (`283-*`). Scene-owned
  single-shot frame updates now stop on destruction. Native editor/rendering,
  input and path travel pass 3/3 in 289.34 s (`286-*`); the static-scene guard
  records one frame in 1000 ms and passes (`288-*`), with no recurrence of the
  warning. The exact sole lifetime cause remains inferred (`296-*`). Final
  build/install `289-*`/`290-*` pass. Run `297-*` passed checks 1–79, then
  failed Top/Grid folder interaction. Its private D-Bus trace proves a stale
  background placement rollback overwrote newer Top intent with Bottom
  (`298-*`, `299-*`). Recovery now checks runtime persisted intent before and
  after each placement script and cancels superseded work before further
  writes or rollback, preserving the foreground result. The shared native
  regression is red/green (`302-*`/`304-*`); complete Debug build/install pass
  (`308-*`/`309-*`). All seven focused native/drop/profile/startup checks pass
  in 329.88 s (`310-*`, `311-*`), with original guards and deadlines. All 552
  current source bytes/modes are frozen in `317-*`. Complete serial run
  `319-*` passes 120/120 in 2332.19 s, with
  `ARCHDOCK_TEST_TMPDIR` set to the short owned disk-backed `build-r5` root.
- Repaired-source canonical export: two matching four-artifact sets, 586 source files/587
  archive members; source SHA256
  `fb835ceee39438f9f1b6bb67e931d3527b347f53cf25262412d3a846eb044bdc`.
  Recipe pkgrel 13, both exports and source checks verify (`316-*`, `318-*`).
  Post-suite regeneration preserves all four artifacts exactly and all 552
  source hashes/modes remain unchanged (`320-*`, `322-*`). One-job Release
  build passes in 473.15 s (`323-*`, `324-*`). Package 0.1.1-13 is 3002034
  bytes, SHA256
  `997e8b82a09810fbc0026fd89d3ee99672591143b974f51551d76cc1b3286a13`.
  Installed-package harness passes in 295.37 s: 250 exact payload files,
  15+15 catalogs, optional 3D startup, hidden-source native UI/folders,
  0.1.1-11 upgrade/configuration recovery and both removal paths preserve
  user configuration (`330-*`, `331-*`). The first harness failed only because
  checkout hiding hid the test Python environment; the exact dependency copy
  outside that namespace boundary resolves it (`329-*`) without changing
  source, package, assertions or deadlines. Owner installation passes with
  the single native password request (`333-*`, `336-*`). Ten
  internal Qt skips are disclosed in `320-*`: nine have exact passing
  dedicated native/D-Bus counterparts in that same suite; the optional live
  reference source-asset archive/root cell remains unexecuted.
- Complete-suite attempts `205-*` and `209-*` passed checks 1–83, then failed
  native folder/Dolphin drops with a one-second D-Bus NoReply. A standalone
  unchanged traced run passed, but the traced second full run reproduced the
  circular wait: the backend awaited Plasma's geometry query while Plasma
  awaited the mutation; reply latency was 1004.488 ms. A client-side event-loop
  attempt was rejected after a private Qt drag-delivery crash (PID 684352).
  The original drop helper is restored byte-for-byte. Backend recovery now
  uses Qt's event-processing call mode, with a reentry/stale-generation guard;
  its two-process recovery-first regression passes (`227-*` red, `229-*`
  green). Unchanged real private Plasma runtime verification passed with the
  IPC fixture (`234-*`: 2/2 CTests, 67.19 s); seven drop requests returned in
  at most 8.254 ms, under the unchanged 1000 ms deadline. No new crash dump
  occurred in that passing run. The complete final suite passes in `319-*`.
  All failed logs and the one private crash record/compressed payload are
  retained (`242-*`, 27817485 compressed bytes, mode 0600).
- Owner PC runs **arch-dock 0.1.1-13**, installed backend PID 1087001,
  PlasmaShell PID 1042. All 250 payload files match their packaged bytes/modes;
  `pacman -Qkk` reports zero altered files. The menu entry starts the installed
  backend and native KWin observed its visible Panel Studio window, then the
  task-opened window was closed and the temporary observer unloaded. Seven
  backed-up owner files remain byte-identical; private backup and installation
  receipt are retained with mode 0600 (`owner-receipt.json`). No Arch Dock
  applet was present, so no PlasmaShell refresh was needed. The exact original
  rejected-experiment system dump was removed after hash verification; its
  private compressed evidence copy remains. Physical display/input, second-monitor and
  other-GPU acceptance remain pending; the inherited diagonal baked-ring Grid
  overlap note is retained.

Evidence: `build-codex-adrep/evidence/ADREP-TASK-005/`, especially
`176-all-preset-action-receipt.json`, `178-final-native-icons-tiles.log`,
`180-final-native-readability.json`, `181-final-native-style-shape-grid.png`,
`182-full-final-source-build.log`, `188-canonical-source-verification.json`,
`189-final-source-hashes.json`, `190-final-native-studio-receipt.json`,
`201-native-cache-discriminator.json`, `207-runtime-drop-diagnostic.log`,
`208-runtime-drop-discriminator.json`, `209-full-suite-final.log`,
`210-failed-drop-bus-timing.json`, `221-block-with-gui-crash-info.log`,
`227-background-recovery-red.log`, `229-background-recovery-call.log` and
`232-full-final-recovery-build.log`, `234-final-native-recovery-drop.log`,
`235-recovery-repair-receipt.json`, `238-final-recovery-canonical-verification.json`,
`239-final-source-hashes.json`, `240-full-suite-final.log` and
`242-rejected-client-dump-retention.json`, `250-profile-readiness-final-focused.log`,
`253-profile-ready-canonical-verification.json`, `254-profile-ready-source-hashes.json`,
`256-full-suite-final.log`, `274-startup-readiness-focused.log`,
`277-startup-ready-canonical-verification.json`, `278-startup-ready-source-hashes.json`
`280-startup-readiness-receipt.json`, `286-scene-lifetime-native.log`,
`288-static-frame-regression-native.log`, `293-scene-final-canonical-verification.json`,
`294-scene-final-source-hashes.json`, `296-scene-lifetime-receipt.json`,
`299-folder-stale-placement-bus.json`, `311-recovery-intent-guard-focused-receipt.json`,
`316-guard-final-canonical-verification.json`, `317-guard-final-source-hashes.json`,
`320-full-suite-receipt.json`, `322-post-suite-source-verification.log`,
`326-package-identity.json`, `331-installed-package-harness-visible-python-receipt.json`,
`333-owner-native-installation-receipt.json`, `owner-receipt.json`,
`345-fresh-clone-required-tests-summary.json`, `347-fresh-clone-native-tiles-summary.json`,
`350-post-recheck-integrity-process-audit.json`, `352-recheck-record-sync.json`,
`353-task-owned-cleanup-receipt.json` and `354-final-git-process-state.json`.
<!-- ADREP_TASK_005_END -->

<!-- ADREP_TASK_004_BEGIN -->
## ADREP-TASK-004 — Verified and rechecked (2026-10-08)

Task 4's implementation, complete configured suite and pushed-source
fresh-clone recheck pass. [Reports 1 and 2](repairs/ADREP-TASK-004.md) record
all ten owner findings OF-24 to OF-33 and ten acceptance criteria with
evidence. Source commit: `2882d462ce4e9065ddd4b714e0885bcc9714e8ea`.
Recheck round 1 needed no source repair. Task 4 closed before Task 5 started.

- Thirteen original bundled textures preserve tint and opacity. Glass has
  frost/highlights, Floating Glass adds elevation, Futuristic has seams/light
  lines, and sparkle is declared only where supported, with zero default.
- Studio separates flat and platform looks. Platform off restores the exact
  complete flat look. Native platforms expose live colour/material/texture,
  own-material Reset and supported numerical Bend.
- Baked and native platforms preserve wheel/continuous travel, behind/front
  ordering and exposed-entry input. Bounds/readiness, exact triangle picks
  and a passive entry-owned tooltip keep input with visible glyphs.
- Overnight Qt 6.12 drift required public Camera mapping to avoid recalculating
  the shared render projection and native wheel-source metadata to retain
  physical notch steps when Wayland also supplies pixels.
- Baked layers share bounded matching pixmaps; mask destruction clears pixel
  storage. The remaining memory investigation identified retained decoded
  reply data in the native KDE QML D-Bus path. The applet now uses KDE's
  single-shot callback API, retaining conversion/errors/destruction and a
  stale-applet guard. The precise failed RSS allocations remain inferred.
- Complete one-job Debug build passed; **118/118 CTests passed serially in
  1607.15 s**, zero failures. All 550 pinned non-document files and modes
  match. Native renderer: 24 cases; all 90 folder anchors, Studio truth,
  real runtime input, path travel, profiles, recovery and resource gates pass.
- A fresh origin/main clone built with one job (1342.09 s) and passed
  **33/33 required focused/native/resource CTests serially in 1173.30 s**.
  All 550 pinned file contents and executable intent match; the existing
  source-catalog 0600 versus Git 0644 permissions difference is recorded.
  Fresh latency: 39.85/34.25/12.60 ms; audition RSS +9.43 MiB, no stale hosts,
  idle CPU 0.0%; native theme RSS +52.86 MiB. All original bounds pass.
- Ten internal Qt SKIP rows occur in initial offscreen/no-fixture tests.
  Nine execute in dedicated native/D-Bus gates; the live source archive fixture
  was not supplied here and belongs to Task 5 packaging. No CTest was skipped.
- Studio medians: edit 37.46 ms, page 32.14 ms, Apply 12.05 ms; original
  limits 53.76/41.16/24.84 ms pass, with zero package reads each. Eleven static
  and both hidden animated materials measured 0.0% CPU. Eight audition/cancel
  cycles: +11.10 MiB, zero stale hosts, backend idle CPU 0.0%. Native theme
  switching: +53.66 MiB, below the unchanged 128 MiB bound.
- Private compositor samples and rendered checks establish automated behavior;
  physical owner-desktop visual, GPU/display and hardware input acceptance
  remain for the owner after Task 5 installation. One inherited diagonal
  baked-ring Grid popup overlap note remains (29.5 px gap, one covered icon).
- Task 4 packages and installs nothing. Actual installed baseline:
  **0.1.1-12**. Owner backend PID 941 is preserved. One verified orphaned
  private backend was stopped; no coredumps were found since resume preflight.
  Shared build/evidence remain; final task-owned cleanup follows Report 2.
- The owner's 2026-10-07 pause was saved in checkpoint `fe0ec4a`. Its
  interrupted 95/118 run and subsequent failed diagnosis remain retained;
  none is counted toward the final complete-suite acceptance.

Evidence: `build-codex-adrep/evidence/ADREP-TASK-004/`, especially
`200-single-shot-build.log`, `201-single-shot-native.log`,
`202-final-source-hashes.json`, `203-full-suite-final.log`,
`205-full-final-latency-limits.log`, `206-final-source-receipt.json`,
`148-final-material-cpu.json`, `resources-full-single-shot/` and
`207-orphan-cleanup.json`, `219-recheck-tests.log`,
`218-recheck-source-scope.json`, `222-recheck-final-receipt.json` and
`resources-recheck/`. Research and failed diagnosis are indexed there.
<!-- ADREP_TASK_004_END -->

<!-- ADREP_TASK_003_BEGIN -->
## ADREP-TASK-003 — Folder layouts as the owner defines them (2026-10-07)

The third task of the owner's video audit (package `/mnt/F/Arch Dock LCL
repairs/`) is closed: implemented, verified, pushed (`047bdc5`, documents
follow-up `3b63b47`) and rechecked on a fresh clone; its report is
[docs/repairs/ADREP-TASK-003.md](repairs/ADREP-TASK-003.md). Nothing was
packaged or installed: the PC still runs 0.1.1-11, and the package for this
work comes with ADREP-TASK-005.

- (The Stack folder layout and Stack length were removed on 2026-10-26, on
  the owner's decision; a saved stack opens as a fan. The lines below are the
  state before that.)
- A free panel opens Fan, Arc, Stack and Ring on a path of their own outside
  the dock, in the transparent window Along the dock already used
  (`FolderTrackHost`, `FolderTrack`); `LayoutEngine.folderShape()` builds them
  from the folder and the way it faces out of the dock: a sector drawn in the
  panel's look (Fan opening 40 to 160 degrees), an arc centred on the folder,
  a straight stack (Stack length 2 to 12) and a second ring (Small or Same as
  panel). They keep clear of the dock's icons, and where the screen is short
  they first hold fewer children, then turn. Grid stays the popup; edge panels
  keep their popups.
- One path model for all of them and Along the dock
  (`LayoutEngine.folderTrackLayout()`): open paths are a loop one slot longer
  than their places, so a child that leaves one end comes back at the other;
  rings carry their children round.
- The wheel gathers into whole steps: one notch, or one pitch of touchpad
  travel, per child, one row per notch in Grid, times Scroll sensitivity on
  free panels with a curved layout.
- `MotionChannels.folderEasing()`: outCubic, outBack, outElastic and a damped
  spring; folders open on a linear clock over their duration and close by
  running it back.
- Along the dock steps further out of a tilted dock where a child would stand
  on one of its icons.
- New test `folder-easing-test`; `folder-anchor-smoke` runs every layout on
  three looks (90 openings) with neighbours on the dock;
  `folder-interaction-smoke` covers every layout on both panel kinds,
  Expand folders on click included.
- Complete suite: 117 of 117 in one serial run on the final source (1548 s).
- Open: a Grid popup on a tilted baked ring can cover a neighbouring icon.

Evidence: `build-codex-adrep/evidence/ADREP-TASK-003/`.
<!-- ADREP_TASK_003_END -->

<!-- ADREP_TASK_002_BEGIN -->
## ADREP-TASK-002 — Free-panel icons travel along the panel's own path (2026-10-07)

The second task of the owner's video audit (package `/mnt/F/Arch Dock LCL
repairs/`) is closed: implemented, verified, pushed (`e5dadc2`, documents
follow-up `1841b4e`) and rechecked on two fresh clones; its report is
[docs/repairs/ADREP-TASK-002.md](repairs/ADREP-TASK-002.md). Nothing was
packaged or installed: the PC still runs 0.1.1-11, and the package for this
work comes with ADREP-TASK-005.

- The wheel and a drag on a free panel with a curved layout move its icons
  along the panel's own outline (circle, ellipse, polygon edges, star points,
  spiral) while the panel stays still. One notch is one place, eased out over
  100 ms from the wheel event (arrived 73 to 104 ms after it); the next frame
  already moves, a spin queues nothing. Open paths (fan, arc, semicircle, radial, spiral) are a loop one
  place longer than the path, so an icon that leaves one end fades out and
  comes back at the other. Where the icons are is never saved.
- `LayoutEngine.trackPlacement()` has a travel phase in entry slots, used by
  every curved layout, the star, the spiral and theme tracks; hit regions,
  tooltips, drops, reorder, popup anchors and keyboard focus follow it.
- Animations: Continuous motion (Off, Clockwise, Counterclockwise), Continuous
  motion moves (Items along the path, Whole panel, Both), Item travel speed,
  Panel rotation speed, Motion runs and Scroll sensitivity (0.25x to 4x).
  Saved panels keep their motion: one that rotated becomes Whole panel, with a
  backup first. Layout: Direction (Up, Down, Left, Right) for fan, arc,
  semicircle and radial, beside Layout angle.
- A whole flat panel that turns no longer shows its outline behind its icons
  (it was painted again 74 to 143 ms after the wheel event): the outline is
  painted at its resting angle and turned as one picture. The spiral's line is
  drawn where its icons stand, as finely as a ring's however often it goes
  round (`LayoutEngine.surface`). `PanelProcedural2D.paintWrappedMaterial`
  cuts a look's texture along the middle of a corner and turns it round the
  outside; the light on magma and rivers (`paintFlowingLight`) is drawn in
  passes, the widest first, each in place of what it covers.
- New session test `path-travel-smoke`: real wheel input on twelve layouts,
  every resting state captured and every frame recorded.
- Complete suite: 116 of 116 in one serial run on the final source (1430 s).
- Open: folder scrolling uses Scroll sensitivity in ADREP-TASK-003; passing
  behind and in front of baked and 3D platforms is ADREP-TASK-004.

Evidence: `build-codex-adrep/evidence/ADREP-TASK-002/`.
<!-- ADREP_TASK_002_END -->

<!-- ADREP_TASK_001_BEGIN -->
## ADREP-TASK-001 — Panel Studio shows only what works; the menu opens it (2026-10-07)

The first task of the owner's video audit (package `/mnt/F/Arch Dock LCL
repairs/`, ADREP 1.0.0) is closed: implemented, verified, pushed (`eeed2f5`,
documents follow-up `82e3d7e`) and rechecked on a fresh clone; its report is
[docs/repairs/ADREP-TASK-001.md](repairs/ADREP-TASK-001.md). Nothing was
packaged or installed: the PC still runs 0.1.1-11, and the package for this
work comes with ADREP-TASK-005.

- The application menu entry runs `arch-dock --settings`: Panel Studio opens
  when Arch Dock is stopped, after Quit, while it runs and after Studio was
  closed. D-Bus activation, applets, the KWin watcher, crash recovery and a
  plain start never open it (`session-startup-runtime-test`).
- Every Studio field has one availability rule (`EditorCapability`, a `switch`
  the compiler checks); an unknown capability is never offered. A field the
  panel does not have is refused when changed; a field it has that draws
  nothing in its present state is hidden and kept (`inactive`).
- Free panels: no edge placement, alignment, Dynamic, visibility, Width,
  Height, indicators or opening and closing (PD-01; saved collapsed or hidden
  panels are shown open, with a backup). Edge panels: no Dock layout, Layout
  scale or Panel padding; a theme is judged by the row the panel draws.
- Pages: opening and closing and rotation on Animations only, one icon style
  selector (Icons > Appearance), no Appearance > Shape, empty tabs hidden,
  preset lists for the selected panel only, one sentence for Panel padding and
  each Notifications item.
- Studio truth matrix: `studioTruthMatrix` (21 host, layout and renderer
  combinations, drawn the applet's way by `tests/TruthMatrixPanel.qml`) in
  `panel-window-capability-test`, and again with a real graphics backend in
  `studio-truth-matrix-smoke`, where shader effects and true 3D are drawn.
- Complete suite: 115 of 115 in one serial run on the final source (1307 s).
- Open: an edge panel's reveal handle can lie outside its window (seen in a
  private session; edge panels are out of this task's scope, PD-23).

Evidence: `build-codex-adrep/evidence/ADREP-TASK-001/`.
<!-- ADREP_TASK_001_END -->

<!-- FULL_AUDIT_BEGIN -->
## Full audit and corrections — 0.1.1-11, 2026-10-06

Package **arch-dock 0.1.1-11** (source archive SHA256
`9cddfd60f4422d6976de7a8837b83886800fe77d13e6ac0199df93ba134f0b85`, package
SHA256 `77c24273a06d50410b177b62c8067cfd546efd8e0cd9ff1a95b809076fa266ed`)
carries the theme package cache revalidation below and the corrections from
the [full audit of 2026-10-06](audits/FULL_AUDIT_2026-10-06.md). It is
installed on the owner's PC and verified:

- installed with the owner's sudo password;
- all 232 payload files match, and `pacman -Qkk` reports 0 altered files;
- the new backend runs, idle at 0.0% of a CPU core with 0.4 wake-ups a second
  and 72 MB;
- Quit stopped it, an activation request was refused in 0.07 s, and the
  menu entry started it again;
- Panel Studio opened;
- Arch Dock's configuration, the Plasma layout and `plasmashellrc` are
  byte-identical after the upgrade, and Plasma was not restarted because it
  hosts no Arch Dock applet at the moment.

A private backup (mode 0600) and the installation receipt are in
`~/.local/state/arch-dock/`. Before the upgrade, the live 0.1.1-10 service held
496 MB and averaged 2.6% of a CPU core over 4.5 hours, the D-01 symptom.

What changed for the owner:

- Closing Panel Studio frees it. A closed Studio used to stay loaded with its
  animations running (689 MB and about 2% of a core on this PC).
- Moving or resizing a window no longer reloads the dock. Before, each frame
  cost 5.9 ms in the Release package and reloaded every panel; now a frame
  costs 0.4 ms even in a Debug build, with no reloads.
- Clicking a pinned application starts it through KDE's launcher. Terminal
  programs get their terminal, and the program no longer belongs to Arch Dock.
  A desktop file KDE does not trust is refused instead of run, and the dock
  shows "Application started" or "Launch failed".
- Names with a comma or semicolon show in full, and translated names are used.
- Names in tooltips and right-click actions are shown as typed. A name with an
  image tag could make the dock fetch that image from the network.
- A hidden skinned 2D panel stops animating, and each panel's entries are 44%
  smaller.

Verification (one session, no subagents, one build job, one test worker):

- Every audit defect has a test that fails on `faed409` and passes now.
- Complete configured suite **114/114** in one serial run on the final source
  (845.5 s). Native gates in that run: folder anchors 50/50; 10 offered
  opening mechanisms collapse and reopen, 25 are refused. The log scan is
  clean apart from the intended missing-Quick3D probe and missing-file
  fixtures.
- Two canonical exports identical (563 files); every archive member checked
  against the working tree; `makepkg --verifysource` PASS; one-job Release
  package built in 417 s.
- Installed-package harness PASS on the unmodified source: 232 payload files
  byte-identical with modes, licensing, hidden-source rendering, 15+15
  catalogs, startup with and without Quick3D, runtime UI and folder
  interactions, upgrade from 0.1.1-10 with configuration recovery, and removal
  with user configuration preserved.
  Two earlier runs each failed once on timing. In the first, the content step
  saw 0 batched content revisions instead of 1; it did not recur, and a
  diagnostic run showed both panels visible and 1 revision. In the second,
  Dolphin's desktop file dropped onto the free panel's folder got `NoReply`,
  because the applet waits at most 1 s for the service. 0.1.1-10's harness
  recorded the same drop and error once.
- Before the push, the commit passed the tagged-source verifier in a throwaway
  clone with a local tag only. Its export lists exactly the packaged files.
- Not changed: branch protection, CI build job, Studio theming, R-01 and the
  trademark question. The audit report lists them.

Evidence (untracked): `build-codex-audit/evidence/` (audit logs and
measurements) and `build-codex-audit-0.1.1-11/` (source, package, harness and
owner logs).

Owner checklist (only what automation cannot see):

1. Open Panel Studio, then close it. In System Monitor, Arch Dock's CPU use
   drops back to 0%.
2. Pin a terminal program (for example `htop`) and click it. It opens in a
   terminal window.
3. Hover over a few dock icons. Every name shows as plain text.
<!-- FULL_AUDIT_END -->

<!-- THEME_CACHE_BEGIN -->
## Theme package cache revalidation — 2026-10-06

Source correction on top of `9525257`, packaged and installed in
**arch-dock 0.1.1-11** (above).

The theme package cache added for ADFIX UF-08 reused a verified package while
only its manifest's path, modification time (milliseconds) and size were
unchanged. A package's assets can change on their own, so a rewritten, deleted
or replaced asset, or one turned into a link out of the package, could still be
served as verified.

Contract now: a cached package is reused only while its manifest and every
declared asset are the very same files — for each, the path the package names
(not following a link) and the file it reaches, compared by device, inode,
size and nanosecond modification and change times. Any difference sends the
package through `ThemePackage::load()` again, with all its path, containment,
size and digest rules, and only a valid result is kept. A package whose files
changed less than a second before it was read is read again next time instead
of being kept. Unchanged packages still take the fast path; managed
(content-addressed) packages and built-ins work the same way.

Verification (one build job, one test worker):

- Six new `panel-registry-test` cases. Before the fix five failed and the
  unchanged-package case passed; after it all pass: an unchanged package is
  read once; a fresh package is kept only once settled; an asset rewritten in
  place with the manifest's bytes, size and time untouched is read again,
  refused by its digest and accepted again when restored (also for a managed
  imported package); a deleted asset is refused; a replacement with the old
  size and time is read again and judged by the digest; an asset turned into a
  link out of the package is refused as unsafe, and one turned into a
  directory as not a regular file.
- Studio latency on the owner's Orange 3D panel, three runs, 0 package reads:
  edit p50 44.8–45.7 ms, page 34.3–35.2 ms, renderer configuration 4.3–4.5 ms,
  Apply 20.7–21.3 ms (ADFIX: 44.4 / 33.9 / 4.3 / 20.4 ms).
- Focused theme, registry, capability and preset gates 15/15; complete
  configured suite **114/114** in one serial run on the final source (848.7 s),
  log scan clean apart from the intended missing-Quick3D probe and corrupt-mask
  fixture; native gates inside it: folder anchors 50/50, 10 mechanisms
  collapse and reopen with 25 refused. `git diff --check` clean.

Evidence (untracked): `build-codex-cache/evidence/`.
<!-- THEME_CACHE_END -->

<!-- ADFIX_BEGIN -->
## Folders, Quit, true-3D fidelity and performance — ADFIX pack, 0.1.1-10, 2026-10-06

Package **arch-dock 0.1.1-10** (source archive SHA256
`922acbf151808aec2105044348152cfe9732f76bd63230b5137f7bd3e6800db1`, package
SHA256 `65523172fdd7e92086648ff2e72da564885d2e68a3c6f23507d1b593edc2dd20`)
closes the owner's correction pack ADFIX-TASK-001 to -003 and the owner's added
requests (icon and logo, comments, readability). It is installed on the
owner's PC and verified: installed with the owner's sudo password, all 232
payload files match and `pacman -Qkk` reports 0 altered files, the new backend
runs, and Panel Studio opened. Quit was observed on the real desktop:
`arch-dock --quit` stopped Arch Dock, an activation request was refused in
0.07 s and nothing restarted it for 8 s; starting it from the menu entry
cleared the stop. Arch Dock's configuration, the Plasma layout and
`plasmashellrc` are byte-identical after the upgrade. Plasma was not restarted:
it hosts no Arch Dock applet at the moment. A private backup (mode 0600) and
the installation receipt are in `~/.local/state/arch-dock/`.

What changed for the owner:

- **Quit Arch Dock** (menu action, `arch-dock --quit`, TERM or INT) stops Arch
  Dock for the rest of the login session; installed applets and the KWin window
  watcher no longer start it again. Starting it yourself clears the stop; a
  killed process is a crash and restarts on demand.
- Folders open from the clicked folder, away from the dock, in every layout and
  renderer. Curved free panels get the **Along the dock** folder layout (the
  default for new curved free panels): the contents stand on an invisible track
  just outside the dock that follows its curve, tilt and perspective. The other
  five layouts stay popups; straight edge panels keep the popup.
- The wheel turns a free panel while a window preview is shown; Panel Studio
  reloads its editor once per batch of changes, which removed ~1 s dock stalls
  during drops.
- Every opening mechanism Studio offers visibly closes and reopens the panel;
  mechanisms a renderer cannot draw are not offered and are refused.
- 3D keeps the panel's look. A look without its own 3D platform stands on a
  platform generated in the panel's exact shape (circle, ring, ellipse, 3 to 12
  sided polygon, radial arc) in colours read from the look, its rim glowing in
  the look's glow colour; Orange's own platform is redrawn in its 2D colours.
  Panels > 3D has a Shape section (layout, platform width, bend). Icons stand
  upright and face the viewer on solid pedestals. In **Edit on desktop**,
  dragging the platform tilts and turns it, and an arrow seen end-on moves with
  vertical drags. When 3D is unavailable the page names the actual reason.
- Studio edits, page loads and Apply are 10 to 25 times faster (median: edit
  792 → 44 ms, page 305 → 34 ms, Apply 495 → 20 ms on a free Orange 3D panel).
- New icon and logo (`org.archdock.ArchDock`). Source files explain their
  purpose, and `PanelWindow.cpp` is split into eight topic files.

Verification (one session, no subagents, one build job, one test worker, one
heavy process at a time):

- Complete configured suite **114/114** in one serial run on the final source
  (828.6 s). Log scan: no binding loop, type, reference, assignment or
  component error; the only import/decode errors are the intended
  missing-Quick3D probe and the corrupt-mask fixture. Native gates in that run:
  folder anchors 50/50 (was 0/35); 10 offered mechanisms collapse and reopen,
  25 refused; the wheel with animation off; folder and window interactions;
  staged preset previews; real RHI for generated platforms of every exact
  shape and both baked looks, gizmo, platform drag, end-on arrow, icons and
  pedestals; and, in a disposable Plasma session with the installed layout,
  KILL recovers while Quit and TERM stay stopped through a Plasma restart and
  activation requests.
- Memory: eight audition create/cancel cycles grew the backend by 9.6 MiB
  (unchanged limit 64 MiB), no stale hosts.
- Two canonical exports identical (562 files); every archive member checked
  against the working tree; `makepkg --verifysource` PASS; one-job Release
  package built in 412 s.
- Installed-package harness PASS: 232 payload files byte-identical with
  modes, licensing, hidden-source rendering, 15+15 catalogs, startup with and
  without Quick3D, runtime UI and folder interactions, upgrade from 0.1.1-9
  with configuration recovery, removal with user configuration preserved.
  Earlier runs found a stale pointer target in the harness's folder step (it
  now follows a native panel that settles to its applet's thickness, 92 → 108
  px) and once saw a drop refused by the applet's 1 s backend timeout, which
  did not recur.
- Before the push, the commit was cloned, tagged locally in that throwaway
  clone (no tag in this repository) and passed the tagged-source verifier; its
  export lists exactly the packaged files (562 paths, hashes and modes).
- AUD-09: `main` has no branch protection. That is repository governance,
  outside this package, and was left unchanged. No tag or release was made.

Evidence (untracked): `build-codex-adfix/evidence/` (TASK-001/002/003 closure
notes, logs `91`–`93`) and `build-codex-adfix-0.1.1-10/` (source, package,
harness and owner logs).

Owner checklist (only what automation cannot see):

1. Panel Studio > Panels > General: **Add free panel** (a new circle), set its
   **Content** to Launcher, Apply, and drop a folder from Dolphin onto it.
   Click the folder: its contents stand along the dock, following its curve
   and tilt.
2. On that panel, Panels > 3D > Enable 3D, Apply: a platform in the look's
   colours, icons upright on pedestals. Try Shape (width, bend) and **Edit on
   desktop**: drag the platform itself to tilt and turn it.
3. Pick an opening mechanism in Studio and collapse the panel: it visibly
   closes and reopens.
4. Right-click Arch Dock in the application menu > **Quit Arch Dock**: it stays
   closed until you start it again.
5. The new icon in the application menu and on Panel Studio's window.
6. On a second monitor: Studio opens on the screen of the panel it edits
   (physical cell R-01, not executed here).
<!-- ADFIX_END -->

<!-- AD3D_TASK_002_BEGIN -->
## Generic 3D, Panels > 3D page and desktop 3D editing — AD3D-TASK-002, 2026-10-05

Package **arch-dock 0.1.1-9** from source `669d18ef9e213b13008411108934ad2868804488`
(freeze `d501baa` plus the recipe). Installed on the owner's PC and verified:
the package was installed through the owner's own authentication, the 220
payload files match, `pacman -Qkk` reports 0 altered files, the new backend
runs, Plasma was refreshed and Panel Studio opened. A private configuration
backup (mode 0600) and an installation receipt are in
`~/.local/state/arch-dock/`. Arch Dock's own configuration is byte-identical
after the upgrade; in the Plasma layout only the wallpaper slideshow's current
image and the third-party Panel Colorizer's record of the tray's widgets
changed. The panels briefly re-activated the old backend while files were
replaced; that exact process was stopped before the new one started.

What changed for the owner:

- A free panel with a ring, circle or polygon layout can switch to 3D on
  **Panels > 3D > Enable 3D** without changing its theme. A look without a 3D
  scene of its own stands on the generic 3D platform in its own colours;
  turning 3D off returns the same theme in its own 2D or baked 2.5D renderer.
  Arcs and semicircles stay flat unless their theme brings a 3D platform.
- The 3D page holds every 3D setting: pitch, yaw and roll, scene position X, Y
  and Z inside the panel (desktop position stays on General), scale, field of
  view, thickness, pedestal height, quality, key and fill light, animated
  orientation changes, an optional gentle float, Spacing, Reset 3D transform
  and **Edit on desktop**.
- Edit on desktop shows move, rotate and scale handles on the panel itself.
  Ctrl snaps, Shift is fine, Esc or the right button cancels a drag. Apply as
  Active in Panel Studio saves the edit in one transaction; Cancel restores
  the panel; an interrupted edit is recovered. No application starts from a
  press while editing.
- Reduced motion turns the float and the animated changes off.
- No built-in Panel Preset is relabelled 3D (see known limitations).

Verification (one session, one build job, one test worker):

- Complete configured suite 112/112: 111 in the full serial run and the
  runtime UI gate after its 3D-page test was made to expect 3D where the
  session has it. Log scan: no QML type, reference, binding-loop, import or
  texture errors beyond the intended missing-Quick3D probe.
- Real RHI: transform, roll, input and anchors move together; easing and
  float respect reduced motion; gizmo move, Ctrl snap, rotate, scale and
  right-button cancel with real mouse events; the Blue Ring baked panel
  switches to 3D and back on the 3D page with its theme kept.
- Private Plasma audition matrix: desktop 3D edit with exact Cancel, single
  Apply and recovery after the service is killed mid-edit.
- Two canonical exports identical (537 files, archive SHA256
  `0d7b0f849c2b5a5b726fe33cb2d0b2c003c7531384036a1774df2706de5f9da5`); the
  tagged verifier passes in a disposable clone (no tag in this repository);
  `makepkg --verifysource` passes; one-job Release package built in 381 s,
  SHA256 `5619fbe851b6b5150f80b56f3046445419c68e5e8dea4d5fdbd0a52f26cb8db4`.
- Installed-package harness PASS: 220 payload files byte-identical, licensing,
  hidden-source rendering, 15+15 preset catalogs, startup with and without
  Quick3D, upgrade from 0.1.1-8 with configuration recovery, removal with user
  configuration preserved. A first attempt could not start its interaction
  check because the sandbox hides the project folder, where the test Python
  lived; the rerun used the same Python outside it.
- GitHub's Source gates workflow did not run for the two Task 002 pushes:
  GitHub could not assign a hosted runner during its Actions incident of
  2026-10-05 and cancelled both jobs after 15 minutes without running a step.
  The workflow's exact commands pass on a fresh clone of `669d18e`.

Owner acceptance checklist (not yet done by the owner):

1. Panel Studio > Panels, select the free blue-ring panel > **3D** > Enable 3D,
   Apply: a 3D platform in the ring's colours, icons on it, the theme unchanged.
2. Change pitch, yaw, roll, scene position and scale; the preview follows;
   Apply keeps them, Cancel restores. Reset 3D transform returns the neutral
   pose.
3. **Edit on desktop**: handles on the panel; Move, Rotate and Scale at its
   top; drag them, try Ctrl and Shift, cancel one drag with Esc or the right
   button; Apply as Active saves, Cancel restores.
4. Turn 3D off: the baked blue ring returns.
5. Task 001: crowded semicircle scrolls along the curve, the wheel works on
   the bare platform, folders open on a half circle, theme cards show each
   theme in its own renderer.
6. On a second monitor: Panel Studio opens on the screen of the panel it
   edits (physical cell R-01).
<!-- AD3D_TASK_002_END -->

<!-- AUDIT_CORRECTIONS_BEGIN -->
## Independent audit corrections — 2026-10-05

Source only, on top of AD3D-TASK-001; the installed package is still
**arch-dock 0.1.1-8**. One session, no subagents, one build job, one test worker.

Corrected:

- Panel Studio and Icon Properties open on the edited panel's screen, then the
  pointer's, then the primary screen (AUD-F05).
- Preset cards and Studio messages give plain-language reasons; internal codes
  stay available on hover (AUD-F06). Studio messages wrap, show the whole text on
  hover and can be copied (AUD-F09). The close button has an accessible name and
  tooltip (AUD-F10); a long panel title is elided before the title-bar controls
  (AUD-F11). Spacing explains its two ranges on curved layouts (AUD-F01 follow-up).
- The segment bindings read the segment layout itself, removing the eight
  `TypeError` warnings the native logs carried since 0.1.1-8.
- `build-codex-task-0014/` is untracked (its local copy is left in place); the
  three requirement-mapping files are restored in `docs/task-pack-v3/` with the
  task pack's SHA-256 sums (AUD-F14, AUD-F15); a GitHub workflow runs the
  source-only gates (AUD-F16); the 3D handoff document is current (AUD-F17).

The rendering gate's resource check is repaired, not loosened. A 24-cycle
measurement showed PlasmaShell memory moving within a bounded band, about 557 to
720 MB, with no upward trend, and dropping back within seconds of the last
change. The old single reading compared a transient peak with memory measured
before the first load of any perspective family, so it failed at random (three
of four runs at 146 to 278 MB). The check now takes settled readings (the lowest
over 10 quiet seconds) after a warm-up pass and after 16 further changes, and
keeps its 128 MB limit: memory that is never released still grows with every
pass and still fails. Five uncontested runs passed with growth between -39
and +10 MB, in about 82 seconds of the gate's 120-second budget; one more run
that overlapped a rebuild also passed and is excluded.

Measured, not changed (AUD-F07): Panel Studio's Apply in the backend, offscreen,
median of 15 rounds: 138 ms on the native bottom panel and 163 ms on a free ring
panel (transaction 16 to 26 ms, then two editor snapshots of 61 to 68 ms, of which
about 57 ms resolves the 16 theme cards). An edit's draft projection takes 65 to
83 ms. Plasma's native placement round trips are not part of these numbers, so
the intermittent slow Apply report remains unreproduced.

Recorded in [known limitations](KNOWN_LIMITATIONS.md#panel-studio-presentation):
fixed Studio colours and text size (AUD-F12), the compact small-screen layout
(AUD-F13), and the large-file split after release (AUD-F18).

Owner-only: visual and interaction acceptance (AUD-F03) and the physical
second-monitor and other-GPU cells (AUD-F04, R-01).
<!-- AUDIT_CORRECTIONS_END -->

<!-- AD3D_TASK_001_BEGIN -->
## Source-verified geometry, spacing, folder and theme-card correction — AD3D-TASK-001, 2026-10-05

Source only. The installed package is still **arch-dock 0.1.1-8**; this
correction built no package and installed, tagged and published nothing.

Corrected, each with a regression that fails on 0.1.1-8 source:

- Baked 2.5D artwork fills the platform its icons stand on, and the icons stand
  on the drawn track (the artwork was cropped in natural pixels after being
  decoded at the drawn size; the track's scene offset was applied twice).
- Spacing regulates separation on every curved track in every renderer, down to
  touching at zero; 8 and above keep the even spread.
- An overcrowded open curve shows the entries that fit and moves the rest along
  the curve with the wheel, in order, with no straight tail.
- True-3D icons stand on the platform's own track for every layout shape.
- Fan and Arc folder contents stand on an exact half circle (a half ellipse in
  a short popup) and move along it by wheel, held drag or keys.
- Theme cards resolve each theme with its own renderer through the candidate
  Load applies; a theme with no tier of its own can be loaded over a platform
  theme; cards are drawn in a fixed context at preset-card height.

Verification used one session, no subagents, one build job and one test worker.
The complete configured suite passed on this source, 111 of 111: 99 in the full
serial run and the other 12 in a serial rerun after these corrections.

- Seven lifecycle tests (`wayland-hardening-*`, `session-startup-runtime-test`)
  could not start their private KWin: its socket path under the task build
  folder was 110 characters. They pass with `-DARCHDOCK_TEST_TMPDIR` set to a
  short path. Environment only.
- Four test expectations predated 0.1.1-8 and had not been rerun since: Orange
  declares the mesh tier, the ring layouts, radial collapse and three mesh
  assets; opacity is offered on every surface. `PanelRegistryTest`,
  `PanelWindowCapabilityTest`, `Baked25DAssetTest` and the audition matrix's
  S12 refusal now state the shipped contract.
- The audition harness handed a draft reply to Python as one argument. More
  theme candidates now resolve, the reply passed 128 KB, and it is read from a
  file descriptor instead.
- The runtime UI harness now waits for the new surface and fresh entry
  positions before it sends a wheel to a tier it has just selected.

Native Wayland and RHI gates pass: `rendering-import-smoke` (with the real-RHI
track, spacing and wheel-surface checks for Cyan and Orange),
`window-interaction-smoke`, `folder-interaction-smoke` and
`runtime-ui-interaction-smoke` (wheel on the bare surface both ways and an
empty interior that passes through, on procedural 2D, baked 2.5D and true 3D).

Open, not caused by this correction:

- The resident-memory check at the end of `rendering-import-smoke` is not
  reliable. Unchanged, it failed twice on this source (146.9 and 146.1 MB
  against its 128 MB limit) and then passed with 5.9 MB. Its sample on 0.1.1-8
  renderer code ranged from 87 to 223 MB. Eight-cycle measurements grow at the
  same rate with and without the artwork correction, entirely in anonymous
  memory, and still grow with garbage collection forced every second. The
  growth predates this work and needs a heap profiler to locate; the limit was
  not changed.
- Eight `TypeError` warnings from the segment bindings in `PanelScene.qml`
  appear in the native logs, as they do in the 0.1.1-8 logs.
- Owner visual and interaction acceptance, and the physical second-monitor and
  other-GPU cells, remain the owner's.

Evidence is retained, untracked, in `build-codex-ad3d-task-001/evidence/`.
<!-- AD3D_TASK_001_END -->

<!-- WORLD_DEPTH_PAUSED_BEGIN -->
## Verified installed world-space 3D correction — 0.1.1-8, 2026-10-05

Source verification PASS: nine affected CTests, isolated typed Studio controls
and transactions, and full staged native Wayland/RHI. Icons and themed pedestals
share the 3D platform; depth, input, wheel and held drag match the projected path.
Orange supports a beveled 3D ring without the fallback arc. Orientation,
thickness and elevation join tilt, size and opacity controls. Orange On/Off and
Cancel preserve saved settings; inactive defaults no longer block switching back.
See [source verification handoff](3D_CORRECTION_HANDOFF.md).

Fresh single-job Release package and installed-package gate PASS: 219/219 payload
bytes/modes, presets/startup with and without Quick3D, native UI/folder interaction,
0.1.1-7 -> 0.1.1-8 upgrade/recovery and removal/configuration preservation.
Two independently regenerated canonical source/checkpoint/recipe/checksum sets
match; extracted bytes/modes match the frozen source. Root PKGBUILD pins it.
Source freeze: `78eceedddb9d6c508b592c027c3e49a2fb26feee`. Package SHA256:
`f241db8640aa1cdedc041fcf6d27bc91e8b1c33fea1e3e04d16bc8908ad3e45e`.

Cleanup PASS: disposable `/mnt/F/depth8` removed; package, source artifacts and
verification ZIP retained in `build-codex-depth-motion-0.1.1-8/`. Protected
1044 files remain byte/mode identical; existing 480 core records
remain, zero new core records, zero task processes and zero task dump payloads.
Removed 1006518272 allocated bytes across owned work only.
One session, no subagents, one build job and one test worker. Failed native cycling
and startup attempts are retained with the complete passing repeats; the startup
timeout did not recur under diagnostics. The broad suite was not rerun.

Actual owner PC now runs **arch-dock 0.1.1-8**. Fresh private configuration
ZIP/manifest are mode 0600; Plasma was refreshed and Panel Studio opened.
Installed payload: 219/219 bytes/modes PASS; native pacman Qkk reports zero
altered files. Stable live backend executable SHA256:
`d7319b38bfa47d249950a70f497aea7e79815cf78d749db04d629379fa77f497`.
Saved panel user settings are preserved; the only Plasma configuration change
is its slideshow's current wallpaper image. Private installation receipt:
`/home/aivars/.local/state/arch-dock/installation-0.1.1-8.json`.
Final cleanup audit: protected 1,044 files unchanged, original 480 core records
preserved, zero new core records, zero task processes/dumps, owned scratch gone.
The owner's visual/interaction acceptance remains pending. To test Orange 3D,
select that free panel, enable **Panels > Appearance > 3D rendering** and Apply;
tilt/orientation/size controls are on Layout, thickness/elevation/opacity on
Appearance, and automatic rotation on Animations. Wheel and platform drag
provide manual rotation. Existing saved renderer preferences are preserved.
Intermittent slow Apply remains unreproduced. The version-specific records
below are historical.
<!-- WORLD_DEPTH_PAUSED_END -->

<!-- FOLDER_PATH_CURRENT_BEGIN -->
**Previous verified correction — 2026-10-04: application 0.1.1; Arch package 0.1.1-7.**

Fan and Arc folder contents follow a compact invisible curve with wheel or
held-pointer dragging. Folder scrollbars and selection boxes are removed; original
glyphs, names preference, keyboard navigation and reduced motion remain. Free-panel
popups measure the clicked anchor's current screen when opening, select the side
with more space and fit that space before native Wayland placement.

Appearance now explains a plain 2D surface and offers **Choose a 3D theme**.
**Panel Themes / Skins -> Cyan Mesh Platform -> Load -> Apply** selects an existing
compatible theme; its existing 3D switch/quality and Layout tilt controls remain.
No arbitrary mesh-depth control was added. Slow Apply was not reproduced: read-only
renderer/Studio snapshots measured approximately 15/80 ms; these are not Apply timings.

Pack integrity 174/174 PASS. One-job build and six focused QML checks PASS;
seven Studio QtTest cases PASS, including the 3D route, native/free Apply/Cancel,
names, motion and tilt. Final folder regression PASS. Native Wayland five-layout,
two-host folder matrix PASS (53.88 s), including
screen bounds, transparency, names, 48-item wheel/held drag and no accidental launch.
The complete 111-test suite was not rerun for this bounded QML correction.

Installed package gate PASS (154.67 s):
216 payload bytes/modes, licensing/resources, optional 3D startup, actual installed
Studio/folder interactions, native 0.1.1-6 -> 0.1.1-7 upgrade, recovery and removals
with private configuration preservation. Earlier failed native placement attempts
and setup diagnostics are retained; no acceptance assertion was weakened.
Post-show window movement did not fix the native failure. Measuring the current
anchor and sizing before native placement passed the unchanged bounds assertions.

Source freeze `366f9f25be4699eaf084acee56db8f55ed7f44f2`; 527 source files/528 regular archive members.
Two exports and independent four-artifact regeneration, extracted bytes/Git modes,
ownership/epochs, GPL/reference exclusions and exact root recipe pin PASS.
Source SHA-256: `9a47ee361acacd088157485953de040c4be086d6bb6141957cb4968602c05869`.
Package SHA-256: `847a85c88d19d10f690667d132999888c8174d89f56a036b0a535e2be6749755`.
The fresh one-job Release compilation was reused after proving compiled/embedded
inputs identical. Unmodified native makepkg/CMake packaging produced the final
package; 215 payload files matched the previous package exactly and only the
standalone FolderExpansionHost.qml changed. Disposable source/build extracts were
removed and original checkout/Debug paths masked for installed verification.

Owned cleanup PASS: 1,869,230,080 allocated and
1,785,329,062 apparent bytes removed. All 999
protected historical files retain identical bytes/modes; all 478
baseline core identities remain, zero new core records, zero task dump payloads
and zero task processes. Compact evidence and exact source/package artifacts remain
in `build-codex-path-motion-0.1.1-7/`. One session, no subagents, one build job and
one test worker throughout.

Owner PC runs verified **arch-dock 0.1.1-7**: 216/216 payload bytes/modes, native pacman Qkk (325 files, zero altered), stable D-Bus owner/live installed executable and Panel Studio startup PASS. Saved panel user settings are preserved. Free panel 5 had no live desktop applet or backed-up desktop host before the update; recovery corrected only its stale ownership IDs/token/state/error and incremented the settings revision. Icons, appearance, position and all other panel values remain unchanged. Configuration differences are recorded in the private installation receipt; the fresh configuration ZIP/manifest remain mode 0600. Plasma was refreshed to reload the corrected widget code.

Historical version-specific checkpoints follow. The 0.1.1-7 record above is the previous installed checkpoint. The existing v0.1.0 tag/publication are untouched; no new release was published.
<!-- FOLDER_PATH_CURRENT_END -->

<!-- FOLDER_CONTENTS_CURRENT_BEGIN -->
**Historical verified owner correction — 2026-10-04: application 0.1.1; Arch package 0.1.1-6.**

Folder contents now unfold from the clicked rendered icon in KDE's native
anchored popup, with no themed Dialog background or opaque Pane. The existing
AppletPopup role, focus/deactivation, guards, selection revalidation and
five layouts remain. Dense Fan fits one vertical scroll axis; wheel up/down
and held pointer dragging scroll without opening a child. Arrow navigation
keeps the selected child in view. Labels are on by default; **Panel Studio ->
Panels -> Behavior -> Always show folder item names** saves through the existing
Apply/Cancel transaction, model/schema, renderer projection and persisted record.
Names off retains hover labels. The 48-item cap, original glyph/style/tile path,
scrollbars, horizontal overflow for applicable layouts, empty/unavailable notices
and reduced motion remain. Hidden close resets the explicit opening animation
immediately, so rapid reopening unfolds from the icon again.

Fresh one-job Debug/Quick3D build PASS (1508.93 s),
with the final incremental rebuild PASS. Six focused model/schema/transaction,
Studio, geometry and folder checks PASS. Complete final-source CTest
**111/111 PASS**, 53 serial bounded batches,
601.97 s summed batch wall time; zero failed/skipped/missing
names and all 644 tracked input bytes unchanged.
Four native Wayland gates PASS (170.47 s): actual
rendering, windows, folder/segment/status interactions and Studio/panel controls.
QML scan: zero unexpected errors; existing deliberate negative diagnostics
are classified in the retained receipt. All checks are self-run corrective
verification; owner visual/physical acceptance remains separate.

Source freeze `332037ba9839e48a858735366bb0000cf0cd1c95`. Two canonical exports, independent
regeneration of all four artifacts, extracted bytes/Git modes, unique checkpoint,
normalized ownership/epochs, GPL and reference-image exclusion PASS:
527 source files/528
regular archive members. Exact root recipe pin PASS.
Source SHA-256: `dff87e9a8145834c5800bf867526be39bfbfc1b445e7af1e071b25013fa96ee3`.
Package SHA-256: `e230ca026631845b387d911199ff690afc8bed7ca21954c6e81ccf7e10396be2`.
Fresh one-job Release/makepkg build PASS (395.16 s).
Installed package gate PASS (154.75 s):
216 payload bytes/modes, 17 asset declarations/eight MIT components,
15+15 preset catalogs/cards, startup with/without optional 3D, actual installed
UI and folder interaction matrices, native **0.1.1-5 -> 0.1.1-6** upgrade,
recovery and removals with configuration preserved. Compiled/extracted source
and the disposable verification clone were removed before installed verification;
the original checkout/debug paths were masked.

The first installed gate stopped when an existing Dolphin drop exceeded the 1000 ms synchronous D-Bus deadline although the backend persisted it. The identical package and unchanged assertions passed on a fresh isolated rerun. The failed attempt is retained; no drop-path production change or acceptance shortcut was introduced. Cold owner-desktop behavior remains part of manual acceptance.

Owned cleanup PASS: removed 1,899,859,968 allocated/
1,854,447,115 apparent bytes of disposable work.
All 972 protected historical files retain identical bytes/modes;
all 478 baseline core identities remain, zero new cores, zero
task dump payloads and zero task processes. 450 compact
evidence ZIP entries and exact source/package artifacts remain in
`build-codex-folder-contents-0.1.1-6/`. One primary session, no subagents,
one build job and one test worker throughout.

Owner PC now runs verified **arch-dock 0.1.1-6**. Actual 216/216 payload bytes/modes, native pacman Qkk, stable D-Bus owner/live installed executable hash, new folder names projection and Panel Studio startup PASS. Owner file modes and all saved panel user settings, entries, appearance and position are preserved. Configuration bytes changed: free-4 had no actual desktop applet before the update and its stale host association is now correctly marked detached; unrelated Panel Colorizer cached inventory and slideshow current-image keys changed during desktop refresh. No other keys or panel user values changed. The fresh private ZIP/manifest remain mode 0600. Plasma was refreshed to reload cached Arch Dock widget code.

The historical v0.1.0 tag and its published assets are untouched. No real new tag/publication occurred. Final clean Git/live remote/owner receipts are in local STATE.json.

**Preserved historical checkpoints follow. Their bodies and original version-specific outcomes remain unchanged; the 0.1.1-6 record above is current.**
<!-- FOLDER_CONTENTS_CURRENT_END -->

> **Status authority:** This file is the sole current-state source of truth for
> the repository. The architecture requirements are authoritative in
> [MASTER_ARCHITECTURE_AND_IMPLEMENTATION_PLAN.md](MASTER_ARCHITECTURE_AND_IMPLEMENTATION_PLAN.md).
> Older progress and audit narratives are historical evidence, not current
> implementation claims.

<!-- AUD_01_02_CURRENT_BEGIN -->
**Current verified candidate — 2026-10-04: application 0.1.1, Arch package
0.1.1-5; AUD-01 AND AUD-02 CORRECTED.**
Starting audited clean main: `333fbc2aa8c906523a14a5cf1d168fbe45a91013`; starting owner package 0.1.1-4.

Current-facing package prose now follows this record; exact install/upgrade
commands use 0.1.1-5. Historical checkpoint bodies below remain unchanged.
IconScene computes mask failure against the current resolved URL and remembers
failed URLs locally. Its Image source remains independent of fallback state,
removing the self-clearing binding loop. Missing/corrupt -> valid -> broken ->
plain -> valid transitions recover in the same scene/Image; current broken
masks still fail closed without losing the original glyph. Other asset errors,
resolver behavior, Icon Tiles, overrides and existing panel controls are retained.

One-job Debug/Quick3D-ON build PASS (1315.76 s).
Focused style/renderer/native gate **11/11 PASS**. Complete configured CTest
**111/111 PASS**, 53 serial bounded batches,
571.02 s summed batch wall time, zero CTest skips or
missing names; all 644 tracked input bytes unchanged.
Four native Wayland gates PASS (151.85 s), including mask recovery,
real 2D/3D glyphs/tiles, drops, scrolling/arrows, rotation, position and collapse.
QML scan: zero unexpected errors; six known non-mask negative-fixture diagnostics.
Mask negative cases stay in their dedicated native log with strict shader,
texture, binding and import guards.

Source freeze `fd23810f156b7303e634c2533d421dd414e13d12`. Two independent canonical exports and all
four regenerated artifacts match byte-for-byte; extracted 527
source files/528 regular members, normalized epochs/ownership,
Git modes, GPL and reference-image exclusion PASS. Root recipe is the exact pin.
Source SHA-256: `22124187d0014e50064fb838e4782aaf9280e3c518f4b6fc9146ef640c3c57d8`.
Package SHA-256: `59708bab963c43eaa667019029ee83a97f2f3ddb8431692bf8eb99a11e1eee55`.
Fresh one-job Release/package build PASS (393.70 s).
Installed gate PASS (99.43 s): 216 payload files,
17 asset declarations/eight MIT components, 15+15 catalogs/cards, startup with
and without 3D, installed mask/UI/glyph tests, 0.1.1-4 -> 0.1.1-5 upgrade,
recovery and removals with configuration preserved. Compiled/extracted source
was removed before verification; original checkout/debug paths were masked.

Owned cleanup complete: final root removal freed 1,667,784,704
allocated/1,639,671,345 apparent bytes, in addition to earlier
compiled/export disposal. 263 compact ZIP entries and exact source/package
artifacts remain in `build-codex-aud01-aud02-0.1.1-5/`. All 956 historical files
are byte/mode identical; all 478 core identities remain, zero new core records,
zero task dump payloads and zero task processes. One primary session; no subagents.

Owner PC now runs verified **0.1.1-5** after a fresh private configuration backup. Actual 216/216 payload bytes/modes, native pacman Qkk, stable D-Bus owner/live executable hash and Panel Studio startup PASS. Both configuration files are byte-identical and changed logical keys are empty. No active Arch Dock applet/integration module required a Plasma-wide refresh; only the backend was restarted. The previous binary reactivated during package installation; its exact UID, D-Bus owner, PID/start identity and old executable hash were verified before stopping only that process. D-Bus activation then loaded the new installed hash and remained stable through Panel Studio startup.
Final clean Git/remote/owner receipts belong to local STATE.json. Owner visual
and physical acceptance and proposed v0.1.1 publication remain separate;
historical v0.1.0 and its six assets are untouched.
<!-- AUD_01_02_CURRENT_END -->

## Historical verified checkpoints

<!-- PANEL_MOTION_CURRENT_BEGIN -->
**Latest verified boundary — 2026-10-04: PANEL CONTROLS AND MOTION VERIFIED; OWNER PC UPDATED.**
Starting main was `08e24ce7b32bcc057dc62c7d41d2697f563ef724`.

Panels tabs now have bounded navigation arrows alongside natural wheel scrolling.
Unattempted placement/visibility observations are neutral and remain unverified;
actual failures/fallbacks still produce diagnostics. Animations exposes the
existing collapse/reveal mechanisms, triggers, delays, duration and saved
Open/Close actions. Default procedural panels now declare their implemented
horizontal/vertical collapse. Free radial panels turn clockwise/counterclockwise
with vertical wheel input; optional continuous rotation and its Studio preview
use the existing controller. Input/glyph geometry follows the same angle.

General exposes free X/Y, using the existing ownership-checked desktop-container
command, live geometry read-back and rollback to the actual previous pose.
Resizing precedes positioning to avoid a Plasma relayout replacing the move.
Layout exposes perspective tilt for compatible baked or actual 3D themes,
through the existing parameter maps and renderer. Theme tilt bounds, native/free
authority, original glyphs, future opaque map values and reduced-motion guards
are preserved. Public operation steps are in [INSTALL.md](INSTALL.md).

Complete one-job Debug/Quick3D-ON build and final **111/111
configured CTests PASS**, 590.96 s for the passing batches across
37 serial batches; zero final skips/missing names. All four native Wayland gates
PASS in 146.34 s: actual tab/wheel controls, 2D/3D rotation,
owned free move/read-back/rollback, hover open/close, drops and glyphs. Real RHI
captures prove changed 3D tilt pixels with unchanged logical input geometry.

Earlier failures and diagnostics remain in the evidence: Fusion scrollbar
coverage of an arrow, the obsolete procedural-collapse rejection fixture,
profile resize/move ordering, a missing task capture directory, an early bounded
drop NoReply and one final private startup scripting timeout. Diagnostic tracing
also polluted captured readiness/log scans; uninstrumented final gates pass.
No drop/startup timeout or acceptance assertion was weakened. The initial source
verifier refused local tool settings from an isolated-HOME developer export;
canonical exports were regenerated from the clean frozen tracked checkout.

Source freeze `d1cb20a6f533e044e37c37170a3275b51cc17eae`; two canonical exports are byte-identical. Disposable
annotated verification, actual extraction, 527 source files/528 members,
bytes/modes, GPL and reference-image exclusion checks PASS. Real v0.1.0 is
unchanged. Source SHA-256: `c53bd92345d29ba3325c48cac5894853650523acc737bacc3623bce524c42642`.
Package SHA-256: `fb31f07927691614b9199e33c9f550ae0e79d3ee7de94c1b6d368cb0241c13f9`. Fresh one-job Release/Quick3D-ON **0.1.1-4** and native
installed gates PASS: **216/216 payload files**, licensing/resources,
15+15 catalogs/cards, startup with/without 3D, real installed UI, 0.1.1-3 ->
0.1.1-4 upgrade, recovery and removals with saved configuration preserved.
Compiled/extracted source was removed before installed gates; checkout/build
paths were masked. Gate wall time: 94.26 s.

Owned cleanup PASS: disposable build/venv/fixtures removed
(1,775,763,456 allocated bytes,
1,742,262,560 apparent bytes at final disposal).
483 compact evidence entries and canonical source/package
receipts remain under `build-codex-panel-motion-0.1.1-4/`. All **941 protected
historical files** remain byte/mode identical, including prior Icon Tiles STATE.
All 460 baseline coredump journal identities remain. The one blocked test-probe
abort is retained as a journal record; its exact system dump and DrKonqi metadata
were removed with diagnostics retained. Seventeen new records from concurrent
Nexees work were identified by cwd/environment and preserved. No task dump
payloads or task processes remain; corrected installed gates added no task crash. One primary serial session; no subagents.

Owner PC now runs verified **0.1.1-4** after a fresh private configuration backup. Actual 216/216 installed payload bytes/modes, pacman Qkk (325 files, zero altered), stable new D-Bus owner/executable hash, the new projected settings and `arch-dock --settings` PASS. Both Arch Dock and Plasma configuration files are byte-identical, with no changed logical keys. No active Arch Dock applet or loaded integration module needed a Plasma-wide refresh; the verified backend was restarted and Panel Studio is open. Desktop activation briefly restarted the old mapped executable during package installation; the post-install restart was accepted only after its live executable hash matched the new package. Candidate closure was committed/synced at `e364a1729030319d38221a70a0473b461890bf97` before this update. The final operational Git receipt belongs to local STATE.json.

Owner visual/physical acceptance remains separate from private Plasma evidence.
No new real tag/publication was performed in this correction.
<!-- PANEL_MOTION_CURRENT_END -->

**Previous verified boundary — 2026-10-04: ICON TILES IMPLEMENTED AND VERIFIED.**
The previously unavailable Icon Tiles page now edits the selected panel's tile
visibility default, style/custom appearance, five shapes, fill/opacity and border.
Draft preview, Apply, Cancel and persisted reload use the existing settings
transaction. Explicit per-entry visibility takes precedence; original application
and folder glyphs, logical hit regions and panel geometry are preserved.

Six validated panel fields travel through the typed model, persisted settings,
profiles, runtime configuration and preview. Custom tiles use native Qt Quick
shapes in 2D and the same alpha texture behind the original glyph in true 3D.
Default style rendering is preserved. Tile edits mark preset lineage customized.

Fresh one-job Debug/Quick3D-ON build and all **111/111 configured CTests PASS**
in 588.98 s across 37 serial batches, with no CTest skips or missing
names. All four native Wayland gates PASS in 138.65 s, including real
Studio controls for native/free records, Cancel/Apply/reload and custom 3D tile
color/shape/visibility pixels. Earlier fixture failures and their corrections
remain in the evidence: visual-tree delegate lookup, actual ComboBox keyboard
activation, waiting for a completed Kirigami scroll step, and waiting for the live
drop area after re-enabling drops. Acceptance assertions remain in place.

Verified source freeze: `f51f239c83fd7667f71ce0351887f80f2921c844`. Two canonical exports
are byte-identical; disposable annotated-tag verification, actual extraction,
527 source files / 528 regular members, bytes/modes, GPL and reference-image
exclusion checks PASS. Only the eight reference-rights documents/original recipes
are included from source-samples. Real v0.1.0 was not changed by this pass.
Source SHA-256: `71dfcb9ea8cd43a9d9c7aa74fb75d950730db785e7a40518c63a1db7c0186d66`.
Package SHA-256: `0f632369f5f0a8131b62d7fd60a3f22226e79b87537453532a34305520ab0f31`.

Fresh one-job Release/Quick3D-ON package **0.1.1-3** and actual installed gates
PASS: **216/216 payload files**, bytes/modes, complete licensing/resources,
15+15 catalogs/cards, installed startup with/without 3D, real installed UI,
0.1.1-2 -> 0.1.1-3 upgrade, configuration recovery and both removals with saved
configuration preserved. Compiled/extracted source was removed before these gates;
five embedded development fallback paths are recorded, and installed behavior
passes without those paths. Installed-package gate wall time: 83.47 s.

Owned cleanup PASS: final disposable tree removed (1,730,564,096 allocated bytes,
1,700,625,523 apparent bytes); 162 compact evidence entries plus canonical source,
package and payload/closure receipts retained locally under
`build-codex-icon-tiles-0.1.1-3/`. All **928 protected historical files** are
byte/mode identical. All 460 baseline coredump journal identities remain, with
zero new dump records, task dump payloads or task processes. One primary serial
session was used; no subagents. Operational Git closure and owner PC update are
recorded separately from the source freeze. Source/candidate closure was committed
and synced at `2c4c0d81822120c7cc98ace3fefc30879aa6a1d3` before the PC update.

Owner PC now runs verified **0.1.1-3** after a fresh private configuration backup.
Actual 216/216 installed bytes/modes, `pacman -Qkk` (325 files, zero altered),
stable new D-Bus owner/executable hash, all six new tile editor fields and
`arch-dock --settings` PASS. Both owner Arch Dock and Plasma configuration files
are byte-identical, with no changed logical keys. No active Arch Dock applet or
loaded integration module required a Plasma restart; the verified backend was
restarted and Panel Studio is open. Post-update audit still preserves all 928
historical files and 460 baseline core journal identities, with zero new dumps.
The private backup/installation receipt and final operational Git closure are
recorded in the local candidate STATE.json. Owner visual/physical acceptance
remains separate from the private Wayland evidence.

**Previous verified boundary — 2026-10-04: FIRST OWNER-OBSERVED RUNTIME/UI ISSUES
CORRECTED AND VERIFIED. Starting main `f7b72859b5410f57669c5c56dbda1dfd2861706b`;
finalized source `85614f7f6ffed1bdba73528483b5e1089ba53f2f`. One-job complete build,
22/22 affected CTests, fresh full 110/110 configured CTests, final 4/4 native
Wayland CTests and actual Release-package installation gates PASS. Application
0.1.1, package 0.1.1-2. Owned cleanup PASS; final operational Git closure and
owner installation receipts are recorded separately from the source freeze.
Owner PC now runs verified 0.1.1-2; Panel Studio is open.**

The owner resumed the synced pause checkpoint `cd05eb39ff3027e8c4ed8074fadb8a1b9c5c9b46`.
The requested interruption at 79%, exit 130, was followed by successful completion
of every target. Fresh full CTest command wall time is 533.02 s (532.89 s summed
CTest-reported durations), zero failures/skips/missing names. Package-only harness
extensions came afterward; final affected native rerun is 4/4 in 131.60 s.
The source exporter was rerun after the recipe bump: 1/1, 6.58 s, all 11 groups.

Native checks exercise real GTK Wayland URI/application/folder drops, drop
receipts and backend commits, deduplication/refusals, internal pointer reorder,
native/free ownership, original folder glyphs and every launcher row in 2D/3D.
Production Qt events cover raw pixel/angle deltas; KWin EIS covers real vertical,
horizontal and Shift-wheel delivery without changing SpinBox/ComboBox values.
This does not establish owner Dolphin gestures or physical touchpad/GPU acceptance.
The owner's initially Empty free-2 panel is preserved; Empty deliberately shows
no launchers and now truthfully directs the owner to Launcher/Hybrid.

The first full-suite attempt caught source focus/readiness after a refused drag
fell through to the private desktop. Native KWin activation of the fixture,
exactly one drag start/end and released source fix the fixture without retrying
or weakening drop assertions. Isolated installed checks also required copied
installed theme assets and a Qt-written trusted PNG: native Glycin's nested
sandbox cannot start inside the read-only installed-payload overlay.

Final cleanup found one private PlasmaShell Mesa worker dump after passing
interaction assertions. Final private shell disposal now reuses the existing
lifecycle harness's SIGKILL path; ordinary restart semantics are unchanged.
All four native checks passed again with no new dump. Diagnostics are retained;
only the exact 31,394,377-byte task dump was removed. All 458 baseline journal
identities remain. One older payload independently became missing, consistent
with native two-week retention; the deletion actor was not established.

Two exports from the clean finalized source are byte-identical. Exact annotated
tag verification used only an owned disposable clone; real v0.1.0 is preserved.
Source audit: 525 source files / 526 regular members, canonical modes, normalized
ownership/order, matching commit/tar/gzip epochs, complete GPL and excluded
reference images. Source SHA-256:
`daab73ef0dcd0f5fb940762a3e89f6ce7d346c0c95ff55ee8a8556a7e4c03607`.
Release package SHA-256:
`a5020f57699660f5f1e2e5caf1179412cd93047d73f0b244263db1c147726d0e`.
Root PKGBUILD matches the exact canonical recipe. Prior 0.1.1-1 hashes below
are historical and STALE for this corrected candidate; a future v0.1.1 source
tag must use the new finalized source checkpoint above.

Fresh one-job Release/Quick3D-ON/BUILD_TESTING-OFF package build passes. Compiled
and extracted source were removed before native installed checks. Those checks
pass 215/215 payload bytes/modes, full GPL/MIT notices, all 17 asset declarations,
eight MIT components, 15+15 catalogs/cards, installed startup with/without 3D,
real installed UI matrix, 0.1.1-1 -> 0.1.1-2 upgrade, configuration recovery,
both removals and byte-preserved user configuration. The UI matrix masks source
and original build and explicitly copies test probes/UI fixtures; executable,
applet, shared modules and themes are installed payload bytes.

Owned cleanup removes 2,349,432,832 allocated workspace bytes plus the exact
private dump. 243 compact evidence entries and the canonical candidate remain
in `build-codex-first-runtime-ui-0.1.1-2/`; private evidence ZIP is mode 0600.
912 protected older files retain bytes/modes. No task process or dump payload
remains. STATE.json records final Git parity, cleanup and subsequent owner
installation status. The owner upgrade was performed after commit/sync and a
new verified private two-file backup: native pacman 0.1.1-1 -> 0.1.1-2, actual
215/215 installed bytes/modes and pacman Qkk PASS, new running backend executable
hash matches the package, normal D-Bus activation and Panel Studio launch PASS.

The owner explicitly approved the broader Plasma refresh. KDE's detached
refreshCurrentShell replacement aborted in a libtaskmanager icon-read thread
(QPixmap without live QGuiApplication). Starting the installed managed
plasma-plasmashell.service restored the desktop; the backend was reactivated
afterward. Exact native cause is unproved; the trace and successful workaround
are recorded. Only the resulting identified system dump, crash dialog/debugger
and matching DrKonqi cache were cleaned; diagnostic evidence remains.

Arch Dock configuration stayed byte-identical. Native Plasma refresh changed
only panelWidgets cache and slideshow current-image state; all other logical
Plasma configuration keys match the backup. Current free-1/free-2 records are
detached, and free-2 remains Empty. No hosted Arch Dock widget currently exists
on the owner desktops. Installed widget bytes are available to a newly hosted
panel; no live-widget glyph acceptance is claimed. For actual drop testing use
Panel Studio's existing free-panel creation path and choose Launcher/Hybrid.
Owner desktop/Dolphin/physical input acceptance remains manual.
No new real tag/publication was performed in this runtime pass.

**Historical previous boundary — 2026-10-04: RC-03 exact artifact verification, RC-04 canonical
modes and GPL-3.0-or-later licensing correction PASS. Finalized 0.1.1-1 source,
package, installed licensing and owned cleanup gates PASS. Candidate prepared;
new real tag/publication NOT EXECUTED.**

The latest supplied independent audit covers `b6fb0b472d9ea7428494239102a0877b591755eb`,
reports zero new runtime defects and closes AD-04-R1 and RC-02. Actual clean
starting main was `4d65678d53dd5d0e9f388bbda6bf43117427b1ea`; its newer publication
closure is preserved. This pass does not reopen production C++ or QML behavior.
The fixing agent's reproductions and checks are corrective verification,
not independent closure review of RC-03/RC-04.

The verifier independently regenerates archive, external checkpoint, PKGBUILD
and SHA256SUMS from clean finalized source and requires exact bytes. Semantic
checks remain as defense in depth. Git 100644/100755 exports as 0644/0755;
developer-only inputs use deterministic executable intent. All **11** exporter
unittest groups pass, including 17 artifact-tampering subcases, repaired pins,
tag/dirty controls, namespace/symlink checks and all eight required tracked
permission variants with identical four-artifact exports.

Application **0.1.1**, Arch package **0.1.1-1**, uses exact finalized source
commit **`96f0e4f60d024b5cb1a44af1402401656ded1372`**, epoch **1791069742**.
Annotated verification tags existed only in an owned disposable repository.
Two exports, including a tracked catalog at checkout modes 0600 and 0666, are
byte-identical across all four outputs. Complete real extraction verifies
**521 source files / 522 unique regular members**, canonical modes, one root
checkpoint without descendants, normalized ownership, deterministic order and
matching tar/gzip epochs. LICENSE and the GPL declaration are included;
reference images are absent.

Final source SHA-256:
`d76c9e45b30123f9064fca3837207b77e9f82f83d21304c9bae1069ba7fff525`.
Final package SHA-256:
`22b44078a8e9b9cbe95e81a51da590d3dcbcc43df25a0c80bc17d63f2ec2cb7d`.
The root recipe matches the exact canonical generated recipe for this source.
An eventual real v0.1.1 tag must target this tested source commit, independently
of main's later operational-documentation and recipe-pin closure commit.

The owner selected **GPL-3.0-or-later** for original project work. [LICENSE](../LICENSE)
is the complete official GNU GPLv3 text. All **11 themes and six icon styles**
have audited original-work provenance and GPL declarations. Eight existing
MIT components retain MIT and their complete notice. Unknown-rights references
remain NOASSERTION/redistribution-unknown, reference-only, non-installable and
outside relicensing. The [license matrix](../packaging/LICENSING.md) records each
asset reason and system dependency terms. The 33 changed asset JSON files
contain licensing and necessary digest-pin updates only; artwork/geometry/QML
and reference/visual evidence are unchanged.

Fresh gates pass: source verification, one-job Release/Quick3D-ON package build
**380.51 s**, focused test target build **212.52 s**, affected CTests **5/5**
(**6.97 s**), and scoped native installed gate **27.07 s**. Native checks verify
**210/210** payload bytes/modes against 209 CMake paths plus the package install
notice, complete GPL/MIT notices, 17 original asset declarations, eight MIT
components, **15+15** actual catalogs/cards, QtTest **8/8**, Quick3D-hidden **4/4**,
zero failures/skips, **0.1.0-2 → 0.1.1-1** upgrade, both removals and byte-preserved
configuration. No obsolete paths are expected; the existing absence assertion
is retained. Compiled package source/build and extracted-source fallbacks were
removed first; the owner checkout is masked during installed checks.

Prior runtime evidence is explicitly reused: **102 configured CTest names**,
18 native CTests, 37 lifecycle phases and private installed startup/recovery.
Five affected CTest names are fresh; this is not a fresh full 107-test suite or
new private runtime session. Of 349 prior recorded source/test/harness inputs,
342 are identical; changed inputs are version/license install rules, notices,
asset test license expectations and package license checks. Toolchain/dependency
BUILDINFO matches after removing identity/date/path metadata. **173** previous
package payloads are unchanged, 33 asset JSON files have audited licensing/digest
updates, executable/two documents differ and GPL text is added. No binary
identity or equivalence is claimed.

Focused asset tests initially caught ten stale production-record digest pins
introduced by the licensing edits; those pins were refreshed without changing
artwork or weakening assertions. One stale current version sentence was also
corrected. The earlier passing package was superseded and the source/package
gates were repeated from the final commit; failures and repairs remain archived.
Makepkg's fakeroot diagnostic and source-directory warning are retained;
package root ownership, payload/metadata and native installed gates pass.

Historical annotated **v0.1.0** remains object
`50812852c4dc2726411a1c73452296955852c50a`, targeting
`c3b3a0b7771b313c45f843f49a503b45b0d1ada0`. Its six current asset IDs, sizes,
digests, metadata and release body/timestamps are unchanged in fresh remote
checks. No new real or fixture tag exists on main or the remote.

Owned `/mnt/F/ri.poxzomwj` was removed, including disposable repository/tags,
builds, extractions, superseded packages and fixtures. Measured cleanup removed
**310,685,696 allocated bytes / 292,351,197 apparent bytes**. All **61** protected
prior files and **135** pre-existing core records are preserved; no task-owned
process or core remains. Twelve deliberate candidate/evidence files remain
under `build-codex-release-integrity-0.1.1/`, including a separate
`RELEASE_SHA256SUMS` so the exporter's one-entry SHA256SUMS stays canonical.
`STATE.json` and the local ZIP record final Git commit/sync and cleanup proof.

R-01 physical observations remain **NOT EXECUTED**. R-02 records the completed
GPL decision and prepared next candidate; new v0.1.1 tagging/publication require
separate later authorization. R-03's historical Mesa-worker mechanism remains
unproved and teardown a mitigation. R-04 retains independent finding provenance
and corrective-check labels. The external artwork sample remains unexecuted
without its archive. The supplied assignment truncates mid-section 24; its
missing remainder was requested and not received, so these results cover the
provided requirements.

**Historical previous boundary — 2026-10-04: RC-01 tag-matched source/package verification
PASS; RC-02 current public prose corrected. OWNER-APPROVED ASSET REPLACEMENT
AND FINAL REMOTE PROVENANCE VERIFICATION PASS.**

The pass started on clean `main` at
`29e9f22e32d8381d95b0d7ca81c4e7fde1c57281`. The supplied separate independent
audit reports zero confirmed new runtime bugs and closes AD-04-R1. Its two
remaining findings concern release identity and current public documentation.
All preceding implementation corrections remain intact.

Application **0.1.0**, Arch package **0.1.0-2**, annotated **v0.1.0** and the
[published GitHub prerelease](https://github.com/aivars11232/Arch-Dock/releases/tag/v0.1.0)
exist. The tag is preserved at
`c3b3a0b7771b313c45f843f49a503b45b0d1ada0`, tag object
`50812852c4dc2726411a1c73452296955852c50a`. Release ID `402697537` was published
at **2026-10-03 21:23:54 UTC**, `draft=false`, `prerelease=true`; it is not a
final/stable/latest release. The owner approved replacing its six assets and
applying the prepared notes. Replacement and final downloads are verified at
**2026-10-04 00:23:09 CEST**; the release was updated at 00:21:58 CEST.
The original publication timestamp, release ID, title and annotated tag remain
unchanged; explicit `latest=false` and prerelease status are preserved.

RC-01 was reproduced: two clean exports of that exact tag were identical
but differed from the original published source. The replacement checkpoint
HEAD equals the tag and its normalized epoch equals **1791062435**. The original
checkpoint used precommit HEAD `5a183b0` and epoch **1791058948**. All 519 source-file byte hashes
match; the catalog has canonical Git checkout mode `0644` rather than the
earlier owner's `0600`. Similar source bytes did not establish tag provenance.
The official path now uses a small release verifier with clean source, exact
annotated tag/HEAD, checkpoint, inventory and digest assertions. The general
developer exporter still accepts approved working-tree changes.

Verified published replacement source SHA-256:
`34abdc7fca9efcc1989a02abb47e774330c6f490c61715a2c82c63ce04295e9c`.
Verified published replacement package SHA-256:
`91db462260602e539beb6e21f18eff0456ae97e70121826491df1b453cd388ea`.
The root recipe pins the replacement source. Do not mix it with the original
archive retained as historical evidence; each asset set has its own matching
recipe/checksums. All six final downloads match reviewed local sizes/SHA-256
and GitHub digests; all five downloaded checksum entries pass. Two new clean
tag exports exactly match the downloaded source. Its checkpoint HEAD/epoch,
real extraction, 519 source hashes/modes, 520 unique members and verification
receipt source/package identities all pass. The remote body exactly matches
the approved notes.
Main's later public-documentation/tooling correction does not change the fixed
tag's historical source documents or the exact reconstructed candidate.

Fresh checks pass: **8 exporter unittest groups**, registered exporter CTest
**1/1**, two byte-identical exports, **519 files/520 unique members**, real
extraction and all hashes/modes/normalized metadata, generated recipe and sums,
native source verification, one-job Release/Quick3D-ON build **385.65 s**,
installed-test target **147.38 s**, scoped installed package gate **27.29 s**.
The latter verifies **209 payloads**, **15+15** actual catalogs/cards, QtTest
**8/8**, Quick3D-hidden **4/4**, upgrade/removal and preserved configuration.
All **349 runtime/CMake/harness inputs**, toolchain/dependencies and **208
resource payloads** match; executable bytes differ. Effective CTest evidence is
**107/107 names: one refreshed, 106 reused**. Prior 18 native CTests, 37 lifecycle
phases and private installed startup/recovery are explicitly **reused results**.
No production runtime/CMake/harness semantics changed or new private session ran.

RC-02 updates README, changelog, known limitations and platform current prose;
[the official generation route](INSTALL.md#tagged-release-source) and
[corrective report](POST_TASK_0045_CORRECTIVE_REPORT.md#rc-01-and-rc-02-release-provenance-closure--2026-10-04)
record the provenance guard and exact old/new hashes. Compact published assets,
approved release notes, cleanup, Git closure and before/after remote proofs belong to
`build-codex-final-release-provenance/STATE.json` and its local log ZIP.
Existing commit/sync authorization applies to the final closure documents.
The owner's subsequent “Approved” supplies section 14's specific authorization
for replacing all six assets and applying the reviewed notes.

R-01 physical acceptance remains **NOT EXECUTED**. R-02 records completed
tag/publication and verified authorized asset replacement, with project-wide
licensing still unselected. R-03 retains the two historical TASK-0044 Mesa-worker faults,
unproved mechanism and teardown mitigation. R-04 preserves the independent
audit's provenance and labels fixing-agent checks corrective verification.
The external artwork-sample subcase remains unexecuted without its archive.

**Previous release-closure boundary — 2026-10-03: AD-04-R1 software correction
COMPLETE; affected source/package verification PASS; R-01 through R-04 recorded.**

The release-closure pass started on clean `main` at
`5a183b0f77bfa35d0ac2a3358951a90b07654697`. The remaining exporter defect
admitted tracked/untracked descendants of its generated root checkpoint,
creating a directory/file extraction conflict. Direct/deep cases were reproduced
with export exit 0 and real extraction errno 21; the original exact-file guard
still rejected both controls. The exporter now reserves the first-component
namespace through a small explicit set, preserving valid nested same-name
files/directories, layout, input bytes and path/symlink safeguards.

Fresh targeted tests and all **6 exporter unittest groups** pass. The registered
checkout exporter CTest passes **1/1**. Two normalized exports are identical:
**519 source files + one regular generated checkpoint = 520 unique members**,
successful real extraction, matching inventory bytes/modes, normalized ownership
and timestamps, digest and recipe pin. Source SHA-256:
`367c3314260bd31ddf268a49ef861472f25b800966f361681f375bf5f8f5b077`.
Root `PKGBUILD` matches the generated recipe and pins this archive.

`makepkg --verifysource`, a fresh one-job Release/Quick3D-ON package build
(428.76 s) and the existing installed-test target build (169.19 s) pass.
Package SHA-256:
`7ef5cd2131bdedd63765c711f8148dd6ea4c7ba42510f8c30ed7970786333bcc`.
Fresh scoped installation checks pass in 27.19 s: **209/209** payload bytes/modes,
native install/upgrade/removal, obsolete-file checks and byte-preserved disposable
configuration; actual **15+15** installed catalogs/cards, QtTest **8/8** and
Quick3D-hidden **4/4**, zero failures/skips. Source extractions and the Release
build were removed first; installed checks also mask the checkout.

Production C++/QML, CMake and runtime harness sources are unchanged. **515 source
records and 349 runtime/harness inputs** match the previous candidate, as do
toolchain/dependency build records and **208 resource payloads**. The executable
digest differs, including its five build-specific development fallback paths;
no binary byte-identity or independent equivalence claim is made. Runtime reuse
rests on source/toolchain/resource identity and refreshed installed checks with
source fallbacks absent. Effective coverage remains **107/107 configured names**:
one refreshed exporter CTest and 106 unaffected results reused. The previous
18 native CTests, 37-phase lifecycle and private installed startup/recovery
are reused; no new full-suite/private runtime invocation is claimed. The
external artwork-sample subcase remains unexecuted without its archive.

R-01 physical second-monitor/connector/scanout, another GPU and owner-desktop
observations remain **NOT EXECUTED**. R-02 tagging and publication are now
separately owner-authorized, in addition to cleanup followed by commit/sync.
Correction commit `c3b3a0b7771b313c45f843f49a503b45b0d1ada0` is synced, with
its clean-tree/remote parity verified. Annotated `v0.1.0` points to that commit
locally and remotely. The
[GitHub prerelease candidate](https://github.com/aivars11232/Arch-Dock/releases/tag/v0.1.0)
was published at **2026-10-03 21:23:54 UTC** with six assets, explicit
`latest=false`, and all downloaded sizes/SHA-256/checksums verified. A
project-wide license remains unselected, with `LicenseRef-Arch-Dock-Unspecified` and existing
component/asset declarations preserved. R-03 retains the two historical
TASK-0044 Mesa-worker disposal faults and their unproved mechanism; verified
teardown is a harness mitigation. R-04 labels these self-run checks corrective
verification, not independent review. Physical acceptance is not inferred
from publication.

The [corrective report](POST_TASK_0045_CORRECTIVE_REPORT.md#ad-04-r1-release-closure-verification--2026-10-03)
records cause, red/green, setup/discrimination and reuse. Fresh compact artifacts
belong to `build-codex-post-task-0045-release-closure/`; its `STATE.json` records
task-owned cleanup and actual authorized Git/tag/publication proof, including
the subsequent documentation closure commit/sync. That closure leaves the tag
on the reviewed correction commit and the verified asset bytes unchanged.
The source checkpoint records starting HEAD `5a183b0` and all 519 approved
precommit inputs; existing exclusions for operational documents/recipe prevent
circular hashes. All 40 preceding protected artifact files are preserved. No dependency
download/install, live-desktop mutation or delegated agent/review occurred.

**Previous specified corrective boundary — 2026-10-03: AD-01 through AD-05
COMPLETE; native, full package and cleanup PASS; committed/synced as `5a183b0`.**

The standalone pass preserves the completed 45-task implementation on baseline
`2889cae61deb4ab4ff255319e64098cc80d9a684`. Recovery journals the verified
restored host IDs/revisions before committing; artwork import/Clear and Studio
propagate persistence outcomes; rejected profile imports clean newly owned
resources while protecting shared/uncertain ownership; the exporter reserves
generated metadata; theme guidance matches implemented optional 3D/presentation.
The complete issue register and executed evidence are in
[the corrective report](POST_TASK_0045_CORRECTIVE_REPORT.md).

The owner approved task-local PySide6 and instructed commit/sync after completion.
Native verification diagnosed and repaired a Canvas GUI-thread stall, asynchronous
preset capture and a throttled 3D frame observation. Existing private harnesses
also clean exact activation waiters and require desktop readiness, using Qt's
direct desktop-service route only in their synthetic session. Production startup
metadata and all mandatory assertions/timeouts remain intact.

Fresh one-job Debug application/test builds and a clean exported-source
Release/Quick3D-ON package build pass. **107/107 configured CTest names** have
applicable passing evidence: **65 refreshed checks and 42 unchanged initial
checks reused** against source/dependency identity. This is not a new single
full-suite invocation. All **18 native CTests** pass for the relevant final
source; the original standalone lifecycle passes **37/37 phases**, 113.08 s.
The offscreen private-KWin row's live counterpart passes in native testing; the
existing external artwork-sample row remains unexecuted without its archive.

Two normalized exports are byte-identical: **519 source files + one generated
checkpoint = 520 unique members**, exact current bytes/modes and normalized
identities/timestamps. Verified source SHA-256:
`539f46e318bba0f6fc6993235cf1fb350176fac9e077c5efb9582ceefa03fc36`;
root `PKGBUILD` pinned it at that checkpoint. Final package SHA-256:
`172a780e95f5bc17ac9c10c69ffbf0c416e1b4cb94068f8895adaa308ae1dfe0`.
The complete original package gate passes: **209/209 installed files**,
**15+15** rendered catalogs, QtTest **8/8** and Quick3D-hidden **4/4**, private
installed startup in both modes, native install/upgrade/recovery/removal and
byte-preserved disposable user configuration. Extracted source was verified and
removed, and the checkout masked, before installed-resource checks.

The current receipt is `build-codex-post-task-0045-corrective/FINAL_STATE.json`,
with final package files in `verified-package-output/` and continuation evidence
in `native-verification-output/`. Twenty deliberate corrective files remain;
ten preliminary files and all 20 older protected artifacts are byte-unchanged.
Task-owned builds, source extractions, Python/cache, diagnostics, private
sessions and fixtures are removed. The owner-authorized source/evidence commit
records closure; its exact HEAD, clean tree and remote parity are verified in
the final receipt after push. No host dependency installation or personal
desktop mutation occurred.

That assignment ended mid-sentence in section 9, so R-01 through R-04 definitions
were unavailable during the preceding pass. The later release-closure assignment
supplies them explicitly, as recorded above. The older blocked `STATE.json` and
preliminary subset receipts remain historical.

**Previous boundary — 2026-10-03: TASK-0045 COMPLETE; verification and cleanup PASS, Git closure owner-authorized.**

TASK-0044 is COMPLETE. Its owner-authorized cleanup documentation was committed
and synced as `9584d204ecfcbf503ccd7e4322ac945424b5d610`
(`Close TASK-0044 cleanup evidence`); HEAD and origin/main matched, with a clean
tree before TASK-0045. The exact approval
`APPROVED: IMPLEMENT TASK-0045 EXACTLY AS PLANNED.` authorized Phase A.
All executable Phase A checks and cleanup pass. After reviewing the result,
the owner instructed `Commit and sync`, authorizing Git closure of the fourteen
approved paths, including three new documents. This commit records that closure;
its exact HEAD, clean/tracked tree and remote parity are verified in the retained
TASK-0045 receipt. Source/package hashes and passing runtime gates are reused.
Physical release observations, tag creation and licensing/publication remain
explicit owner release decisions; task completion does not publish a release.

### TASK-0045 release verification — 2026-10-03

The V3 architecture authority/body, consolidated preset sequence and logical
target structure were refreshed first. README, installation/recovery/uninstall,
changelog, known limitations, platform matrix and release checklist now describe
the verified candidate. The existing native package harness adds an optional
previous-package argument and reuses disposable pacman operations, complete
payload checks and installed migration/backup/restore fixtures. Application
version remains `0.1.0`; package revision is `0.1.0-2`.

The original startup failure was traced to Qt temporary-directory creation
inheriting a read-only task TMPDIR inside the installed sandbox. Supplying the
sandbox's native writable `/tmp` restored configuration migration and startup;
no production configuration workaround was added. The shared lifecycle harness
also resolves proved offline-writer races by pausing only its tracked private
Plasma PID before offline edits, isolates the compositor's native KDESYCOCA
cache, and waits for exact native completion signals within bounded timeouts.
The complete 37-phase run has a 900-second bound; selected matrices retain
their existing shorter bounds. A single sentinel-creation helper takes native
grid geometry appropriate to each existing fixture context. Exact snapshots,
ownership tokens, unrelated-host size/state and completion assertions remain
enforced. These changes reuse the existing harness rather than duplicate it.

One production QML line attaches the legacy control applet's asynchronous reply
callback to `root`, following the existing dock applet's native QObject-lifetime
pattern. This prevents the observed callback from accessing a deleted applet.
No C++, CMake, exporter or project dependency changed. Earlier failures and
focused native Qt/KDE investigations remain archived; passing receipts do not
conceal them or claim that compositor CPU load was eliminated.

A fresh local clone was audited at the baseline, then its inputs were updated
with the approved source bytes. The final audit covers 635 tracked/input files;
117 historical tracked build entries are excluded by the existing exporter.
The source catalog's existing private `0600` mode versus canonical Git/clone
`100644`/`0644` is explicitly recorded, with identical bytes and the original
mode untouched. Task-local PySide6 6.11.2 matches system Qt and reuses system GI.
Fresh Debug/Quick3D-ON configure, six one-job target groups and the final
all-target build passed. After the QML repair, fresh configure and all-target
build also passed (1.60 and 6.36 seconds). Existing configure warnings remain
recorded separately from successful runtime import/rendering evidence.

The full available CTest coverage is **106 PASS, 0 FAIL, 0 skipped**, with one
worker and at most ten light tests per batch; every heavy/private test ran alone.
The final receipt selects 694.78 seconds of passing individual results. All
106 ran after the production QML repair. After the sentinel fixture correction,
the 81 unaffected results were reused and all 25 shared-lifecycle consumers
were refreshed. Three affected checks were refreshed again after parameterizing
the helper; the native commands used by the other passing matrices were proved
byte-identical. This is recorded reuse, not a claim of an additional single
full-suite invocation. Coverage includes all five audition groups, profiles,
100/125/150/200% scales, virtual-output recovery, resources, 2D/2.5D/optional 3D,
windows, folders, segments, overlays, status and UI accessibility.

A separate final **37/37-phase** native/free lifecycle run passed in **659.44
seconds**, using the default Qt render loop and unchanged assertions. It proves
creation/removal/recovery, ownership, exact unrelated native/free host
preservation, placement, visibility, fallback/restoration, conflict handling,
recreation, identities, real private shell/service restarts, content rotation
and idempotent detach. Its final logs contain no callback TypeError,
ReferenceError or binding loop. These are isolated KWin/Plasma Wayland checks
on Radeon 610M hardware with Mesa 26.2.4, Plasma/KWin 6.7.5 and Qt 6.11.2.
They do not claim personal-desktop or physical monitor/hotplug acceptance.

Two independent normalized exports are byte-identical: **518 source files,
519 archive members including SOURCE_CHECKPOINT.json**. Member bytes, modes,
UID/GID and baseline epoch match the manifest. The PKGBUILD is pinned to source
SHA-256 `bc462317d2e43103e2260df50f8e20e93d87944c978a9677452a6b864149dcb5`.
Native `makepkg --verifysource` and one-job Release `makepkg --cleanbuild
--noconfirm` passed; the latter took 368.28 seconds. Package SHA-256 is
`448a854b860b69fc2b35df66a45d0085c64e918baaabf238bd0fa9ebb621d07a`.
The final operational state/checklist documents are excluded from the source
export by its existing rules; all included source bytes remain frozen.

The disposable native package gate passed in **56.77 seconds**. All **209
installed files** match the CMake install manifest, bytes, modes and required
resource coverage on fresh install and upgrade. Installed actual-renderer tests
pass with **8/8** QtTest cases and **4/4** cases with Quick3D masked, including
initialization/cleanup. Exactly **15 Panel Presets and 15 Icon Presets** load
independently and remain immutable. Three installed private Wayland startups
(normal, Quick3D absent and upgraded) prove the installed executable bytes/PID
and unrelated-host preservation. Native pacman `0.1.0-1` to `0.1.0-2` upgrade,
obsolete-payload removal, configuration preservation, migration, future-version
refusal, backup/restore, offline recovery and uninstall all pass. Source trees
were hidden during installed checks; no host-global installation occurred.

The 57 visible schema editor fields, capability gates, runtime consumers and
non-schema actions retain their inspected references and passing UI/runtime
coverage. Those references are review aids; the passing tests and installed
checks provide the executable evidence. Documentation file/link/anchor checks,
shell syntax and `git diff --check` pass. The full acceptance mapping, exact
fourteen-path commit contents and version/tag plan are in
[RELEASE_CHECKLIST.md](RELEASE_CHECKLIST.md#task-0045-release-verification--2026-10-03).
[PLATFORM_MATRIX.md](PLATFORM_MATRIX.md#task-0045-release-regression-checkpoint--historical-2026-10-03)
records runtime observations and exact commands for physical cells marked
NOT EXECUTED because a second monitor/other GPU is absent or the owner desktop
cannot be mutated under this approval. Licensing/publication remains an
explicit owner decision; no executable failure is deferred to another task.

The earlier failed diagnostic setup/teardown produced two attributed native
SIGABRT dumps: private Plasma PID 159706 (QtDBus/libdbus assertion during
profiling teardown) and private Arch Dock PID 171652 (QGuiApplication startup
fatal in the invalid setup run). Their journals, stacks, process attribution
and surrounding logs are retained; the precise internal assertion mechanism
is not presented as established. Both exact root-owned files were removed
through KDE authentication. All 127 pre-existing dump files remain present and untouched by this task,
and no other new dump remains. Final passing gates produced no additional dump.

Final inspection found no task-owned private process. The exact temporary
workarea `/mnt/F/a45.jclt575i`, including clone, Debug/Release builds, task Python,
exports, probes and generated style caches, was removed after verified evidence
retention. Only six package deliverables, three compact verification deliverables
and the final STATE.json remain under ignored `build-codex-task-0045/`.
The verified raw-log archive preserves initial failures and the final successful
receipts; the two diagnostic heaps were removed. All six TASK-0043 package and
four TASK-0044 verification deliverables are byte-for-byte preserved.

At the historical TASK-0045 checkpoint, proposed `v0.1.0` was verified absent
locally and on origin, and commit/sync approval did not create a tag. The later
separate tagging/publication approval and actual correction target are recorded
in the latest release-closure boundary above.
The source-verification baseline remains `9584d204ecfcbf503ccd7e4322ac945424b5d610`.
The final release-evidence commit and remote parity are recorded in the retained
verification receipt rather than embedding this document's own commit hash.
All gates were serial with one build job and one test worker. No sub-agent,
parallel gate, owner-desktop mutation or unrelated cleanup was used.

### Previous completed boundary — TASK-0044

TASK-0043 is committed at
`a5bdd7933591bf75bf030cd144f7c9cea5e7fbae` and COMPLETE. Its exact system-owned
KWin crash dump was removed using the owner's authorized authenticated cleanup;
absence was verified before TASK-0044 planning. Its retained package deliverables
and historical **97/97** gates are unchanged. TASK-0044 Phase A is COMPLETE
with a fresh all-target build and **99/99** CTests. Phase B is COMPLETE with
a green all-target build and **106/106** CTests. The consolidated task is
**COMPLETE**: the owner authorized removal of the two recorded root-owned native
crash dumps, KDE authentication completed, and both files are verified absent.
The fresh final build and **106/106 CTests
passed**, followed by **14/14 affected private runtime checks** after a bounded
disposal-helper correction and a passing optional-3D-absent installed check.
The verified checkpoint is committed and synced as
`96d608a8440ddcb7bb8f886523fc7131b2b53e59`. The earlier
`c225dc6ae0abbeff21425d517546e67831ebc74b` checkpoint remains historical.
This final cleanup changes only closure documentation and the retained receipt;
the passing builds and runtime gates are reused without repetition. The owner
explicitly authorized committing and syncing these three closure documents.
Task cleanup is complete and required evidence is retained in four
deliberate verification files. See the
[TASK-0044 recovery record](#task-0044--configuration-recovery-phase-a--2026-10-02).
Earlier snapshots below retain their historical dates and results.

### TASK-0044 verification and cleanup checkpoint — 2026-10-03

The disposable upgrade logging blocker is resolved by the native Qt
`QT_FORCE_STDERR_LOGGING=1` fixture environment. Phase A's complete fresh build
and **99/99 CTests** passed in bounded serial batches (512.56 seconds summed
batch elapsed times; 512.52 seconds summed individual test times).

Phase B changes in this checkpoint include screen geometry/work-area/DPI
coalescing with profile-transaction deferral, utility-window work-area fitting,
compact scrollable Studio and icon editing, schema field accessibility, real
DockEntry keyboard actions, Canvas mask-image release, bounded generated render
history, idle overlay expiry shutdown, and the duplicate native Item `enabled`
property correction. Narrow checks passed for PanelWindow (including real
resource-backed Studio loading), Studio navigation/contracts, IconProperties,
DockEntry/motion, core accessibility, PanelSkin2D (including image release),
PanelRegistry (including protected references and the 64 MiB history limit),
OverlayModel (including idle/recovery), scene rotation and panel scenes.
The complete Phase B result is recorded below separately from these narrow checks.

`CMakeLists.txt` registers **106 CTests**: the previous 99, one core
accessibility test, and six private Wayland hardening groups. The owner explicitly
overrode the one-correction/one-rerun stopping rule for mandatory TASK-0044 gates:
unclear or pre-existing failures require bounded diagnosis and repair. Builds
and gates remain serial with one build job and one test at a time.

The energy-frame-cyan discrepancy is **Case B: unequal native scene-graph atlas
state**. The original 300x110 RGBA8888-premultiplied captures differed at exactly
one pixel (251,66), red 37 versus 36; green, blue and alpha were identical.
The differing fraction was 0.0030303%, maximum channel delta 1 and mean absolute
channel delta 0.000007575757575757576. Matching item geometry, renderer data,
DPR and frozen animation state and repeated stable captures ruled out timing
and translation. Replaying preceding cards produced A,B,A,A. A native Qt atlas
allocation control removed the difference. Reusing the engine/component while
creating a fresh QQuickWindow per card equalizes atlas construction state and
preserves exact equality and all energy effects. Four separate cyan and green
cards, expected active energy surfaces and cyan-versus-green positive controls
passed in three focused private Wayland runs with the normal atlas.

The original 100% matrix subsequently passed with all 30 cards, browser,
keyboard, Canvas release, native placement and audition checks. Genuine applet
callback errors found by its QML scan were repaired using Qt's explicit QObject
receiver context; the optional acceptDrops boolean is now normalized. The
resources group passed eight audition/cancel cycles with no orphan hosts and
8.37 MiB RSS growth, plus generated-history and idle-overlay regressions.

The 125% native discriminator proved that equal custom bounds of 320 produce
a 320x80 presented panel even when Plasma's raw content-length getter is 174.
The adapter reads fixed length from those native equal bounds; unequal-bound
readback still fails and rolls back. Browser selection failures came from a
pre-layout 121x0 ListView inside an oversized fixture. Actual client sizing,
queued GUI-thread frame notifications and verified click bounds repair that
fixture without relaxing selection or non-mutation assertions.

The matrix now resolves KScreen names from Qt stable identities and explicitly
separates both outputs. It verifies presented native dimensions and output on
all edges, rather than accepting overlapping-output or stored-intent evidence.
Removing the actual audition output exposed a surviving temporary host;
screen reconciliation now reuses the existing journaled cancel/rollback path.
A connected scale change remains ACTIVE as its positive control.

On 2026-10-03 the complete one-job Phase B build and **106/106 CTests passed**
in bounded serial batches (778.28 seconds summed individual test times).
The four scale groups passed at 100/125/150/200%, followed by hotplug/restart,
resources, diagnostics and installed startup. No mandatory test failure remains.

The owner resumed the same approved task from checkpoint
`c225dc6ae0abbeff21425d517546e67831ebc74b`. The fresh final configure used
Debug, Quick 3D ON, one autogen worker and the short task TMPDIR. The earlier
group-5 interruption (exit 143) was an owner-requested pause, not a compiler
failure. Its remaining objects, group 6 and the final all-target build passed.
The complete fresh final **106/106 CTests passed** in bounded serial batches
(778.26 seconds summed individual test times). Installed startup also passed
with the native Quick 3D module deliberately unavailable.

Cleanup inspection then found two native PlasmaShell dumps. Journal CWDs prove
TASK-0044 ownership, and native Mesa worker stacks place the faults after live
assertions completed, during final private-session disposal. The precise Mesa
memory-fault mechanism is not proved. The existing stop/reap helper now uses
SIGKILL only for final private PlasmaShell disposal; in-session restart,
Arch Dock and KWin retain SIGTERM. No live assertion, QML diagnostic scan or
crash reporting was weakened. The focused shortcuts regression passed, then
the all-target build and **14/14 affected private-session CTests passed**
(392.85 seconds summed). The other **92** fresh final results remain valid
because their executable inputs and helpers did not change. Optional-3D-absent
installed startup passed again. No additional task-owned crash was recorded.
The refreshed resource group measured 63,112 to 71,740 KiB RSS across eight
create/cancel cycles: **8.43 MiB growth**, below 64 MiB, and zero stale hosts.

Ordinary cleanup removed `phase-a`, `final`, `energy-evidence`, `test-python`,
`t`, `final-configure.log` and the raw teardown journal export. Process/path
inspection found no task-owned process retaining these paths. All six retained
TASK-0043 package files were checked byte-for-byte against their pre-cleanup
hashes and preserved. Required evidence remains only under
`build-codex-task-0044/verification-output`:

- `VERIFICATION.json`: source/build identity, complete test receipts, environment
  limits, native teardown evidence and cleanup status.
- `gate-logs.zip`: phase/final build and CTest logs, affected refresh, focused
  regressions and private runtime logs.
- `energy-evidence.zip`: original/control PNGs, renderer-state records and
  measured comparisons.
- `SHA256SUMS`: hashes of these three deliberate verification deliverables.

Both archives passed CRC checks and all retained file hashes verified. The
earlier administrator-cleanup boundary is now closed. After the owner explicitly
requested cleanup, `sudo -n rm` required authentication. The existing KDE
authentication agent completed the exact removal through
`pkexec --disable-internal-agent /usr/bin/rm -- <the two recorded paths>`
(exit 0). Both recorded files are verified absent:

- `/var/lib/systemd/coredump/core.plasmashell.1000.c4278a150c7e49efa5be334cee8f3140.12862.1791019615000000.zst`
- `/var/lib/systemd/coredump/core.plasmashell.1000.dd07aa413ed141a3960ee681d1112c26.1478932.1790972240000000.zst`

The verified Git checkpoint is
`96d608a8440ddcb7bb8f886523fc7131b2b53e59`; it matched the local upstream
tracking reference before this documentation-only closure update. The retained
receipt records the completed cleanup separately from the historical post-sync
audit. The original build/runtime receipts and diagnostic archives are preserved;
no passing build, phase gate or runtime check was repeated for this
authentication boundary. The no-diagnostic-artifact completion gate is PASS.
Physical multi-monitor/manual cells remain
**NOT EXECUTED** for the proved environment reasons and exact target commands
in [PLATFORM_MATRIX.md](PLATFORM_MATRIX.md). No global install, personal Plasma
mutation, delegated agent or overlapping gate occurred. TASK-0045 has not started.

**Evidence snapshot:** 2026-09-27 (Europe/Amsterdam). TASK-0036 Phase B has
been implemented under its retained approval and original plan. Both internal
phase gates now pass. Fresh ON, OFF and AUTO builds each passed **67/67 CTests**
after the final corrections, including private runtime fallback, Studio
interaction and service restart. No build or test failure remains in that
matrix. TASK-0036 is **COMPLETE**: the owner committed the verified work as
`80d0820`, and the two OS-managed diagnostic crash dumps have now been removed
under the owner's explicit authorization. Their absence was verified.

TASK-0035 completion is committed as `7b4706e`. The partial TASK-0036 and
TASK-0037 implementations and earlier repairs remain historical checkpoints.
TASK-0037 is **COMPLETE**: all three resumed phase gates pass, with a final
**68/68 CTests** including both private runtime gates. TASK-0038 Phase A is
**COMPLETE**: the bounded provider, panel-aware opening, five shared layouts,
native popup adapter and editor controls pass a fresh build and **71/71 CTests**,
including real native/free folder interaction. Phase B implementation is complete
and its fresh ON build/full **71/71 CTest gate passed (269.13 s)**. The separate
fresh final ON build and full suite passed **71/71 (272.29 s)**. The OFF
application/module build and three focused shared-QML checks passed. Cleanup
is verified. **TASK-0038 is COMPLETE**, committed by the owner as `983e5d7`.
The owner committed the initial TASK-0039 implementation as `4502565` and its
native-concealment repair/blocked checkpoint as `6892c13`. **TASK-0039 is COMPLETE
in the working tree**: both phases and the final current-tree **75/75 CTest gate
pass (285.59 s)**, including all private runtime checks with zero binding-loop
diagnostics. The segment cycle and required test synchronization defects are
resolved. Documentation and task-owned artifact/session cleanup are complete.
The earlier blocked reports remain historical evidence; see
[TASK-0039 final closure](#task-0039-final-closure--2026-09-27).
The [old handoff](TASK-0039_CONTINUATION_HANDOFF.txt) is explicitly retired.
The owner committed the TASK-0039 closure as `3ab470c`.

**TASK-0040 is COMPLETE** (2026-10-01): Panel Preset and
Icon Preset definitions, catalogs, user store, Studio pages and the exact
15 + 15 built-in libraries. A fresh build and the full **80/80 CTest gate pass
(321.17 s)**. See
[TASK-0040 implementation](#task-0040-implementation--2026-10-01). On the
owner's instruction the agent committed and pushed it.

**TASK-0041 is COMPLETE in the working tree** (2026-10-02), resumed from the
committed pause checkpoint `a3a522b`. The phase gate passes **87/87 CTests
(431.70 s)** and the separate fresh consolidated build/full suite passes
**87/87 (427.05 s)**, including all five private native/free audition matrix
groups. Cleanup is verified. Git closure remains owner-controlled. See
[TASK-0041 implementation](#task-0041-implementation--2026-10-02).
The [paused handoff](TASK-0041_CONTINUATION_HANDOFF.md) is historical.

Earlier context, retained because it explains two mislabelled commits: the
session that produced `f61c9ab` began from a tree whose subject `Task33` is
misleading, because that commit carries TASK-0032 Phases C and D rather than
TASK-0033. An independent audit against the consolidated task pack found the
TASK-0032 closure gaps recorded under "TASK-0032 corrective closure" below;
those gaps were closed and TASK-0033 was then implemented, as its own section
describes.

The TASK-0035 figures below come from fresh external Debug build directories;
none reuse the in-tree `build/` or `build-codex-task-0014` directories. Its
runtime evidence uses disposable private D-Bus, virtual KWin Wayland, and
private PlasmaShell sessions. The personal Plasma session was not mutated.
Earlier task sections retain their historical evidence and boundaries.

## Repository state

- Repository root: `/mnt/F/Arch Dock`
- Branch: `main`. The owner authorized committing and syncing the TASK-0041
  paused checkpoint on 2026-10-01. Earlier Git-state entries below are
  historical evidence.
- TASK-0036 implementation baseline:
  `a7f366506315e4009db2332ea8ddc6edc9cdf5ba`, subject `Arch Dock task 38`.
  That subject labels the prerequisite repair, not TASK-0038 implementation.
- Previous continuation `HEAD`: `80d0820b76f9c816be75f19fb7450aab1b5a1f0e`, subject
  `Arch Dock task 36 repair`, committed by the owner. The working tree was
  clean at the cleanup continuation, matching the preceding passing TASK-0036
  matrix. The owner subsequently committed TASK-0037 closure, TASK-0038 Phase A and the
  initial segment parser as `032420afeee8ac2453f4896a57da7c2e60cf213e`.
  That was the TASK-0038 continuation baseline, now historical.
- Previous TASK-0039 continuation entry and unchanged final `HEAD` (historical):
  `45025655bbcd7369b44b07c26549e0be6657f76d`, subject
  `Arch Dock - Complete Arch Dock content systems`. The entry tree was clean;
  the owner's commit preserves the preceding 30-file TASK-0039 implementation.
  The owner then committed that continuation's repair/tests/blocked-result
  documentation as `6892c13`.
- Final TASK-0039 continuation entry and unchanged final `HEAD`:
  `6892c13e7827f4990c71ed2fe49a6462273ccc72`, subject
  `Arch Dock - Complete Arch Dock content systems`. Entry was clean. The
  unstaged changes contain the segment correction, bounded test-harness fixes,
  regression and verified closure documentation. No Git writes were performed.
- `build-codex-task-0014/` is still tracked at `HEAD`. It is a build
  directory committed by mistake in `75232e5` and must be removed with
  `git rm -r build-codex-task-0014`; `.gitignore` now excludes every
  `build-codex-*/` directory so the mistake cannot recur.

### Commit-to-task mapping

Some commit subjects differ from their content, so this table, not the
subject line, records which commit carries which task.

| Commit | Subject | Actual content |
| --- | --- | --- |
| `f30d5fa` | `task22` | TASK-0022 |
| `c55a89b` | `task23` | TASK-0023 |
| `2ed1a91` | `task24` | TASK-0024 |
| `a7f818e` | `task25` | TASK-0025 |
| `c2473ff` | `task26` | TASK-0026 |
| `c857fd7` | `task27` | TASK-0027 |
| `dfb315c` | `task28` | TASK-0028 |
| `a34fbd9` | `task28` | TASK-0029 Phases A to D |
| `ef84d86` | `task29` | TASK-0029 corrective session |
| `8e54b2b` | `TASK29.` | TASK-0029 documentation closure |
| `c9fbbbf` | `task30` | TASK-0030 |
| `c400364` | `task31` | TASK-0031 |
| `026b8b3` | `task32` | TASK-0032 Phases A and B |
| `f61c9ab` | `Task33` | TASK-0032 Phases C and D |
| `b13c1c9` | `Arch Dock Codex task package audit` | TASK-0032 corrective closure and TASK-0033 |
| `197a515` | `Arch Dock task 34` | TASK-0034 Phase A, first part |
| `abc6dfd` | `Implement baked 2.5D ring, octagonal, and arc themes` | TASK-0034 completion |
| `e84e1bf` | `Arch Dock task35` | TASK-0035 Phase A and partial Phase B checkpoint, committed by the owner |
| `7b4706e` | `Arch Dock task 35 full` | TASK-0035 completion |
| `0211331` | `Arch dock task 36` | TASK-0036 partial Phase A; visual-motion failure unresolved, Phase B not started |
| `5f41ced` | `Arch Dock - Record TASK-0036 visual-motion blocker` | TASK-0036 resumed diagnostics and blocked-state documentation; no closure |
| `a7f3665` | `Arch Dock task 38` | Prerequisite watcher/action and fallback-test repairs; green ON suite, no TASK-0038 folder/segment implementation |
| `80d0820` | `Arch Dock task 36 repair` | TASK-0036 Phase B, final texture-lifetime repair and passing ON/OFF/AUTO matrix; administrative cleanup subsequently verified |

The TASK-0036 checkpoint contains the previous session's 29 changed files,
956 insertions and 64 deletions. It does not close that session's BLOCKED result.
- Codex did not stage, commit, push, globally install, or mutate the personal
  Plasma session.

## Inspected platform

- Arch Linux, rolling release
- Kernel `7.2.6-arch2-1` for the TASK-0036 resume
- KDE Plasma and KWin `6.7.5-1`
- Runtime verification: private virtual KWin Wayland and real PlasmaShell applets
- Qt base `6.11.2-3`
- Qt Declarative `6.11.2-2`; optional Quick3D `6.11.2-1`
- KDE Frameworks Core Addons, Kirigami and KIO `6.30.0-1`

These versions describe the inspection and verification host. TASK-0028 and
TASK-0029 used external build directories and disposable staged private
sessions; neither task globally installed, restarted the live PlasmaShell, or
ran Arch Dock against the personal desktop session.

## Documentation authority map

- Architecture and implementation requirements:
  [MASTER_ARCHITECTURE_AND_IMPLEMENTATION_PLAN.md](MASTER_ARCHITECTURE_AND_IMPLEMENTATION_PLAN.md)
- Current implementation status: this file
- Preset contract: [PRESET_SYSTEM_SPEC.md](PRESET_SYSTEM_SPEC.md)
- Target repository structure:
  [TARGET_STRUCTURE_TREE_V2.md](TARGET_STRUCTURE_TREE_V2.md)
- Release gates: [RELEASE_CHECKLIST.md](RELEASE_CHECKLIST.md)
- Theme Package v2 normative contract:
  [THEME_PACKAGE_V2.md](THEME_PACKAGE_V2.md)
- Source sample provenance and installation boundary:
  [SOURCE_ASSET_CATALOG.md](SOURCE_ASSET_CATALOG.md)
- Version-1 compatibility and installed theme-package behavior:
  [theme-packages.md](theme-packages.md)
- Shared rendering module, geometry, scene, and fallback contract:
  [shared-renderer.md](shared-renderer.md)
- Icon Style Package v1, selection, overrides, and live editor contract:
  [ICON_STYLE_PACKAGE.md](ICON_STYLE_PACKAGE.md)
- Animation profile v1, motion vocabulary, requested presets, frozen ids, and
  motion safety: [ANIMATION_PROFILE.md](ANIMATION_PROFILE.md)
- Native and free Plasma ownership, recovery, and rollback safeguards:
  [plasma-lifecycle.md](plasma-lifecycle.md)
- Canonical baseline checkpoint and task handoff:
  [BASELINE_CHECKPOINT.md](BASELINE_CHECKPOINT.md)
- Fresh configure, build, test, and stage-install evidence from TASK-0004:
  [audits/BASELINE_BUILD_REPORT.md](audits/BASELINE_BUILD_REPORT.md)
- Baseline evidence from TASK-0001 and TASK-0002:
  [audits/BASELINE_AUDIT.md](audits/BASELINE_AUDIT.md)
- [AUTONOMOUS_PROGRESS.md](../AUTONOMOUS_PROGRESS.md) and
  [implementation-audit.md](implementation-audit.md) are preserved historical
  snapshots and are explicitly marked as superseded.

`MASTER_ARCHITECTURE_AND_IMPLEMENTATION_PLAN_V2.md` is only a compatibility
pointer to the canonical architecture document; it is not a second copy or a
second authority.

## Verified current implementation

The following implementation statements use the evidence snapshots identified
above. Lifecycle statements marked as runtime-verified were exercised in a
disposable private Plasma Wayland session, not inferred from inspection.

- The installed `ArchDock.Rendering` 1.0 module contains the canonical
  `LayoutEngine`, host-neutral `PanelScene`, layered `IconScene`, shared
  `RunningIndicator`, `LivePanelPreview`, surface loader, `PanelSkin2D`, alpha
  hit mask, and safe procedural fallback. Geometry contract, boundary,
  deterministic state, orientation, fixed-cap scaling, content-safe placement,
  mask, preview-state, snapshot, and offscreen visual tests cover the shared
  engine.
- `PanelScene` accepts normalized definition, runtime state, ordered entries,
  host capabilities, theme/icon/motion inputs, and screen/work-area bounds. It
  exposes visual/effect bounds, safe input, reveal and popup/preview anchors,
  renderer status, and entry geometry. Missing or invalid themes and unavailable
  renderer tiers use procedural 2D with a truthful fallback reason.
- The production native and free `org.archdock.dock` hosts instantiate one
  `PanelScene` with the existing interactive `DockEntry` as host delegate.
  Launch, context-menu, drag/drop, reorder, edit-mode, and free/native input
  policy remain intact. Separate Canvas and layout branches and the dormant
  service-side `FreePanelWindow` are gone.
- `DockEntry` now uses one shared `IconScene` inside independent magnification
  and motion layers while its outer logical root, pointer region, and drop area
  remain fixed. The former applet-local `IconVisual` and `RunningIndicator`
  implementations are removed.
- `IconStyleDefinition`, `IconStylePackage`, and `IconStyleStore` implement the
  non-executable version-1 icon-style contract with bounded metadata, explicit
  states, canonical path containment, catalog/package identity checks, and
  deterministic fail-closed fallback to `plain-original`. Icon-style selection
  is independent of the panel theme.
- Six built-in packages are installed: the `plain-original` fallback plus
  `metallic-blue`, `metallic-red`, `neon-green`, `neon-orange`, and `dark-orb`.
  The five production families are original, asset-free procedural recipes
  with stable IDs, capability declarations, and deterministic preview inputs.
  They frame the real application glyph and do not claim a mapped replacement
  pack or a user-wide icon theme.
- `IconScene` resolves the package projection and explicit icon state, then
  keeps rear/base, glyph, front, indicator, and status roles independently
  addressable. Disabling an entry's tile hides tile/pedestal layers without
  discarding the selected style's safe glyph treatment, state, or indicator.
  The live native/free hosts and Studio previews use this same rendering path.
- `PanelDefinition` persists bounded per-entry overrides keyed by stable
  desktop-entry, application, or canonical free-entry identity. The backend
  atomically resolves override, panel default, and safe fallback; pinned and
  running representations converge on one desktop identity; Reset removes only
  that identity's override; existing legacy custom-icon input remains readable.
- Supported live entries expose **Icon Properties…** through the production
  `DockEntry` context menu. The production editor applies and resets through
  revision-checked `PanelWindow` transactions, preserves hidden future fields,
  reports transaction errors, and discards its draft on Cancel or window close.
  Running-only/transient entries, edit mode, active drag, and disabled input do
  not open the editor.
- Panel Studio renders its active transaction draft and all available built-in
  theme cards through `LivePanelPreview`. Horizontal-native, vertical-native,
  free, open/collapsed, hover, and explicit icon states are supported. Renderer
  tier and fallback reason are shown from `PanelScene`; preview controls have no
  desktop-audition or persistence path, and Apply remains the only transaction.
- `src/main.cpp` creates a Qt Quick/Kirigami application, owns the session-bus
  name `org.archdock.ArchDock`, and delegates panel behavior to `PanelManager`.
- Native edge panels use Plasma containments. Creation records an Arch Dock
  ownership token and panel id, attaches an `org.archdock.dock` visual applet,
  removes matching legacy `org.archdock.control` applets, and checks ownership
  before moving or presenting a containment. Missing visible hosts are recreated,
  hidden missing hosts remain detached, token-bound stale ids are rediscovered,
  and repeated recovery converges without duplication. These paths are
  runtime-verified in the isolated lifecycle harness.
- Permanent native removal requires both the exact containment ownership token
  and the expected dock-applet association. The destructive Plasma script
  rechecks both immediately before removal and verifies absence afterward.
  Wrong-token and wrong-renderer runtime cases preserve the containment, applet,
  and full registry record; `removePanel` also preserves the record on refusal.
- Switching an edge panel off removes its containment through the same verified
  removal and keeps its record; switching it on makes a new one. Only where
  Plasma does not remove it is the panel hidden instead, on the existing
  containment with its ids and ownership token unchanged, until it can be.
- Free panels are **not retired**. Panel Studio and the Plasma layout-template
  route converge on one backend transaction that creates a real
  `org.archdock.dock` desktop applet, verifies its exact panel id/token/type and
  non-bootstrap state, persists and reads back its containment/applet/token and
  screen association, removes any verified temporary bridge, and completes the
  record only after a final host readback. Both routes are runtime-verified and
  do not produce record-only success.
- Free creation rollback covers record allocation, bridge verification, host
  preflight and mutation, host verification, association persistence/readback,
  bridge cleanup, final readback, and completion persistence. A verified removed
  candidate permits record discard; uncertain rollback retains a token-bound
  recoverable record instead of losing ownership evidence.
- Free-host recovery distinguishes zero, one, and multiple exact token matches.
  Zero safely detaches the record; one verifies and rebinds it; multiple matches
  preserve every applet and record a non-mutating conflict. Repeated detached or
  unique synchronization is idempotent. Output disconnect/restore and a real
  private PlasmaShell restart preserve one verified host per record.
- Free removal rediscovers and re-verifies the unique owned applet, removes it,
  verifies absence, and only then removes the record. Missing detached hosts can
  remove their records without a Plasma mutation. Failed adoption, conflict, and
  removal paths preserve unrelated desktop applets; these paths are
  runtime-verified with an explicit unrelated free-host sentinel.
- `ThemeDefinition` and `ThemePackage` implement the version-2 manifest model,
  strict resource and path bounds, typed capabilities/assets/states/layers/
  slices/regions/masks/references, structured diagnostics, and deterministic
  version-1 adaptation. Invalid or incompatible packages fail closed to the
  safe procedural renderer; package data never executes code.
- Three original production chassis packages are installed with stable IDs:
  `sci-fi-chassis-dark`, `sci-fi-chassis-red`, and `sci-fi-chassis-blue`. They
  have separate surface/glow/mask assets, fixed caps and scalable centers,
  content/effect/input bounds, horizontal normal/open/collapsed states, exact
  native/free capability metadata, default icon-style references, and
  deterministic Studio preview inputs. The package-backed catalog entries are
  selectable through the same atomic settings transaction as procedural themes.
- Four original production energy packages are installed with stable IDs:
  `energy-frame-cyan`, `energy-frame-green`, `energy-frame-orange`, and
  `energy-frame-purple`. Their blank-canvas SVG packages separate surface,
  frame, glow, energy-overlay, highlight, and input masks; record exact output
  hashes and review evidence; expose deterministic preview seeds; and contain
  no source-screenshot pixels. The four broad-concept references remain
  non-installable and redistribution-unknown.
- `PanelSkin2D` renders each energy state's manifest layers in deterministic
  order, colorizes only declared masks, bounds tint and glow inputs, supports
  explicit open/closing interpolation without owning the presentation state
  machine, and stops/reset its one overlay phase when hidden or under reduced
  motion. Hover selects a distinct visible glow/overlay state. Missing optional
  layers skip safely; invalid required inputs fall back to procedural 2D.
- Energy input remains bound to the package alpha mask rather than the visual
  glow rectangle. Direct `PanelScene` and `LivePanelPreview` energy scenes share
  state, layer order, glow, reduced-motion, containment, and surface-pixel
  output for normal, hover, open, and collapsed cases.
- The source-asset catalog contains exactly 138 independently hashed reviewed
  records: 122 panel screenshots and 16 icon reference sheets. Every record is
  source-only, reference-only, redistribution-unknown, opaque, and blocked from
  installation. Strong 2D, energy, ring/polygon, arc, and icon-reference groups
  are stable catalog classifications, not license or production-readiness
  claims.
- `ThemeAssetProcessor` produces bounded deterministic managed derivatives and
  metadata without overwriting source files. It verifies real pixel alpha,
  prevents source/output aliasing and path escape, validates requested scales,
  records hashes, and preserves manual-cleanup requirements instead of claiming
  automated logo or placeholder removal.
- Theme capabilities now participate in the existing host/theme/renderer/
  platform intersection. Unsupported layouts, rotation, presentation features,
  and renderer tiers remain hidden or fall back with an explicit reason; a flat
  image cannot satisfy true-3D capability.
- The embedded catalog contains five procedural, three chassis, four energy,
  three perspective, and one mesh theme: 16 themes in total. The
  later Panel/Icon preset system and its exact 15+15 libraries remain a
  separate contract.
- CMake declares the application, QML, theme, and icon-style resources, all
  eleven installed Theme v2 packages, all six installed Icon Style v1 packages,
  Plasma applets and templates, D-Bus and systemd metadata, source-only catalog
  exclusions, and the CTest suite whose exact count is recorded with the most
  recent task gate below.

## Known defects and incomplete behavior

- The installed systemd user unit starts `%h/.local/bin/arch-dock`, while the
  application and D-Bus metadata invoke `arch-dock` from `PATH`. The startup and
  installation strategy is not yet aligned.
- The optional base mesh renderer and its quality controls are implemented.
  Studio exposes them only with a supported free host, validated scene theme,
  and available consumer backend. `surface3D` remains internal. Whole-panel
  3D rotation, true Y-axis icon motion, emissive hover, and 3D part animation
  remain TASK-0036 work; unsupported rotation controls are hidden and rejected.
- Per-entry `animationProfileReference` is validated and persisted but remains
  intentionally hidden. The animation engine delivered by TASK-0030 and
  TASK-0031 selects one profile per panel; routing a per-entry reference into it
  is not implemented and no active task in the pack claims it.
- The shipped icon-style families preserve the original application glyph. No
  complete mapped-replacement icon pack or global icon-theme mutation is
  implemented by TASK-0029.
- Physical monitor disconnect/reconnect behavior and the personal desktop
  session were not exercised. Output fallback and restoration were verified on
  two virtual KWin Wayland outputs in the disposable lifecycle session.
- The chassis and energy families are horizontal only. Vertical or other
  layouts fall back to procedural 2D; no vertical package artwork is
  fabricated.
- The alpha mask narrows Qt Quick item containment. It is not evidence of
  compositor-wide click-through outside the applet's enclosing window, so the
  native/free host profiles do not claim `nonrectangular-input` from this work.

## Historical planning boundary after TASK-0029

The master plan and preset specification describe target behavior. The
following named systems remain outside TASK-0029:

- version-2 panel and icon preset catalogs, including the required 15 panel and
  15 icon presets
- `PreviewSession` audition/rollback semantics
- `ProfileStore` profile persistence and switching
- the complete true-3D, notification, accessibility, performance, packaging,
  migration, and release-validation work required by the architecture plan

Chassis, energy, and icon-style states are deterministic renderer inputs only.
TASK-0028 adds bounded energy-layer motion and explicit interpolation input;
TASK-0029 adds icon-state styling and a future animation-profile reference.
The hover/open interaction controller these tasks deferred is delivered by
TASK-0032 and described in its own section below; host geometry animation and
the true-3D renderer remain outside it, and the animation-profile engine
arrived with TASK-0030.

## Verification boundary

TASK-0029 Phase A passed its icon-style package/store and panel-registry gate
2/2, then all 46 CTests. Phase B passed its package, asset, scene, visual,
preview, parity, and private rendering smoke gate 7/7, then all 46 CTests.
Phase C passed its model, stable-identity, transaction, registry, dock-model,
panel-window, and QML override-resolution gate 7/7, then all 46 CTests. Phase D
passed its menu/editor, popup/edit/drag guard, state, template, public
interaction, and private runtime gate 6/6, then all 46 CTests. The public
interaction regression uses Qt pointer/key events against the production
`DockEntry` and production
editor, including Apply, Cancel, window-manager close, and Reset; the staged
private host independently verifies installed native/free rendering and
live-scene refresh after backend apply/reset.

The private runtime uses a temporary install prefix, XDG roots, D-Bus daemon,
virtual KWin Wayland compositor, and PlasmaShell. Harness traps own cleanup,
and none of this evidence claims a physical desktop or hardware acceptance
test. A separate final fresh Debug configure/build passed, followed by all 46
CTests including the 65.87-second staged private runtime smoke. The generated
repair and final build directories were removed after verification.

### 2026-09-03 corrective session

Two corrections were applied on top of `a34fbd9` and were committed by the
owner as `ef84d86` (`task29`).

Phase A closed a contract gap in package validation. Renderable layer assets
and mapped-replacement assets were accepted on path, size and digest alone
and were never decode-probed, so an undecodable file could enter the asset
table, the content digest and the runtime projection. `IconStylePackage` now
decode-probes those assets with `QImageReader` before insertion into
`assetPaths`; optional 3D `mesh`/`material` resources remain bounded
path-only. `icon-style-package-test` and `icon-style-asset-test` gained the
`Qt6::Gui` link this requires.

Phase B closed a renderer truthfulness gap. The parser accepted `tinted`,
`monochrome` and `mask`, and the documentation described all three, but the
renderer honoured none of them. `IconStyleResolver` now resolves the effective
treatment behind an explicit compatibility gate and reports a named fallback
reason; `IconScene` renders monochrome through Kirigami's native mask path and
instantiates `MultiEffect` only when a tint or an asset-backed mask is
actually requested. Two defects were fixed with it: the plain fallback left
the `disabled` state completely undimmed, and a style asset that failed at
load time vanished silently while the remaining layers still drew. Any style
asset failure now withdraws the whole treatment in favour of the plain
original glyph.

Phase C and Phase D required no source change and were verified only.

Fresh evidence from this session: baseline full CTest 46/46 before any edit;
Phase A focused 19/19 with a fresh clean configure/build and full 46/46;
Phase B gate full 46/46; Phase C focused 7/7; Phase D focused 5/6. A single
consolidated fresh configure/build then passed with full 46/46, including the
65.55-second staged private runtime smoke.

`rendering-import-smoke` is flaky in this environment and must not be read as
unconditionally green: across this session it passed four times and failed
twice, in two different modes. One failure was a timeout-margin miss against
its `TIMEOUT 120` budget at a typical runtime near 66 seconds. The other was a
`stale-revision` conflict while selecting an icon style on the private native
host. That second failure is a race in the harness, not the product: the
script reads `settingsRevision` and then calls
`applyPanelSettingsTransaction` with it, while applying a setting triggers an
asynchronous `renderer-notification` publish that can advance the revision
between the two calls. The product rejected the stale draft correctly. The
same unguarded read-then-write pattern appears in the script's Icon Properties
section. The cause was not introduced by these corrections and was left
unmodified, since weakening or rewriting the test was out of scope.

The retained TASK-0028 dependency evidence follows.

Corrective closure first reconstructed a clean `dfb315c` source snapshot so the
then-unaccepted TASK-0029 work could not influence TASK-0028 results. Phase A
reparsed every energy JSON file, validated every SVG as XML, matched every
production-record output hash, reproduced the review artifact hash, completed
a fresh serial Debug build, passed the focused provenance/package tests 3/3,
and passed all 38 CTests.

The energy-family contact sheet covers 352x64, 720x96, 1200x160, and 1500x200.
Its freshly reproduced SHA-256 is
`0a9bc4a12cbfe59e858e37c50ae36e65783f34b7ac2ef4ba83c2ab8f49459ea7`.
Visual inspection found distinct cyan, green, orange, and purple packages with
stable caps, open content regions, inset effects, no UI remnants, and no
third-party marks. Automated scenes cover every variant at 100%, 150%, and
200%, unsafe tint fallback, normal/hover/open/collapsed layers, explicit
interpolation, paused hidden overlays, and static reduced motion.

Phase B used a second fresh serial Debug build. Its focused gate passed 11/11
and the complete suite passed 38/38. The isolated renderer smoke installed into
a disposable prefix and used its own D-Bus daemon, virtual KWin, PlasmaShell,
XDG roots, native panel, and free desktop applet. Before starting the service,
the exact Wayland-only pixel case rendered the staged module and proved visible
normal/hover/open/collapsed differences, inset effect pixels, a distinct static
reduced-motion frame, and item-level active-region containment. The private
native/free hosts then resolved the cyan package through normal atomic settings
transactions.

The TASK-0028 Phase C staged smoke requires all four exact installed packages
and rejects source/reference files. It selects green, orange, purple, and
finally cyan on both private hosts, requiring `skinned2d`, ready projection,
`dynamic-glow`, the exact package ID, and exact staged manifest on every
iteration. All private resources are trap-owned and removed by the harness.
Its fresh Phase C and final build/test results remain dependency evidence; they
do not substitute for the TASK-0029 gates above.

This evidence is representative of the required Arch Linux, Plasma 6, Qt 6,
Wayland integration, but it remains an isolated virtual session. It does not
claim hardware-specific monitor behavior or mutation of a user's live desktop.

## TASK-0030 — animation-profile engine

AD-0011 is now data-driven. Icon motion is described by validated animation
profiles rather than by a growing conditional block in `DockEntry.qml`.

### Phase A — schema and validator

`src/model/AnimationProfile.*` defines the profile, its track model and the
target, trigger and property vocabularies from master plan sections 14.2 to
14.4. `src/animation/AnimationProfileCatalog.*` parses and validates catalogs
fail-closed: any error loads no profiles at all. Renderer requirements are
checked against the capability resolver's own tier vocabulary rather than a
second copy of it.

`click` and `launch-succeeded` are separate triggers. The pre-migration
umbrella value `launch` is not in the vocabulary and is mapped to
`launch-requested` by the compatibility layer, so a click can never present
itself as a verified launch. Every profile must declare a reduced-motion
behaviour; an absent declaration is a `missing-reduced-motion` error, a
substitute must exist, and a substitute may not itself substitute.

Nine fixtures in `tests/fixtures/animation-profile-v1/` cover one validator
outcome each and are indexed by `fixture-index.json`. `animation-profile-test`
asserts every fixture produces exactly its declared diagnostic code and that a
conflict diagnostic points at the second writer (`/tracks/1`).

### Phase B — dispatch and composition

`qml/ArchDock/Rendering/AnimationProfileRuntime.js` holds the event vocabulary
and the composition rules, with no QML types, so composition is testable
without a window. `IconMotionController.qml` runs the accepted tracks and is
the only track runner; `MotionTrackRunner.qml` animates one track each.

A runner animates only its own `progress` property and never writes to a scene
item, so two runners cannot race. The controller composes their values into
per-target channels and the host binds the result. Two writers on the same
target and property are permitted only when the outcome is deterministic —
both additive, or distinct priorities. Anything else is rejected, both
claimants are withdrawn, and the clash is reported through `conflictDetected`.

Composition is order-independent: presenting the same profiles in reverse
order produces an identical track list. `DockEntry` dispatches hover enter and
exit, press, click, launch-requested, drop-entered, drop-committed and
running-stopped from the real pointer and state handlers; hover-hold, running,
urgent, drop and reveal are carried as state.

The controller writes only visual transforms on a layer nested inside the
entry, so `root` keeps its logical size and input region. Two regression tests
drive a travelling translation and a 2x scale and assert the entry's width,
height, position and `logicalInputRegion` never move.

### Phase C — migration

`data/animation-profiles/builtin-animation-profiles.json` carries 18 built-in
profiles covering all 19 selectable `iconAnimation` values; `scale` is a legacy
alias of `pulse`. Amplitude, cycle length and per-entry stagger are preserved
exactly. Translation is expressed in logical units, reproducing the previous
`baseSize * 0.22` arithmetic at any icon size, and intensity scales endpoints
about each property's resting value so a symmetric tilt narrows towards its
centre exactly as before. Two multi-leg effects are expressed as a single
alternating track carrying the same shape: `elastic` through `out-elastic` and
`spring` through `out-back`. The full migration table is in
[ANIMATION_PROFILE.md](ANIMATION_PROFILE.md).

Seven effect families were migrated one at a time, each verified before its
legacy branch was deleted: orbit, oscillating rotation, continuous rotation,
scale, staggered translation, translation, and glow. `DockEntry.qml` fell from
392 to 350 lines and now contains no effect name, no per-effect conditional
and no animation of its own. `dock-entry-motion-contract-test` fails the build
if any of those reappear; it was confirmed non-vacuous by running it against
the pre-migration file, which it rejects.

The catalog reaches QML through `PanelRegistry` and the panel configuration
that `PanelWindow` publishes, and is compiled in as a Qt resource so a
stage-install without data files still resolves every profile. Because the
effect and the event that starts it remain separate user settings, `DockEntry`
overrides each bound profile's nominal trigger with the configured one.

`animation-profile-test` asserts that the catalog's profile ids plus legacy
names are exactly the set of values the `iconAnimation` settings field offers,
in both directions, so the editor cannot list an unvalidated preset and the
catalog cannot hold one the editor cannot select.

### Verification boundary

Baseline before any edit: fresh configure, build and 46/46 CTest. Phase A gate:
fresh build and 47/47. Phase B gate: fresh build, 48/48, and the isolated
`rendering-import-smoke` at 65.75 s. Consolidated gate figures are recorded
with the final result.

One focused correction was made during Phase B after a diagnostic probe proved
the cause. Binding the controller's `sceneVisible` to the entry's `visible`
made the controller inert in any headless host and imported concealment gating
that TASK-0031 owns, so the binding was removed; the controller keeps the
capability and it remains covered by a test. In the same correction,
`running-started` was confirmed to be a state trigger, matching the legacy
`trigger === "running"` meaning, so only the stop transition is dispatched as
a discrete event.

The known `rendering-import-smoke` flakiness recorded for TASK-0029 was not
modified and remains a property of that harness, not of this work.

Reduced motion currently rests every icon effect, which is exactly the
pre-migration behaviour; each profile declares `mode: "none"` explicitly.
Richer per-preset reduced-motion substitutes, the requested new motions, and
verified launch-succeeded and launch-failed events from `DockModel` are owned
by TASK-0031 and were deliberately not implemented here.

## TASK-0031 — requested icon motions, launch truth, and animation safety

AD-0011 is closed. The motions the master plan asks for by name exist as
catalog data, launch events report only what the platform actually confirmed,
and continuous motion stops when nobody can see it.

### Phase A — slow Y turn, jump, and shake

`qml/ArchDock/Rendering/MotionChannels.js` is the single mapping from composed
channels to concrete transforms. It reads the entry's own geometry, so
`translate-normal` and `translate-tangent` have a meaning rather than a fixed
screen direction, and it is free of QML types so the mapping is provable
without a window.

`LayoutEngine.entryGeometry` gained an optional trailing `edge`. A linear row
has no outward side of its own, so the edge supplies one: a bottom panel jumps
up, a top panel down, a left panel right, a right panel left, while radial
layouts keep their own path-derived normals. Omitting the edge reproduces the
previous values exactly, which is why every existing geometry, scene and parity
test passed unchanged; `PanelScene` supplies the real edge (`normalEdge`: an
edge panel's `screenEdge`, a free panel's own placement), so popup anchors on
top and right panels are edge-correct too.

`slow-y-turn` is a turn, not a spin. `MotionChannels.turnMatrix` composes a
translation to the centre, a rotation about Y, a perspective divide and a
translation back, so the card narrows and its receding edge foreshortens; the
highlight is derived from the same angle and cannot fall out of step. No mesh
is involved. `IconScene` applies motion per layer through `glyphMotion`,
`tileMotion` and `indicatorMotion`, all defaulting to an exact identity.

`PanelScene` publishes a per-entry `effectAllowance` from the effect bounds.
Every translation contribution is summed and the sum is clamped once, so no
contribution is silently dropped and nothing draws outside the reserved margin.
The live host additionally reserves headroom equal to the furthest the bound
profile can travel.

### Phase B — enlarge, neighbour influence, spiral, and orbit

`path-radius` joins the property vocabulary as the companion distance for
`orbit` and `spiral`, so a path motion is an angle and a radius rather than two
hand-synchronised sweeps. Both rest at zero and every offset is computed from
absolute channel values, never accumulated, so no number of cycles can leave an
icon drifted off its anchor. `orbit` was re-expressed on those primitives at
its original 0.22 amplitude and 340 ms cycle.

`motion.magnifyRadius` and `motion.magnifyFalloff` make neighbour influence
configurable; the defaults are 1 (the hovered icon alone) and `linear`. Every falloff peaks at 1, decreases
monotonically and is exactly 0 at and beyond its reach. The influence is
visual only: it never changes an entry's logical size, position or hit area, and
no user-facing physical-rearrangement setting was introduced, so there is no
control that claims to move icons and does not.

### Phase C — launch truth, reduced motion, and safety

`DockModel::activateApplicationOutcome` separates a verified start from an
unverifiable request. Starting a program either succeeds or fails and QProcess
reports which; raising an existing window is handed to the compositor, which
never answers, so that outcome is `requested` and runs nothing. The new
`activateDockEntryOutcome` D-Bus method carries the answer to the applet, which
dispatches `launch-succeeded` or `launch-failed` only from a proved outcome.
The bool-returning `activateDockEntry` is unchanged.

Every built-in profile that moves something now substitutes a static glow under
reduced motion instead of resting silently; only `none` rests. The renderer
takes the glow from whichever layer declares it, so a glyph-targeted preset
reaches the same feedback an icon-targeted one does.

`PanelScene.sceneConcealed` reports that the panel cannot be seen, derived in
the live host from item visibility and opacity and from window visibility, which
is what a Plasma auto-hide panel changes. Nothing is inferred from focus. While
it holds, the controller withdraws every track. Trigger and concealment cycles
return to exactly the profile's own track count, so runners are never
accumulated.

The 23 built-in profile ids are frozen and asserted, because the built-in Panel
and Icon Presets that TASK-0040 must deliver will name motion by id.

### Verification boundary

Baseline before any edit: fresh configure, build and 50/50 CTest. Phase A gate:
clean configure, build and 52/52. Phase B gate: clean configure, build and
52/52. Consolidated gate: clean configure, build and 52/52, with
`rendering-import-smoke` at 65.68 s in a disposable private D-Bus, virtual KWin
Wayland and private PlasmaShell session, and a `DESTDIR` staged install that
carries `MotionChannels.js` and the updated catalog. The staged prefix was
removed afterwards. No personal desktop session was contacted, nothing was
installed globally and PlasmaShell was not restarted.

Two focused corrections were made, each after its cause was proved. A test
assertion required `turnMatrix` to be literally the identity at rest; the matrix
carries an inert perspective row at `z = 0`, so the assertion was replaced by
the stronger one that every point of the card maps to itself. Separately, the
controller's `channels` binding was invalidated by revision bumps fired from
`Instantiator` object creation during its own evaluation; Qt broke that loop and
left a stale channel, which withdrew a track without clearing its value. The
bumps are now deferred and `channels` depends on the track set directly. The
binding-loop warning is gone from the whole suite.

Two runtime facts are proved by automated tests rather than by observation on a
live desktop: that the Y turn reads as a vertical-axis turn and that a jump is
seen to leave the panel edge. The isolated session renders both but asserts
neither. Observing them on the personal desktop would require
`plasmashell --replace` against the live session, which the contract forbids
without explicit authorisation.

## TASK-0032 — panel presentation states, guards, opening mechanisms, and host integration

Phases A and B are the owner's commit `026b8b3`. Phases C and D are this
session's work and are described here.

### Closure gap that reopened the task

`026b8b3` delivered the state machine (`PresentationStates.js`,
`PanelPresentationController.qml`) and the interaction guards, with 30 + 18 + 6
tests covering them. It did not deliver Phase C or Phase D: there was no
`PanelMotionController.qml`, `collapseMechanism` and `collapseAxis` had no
consumer anywhere in the tree, and the controller instantiated in
`plasma-dock-widget/contents/ui/main.qml` had no reader — `sceneRuntimeState`
never carried its output, so the live surface was permanently `open` whatever
the panel was configured to do. The gap was found while verifying predecessor
closure for TASK-0033 and was reported before any planning of that task.

### Phase C — opening mechanisms and panel glow

- `PanelMotionController.qml` is the single source of presentation geometry.
  Given a mechanism, an axis and a progress it returns per-role offset, scale,
  clip and opacity for `surface`, `split-start`, `split-center`, `split-end`,
  `glow` and `overlay`, plus a content clip. It reads no host and mutates
  nothing, so the live applet, the Studio preview and a future preset card
  produce identical motion.
- Track forms: `center-slide` (also extend-track, reversed),
  `thickness-reveal` (also vertical slide, reversed), `split-horizontal`,
  `split-vertical`, `shutter-horizontal`, `lid` (front plate), `identity`, and
  `radial-interface`. A form and its reverse are one track, not two.
- (Superseded by ADFIX-TASK-001: true 3D now draws `collapse-radial` as an
  iris; see `docs/shared-renderer.md`, Opening mechanisms.)
- Radial/iris/fan is **declared, not implemented in 2D**. It reports
  `requiresRendererTier: "baked25d"` and
  `fallbackReason: "mechanism-requires-baked25d"`, then falls back to a centred
  clip and a fade. Nothing scales or rotates in a way that could be mistaken
  for a real iris. AD-0014 owns the renderer that can perform it.
- A collapsed shell always keeps a hoverable handle: the theme's declared end
  caps, or a bounded minimum when none are declared. A panel that collapsed to
  nothing could never be reopened.
- Both production host profiles now declare the mechanisms their surface can
  actually run. The free desktop host declares all six; the native edge host
  declares all but `collapse-radial`, because a Plasma edge panel is a
  rectangle. Theme declaration still gates every mechanism on top of that: the
  seven packaged themes declare `open`, `collapse-horizontal` and `split`, and
  the five procedural themes declare none.
- `open` is explicitly **not** a declarable capability. It is what a panel does
  when it is not collapsed, so it resolves available regardless of host and
  theme declarations. Treating it as declarable made every panel with a
  procedural theme resolve unavailable and refused every settings transaction
  on it; that is now pinned by a regression test.
- `PanelSkin2D` applies the tracks to the theme's own `split-*` parts, and to
  the parts it synthesises from the slice when a theme declares none. Clip
  tracks narrow the drawn window without moving artwork. `PanelProcedural2D`
  honours a mechanism the only way a drawn shape truthfully can: clip and fade.
- Input remains bound to the package alpha mask. Raising the glow changes what
  is drawn and never what the panel accepts a click on; this is asserted
  directly rather than inferred.
- `LivePanelPreview` no longer fades and shrinks its own card. It reads the
  scene's track, so a preview cannot advertise a collapse the desktop would not
  perform.
- `presentationMode`, `presentationTrigger`, `collapseMechanism`,
  `collapseAxis` and `revealHandle` are editor fields in the `panels-behavior`
  section, gated by the `presentation-mechanism` capability. The mechanism
  choice list is narrowed to what the resolver allowed for that panel, and the
  whole group is withheld when the panel has no way to collapse at all.

### Phase D — host visibility integrated with surface presentation

- The applet publishes `presentationState`, `transitionState`,
  `presentationProgress` and `hostPhase` into `sceneRuntimeState`. This is the
  wiring whose absence made the whole Phase A/B state machine invisible.
- Host concealment is reported *to* the controller through
  `applyHostVisibility()` rather than used directly, and the scene's
  `sceneConcealed` is driven by the controller's `hostVisible`. There is one
  authority for concealment, and a conceal is never reported to a renderer as
  a collapse.
- Hover, click and edge triggers request open and collapse. The reveal zone is
  the strip the panel keeps when collapsed, deliberately inside the applet's
  own bounds: an edge-approach detector outside the widget is not something a
  Plasma desktop applet can honestly provide.
- Native panel geometry is unchanged by a collapse. The scene's size comes from
  the panel's entries and its theme slice, never from the presentation track,
  so a hover does not renegotiate Plasma panel geometry. Animating a real
  panel's length remains a later capability-gated change.
- Free panels size to the theme's declared effect margins, so an open-state
  overhang or glow is not clipped by the applet drawing it.
- The applet reports its interaction guards to the backend through
  `reportPanelInteractionGuards`. `decidePanelVisibility` already refused to
  conceal a locked panel, but nothing had ever populated those locks, so the
  decision always ran with every guard false and a native auto-hide panel could
  conceal under an open context menu.
- `panelRendererConfiguration` publishes a `presentationProfile` record with a
  derived stable id, the resolved values and the available mechanisms, so a
  later Panel Preset can capture and restore presentation without knowing which
  individual settings keys composed it.

### Verification boundary

Baseline before any edit: fresh configure, build and 55/55 CTest. Phase C gate:
build green and 56/56. Consolidated: 57/57, including
`panel-motion-tracks-test` (16 cases), `panel-surface-integration-test` (14
cases) and the 66.69 s `rendering-import-smoke` in a disposable private D-Bus,
virtual KWin Wayland and private PlasmaShell session.

The isolated native/free Plasma lifecycle matrix
(`tests/run-plasma-lifecycle.sh`, which is **not** registered in CTest and is
run out of band) was executed four times against the task build directory. It
succeeded three times and failed once, on the first run of the session, at
`setNativePanelType <panel> hybrid` returning `(false,)`. That failure did not
reproduce in three subsequent runs, and the same harness succeeded against a
clean `026b8b3` worktree. The failing run also logged unrelated session noise
(`org.kde.KSplash exited with status 1`, a broken X display pipe, and a missing
`libcec.so.7` for `plasma-bigscreen-inputhandler`). The failure is therefore
recorded as observed and unexplained rather than attributed to either the
change or the environment. The exact command is:

```bash
ARCHDOCK_BUILD_DIR="$PWD/build-codex-task-0032cd" bash tests/run-plasma-lifecycle.sh
```

One focused correction was made during implementation, after its cause was
proved by a temporary diagnostic that was then removed: giving
`collapseMechanism` a real default routed `open` through the capability gate,
where no theme profile declares it, so every panel with a procedural theme
resolved unavailable and refused every settings transaction. The rule that
`open` is the baseline rather than a declarable mechanism is now a test.

Two behaviours are proved by automated tests rather than by observation on a
live desktop: that a collapsed chassis panel reads as a closed shell, and that
the reveal handle is large enough to hover comfortably. The isolated session
renders both but asserts neither, and observing them on the personal desktop
would require `plasmashell --replace` against the live session, which the
contract forbids without explicit authorisation.

### Known limitations of this work

- Radial, iris and fan mechanisms are interfaces only. They report the renderer
  tier they need and fall back to clip-and-fade in 2D. (Superseded by
  ADFIX-TASK-001: true 3D draws `collapse-radial` as an iris.)
- The vertical mechanism family is implemented but no shipped theme declares
  `collapse-vertical`, so it is reachable only through a user-supplied Theme
  Package v2 manifest.
- The chassis and energy families remain horizontal only; a vertical panel
  still falls back to procedural 2D.
- The reveal zone is inside the applet's own bounds. Compositor-level edge
  approach outside the widget is not claimed.
- `windowPreviewOpen` still has no producer. It remains a first-class guard fed
  a truthful `false` until TASK-0037 delivers grouped window previews.

## TASK-0032 corrective closure

An independent audit of `f61c9ab` against the consolidated task pack found
that TASK-0032 could not be proved closed. The gaps and their corrections:

- **Click trigger never closed.** `main.qml` requested a collapse on pointer
  leave only for the hover and edge triggers, so a click-opened panel stayed
  open forever. Every non-manual trigger now requests a collapse when the
  pointer leaves; the controller still holds it until the guards clear.
- **The `manual` trigger had no producer.** A panel resting collapsed with
  that trigger could never open. `PanelWindow` gained two additive D-Bus
  channels: `requestPanelPresentation(panelId, open|collapse)` queues one
  request per panel and publishes `presentationRequestRevision`, and the
  applet takes it exactly once through `takePanelPresentationRequest`.
  Explicit requests are honoured for every trigger; `manual` is driven by
  nothing else.
- **The live applet's presentation state was unobservable.** The applet now
  reports `surfaceState`, `transitionState` and `hostPhase` through
  `reportPanelPresentationState`, readable as `panelPresentationState`.
  Progress is deliberately excluded. This is runtime state only.
- **No live integration scenario existed.** `run-rendering-import-smoke.sh`
  now runs `tst_PanelSurfaceIntegration.qml` under the private Wayland
  scenegraph and then, on both the private native and free hosts, collapses
  the panel into a manual shell through the settings transaction, asserts the
  applet's own report reaches `collapsed`, opens and collapses it again
  through explicit requests, and restores an open hover panel.
- **`git diff --check` had failed since `c9fbbbf`** on a blank line at the
  end of `AnimationProfileRuntime.js`. Removed.
- **Free desktop hosts were reported concealed forever.** The new live check
  exposed it: Plasma instantiates the dock representation twice for a desktop
  applet, and the hidden compact instance wrote `hostConcealed = true` last.
  Every free panel therefore ran with its host phase `concealed`, which also
  withdrew icon motion on free hosts. Only the `fullRepresentationItem` may
  report host facts now, and a free host publishes its guards and presentation
  state as soon as bootstrap assigns its panel id. There is no offscreen
  reproduction because the double instantiation is Plasma's; the smoke's
  free-host assertion is the regression test.
- **The smoke's applet-error check had been vacuous.** Qt routes messages to
  journald when stderr is not a console, so `plasmashell.log` was always
  empty. The applet host now runs with `QT_FORCE_STDERR_LOGGING=1` and the
  check also matches `error when loading applet`. The service keeps default
  routing: Panel Studio has a pre-existing binding loop on `StudioForm.rows`
  at `SettingsPopup.qml:1047`, a genuine QML diagnostic owned by the TASK-0044
  cleanup and outside this closure.
- **Test hygiene.** `ValidateThemeV2Fixtures.cmake` is registered as
  `theme-v2-fixture-scaffold-test`; `PanelRegistryTest::cleanup()` refuses to
  delete application data unless CTest redirected `XDG_DATA_HOME`;
  `THEME_PACKAGE_V2.md` states how adapted v1 packages are actually resolved.

Evidence: fresh configure and build in `build-codex-task-0033`, 57 of 57
CTests excluding the smoke, then `rendering-import-smoke` passed in 68.8 s
against its 120 s budget with the new scenario, `git diff --check` clean. The
closure was reached with two proved corrections after the live check failed,
each recorded above; the temporary diagnostics used to prove the free-host
cause were removed.

## TASK-0033 — free and multi-shape content, geometry, transformed input, rotation, and lifecycle verification

AD-0013 is closed under the evidence boundary below. Its four phases follow the
TASK-0032 corrective closure in this working tree.

### Phase A — free content semantics and panel-specific order

- A free panel's content type is its record's `type`. The applet's
  `panelType=empty` is an ownership marker and is no longer consulted for what
  a free host shows. `empty` shows nothing, `launcher` the panel's own ordered
  entries, `tasks` the running applications, and `hybrid` the panel's entries
  followed by running-only applications; a running instance of a pinned
  desktop entry is merged into that entry, which keeps its identity and gains
  the running state plus `runningAppId` for window actions.
- `PanelContent.entryOrder` (`contentOrder`) is one canonical ordered list of
  `free-url:` ids across the panel's entries, derived deterministically for
  legacy records and repaired when a stored order names unknown or repeated
  ids. It is Internal: it changes only through the content operations.
- `PanelContentTransaction` (`src/panel/`) is the pure add/remove/move/set-order
  transaction; `PanelWindow` exposes `addPanelEntries`, `removePanelEntry`,
  `movePanelEntryBefore`, `setPanelEntryOrder` and `panelEntryOrder`, each
  committed as the next settings revision through the same registry path as
  every other change. Native panels refuse them; `moveDockEntryBefore` refuses
  free ids; `pinPanelUrls` and `removePanelContent` are compatibility
  wrappers. An application id is pinned to a free panel as its desktop file,
  so the free panel never references the global pin list.
- The applet routes free reorder, unpin, running-only pin and drops to the
  panel operations by `panelEntryId`, targets window actions at
  `runningAppId`, and follows task-model churn only for `tasks` and `hybrid`
  free panels (`FreeEntryPolicy.followsTaskModel`).

### Phase B — geometry hardening

- `LayoutEngine` coerces every numeric input through one finite guard, shares
  one sweep table between open-path entries and their surface, keeps the fan's
  historical angle frame, sizes the `diagonal` layout so its last entry stays
  inside the panel, and makes `upright` mean upright for the canonical and live
  profiles while the frozen `runtime` profile keeps its legacy tilt.
- The geometry test now runs a property matrix of every layout at counts 0, 1,
  7 and 24 against five hostile input sets, and asserts deterministic order and
  direction, upright versus tangent orientation, and entry-to-surface
  agreement; the visual harness checks sparse and dense radial layouts stay
  inside their bounds.

### Phase C — transformed input and whole-scene rotation

- `panelRotationMode`, `panelRotationSpeed` and `panelRotationTrigger` are
  editor fields in `panels-layout`, gated by `whole-panel-rotation` (never
  available on a native host) and offered only for radial layouts. The
  configured values persist; the running angle (`sceneRotation`) is transient.
  The trigger vocabulary is `idle` and `hover`; a `manual` rotation trigger was
  not added because nothing would produce it.
- `SceneRotationController` yields one angle offset and pauses for drag, Edit
  Mode, configuration, concealment and reduced motion; `PanelScene` adds the
  offset to the configured layout angle and feeds the sum to every geometry
  call, keeps a square envelope while rotation is enabled, and centres open
  paths on it so an arc pivots on its own circle centre.
- `GeometryHitRegion` is the scene's `containmentMask` for free, non-skinned
  radial scenes: input is accepted on the drawn band and on the entries at the
  effective angle; the empty interior and corners pass through. This narrows
  Qt Quick item hit testing only, and `nonrectangular-input` remains
  unclaimed because a Plasma desktop applet is still a rectangle to the
  compositor.
- Previews report rotation but never animate it.

### Phase D — lifecycle and integration verification

- The isolated lifecycle matrix (`tests/run-plasma-lifecycle.sh`, out of band)
  exercises free content semantics, panel-specific reorder, native and shared
  refusals, the ring-plus-rotation configuration, and persistence of order and
  rotation through the real PlasmaShell restart and a service restart, on the
  template free host, before the existing verified removal.
- The staged smoke configures a rotating procedural ring on the private free
  host through the ordinary transaction, requires the backend to publish the
  rotation with the capability available and the applet host to stay alive
  without QML errors, then restores the cyan energy panel.

### Verification boundary

- Fresh configure and build in `build-codex-task-0033` on `f61c9ab` plus this
  working tree. Phase gates: Phase A 58 of 58 CTests excluding the smoke and
  `rendering-import-smoke` in 67.7 s; Phase B 58 of 58 and 68.4 s; Phase C 60
  of 60 and 68.3 s; Phase D smoke with the rotation scenario in 69.0 s, all
  against the 120 s budget. Final gate on the finished tree: the incremental
  build rebuilt nothing, and 61 of 61 CTests passed including the smoke in
  68.0 s. `git diff --check` is clean.
- The isolated lifecycle matrix, run out of band as
  `ARCHDOCK_BUILD_DIR="$PWD/build-codex-task-0033" bash tests/run-plasma-lifecycle.sh`,
  completed all 35 phases on its fifth attempt in 3 min 57 s, including the
  free content, order and rotation phase and both persistence phases after
  the real PlasmaShell restart and the service restart. The first attempt died
  silently on a `grep` exit status under `set -e` in the new phase, which was
  corrected. Attempts two and three passed the new phase and failed later in
  pre-existing native placement phases (`setNativePanelType hybrid` returned
  false; `readback-mismatch` on `fixedLength`), and attempt four failed at
  native panel creation with `readback-mismatch` (observed 88, requested 720).
  The same creation failure with the same values reproduced on an untouched
  export of `f61c9ab` built and run from a scratch directory, so the
  intermittent read-back failures are environmental and predate this task.
  They are not corrected here.
- Whole-scene turning is proved offscreen by `scene-rotation-test`; the live
  smoke proves the rotating configuration reaches the applet and the applet
  keeps running. No desktop observation was made and the live desktop was
  not touched.
- `build-codex-task-0014` remains tracked from an earlier session; removing
  it needs `git rm -r build-codex-task-0014`, a Git-state change reserved to
  the owner.

### Known limitations of this work

- The input region is item-level. Outside the applet's rectangle nothing is
  claimed; inside it, the compositor still delivers events to the applet
  window and Qt Quick declines them off the band.
- The live smoke proves the rotating configuration reaches the applet and that
  the applet keeps running; that the scene visibly turns is proved by the
  offscreen scene test, not by observation on a desktop.
- Free entries are local URLs. A running application pinned to a free panel
  becomes its desktop file; an application the model cannot locate a desktop
  file for cannot be pinned to a free panel.

## TASK-0034 — baked 2.5D ring, octagonal, and arc themes

AD-0014 is closed under the evidence boundary below. Its three phases follow
TASK-0033.

### Phase A — the baked 2.5D renderer contract

- Theme Package v2 gains `tracks`: anchor paths in the artwork's own
  coordinate space that say where real icons stand and how far they shrink.
  A track declares a shape (`ellipse`, `polygon`, `arc`), a centre, two radii,
  a start and sweep, optional polygon sides, a required `depth` block
  (`farScale`, `nearScale`, `occlusionDepth`) and an optional bounded `tilt`.
  Layer roles gain `rear` and `foreground`. A package that declares
  `baked2.5d` without a track is rejected as `renderer-asset-mismatch`:
  artwork alone is a flat picture, not a depth renderer.
- `LayoutEngine` gains `trackMetrics()`, `trackEntryGeometry()`,
  `trackPoint()`, `trackTiltFactor()` and `trackSupportsRotation()`. The
  configured layout radius drives one uniform artwork scale; the declared tilt
  is applied to the track and the drawn platform together so icons keep
  sitting on the artwork; the scene box is the union of the platform and every
  scaled icon, measured around the whole closed path while the scene rotates
  so a turning ring never asks its host to resize.
- Depth is normalized: 0 at the far edge, 1 at the near edge. An entry's `z`
  is its depth and the theme's `occlusionDepth` becomes the `z` of the
  foreground layers `PanelScene` instantiates among the entries. That ordering
  is the only reason a real icon can pass behind a platform rim. Logical entry
  order is untouched; only paint order changes.
- `PanelBaked25D.qml` draws the platform: rear, shadow, reflection, glow and
  overlay behind the entries, and a `foregroundComponent` the scene
  interleaves with them. It requires no Qt Quick 3D module and declares no
  mesh; `ValidateRenderingModule.cmake` now fails the build if any shared
  rendering source imports one.
- `ThemeStateSelection.js` is the single Theme v2 state and layer selection
  contract. `PanelSkin2D` was refactored onto it rather than the baked
  renderer growing a second copy, so a state, a hover and an opening crossfade
  cannot mean two different things depending on which renderer drew the panel.
- The baked renderer is installed and enabled for the **free desktop host
  only**; a native edge panel resolves `renderer-host-unsupported` and falls
  back. The radial mechanism's required-tier string was canonicalised from
  `baked25d` to `baked2.5d` so it can be compared against the real tier.
- Input is the package alpha mask positioned at the platform rectangle,
  combined with the entry rectangles; `activeInputRegionKind` reports
  `platform-mask`.

### Phase B — ring, octagonal, and arc families

- Three original clean-room packages ship: `ring-platform-blue`,
  `octagon-platform-steel` and `arc-platform-orange`. Each is a perspective
  annulus with separable rear, foreground rim, shadow, reflection and neutral
  glow layers, a transparent centre on the closed families, and an input mask
  that matches the stroked drawn silhouette. Each declares one track, four
  states, four input masks, and `procedural2d` as its only fallback.
- The 42 class-F and class-G screenshots remain opaque, redistribution
  unknown and non-installable. Three were consulted as broad-concept
  references only; the rights boundary and the deterministic recipe are in
  `assets/source-samples/perspective/`. No screenshot pixel entered a package,
  and no package draws a placeholder icon, because real icons are placed by
  the track instead.
- The built-in catalog grows from 12 to 15 themes. Each perspective entry
  carries `presetIntent` naming its future Panel Preset id
  (`circular-blue-ring`, `octagonal-platform`, `orange-arc-dock`) and a safe
  fallback theme and tier, which is the lineage TASK-0040 consumes.

### Phase C — depth, fallback, resources and documentation

- `PanelSkinLayer2D` gains a raster budget. Skins keep Qt's behaviour;
  baked layers rasterise at the drawn size capped at 2048 pixels per axis and
  are not kept in the shared pixmap cache, so switching families releases the
  previous platform's textures.
- Fallback is truthful for every failure mode: a missing platform or mask
  falls back to procedural 2D with a reason while keeping every entry, and a
  missing decorative layer is skipped and counted without costing the tier.

### Verification boundary

- Fresh configure and build in `build-codex-task-0034`. Phase gates: Phase A
  62 of 62 CTests including the private-session smoke; Phase B 63 of 63;
  Phase C 63 of 63. `git diff --check` is clean.
- `panel-baked-25d-test` (44 cases) proves the renderer contract offscreen,
  including an A/B pixel proof that the same icon at the same place is hidden
  by the foreground band at `occlusionDepth` 0.5 and drawn over it at 0, that
  depth order is stable across repeated reads, that logical order survives
  depth sorting, and that the glow pulse stops when concealed and under
  reduced motion.
- `baked-25d-asset-test` (9 cases) proves provenance and asset hygiene,
  including a pixel comparison that every pixel the package paints lies inside
  its input mask.
- The staged smoke selects all three families on the private free host through
  the ordinary settings transaction; each resolves `baked2.5d` with its own
  staged manifest. It then performs 16 theme changes across the three families
  and the cyan energy skin: the private PlasmaShell's resident memory went
  from 653580 kB to 649684 kB, a decrease of 3896 kB, so repeated theme
  changes release their textures rather than accumulating them.
- One intermittent failure was observed: on the first run of the extended
  smoke, the pre-existing in-session
  `PanelWindowCapabilityTest::iconPropertiesPublicInteractionIsTransactional`
  failed amid xdg-desktop-portal and PipeWire registration warnings. Four
  consecutive re-runs passed. The failure is in an interaction test this task
  did not touch and is treated as environmental.
- The isolated Plasma lifecycle matrix (`tests/run-plasma-lifecycle.sh`) was
  not run: no TASK-0034 phase requires it, and this task changes no panel
  lifecycle behaviour.

### Defects found and corrected in adjacent code

- `GeometryHitRegion.contains()` was declared without type annotations, so Qt
  never accepted it as a `containmentMask` and logged "Object set as mask does
  not have an invokable contains method" while silently falling back to the
  plain rectangle. TASK-0033's `geometry-band` input narrowing was therefore
  reported but not applied. The signature is now `contains(point): bool` and
  the warning is gone from the rotation suite as well.
- `layoutRadius` was offered for every radial layout except the polygon
  family, although `LayoutEngine` sizes those layouts from that radius. An
  octagonal panel could not be sized at all and the settings transaction
  refused the field. The polygon layouts were added to its editor gate.

### Known limitations of this work

- `collapse-radial` is still an interface only. It reports the tier it needs
  and falls back to a centred clip and fade; no shipped perspective package
  declares it. (Stale since the Cyan and Orange 3D packages declared it with
  mesh parts; ADFIX-TASK-001 draws it as an iris in true 3D.) A real iris mechanism is not part of TASK-0034 and remains
  open for the owner to schedule.
- Tilt is read from the internal `surface.parameters2_5D` map and clamped to
  the theme's declared range. No editor exposes it, so no visible control
  claims it.
- Input narrowing remains item-level. Outside the applet's rectangle nothing
  is claimed, and `nonrectangular-input` stays unclaimed.
- The perspective families are free-desktop only. A native edge panel cannot
  present them and falls back to procedural 2D.
- Frame timing was not measured. The performance evidence is bounded resident
  memory across repeated theme changes plus a surviving, error-free applet.

## TASK-0035 — optional true-3D capability and base scene renderer

### Phase A and implementation boundary

Phase A completed before Phase B began. `ARCHDOCK_ENABLE_QUICK3D` supports
OFF/AUTO/ON, with generated C++ and QML facts, optional resource packaging,
consumer import/backend probing, precise diagnostics and safe fallback.
During Phase A the scene-built fact was false. Phase B now supplies the real
scene, so ON and discovered AUTO report both build facts true; OFF reports
both false. Saved settings cannot override them. The final combined gates
below reverify every Phase A acceptance criterion against the completed code.

### Phase B implementation

- `PanelScene3D.qml` and `IconStyle3D.qml` use native Qt Quick 3D meshes,
  perspective camera, two lights, materials, emission and a validated texture.
  The original cyan platform has bevels, side walls and an underside, with
  192 vertices and 96 triangles. Each icon base uses actual mesh geometry.
- Theme v2 now has an optional strict `scene3D` contract. Mesh/material JSON
  is bounded and validated; executable package shaders, scripts and QML are
  not accepted. Missing resources fail safely. The core remains independent
  of the optional native module.
- The loader follows the declared fallback order. Baked fallback uses its
  anchor track, and skinned fallback uses its content bounds. Real entries,
  logical hit targets and accessibility remain in the shared 2D delegates.
- Low/medium/high quality uses render scales 0.5/0.75/1, axis caps
  1024/1536/2048, and off/2/4-sample antialiasing. Persisted quality is bounded
  and reversible. Studio hides detail controls when unavailable or off.
- Whole-panel rotation is a separate renderer capability. The base scene
  reports `renderer-rotation-unavailable`; supported 2D fallback keeps its
  rotation behavior. No TASK-0036 motion implementation is claimed.

See [shared-renderer.md](shared-renderer.md#base-true-3d-renderer) and
[THEME_PACKAGE_V2.md](THEME_PACKAGE_V2.md#5a-optional-3d-scene) for contracts.

### Blockers diagnosed and repaired

| Boundary | Proved cause and bounded repair | Verification |
| --- | --- | --- |
| Private service ownership | KWin requests Arch Dock during the Icon Properties startup check, activating the staged service before the explicit launcher. The launcher forwards settings and exits. The smoke now tracks the actual unique D-Bus owner/PID, validates staged executable and private XDG/bus identity, detects replacement, and uses pidfd-safe cleanup. | Narrow ownership pass; every final private smoke pass. AUTO owner 214193, forwarder 214747 exited successfully. |
| Private desktop creation | Calling `desktopForScreen(0)` during startup could create a metadata-free desktop before the activity/containment existed, yielding AppletError. The smoke waits for and selects the initialized desktop, with guarded failed-creation cleanup. | Real native and free applets created in every final mode. |
| Private native startup | Manual fixture creation raced normal service recovery and its revision change. The harness waits for the actual recovered, ownership-verified native panel instead. A cleanup exit race is accepted only when the pidfd confirms exit. | Full private startup, revision and owner checks pass. |
| Qt sequence projections | Qt sequential containers are array-like but `Array.isArray()` returns false. Snapshot copying discarded their shape. SettingsEditorModel and CapabilityModel now preserve nested sequences; loader tier lists are copied explicitly. | Native sequence regressions and private Studio pass. |
| Mesh icon alignment | Construction-time projection read uninitialized camera matrices. Camera-local mesh positions now map to logical pixel centers. | Two projected icon centers verified within one pixel; camera and quality checks pass. |
| Studio renderer switch | Full snapshots carry unchanged formerly available fields, which candidate validation rejected. Only unchanged previously available values may now survive a capability switch; unavailable changes and protected state still fail. | Public transaction regression; private 3D/2D/3D Apply and Cancel/reopen pass. |
| Cancel test | The new assertion inspected a closed preview instead of reopening saved state. The test now checks closure, saved 2D state and the reopened UI. | Private interaction pass. |
| Runtime fallback geometry/order | Baked and skin fallback selected artwork while retaining procedural geometry; the loader also ignored procedural-first ordering. Geometry now follows the selected fallback, in declared order. | 45/45 baked QML checks and 14/14 shared scene checks. |
| Catalog fixtures | Old assertions expected 15 themes, ten packages and no 3D profile. They now assert 16 themes, eleven packages and exactly one mesh profile, retaining prior family checks. | All four affected targets pass; full suites pass. |
| Renderer rotation gate | Host/theme rotation was exposed without renderer support. An explicit renderer fact now gates the resolution, runtime and editor. | Public API regression and final ON/OFF/AUTO suites pass. |

### Final verification — 2026-09-09

All modes used separate fresh out-of-tree Debug configurations under
`/tmp/archdock-task0035-resume.JvaKHyp4/`. ON and OFF were rebuilt after the
focused corrections. AUTO was configured and built from scratch after the
last code change. All builds and CTests ran serially.

| Mode | Configure | Build facts: module / scene | Full CTest |
| --- | --- | --- | --- |
| OFF | PASS; `-DARCHDOCK_ENABLE_QUICK3D=OFF -DCMAKE_DISABLE_FIND_PACKAGE_Qt6Quick3D=TRUE` | 0 / 0 | 65/65, 126.74 s |
| AUTO | PASS; discovered `/usr/lib/cmake/Qt6Quick3D` | 1 / 1 | 65/65, 132.36 s |
| ON | PASS; required installed Quick3D | 1 / 1 | 65/65, 132.33 s |

The commands were `cmake -S . -B <fresh-directory>` with each mode above and
`-DCMAKE_BUILD_TYPE=Debug`, `cmake --build <directory> --parallel 1`, then
`ctest --test-dir <directory> --output-on-failure --parallel 1`. The parent
test environment used an intentionally nonexistent session-bus address; the
smoke creates its own private bus. No mode links the core executable to
Quick3D. Staged install and optional-resource presence/absence passed.

Enabled scene tests observed 33,674 nontransparent mesh pixels, verified two
mesh icon centers, camera changes, quality reversal and missing mesh/texture
fallback. ON and AUTO captures were byte-identical and the ON capture was
visually inspected. The real staged free applet reported rendered frames,
96 platform triangles, and quality targets 344×344 → 688×688 → 344×344 for
low/high/low. OFF reported requested `true3d`, effective `procedural2d`, reason
`renderer-not-installed`, no 3D frame and no 3D quality control.

The first broad ON gate exposed four catalog targets with stale expectations;
those failures were diagnosed before correction. They are not counted as a
pass. The final totals above are complete reruns after corrections. Required
module, fallback, editor, package, geometry, staged applet, ownership and
resource-cycle checks all passed. Personal desktop, physical GPU/monitor and
hardware hotplug acceptance were not performed or claimed.

### Acceptance criteria

| Phase | Criterion | Result |
| --- | --- | --- |
| A | Core configures/builds without 3D | PASS — OFF clean configure/build and full suite |
| A | Availability is independent of saved settings | PASS — generated facts and consumer probe tests |
| A | 3D controls absent when unavailable | PASS — OFF private Studio and missing-module/software tests |
| A | Deterministic fallback | PASS — declared-order, baked/skin geometry and real OFF applet checks |
| B | Actual mesh scene renders with capability | PASS — pixel checks and real staged applet frames |
| B | Missing mesh/texture falls back without crashing | PASS — package and private scene tests |
| B | Quality bounded and reversible | PASS — schema persistence, pixels and live low/high/low targets |
| B | 2D build independent | PASS — OFF build, omitted optional files, core dependency check and 65/65 CTest |

## TASK-0036 — resumed Phase A investigation, 2026-09-19

Historical run: the glyph-motion failure below is superseded by the
TASK-0036 blocker-repair record later in this document.

**Status: BLOCKED in Phase A. Phase B has not started.** The earlier approved
plan and implementation were reused after the owner explicitly requested
completion of TASK-0036. No renderer workaround was applied without proof.

The inspected platform was Arch Linux, Plasma/KWin 6.7.5-1, Qt base 6.11.2-3,
Qt Declarative 6.11.2-2, Qt Quick 3D 6.11.2-1, and KCoreAddons 6.30.0-1.
The complete fresh ON Debug build passed using the installed Make generator.
An initial Ninja configuration invocation failed because Ninja is absent;
the approved default-generator command succeeded in a separate fresh directory.

The first private Wayland reproduction measured a mesh glyph Y angle change
from 11.6471 to 46.9412 degrees, a valid `application-x-executable` icon, and
28.8 by 28.8 source dimensions, but identical before/after viewport pixels.
The captures showed the platform without the glyph. The focused diagnostic
pass additionally checked provider sizing, source/texture captures, material
sampling, and full-window capture. Full-window captures were also unchanged.
These observations do not establish a production correction or blame KDE/Qt.
Temporary state-changing diagnostic code was removed; the retained test adds
non-null image checks, optional viewport/full-window evidence captures and an
informative failure message, preserving the visible-motion requirement.

| Fresh verification | Result |
| --- | --- |
| Pack SHA-256 integrity | PASS, 174/174 manifest entries |
| ON configure and complete serial build | PASS |
| Targeted renderer rebuilds after diagnostic changes | PASS |
| Private rendering smoke | FAIL in each of four diagnostic invocations at the unchanged-pixels assertion; private renderer QtTest reports 5 passed, 1 failed per invocation |
| Full CTest | NOT RUN in this resumed session; the unresolved runtime gate stopped later verification |
| Phase B OFF/AUTO/ON and service-restart matrix | NOT EXECUTED |
| Final diff and cleanup | PASS — `git diff --check`; four private session roots absent, no process retaining their private environment, task-owned temporary build/logs/captures removed |

Exact build and initial reproduction commands (the temporary root was task-owned):

```bash
cmake -S '/mnt/F/Arch Dock' -B /tmp/archdock-task0036-resume.yEoOWWXB/phase-a-on \
  -DCMAKE_BUILD_TYPE=Debug -DARCHDOCK_ENABLE_QUICK3D=ON
cmake --build /tmp/archdock-task0036-resume.yEoOWWXB/phase-a-on --parallel 1
env DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/archdock-task0036-resume.yEoOWWXB/no-parent-bus \
  ARCHDOCK_SCENE_EVIDENCE_DIR=/tmp/archdock-task0036-resume.yEoOWWXB/evidence \
  ctest --test-dir /tmp/archdock-task0036-resume.yEoOWWXB/phase-a-on \
  -R '^rendering-import-smoke$' --output-on-failure --parallel 1
```

The diagnostic directory must exist when supplying `ARCHDOCK_SCENE_EVIDENCE_DIR`.
The smoke staged the build and used a disposable private D-Bus and virtual
KWin Wayland session. It failed before the subsequent Studio, Plasma applet,
live fallback and recovery stages. No personal-desktop acceptance is claimed.

| Acceptance criterion | Current result |
| --- | --- |
| A: 3D motion corresponds to logical profiles | FAIL at visual verification; numeric Y mapping passes |
| A: No conflict/orphan after theme change | NOT EXECUTED to completion |
| A: Reduced-motion static/low-motion states | NOT EXECUTED in the new 3D runtime path |
| A: Unsupported themes hide part controls | Prior backend tests passed; private UI acceptance NOT EXECUTED |
| B: Failure cannot crash or remove the panel | NOT EXECUTED |
| B: Saved intent remains truthful when unavailable | NOT EXECUTED to Phase B acceptance |
| B: Detailed controls disappear when off/unsupported | NOT EXECUTED to Phase B acceptance |
| B: 2D/2.5D remain usable | Phase B matrix NOT EXECUTED |

## TASK-0037 — partial preview implementation, 2026-09-19

Historical implementation run: its changes are now committed as `4cdb234`.
The current full-suite stopping point is recorded in the blocker repair below.

**Status: BLOCKED in Phase A. Phases B and C have not started.** The owner
explicitly requested continuation from the existing TASK-0037 plan after the
TASK-0036 investigation, then supplied
`APPROVED: IMPLEMENT TASK-0037 EXACTLY AS PLANNED.` A subsequent pause was
lifted before implementation resumed. This sequencing exception does not
close TASK-0036 or waive a phase gate. The existing audit, plan and verified
pack inventory were reused; no replacement plan or delegated agent was used.

The platform for this work was Arch Linux, Plasma/KWin 6.7.5-1, Qt base
6.11.2-3, Qt Declarative 6.11.2-2, KCoreAddons/KService/KIO 6.30.0-1 and
KPipeWire 6.7.5-1. No dependency was installed. KService/KIO launch and desktop
actions remain planned Phase B work, with no CMake dependency added yet.

### Implemented Phase A behavior and reuse

Window capability flags and caption changes flow through the existing KWin
watcher and WindowModel. A small `WindowPreviewModel` projection derives
per-window IDs, titles, active/minimized states and action availability from
that authoritative model. DockModel exposes those rows through its existing
model roles and snapshots; free-panel pinned entries reuse the same snapshot
merge. No second window tracker or new PanelWindow D-Bus method was added.

The shared `WindowPreviewPopup` provides title/state rows, keyboard navigation,
specific-ID selection, live row updates and safe empty-list dismissal. The
Plasma host uses `PlasmaCore.Dialog`, existing PanelScene anchors and the
presentation controller's preview guard. Hover or the new Windows menu item
opens it; menu handoff keeps the guard held. Edit/drag/input restrictions and
backend disappearance close or prevent the preview. Phase A adds selection
only; minimize, restore, close, New Instance and desktop actions remain Phase B.

The optional KDE adapter uses `TaskManager.ScreencastingRequest` and
`PipeWireSourceItem`. Missing imports or unavailable frames leave the title
list usable. Installed QML types and upstream KPipeWire source were inspected:
the stream must be visible to obtain its first frame, so it is not hidden
behind its own readiness property. A focused QML fixture checks that lifecycle;
it does not prove a live thumbnail stream. Actual thumbnail availability in
the target session remains unverified.

The private multi-window fixture reuses the existing C++ Qt/PanelWindow test
target because PySide6 is absent. It creates two real QQuickWindows in the
existing disposable KWin session and checks watcher updates and ID-based
selection. This changes fixture placement only. The fixture is integrated but
was not reached at the failed runtime gate; no live acceptance is claimed.

Files first changed in implementation order (subsequent focused corrections
remain within these files):

| Order | File(s) | Purpose |
| --- | --- | --- |
| 1 | `src/WindowItem.h` | Per-window capability facts |
| 2 | `src/WindowModel.h`, `src/WindowModel.cpp` | Append roles and update notifications |
| 3 | `src/WindowWatcher.cpp` | Parse capabilities through existing payloads |
| 4 | `kwin-script/contents/code/main.js` | Native capability facts and caption updates |
| 5 | `src/content/WindowPreviewModel.h`, `src/content/WindowPreviewModel.cpp` | Reusable projection with title fallback |
| 6 | `tests/WindowPreviewModelTest.cpp` | Projection, update and removal coverage |
| 7 | `CMakeLists.txt` | Source/test registration and shared-QML packaging |
| 8 | `src/DockModel.h`, `src/DockModel.cpp` | Preview roles and snapshots |
| 9 | `tests/DockModelTest.cpp` | Group updates and exact-ID selection |
| 10 | `src/panel/PanelWindow.cpp` | Free-panel snapshot merge |
| 11 | `tests/PanelWindowCapabilityTest.cpp` | Merge assertions and private KWin fixture |
| 12 | `qml/ArchDock/Rendering/previews/WindowPreviewPopup.qml` | Shared preview content |
| 13 | `qml/ArchDock/Rendering/qmldir` | Register shared component |
| 14 | `tests/tst_WindowPreviewPopup.qml` | Selection, updates, fallback, guards and anchor mapping |
| 15 | `plasma-dock-widget/contents/ui/WindowPreviewHost.qml` | Plasma popup lifecycle and anchoring |
| 16 | `plasma-dock-widget/contents/ui/KdeWindowThumbnail.qml` | Optional KDE/PipeWire adapter |
| 17 | `plasma-dock-widget/contents/ui/DockEntry.qml` | Hover/menu entry points and guard handoff |
| 18 | `plasma-dock-widget/contents/ui/main.qml` | Bind snapshots, anchors, guards and selection |
| 19 | `tests/tst_DockEntry.qml` | Menu routing, input restrictions and guard handoff |
| 20 | `tests/ValidateRenderingModule.cmake` | Include popup in host-neutral boundary check |
| 21 | `tests/run-rendering-import-smoke.sh` | Reuse private harness for new runtime fixtures |
| 22 | `docs/CURRENT_STATE.md`, `docs/RELEASE_CHECKLIST.md` | Record partial implementation and blocked acceptance |

### Fresh verification and exact stopping boundary

| Verification | Result |
| --- | --- |
| Consolidated pack integrity at planning | PASS, 174/174 manifest entries; reused during implementation |
| Fresh Debug AUTO configure, Unix Makefiles | PASS |
| Complete serial build and final refresh after corrections | PASS |
| Focused model/backend/QML/guard/host-neutral selection | PASS, 7/7 CTest entries |
| Final full available CTest invocation | FAIL, 54 passed, 1 failed, 12 not run; 67 registered, stopped at first failure |
| Window preview model unit cases | PASS, 4 passed, 0 failed |
| Dock model unit cases | PASS, 9 passed, 0 failed |
| PanelWindow headless cases | 23 passed, 0 failed, 1 skipped; private grouped-window case requires the disposable session |
| Window preview QML cases | PASS, 13 passed, 0 failed; offscreen evidence only |
| Guard interaction / DockEntry QML cases | PASS, 8 / 13 passed, 0 failed |
| C++/JavaScript/shell syntax and QML lint checks | PASS; lint warnings are not live acceptance |
| Private renderer capability cases | FAIL, 5 passed, 1 failed at unchanged mesh-glyph pixels |
| New private grouped-window and popup checks | NOT EXECUTED; earlier renderer assertion stopped the smoke |
| Full native-edge/free-layout action matrix | NOT EXECUTED; Phase C not started |

The exact fresh build and final phase gate were:

```bash
cmake -S '/mnt/F/Arch Dock' -B /tmp/archdock-task0037.obs1WOQt/build \
  -G 'Unix Makefiles' -DCMAKE_BUILD_TYPE=Debug -DARCHDOCK_ENABLE_QUICK3D=AUTO
cmake --build /tmp/archdock-task0037.obs1WOQt/build --parallel 1
env DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/archdock-task0037.obs1WOQt/no-parent-bus \
  ctest --test-dir /tmp/archdock-task0037.obs1WOQt/build \
  --output-on-failure --parallel 1 --stop-on-failure
```

CTest stopped at test 55, `rendering-import-smoke`, after 58.21 seconds total.
Staged module imports and the existing preview/parity checks passed. Inside
the private KWin session, `RendererCapabilityTest::realScenePixelsQualityAndFallback`
then failed at `tests/RendererCapabilityTest.cpp:259`:

```text
'turning != advanced' returned FALSE.
Mesh glyph angle 11.6471 -> 46.9412 produced unchanged pixels;
glyph source=application-x-executable valid=1 size=28.8x28.8
```

The focused diagnostic comparison confirmed both that test and
`qml/ArchDock/Rendering/optional3d/PanelScene3D.qml` are unchanged from `HEAD`.
This reproduces the documented TASK-0036 blocker. No speculative renderer
change, test bypass or repeated smoke was attempted. The contract requires
stopping here rather than continuing into TASK-0037 Phase B.

The pending live target remains the existing harness command below, after a
proved TASK-0036 correction and a fresh build. It was not invoked separately
after the full suite failed, and is not an environment waiver:

```bash
env DBUS_SESSION_BUS_ADDRESS="unix:path=$task37_root/no-parent-bus" \
  ctest --test-dir "$task37_build" \
  -R '^rendering-import-smoke$' --output-on-failure --parallel 1
```

### Inherited acceptance status

`NOT EXECUTED` below means the full acceptance check remains outstanding;
passing unit/offscreen subsets do not close required live checks.

| Phase / criterion | Result and evidence boundary |
| --- | --- |
| A: Multiple windows individually show correct titles/states | NOT EXECUTED to live acceptance; model/snapshot/QML subsets pass |
| A: No-thumbnail environments remain fully usable | NOT EXECUTED to live acceptance; offscreen title-list selection and fallback pass |
| A: Last-window removal safely dismisses/updates the popup | NOT EXECUTED to live acceptance; model removal and QML dismissal/guard release pass |
| A: Positioning works on all edges/free layouts | NOT EXECUTED to live acceptance; QML location mapping covers four edges and representative ring/arc directions |
| B: Every shown action has a backend path | NOT EXECUTED; Phase B not started |
| B: Specific actions target the selected ID | NOT EXECUTED for the full action set; existing selection path has passing unit coverage |
| B: Running-only/transient entries hide invalid actions | NOT EXECUTED; Phase B not started |
| B: Menu dismissal and guards remain correct | NOT EXECUTED for Phase B; Phase A guard/handoff subsets pass |
| C: Multiple windows individually seen and controlled | NOT EXECUTED; Phase C not started |
| C: No stale action remains after removal | NOT EXECUTED for the full action set; Phase A selection rejects removed IDs |
| C: Popup/menu clicks do not launch the underlying icon | NOT EXECUTED to live acceptance; Phase A menu routing subset passes |
| C: All targeted/full tests pass | FAIL; mandatory full suite stopped at the pre-existing renderer failure |

No release checkbox or task-completion gate is closed. Phase B individual
actions and Phase C full regression/runtime coverage remain owned by TASK-0037;
they have not been deferred to another task. TASK-0036 owns the renderer blocker.

Final cleanup and whitespace checks passed. The smoke's private root
`/tmp/archdock-rendering-import.KMSQ5o` is absent, no process retained its private
environment or the task build's executable/working directory, and the owned
`/tmp/archdock-task0037.obs1WOQt` build/log/probe root was removed after recording
the evidence above. The source changes remain unstaged for owner review.

## TASK-0036 — glyph-motion blocker repair, 2026-09-19

Historical repair, committed by the owner as `d7c6021`. Its grouped-window
arrival failure is superseded by the prerequisite investigation below.

**Original blocker: RESOLVED. Integrated gate: BLOCKED at TASK-0037.** The owner
requested resolving the predecessor blocker before TASK-0038 planning. The
existing TASK-0036 plan, implementation and earlier diagnostics were reused.
This repair does not close TASK-0036 Phase B or complete TASK-0037.

The inspected platform was Arch Linux, Plasma/KWin 6.7.5-1, Qt base 6.11.2-3,
Qt Declarative 6.11.2-2, Qt Quick 3D 6.11.2-1 and Kirigami 6.30.0-1. No new
dependency or KWin window rule was needed.

### Proven cause and retained changes

The unchanged renderer test reproduced the original failure in a fresh private
KWin Wayland session. The glyph's named icon, `application-x-executable`, had
Kirigami `status: Error` despite `valid: true`. Both its own image capture and
its layer capture were entirely transparent. A correctly typed diagnostic
assignment removing the texture made the cube visible. Readback showed that
the earlier `QObject *` null assignment had not actually cleared the typed
texture property; its result could not exclude the texture source.

KDE's [Icon implementation](https://github.com/KDE/kirigami/blob/v6.30.0/src/primitives/icon.cpp)
can retain a non-null transparent image after an unsuccessful icon lookup.
The retained test therefore reuses `tests/fixtures/icon-style-v1/assets/base.svg`
as a deterministic glyph source. It requires native `Ready` status and more
than 100 nontransparent source pixels before asserting that actual mesh
rotation changes viewport pixels. The existing motion/channel, input geometry,
concealment, reduced-motion and fallback assertions remain enforced.

Once motion passed, the same test reached two cleanup boundaries:

- `PanelSurfaceLoader.qml` dereferenced `scene3D.texture` while a theme was
  being removed. Its three scene-input bindings now supply empty/null values
  during teardown, avoiding the QML error while preserving fallback reasons.
- The resource-limit check inspected a removed Repeater3D delegate before
  deferred deletion. It now waits for actual absence. This follows Qt's
  [Repeater3D ownership and deletion contract](https://doc.qt.io/qt-6/qml-qtquick3d-repeater3d.html#objectRemoved-signal);
  it does not remove or destroy the delegate manually.

File change order: renderer test diagnostics and fixture/precondition repair;
surface-loader teardown guard; renderer test deletion wait; this evidence
document; release checklist. Temporary diagnostic mutations were removed.
The production mesh, texture-provider and motion implementation was preserved.

### Fresh evidence

| Check | Result |
| --- | --- |
| Active pack integrity | PASS, 174/174 manifest entries |
| Fresh ON Debug configure and complete serial build | PASS |
| Focused PanelScene CTest | PASS, 1/1 |
| Repaired motion/fallback case in private KWin Wayland | PASS, 3 QtTest cases including setup/cleanup |
| Staged private renderer suite inside `rendering-import-smoke` | PASS, 6/6; 34,878 visible mesh pixels; physical glyph motion, parts, concealment, reduced motion, quality, active fallback and bounded recovery |
| Full CTest, stop on first failure | FAIL, 54 passed, 1 failed, 12 not run of 67 registered; 76.47 seconds |
| First remaining failure | `PanelWindowCapabilityTest::groupedWindowsFollowLiveKWinUpdates`, `tests/PanelWindowCapabilityTest.cpp:157`; the first window title did not appear in WindowModel |
| Later private popup/editor/applet checks | NOT EXECUTED after the grouped-window failure |
| TASK-0036 Phase B OFF/AUTO/ON and service-restart completion matrix | NOT EXECUTED by this blocker repair |

The new failure is in the unchanged TASK-0037 fixture, after the renderer suite
has passed. No later phase, independent rerun of later smoke stages, or test
bypass was used. TASK-0036's supported-part UI acceptance and its complete
Phase A/full-suite gate remain unclosed; the targeted 3D motion, termination,
reduced-motion and resource-cleanup behavior above was directly observed.

The fresh build directory was
`/tmp/archdock-task0036-fix.3N1HXeqJ/on`. The integrated commands were:

```bash
cmake -S '/mnt/F/Arch Dock' -B "$task36_root/on" \
  -DCMAKE_BUILD_TYPE=Debug -DARCHDOCK_ENABLE_QUICK3D=ON
cmake --build "$task36_root/on" --parallel 1
env DBUS_SESSION_BUS_ADDRESS="unix:path=$task36_root/no-parent-bus" \
  ctest --test-dir "$task36_root/on" \
  --output-on-failure --parallel 1 --stop-on-failure
```

The pending integrated runtime target, after resolving the grouped-window
failure and making a fresh build, remains:

```bash
env DBUS_SESSION_BUS_ADDRESS="unix:path=$task36_root/no-parent-bus" \
  ctest --test-dir "$task36_root/on" \
  -R '^rendering-import-smoke$' --output-on-failure --parallel 1
```

All rendering evidence used private D-Bus/XDG state and virtual KWin Wayland;
it does not establish personal-desktop, hardware or monitor acceptance. The
smoke cleaned `/tmp/archdock-rendering-import.yYQk54`; no process retained the
private diagnostic environments. The task-owned build/log/capture root was
removed after recording these results. The final diff passed whitespace
checks. Source and evidence changes remain unstaged for owner review.

## TASK-0038 — approval and prerequisite watcher repair, 2026-09-19

Historical repair, committed by the owner as `7c16581`. Its remaining restore
failure is superseded by the verified repair below.

**Status: BLOCKED before Phase A.** The owner supplied
`APPROVED: IMPLEMENT TASK-0038 EXACTLY AS PLANNED.` The approved plan explicitly
retains predecessor closure as a gate. That approval is retained; another
TASK-0038 plan or repeated approval is not required. The earlier instruction
to resolve the blocker first authorized this bounded prerequisite repair.
No folder or segment implementation was started. An execution-order question
about completing the remaining predecessor phases versus an explicit sequencing
exception was pending when the integrated test reached another failure; no
exception or test waiver is assumed.

### Proven cause and correction

The active task pack passed all 174 manifest entries. Baseline and final HEAD
are `d7c6021f58437e11725fba7bdabf271815d4b3a3`, on clean-at-start `main`, matching
the local `origin/main` reference without fetching. The platform was Arch Linux,
Plasma/KWin 6.7.5-1 and Qt base 6.11.2-3 / Declarative 6.11.2-2.

A fresh targeted build reproduced the original grouped-window assertion at
line 157 in private virtual KWin Wayland. A private D-Bus trace showed actual
`windowAdded` messages for both fixture windows, addressed to
`local.WindowWatcher`, followed by `org.freedesktop.DBus.Error.UnknownInterface`:
`No such interface 'local.WindowWatcher' at object path '/WindowWatcher'`.

Without explicit class metadata, [Qt's interface-name generation](https://github.com/qt/qtbase/blob/v6.11.2/src/dbus/qdbusmisc.cpp)
depends on the application name. The fixture has a different application name
from the main executable. `src/WindowWatcher.h` now declares
`Q_CLASSINFO("D-Bus Interface", "local.WindowWatcher")`, preserving the existing
KWin script contract independently of executable identity. This is the only
functional change: two added lines including its explanatory comment. No
window rule, script, action implementation, assertion or timeout was changed.

### Verification and first unresolved boundary

| Check | Result |
| --- | --- |
| Fresh ON Debug configure and complete serial build | PASS |
| Original standalone grouped-window reproduction | FAIL at line 157; 2 passed, 1 failed including setup/cleanup; 15,298 ms |
| Unchanged standalone test after the interface correction | PASS, 3/3 QtTest cases, 446 ms; grouping, title update, minimize/restore/activation and removal; no UnknownInterface reply |
| Full CTest with stop on first failure | FAIL, 54 passed, 1 failed, 12 not run of 67 registered; 75.37 seconds |
| Staged private renderer suite inside the full run | PASS, 6/6 QtTest cases |
| Staged grouped-window fixture | Both window arrivals, grouping, title update and minimized readback passed; activation request accepted, but the second window remained minimized |
| First remaining failure | `PanelWindowCapabilityTest::groupedWindowsFollowLiveKWinUpdates`, `tests/PanelWindowCapabilityTest.cpp:184`, `!rowForId(secondId).value("minimized").toBool()` |
| Later private popup/editor/applet stages | NOT EXECUTED after the restore failure |
| TASK-0038 Phase A: layouts, unavailable paths, shared geometry, open-panel guard | NOT EXECUTED; implementation not started |
| TASK-0038 Phase B: single-segment equivalence, independent persistence/rendering, capabilities, entry ownership | NOT EXECUTED; implementation not started |

The standalone restore success does not establish integrated reliability.
The staged failure's cause is unproved. Read-only inspection traced the request
through `PanelWindow::activateDockWindow`, DockModel and
`KWinActionBridge::runScript`; no speculative change, retry of the failed suite
or later-phase execution followed. TASK-0036's remaining Phase A acceptance
and Phase B matrix, and TASK-0037's Phase A completion and Phases B/C remain open.

The task-owned root was `/tmp/archdock-task0038-prerequisite.wJ0qaf`. Commands
used its `build` subdirectory, created fresh for this investigation:

```bash
cmake -S '/mnt/F/Arch Dock' -B "$task38_root/build" \
  -DCMAKE_BUILD_TYPE=Debug -DARCHDOCK_ENABLE_QUICK3D=ON
cmake --build "$task38_root/build" --target panel-window-capability-test --parallel 1
# The private diagnostic ran this unchanged QtTest function before/after repair:
# panel-window-capability-test groupedWindowsFollowLiveKWinUpdates
cmake --build "$task38_root/build" --parallel 1
env DBUS_SESSION_BUS_ADDRESS="unix:path=$task38_root/no-parent-bus" \
  ctest --test-dir "$task38_root/build" \
  --output-on-failure --parallel 1 --stop-on-failure
```

After a proved correction to the restore failure, the pending integrated target
is the same full CTest command; a focused staged reproduction is:

```bash
env DBUS_SESSION_BUS_ADDRESS="unix:path=$task38_root/no-parent-bus" \
  ctest --test-dir "$task38_root/build" \
  -R '^rendering-import-smoke$' --output-on-failure --parallel 1
```

All execution used private D-Bus/XDG state and virtual KWin Wayland. The staged
smoke used `/tmp/archdock-rendering-import.ucAHrp`. These results do not prove
personal-desktop or hardware acceptance. File change order was WindowWatcher
interface declaration, this current-state record, then the release checklist.
The staged root is absent, no process retains either private environment or
task-owned executable/working directory, and the task-owned build, traces and
diagnostic harness were removed after recording this evidence. Whitespace
and local-document-link checks passed. Only the three stated files remain
modified and unstaged.

## TASK-0038 prerequisite — restore and fallback repair, 2026-09-19

**Status: COMPLETE for the failure repair.** The owner's instruction, "Some
things have failed, don't leave task with failed things", authorized resolving
the outstanding failures and continuing the existing verification sequence.
No replacement TASK-0038 plan, test waiver or sequencing exception was used.
Baseline and final HEAD are `7c16581485a3164ff379f7bca3c651a7bc267c58`.
The active pack passed all 174 manifest entries. Platform: Arch Linux,
Plasma/KWin 6.7.5-1, Qt base 6.11.2-3, Declarative 6.11.2-2 and
KCoreAddons 6.30.0-1.

### Causes and changes, in file order

1. `src/KWinActionBridge.cpp`: the bridge previously called KWin's global
   `start` after loading each action. [KWin's implementation](https://github.com/KDE/kwin/blob/Plasma/6.7/src/scripting/scripting.cpp)
   reapplies installed package enablement during that call. A private native
   probe using the actual watcher package metadata proved that its loaded
   state changed from true to false after global `start`. This removed window
   updates after activation and left the model's minimized state stale.
   Per-script `run` plus action-only cleanup preserved the watcher in the
   same probe. The bridge now uses that existing watcher API pattern, checks
   the returned script ID and execution reply, and cleans its own script
   after KWin's completion reply instead of a fixed 500 ms timer.
2. `tests/RendererCapabilityTest.cpp`: the first focused smoke then exposed
   an intermittent resource-limit test failure before reaching restore.
   Temporary readback logging proved that the injected geometry changed from
   1,000 entries / budget exceeded / resource-limit fallback to two entries /
   within budget / no fallback after rotation updated. `QObject::setProperty`
   retains a QML binding; [Qt documents that `QQmlProperty::write` detaches it](https://doc.qt.io/qt-6/qtqml-cppintegration-interactqmlfromcpp.html).
   Fault injection now uses the latter and checks the retained 1,000-entry
   value. The original fallback and deferred delegate-destruction checks
   remain. Temporary logging and its diagnostic delay were removed.
3. `docs/CURRENT_STATE.md`: current status, causes, fresh results and remaining
   phase boundaries.
4. `docs/RELEASE_CHECKLIST.md`: matching verification record without claiming
   completion of unimplemented phases or release acceptance.

### Verification

| Check | Result |
| --- | --- |
| Active pack manifest | PASS, 174/174 |
| Native KWin probe | Global start unloads the staged watcher; per-script run and cleanup preserve it |
| Fresh ON Debug configure and complete serial build | PASS |
| Initial focused smoke | FAIL at renderer delegate cleanup; restore not reached |
| Focused diagnostic | Proved that the live geometry binding overwrote the resource-limit fault |
| Complete build after the test correction | PASS |
| Corrected staged smoke | PASS, 1/1 CTest, 82.07 seconds |
| Final full serial CTest | PASS, 67/67, zero failed, zero not run; 139.28 seconds |
| Staged smoke inside final full suite | PASS, 82.19 seconds |
| Private renderer suite | PASS, 6/6 QtTest cases; 34,878 visible pixels, motion, parts, concealment, reduced motion, fallback and bounded recovery |
| Private grouped-window fixture | PASS, 3/3 QtTest cases; arrivals, grouping, title, minimize, restore, active state and removal; original assertions unchanged |
| Private preview popup | PASS, 13/13 QtTest cases |
| Private Icon Properties and mesh editor interaction | PASS, 4/4 QtTest cases |
| Private energy pixels / surface integration | PASS, 3/3 and 19/19 QtTest cases |
| Real staged native/free applets | PASS; energy/perspective themes, icon styles, quality changes, rotation and owned-host cleanup |
| Repeated theme changes | PASS; 16 changes, private PlasmaShell RSS growth -124 kB in the final run |

The fresh task-owned directory was `/tmp/archdock-restore-repair.Cy0bUp`.
Commands used its `build` subdirectory:

```bash
cmake -S '/mnt/F/Arch Dock' -B "$repair_root/build" \
  -DCMAKE_BUILD_TYPE=Debug -DARCHDOCK_ENABLE_QUICK3D=ON
cmake --build "$repair_root/build" --parallel 1
# After the narrow diagnostic, rebuild the corrected test and all targets:
cmake --build "$repair_root/build" --parallel 1
env DBUS_SESSION_BUS_ADDRESS="unix:path=$repair_root/no-parent-bus" \
  ctest --test-dir "$repair_root/build" -R '^rendering-import-smoke$' \
  --output-on-failure --parallel 1
env DBUS_SESSION_BUS_ADDRESS="unix:path=$repair_root/no-parent-bus" \
  ctest --test-dir "$repair_root/build" \
  --output-on-failure --parallel 1 --stop-on-failure
```

Runtime checks used disposable private D-Bus/XDG, virtual KWin Wayland and
real staged Plasma applets. No personal desktop, physical GPU, monitor/hotplug
or full release acceptance is claimed. OFF/AUTO builds and the remaining
TASK-0036 Phase B restart matrix were not run for this bounded repair.

Both previously failing boundaries now have positive integrated evidence;
there is no failed check left in the final suite. TASK-0038 Phase A's four
criteria (live layouts, unavailable-path safety, shared geometry, open-panel
guard) and Phase B's four criteria (single-segment equivalence, independent
render/order/persistence, capability filtering, entry ownership) remain
**NOT EXECUTED**, because those features have not been implemented.

All private session roots and processes were cleaned. The task-owned build,
diagnostic scripts and logs were removed after recording the evidence.
Whitespace and local-document-link checks passed. The four files above remain
modified and unstaged; the owner controls Git closure.

## TASK-0036 — resumed Phase B implementation, 2026-09-23

### Authority, scope and reuse

The owner requested resuming after quota interruption. The original
TASK-0036 plan and literal implementation approval were recovered from local
session history, together with the later approvals for TASK-0037 and TASK-0038.
The active consolidated pack's 174 manifest entries passed integrity checking.
Current source and the clean `a7f3665` checkout confirmed that Phase B remained
the earliest incomplete predecessor. No replacement plan was written.

The existing native Qt Quick `Loader`, Qt Quick 3D textures, capability resolver,
revisioned editor transaction and private Plasma harness were reused. The
loader already implements the declared baked/skinned/procedural fallback chain
and reports the requested/effective tier and reason; duplicating it was not
needed. This phase adds no persisted enable flag, renderer or host controller.

### Implemented behavior

- Studio's main **3D rendering** switch edits `rendererTier`. It is shown only
  for a supported renderer, valid 3D theme, capable preview consumer and
  declared ordinary fallback. Turning it off chooses available baked 2.5D,
  skinned 2D, then procedural 2D.
- The backend removes `scene3DQuality` from the editable projection while 3D
  is off and rejects attempts to change it. Unchanged inactive values retain
  the existing transaction semantics. Apply, Cancel and reopening remain
  revisioned operations.
- Runtime fallback hides quality and unsupported mesh-part mechanisms while
  preserving supported ordinary presentation controls. Existing metadata
  preserves saved 3D intent independently of effective tier and fallback reason.
- The real renderer test now keeps a panel alive through missing 3D resources,
  valid baked 2.5D fallback, missing baked artwork, procedural fallback and 3D
  recovery. It checks saved intent, entry geometry, rendered frames and
  destruction of the replaced mesh renderer.
- The private harness restarts only its identity-verified staged service,
  captures the replacement D-Bus owner and checks the same native/free host
  IDs and tokens. It rejects duplicate free hosts, checks saved renderer intent
  and exercises rendered quality changes after enabled-renderer recovery.

### Failure diagnosis and corrections during this resume

The first expanded smoke stopped because its new switch lookup walked
`QObject` ownership. A diagnostic proved that the visible `QQuickSwitch` was
in the visual tree but absent from `findChildren()` results. The test now walks
`QQuickWindow::contentItem()` and visual children/parents, as described by
[Qt's visual-parent documentation](https://doc.qt.io/qt-6/qtquick-visualcanvas-visualparent.html).
Temporary diagnostics were removed; the real mouse clicks and transaction
assertions remain.

That correction exposed a separate SIGSEGV on the real 3D-off click. The
render-thread stack and installed-library disassembly identified
`QQuick3DTexture::updateSpatialNode`'s `afterSynchronizing` callback, casting a
released `QSGDynamicTexture`. Arch Dock disabled the mesh-only
`ShaderEffectSource` while the 3D texture still referenced its provider.
[Qt 6.11.2's texture implementation](https://github.com/qt/qtquick3d/blob/v6.11.2/src/quick3d/qquick3dtexture.cpp)
disconnects those callbacks when `sourceItem` changes. `PanelScene3D.qml` now
clears glyph and tile source items whenever their mesh visual becomes inactive.
This uses the native lifetime API; it adds no delay, retry or alternate renderer.
The same private click/fallback test then passed, followed by the full ON suite.

AUTO later exposed a missed mouse click in the new fixture. The first
instrumented run passed, so it was not treated as proof of a correction. A
deterministic Appearance-form recreation then reproduced the original failure:
the switch moved from `(198, 340)` to `(896, 399)` during click delivery and
remained checked. Its visual object existed before Qt completed layout.
The fixture now uses [Qt Quick Test's native polish wait](https://doc.qt.io/qt-6/qquicktest.html)
before both clicks and retains the form recreation as regression coverage.
`Qt6::QuickTest` is linked only to the test target. Diagnostic logging was
removed; no fixed sleep, repeat click or assertion relaxation was added.

The stronger form-recreation case then exposed the missing part of texture
teardown. A core inspection with the installed Qt debug symbols proved that
the `QQuickShaderEffectSource` still existed but had `m_texture = nullptr`,
`m_provider = nullptr` and `QQuickItemPrivate::window = nullptr`. Its 3D
texture still referenced it, and the 3D scene manager still had the Studio
window. The callback reached a freed scene-graph node through the old layer.
Gating only on `meshVisualActive` was insufficient. `PanelScene3D.qml` now also
requires each source and its renderer to share the same non-null
[native attached window](https://doc.qt.io/qt-6/qml-qtquick-window.html#window-attached-prop).
Detachment clears `Texture.sourceItem` and disconnects the native callback
before the next sync. No provider-retention workaround or fixed teardown delay
is used. The corrected focused smoke and all three final full suites passed.

### Verification record

All builds used fresh task-owned directories below
`/tmp/archdock-task0036-resume.8GqtDb`, with serial compilation and CTest.
The parent test environment has a nonexistent D-Bus socket; runtime harnesses
create their own private session, XDG roots, staged install and virtual KWin.

| Gate | Result |
| --- | --- |
| Active pack integrity | PASS, 174/174 |
| Focused backend gating/transaction cases | PASS, 4/4 QtTest results |
| Capability QML cases | PASS, 18/18 |
| Static Studio contract, shell syntax, whitespace | PASS |
| Fresh ON, OFF and AUTO configure and complete serial builds | PASS in all three modes |
| Final corrected focused private smoke (AUTO) | PASS, 1/1, 80.92 seconds |
| Final full ON CTest | PASS, 67/67, 136.11 seconds; private smoke 80.76 seconds |
| Final full OFF CTest, optional dependency discovery disabled | PASS, 67/67, 125.93 seconds; private smoke 71.06 seconds |
| Final full AUTO CTest | PASS, 67/67, 137.79 seconds; private smoke 81.39 seconds |
| Temporary cleanup | PASS: private roots/processes/builds removed; both OS diagnostic cores removed and absence verified in the authorized continuation |

The ON and AUTO private checks passed real renderer pixels/motion/parts/fallback (6/6),
grouped windows (3/3), popup interaction (13/13), Icon Properties and mesh
editor interaction (4/4), energy pixels (3/3), and surface integration (19/19).
Actual native/free applets, service restart, quality recovery, theme cycles,
resource bounds and owned-host cleanup passed. These are private virtual
Wayland results, not personal-desktop, physical GPU/monitor or release acceptance.

The OFF private run confirmed that the real Studio switch and details are
absent, while saved `true3d` intent resolves to `procedural2d` with
`renderer-not-installed`. Restart retained the same native/free hosts and saved
intent. It does not claim to render a 3D frame in an OFF build.

All 67 CTest entries ran in each final suite. Within the ordinary offscreen
invocations, the KWin grouped-window and Wayland energy-pixel cases skip by
design; both ran and passed inside each private smoke. The separate live source
archive/catalog comparison was not executed because that optional external
archive/root was not supplied. That historical asset-source check is outside
TASK-0036's renderer acceptance; it is not claimed as a pass here.

### Inherited acceptance criteria

| Phase / legacy criterion | Final status and evidence |
| --- | --- |
| A / TASK-0068: same logical motion profiles | PASS: shared motion/controller tests and enabled private mesh pixel, platform, emission and part checks |
| A / TASK-0068: no property conflicts or orphan animation after theme change | PASS: active fallback, loader/delegate destruction, bounded recovery and repeated live theme/resource checks |
| A / TASK-0068: reduced motion uses static states | PASS: motion policy and private renderer/presentation reduced-motion checks |
| A / TASK-0068: unsupported themes hide part controls | PASS: backend capability tests, runtime mechanism filtering and real Studio interaction |
| B / TASK-0069: 3D failure preserves the panel | PASS for exercised missing-module/backend/resource, invalid mesh, active fallback and source-detachment paths; real panel geometry/frames and recovery remain valid |
| B / TASK-0069: saved intent and availability stay truthful | PASS: requested/effective/reason metadata, OFF fallback and service restart persistence |
| B / TASK-0069: detailed controls disappear off/unsupported | PASS: backend field rejection, QML filtering and enabled/disabled real Studio switch interaction |
| B / TASK-0069: ordinary 2D/2.5D remain usable | PASS: full OFF suite, baked-to-procedural live fallback, ordinary applets and recovery |

Both internal phase gates and the consolidated completion gate are PASS.
The results above are retained from the preceding implementation run, whose
source and tests the owner committed unchanged as `80d0820`. The cleanup
continuation verifies artifact removal; it does not claim a new test run.

Reproduction commands (each build completes before its CTest starts):

```bash
ulimit -c 0
root=$(mktemp -d /tmp/archdock-task0036-verify.XXXXXX)
cmake -S . -B "$root/on" -DCMAKE_BUILD_TYPE=Debug -DARCHDOCK_ENABLE_QUICK3D=ON
cmake --build "$root/on" --parallel 1
env DBUS_SESSION_BUS_ADDRESS="unix:path=$root/no-parent-bus" \
  ctest --test-dir "$root/on" --output-on-failure --parallel 1 --stop-on-failure
cmake -S . -B "$root/off" -DCMAKE_BUILD_TYPE=Debug \
  -DARCHDOCK_ENABLE_QUICK3D=OFF -DCMAKE_DISABLE_FIND_PACKAGE_Qt6Quick3D=TRUE
cmake --build "$root/off" --parallel 1
env DBUS_SESSION_BUS_ADDRESS="unix:path=$root/no-parent-bus" \
  ctest --test-dir "$root/off" --output-on-failure --parallel 1 --stop-on-failure
cmake -S . -B "$root/auto" -DCMAKE_BUILD_TYPE=Debug -DARCHDOCK_ENABLE_QUICK3D=AUTO
cmake --build "$root/auto" --parallel 1
env DBUS_SESSION_BUS_ADDRESS="unix:path=$root/no-parent-bus" \
  ctest --test-dir "$root/auto" --output-on-failure --parallel 1 --stop-on-failure
```

The final verification disabled OS core generation with `ulimit -c 0`; this
does not mask crashes or change CTest failure handling.

### Changed files and rollback

The final change contains only TASK-0036 behavior, its regression coverage and
evidence. Implementation placement was adapted to existing code; no inherited
requirement was removed. The file purposes, in implementation order, are:

1. `src/panel/PanelWindow.cpp`: reject edits to inactive 3D quality.
2. `tests/PanelWindowCapabilityTest.cpp`: backend gating, actual switch clicks,
   Apply/Cancel/reopen and deterministic form-recreation coverage.
3. `qml/runtime/CapabilityModel.js`: reuse resolved choices for the off tier
   and runtime part-control filtering.
4. `tests/tst_CapabilityModel.qml`: declared fallback order and mechanism cases.
5. `qml/runtime/SettingsPopup.qml`: main switch and effective-tier detail gates.
6. `tests/RendererCapabilityTest.cpp`: rendered baked/procedural failure and
   recovery checks, retaining existing resource assertions.
7. `tests/run-rendering-import-smoke.sh`: identity-checked private restart and
   host/persistence/frame observations.
8. `qml/ArchDock/Rendering/optional3d/PanelScene3D.qml`: release texture consumers
   when the source becomes inactive or leaves the renderer window.
9. `CMakeLists.txt`: native Qt Quick Test polish support for the existing test
   target only; production dependencies are unchanged.
10. `docs/shared-renderer.md`, `docs/CURRENT_STATE.md` and
    `docs/RELEASE_CHECKLIST.md`: behavior, evidence and closure limits.

The owner can review and reverse this bounded diff against baseline `a7f3665`,
after preserving any subsequent work. No schema migration or live desktop
rollback is needed. No automatic restore, staging or commit was performed.
The suggested commit `Complete optional Arch Dock 3D support` would contain
only this consolidated task's changes.

### Closure and continuation boundary

All nine recorded disposable private-session roots are absent. A final
executable/environment identity scan found no task-owned runtime or build
process. After recording results, the exact owned
`/tmp/archdock-task0036-resume.8GqtDb` tree was removed and its absence verified;
this removed all three builds, staged artifacts, logs, diagnostics, extracted
core and downloaded debug-symbol cache. No unrelated temporary directory or
tracked build tree was removed.

The initial noninteractive removal of the two OS-managed diagnostic cores
failed because administrator authentication was required. The owner then
authorized authenticated cleanup. Only the two exact previously identified
`panel-window-ca` dumps for PIDs `96035` and `204088` were removed; both paths
were verified absent. No credential was written to repository or task files.
The administrative blocker is resolved and TASK-0036 is complete.

At TASK-0036 closure, TASK-0037 Phases B/C and TASK-0038 Phases A/B remained
unimplemented. Their approved plans were retained. No delegated or parallel
agent, staging, commit, push, global installation or personal Plasma mutation
was used.

## TASK-0037 — resumed window interaction, 2026-09-23

Baseline: clean `80d0820b76f9c816be75f19fb7450aab1b5a1f0e`, matching the local
`origin/main`. No fetch was performed. The retained plan and literal approval
were recovered from the September 19 local session; no replacement plan or
repeated approval was requested. The active pack again passed all 174 checksums.

Phase A's existing implementation was reused. Its popup test now also opens
native `PlasmaCore.Dialog` windows for top, bottom, left, right, free-ring-right
and free-arc-up directions. It checks outward placement and screen bounds.
The initial fixture read a QML `Window.screen` property that the native Dialog
type does not expose. Using Qt's attached `Screen` on the content item fixed
that test API error without changing any placement assertion.

- Fresh AUTO configure and complete serial build: PASS.
- Corrected private staged smoke: PASS, 1/1, 82.14 seconds; all six placement
  cases passed, with 19/19 popup results and 3/3 live grouped-window results.
- Final Phase A full CTest: PASS, 67/67, 141.19 seconds.
- Phase A inherited criteria: PASS for individual titles/states, usable
  no-thumbnail fallback, last-window dismissal and tested edge/free directions.

Phase B reuses the existing exact-ID KWin bridge and adds state/capability
validation for activate, minimize, restore and close. The bridge also checks
KWin's current capabilities at dispatch. New Instance and named desktop-file
actions use [KServiceAction](https://api.kde.org/kserviceaction.html) and
[KIO::ApplicationLauncherJob](https://api.kde.org/kio-applicationlauncherjob.html),
as the retained plan specified. KDE's native desktop-file authorization is
checked before exposing or dispatching launches. Hidden, empty and unknown
actions are refused. Existing activation outcomes are unchanged; the new
asynchronous launcher return means accepted, not verified application startup.

Launcher dispatch checks current panel membership. Free desktop entries keep
their own identity while window actions use the merged running application ID.
Shared preview buttons target exact IDs, keep ordinary title fallback, and do
not activate their parent row. Menus preserve Pin/Unpin and Icon Properties,
hide invalid transient actions, and release their guards on dismissal.

Current Phase B targeted evidence:

- Native dependencies configure and affected backend builds: PASS.
- Dock model: 11/11 PASS, including actual harmless native launches, stale
  actions, wrong application IDs and changed window capabilities.
- Panel backend: 24 PASS, 1 private-only grouped-window case skipped in this
  ordinary offscreen invocation; the private live case passed 3/3.
- DockEntry: 15/15 PASS, including actual menu clicks, route arguments and guards.
- Shared popup action checks and host-neutral renderer contract: PASS.
- Two new test-fixture errors were corrected from direct evidence: signal
  arguments need element comparisons, and visibility must be tested with the
  menu open. The corrected targeted checks pass; production assertions remain.

- Phase B full build: PASS; private staged smoke: PASS, 1/1, 82.31 seconds,
  including 20/20 popup results and exact-ID live minimize/restore/activate/close.
- The first full run stopped at an older panel-registry fixture that requested
  activation while leaving `canActivate` false. The fixture now explicitly
  grants the capabilities its unchanged assertions require. The corrected
  panel-registry check passed 1/1; the final full suite passed **67/67 in
  138.18 seconds**. No Phase B failure remains.

### Phase C and consolidated closure

**PASS: TASK-0037 is complete.** The final fresh AUTO build passes, and the
final serial full suite passes **68/68 in 203.89 seconds**. The original
`rendering-import-smoke` passed in **82.37 seconds**; the new
`window-interaction-smoke` passed in **64.00 seconds**. The latter also passed
its focused corrected gate in 64.59 seconds. The complete original popup
suite passed **21/21** under private Wayland, including six placement cases.

The new gate extends the existing private-session harness and fixture. It
uses GTK4 windows and KWin's native EIS input API through the already installed
Python GObject and libei libraries. It verifies the captured compositor PID,
executable, private D-Bus and runtime/display environment before input. The
virtual interaction compositor uses `setpriv --no-new-privs` so Arch's KWin
file capability does not prevent those identity reads. No ambient desktop
input or user KWin rule/configuration change is used. Observation hooks exist
only in disposable staged applets. Private Studio is closed by its exact
observed ID, application and title before testing desktop-widget input.

Final native results:

- All four native edges and free ring/arc layouts pass actual menu opening,
  grouped rows, exact minimize/restore, other-window isolation, popup guards,
  Escape, outside dismissal and absence of accidental icon launch.
- Actual row activation restores and selects the intended window. Closing one
  window leaves the other; closing the last dismisses the popup and releases
  its guard. The removed ID is rejected using its canonical application ID.
- The watcher survives an explicit private KWin reconfiguration and forwards
  the subsequent title update.
- Unit/QML coverage includes rapid replacement, title/thumbnail fallback,
  current capabilities, safe desktop actions, stable interaction owners and
  stale-ID rejection. Existing host-neutral module checks were reused.

The runtime matrix exposed five production gaps, all corrected and covered:

1. KWin unloads a manually loaded script whose ID matches a disabled installed
   package when it reloads configuration. The existing watcher now uses its
   own runtime ID, `org.archdock.windowwatcher.runtime`, and cleans the legacy
   instance before loading. It still runs only its own script. The lifecycle
   helper's identity checks were updated; its separate full scenario was not
   rerun or claimed as additional evidence.
2. Thin native panels clip an in-scene menu. DockEntry now uses Qt's native
   popup window so its actions remain reachable.
3. Native panels can instantiate only the compact representation. Preview
   routing and host reports now use the actual visible representation.
4. Plasma's PopupMenu type supplied only the X11 window hint in the inspected
   implementation. AppletPopup provides the Wayland role that keeps preview
   controls above their owning dock.
5. Replacing the JavaScript entry snapshot destroyed every Repeater delegate,
   closing a context menu during active-window updates. PanelScene now rebuilds
   delegates only when entry identity/order changes and binds their state to
   the current snapshot. A focused regression failed before this correction
   and passed afterward.

Native research: [KWin scripting lifecycle](https://raw.githubusercontent.com/KDE/kwin/v6.7.5/src/scripting/scripting.cpp),
[KWin EIS backend](https://raw.githubusercontent.com/KDE/kwin/v6.7.5/src/plugins/eis/eisbackend.cpp),
[Plasma Dialog roles](https://raw.githubusercontent.com/KDE/libplasma/v6.7.5/src/plasmaquick/dialog.cpp),
[Qt popup types](https://doc.qt.io/qt-6/qml-qtquick-controls-popup.html#popup-type),
and [Qt Repeater lifetime](https://doc.qt.io/qt-6/qml-qtquick-repeater.html).

Fixture corrections preserved the required assertions: native geometry and
fresh hover observations synchronize input after panel relocation; menu
bounds determine outside-click points; only the visible representation is
observed; only supported settings deltas are sent. The existing Icon
Properties transaction test uses synthetic Qt events, which have no Wayland
input serial. Its test-owned menu now uses Popup.Item, retaining all actual
Apply/Cancel/Reset assertions. Production native menus are independently
exercised with EIS. The corrected original smoke passed 81.45 seconds before
the final complete run. Earlier failing runs are superseded by the final
68/68 gate; no current build or test failure remains.

Reproduction (with a fresh external configured build):

```bash
cmake --build "$task37_build" --parallel 1
ulimit -c 0
env DBUS_SESSION_BUS_ADDRESS="unix:path=$task37_root/no-parent-bus" \
  ctest --test-dir "$task37_build" --output-on-failure --parallel 1 --stop-on-failure
```

The 41 private session roots recorded by the resume logs are absent. No
process retained those private environment roots at closure. The exact owned
build/log root `/tmp/archdock-task0037-resume.mlDbVP` was then removed after
checking executable/working-directory identities; its absence was verified. Private virtual KWin/Plasma acceptance
is not personal-desktop, physical GPU/monitor, hotplug or release acceptance.

The TASK-0038 plan and literal approval were recovered from the September 19
local session (plan record 620, approval record 627). They remain authoritative
for folder Phase A followed by segment Phase B. At TASK-0037 closure,
TASK-0038 code had not yet started; its continuation is recorded below. No new plan, approval, agent, staging, commit, push or global install
was used for this predecessor closure.


## TASK-0038 — Phase A complete; Phase B pending, 2026-09-23

The retained September 19 plan and literal approval are reused. Predecessors
TASK-0036 and TASK-0037 are now closed; the latter's final current-source gate
passed 68/68 before this implementation began. HEAD remains `80d0820`; no
staging, commit or push was performed. The working diff includes predecessor
closure and TASK-0038 work, so a future owner commit must account for both.

The fresh ON Debug Make build is
`/tmp/archdock-task0038-resume.lR1Az5/phase-a`. The full serial build passed;
its log is `phase-a-build.log` in the parent directory. Initial focused results:

- A1: `FolderContentModel` provides one nonrecursive Qt `QDirListing` snapshot
  for both hosts. All names are read and sorted, and the first 48 are shown
  (before 2026-12-24 only 48 rows were read). Empty/unavailable/error states are
  explicit. IDs encode each immediate child URL. Links, executable entries,
  special files and unavailable children are blocked from selection.
  `folder-content-model-test`: PASS, 1/1, 0.02 seconds.
- A2: the existing DockModel folder API reuses the provider. Additive
  `panelFolderSnapshot` and `openPanelFolderChild` methods resolve against
  authoritative panel content and revalidate children at dispatch. KIO's
  `OpenUrlJob` has executable launching and execute-choice dialogs disabled;
  a positive asynchronous result means accepted, not observed app startup.
  DockModel routing test: PASS, 1/1, 0.21 seconds. Panel backend routing test:
  PASS, 1/1, 2.22 seconds, covering shared/free parity, cross-panel rejection,
  unsafe entries, child removal and deleted folders. The existing registry
  folder snapshot/reorder test is retained for the full gate.

Research uses the installed Qt/KF headers and native
[QDirListing](https://doc.qt.io/qt-6/qdirlisting.html),
[OpenUrlJob](https://api.kde.org/kio-openurljob.html) and
[Plasma Dialog](https://api.kde.org/plasmaquick-dialog.html) APIs. The KIO
build dependency was already supplied by TASK-0037 and is reused.

A3-A6 are implemented. `LayoutEngine.expansionGeometry` bounds all five
layouts and exposes a selectable strip for stacked children. `FolderExpansion`
reuses `IconScene`, `IconMotionController` and canonical positions, limits its
scrolling viewport to available space, supports keyboard/Escape/pointer input,
and preserves stable child identity. Legacy layout names remain durable but
explicitly fall back to Fan; editor choices are exactly fan/grid/stack/arc/ring.
`FolderExpansionHost` reuses Plasma's AppletPopup role and PanelScene anchors.
`main.qml` routes panel-scoped asynchronous snapshots with request invalidation,
entry/host authority and popup guards. Folder clicks never fall through to
root launching when expansion is requested. Duration/easing/expand-on-click
controls use the existing schema and transactional editor.

Focused checks after these changes: geometry PASS (0.75 s), visual geometry
PASS (0.16 s), shared folder content/native adapter PASS (0.76 s), DockEntry
PASS (0.62 s), schema round trips PASS (0.02 s), backend/editor PASS (1.94 s).
The first new dense-popup test found a height overflow caused by the combined
fallback/truncation labels. The viewport now subtracts actual visible label
heights; the same test passes. A standalone `qmllint --bare` invocation lacked
Qt import paths and is not validation evidence; runtime QML tests load the
component successfully. No current targeted build/test failure remains.

A7's `folder-interaction-smoke` passed in the final full suite (64.01 s). It reuses the
private KWin EIS matrix in `visibility-window.py`, with real temporary folders
and a private document handler. It covers five layouts on native/free hosts,
four native edges, keyboard/pointer selection, no accidental root launch,
empty folders, dismissal and presentation guards. Reduced motion is covered
by the shared component test; live observations check the actual saved setting.
The matrix uses `ARCHDOCK_RENDERING_INTERACTIONS=1` plus
`ARCHDOCK_RENDERING_FOLDERS=1`; no personal desktop input or application handler
is used. Python syntax and shell syntax checks pass.

The first live run exposed a resident-service lifetime defect: after the
controlled handler received the selected file, destruction of KJob's last
QEventLoopLocker initiated application shutdown even though Studio's window
closure was already disabled. `src/main.cpp` now also calls
`setQuitLockEnabled(false)`. This necessary placement adaptation preserves the
approved KIO opening behavior and persistent backend lifetime; no feature scope
was added. The live matrix now requires the same D-Bus owner after each launch.
Native references: [Qt quit locking](https://doc.qt.io/qt-6/qcoreapplication.html#quitLockEnabled-prop)
and [KJob private lifetime](https://raw.githubusercontent.com/KDE/kcoreaddons/v6.30.0/src/lib/jobs/kjob_p.h).
A later fixture run intermittently waited for a stale popup size during a
layout change. The geometry waiter now refreshes QML size/child coordinates
while matching the actual KWin window; native bounds and identity assertions
remain intact. The diagnostic run passed (64.26 s), and the final corrected
matrix passed in the complete suite.

Final Phase A gate: fresh ON Debug build PASS; **71/71 CTests PASS, 266.85 s**.
The staged rendering gate passed in 82.10 s, grouped-window regression in
63.99 s, folder interaction in 64.01 s. The final log is `phase-a-ctest.log`.
All five layouts opened the exact selected document through the private
handler on native and free hosts; all four native edges, stack keyboard
selection, popup guards, outside/Escape dismissal and empty folders passed.
Unavailable/deleted roots and stale/unsafe child rejection are model/backend
proof; reduced motion is shared-QML proof. No current build/test failure remains.
`git diff --check` passes. The five private runtime roots named by retained
logs are absent and no process retains those roots. This is private virtual
KWin/Plasma proof, not physical GPU/monitor or personal-desktop acceptance.
An additional filesystem check found no remaining
`/tmp/archdock-rendering-import.*` directory, including the diagnostic pass
whose terse CTest result did not retain its temporary root name.

Next is the retained Phase B plan: typed bounded segments, equivalent single-
segment migration, revisioned ownership-safe transactions, capability-filtered
sources, independent shared surfaces/input geometry, transactional Studio
controls, persistence/native/free runtime acceptance and a fresh full gate.
Phase B and TASK-0039 have not started; **TASK-0038 remains incomplete** until
segments and the consolidated final gate pass. No replacement plan or approval
is needed. The task build/log root is retained for this active continuation.


## TASK-0038 Phase B continuation — 2026-09-27

The owner saved the preceding work as `032420afeee8ac2453f4896a57da7c2e60cf213e`
(`Arch Dock  task 36-38  repairs part 1`). `main` and local `origin/main` match;
the tree was clean on resume. No fetch was performed. The retained approval
and Phase B plan are reused. The pack's SHA256 manifest passes again.

The September 23 Phase A gate above is historical, verified evidence. The
old `/tmp/archdock-task0038-resume.lR1Az5` directory no longer exists.
The fresh ON Debug Phase B build is
`/tmp/archdock-task0038-phase-b-mczyks7j/build`; configuration passed.
KWin/Plasma remain 6.7.5, Qt is 6.11.2-3, and KF6/KIO are 6.30.0.

The preceding quota interruption occurred after adding `PanelSegmentDefinition`
and its parser/validation to `PanelDefinition.h/.cpp`. Those files are saved
in the new commit. This continuation implemented list persistence and an
idempotent migration of existing version-2 records to one inherited segment.
The revisioned backend now partitions authoritative entries, rejects foreign
and duplicate claims, persists/reorders/removes segments, and rejects unsupported
sources and renderer combinations. Native shared pins and free panel content
remain their existing separate authorities.

Independent linear procedural surfaces now compose through `LayoutEngine`,
`PanelScene` and `PanelSegment`, reusing existing presentation and motion
controllers. Default inherited segments retain the original rendering path.
Studio has nested draft controls and real entry projections; Cancel/Apply use
the existing editor transaction. Nonlinear/artwork surfaces and status providers
remain unavailable for segment customization; corner overrides require solid
backgrounds. No TASK-0039 status implementation was added.

Fresh narrow checks pass: model, content transaction, settings schema/settings
transaction, backend capability, registry persistence/rollback, geometry,
scene, preview, editor drafts, entry input and presentation guards. The new
scene tests prove unchanged inherited pixels, independent input ownership,
actual motion pixels in a visible window, and still reduced-motion frames.
The Phase B build and full serial gate passed: **71/71 CTests, 269.13 s**.
Staged rendering/Studio passed in 84.33 s; grouped-window interaction in 63.97 s.
The folder matrix also verifies native/free independent surfaces, exact entry
ownership, closed/open pointer behavior, popup guards, reorder, persistence and
foreign-claim rejection. The real Studio component verifies nested drafts,
preview ownership, reorder, Cancel, Apply and removal through its existing
handlers in private Wayland. Physical clicks are used for applet interaction;
Studio transaction handlers are invoked by the existing Qt test harness.

Corrections proven during this phase:

- Explicit claims reserve ownership when an entry temporarily stops matching
  its launcher/task source; the focused regression passes.
- Nested D-Bus segment payloads are decoded before strict model validation.
- Animated hover transfers from the segment surface to its owning icon without
  collapsing the segment; a visible-window regression reproduced and fixed it.
- Optional schema bounds are omitted when absent, preventing invalid QVariant
  values from aborting a D-Bus Studio snapshot reply. Descriptor regression and
  the native/free snapshot calls now pass. The single resulting OS crash dump
  (PID 23777) was removed and its absence verified.
- The private geometry probe stays loaded for the matrix and unloads during
  cleanup, avoiding KWin's script-ID reuse during repeated probe creation.
  Native reference: https://raw.githubusercontent.com/KDE/kwin/v6.7.5/src/scripting/scripting.cpp
- A final-run cleanup race occurred after every live assertion passed: the
  service name disappeared between NameHasOwner and GetNameOwner. Cleanup now
  accepts only NameHasNoOwner plus a second confirmed absence; capture/check/
  restart and process-identity assertions remain strict. Shell/Python syntax
  checks pass. No assertion was weakened or test skipped.

The separate fresh `final-on` configure/build passed. Its initial full run
stopped at test 59 solely on the cleanup race above (58 passed, 12 not run).
The corrected final full run passed **71/71, 272.29 s**; staged rendering/Studio
84.86 s, window interaction 63.95 s, folder/segment interaction 64.05 s. The log
was `final-on-ctest-corrected.log`. The separate fresh OFF configure and
`arch-dock`/`archdock-rendering-module` build passed, followed by **3/3** focused
checks: panel scene, folder expansion and live panel preview (2.56 s). This was
an OFF dependency/resource check, not another full OFF suite.

Final cleanup: all **12** private runtime roots identified in retained logs are
absent; no process retained their environment roots or the task build root.
No `/tmp/archdock-rendering-import.*` directory remains. The single diagnostic
core is absent. After recording the results, the task-owned
`/tmp/archdock-task0038-phase-b-mczyks7j` root (Phase B/final ON/final OFF builds,
logs and probes) was removed and its absence verified. Historical paths above
identify verification runs; they are not retained artifacts.

### TASK-0038 consolidated acceptance — COMPLETE, 2026-09-27

| Inherited criterion | Result and proof |
| --- | --- |
| A: Every visible folder layout works live | PASS: fan/grid/stack/arc/ring on native/free applets through real EIS pointer/keyboard interaction and controlled KIO document opening |
| A: Unavailable/deleted folders fail safely | PASS: model/backend rejection; empty popup is safely dismissible in the live matrix |
| A: Expansion shares geometry | PASS: LayoutEngine expansion outputs and QML geometry/input tests |
| A: Panel stays open during expansion | PASS: real popup guards on both hosts, dismissal releases the guard |
| B: One inherited segment matches prior behavior | PASS: idempotent migration, scene dimensions/anchors and equal rendered frames |
| B: Multiple segments render/order/persist independently | PASS: typed model, atomic persistence/reload/rollback, shared surfaces, Studio draft/Apply/Cancel and native/free runtime matrix |
| B: Unsupported features are hidden by capabilities | PASS: editor/backend capability tests; nonlinear/artwork/true-3D custom segments and status without a real provider are unavailable; corner overrides require solid backgrounds |
| B: Segments cannot consume each other's entries | PASS: duplicate/foreign claims and cross-segment reorder rejected; explicit reservations survive temporary source mismatch; runtime ownership remains exclusive |

Both internal phases are complete. The fresh final configure/build/full CTest,
staged install/private Plasma gates, bounded OFF check, whitespace validation
and artifact cleanup pass. All earlier failures described above are superseded
by the final passing gates; no build, test or runtime failure remains open.
The environment is Arch Linux, Plasma/KWin 6.7.5, Qt 6.11.2-3 and KF6/KIO 6.30.0.
Private virtual Wayland evidence does not claim personal-desktop, physical GPU,
monitor/hotplug or release acceptance. No manual personal-desktop checks ran.

Implementation placement follows the retained approved plan: existing content,
transaction, geometry, presentation, animation and Studio machinery is reused.
The bounded serialization and test-lifecycle corrections were needed to pass
this task's native verification; no feature scope or successor work was added.
Status providers belong to TASK-0039; no fabricated status or plugin API exists.

Changed files, in implementation groups/order, relative to the September 27
baseline:

1. `src/model/PanelDefinition.cpp`, `PanelSettingsSchema.h/.cpp`,
   `SettingsMigration.cpp`, `tests/PanelModelTest.cpp`: typed persistence,
   schema/list projection and equivalent migration.
2. `src/panel/PanelContentTransaction.h/.cpp`,
   `tests/PanelContentTransactionTest.cpp`: authoritative partition, exclusive
   identity claims and safe reorder/removal.
3. `src/model/PanelCapabilityResolver.h/.cpp`, `src/panel/PanelWindow.cpp`,
   `tests/PanelWindowCapabilityTest.cpp`: host capabilities, revisioned validation,
   D-Bus segment decoding and Studio/backend checks.
4. `qml/ArchDock/Rendering/LayoutEngine.js`, new `PanelSegment.qml`,
   `PanelScene.qml`, `tests/tst_DockGeometry.qml`, `tests/tst_PanelScene.qml`:
   shared runs/surfaces/input geometry, hover handoff and rendered motion proof.
5. `qml/ArchDock/Rendering/qmldir`, `CMakeLists.txt`: module/install registration.
6. `qml/runtime/SettingsEditorModel.js`, `SettingsPopup.qml`,
   `qml/ArchDock/Rendering/previews/LivePanelPreview.qml`,
   `plasma-dock-widget/contents/ui/main.qml`, `tests/tst_SettingsEditorModel.qml`:
   nested drafts, real entry preview, transaction controls and host integration.
7. `tests/PanelRegistryTest.cpp`, `tests/PanelSettingsSchemaTest.cpp`,
   `tests/visibility-window.py`, `tests/run-rendering-import-smoke.sh`:
   persistence/rollback, serializable descriptors and existing private runtime
   harness extensions/corrections.
8. `docs/shared-renderer.md`, this file, `docs/RELEASE_CHECKLIST.md`: behavior,
   acceptance, verification and cleanup evidence.

Verification commands used (the now-removed run root was
`/tmp/archdock-task0038-phase-b-mczyks7j`):

```bash
cmake -S . -B "$task38_root/final-on" -G 'Unix Makefiles' -DCMAKE_BUILD_TYPE=Debug -DARCHDOCK_ENABLE_QUICK3D=ON
cmake --build "$task38_root/final-on" --parallel 1
env DBUS_SESSION_BUS_ADDRESS="unix:path=$task38_root/no-parent-bus" ctest --test-dir "$task38_root/final-on" --parallel 1 --stop-on-failure --output-on-failure
cmake -S . -B "$task38_root/final-off" -G 'Unix Makefiles' -DCMAKE_BUILD_TYPE=Debug -DARCHDOCK_ENABLE_QUICK3D=OFF
cmake --build "$task38_root/final-off" --target arch-dock archdock-rendering-module --parallel 1
env DBUS_SESSION_BUS_ADDRESS="unix:path=$task38_root/no-parent-bus" ctest --test-dir "$task38_root/final-off" -R '^(folder-expansion|panel-scene|live-panel-preview)-test$' --parallel 1 --stop-on-failure --output-on-failure
git diff --check
```

A future rerun must create a new task root. Baseline and final HEAD are both
`032420afeee8ac2453f4896a57da7c2e60cf213e`; all continuation changes remain
unstaged. No agent, staging, commit, push, global installation or personal-
desktop operation was used. The suggested commit contains TASK-0038 Phase B
and its required verification corrections only. The owner controls Git closure.
Suggested commit: `Complete TASK-0038 independent panel segments`.

## TASK-0039 continuation — BLOCKED at final gate, 2026-09-27

This resumes the approved implementation and preserves the owner's checkpoint
`45025655bbcd7369b44b07c26549e0be6657f76d`. No replanning, successor work or Git
writes were performed. Phase A remains complete on retained evidence
(`phase-a-ctest.log`: 75/75, 283.47 s). The combined Phase-B scenario now passes;
Phase B and consolidated closure remain incomplete because the full gate fails.

### Original blocker: Case A, production lifecycle reporting

The discriminator traced `setPanelVisible("bottom", false)` through the native
adapter result, owned Plasma configuration/widget IDs, actual KWin window,
QML host state, presentation publication, D-Bus report and content demand.
The API and native hiding succeeded: KWin reported `hidden=true`. Qt's
`QWindow.visible`, `Window.visibility` and the applet's visibility remained
visible, so no concealment event reached the existing presentation controller.
The old backend report therefore stayed `revealed`. The eight-second oracle
was correct; neither the timeout nor lifecycle semantics was changed.

The repair reuses the KWin watcher and existing native-visibility revision
transport. It observes Plasma dock frames and their native `hidden` state,
correlates exactly one frame to the host bounds, and feeds that observation
into the existing host-concealment/controller/report path. Matching requires
equal dimensions within one pixel and majority area overlap, allowing the
observed floating-panel client/compositor offset. Missing/ambiguous matches
remain unavailable; the cache is bounded at 128 frames. This read-only
correlation grants no mutation authority. Existing ownership-token checks
still govern panel changes. The attempted window-title correlation was
discarded after the discriminator showed an empty KWin caption despite the
Qt window title; it is absent from the final code.

Changed implementation files: `kwin-script/contents/code/main.js`,
`src/WindowWatcher.h/.cpp`, `src/panel/PanelWindow.h/.cpp`, and
`plasma-dock-widget/contents/ui/main.qml`. Existing badge/progress/status,
persistence, content transactions and coalescing implementations were reused.
`tests/PanelWindowCapabilityTest.cpp` covers observation identity, deduplication,
ambiguity, removal and bounds. `tests/visibility-window.py` records the native
visibility trace and verifies actual hidden state, one terminal concealment
publication, unchanged widgets and reveal of the same native window.

### Verification and first unresolved boundary

All logs/builds below are retained under `/tmp/archdock-task0039.IZhTqK`.
Each runtime CTest used the existing disposable virtual KWin/Plasma harness
and `DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/archdock-task0039.IZhTqK/no-parent-bus`.

| Check | Result |
| --- | --- |
| Native-frame unit case | PASS, 3 QtTest entries including init/cleanup; `frame-test.log` |
| Targeted visibility discriminator | PASS, 1/1, 63.82 s; concealment in 0.377 s; `visibility-frame-green.log` and `visibility-frame-green-details.log` |
| Exact previously blocked combined scenario | PASS, 1/1, 64.40 s; `phase-b-resumed.log` and `phase-b-resumed-details.log` |
| First final full suite | FAIL, exit 8; 61 passed, one failed, 13 not run, 219.26 s; `final-ctest.log` |
| Focused window-interaction correction | PASS, 1/1, 64.03 s; `window-input-corrected.log` and detailed companion log |
| Final incremental build | PASS, exit 0; `final-build-verified.log` |
| Latest final full suite | FAIL, exit 8; 62 passed, one failed, 12 not run, 283.49 s; `final-verified-ctest.log` |

The first final run exposed a test synchronization defect: the pointer helper
could accept a QML sample collected before EIS movement acknowledgement.
Its freshness baseline now follows that acknowledgement; existing hover,
geometry and timeout assertions remain. The targeted window gate passed,
and the latest full run passed that gate again (64.00 s), after the rendering
gate passed (88.92 s).

In the latest run, every combined folder/content/visibility assertion passed,
including all five folder layouts on native/free hosts, independent segments,
persisted controls, no duplicate widgets, hidden-update deferral, demand-paused
status sampling, reveal, source disconnect and temporary-status expiry.
**100 source updates produced one content revision**, compared with the
previous checkpoint's two. Native concealment published once in 1.397 s.

The mandatory post-scenario QML error check then failed:

```text
PanelSegment.qml:41:5: QML PanelPresentationController:
Binding loop detected for property "surfaceState"
```

`PanelSegment.qml` and `PanelPresentationController.qml` are unchanged from
the TASK-0038 checkpoint. The source chain inspected is the segment
controller's `surfaceState` -> segment `expanded` -> scene entry visibility/
hover -> segment presentation requests. The actual cycle and whether this
continuation triggers it are **unproved**. No assertion was bypassed, no
speculative controller change was made and the failed command was not blindly
retried. Execution contract section 3 requires BLOCKED at this unclear boundary.
The failure occurs after live assertions pass, so the combined CTest result
in this final run is still FAIL.

Exact successful targeted command and failed final command:

```bash
env DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/archdock-task0039.IZhTqK/no-parent-bus ctest --test-dir /tmp/archdock-task0039.IZhTqK/build --parallel 1 --stop-on-failure --output-on-failure -R '^folder-interaction-smoke$'
env DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/archdock-task0039.IZhTqK/no-parent-bus ctest --test-dir /tmp/archdock-task0039.IZhTqK/build --parallel 1 --stop-on-failure --output-on-failure
```

### Remaining closure and cleanup

The first unresolved boundary is the segment-controller binding loop. A
subsequent authorized continuation must prove its cause before correction,
then pass the exact failed gate and full suite. Shared-renderer/release
documentation closure and final artifact removal remain pending; no failed
criterion is delegated to a successor task. The completion acceptance remains
unchecked despite the passing targeted behavior.

All 11 private runtime roots referenced by retained task logs are absent,
and no process retains the task/runtime paths in its environment. The harness
performed cleanup; no personal desktop was touched. The retained build and
diagnostic logs deliberately remain for blocked-task resumption, so artifact
cleanup is not claimed complete. `git diff --check` passes. HEAD is unchanged;
all continuation changes are unstaged. No external network, dependencies,
global installation, background/delegated/parallel agent, staging, commit or
push was used. Private virtual Wayland evidence does not establish physical
GPU, monitor/hotplug, personal-desktop or release acceptance.

Suggested commit message after verified closure remains:
`Complete Arch Dock content systems`. The owner controls Git closure.

## TASK-0039 final closure — 2026-09-27

**COMPLETE; the owner committed this closure as `3ab470c`.** This section supersedes
the blocked checkpoint above without rewriting its historical evidence. The
owner explicitly authorized bounded diagnosis/repair cycles for mandatory
TASK-0039 gate failures, overriding execution-contract section 3 for this task.
The prior concealment repair and all Phase-A content work were preserved.

Entry HEAD was `6892c13e7827f4990c71ed2fe49a6462273ccc72`, with a clean tree.
The owner had committed the preceding continuation's ten files (+562/-11),
including the blocked report, as `Arch Dock - Complete Arch Dock content
systems`. HEAD remains unchanged. The subject did not establish completion;
the final current-tree evidence below does. No Git writes were performed.

### Proved binding graph and production correction

The retained and current `PanelSegment.qml`, `PanelPresentationController.qml`
and `PresentationStates.js` matched by SHA-256 before repair. The warning was
not caused by a stale generated copy. Minimal segment construction passed.
A small real `PanelScene` reproduction then failed in 83 ms when replacing
`orderedEntries` with an identical snapshot while a closed segment was hovered.
It required neither status data nor an application C++/D-Bus notification.

The closed edge, confirmed with stack traces in a disposable module copy, was:

```text
orderedEntries -> segmentLayout/run.definition -> onDefinitionChanged
  -> presentation.reset() / requestOpen() -> controller.machine
  -> surfaceStateOf(machine) -> segment.expanded -> entry visibility/input
  -> MouseArea.onExited -> runtimeState.hoveredEntry / pointerInside
  -> guardsActive -> evaluateDeferred() -> deliver(collapse) -> machine
```

The nested writes were real opening/collapsing transitions, not no-op
notifications. The reset discarded the guarded state during binding evaluation.
This is a runtime transition cycle exposed by content refresh, not an initial
construction cycle. TASK-0039 makes these refreshes frequent, but its status
provider is not necessary to reproduce the underlying segment defect. Native
Qt item/hover notifications carry the feedback; no Arch Dock C++ NOTIFY change
was needed.

`PanelSegment.qml` now routes definition updates through `updatePresentation()`
without resetting the controller. The existing state machine remains the sole
owner. The new `tst_PanelScene.qml` regression fails on binding-loop warnings and
asserts zero transient surface changes across identical content/configuration
refreshes, preserved entry hover, guarded preference changes, and collapse when
the pointer leaves, in both animated and reduced-motion modes. Both cases failed
before the production correction and pass afterward. No timer, deferred callback,
warning exception, duplicate controller or changed product semantics was added.

### Additional mandatory-gate harness corrections

Three distinct test defects were reproduced and corrected in
`tests/visibility-window.py` under the owner override:

1. **Configuration acknowledgement:** after a bottom-to-top move, compositor
   coordinates were correct, but the click trace still showed the previous
   `open:open` presentation profile. The requested collapsed profile arrived
   afterward and reset presentation during input. `configure()` now waits for
   the authoritative applet's observed profile to match the backend projection
   before proceeding. A fresh pointer sample alone was insufficient.
2. **Partial log records:** both interaction tests raised `JSONDecodeError`
   when the reader reached EOF during a logger write. A split-write probe against
   the actual `pump()` reproduced the exact unterminated-string error. The reader
   now retains incomplete lines until their newline. The probe verifies split
   prefixes/JSON, one delivery, and continued rejection of malformed complete
   records. Errors are not swallowed.
3. **Keyboard readiness:** the first complete final run passed 74 tests but
   failed folder dismissal. A focused discriminator reproduced Escape sent when
   the popup window was active but its content lacked focus; focus arrived later
   and the popup stayed open. Folder key delivery now waits for both native
   window activation and content focus. It uses the original eight-second bound.

Temporary pointer/stack tracing was removed. The small profile and focus
observations remain in the existing staged-only harness. No assertion, QML-error
scan or timeout was weakened; no arbitrary sleep or retry was added.

### Final verification accounting

The existing task-specific Debug/AUTO build at
`/tmp/archdock-task0039.IZhTqK/build` was reused. Source/build identity was checked;
the QML change triggered module reconfiguration/copying. Fresh incremental full
builds passed against the final source. The final suite deliberately omitted
`--stop-on-failure` and emitted JUnit accounting for all tests.

| Gate | Evidence and result |
| --- | --- |
| Phase A | Retained 75/75, 283.47 s; all corresponding checks also pass in the final current-tree suite |
| Segment regression | RED: both motion cases warn and make three unintended surface changes; GREEN: 4/4 QtTest entries including init/cleanup, zero warnings |
| Adjacent scene/presentation/guard CTests | 4/4 PASS, 5.17 s |
| Native concealment discriminator | 1/1 PASS, 64.05 s; actual hide -> one terminal report in 0.379 s; unchanged widgets and same-window reveal |
| Corrected window plus combined content gates | 2/2 PASS, 128.17 s (64.16 / 64.00 s) |
| First complete final run | 74 PASS, 1 FAIL, zero not run, 281.24 s; folder focus race described above |
| Corrected folder-focus gate | 1/1 PASS, 64.34 s; combined content/coalescing/visibility/disconnect/expiry all pass |
| Final build | PASS, exit 0, `closure-verified-build.log` |
| Final full suite | **75/75 PASS, 285.59 s, exit 0**, `closure-verified-ctest.log` |
| Final JUnit accounting | 75 cases, zero failures/errors/skips/disabled; zero not run |
| Final staged rendering/Studio | PASS, 89.24 s |
| Final window interaction | PASS, 64.00 s; four native edges, free ring/arc, exact actions and guards |
| Final combined folder/content | PASS, 64.00 s; all five folder layouts on both hosts, three segments, content controls and source lifecycle |
| Final QML diagnostics | Zero `Binding loop detected` messages and zero runtime QML-error gate failures in the complete detailed log |

The final combined scenario measured **100 updates -> 2 global content
revisions**, compared with one or two in focused runs and two at the original
checkpoint. The global counter also includes status-provider updates; the
100 ms coalescing implementation and existing update-frequency bounds were
unchanged and all performance assertions passed. This remains within the
previously verified range, with 98% fewer revisions than source updates.
Native concealment produced exactly one terminal report in **1.561 s** in the
final suite. Hidden native overlays deferred while the free host updated,
sampling stopped with no visible status consumer, and reveal/disconnect/
temporary-status expiry behaved correctly. Native widget IDs stayed unchanged.

Exact final commands (the task-owned run root was removed after recording results):

```bash
cmake --build /tmp/archdock-task0039.IZhTqK/build --parallel 1
env QT_QPA_PLATFORM=offscreen /usr/lib/qt6/bin/qmltestrunner -input tests/tst_PanelScene.qml -import /tmp/archdock-task0039.IZhTqK/build/qml-imports PanelScene::test_contentRefreshPreservesHoveredSegment
env DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/archdock-task0039.IZhTqK/no-parent-bus ctest --test-dir /tmp/archdock-task0039.IZhTqK/build --parallel 1 --output-on-failure -R '^(panel-scene|panel-presentation|panel-presentation-guards|panel-guard-interaction)-test$'
env ARCHDOCK_VISIBILITY_DISCRIMINATOR=1 DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/archdock-task0039.IZhTqK/no-parent-bus ctest --test-dir /tmp/archdock-task0039.IZhTqK/build --parallel 1 --output-on-failure -R '^folder-interaction-smoke$'
env DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/archdock-task0039.IZhTqK/no-parent-bus ctest --test-dir /tmp/archdock-task0039.IZhTqK/build --parallel 1 --output-on-failure -R '^(window|folder)-interaction-smoke$'
env DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/archdock-task0039.IZhTqK/no-parent-bus ctest --test-dir /tmp/archdock-task0039.IZhTqK/build --parallel 1 --output-on-failure --output-junit /tmp/archdock-task0039.IZhTqK/closure-verified-junit.xml
git diff --check
```

### Consolidated acceptance

| Inherited criterion | Final proof |
| --- | --- |
| A: Badges/progress render in the correct layer/state | PASS: overlay/source and shared-QML tests; native/free badge, progress, attention and temporary status in live integration |
| A: Stale/disconnected data expires or is unavailable | PASS: overlay model/source checks plus actual native/free sender disconnect and temporary expiry |
| A: System status updates without blocking the UI | PASS: worker-based collection and unavailable-data tests; live CPU/memory readings and demand suspension |
| A: No duplicate native applets without opt-in | PASS: status uses explicitly selected shared segments; exact native widget IDs remain unchanged |
| B: No advertised content placeholder page remains | PASS: persisted content controls and source/capability-driven absence verified in Studio/backend/shared UI |
| B: Visible controls persist, apply, render and are tested | PASS: model/schema/transaction/editor/QML checks plus native/free switches, folders and three segments |
| B: Hidden/concealed content throttles appropriately | PASS: actual KWin hidden state, correct host phase, one report, hidden-overlay deferral, status pause and reveal |
| B: Full suite passes | PASS: all 75 executed, no failures/skips/not-run tests |

Phase A and Phase B verification are complete; no mandatory failure remains.
Current continuation changes are limited to `PanelSegment.qml`,
`tests/tst_PanelScene.qml`, `tests/visibility-window.py`, and closure documentation
in this file, `shared-renderer.md`, `RELEASE_CHECKLIST.md` and the retired handoff.
Earlier overlay/status/content/native-observation implementation remains in the
owner's commits. No successor, dependency, external network, global installation,
personal-desktop mutation or delegated/background/parallel agent was used.

Final cleanup PASS: all **28** private runtime roots named in the task logs are
absent, and no process retains those paths or the task root in its environment.
Disposable instrumentation probes removed their own roots. After the evidence
was recorded, the task-owned `/tmp/archdock-task0039.IZhTqK` build/log/probe root
was removed and its absence verified. No `/tmp/archdock-rendering-import.*`
directory remains. Temporary paths/log names above now identify historical runs,
not retained artifacts. Documentation closure and `git diff --check` pass; all
continuation changes remain unstaged and HEAD is unchanged.

The environment is Arch Linux, Qt 6.11.2, KWin/Plasma 6.7.5 and KF6 6.30.
Private virtual Wayland evidence does not claim physical GPU, monitor/hotplug,
personal-desktop or release acceptance. General release boxes remain unchecked.
The suggested owner-controlled commit remains `Complete Arch Dock content systems`;
it contains TASK-0039 closure only, with no Git writes performed by the agent.

## TASK-0040 implementation — 2026-10-01

**COMPLETE.** The work was implemented and verified on baseline `3ab470c` with
nothing staged. On 2026-10-01 the owner instructed "commit and sync now"; the
agent then made one commit, `Add Arch Dock built-in preset catalogs`, on `main`
and pushed it to `origin/main`. One primary session did the work; no
background, delegated or parallel agent was used.

### Delivered

- **Models** (`src/model/`): `PresetIdentity`, `IconPresetDefinition`,
  `PanelPresetDefinition`. Strict parsers: unknown fields and any value the
  settings schema would change are errors with a JSON pointer.
- **Catalogs and store** (`src/presets/`): `PresetCatalog` (two immutable,
  all-or-nothing installed catalogs), `UserPresetStore` (versioned, user ids
  only, `QSaveFile`), `PresetCapabilityResolver`, `PresetLibrary`.
- **Lineage on the active panel** was already present as `PanelPresetOrigin`
  and is unchanged.
- **Data**: `data/presets/panels/` and `data/presets/icons/`, each an index plus
  15 definitions, installed to `share/arch-dock/presets/`.
- **Studio**: six pages. Panels gains Panel Themes / Skins, Built-in Panel
  Presets and My Panel Presets; Icons gains Icon Styles (real cards), Built-in
  Icon Presets and My Icon Presets. Existing tab indices are unchanged.
  `PresetBrowser.qml` and `PresetCard.qml` draw every card through
  `LivePanelPreview`.
- **Backend surface**: `PanelWindow` gained one member and one context
  property, `presetLibrary`. No slot was added, so the D-Bus surface is
  unchanged.
- **Docs**: [PRESET_PACKAGE.md](PRESET_PACKAGE.md) and a preset-card section in
  [shared-renderer.md](shared-renderer.md).

### Approved adaptations

- Five icon presets are a shipped style plus declared overrides: `glass-tile`,
  `blue-pedestal`, `red-pedestal`, `holographic-tile`, `beveled-sci-fi`.
- `holographic-semicircle` is a procedural 2D free semicircle with no theme. No
  built-in preset uses `true3d`.
- `octagonal-platform` and `orange-arc-dock` fall back to their theme's own
  procedural tier, then the procedural surface. `builtin-themes.json` is
  unchanged; its `fallbackThemeId: holographic-ring` for those two themes cannot
  draw their layouts.
- Studio QML stays in `qml/runtime/`. Card actions are select, Duplicate, and
  for user presets Rename and Delete. There is no Apply, Preview on Desktop or
  Set as Default; those belong to TASK-0041.

### Deviations from the approved plan

- `tests/PresetTestSupport.h` was added to share fixtures between the three
  preset test programs.
- `tests/PanelWindowCapabilityTest.cpp` gained one slot,
  `studioPresetPagesBrowseWithoutChangingAnyPanel`, and its target gained the
  animation-profile catalog path. This is the only test that drives the real
  Studio popup's new pages.
- `PresetCatalog.cpp` was edited again in the resolver step to call the
  resolver.
- New source and test files number 22, as planned, but the set differs by the
  support header.

### Verification

| Gate | Result |
|---|---|
| Baseline at `3ab470c` | 74/75, then `rendering-import-smoke` passed on its single permitted re-run (the documented environmental flake) |
| Phase A gate, incremental build | **80/80**, 317.25 s |
| Consolidated gate, fresh configure and build | 0 compiler warnings; **80/80**, 321.17 s |
| `git diff --check` | clean |

New tests: `preset-definition-test` (89 passed), `preset-catalog-test` (73),
`preset-library-test` (12), `preset-browser-test` (14),
`preset-staged-preview-smoke`. Extended: `studio-navigation-test` (10),
`settings-editor-model-test` (21), `studio-preview-contract-test`,
`panel-window-capability-test`.

Three failures occurred during implementation. Each was diagnosed before one
correction and one re-run:

1. A browser test clicked a button in the frame it became visible, before the
   layout pass. The test now waits for that frame.
2. Preset records reached `LivePanelPreview` with Qt sequences, which its copy
   turns into keyed objects. `presetRendererCandidate()` now copies with
   `copyValue`, as `rendererCandidate()` does for its nested data.
3. The capability test target had no animation-profile catalog, so the preset
   library correctly reported its resources unavailable there.

### Acceptance

| Criterion | Result | Proof |
|---|---|---|
| Exactly 15 + 15 valid built-ins installed | PASS | `preset-catalog-test` exact id and name lists; staged smoke counts 15 + 15 |
| Catalogs and resource types separate | PASS | Two catalog classes, formats and directories; cross-type files rejected |
| Every card renders real shared-renderer output | PASS | `preset-library-test`: 30 real cards, non-empty, repeatable, at the reported tier, no QML warning |
| Built-ins cannot be overwritten; derivative gets a new id and round-trips | PASS | Store and library tests; installed tree digest unchanged |
| Missing capability selects the fallback or marks incompatible, no fake Apply | PASS | Resolver and library tests; contract test forbids an Apply action |
| Selecting cards mutates no panel | PASS | Registry revision, panel records and settings unchanged, in the library test and in the real Studio popup |

### Limitations and observations

- A user preset's fields cannot be edited in Studio yet. The store API
  supports it; the editing UI arrives with TASK-0041's draft.
- Free-layout presets are small in a card because the whole scene is scaled to
  fit. Selecting one shows it in the larger Studio preview.
- **Pre-existing defect, not changed:** the Studio's own panel preview and its
  theme cards log `PanelScene.qml:196 TypeError` for a procedural linear panel
  whose segments have not been edited, because `rendererCandidate()` passes the
  `segments` list as a Qt sequence. Details are in
  [shared-renderer.md](shared-renderer.md).
- During the consolidated gate a fresh build was started without a job limit
  and the owner's machine crashed. The gate was repeated one step at a time
  with four build jobs. No repository file was lost.
- Private virtual Wayland results do not establish physical GPU,
  monitor/hotplug, personal-desktop or release acceptance. Release boxes stay
  unchecked.

Cleanup PASS: the task build directory and every temporary staged prefix were
removed, and no `/tmp/archdock-*` root or task process remains. The commit is
`Add Arch Dock built-in preset catalogs`; the next task records its hash.

## TASK-0041 implementation — 2026-10-02

**COMPLETE in the working tree. Phase A and fresh consolidated gate: PASS.**
The owner approved the exact TASK-0041 plan, subsequently required completion
of all remaining gates with workarounds where needed, paused work after the
2026-10-01 checkpoint, and explicitly resumed it on 2026-10-02. No replanning
or new scope replaced that approval.

TASK-0040 predecessor closure is `a7552054d79e80795282746d38da049ebe158d6b`.
The initial TASK-0041 implementation is `2905761e3dd7fe935d91187e51b1d276e78ece9e`;
the committed/synced repair checkpoint and this continuation's entry HEAD are
`a3a522b46cca63e81176611d563f06047acdc73b`. Entry was clean on `main`.
The active consolidated task pack's `SHA256SUMS.txt` passed verification.
Earlier TASK-0040 statements that desktop actions/editing were future work
describe its historical boundary and are superseded by this section.

### Implemented behavior and file order

The approved file placements were adapted to the existing shared models,
transactions, renderer bridge, Studio and disposable Plasma harness:

1. `PresetApplication.*`, `PanelRegistry.*`: shared pure preparation, independent
   icon isolation, full normalized custom snapshots, lineage and atomic preset
   commit/adoption through the existing transaction/revision boundary.
2. `PresetDefaultStore.*`, `PresetPreviewRecovery.*`: independent future-creation
   defaults and a bounded write-ahead recovery journal, with atomic writes,
   strict validation and retained unsafe/unrecoverable records.
3. `PresetPreviewSession.*`: one active session, all seven normative states,
   streamed ephemeral drafts, explicit apply/custom/default actions, exact
   rollback, temporary-host conversion and recoverable `BLOCKED` failures.
4. `PanelWindow.*`: ownership-checked native/free preparation, snapshots,
   renderer overrides, host restoration, one-revision commit, verified token
   conversion/adoption, interruption recovery and defaults on new creation.
   `/PresetAudition` is a separate interface; `/Control` remains unchanged.
5. `PresetCard.qml`, `PresetBrowser.qml`, `PresetAuditionBar.qml`,
   `SettingsPopup.qml`: explicit desktop actions, active draft customization,
   status/errors, default selection, keyboard/accessibility and interaction
   guards. Hover/selection continue to affect only embedded previews.
6. The dock applet's `main.xml`/`main.qml`: a bounded, ownership-checked command
   restoring only its own free desktop container, with independent backend
   readback and command clearing.
7. Unit/QML/Studio contracts, CMake and `run-preset-audition-matrix.sh` plus the
   shared lifecycle harness: five isolated runtime groups, real staged renderer
   loading, exact host rollback, custom reuse, crash cleanup and unrelated
   native/free fixture preservation.
8. This continuation repairs one proved readiness race in
   `run-plasma-lifecycle.sh` and updates the preset/lifecycle/state/release
   documentation. It reuses the checkpoint's production implementation.

### Native constraints and corrections

Plasma 6.7's native scripting geometry setter is a no-op, as confirmed against
the [KDE source](https://github.com/KDE/plasma-workspace/blob/Plasma/6.7/shell/scripting/widget.cpp#L158).
Free rollback therefore restores the owned applet's actual layout container
after refreshing the original renderer and verifies the exact native readback.
Failed restoration retains the recovery journal. Free scene bounds follow
their layout; native width/height placement hints do not resize a free host.

The checkpoint already corrected deferred applet removal/readback, structured
native renderer replies, immutable inactive preset values, renderer-tier
inference for saved custom panels, stable screen identity for new native
defaults and live theme candidates for temporary drafts. Browser assertions
check action sets independently of QML child traversal order and verify that
incompatible Apply/Preview buttons remain disabled.

Two failures occurred during this resumed phase gate; both stopped later
batches and were diagnosed before correction:

- `window-interaction-smoke` failed in its preflight because the isolated
  PySide6 environment hid the installed system `gi` binding. The system GTK 4,
  PyGObject and libei probe passed. Enabling standard system-site access in
  that disposable venv fixed the combined dependency probe; the unchanged
  runtime test then passed in 63.73 s. No global package was installed.
- The defaults matrix failed after its deliberate service crash because
  `gdbus wait` returned before a subsequent PID lookup saw an owner. Private
  applet activation can race broker disconnection. The harness now pins a
  unique name, resolves and confirms its live PID/owner inside the original
  20-second startup bound. Only observed disappearance/change races retry;
  permanent errors and malformed replies fail. A deterministic fixture
  reproduced the old failure, passed transient and owner-switch cases with
  the correction, and retained immediate permanent/malformed-error failures.
  Defaults passed in 38.06 s; all four other affected matrix groups were
  rerun and passed. No ownership, geometry, revision or orphan assertion was
  weakened, and no timeout was increased.

### Verification

Actual platform: Arch Linux kernel `7.2.7-arch1-1`, Plasma/KWin `6.7.5-1`,
Qt base `6.11.2-3`, declarative `6.11.2-2`, Quick3D `6.11.2-1`,
KF6 KConfig/KCoreAddons `6.30.0-1`, Python `3.14.7`, PySide6 `6.11.2`,
GTK `4.22.5`, PyGObject `3.56.3` and libei `1.6.0`.
Fresh configuration uses the repository default `ARCHDOCK_ENABLE_QUICK3D=AUTO`,
which discovers Quick3D on this machine. No optional renderer requirement is
made mandatory in production.

The fresh phase build passed nine separate target groups at **two jobs**.
CTest ran at **one job**, in these ranges, with heavy/private checks alone:
`1–10`, `11–20`, `21–30`, `31`, `32–40`, `41–50`, `51–60`, `61–64`, `65`,
`66`, `67`, `68–72`, `73`, `74–75`, `76`, `77`, `78`, `79`, `80`, `81–87`.
JUnit coverage confirms all 87 available names executed, with no outstanding
failures, errors, skips, disabled or not-run tests. The sum of successful batch
elapsed times is **431.70 s**; it excludes the recorded failed attempts and
superseded matrix runs, rather than claiming one uninterrupted CTest command.

```bash
cmake -S . -B build-codex-task-0041
cmake --build build-codex-task-0041 --parallel 2 --target <target-group>
env PATH="$PWD/build-codex-task-0041/test-python/bin:$PATH" \
  QT_FORCE_STDERR_LOGGING=1 CMAKE_BUILD_PARALLEL_LEVEL=2 \
  DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent/archdock-task0041-parent-bus \
  ctest --test-dir build-codex-task-0041 --parallel 1 --stop-on-failure \
    --output-on-failure --output-junit <batch.xml> -I <first,last>
```

Build groups: application alone; overlay/system/panel/preset definition;
preset catalog/session/library/icon identity; theme/icon/chassis/energy assets;
baked/source/processed assets/settings schema/animation; renderer/capability
and settings/content/icon transactions; registry/folder/window-preview/dock
models; panel-window capability alone; placement/visibility/Plasma adapter/
script result. No gates overlapped and no agents were used.

### Acceptance evidence

| Required criterion | Result | Fresh proof |
| --- | --- | --- |
| Existing owned panel preview and exact Cancel/Revert | PASS | Session unit tests; existing matrix and defaults group's existing-free renderer/geometry rollback |
| Temporary new/free/incompatible host; Cancel leaves no applet/record/token/default change | PASS | Temporary matrix, native/free ownership counts, unchanged registry/defaults and no journal |
| Exactly one revision or exactly one converted managed host on Apply | PASS | Existing/icon revision assertions, temporary token conversion and one-record/one-host audit |
| Reusable custom normalized copy; built-in bytes unchanged | PASS | Session/store tests, real panel and icon custom save/reopen, staged built-in SHA256 checks |
| Defaults affect future creation only | PASS | Unit/Studio tests and combined/independent icon defaults on new native/free instances; earlier records unchanged |
| Icon-only isolation | PASS | Pure preparation rejection tests and complete renderer/registry/host comparison in icons matrix |
| Interruption restores or retains recoverable BLOCKED; never silently commits | PASS | Session/journal tests, temporary/placement/existing-free service crashes, conversion-before-adoption and PlasmaShell restart |
| Unrelated panels/widgets preserved | PASS | Unrelated native and free fixtures checked after every matrix scenario |

Private D-Bus, real KWin Wayland/PlasmaShell and virtual outputs establish the
task's disposable-session acceptance. They do not establish personal-desktop,
physical GPU/monitor, hardware hotplug or release acceptance. The known
pre-existing `PanelScene.qml:196` Qt-sequence warning remains outside this
task, as specified in the approved plan. Profiles/import/export/shortcuts
remain TASK-0042; startup/Arch packaging TASK-0043; platform/performance
hardening TASK-0044; release regression TASK-0045. No later task is started.

### Fresh consolidated closure and cleanup

After the phase gate and documentation updates, all project build output was
removed. A separate fresh configure and all nine two-job target groups passed
(summed build-command elapsed time **560.97 s**). The disposable Python
dependency environment was parked without executing it elsewhere, then
restored to its original absolute path; no compiled project output or CMake
cache was reused. The fresh phase build had passed the same groups in 586.27 s.

The final suite ran the same 20 sequential ranges once, with no failed or
retried consolidated batch. Successful test-command times sum to **427.05 s**.
JUnit independently confirms exactly the 87 configured names, each executed
once with status `run`, and zero failure/error/skip/disabled/not-run result.

| Final check | Result | Batch elapsed time |
| --- | --- | --- |
| Full available consolidated CTest suite | **87/87 PASS** | **427.05 s** |
| Rendering/Studio staged runtime | PASS | 83.05 s |
| Native/free window interaction | PASS | 64.00 s |
| Folder/segment interaction | PASS | 63.99 s |
| Staged preset library, 15 + 15 installed definitions | PASS | 16.98 s |
| Browser and audition QML | 2/2 PASS | 1.12 s |
| Existing native audition/custom copy/Apply | PASS | 13.09 s |
| Temporary free/native audition and live theme draft | PASS | 24.73 s |
| Icon-only audition/custom copy/Apply | PASS | 13.96 s |
| Service/conversion/PlasmaShell interruption | PASS | 19.57 s |
| Defaults and exact existing-free Cancel/crash recovery | PASS | 36.03 s |

Cleanup PASS: all **21 recorded private runtime roots** are absent and no
task-owned process remains. `build-codex-task-0041`, its PySide6 environment
and the small `build-codex-task-0041-evidence` archive were removed after
recording results. Pre-existing build directories, including tracked
`build-codex-task-0014`, were preserved. Raw disposable logs are historical
observations now; the commands, versions, counts and failure accounting above
are the retained evidence. Internal document file links and new task anchors
were checked; `git diff --check` passes.

Entry/final HEAD remains `a3a522b46cca63e81176611d563f06047acdc73b` on `main`.
This continuation changes six files: the shared lifecycle harness, followed
by PRESET_PACKAGE.md, plasma-lifecycle.md, CURRENT_STATE.md,
RELEASE_CHECKLIST.md and the historical handoff marker. No staging, commit or
push was performed in this resumed continuation. Suggested closure commit:
`Complete TASK-0041 audition verification and documentation`.
The owner-requested checkpoint commit/push on 2026-10-01 remains intact.
No agents, global installation or personal-desktop mutation were used.

## TASK-0042 — complete profile management and KDE shortcuts — 2026-10-02

**COMPLETE: Phases A, B, C and the separate fresh consolidated gate PASS.**
Entry was clean `main` at `96ea9e070a9805026b01ded008dfbf11c85c0b4a`, with
TASK-0041 closed by current source and its 87/87 verification record. The
consolidated reference pack was inventoried (175 files); all 174 entries in
`SHA256SUMS.txt` passed. Contracts, tied specifications and legacy tasks
0079–0081 governed one approved plan. The owner approved exact implementation
and subsequently requested commit and sync after completion.

This record supersedes earlier statements that profiles and shortcuts are
future work. TASK-0043 packaging/startup, TASK-0044 platform hardening and
TASK-0045 release regression remain outside this task.

### Implemented behavior and reuse

- **A — store/schema:** `ProfileStore.*` stores version-1 named complete panel
  sets, revisions, screen policy, metadata and optional preset lineage.
  Existing panel serialization/migration retains durable settings and strips
  live associations and transient state. Missing references resolve safely on
  an effective copy. Listing/loading never applies a profile. Explicit capture
  supplies the current arrangement rather than inventing a default panel set.
- **B — management/transaction:** `ProfileManager.*`, `ProfileApplyTransaction.*`
  and full-set `PanelRegistry` operations provide CRUD, data-only import/export,
  one checked registry publication, a write-ahead owned-host backup, rollback
  and explicit interrupted recovery. Import generates new local identities.
  Assets reuse `ThemePackage` validation/materialization with managed-path,
  bounded-transfer and strict non-executable SVG checks. Import/export share
  portable path validation, including literal Unicode and spaces.
- `PanelWindow` reuses existing owned native/free capture, creation, geometry,
  readback and cleanup helpers. Native visibility uses the existing Plasma
  adapter without an independent settings write during a transaction.
  Restoration checks exact tokens and full-set revisions. Uncertain ownership,
  concurrent changes or partial restoration retain a precise BLOCKED record.
  A moved free panel receives a verified replacement before old-host removal.
- **C — shortcuts:** `ProfileShortcutManager.*` uses KDE GlobalAccel, stable
  profile-ID QActions and `NoAutoloading`. Exact/prefix conflict checks and
  native readback prevent stealing keys. Explicit opt-in and assignments live
  separately from portable profiles. Activation resolves the latest saved
  revision and uses the same apply transaction. Delete/off/shutdown remove
  owned registrations; failed cleanup exposes actual remaining action IDs and
  keys and allows a retry. Invalid profiles cannot register or activate.
- `ProfilePage.qml` and `SettingsPopup.qml` provide explicit profile and shortcut
  controls, revision-aware requests, conflicts, transaction/recovery status and
  draft/audition guards. No selection or import implicitly applies a profile.
  The legacy `/Control.applyProfile` appearance selector keeps its contract;
  complete arrangements and shortcuts use `/Profiles`, `org.archdock.Profiles`.
- CMake shares the profile backend across application/tests, packages the page
  and links `KF6::GlobalAccel`. New tests reuse the existing disposable Plasma
  launcher and unrelated-object sentinels. No second compositor harness,
  privileged key hook, preset/audition implementation or successor feature
  was introduced. See [PROFILE_PACKAGE.md](PROFILE_PACKAGE.md) and
  [plasma-lifecycle.md](plasma-lifecycle.md#complete-managed-profile-arrangements).

### Gates and fresh evidence

All builds used **one compile job**. CTests ran serially in bounded name batches;
each private runtime check ran alone. No agents or concurrent gates were used.

| Gate | Result | Summed successful test seconds |
| --- | --- | --- |
| Phase A, legacy TASK-0079 | 88/88 PASS; fresh build green | 443.36 |
| Phase B, legacy TASK-0080 | 92/92 PASS; boundary build and final four profile checks green | 444.89 |
| Phase C, legacy TASK-0081 | 94/94 PASS; full build green | 461.12 |
| Separate fresh consolidated build/suite | 94/94 PASS | 478.24 |

The fresh final configure used a separate empty `build-codex-task-0042-final`,
default AUTO Quick3D and the installed Qt module. Seven bounded target groups
(36 test executables plus application/rendering module) passed in **1053.41 s**
of summed build-command time; the subsequent all-target build also passed.
No compiled project output or CMake cache was reused. Only the local test
Python environment was reused. Final JUnit was matched against the configured
94 unique names: every CTest ran, with zero failures/errors/CTest skips. Some
older offscreen QtTest cases deliberately defer private-only behavior to their
separate runtime companions; the CTest count does not assert zero internal
QtTest skips across the entire project.

Final new-backend QtTest totals (including initialization/cleanup): store 16,
transaction 10, manager 7, shortcut adapter 10, all PASS. The profile page has
explicit management, guard and shortcut-control coverage. Real private runtime
observations include:

| Final runtime check | Result | Seconds |
| --- | --- | --- |
| Staged rendering/Studio | PASS | 82.56 |
| Native/free window interaction | PASS | 64.16 |
| Folder/segment interaction | PASS | 64.00 |
| Staged preset resources | PASS | 18.14 |
| Existing/temporary/icon/recovery/default preset scenarios | All five PASS | 116.85 |
| Profile matrix apply | PASS | 22.28 |
| Profile matrix shortcuts | PASS | 15.59 |

Profile P1 imported a native/free arrangement without applying it, then applied
the declared logical set with verified native auto-hide and owned free geometry.
P2 refused a read-only registry destination and restored exact previous native
placement/visibility, free geometry and registry. P3 restarted with a durable
interrupted record: no automatic restoration occurred, and explicit recovery
restored the verified backup. Unrelated panel and desktop-applet sentinels
remained unchanged through every scenario.

Shortcut S1 checked explicit opt-in and actual native key registration. S2
refused another profile's key and an occupied KDE key without changing either
native owner. S3 invoked the real native component action for a renamed stable
ID and waited for its authoritative completed full-set transaction. S4 proved
invalid IDs create no action, disable removes keys, re-enable restores the
saved assignment and deletion removes it. Unit adapters also prove stale
revision/interaction rejection, failed readback, configuration-write rollback
and visible, retryable incomplete native cleanup.

### Inherited criteria

| Phase / inherited criterion | Status | Evidence |
| --- | --- | --- |
| A: round-trip complete panel data | PASS | Store parser/round-trip tests |
| A: safe missing-reference fallback | PASS | Effective reference tests and preparation |
| A: exclude runtime hover/transition state | PASS | Portable serializer and runtime-claim rejection |
| A: load does not apply | PASS | Store/manager tests; private capture/import |
| B: persistent CRUD/import/export controls | PASS | Manager, store and QML controls |
| B: declared managed panel set | PASS | Transaction tests and private P1 |
| B: usable previous state or precise recovery | PASS | Failure/partial-record tests and P2/P3 |
| B: preserve unrelated Plasma objects | PASS | Exact-token guards and all private sentinels |
| C: correct profile transaction on activation | PASS | Manager adapter and native S3 |
| C: visible non-destructive conflicts | PASS | Adapter/UI tests and native S2 |
| C: deletion removes shortcut | PASS | Manager tests and native S4 readback |
| C: invalid profile has no registration | PASS | Adapter/store tests and native S4 action list |

### Corrections, reproducibility and cleanup

Focused failures were resolved before continuing: the Phase A ID parser needed
absolute anchors to reject a trailing newline; Phase B's artwork fixture needed
the existing stable desktop-entry identity and its import/export path needed
strict SVG rejection beyond the reused legacy validator. A Phase B compile
call needed the existing publication boolean. The initial private fixture read
the registry association before readiness; it now waits for both the owned host
and authoritative association. Each proved cause received one focused
correction and a passing rerun. Filename symmetry and native failure reporting
were then checked before the full Phase C and final gates. No unresolved
failure, waived assertion or successor-task workaround remains.

Commands used: `cmake -S . -B build-codex-task-0042-final`; per-group
`cmake --build build-codex-task-0042-final --parallel 1 --target <targets>`;
then `cmake --build build-codex-task-0042-final --parallel 1`. CTests used
`--parallel 1 --stop-on-failure --output-on-failure`, exact name-regex batches
and one JUnit file per batch. The task-local dependency setup was
`uv venv --system-site-packages --python /usr/bin/python build-codex-task-0042/test-python`
and bounded `uv pip install --no-cache --python build-codex-task-0042/test-python/bin/python PySide6==6.11.2`.
No package was installed globally.

Equivalent bounded full-suite reproduction for the current 94-test ordering:

```bash
export PATH="$PWD/build-codex-task-0042/test-python/bin:$PATH"
export QT_FORCE_STDERR_LOGGING=1 CMAKE_BUILD_PARALLEL_LEVEL=1
export DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent/archdock-task0042-parent-bus
for range in 1,8 10,11 12,21 22,31 9,9 32,34 35,35 36,45 46,55 56,65 \
             66,68 69,69 70,70 71,71 72,76 77,77 78,80 83,83 84,84 \
             85,85 86,86 87,87 88,94 81,81 82,82; do
    ctest --test-dir build-codex-task-0042-final --parallel 1 \
        --stop-on-failure --output-on-failure -I "$range" || break
done
```

Platform: Qt base 6.11.2-3, declarative 6.11.2-2, Quick3D 6.11.2-1;
KWin/Plasma 6.7.5-1; GlobalAccel 6.30.0-1 and daemon 6.7.5-1. Disposable
D-Bus/KWin Wayland/PlasmaShell and native component activation establish task
acceptance. Physical keyboard/GPU/monitor, hardware hotplug, personal-desktop
and release acceptance are not established. The pre-existing
`PanelScene.qml:196` sequence warning remains outside the approved task.

Cleanup PASS: all 15 recorded private runtime roots are absent and no
task-owned process remains. Both task build directories, local Python environment,
staged installations, raw diagnostics and temporary runners were removed after
recording the results. Pre-existing `build-codex-task-0014` was preserved.
Raw logs are historical observations now; reproducible commands and results
above are the retained evidence. Only the 28 approved task source/test/document
paths changed. Document links and `git diff --check` pass. No personal Plasma
session was restarted or modified. Owner-authorized Git closure uses
`Complete Arch Dock profile management`; this record does not claim a release.

## TASK-0043 — partial startup implementation and runtime blocker — 2026-10-02

Historical stopped run; superseded by the resumed verification below.

**Status: BLOCKED in Phase A.** The owner approved exact implementation of
the consolidated plan. Entry and final HEAD are both
`2816be6d0d0a631829c4249327c73fbc7c473a94`, on `main`; the entry tree was clean.
The changes below remain unstaged. No phase is complete, and Phase B remains
unstarted. No package build, package-manager installation or uninstall has run.

### Partial implementation, in change order

1. The systemd, D-Bus and desktop `.in` templates in `data/` define one bus
   identity and generated executable paths. Direct session D-Bus activation
   is the planned authority; the optional manual systemd unit uses `Type=dbus`
   and the same `BusName`, with no automatic enablement.
2. `cmake/InstallStartupMetadata.cmake.in` generates metadata at install time
   using the effective prefix, preserving logical paths under `DESTDIR`.
   `CMakeLists.txt` installs the executable through `CMAKE_INSTALL_BINDIR`
   and installs those generated descriptors. The three obsolete static
   descriptors were removed after switching the install rules.
3. `src/main.cpp` retains the existing atomic bus-name guard and forwarding,
   while reporting connection, registration and forwarding failures with a
   failing exit status rather than treating every failure as an existing owner.
4. `tests/ValidateSessionStartup.cmake` checks prefix-with-spaces and
   `DESTDIR=/...`, logical `/usr` installations, metadata, executable paths
   and install-manifest membership. `tests/run-session-startup-smoke.sh` adds
   focused diagnostics and installed activation checks; the existing
   `tests/run-plasma-lifecycle.sh` supplies private KWin/Plasma lifecycle and
   ownership safeguards through a bounded startup dispatch.
5. This current-state record and `RELEASE_CHECKLIST.md` record the failure
   boundary. Successful-startup installation documentation and CTest
   registration of the new checks remain unfinished.

### Verification and first unresolved boundary

All executable gates ran serially. Compilation used one job in the fresh,
disk-backed `build-codex-task-0043/phase-a` directory; neither the old bundled
build nor a predecessor build supplied verification.

| Check | Result |
| --- | --- |
| Consolidated pack integrity | PASS, 174/174 entries; inspection reused the approved planning evidence |
| Fresh Quick3D-ON configure; application/module/backend target build | PASS; complete all-target build remains NOT EXECUTED |
| Incremental startup-diagnostic C++ build | PASS |
| Prefix-with-spaces installation and `DESTDIR` installation | PASS |
| Desktop and manual systemd-unit validation; manifest membership | PASS |
| Disconnected-bus and missing-installed-executable diagnostics | PASS after one proved correction of the new diagnostic fixture |
| Private installed startup smoke | FAIL; its one permitted corrected rerun reached the pre-existing QML error below |
| Full available CTest suite | NOT EXECUTED; stopped at the mandatory runtime failure |
| Phase B and consolidated completion gates | NOT EXECUTED |

The first startup invocation expected the explicit request to activate a new
owner. Its private D-Bus log instead proved that Plasma's native watcher had
already activated that installed owner. One focused fixture correction now
accepts either initial activation or reuse, checks `/proc/<pid>/exe` against
the installed binary, and still requires exactly one successful activation.
The single rerun passed those assertions, repeated manual launch and
`--settings` forwarding, identical owner/panel identities, and unrelated
native/free sentinel comparisons. It then failed its runtime-error assertion:

```text
PanelScene.qml:196: TypeError: Property 'some' of object [object Object] is not a function
Installed startup produced a runtime resource error.
```

`segmentDefinitions.some(...)` is the failing expression. The renderer file
is byte-identical to entry HEAD (SHA256
`c27276eadf80e839ed2db3c952d4dba02ec2fc11bc1ba8322f2aad78d12c7100`), and
the preceding TASK-0042 record already documents this sequence warning.
This is a pre-existing renderer failure, not a proved regression introduced
by the startup changes. Execution-contract section 3 therefore requires
stopping; neither patching the renderer nor suppressing the assertion is
authorized by the exact TASK-0043 plan. A separately scoped predecessor
repair is the next boundary before resuming Phase A. No further runtime
attempt or later implementation followed this failure.

Exact failed rerun, from the repository root (exit status 1):

```bash
env PATH="$PWD/build-codex-task-0043/test-python/bin:$PATH" \
    ARCHDOCK_BUILD_DIR="$PWD/build-codex-task-0043/phase-a" \
    ARCHDOCK_QML_INSTALL_DIR=lib/qt6/qml \
    TMPDIR="$PWD/build-codex-task-0043/tmp" \
    DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent/archdock-task0043-parent-bus \
    QT_FORCE_STDERR_LOGGING=1 \
    bash tests/run-session-startup-smoke.sh runtime \
    >build-codex-task-0043/evidence/phase-a-startup-runtime-rerun.log 2>&1
```

Other executed gate commands:

```bash
cmake -S . -B build-codex-task-0043/phase-a \
    -DCMAKE_INSTALL_PREFIX=/usr -DARCHDOCK_ENABLE_QUICK3D=ON
cmake --build build-codex-task-0043/phase-a --parallel 1 --target arch-dock
cmake -DBUILD_DIR="$PWD/build-codex-task-0043/phase-a" \
    -DINSTALL_BINDIR=bin -DINSTALL_LIBDIR=lib \
    -P tests/ValidateSessionStartup.cmake
env ARCHDOCK_BUILD_DIR="$PWD/build-codex-task-0043/phase-a" \
    TMPDIR="$PWD/build-codex-task-0043/tmp" \
    bash tests/run-session-startup-smoke.sh diagnostics
bash -n tests/run-session-startup-smoke.sh tests/run-plasma-lifecycle.sh
git diff --check
```

### Inherited acceptance and retained evidence

| Phase / criterion | Status | Evidence or missing gate |
| --- | --- | --- |
| A: executable matches startup metadata | PASS | Both install modes; installed runtime PID executable comparison |
| A: one activation starts one owner | PASS | Exactly one successful native activation; repeated launch/settings preserve PID and panels |
| A: missing dependency/path diagnostics | PASS | Missing installed executable identifies service/failure; generated descriptor identifies path; disconnected bus fails explicitly |
| A: no source-tree path required | NOT EXECUTED | Metadata paths pass; complete source-independent installed rendering remains unproved |
| B: clean-source package build | NOT EXECUTED | Phase B not started |
| B: installed package starts and renders | NOT EXECUTED | Phase B not started |
| B: uninstall removes files and preserves user configuration | NOT EXECUTED | Phase B not started |
| B: optional 3D remains optional | NOT EXECUTED | Package declarations and verification not implemented |
| B: installed exact 15+15 catalogs and valid references/fallbacks | NOT EXECUTED | Package file-list/catalog audit not executed |

The copied private logs are retained in the ignored
`build-codex-task-0043/phase-a/session-startup-smoke/`, including the QML
failure in `session.log` at lines 86–87. The complete rerun transcript is
`build-codex-task-0043/evidence/phase-a-startup-runtime-rerun.log`.
The ignored build, local Python dependency environment and evidence remain
available for reuse after the blocker is resolved. They are not a completed
cleanup gate. Disposable installed prefixes, metadata probes and private
session temporary directories have been removed; no task-owned private
process remains. No global package installation or personal Plasma change
was performed. No agent was spawned, no concurrent gate ran, and nothing
was staged, committed or pushed. TASK-0044 and TASK-0045 remain unstarted;
this renderer failure is not silently deferred to either task.

## TASK-0043 — resumed startup and Arch packaging — 2026-10-02

The owner authorized resolving the blockers and finding workarounds before
finishing TASK-0043. This permits the bounded prerequisite repair without
replacing the existing consolidated plan or reopening unrelated features.
Baseline and current HEAD remain `2816be6d0d0a631829c4249327c73fbc7c473a94`.

**Phase A COMPLETE.** A native Qt probe and the real private D-Bus reply
confirmed that Qt sequences retain their array methods. The failure was
introduced by `LivePanelPreview.copied()`: its `Array.isArray()` test did not
recognize a native sequence, and its object-copy branch discarded length and
array semantics. A new native-sequence case in `tst_LivePanelPreview.qml`
reproduced the exact `PanelScene.qml:196` error before repair. The preview
copier now reuses the native-sequence recognition condition already present
in `SettingsEditorModel.js`. The renderer expression is unchanged. All seven
preview cases pass, including copy isolation. Qt documents this distinction
in [its sequence conversion reference](https://doc.qt.io/qt-6/qtqml-cppintegration-data.html#qvariantlist-and-qvariantmap-to-javascript-array-like-and-object).

The startup runtime additionally masks the entire source checkout in a
private mount namespace, retaining only the installed prefix and copied test
helpers. The executable is absent from PATH; native D-Bus activation chooses
the installed owner, and the backend reports installed icon-style resources.
Repeated launch/settings forwarding preserves owner and panel identity;
unrelated native/free sentinels are unchanged. No runtime TypeError remains.
The namespace's initial read-only `/tmp` setup error was proved and corrected
with a private writable temporary mount, after which the check passed.

`docs/INSTALL.md` documents direct D-Bus authority, the manual unit and prefix
semantics. Three serial CTests now cover metadata, diagnostics and private
startup. All ten bounded one-job build groups and the all-target build passed.
The complete available suite ran in 27 serial batches: **97/97 PASS**, zero
failures/errors/CTest skips, **501.15 s** summed test time. No predecessor build
was reused. The existing task build supplied fresh verification and remains
available for Phase B's required gate.

All four inherited Phase A acceptance criteria are **PASS**: executable/path
agreement, one owner, explicit missing-path/bus diagnostics and installed
runtime operation with the source checkout hidden. Phase B remains unstarted
at this record's initial write; its package and install/uninstall gates follow
sequentially. No new project-wide license has been selected.

## TASK-0043 — Phase B package verification and final cleanup boundary — 2026-10-02

Both internal phases and all nine inherited acceptance criteria are **PASS**.
The consolidated cleanup gate remains pending only for the system-owned crash
dump identified below. Baseline/final HEAD is unchanged at
`2816be6d0d0a631829c4249327c73fbc7c473a94`, branch `main`; all changes remain
unstaged. No TASK-0044/0045 implementation, agent, concurrent gate, personal
Plasma mutation or global package installation was performed.

### Phase B behavior and file order

1. `PKGBUILD` defines the native Arch route, `/usr` destinations, required Qt/KDE
   dependencies and optional Qt Quick 3D/KPipeWire runtime dependencies. Quick
   3D is required at build time to include its optional renderer, while the
   executable has no Quick 3D linkage. Compilation/autogen use one job; LTO
   and debug splitting are disabled.
2. `packaging/LICENSING.md` preserves the existing component/asset declarations
   and records the unspecified project-wide license. It assigns no new license.
3. `tools/prepare-arch-source.py` exports the current tracked and unignored
   source, with per-file bytes/modes and baseline HEAD recorded in
   `SOURCE_CHECKPOINT.json`. Normalized archive timestamps/ownership make the
   archive stable for that checkpoint. The outer recipe and operational
   current-state/release records are excluded to avoid circular hashes.
4. `tests/PresetLibraryTest.cpp` accepts a copied QML fixture directory. Its
   existing catalog/reference and real-pixel tests are reused against the
   installed shared renderer; production resource lookup is unchanged.
5. `tests/run-plasma-lifecycle.sh` and `run-session-startup-smoke.sh` extend the
   existing startup mode to a pacman-owned `/usr` tree, read-only native
   overlays, executable-byte identity and optional Quick 3D masking. Ordinary
   lifecycle modes remain covered by the full CTest suite.
6. `tests/run-arch-package-smoke.sh` uses native pacman dependency checks in a
   disposable user namespace/root, audits all installed file bytes/modes and
   CMake manifest coverage, reuses the preset and private Wayland harnesses,
   then removes the package and checks user configuration bytes.
7. `docs/INSTALL.md` documents startup authority, prefix/DESTDIR semantics,
   source export/makepkg, owner-controlled installation/removal, dependencies
   and private verification. `PKGBUILD` is pinned to the final source digest.
   This record and `RELEASE_CHECKLIST.md` report the final evidence separately
   from historical blocked records and later production/release acceptance.

### Native verification and proved workarounds

The fresh one-job all-target build passed. The full pre-package suite ran in
the same 27 bounded serial batches: **97/97 PASS**, zero failures/errors/CTest
skips, **498.64 s** summed test time. Phase A's full gate was **97/97 PASS**,
501.15 s. Internal QtTest deferrals to private-session fixtures are distinct
from CTest skips. No passing broad gate was repeated without a phase requirement
or changed executable/test inputs.

Native user/mount namespaces and Bubblewrap read-only overlays were available.
The clean source archive contained **508 source files** plus its internal
checkpoint manifest; every source byte/mode and archive exclusion was audited.
Native `makepkg --verifysource` and `makepkg --cleanbuild --noconfirm` passed,
producing `arch-dock-0.1.0-1-x86_64.pkg.tar.zst`.

The initial disposable install passed dependency resolution and the complete
209-file audit. Native systemd verification then needed a writable temporary
directory inside the read-only namespace. A focused native probe passed with
private `/tmp`; the package test wrapper now supplies that. Installed catalog
and real-pixel checks subsequently passed 8/8, but KWin rejected the nested
runtime socket path because `sockaddr_un.sun_path` is 108 bytes. Reusing the
Phase A disk-backed temporary base shortened the socket path to **94 bytes**;
both subsequent private KWin startup runs passed. These are test-environment
workarounds; no KDE API, native ownership check or runtime assertion was waived.

Only `tests/run-arch-package-smoke.sh` changed between the first clean source
archive and the final archive. Every production and CTest input remained
byte-identical. Native makepkg refreshed its extracted source and reran the
one-job CMake build/package stages, reusing verified unchanged compilation.
All **209 final runtime payload hashes equal the first clean-source package**.
The final checkpoint and its pinned recipe were independently verified again.

The final native install/render/uninstall gate passed:

- Pacman installed into its own root, using copied native dependency records
  and dependency checks enabled. No `--nodeps` or global package operation.
- **209/209** package files match CMake coverage plus the two documented
  license/install notices; all installed bytes and modes match the package.
  Coverage includes executable/startup metadata, both applets, five layout
  templates, KWin watcher, shared QML, themes, icon styles and animation data.
- Installed catalogs contain exactly **15 Panel Presets + 15 Icon Presets**.
  Existing tests validate every reference and compatibility/fallback record;
  all 30 cards render deterministic, non-flat pixels through installed QML.
  The ordinary installed checks passed **8/8 QtTests**; catalog/pixel checks
  with the native Qt Quick 3D QML module hidden passed **4/4 QtTests**.
- Both private virtual KWin/Plasma startup runs passed, including missing
  Quick 3D. The original checkout and clean-export source were hidden. Native
  D-Bus activation selected the package's executable bytes, one owner and one
  successful activation; repeated launch/settings forwarding preserved the
  owner, panel IDs and unrelated native/free sentinels. No resource/TypeError
  assertion was weakened. Desktop/systemd metadata and dynamic linkage pass.
- Native `pacman -R arch-dock` removed **all 209 files** and its database
  record. Plasma and Arch Dock user configuration sentinel hashes remained
  identical. No cache rebuild, restart or automatic service enablement was
  needed in the verified flow.

| Inherited acceptance criterion | Result |
| --- | --- |
| A: staged/installed executable agrees with startup metadata | PASS |
| A: one activation path starts one service owner | PASS |
| A: missing path/dependency or bus failures produce diagnostics | PASS |
| A: installed runtime needs no source-tree path | PASS |
| B: package builds from a clean source checkpoint | PASS |
| B: installed package starts and renders through the documented route | PASS |
| B: uninstall removes package files and preserves user configuration | PASS |
| B: optional 3D remains optional | PASS |
| B: exactly 15+15 valid built-ins and resolved/declared-fallback references | PASS |

Commands used include the fresh `cmake --build ... --parallel 1`, serial
`ctest --parallel 1 --stop-on-failure --output-on-failure --no-tests=error -I
first,last` batches, `python tools/prepare-arch-source.py output`, native
`makepkg --verifysource`, the initial clean build and subsequent bounded
`makepkg --force --config ../makepkg-task.conf --noconfirm` refreshes.
The complete installed test invocation is documented in `INSTALL.md`, using
`ARCHDOCK_BUILD_DIR`, `ARCHDOCK_PACKAGE_INSTALL_MANIFEST`,
`ARCHDOCK_PACKAGE_EVIDENCE_DIR`, disk-backed `TMPDIR`, and
`bash tests/run-arch-package-smoke.sh package-file`.

### Deliverables and final cleanup boundary

Only six deliberate deliverables remain under
`build-codex-task-0043/package-output/`: the package, source archive, pinned
PKGBUILD, `SOURCE_CHECKPOINT.json`, `SHA256SUMS` and `VERIFICATION.json`.
The verification receipt retains acceptance counts and all 209 payload hashes;
raw diagnostics are removed. Source SHA256 is
`566a0ad7fbaa489764f5299dd88d215b6a572d0352c696ceae35b236867b589c`;
package SHA256 is
`29a9038ce40a0c8b581af61cf0a2acfa49bb61e16b9c8e49c14e24d1e69dcfad`.

Task builds, local Python dependency environment, extracted build/source,
temporary pacman installations, namespace probes and raw logs were removed.
The `/proc` environment audit found **zero** remaining task runtime processes;
pre-existing builds and unrelated panels/files were preserved. One diagnostic
artifact remains outside the workspace: the system-owned **3.9 MB** KWin core
from the proved socket-path failure:

`/var/lib/systemd/coredump/core.kwin_wayland.1000.dd07aa413ed141a3960ee681d1112c26.1368188.1790966006000000.zst`

An exact-file cleanup using `sudo -n rm -- path` was refused because sudo
requires the owner's password. The agent cannot supply that authentication.
TASK-0043's consolidated completion checkbox explicitly requires no diagnostic
artifact to remain; final closure is pending the owner's removal of this exact
file and subsequent read-only verification. No other core dump should be removed.

This evidence uses native virtual KWin/Wayland with the installed host Arch/KDE
dependency versions. Physical GPU/monitor/hotplug and broader platform evidence
belong to TASK-0044; release/tag acceptance belongs to TASK-0045. Existing
license declarations remain unchanged and project-wide licensing is unspecified.
Suggested owner-controlled commit: `Package Arch Dock for Arch Linux`.

## TASK-0044 — Configuration recovery Phase A — 2026-10-02

Baseline HEAD: `a5bdd7933591bf75bf030cd144f7c9cea5e7fbae`. The consolidated
pack and all checksums were inspected; the existing approved plan covers both
phases without reopening predecessor work. TASK-0043's exact pending core at
the path recorded above was removed and its absence verified. The owner has
authorized TASK-0044 commit/sync after verification, followed by task cleanup.

The shared version-1 data-only backup service uses QSaveFile, SHA256, private
permissions, trusted application roots and bounded copies. It snapshots settings,
profiles/assets, user presets/defaults, themes and profile-shortcut data before
destructive registry migration, unmarked preset-store adoption, actual legacy
profile rewrite, or profile apply. Installed built-ins and generated/temporary
or executable content are excluded. Retention is configurable 1–20 (default 5),
preserves the newest valid copy despite clock changes, removes corrupt/incomplete
copies and pins interrupted-restore copies. Offline Core-only capture/list/restore
commands use the existing D-Bus ownership lock and refuse conflicting profile
recovery. Migration stages managed assets/settings and leaves original bytes
unchanged on failure; native-host rollback retains its existing ownership rules.

Fresh focused checks pass: configuration-backup, panel-registry, preset-catalog,
profile-store, profile-apply-transaction, profile-manager, and the disposable
configuration-upgrade test (**7/7** distinct CTests). The fixture initially wrote
a Python object rather than native QByteArray; corrected encoding passed that
boundary. Its next failure was a logging-capture error: Qt sent the expected
live-owner refusal to journald. A focused trace and exact journal entry proved
the cause; forcing stderr inside the disposable fixture fixed capture, and the
single rerun passed. Assertions and live-owner refusal remain intact.

The fresh Phase A configure, eight bounded one-job build groups, final all-target
build and all **99/99 CTests PASS**, with no failed, skipped, disabled or not-run
tests. The suite ran in small serial batches; rendering, window/folder interaction,
staged presets, profile apply/shortcuts, all five audition groups and installed
startup each ran alone. This closes all four Phase A acceptance criteria and
allows the approved Phase B work to begin.

The task-local system-site Python environment supplies pinned PySide6 6.11.2
alongside existing system GI; no global dependency was installed. Builds use
one job and tests one worker, short disk-backed TMPDIR, bounded batches and
individual private runtime gates. Commands and recovery limits are in
[INSTALL.md](INSTALL.md#configuration-recovery).
