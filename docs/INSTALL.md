# Arch Dock installation and startup

Arch Dock targets Arch Linux, KDE Plasma 6 and Wayland. The application,
Plasma applets, KWin watcher, shared QML renderer and resource catalogs must
be installed together.

## The simple way: the released package

1. Download the package file, `arch-dock-<version>-x86_64.pkg.tar.zst`, from
   the newest release on the releases page,
   https://github.com/aivars11232/Arch-Dock/releases
2. Update your system first: `sudo pacman -Syu`. Arch Dock is built for the
   Qt and Plasma of an up-to-date system.
3. In the folder where you saved the file, install it; pacman installs the
   dependencies from the Arch repositories:

   ```bash
   sudo pacman -U ./arch-dock-<version>-x86_64.pkg.tar.zst
   ```

4. Open **Arch Dock** from the application menu.

Install from the downloaded file, never with `pacman -U` and a web address:
pacman requires a signature for a file it downloads itself, and the releases
carry none for pacman.

From 0.1.1-55 on, Arch Dock updates itself from Panel Studio > **Updates**
(see [Upgrade](#upgrade)). Every release on
https://github.com/aivars11232/Arch-Dock/releases carries:

- the package, `arch-dock-<version>-x86_64.pkg.tar.zst`, and its checksum,
  `arch-dock-<version>-x86_64.pkg.tar.zst.sha256`;
- `update-manifest.json` and `update-manifest.sig`, the signed description of
  the release that the Update button reads;
- the source archive `arch-dock-0.1.1.tar.gz`, the `PKGBUILD`, `SHA256SUMS`
  (the source archive's checksum, for building the package yourself) and
  `SOURCE_CHECKPOINT.json`.

The rest of this guide describes building the package yourself from the
checksum-pinned source archive and PKGBUILD, and everything about starting,
stopping, updating, recovery and uninstalling.

## Session startup

**Direct session D-Bus activation is authoritative.** The installed service
descriptor owns `org.archdock.ArchDock` and runs the installed executable.
The native Plasma applet's service watcher can request that activation when
the applet needs its backend. Installing adds no autostart entry and enables no
systemd unit; only while there are bars does Arch Dock keep a login entry of
its own (see [Arch Dock's own bars](#arch-docks-own-bars)).

Opening **Arch Dock** from the application menu runs `arch-dock --settings`
and always shows Panel Studio: it starts Arch Dock when it is stopped, also
after **Quit Arch Dock** (a menu start clears that stop), and brings Panel
Studio forward when Arch Dock is already running or Panel Studio was closed.
Starts in the background never open Panel Studio: D-Bus activation by the
applets or the KWin window watcher, the systemd unit, and a plain `arch-dock`.
All of them use the same executable and atomic D-Bus name guard, so a repeated
start keeps the existing owner. The process remains resident when Panel Studio
closes.

To stop Arch Dock, run `arch-dock --quit` or choose **Quit Arch Dock** on the
application menu entry (right-click it in the launcher). It then stays stopped,
although installed applets and the KWin window watcher would otherwise start it
on demand, until it is started explicitly again (`arch-dock`, the menu entry,
`arch-dock --settings`, a panel's **Start** button) or you log in again.
Terminate (TERM or INT, as System Monitor and `pkill` send) and Kill (KILL)
stop it only for now: no stop is kept, and the next activation request (a
panel, a window event) starts Arch Dock again, as after a crash. While a Quit
is in force, on-demand activation is refused with
`org.freedesktop.DBus.Error.Spawn.ChildExited` and exit status 75, and the
journal says how to start Arch Dock again.

### Arch Dock's own bars

An edge bar of Arch Dock's own (one that can stand beside others on the same
screen edge) is shown by a second program, `arch-dock-bars`, not by Plasma.
Panel Studio adds every new edge panel as a bar, including a panel a preset
is tried on. A Bottom, Top or Side panel that was never a Plasma panel is
shown as a bar too; one that was switched off or removed comes back as it was.
The backend starts it while there are such bars, starts it again if it stops
unexpectedly or does not come up (at most five times within two minutes, and
again once the bars change), and stops it when the last bar goes or Arch Dock
is stopped. Only one runs in a session, owning
`org.archdock.ArchDock.Bars`; it keeps the bars' own layout in
`~/.config/arch-dock-bars-appletsrc` and never reads or changes Plasma's
layout. Its hidden application entry, `org.archdock.ArchDock.Bars.desktop`,
names the Wayland interfaces KWin grants it (window lists and live window
previews), as Plasma's own `plasmawindowed` entry does.

While there are bars, Arch Dock starts at login by itself: no Plasma widget is
there to start it, as one does for its panels in Plasma. It keeps the entry
`~/.config/autostart/org.archdock.ArchDock.Bars.autostart.desktop`, which
starts the installed program after Plasma's desktop (as **Autostart** in
System Settings lists it), and removes it when the last bar goes. A second
start finds Arch Dock running and stops. A saved profile brings its bars back
as they were saved, each with its length, place and icons.

A bar that hides (Auto-hide, Dodge windows or Hide for maximized windows)
is hidden through KWin's own auto-hide screen edge, as Plasma's panels are:
pushing the pointer against the screen edge along a hidden bar brings it
back, over any window, and it hides again once the pointer leaves it and no
popup of its is open. A dodging bar hides while any window shown on the
virtual desktop in use lies over it, Panel Studio's included. The bar Panel
Studio edits stays shown until the Studio closes or turns to another panel.
KWin feeds the pointer to its screen edges only where it supports global
shortcuts, which a desktop session always does.

## Flat looks in 3D

Turning **Platform presentation** on (Panels > 3D) keeps the design made
flat: the generated platform follows the Dock layout, with the look's
colours, opacity and tiles, and with **Platform width** at 0 (Auto) its
band is as wide as the flat look's line and as deep in proportion. Set a
width to make the band wider; choose another **Panelpaper** (Panels >
Appearance) to replace the look's own surface.

## Pedestals

The stands under the icons have their own page, **Pedestals**, in Panel
Studio. A new panel has none. Under **Icon stands**, choose a **Shape**:
None, Auto (a column in the panel's own material; on a 3D panel as tall as
Pedestals > 3D > Pedestal height, up to 2 icon sizes, on an edge panel up to
1.2), or one of Column, Plate, Disc, Ring, Saucer,
Cube, Hexagon, Octagon, Star, Cone, Pyramid, Dome, Orb, Bowl, Pillar,
Tiered, Goblet, Hourglass, Crystal and Halo. Then its **Size** and
**Thickness**, its **Float height** (the gap the icon floats above it), a
**Look** (the panel's own or any other), **Colour**, **Opacity**, **Glow**, and
an **Animation** (Bob, Spin, Pulse, Sway, Wobble, Glow or Float) with its
speed. The icon is centred over its stand and floats above its top. On a
free panel's path the stand stands on the path at its icon's place; in an
edge panel's row the two are centred in the row. **View angle** is how far
from above a level stand is seen (0 is side on). **Stand facing** turns
a 3D panel's stands. Auto, the default, keeps them level, facing you, at
the View angle, and lies them on a panel tilted far back (on an edge panel
they stay level and flatten as the panel does); Viewer keeps them
level at every tilt; On panel fixes each stand to the panel at its icon's
place, where it lies on the ring and every tilt, turn, move and rotation of
the panel carries it. No stand or icon sinks into a 3D platform or its
decoration at any tilt it is seen from above.

**Folder item stands** gives the items of an opened folder the icons' own
stand (Same), none, or a shape of their own: on a free panel's openings and
in an edge panel's or a bar's folder popup. With **Own settings** on they
take their own size, thickness, float height, view angle (on a flat panel;
on a 3D one they are seen as its icon stands are), material, texture,
colour, opacity, glow and motion; with it off they follow the icon stands.

## Panels on the desktop

Arch Dock draws its panels inside Plasma widgets. Two kinds exist:

- **Edge panels** (top, bottom, left, right) stand on an edge of the screen.
  To add one, open Arch Dock from the application menu: Panel Studio starts on
  its page for a new panel. Pick **Top edge**, **Bottom edge**, **Left edge**
  or **Right edge** and press **Add to desktop**. A panel
  whose **Visibility** is Auto-hide stays in view while Panel Studio edits
  it; after that it stays out of sight until the pointer touches its screen
  edge; Studio says so under its actions. Choose Always visible on
  **Panels > Behavior** to keep it in view.
  A Launcher or Hybrid edge panel shows the applications dropped on it from
  the application menu or a file manager, and (Hybrid, Tasks)
  the running applications; until then it is an empty box inviting drops.
  Edge panels of one content type share the same launchers. Plasma places
  an edge panel on its edge: stacked above a panel that is Always visible,
  but drawn over a panel that hides itself (Auto-hide or Dodge windows), so
  give your own panel Always visible to stack them or use a free edge. An
  edge panel held by Plasma draws the flat looks and, on a top or bottom
  edge, the horizontal skins; without a skin it can also be drawn in 3D as a
  tilted plate. A bar is always flat. Baked looks, ring and arc layouts and
  rotation belong to free panels.
- **Free panels** are desktop widgets. Open Arch Dock from the application
  menu, pick **Free panel** and press **Add to desktop**, or use the
  desktop's **Add Panel > Empty Arch Dock Panel: Free**. The "Arch Dock" entry
  in Plasma's widget list is the same widget without a panel behind it; a
  widget added from there explains where panels are created.

If Plasma loses a free panel's widget, for example with a desktop layout
change, Arch Dock puts it back by itself, with its settings at its saved
position, once for each start of Plasma. **Desktop widget** on the panel's **Panels > General** page says
whether it is on the desktop.

**Remove Panel** in a panel's right-click menu takes it off the desktop. Its
settings are kept: Panel Studio's page for a new panel lists the ten panels
removed last under **Removed panels**, and **Bring back** adds one again as it
was. Bottom, Top and Side stand last in that list.

To change a panel, right-click it and choose **Configure Arch Dock…**. Panel
Studio then edits that panel.

**Icons > Appearance** has the **Icon style** and the icons' sizes. **Size** is
the room each icon has; a free panel grows with it. **Icon size in its place**
makes the icons themselves larger or smaller while the panel stays as it is:
120 % fills the whole room. **Diameter**, **Outline thickness** and the body
and outline colours appear where the style draws them; an empty colour uses the
style's own.

Dark Orb starts without a pedestal. Turn on **Pedestal** under **Icon style
pedestal** on the **Pedestals** page to get one and to set its height and
colour. The Blue Pedestal and Red Pedestal presets turn it on.

**Icon Tiles** holds the tiles behind the icons:

- **Show tiles by default** is the panel's own choice; the choice made for a
  single icon in its Icon Properties comes first.
- **Tile appearance** is **From icon style** (that style's frame) or **Custom
  tile**, with a fill colour, opacity and border of your own. Plain Original
  has no frame until you choose a shape or a custom tile.
- **Shape** is Style default (each style's own shape), Rounded, Square,
  Squircle, Circle, Hexagon or Diamond.
- On a flat panel, **Look** gives the tile one of seventeen materials, or
  None, and **Tile thickness** gives it depth. On a 3D panel each tile is a
  glass bubble; **3D tile elevation** lifts it.
- The horizontal and vertical offsets and **Icon scale on tile** place the
  icon on its tile.
- **Reset tile options** puts the look, thickness, offsets, scale and
  elevation back; the shape, fill, border and opacity stay.

The live preview shows the draft in both 2D and 3D. Apply saves it; Cancel
restores the last saved values. The application's real glyph and interaction
area are retained.

**Panels > Appearance** has the panel's look:

- **Panelpaper** is the surface the panel wears: one of seventeen built-in
  ones, or **Imported picture**, a picture of your own. **Color** tints it and
  **Opacity** makes it see-through. **Sparkle intensity** starts at zero and
  is there for Crystal and Plasma only.
- On a free panel drawn in 3D the Panelpaper list also has **Default**, the
  surface the panel's own design gives it. **Platform colour** tints the
  platform, and **Reset material** puts the surface back.
- **Panel decorations** remake the panel's outline. **Decoration** has the
  large list; **Flat decorations** and **Platform decorations** are ready-made
  themes; **Decoration package > Import…** brings in one of your own. A
  picture chosen there becomes the panel's Imported picture. Loading a
  platform decoration turns **Platform presentation** on and remembers the
  whole flat look.

Turn **Platform presentation** off on **Panels > 3D** to get that flat look
back exactly. A platform that also has perspective artwork offers **Use true
3D** there: turned off, the panel shows the artwork and stays a platform.
**Bend**, on the same page, folds a platform drawn in 3D, its icons with it;
perspective artwork cannot fold.

In **Panels**, use the arrows beside the tab strip when all tabs do not fit.
Horizontal wheel input or Shift-wheel also pans the tabs. Ordinary vertical
wheel input scrolls the page, including over spin boxes and combo boxes,
without changing their values.

For a free panel, **General** exposes its X and Y position in desktop pixels.
Apply moves the owned widget and checks the actual geometry; a refused move
restores the widget's previous position and saved settings. **Layout** keeps
the layout angle separate from **Perspective tilt**. Tilt appears for a
compatible baked theme within that theme's declared range, or for an active
3D theme as camera pitch. Controls follow the renderer actually available.
An edge panel lays its row out along its edge, so it has no **Layout** page:
Dock layout, scale and padding belong to free panels. A baked look stands its
icons on its artwork's own track and offers no Dock layout; only a closed track
(a ring or polygon) turns.

On an edge panel, **Animations > Opening and closing** holds the resting
state, mechanism, trigger, reveal handle and delays. The default procedural
renderer supports horizontal and vertical collapse; compatible themes expose
their own supported mechanisms. With the **Open** mechanism nothing opens or
closes, so only the mechanism and resting state are shown. Select
**Collapsed** for the resting state, then use its reveal handle with the
chosen trigger to open it. After Apply, **Open panel** and **Close panel**
operate the saved collapsible panel. Cancel discards the draft. **Turn off all
animations**, at the head of **Panels > Animations**, keeps the state changes while suppressing animated transitions and continuous
rotation. A free panel stands open on the desktop and has no opening or closing
settings; one saved collapsed by an earlier version is shown open.

On a free panel with a curved layout (circle, ellipse, polygon, star,
spiral, fan, arc, semicircle or radial), hover the panel and scroll: the icons
move along the panel's own outline while the panel stays still. Scrolling up
moves them clockwise, down moves them back; one wheel notch moves every icon
one place, eased in within 120 ms, and a fast spin never queues up. On a
closed outline the icons go round; on a fan, arc, semicircle, radial or spiral
an icon that leaves one end fades out and comes back at the other, even when
every icon fits. Dragging the panel moves them too. Where the icons have
moved is temporary: it needs no Apply and is never saved.

On **Animations**, **Continuous motion** (Off, Clockwise or Counterclockwise)
keeps them moving, and **Continuous motion moves** chooses what moves:
**Items along the path** (new free panels), **Whole panel**, or **Both**. The
wheel and dragging follow the same choice. **Item travel speed** (icons per
second) and **Panel rotation speed** (degrees per second) appear for what is
moving, with **Motion runs** (always, or while the pointer is over the
panel). **Scroll sensitivity** sets how far one notch, or one icon's distance
of touchpad scrolling, moves the icons: from a quarter to four places. A panel
that rotated before this version keeps turning as a whole after the upgrade;
choose **Items along the path** to make its icons travel instead. Motion
pauses during dragging, editing and popups, and **Turn off all animations**
makes wheel steps jump and keeps continuous motion off.

On **Layout**, a fan, arc, semicircle or radial panel offers **Direction**:
Up, Down, Left or Right turns the shape so the middle of its path faces that
side. Layout angle below it still fine-tunes the angle.

An explicit activation request in the user's Plasma Wayland session is:

```bash
gdbus call --session --dest org.freedesktop.DBus \
    --object-path /org/freedesktop/DBus \
    --method org.freedesktop.DBus.StartServiceByName org.archdock.ArchDock 0
```

The native reply is `1` for activation or `2` for an existing owner. Either
route converges on the same service. A disconnected bus, unsuccessful name
registration or failed command forwarding produces an error and a failing
exit status. If D-Bus reports `Spawn.ExecFailed`, inspect the installed
descriptor's `Exec` value and verify that executable and its dependencies.

## Optional manual systemd control

The installed `/usr/lib/systemd/user/arch-dock.service` uses `Type=dbus` and
`BusName=org.archdock.ArchDock`. It has no `[Install]` section. Starting it is
an explicit alternative entry into the same executable/name guard:

```bash
systemctl --user daemon-reload
systemctl --user start arch-dock.service
```

Use the D-Bus route normally. If an owner was already started independently,
systemd cannot adopt that process as its main process. D-Bus activation and
the executable guard still prevent a second backend; use systemd control
when it is the initial launcher. Stopping the unit sends TERM, which stops
Arch Dock for now: a panel or a window event starts it again on demand. Use
Quit to keep it stopped; starting the unit starts it again.
Installation never starts or enables this unit.

## Configuration recovery

The recovery commands take Arch Dock's D-Bus name, so they refuse to run while
Arch Dock does: choose **Quit Arch Dock** on the application menu entry first,
run the command, then open Arch Dock from the application menu again. They use
Qt Core and do not require a display:

```bash
arch-dock --backup-config
arch-dock --list-config-backups
arch-dock --restore-config-backup BACKUP_ID
```

Capture prints an ID; listing prints valid IDs in creation order. Restore
validates the whole snapshot and saves the current configuration before any
replacement. A failed write rolls back; an interrupted restore leaves a
private journal that is recovered before normal startup. An unresolved profile
apply journal must be recovered through Profiles before configuration recovery.
Never remove a recovery journal to force a restore.

When the saved panels cannot be read or saved at a start, no panel shows its
icons. Panel Studio then says why and what to do, and Arch Dock's log has a
line "Panel registry load blocked:" with the reason. The settings are left as
they are.

Version-1 snapshots live in `AppDataLocation/config-backups` (normally
`~/.local/share/Arch Dock/Arch Dock/config-backups`). They include registry
settings, user profiles and managed assets, user panel/icon presets and defaults,
managed theme sources, and profile shortcuts. Installed immutable built-ins,
generated render caches, hidden temporary data and files that are not Arch Dock
data, such as scripts and programs, are excluded; a data file marked executable
is saved without that mark. Symbolic links are refused. Copies are bounded to 512 MiB and 4096 files,
owner-only, and verified with SHA256 before publishing the manifest. External
source artwork is preserved in place during legacy migration; migration writes
its managed copy only after a pre-migration snapshot succeeds.

The `backup/retentionCount` QSettings key defaults to 5 and is clamped to 1–20.
Cleanup preserves the newest valid snapshots and any copies pinned by pending
restore recovery. Invalid/incomplete snapshot directories are removed by the
same cleanup. Restore is data-only and does not restore native Plasma host
ownership; the existing profile transaction owns host rollback. Package removal
continues to preserve all user configuration and backups.

Automatic snapshots precede destructive registry migration, unmarked user-preset
store adoption, actual legacy-profile rewrites, and every profile apply. Loading
a profile remains read-only. Future schema versions remain untouched and
rejected; use a compatible application version or an explicitly selected older
backup for downgrade recovery.

## Build and disposable installation

For a local production build, use a fresh directory and one compile job:

```bash
cmake -S . -B build-local -DCMAKE_INSTALL_PREFIX=/usr \
    -DARCHDOCK_ENABLE_QUICK3D=AUTO -DBUILD_TESTING=OFF
cmake --build build-local --parallel 1
DESTDIR="$PWD/build-local/stage" cmake --install build-local
```

`DESTDIR` stages a logical `/usr` installation. Its metadata must keep
`/usr/bin/arch-dock`, without the staging directory. For a different logical
prefix, `cmake --install build-local --prefix /absolute/prefix` generates
metadata using that prefix. The binary destination follows
`CMAKE_INSTALL_BINDIR`. A staged prefix needs its own private session's data
and QML search paths; the runtime test below supplies them. Copying a staged
tree to an unrelated prefix does not rewrite its startup metadata.

Qt Quick 3D is optional. `AUTO` includes support when the build module is
available; `OFF` excludes it; `ON` requires it. A build that includes 3D still
checks runtime capability and falls back safely when the module is missing.

3D icons made into objects (Icons > 3D, Icon relief Modelled) need the icon
helper, `arch-dock-icon-object`, which is built when ONNX Runtime is found
(Arch's `onnxruntime-cpu`; `-DARCHDOCK_ONNXRUNTIME_ROOT=` names one unpacked
elsewhere), and its two models, `triposr-network.onnx` and
`triposr-field.onnx` (0.84 GB together), in `arch-dock/models` in a data
folder: for one user `~/.local/share/arch-dock/models`, or the folder
`ARCHDOCK_ICON_OBJECT_MODELS` names. `tools/icon-objects/export-triposr.py`
makes them from TripoSR's published weights (MIT licence). Without the helper
or the models, 3D icons keep their pictures' own reliefs. The objects made are
kept in `~/.cache/arch-dock/icon-objects`, one for each picture.

## Arch package

For a developer package, export the approved current source into a new
directory, then use native makepkg:

```bash
python tools/prepare-arch-source.py build-codex-arch-package
cd build-codex-arch-package
makepkg --verifysource
makepkg --cleanbuild --noconfirm
```

The exporter records the Git HEAD and every included file's bytes and mode
in `SOURCE_CHECKPOINT.json`. It includes approved working-tree changes and
produces a normalized source archive plus a PKGBUILD pinned to its SHA256;
tracked modes use Git's `100644`/`100755` intent as `0644`/`0755`. Developer-only
untracked files use `0755` when executable and `0644` otherwise. Arbitrary
read/write permission bits do not affect export. It does not create a commit.
Build output, the outer recipe and the operational
`CURRENT_STATE.md`/`RELEASE_CHECKLIST.md` and
`POST_TASK_0045_CORRECTIVE_REPORT.md` records are excluded from the archive
to avoid circular hashes. The recipe never uses `SKIP`. The checkout recipe's
checksum identifies the verified task checkpoint; export again after source
changes instead of mixing that checksum with a different archive.

### Tagged release source

Official release assets must come from the exact finalized annotated tag,
using a clean checkout with no untracked source inputs. A later commit with
similar source bytes cannot substitute for the recorded checkpoint HEAD or
epoch. Keep the published `v0.1.0` tag fixed at
`c3b3a0b7771b313c45f843f49a503b45b0d1ada0` and its six current assets unchanged.
The current correction candidate is recorded in [CURRENT_STATE.md](CURRENT_STATE.md);
it does not create or replace a
published release tag. Before tagging, local gates may use an annotated verification
tag only in a disposable repository at the exact finalized candidate commit.

After the intended release tag has been separately authorized and created,
set `release_head` to the independently verified full candidate commit recorded
in its receipt. From the tooling checkout, use new external directories:

```bash
: "${release_head:?set the independently verified full candidate commit first}"
release_tag=v0.1.1
release_checkout="../arch-dock-v0.1.1-source"
release_export="../arch-dock-v0.1.1-export"
git worktree add --detach "$release_checkout" "$release_head"
python "$release_checkout/tools/prepare-arch-source.py" "$release_export"
python tools/verify-tagged-arch-source.py "$release_export" \
    --source-root "$release_checkout" --tag "$release_tag" \
    --expected-head "$release_head"
```

The release verifier must pass before the output is eligible for publication.
It checks clean source, exact HEAD/tag target, checkpoint identity/epoch in
both receipts, source inventory bytes/canonical modes, normalized ownership,
tar/gzip timestamps and digest pins. It independently regenerates the exporter
outputs and requires exact bytes for the archive, external checkpoint, generated
PKGBUILD and SHA256SUMS. Candidate recipes are never executed by verification.
Repeat the clean export into another new directory and require all four outputs
to be byte-identical. Complete extraction/inventory and fresh
package/install verification before publication; run the verifier again against
the final asset directory. Publication needs its own explicit owner authorization.

The existing `v0.1.0` release is a historical prerelease candidate; its initial
precommit-source discrepancy and later corrected publication are recorded in
[CURRENT_STATE.md](CURRENT_STATE.md). Build the tag-matched generated recipe:

```bash
cd "$release_export"
makepkg --verifysource
makepkg --cleanbuild --noconfirm
```

After retaining the verified artifacts, remove the owned checkout with
`git worktree remove "$release_checkout"` from the tooling checkout and remove
only the positively identified temporary export/build directories. Main's
later public-documentation corrections do not rewrite the fixed tag's
historical source documents.

The root `SOURCE_CHECKPOINT.json` archive path is reserved for generated
metadata. A tracked or nonignored untracked source file at that path is refused
before archive publication; move or explicitly resolve the input collision
before retrying. The exporter never silently discards that file. Ordinary
nested files with the same name and legitimate compressed fixtures remain
supported. Source symbolic links, including dangling links, are refused.

The recipe uses one compile job, disables LTO/debug splitting, and installs
under `/usr`. Required dependencies cover Qt Quick/Wayland, SVG, KDE service
and KIO integration, global shortcuts, Plasma and KWin; Arch Dock's own bars
also need libplasma 6.8 with KPackage and KConfig, and layer-shell-qt 6.8 for
their windows. Qt Quick 3D is an
explicit build dependency so the package includes its optional renderer. It
is an **optional runtime dependency**: the executable does not link against
Qt Quick 3D, and ordinary rendering works when the QML module is absent.
KPipeWire is optional for live window thumbnails. ONNX Runtime
(`onnxruntime-cpu`) is a build dependency so the package includes the icon
helper, and an optional runtime dependency: without it, or without the
helper's models, 3D icons keep their pictures' own reliefs. Install the
recipe's declared build dependencies before running makepkg; it does not
install them.

**Qt versions.** The package needs at least the Qt version it was built with
(its major and minor number, taken from the build), so pacman refuses it on a
system that is behind. Arch Dock's own QML is kept as Qt's bytecode, and none
of its programs or libraries uses Qt's internal parts, so a later Qt does not
stop it from starting. One exception remains: Arch Dock's bars hide through
one internal Qt window part, which they look up while they run. After a Qt
update that changes Qt's middle number (6.12 to 6.13), pacman prints one Arch
Dock line and the log says which Qt Arch Dock was built with; if that window
part is gone, the bars stay shown instead of hiding, and Panel Studio says so.
Ask for a rebuilt Arch Dock; once it is published, Panel Studio > Updates
installs it.

After reviewing the resulting package, install it from the build folder with
the same line as an update (see [Upgrade](#upgrade)); `<version>` is the
version makepkg built:

```bash
sudo pacman -U ./arch-dock-<version>-x86_64.pkg.tar.zst && { pkill -u "$USER" -x arch-dock-bars; pkill -u "$USER" -x arch-dock; systemctl --user restart plasma-plasmashell.service; }
```

Installation places the executable, direct D-Bus descriptor, manual systemd
unit, desktop entry, Plasma packages/layout templates, KWin watcher, shared
QML module, themes, icon styles, animation profiles and both 15-entry built-in
preset catalogs together. It neither starts nor enables a service. Launch
Arch Dock through the desktop entry, `arch-dock`, or the documented D-Bus
request. Removal deletes package-owned files and preserves user configuration
and user presets. It does not remove panel records from the user's Plasma
configuration, nor the login entry Arch Dock keeps while it has bars
(`~/.config/autostart/org.archdock.ArchDock.Bars.autostart.desktop`), which
then starts nothing and can be deleted.

Installing starts nothing by itself. The package has one pacman hook: after
pacman changes Qt, Plasma or Arch Dock, it checks that Arch Dock still fits
them and prints at most one line, changing nothing:

- "Arch Dock was built for Qt 6.12 and this system now has Qt 6.13. It keeps
  working, but its bars may stay shown instead of hiding. Ask for a rebuilt
  Arch Dock; once it is published, Panel Studio > Updates installs it."
- "Arch Dock's bars cannot start with this Plasma (libPlasma.so.9 is
  missing). Ask for a rebuilt Arch Dock; once it is published, Panel Studio >
  Updates installs it."
- "Arch Dock cannot start with this system (libKF6Notifications.so.6 is
  missing). Ask for a rebuilt Arch Dock and install it by hand, as the
  releases page says." Its Update button cannot run then.
- "Arch Dock's Update button cannot install with this system
  (libarchive.so.13 is missing). Ask for a rebuilt Arch Dock and install it
  by hand, as the releases page says."
- "Part of Arch Dock cannot start with this system (libQt6Quick3D.so.6 is
  missing). Ask for a rebuilt Arch Dock; once it is published, Panel Studio >
  Updates installs it."

Its one polkit action, `org.archdock.ArchDock.install-update`, is used only by
the Update button. There is no hook that restarts Arch Dock in every account
after an install: it would drop another account's Panel Studio changes that
were not applied yet.

## Upgrade

### The Update button (0.1.1-55 and newer)

Panel Studio > **Updates** shows the version you are using. With **Look for
updates by itself** on (the default), Arch Dock asks GitHub once a day whether
a newer version is out (while GitHub cannot be reached, or the release cannot
be checked on this PC, it tries again every hour), and when it is switched on
or this page is opened with an answer from an hour ago or more. **Check for
Updates** asks at any time, right after an update too. It sends nothing about
you or your panels and installs nothing by itself. When one is out, a quiet
notice says so, and the page shows what it fixes.

**Update Now** then does this, in order:

1. It asks GitHub again, so a release withdrawn in the meantime is never
   installed.
2. It downloads the package and checks it against the signed description of
   the release.
3. It saves a copy of your settings, one per new version (see
   [Configuration recovery](#configuration-recovery)).
4. The system's password window opens once: type the password sudo asks for.
5. It installs the update. This goes on even if you close Panel Studio.
6. It restarts Arch Dock, its bars and Plasma's panels: they blink and Panel
   Studio closes for a moment, then opens again with "Arch Dock <version> is
   installed and running."

Until the password is accepted, **Stop** ends the update and nothing is
installed. Panel Studio asks you to apply or discard changes you have not
applied before it updates, and an update waits until a preview or a profile
apply has finished. The restart also waits for changes in Icon Properties that
are not applied; when they stay open for half a minute, the page asks you to
finish them and press **Restart Arch Dock**.

**Signed updates.** Every update is signed with the Arch Dock project's key,
and the key Arch Dock trusts is built into it. Arch Dock's installer checks the
signature itself, as root, before anything else, so the password window only
ever installs an Arch Dock update signed with that key. A release that is not
signed with it is not offered at all.

**The password.** A wrong password can be typed again in the same window.
After three wrong tries your password is locked for 10 minutes, also for sudo
and the lock screen. Switching to another account while the window waits ends
it too; nothing is installed then.

**Other accounts** on the same PC keep running the old version until they
restart it: their Updates page and a notice say a restart is needed, and
**Restart Arch Dock** (no password) or logging out and in finishes it.

**Versions.** The Updates page shows the version that runs;
`pacman -Q arch-dock` shows the one installed.

**Network use.** Only looks on GitHub, each up to three small requests (the
newest release, then its signed description and the signature): the daily
one, which the switch turns off, and one each time you press **Check for
Updates** or **Try Again**. Arch Dock also looks when you turn that switch on
and, while it is on, when you open the Updates page and nothing is known yet
since it started, the last answer is an hour old or more, or the page has
already told you that an update was made. After **Update Now**, one more look
and the download.

Do not use `arch-dock --quit` to restart Arch Dock after an update: it keeps
Arch Dock stopped for the rest of the login, until it is started from the
application menu.

If the Profiles page then says "Profile recovery is required", an earlier
Apply was interrupted: press Recover Interrupted Apply, which removes the
panels that apply created and restores the arrangement from before it. A
profile saved before 0.1.1-19 may hold free panels that are long gone from
the desktop; with the panels you want on the desktop, press Save Current to
Profile once, and the profile holds those panels only. Destructive schema
migration saves a validated configuration snapshot first; future schemas
remain untouched.

Package upgrade preserves user configuration, presets, profiles and backups.
The package gate checks native version readback and payload bytes/modes, then
uses the existing migration/restore fixture with the upgraded `/usr/bin/arch-dock`.

### From 0.1.1-54 or older, or from a file you built

Download the new package file. Close Panel Studio (changes you have not
applied there are dropped), cancel an active audition, then run this one line
in Konsole (bash or zsh) in the folder where you saved the file:

```bash
sudo pacman -U ./arch-dock-<version>-x86_64.pkg.tar.zst && { pkill -u "$USER" -x arch-dock-bars; pkill -u "$USER" -x arch-dock; systemctl --user restart plasma-plasmashell.service; }
```

The part after `&&` runs only if pacman installed the file. It stops Arch
Dock's bars, then Arch Dock itself, then restarts Plasma's panels, which bring
the new Arch Dock back. After an update from 0.1.1-54 or older, open Arch Dock
from the application menu once. Instead of the part after `&&` you can also
log out and in. In a second account, log out and in.

### What the Update button's messages mean

Looking for an update:

- "Could not reach GitHub. Check that this PC is online, then try again."
- "GitHub is not answering right now. Try again later."
- "GitHub asked Arch Dock to wait. Try again after 15:20." GitHub limits how
  often a PC may ask; the time is when it allows the next look.
- "Arch Dock can no longer check for updates this way. Look on the releases
  page for a newer Arch Dock." Install the newest release by hand, as in
  [From 0.1.1-54 or older](#from-0111-54-or-older-or-from-a-file-you-built).
- "The newest release on GitHub is not complete, so nothing can be installed
  from it. Try again later."
- "The newest release on GitHub is not signed with the Arch Dock key, so it is
  not offered." Never install such a release by hand either.
- "Arch Dock 0.1.1-60 has to be installed by hand once. The releases page says
  how." Install it as in
  [From 0.1.1-54 or older](#from-0111-54-or-older-or-from-a-file-you-built).
- "Arch Dock 0.1.1-56 needs newer system parts (qt6-base 6.13 or newer).
  Update your system first, then press Check for Updates again." Run
  `sudo pacman -Syu`.
- "Arch Dock 0.1.1-56 needs qt6-foo, which is not installed. Install it first,
  then press Check for Updates again." **Copy Install Line** copies
  `sudo pacman -Syu --needed qt6-foo`, which updates the system and installs
  the part together. Installing one part alone from refreshed package lists,
  without updating the rest, is a partial upgrade, which Arch does not
  support.

Updating:

- "The download stopped before it finished. Try again."
- "The downloaded file is not the one the signed update describes, so nothing
  was installed. Try again later."
- "There is not enough free disk space for the update." Free some space, then
  try again.
- "Arch Dock could not save a copy of your settings first, so nothing was
  installed. Check that your home folder has free space, then try again. If it
  has enough, install the update by hand from the releases page." With enough
  free space, install the package by hand as in
  [From 0.1.1-54 or older](#from-0111-54-or-older-or-from-a-file-you-built).
  0.1.1-56 also stops here when imported artwork is marked executable, as
  files from exFAT and NTFS drives are. Later versions stop when the settings
  file, a data folder or a folder above them is a symbolic link, or when there
  is more to copy than 512 MiB or 4096 files; **Copy Details** names the reason.
- "Another program is installing software right now. When it has finished,
  press Try Again, then Update Now."
- "An earlier software install was cut off and left its lock behind, so
  nothing was installed. It also blocks your own system updates. Copy Details
  has the steps that clear it." See [Leftover install lock](#leftover-install-lock).
- "Nothing was installed: the password was not accepted. After three wrong
  tries your password is locked for 10 minutes (also for sudo and the lock
  screen). This also happens if you switch to another account during the
  update."
- "The password window could not open, so nothing was installed. Log out and
  in, then try again."
- "The update file did not pass Arch Dock's checks, so nothing was installed.
  Try again later."
- "This update is not signed with the Arch Dock key, so nothing was
  installed."
- "Arch Dock 0.1.1-56 or newer is already installed. Nothing was changed."
- "The update could not be installed. Nothing was changed." **Copy Details**
  says what went wrong.
- "The install finished, but Arch Dock 0.1.1-57 is installed now, not
  0.1.1-56. Press Check for Updates."

Restarting:

- "Arch Dock 0.1.1-56 is installed, but this account still runs 0.1.1-55."
  Arch Dock was installed again, usually as a newer version, here or from
  another account, and this account still runs the version from before.
  Press **Restart Arch Dock** (no password), or log out and in.
- "Arch Dock 0.1.1-56 was installed, but Arch Dock and Plasma's panels were
  not restarted afterwards." The install finished, but Arch Dock ended
  before its restart; a notice says the same. Press **Restart Arch Dock**,
  or log out and in.
- "Arch Dock 0.1.1-56 is installed, but the restart did not start. Press
  Restart Arch Dock, or log out and in."
- "Arch Dock 0.1.1-56 is installed. Log out and in to finish the update."
- "Arch Dock 0.1.1-56 is installed, but it did not start again. Open Arch Dock
  from the application menu. If it still does not start, log out and in."
- "Plasma's panels did not come back after the Arch Dock update. Log out and
  in." See [If Arch Dock does not come back](#if-arch-dock-does-not-come-back).

Waiting for something else:

- "Finish or cancel the preview on the desktop first."
- "A profile is being applied. Update when it has finished."
- "An earlier profile change was interrupted. Open Profiles in Panel Studio
  and press Recover Interrupted Apply first."
- "Arch Dock 0.1.1-56 is installed. Finish the preview, the profile, the
  panel change or the icon change first, then press Restart Arch Dock." The
  icon change is one in Icon Properties that is not applied yet.
- "Arch Dock is being updated. Try again when it has finished." Settings
  cannot be changed during an update. A panel says the same when an icon is
  dropped, moved or removed there, or a folder's view changed.
- "Arch Dock is installing its update. Quit again when it has finished."
  Quit Arch Dock was chosen while the update installs; a notice says so,
  and Arch Dock quits when asked again after the update.
- "Arch Dock is restarting to finish its update. Quit again once it is
  back." The same, while Arch Dock and Plasma's panels restart after an
  update.
- "Arch Dock is still finishing its update. Quit again in half a minute."
  Quit Arch Dock was chosen after Plasma's panels did not come back: Arch
  Dock is back, but the update's last step still waits up to half a minute
  to send its notice. While Plasma is gone nothing shows notices, so this
  line is seen mostly where `arch-dock --quit` was typed.
- "Arch Dock could not check the release on this PC. Check that your home
  folder has free space and that no system update is running, then try again."
  Arch Dock writes the release's signature check into your home folder and runs
  openssl on it, and one of the two failed; it says nothing against the
  release. Copy Details says which. Arch Dock looks again within the hour.

The bars:

- "Arch Dock's bars cannot hide with this Qt version, so they stay shown. Ask
  for a rebuilt Arch Dock; once it is published, Panel Studio > Updates
  installs it."

### Leftover install lock

An earlier software install was cut off (for example by a power cut) and left
pacman's lock file behind. Until it is removed, no software can be installed,
not even with `sudo pacman -Syu`.

1. First make sure nothing is installing software: close Discover and any
   Konsole window that is installing.
2. Paste this line into Konsole and type your password:
   `sudo rm /var/lib/pacman/db.lck`
3. Run your usual system update (`sudo pacman -Syu`), then press
   **Try Again** in Panel Studio > Updates, and **Update Now**.

### If Arch Dock does not come back

Open Arch Dock from the application menu. If it still does not start, log out
and in.

To go back to the version before:

1. Download that release's package file from
   https://github.com/aivars11232/Arch-Dock/releases. Your PC keeps no copy of
   it: a package installed from a file is not kept in pacman's package store.
2. In the folder where you saved it, run:

   ```bash
   sudo pacman -U ./arch-dock-<previous version>-x86_64.pkg.tar.zst && { pkill -u "$USER" -x arch-dock-bars; pkill -u "$USER" -x arch-dock; systemctl --user restart plasma-plasmashell.service; }
   ```

   pacman then says it is downgrading; that is expected.

The Update button never goes back to an older version by itself.

## Uninstall

1. Cancel or revert any active desktop audition.
2. Remove managed native/free panels through Arch Dock's ownership-checked
   removal actions while the service and applets are still installed.
3. Stop the backend, then remove the package:

```bash
sudo pacman -R arch-dock
```

Package removal preserves user configuration, user presets, profiles and
backups. It does not rewrite personal Plasma configuration or remove unrelated
panels/widgets. Removing managed panels before the package prevents a retained
Plasma record from referring to an uninstalled Arch Dock applet. Reinstallation
can reuse the preserved user data. Removal restarts and enables nothing.

Original Arch Dock work is GPL-3.0-or-later unless separately declared. The
package records GPL-3.0-or-later plus MIT for its preserved MIT components.
The complete GPL text is installed as `/usr/share/licenses/arch-dock/LICENSE`;
the component/resource matrix and MIT notice ship in
`/usr/share/licenses/arch-dock/LICENSING.md`, beside the notices of the code and
the photographs by others that Arch Dock carries. Unknown-rights references remain
NOASSERTION/non-installable and outside relicensing. See
[packaging/LICENSING.md](../packaging/LICENSING.md) for each declaration's scope.

## Private verification

With the project's test dependencies available, use a fresh test build and a
short disk-backed temporary root. The native fixtures use PySide6 plus the
system GI/GTK bindings; this checkpoint uses PySide6 `6.11.2`. Keep that
dependency environment local to the verification task:

```bash
task_build="$PWD/build-codex-verification"
task_python="$PWD/build-codex-verification-python"
task_tmp="$(mktemp -d /var/tmp/ad.XXXXXX)"
uv venv --system-site-packages --python /usr/bin/python "$task_python"
uv pip install --no-cache --python "$task_python/bin/python" PySide6==6.11.2
export PATH="$task_python/bin:$PATH"
export TMPDIR="$task_tmp"
cmake -S . -B "$task_build" -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBDIR=lib \
    -DCMAKE_AUTOGEN_PARALLEL=1 -DARCHDOCK_ENABLE_QUICK3D=ON \
    -DARCHDOCK_TEST_TMPDIR="$task_tmp"
cmake --build "$task_build" --parallel 1
ctest --test-dir "$task_build" --parallel 1 --stop-on-failure \
    --output-on-failure --no-tests=error -R '^session-startup-'
```

The runtime check uses a disposable D-Bus session, virtual KWin Wayland and
private PlasmaShell configuration. Bubblewrap hides the source checkout,
leaving the installed resources and copied test helpers visible. The check
requires `bwrap`, `gdbus`, the existing lifecycle harness dependencies and
Python with PySide6; these are test dependencies. It verifies the installed
owner, single activation, repeated launch/settings forwarding and unrelated
native/free sentinels, then removes its private session and installation.
Run the complete available CTest suite serially before packaging. Enumerate
the configured tests with `ctest --test-dir "$task_build" -N`, use small
`-I first,last` batches, and run each private/heavy runtime check alone. Reconcile
all configured names with the final results so no test is skipped. The source
checkout's [current state](CURRENT_STATE.md) and [release checklist](RELEASE_CHECKLIST.md)
record acceptance evidence.

After building the package, test it without installing into the host system.
`candidate` is the package makepkg built, `previous` the previous release's
package file:

```bash
candidate="$PWD/build-codex-arch-package/arch-dock-<version>-x86_64.pkg.tar.zst"
previous=/absolute/path/to/arch-dock-<previous version>-x86_64.pkg.tar.zst
mkdir -p "$PWD/build-codex-package-evidence"
ARCHDOCK_BUILD_DIR="$task_build" \
ARCHDOCK_PACKAGE_INSTALL_MANIFEST="$PWD/build-codex-arch-package/src/build/install_manifest.txt" \
ARCHDOCK_PACKAGE_EVIDENCE_DIR="$PWD/build-codex-package-evidence" \
TMPDIR="$task_tmp" \
bash tests/run-arch-package-smoke.sh "$candidate" "$previous"
```

The second package argument is optional for install/uninstall verification;
release upgrade evidence requires it and a strictly older package version.
The smoke also runs `tests/check-package-release.sh`, which says whether the
package may be published as an update: a release build that trusts exactly the
key `data/update-keys.txt` lists, with the Update button's parts in place. A
package from a development or test build fails it, as it should.
Create the evidence and temporary directories first. The test also requires
native pacman/bsdtar, desktop-file validation and systemd metadata validation.
It copies the host's native dependency records into its disposable root and
uses pacman there with dependency checks enabled. If Arch Dock is already
installed on the host, native database-only removal clears its cloned record
before the fresh-install check; host files and records are untouched. Read-only
Bubblewrap overlays provide host KDE dependencies and package-owned `/usr` resources while hiding
the checkout. Existing preset tests validate references and render all 30 cards;
the private Wayland session activates the installed executable. Both checks
also run with Qt Quick 3D hidden. An additional private Wayland matrix uses
the installed executable, applet, shared modules and theme assets to check real
URI drops, internal reorder, custom folder glyphs, 2D/3D visibility and page
wheel input. Copied test probes and runtime UI fixtures are explicit test
inputs; the original source checkout and build are hidden. Native removal is
followed by byte checks of user configuration and an audit that every package file is gone. With the
previous package supplied, the same native namespace installs it, upgrades to
the candidate, audits obsolete/new payload files and configuration preservation,
executes installed migration/recovery and startup, then uninstalls again.
The test removes its root and private sessions on exit. Remove only the
verification-owned build, Python and temporary roots after preserving its
deliberate evidence. This verifies the package
against the installed Arch/KDE dependency versions, rather than claiming
an independent distribution-image or physical GPU acceptance test.

## Folder contents

Click a dock folder icon to open it: its children unfold from that icon on a
transparent surface and fold back into it when the folder closes. An ordinary
click opens the selected child. Escape, clicking beside the contents and
clicking elsewhere close the folder; the arrow keys move the selection the way
they point and Enter opens it.

On a free panel, **Panel Studio > Panels > Behavior > Folder layout** chooses
the shape the folder opens in, outside the dock and along the way the folder
faces out of it:

- **Along the dock** (curved free panels): the children stand on the dock's own
  curve beside the folder. Where the screen has no room for that curve, the
  folder opens as a fan.
- **Fan**: a slice-shaped small panel, drawn in the panel's look, its point at
  the folder and the children on its arc. **Fan opening** (40 to 160 degrees,
  90 by default) sets how wide it opens.
- **Grid**: rows of children in a popup beside the folder.
- **Ring**: a second circle beside the folder with the children on it. **Ring
  size** is **Small** (just big enough for the children) or **Same as panel**
  (the dock's own radius, offered on panels that have one).
- **Möbius Strip** (free panels): the children on a band shaped like an ∞
  beside the folder.

A free panel saved with **Arc**, which is no longer in the list, opens its
folders as an arc as before.

Fan opening and Ring size appear only while their layout is chosen, and
Along the dock reach while Along the dock is. On an edge panel or a bar Fan
opening appears whenever its folders open as a fan (Fan, and a saved Arc or
Along the dock); Ring size and Along the dock reach are free panels' own. Scrolling over the contents moves them along their path: one wheel
notch, or one child's distance of touchpad scrolling, moves them one place,
and a child that leaves one end comes back at the other; on a ring they go
round. In Grid one notch moves one row. On a free panel with a curved layout,
**Scroll sensitivity** on Animations scales this as it scales the panel's own
icons. Where the screen leaves no room in the outward direction, a fan, an
arc or a small ring first holds fewer children at once, then a shape
turns towards the side that has room.

A ring folder on a free panel opens beside the dock on the side with more
of the screen, from the dock's rim there, and is lowered or raised to stay
on the screen.
An edge panel's or a bar's folders open in a popup beside the folder: its
Fan opens Fan opening wide, centred on the way out of the panel and clear of
the panel's icons; its Ring is the free panel's small ring (six named
children at once, a second circle round the first without names). Both move
one child per notch, from the first child to the last; a Grid scrolls one
row per notch. In a popup you can also hold the left mouse button and drag
the contents, and releasing that drag opens nothing.

**Folder easing** chooses how a folder opens and closes, over **Folder
animation duration**: outCubic glides out and settles, outBack goes a little
past its place and comes back, outElastic snaps out and wobbles, and spring
starts softly and swings past its place once before it settles. Closing plays
the same motion backwards. With **Turn off all animations** folders open and
close at once.

**Always show folder item names** controls the labels beneath the children;
turned off, a child's name appears as a tooltip. **Expand folders on click**
turned off makes a click open the folder itself; the icon's menu still offers
**Show contents…**. Apply saves these for that panel; Cancel keeps the previous
values. An opened folder shows at most 48 items, the first ones in the order
chosen under **Icons > Sort By**, and says so when there are more.
