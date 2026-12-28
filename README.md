# Arch Dock

<p align="center">
  <img src="data/icons/hicolor/256x256.png" alt="Arch Dock logo" width="160">
</p>

Arch Dock is a dock and panel system for **Arch Linux with KDE Plasma 6 on
Wayland**. It gives you panels of three kinds, all designed in one place
(Panel Studio) and drawn by one renderer:

- **Bars** on a screen edge, Arch Dock's own windows that stand side by side
  on the same edge and hold Plasma's widgets (clock, launcher, system tray,
  spacers…) next to the dock's icons.
- **Edge panels** held by Plasma, where you want Plasma to own the panel.
- **Free panels** anywhere on the desktop: rings, arcs, circles, grids, a
  Möbius strip; turned and scaled as you like, flat or in real 3D.

Version **0.1.1** (release 60). Original Arch Dock work is licensed
**GPL-3.0-or-later** ([LICENSE](LICENSE)); the few MIT components keep MIT.

## Install

0.1.1-56 is the first published release with the Update button; earlier
releases are not recommended.

On Arch Linux with KDE Plasma 6:

1. Download the package file, `arch-dock-<version>-x86_64.pkg.tar.zst`, from
   the newest release on the
   [releases page](https://github.com/aivars11232/Arch-Dock/releases).
2. Update your system first: `sudo pacman -Syu`
3. In the folder where you saved the file, install it; pacman fetches what it
   needs from the Arch repositories:

   ```bash
   sudo pacman -U ./arch-dock-<version>-x86_64.pkg.tar.zst
   ```

4. Open **Arch Dock** from the application menu: Panel Studio appears, and a
   panel is a few clicks away.

Install from the downloaded file, not with `pacman -U` and a web address:
pacman wants a signature for a file it downloads itself, and the releases
carry none for pacman. (The Update button checks a signature of its own.)

From 0.1.1-55 on, updates come from Panel Studio > **Updates**: one button,
your password once, and Arch Dock restarts by itself. From 0.1.1-54 or older,
install the new file once with the update line in
[the installation guide](docs/INSTALL.md#upgrade), or install it and log out
and in.

Building the package yourself, starting and stopping, recovery and
uninstalling are in [the installation guide](docs/INSTALL.md).

## What it does

**Looks.** Eighteen looks for a panel (glass, crystal, neon, aurora,
metallic, organic, river, magma, picture…), with more than 200 real texture pictures
for the material looks (CC0 photographs of real materials, not drawn noise), glow with its own reach
and intensity, your own picture as "panelpaper", and relief. **160 panel
decorations** in families such as gems, stone, precious metals, nature,
magic, alien, sci-fi, starships and energy, every one recolourable (main
and light colours, palettes, picture hue and strength, metal). Sixteen
built-in themes, 15 panel presets and 15 icon presets; your own presets and
profiles save whole arrangements.

**3D.** Panels drawn as real 3D (Qt Quick 3D) with free turning and
scaling, materials and bending; the dock's icons made into real 3D objects
from their own pictures by TripoSR, an open-source model (MIT licence), or
pressed into rounded reliefs, with their own lighting; glass bubble tiles;
stands and pedestals; holograms, their projector light rising from the
middle of the panel and turned away from the screen's edge; icons mirrored
in water on the river look. Icons always face you.

**Icons.** Six icon styles, six shapes, tiles with seventeen textures,
per-icon properties (your own picture, chosen in KDE's file window, and
label), running and attention markers, badges and progress, window
previews, and folder icons whose contents open as a fan, ring, grid or
Möbius strip, or along the dock, sorted and sized as you choose (Icons in
the folder's menu), with previews.

**Bars.** Enter Edit Mode from a bar's right-click menu: Panel Studio
opens for that bar and every widget shows its remove and settings buttons.
Drag widgets, icons and whole groups of icons anywhere along the bar, a
widget or a spacer between two icons too; a **+** beside the bar adds a
Spacer, a Margins Separator or any Plasma widget. The tray's symbols go into
the order you drag them into, and a bell shows the notifications Plasma
shows. A bar fits its content or takes the length you set; thicker bars grow
their icons. Plasma's launchers on a bar (Application Launcher, Application
Menu, Application Dashboard, your own picture on them too) are drawn as the
dock's icons, with its tiles, 3D icons and holograms. On a bar that wears a
decoration or a frame, the application menu and the power button are parts
of that look instead (a wand makes them when its light is clicked);
right-click one for its icon, colours, order and movements. Everywhere on a
bar the power button is one button: click it and Lock, Sleep and the others
come out into the screen like a drawer.

**Panel Studio.** One window per panel: General, Size, Appearance,
Behavior, Segments, Presets, Animations, Hologram, Widgets and 3D pages for
the panel; Icons, Icon Tiles and Pedestals; Profiles; and seven UI themes
for the Studio itself. Changes show on the desktop at once; Apply or OK
keeps them, Cancel drops them.

## Everyday use

- **Panels:** right-click an Arch Dock panel for **Configure Arch Dock…**,
  **Enter Edit Mode** (bars) and **Remove Panel**. New panels come from the
  desktop's **Add Panel** menu (an empty one for each edge, and a free one) or
  from Panel Studio opened on its own, which starts on its new-panel page.
- **Icons:** drag an icon along its panel to a new place, in edit mode or
  not; a click still opens the application. Right-click for its menu.
- **Widgets on bars:** drag them anywhere along the bar; in edit mode use
  the ✕ and ⚙ beside each one, and the **+** outside the bar to add more.
- **Stopping:** right-click the Arch Dock entry in the application menu and
  choose **Quit Arch Dock**, or run `arch-dock --quit`. It stays stopped
  until you start it again (the menu entry, or **Start** on a panel) or log
  in again. Ending it in System Monitor stops it only for now: it comes back
  when a panel needs it.

## Requirements

Arch Linux, KDE Plasma 6.8 or newer, Wayland, Qt 6 at the version the
package was built with or newer, KDE Frameworks 6 or newer. True 3D needs Qt Quick 3D and a working GPU driver; without
them panels fall back to flat drawing. Icons made into 3D objects need
ONNX Runtime (`onnxruntime-cpu`) and the TripoSR model files, as the
[installation guide](docs/INSTALL.md) describes; without them icons keep a
relief of their picture. See [known limitations](docs/KNOWN_LIMITATIONS.md).

## Building and contributing

The project uses CMake, Qt 6, KDE Frameworks 6 and CTest; build with few
jobs (`-j4` at most on 16 GB) and run tests one at a time. The sources:

- `src/` — the service (`arch-dock`), the bar program (`arch-dock-bars`),
  the settings schema and the panel model;
- `qml/ArchDock/Rendering/` — the shared renderer (layouts, looks, 3D,
  folder openings, decorations, materials);
- `plasma-dock-widget/`, `plasma-bar-containment/`, `plasma-bar-shell/` —
  the Plasma widget, the bar containment and its shell;
- `qml/runtime/` — Panel Studio; `data/` — themes, presets, icon styles;
- `tests/` — unit tests, QML tests and private-session smoke tests.

Code comments explain the why in plain words; please keep them that way.
[The installation guide](docs/INSTALL.md) describes a fresh build and a
disposable staging install; [the lifecycle guide](docs/plasma-lifecycle.md)
describes the private Wayland sessions the tests use, so nothing touches
your own desktop.

## Documentation

- [Installation guide](docs/INSTALL.md) — package, start and stop, bars,
  upgrades, recovery, uninstall.
- [Known limitations](docs/KNOWN_LIMITATIONS.md) — platform boundaries.
- [Changelog](CHANGELOG.md) — what each release changed.
- [Preset packages](docs/PRESET_PACKAGE.md), [theme packages](docs/THEME_PACKAGE_V2.md),
  [profiles](docs/PROFILE_PACKAGE.md), [icon style packages](docs/ICON_STYLE_PACKAGE.md)
  — the file formats.
- [Current state](docs/CURRENT_STATE.md) and the [repair reports](docs/repairs/)
  — the project's own working notes and test evidence.
- [Licensing matrix](packaging/LICENSING.md) — the GPL-3.0-or-later default
  and the preserved MIT components.
