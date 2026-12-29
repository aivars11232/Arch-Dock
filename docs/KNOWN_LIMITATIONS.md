# Arch Dock known limitations

This document records the `0.1.1` candidate's supported boundaries. Fresh
acceptance belongs to [the release checklist](RELEASE_CHECKLIST.md), current
implementation evidence to [CURRENT_STATE.md](CURRENT_STATE.md), and display
observations to [the platform matrix](PLATFORM_MATRIX.md).

## Platform and host capabilities

The production target is Arch Linux, KDE Plasma 6 and Wayland. Other operating
systems, desktop environments and X11 are outside this verification record.

Arch Dock uses none of Qt's private interfaces except one: Arch Dock's own
bars ask KWin to hide them through Qt's Wayland window part, which a Qt update
can change. Arch Dock keeps starting with a newer Qt. If that part is missing,
the bars stay shown, Panel Studio hides a bar's hiding choice and says why in
one orange line, and a rebuilt Arch Dock fixes it.

Native edge panels retain real Plasma containments and the standard Plasma
editing model. They lay their row out along their edge, horizontal at the top
and bottom and vertical at the sides; their renderer tiers are procedural and
skinned 2D, and true 3D on a Plasma-held edge panel (a thin plate along the
edge). Arch Dock's own bars are drawn flat: a bar set to 3D is drawn in its
flat look. How deep, thick and wide a bar's decoration is, or how deep and
thick its panelpaper, is on its 3D page, where that is seen on the look; frame
themes have no such settings, and a PC that draws without its graphics card
draws a panelpaper flat. Whole-panel free rotation, ring/arc layouts and baked 2.5D belong
to supported desktop-hosted free panels. Opening and closing mechanisms belong
to edge panels: a free panel stands open. The shared capability resolver
controls availability and explanatory UI; a draft value alone is not evidence
that a host supports it.

Free panels remain Plasma desktop applets and use the existing verified
geometry/recovery integration. Plasma controls the host; Arch Dock renders
and animates within it. Ownership tokens and unrelated-panel/widget safeguards
apply to both native and free hosts.

An edge panel whose stands, holograms or their light, grown or moving icons
(Magnification, an animation's swell, turn or hop) or glow reach past it is
drawn in a see-through window of Arch Dock's own over the Plasma panel, tied
to the same screen edge; it takes the pointer only over the panel and over
what it shows past it, and a right-click between the icons opens Plasma's
own menu for the widget. With Magnification on, as it is at first, that is
most panels always shown. The window takes no keyboard, so Plasma's
shortcut that focuses a panel, then Tab, does not reach its icons. It is
used for panels that are always visible and stand where Arch Dock put them:
on a panel that hides itself Plasma would neither hide it while that window
shows nor let Arch Dock see when it hides, so such a panel keeps its stands
and holograms inside the panel, cut at its edge (Panel Studio says so and
offers "Make it an Arch Dock bar"), grows and moves its icons only as far as
it holds them whole, and fades a flat glow out at its edge (a 3D glow stays
cut there). A hiding set in Plasma's own panel settings is followed once
the editing ends, when it becomes the panel's Visibility. A panel
wearing baked artwork keeps grown icons and its glow inside it, as that
artwork is not fitted to the panel; the glow of one wearing a frame theme
(a skin) is cut, not faded, at the edge of a panel that hides itself. In
Plasma's edit mode the window
keeps drawing and takes no pointer, so a top panel's hanging icons can
cover Plasma's edit toolbar, which still takes the clicks. Two panels
Plasma holds stand side by side on one edge only at the same corner and set
to a length, the later one past the earlier (Arch Dock's usual place,
below); in Plasma's edit mode Plasma stacks them.

A panel switched off (Panels > Behavior > Visible), or Bottom, Top or Side
taken away with Remove Panel, keeps its settings in Arch Dock but no Plasma
panel. Switched on, it gets a new one: what was set only in Plasma's own
panel settings (its opacity, say) and Plasma widgets put on it are not
brought back, unless a profile holds them. While Plasma's layout is locked,
Plasma does not remove a panel: it is hidden, slides in at its edge, and goes
once Plasma allows it. With every panel switched off nothing starts Arch Dock
at login; opening Arch Dock from the application menu does.

A panel set to Hide for maximized windows follows the windows KWin reports
to Arch Dock. While KWin has not sent that list (KWin restarting, or not
ready for Arch Dock's window script within five seconds of Arch Dock
starting), the panel stays shown, or off if switched off, and keeps its
setting, which Panel Studio goes on showing with an orange line saying
why. Other panels are offered Hide for maximized windows once the list is
there; a Panel Studio left open meanwhile offers it once it loads the
panel's page again, as when the panel is chosen again. A profile holding a
panel set to it cannot be applied until the list is back. A switched-off
panel's Visibility is saved and used once it is switched on.

A panel moved between a top or bottom edge and a side edge keeps its
thickness and length. A change sent by a script that moves a panel and
sets one size to exactly its own old value, leaving the other out, is read
as leaving that size alone (Panel Studio sends both sizes, already turned).
A panel made too thick by an older version's move is put right by moving it
back only when it is over 256 px thick; a thinner one keeps that thickness
when moved, as any panel does, and is set right on the Size page. A move in
Plasma's own edit mode keeps the sizes Plasma shows, so there a panel Plasma
made thicker than it is long keeps its thickness and length.

While Plasma's edit mode or a panel's own Plasma settings are open, Arch Dock
leaves Bottom, Top and Side as Plasma has them; a moved panel's dock is drawn
for the edge it now stands on, though, unless it draws its dock past itself
(stands or holograms on an always-shown panel), its grown icons and glow stay
inside the panel until Arch Dock takes the move. Then the edge, the
thickness, the hiding, the alignment, the spot along the edge, the length and
the length choice (Fill, Fit content or Custom) changed there become the
panel's own settings, and these are put back from them: Windows go below, a
move to another screen (the whole move, its edge, alignment, spot and length
with it), a move to an edge the panel's look is not drawn along or where a
panel of Plasma's own stands, and what was set together with it (a hiding set
with it is still taken), a thickness under 48 pixels (made 48) and a hiding set on a switched-off panel. So is a change
made while Arch Dock was not running, one made before Arch Dock read where
the editing began (Arch Dock started during it, or a pass over its panels
held that reading up for a moment), one made while a profile was being
applied or one cut short waited to be put right (where the editing began is
read only once profiles are settled), and one cut short by a Plasma restart.
While Panel Studio shows an unsaved change of the panel, a preset is tried on
it, or its removal in Plasma can still be undone, Arch Dock leaves the panel
as Plasma has it and takes what changed once that ends; what Panel Studio's
Apply or a kept trial sets meanwhile (an edge, a thickness, the alignment,
the spot or the length) is kept over what Plasma changed of it before; what
Plasma changes of it afterwards is still taken. The panels' changes are taken
in the order the panels are listed: a panel's change also waits while a
panel listed before it on its screen is still being edited or its change
waits, so that the spot Plasma shows the later panel at is taken past the
earlier panel as its editing left it. Where Plasma had moved the
panel to another edge and the Apply or trial then sets yet another edge, the
alignment, spot and length the panel had along Plasma's edge are not kept;
set to the edge Plasma moved it to, the panel keeps them there, also where an
Apply or trial set another edge first (the last edge set counts). Arch Dock
reads where Plasma holds a panel only when the editing begins and ends and
when its own settings change the panel, so a change Plasma makes in between
shows only as a difference between two readings. Where its last reading of
the place along the edge (the alignment and the spot) or of the length was
made while Plasma held the panel on another edge (as when an Apply or trial
set that part there), an Apply or trial that sets an edge other than the one
Plasma holds the panel on, while Plasma holds it on the edge the editing
began on, reads that part again there, unless an earlier reading made there
was set aside, which then comes back instead. A change Plasma made of that
part along that edge before then (such as a drag, an alignment chosen or a
length set on its ruler) is in that new reading, so it is not taken where it
is the last change of that part (neither Plasma nor an Apply or trial changes
it again afterwards), that reading is still the last one of that part when
the editing ends, and Plasma holds the panel on that edge then; where Plasma
holds the panel on another edge then, the rules above for the edge Plasma
moved it to decide. A profile applied meanwhile sets the panel as the profile
says, so Plasma's change is not kept. A panel whose Arch Dock widget Plasma
deletes during the editing gets the widget back at once, and the editing goes
on until the new widget reports (at most ten seconds); if Plasma refuses the
widget then, the editing ends at once, and a change made in an edit mode
still open is put back until a recovery has put the widget back. The update's
restart waits while the editing is open or its change waits, up to half a
minute, as for an unsaved change in Panel Studio. Plasma's Floating and
Opacity, which Arch Dock does not set, stay as Plasma's settings leave them.
Profiles, and a preset trial on the edited panel, are refused until the
editing ends.

A panel set to a length grows with its icons: Plasma is given that length as
the shorter of its two length limits and the free room on the panel's edge as
the longer one. On Plasma's ruler only the handle of the shorter limit sets
the panel's length, also where nothing shown changes until icons are removed;
the longer limit is put back to the room, and a move to another edge keeps
the length set. As that longer limit reaches the end of the room, the ruler's
position handle cannot pull such a panel from one end of its edge into the
middle (as with Plasma's own panels whose limit is the screen's side); the
Alignment menu can. While Plasma's edit mode is open such a panel is about 30
pixels longer, the room Plasma adds for its configure button.

A length taken from Plasma's edit mode otherwise (Custom chosen there for a
panel that fits its content or fills, or a length set on the ruler for one
that fits its content) is the length Plasma shows when the editing ends, and
it becomes the length set for the panel. It counts Plasma's floating gap as
16 pixels, as Plasma's own theme draws it; a Plasma theme with other floating
margins can make it a few pixels off. With Panel Studio's Fit content chosen
during an editing, a length set on Plasma's ruler afterwards is not taken
where the ruler set it, or where Plasma holds the panel when the editing ends,
along an edge of the other orientation (the top or bottom against a side) than
the one Plasma held it on when Fit content was chosen; nor is a length set on
the ruler after Plasma moved a panel to an edge of the other orientation,
where no edge was chosen in Panel Studio since: Plasma keeps the length
limits apart for the two and reads them back on a move across, so Arch Dock
cannot tell a length set from them, and the panel keeps Fit content. Plasma's
ruler moves both length limits halfway towards the panel's length in the edit
mode each time its position handle takes the panel out of the middle of its
edge, and as far again away each time it brings the panel back. The Alignment
menu's own moves of the panel move no limit, but once the panel was dragged in
the same editing, the menu's Centre for a panel at one end halves the limits
as a move out of the middle does and leaves the panel there; chosen again it
centres the panel and moves no limit, while after a further drag it halves
them once more and moves the panel too. Limits at one
length, as Arch Dock sets them for a panel that fills its edge, the ruler never
moves. Where the limits stood apart when Arch Dock last read the length (as
those of a panel that grows with its icons do), Arch Dock tells the
ruler's moves from the limits alone: limits that both end within 2 pixels of
where it read them, or that both moved and end within a pixel of where one or
two such moves the same way (towards or away from any one length between the
limits read) would leave them, it takes for the ruler's, and so takes no
length set from them. A length set on the ruler afterwards is therefore not
taken where the limits end within 2 pixels of that reading (whatever was
dragged in between); where the ruler's moves since that reading, before or
after it, come to one or two the same way (the panel dragged out of the middle
once, for example), it changed the two limits by about the same amount (the
two changes at most about 2 pixels apart where no move of the ruler follows
it, 4 to 5 where one move out of the middle follows and about 10 where two do,
1 where a move back follows and none where two do; one limit dragged alone
counts too) and the length those moves take the limits towards or away from
lies between the limits as read (with limits of 420 and 600 read while the
panel is 446 long in the edit mode, a set lowering both limits by up to 28
pixels before a move out or 14 after one, or raising both by up to 12 before a
move back or 27 after one, and much further the other way, unless one limit
then ends exactly where it was read); or where both limits moved and end, by
chance, within a pixel of where one or two such moves could leave them. And
the ruler's own moves can be taken for a length set, the shorter limit
they leave becoming a growing panel's length and the length Plasma then shows
another panel's: where the panel in the edit mode was as
long as its upper limit (the ruler then moves the lower one alone), where the
ruler took the upper limit past the screen's end and Plasma brought it in
there, where, since that reading, the ruler moved the limits out of the middle
at least three more times than back, or back at least three more times than
out, and after some other runs in which it moved them back at least twice after
a move out (the shortest: twice out and twice back, and once out and three
times back), as Plasma drops up to half a pixel of a limit each time it halves
it and each move back doubles what was dropped. These runs count the ruler's
moves of the limits, not the panel's trips: a move of the menu's counts only
where it halves the limits.

A panel's Offset counts from Arch Dock's usual place: 8 pixels in from the
corner the panel stands at, plus the length and 8 pixels more of each
switched-on panel listed before it at that corner of the same edge and screen,
so that it stands past them; a centred panel's usual place is 8 pixels in, and
panels at the other corner or in the middle are not counted. The length
counted is the one the earlier panel shows, icons added to it included. The
panel moves along when such a panel comes, goes, is switched on or off or
changes length.

A panel set to a length (Panel Studio's Custom) is at least that long and
grows with its icons into the free room on its edge, 8 pixels short of the
screen's end and of the next panel. Where the room ahead of it is not enough
it moves itself back along the edge, and a centred panel leaves the middle;
the other panels stay where they are, and it goes back toward its own spot
when it needs less. Only when the whole room is too short are its icons drawn
smaller. Limits of this:
- A panel set longer than its free room stands over what is in its way, as
  little as it can.
- A panel that fits its content stands where Plasma puts it, whatever the
  usual place, and can cover another one. Panel Studio offers Fit content
  only where no panel stands before the panel at its corner, and does not
  offer a panel that fits its content such an edge or corner; a preset, a
  profile, a script and Plasma's own edit mode can still put one there.
- With a Plasma spacer of flexible size beside the dock, the panel runs to the
  end of its room at once, as Plasma's own panels do.
- After a Plasma restart the panel shows the length set for it until its
  widgets have loaded, and then grows.
- A centred panel that left the middle shows in Plasma's edit mode as standing
  at the start of its edge.
- Until KWin has reported the panels' windows, the whole edge counts as free,
  Plasma's own panels on it too.
- No panel is longer, thicker or further along its edge than 16,384 pixels,
  about as wide as graphics cards draw a window in one piece.

Arch Dock's own bars, which can stand side by side on one edge, are shown by
Arch Dock's bar host (`arch-dock-bars`) and are being built in steps
(`docs/repairs/OWNER-LIST-PIECE-9.md`). So far: Panel Studio adds edge panels
as bars, and profiles and preset trials take them; a bar holds Plasma's own
widgets beside its dock, inside the panel its look draws along the whole bar,
its ends the places of the application menu and the power button (where
neither stands at the bar's end, the system tray's hidden-icons button can
stand there), and Panel Studio's Widgets page adds, orders and removes them; an edge panel made
before bars stays a Plasma panel until "Make it an Arch Dock bar" in its
right-click menu moves it, its widgets and their settings with it (their
keyboard shortcuts have to be set again, and a system tray moved so starts
from Plasma's defaults for the icons it hides); a
profile brings each edge panel back as it was saved, a Plasma panel as a
Plasma panel, and a bar's Plasma widgets with the settings and keyboard
shortcuts they had when they, or the bar, left (its system tray starts from
Plasma's defaults for the icons it hides); a hidden bar
brought back by a swipe from the display's edge stays up until it is touched
or the pointer has been on it, as KWin does not say that a swipe showed it; a
bar on the left or right edge stops at the bars always shown and at Plasma's
panels along the top and bottom, not at a bar that hides, and is shorter while
a Plasma panel that hides itself is out; launcher bars share one application list; on a narrow
decoration a clock's text can reach the decoration's side edge, Plasma's
clock drawing no smaller than its smallest font. A bar that fits its content
and holds nothing yet is shorter than a few long looks (racing broom, raptor
hull, twin lightsaber), which are cut at it until the first icons are on it;
the knotted wand's star shines only up to the bar's end. A bar's notification
bell is Arch Dock's own while Plasma's desktop receives the notifications, as
Plasma tells them to one program only: it knows those that came since the bars
started, shows no running file copies, answers no message from its list, and a
button in the list works only while the application that sent it runs.
Notifications sent through the desktop portal, as many Flatpak applications
send them, are not told to it: they are seen as Plasma's popups and in Plasma's
own bell only. With no bell of Plasma's on the desktop the bars take Plasma's
own, once Plasma's desktop has started again (at the next login), as it keeps
the notifications until then; for that the bars start again once, about 15
seconds after it. Live window previews in a bar need the installed entry
`org.archdock.ArchDock.Bars.desktop`, by which KWin grants the bar host the
interfaces they use; a bar host run from a build tree runs without them.
A bar whose dock has stands or holograms, grown or moving icons or a glow
reaching past it, hiding or always shown, makes its own window that much
deeper, so they are not cut and hide with the bar; the tooltips of the bar's
widgets may open past what reaches off the bar, where their popups open at
the bar. A bar standing off the screen's edge by its margin shows its glow in
that gap, up to the screen's edge, or up to the panel or bar it stands beside.
Its glow past its two ends goes up to the screen's ends, also over a panel or
bar beside it on the edge.
An edge panel that hides draws its stands and holograms inside itself, cut at
its edge. Over a full-screen window KWin keeps its screen edges shut, so a bar
hidden by it comes back only when the window leaves full screen or the desktop
is shown, as Plasma's own panels do. Now and then a maximized window keeps
clear of the room of a panel that has hidden, until the pointer comes back to
that edge: Plasma sends KWin the change and does not complete it.

A copy of an edge panel made with Plasma's Clone Panel is not a panel of Arch
Dock's: it shows the first one's icons, and Remove Panel and Make it an Arch
Dock bar are refused in it. Take it away with Delete Panel in Plasma's edit
mode. Once the first one is gone, Remove Panel takes the copy away too.

KDE's own widgets (the clock, the application launcher, Panel Colorizer)
can be added to an edge panel with Plasma's Add Widgets, since it is a
Plasma panel: Plasma sizes them to the panel, beside Arch Dock's widget,
outside Arch Dock's drawn look and on no panel of their own (Arch Dock turns
Plasma's panel background off while it stands in the panel). Make it an Arch
Dock bar (the panel's right-click menu, Panels > General) puts them inside
the bar's look. A free panel holds no other widget: one dropped on it
becomes a separate desktop widget.

While Arch Dock's widget stands in an edge panel, the Plasma panel takes no
drops of its own outside Plasma's edit mode: a file or application the dock
does not take (a Tasks panel, Accept drops off, Arch Dock stopped) is
refused rather than made a Plasma launcher beside the dock. Widgets are
added and moved in Plasma's edit mode (Add Widgets opens it), as before.

## Optional rendering and previews

Qt Quick 3D is an optional runtime dependency. The build's `AUTO`, `OFF` and
`ON` modes are described in [INSTALL.md](INSTALL.md#build-and-disposable-installation).
The Arch recipe includes the renderer at build time while allowing runtime
fallback when its module/capability is unavailable. Detailed 3D controls follow
that capability. Baked perspective artwork remains a separate 2.5D tier.

KPipeWire is optional for live window thumbnails. Window actions and ordinary
panel rendering remain separate from live-thumbnail availability. Reduced
motion and fallback behavior remain applicable when optional rendering is off.

Changing a 3D material or texture keeps the scene drawn with the previous
texture until the new file has loaded; the first readiness of a scene still
waits for every resource. The material textures are generated raster
images that depict their names (grass, plasma gas, lightning, aurora,
marble, metal, a lime's peel), not photographs; each glowing look's
palettes are separate files. A real glow (bloom) runs only while something
glows and costs a few passes of every frame; one 3D panel has one glow, so
it reaches as far as the farthest Glow reach lit in it. A flat panel's
lightning strikes along the track, a flat stand's or tile's lightning and
aurora are still; in 3D they move. In 3D they are lit as relief (a normal map per look) and the
energy looks flow round the band, but they remain surfaces: blades of grass
that sway or a plasma volume would be a new rendering feature with its own
geometry and shaders. A generated platform
wraps its texture round its band; the two bundled 3D themes keep their vector
surfaces, since theme packages carry no raster files.

A bubble tile is a closed glass shell in the tile's shape round the icon,
in the tile's place; it does not bend the light (no refraction), it shows
the scene's highlights on its glass, and its outline is a shell drawn
round it, so a bubble seen exactly from the side shows its outline as a
line and not as a rim. A bubble grows to hold the icon's whole picture,
so on a tightly packed panel a circle bubble (a little wider than its
cell) or a diamond bubble (half as wide again) may touch its neighbours;
the icon's own outline is not read for the fit, its whole square is. The
shell's back half reaches behind the icon's plane, through a stand or a
panel surface close behind it.

The glass behind a bar's clock and tray holds a copy of the look under it
and lies over that look. On a bar made clearly see-through the bubble is
therefore denser than the bar round it, and the look's pattern shows
faintly under the glass; from about 80 % opacity on this is not seen.

A 3D icon's volume is modelled from its picture alone, so it is an
educated reading of a flat picture, not the icon's maker's own model. The
kind is read from the outline: an outline that fills its box (a rounded
square, a rectangle) is taken for a plate and becomes a block, any other
outline is read for its shapes; a round badge therefore becomes a ball
and a square picture of a thing a slab, and Icon relief can say otherwise
for the whole panel. The shapes read are rings (a thin band on an
ellipse, at least half the way round), globes (a round outline), prisms
(a part with three to six corners) and rounded parts; a ring whose
hidden side cannot be told from the picture is taken to come forward at
the bottom, as a ring seen from a little above does; a ring wears the
picture's colours at the place it projects to, so its back, where the
picture hides it, wears what the picture shows there; a knob on a ring
is not read as a ball of its own. The parts are the picture's areas of
one colour, a part inside another is taken to stand above it, and a
shaded part stays one part; a picture whose parts are drawn with soft
edges or shadows may rise in fewer parts than the eye sees; a hole in an
icon stays see-through; the back of the volume mirrors the front. The
reading takes about a tenth of a second per icon on the panel's thread
when the icon first shows. In the Block relief a hole is filled in the
block, though it stays see-through on the block's front and back, and the
walls take the picture's edge colours. Only the icon's picture becomes a
volume; badges, progress and overlays stay flat on the entry.

The River and Magma panelpapers flow in a loop along the band, one way,
with no waves in the band itself; a flat panel shows the water with gleams
sliding along it and the lava with hot streaks creeping along it, and
stands and tiles wearing them show them still. In 3D the water mirrors
the icons' pictures (not their stands or tiles) and a plain sky, not the
desktop; a flat panel's water mirrors nothing, since its icons lie on the
band. The magma's crust drifts with the lava as one texture; it does not
break apart or melt away.

An imported picture (a panel's or a stand's imported panelpaper) is
repeated at its own proportions: a flat panel across its band, each repeat
twice as tall as the band is wide with the band showing the middle of it,
a 3D panel round its band, so a thin band shows a strip of a photo each
time; a texture keeps its grain, a photo does not show whole. A theme package's own 3D mesh gets the picture laid
on each face from the side it faces, so its stones are as large on its
walls as on its top, with a seam where faces meet. Arch Dock keeps its copy
of every picture
imported in its data folder (`~/.local/share/Arch Dock/Arch Dock/pictures`)
after the picture is removed from a panel, since a profile or another
panel may still use it; an animated picture shows its first frame. An
exported profile carries its own copies of the pictures, within the 256 MiB
limit of a transfer. The pictures of a deleted profile stay too, and so does
every imported decoration package and design file
(`themes/<panel>/packages` in the same folder). The backup Arch Dock takes
before it applies a profile or installs an update holds all of them, up to
512 MiB and 4096 files: with more than that a profile is not applied and the
Update button installs nothing; both say why.
A 3D panel's relief takes a picture's brightness (or, with Raised parts
Dark, its darkness) for its height, which fits pictures seen from above:
stones, bark, bricks, fabric, a terrain. A photo taken from the side (a
mountain against the sky) holds no heights of its own, and Relief depth 0
shows it flat. The relief is the mesh itself moving, cut to a 72nd of the
band's cross-section at the finest (coarser on a very long band, to stay
within 15000 points; a theme's own mesh within 24000 triangles), so it
follows the picture blurred to the mesh's steps; the picture's finer grain
only bends the light. Building the finely cut mesh takes a moment when a
panel's look or shape changes. The relief's own shadows fall from the
scene's key light. An arc's two ends, the place where a Möbius strip meets
itself turned over, and a folded platform do not move.

A 3D panel turns all the way round and scales from 0.05 to 20 times, all
ways or sideways and up and down on its own; its view stops at the screen's
size, so a panel scaled past the screen is drawn up to the screen's edge.
Turned past its edge it shows its underside, drawn in the platform's
underside colour, with the icons that stand on top behind it. Moving and
scaling are set by hand (Edit on desktop); Panel Studio keeps the exact turn.

Plasma keeps a free panel's widget out of a Plasma panel's own area and on
the screen, so a free panel put on the desktop from a profile or a preset,
or put back by Arch Dock, may settle a little away from its saved position;
the backend accepts that placement, and the size the panel's look gives it.
Plasma also puts its desktop widgets on a grid of its own when it starts: a
free panel can stand a few pixels off (up to about 12) after the first start
that follows its being placed, and stays there from then on. A flat panel's
body is drawn by Qt on a thread that gets only the processor time nothing else
wants, so while every core is busy it can appear, or follow a change, later
than its icons.
True 3D draws at Medium quality unless High or Low is chosen on Panels > 3D
> Render quality, on free and edge panels alike: High supersamples the scene
(four times the pixels), which a weak graphics chip may not keep up with.
Pedestals (the Pedestals page) are solids that face the viewer with their
icon in 3D, and the same shapes painted with flat shading on a flat panel
and in an opened folder; a theme package cannot yet provide its own pedestal
mesh. New panels have none; Auto is a column stand on flat and 3D panels
alike (an icon style with its own pedestal keeps it). A stand and its icon
take more height than the icon alone. On an edge panel, flat or 3D, a stand
is fitted inside the panel's thickness (as large as made, or 0.86 of the
thickness); the icon floating over it, and a hologram's light, may reach
past the panel. On a 3D edge panel an Auto column stands at most 1.2 icon
sizes tall (a free panel's up to 2): the edge panel's near camera would show a
taller one as a spike running off the screen, its icon carried along. Other
shapes are held to no height there: one made to reach almost to that camera
(an Orb, or a wide Column, at a great Thickness) is still drawn over its icon.
In 3D an edge panel's stands are slanted along the row so
that each is drawn as the one straight in front of the camera is, and its
glass bubbles and 3D icons are drawn as seen straight on; their highlights
still follow where the eye really is, so a far icon's glints sit a little
differently from a middle one's. The flat painter draws
twenty to a few hundred small faces per stand; a Spin, Float or Wobble
repaints a stand at each step of its turn (120 a turn) or wobble, once for
all the stands drawn alike, and a Bob, Pulse or Sway moves the painted
stand. A free panel's folder opened Along the dock on a tilted 3D platform
follows the projected ring, and the curve widens round the dock as far as
the children need; a folder with more children than fit still scrolls.

Panel decorations (Panels > Appearance > Panel decorations) are drawn on
flat panels and, as solids, on 3D panels standing on a generated
platform; a Möbius strip, a theme's own 3D mesh, and a flat panel with a
theme's skin or baked platform keep their own look. In 3D a decoration's
motion (a drifting picture, waves, spinning gauges) is not drawn, though
its lights still pulse and twinkle, and the launcher seat is a flat
panel's only. A part thinner than about two of the solid's grid steps can
break into pieces on a very long 3D panel, whose grid is coarser to stay
within the triangle limit. While icons travel along a free panel's
path (continuous motion) the decoration stays where the icons rest. A flat
panel Plasma holds along an edge grows thicker for a decoration that rises
past its band (the Raptor Hull's launcher seat, spires, a crown), at most to
half the screen; one that needs less than a tenth more than the thickness set
is drawn that little smaller instead. How thick it has to be is known once
the decoration is drawn, so a newly chosen one is shown smaller for a moment
first. In 3D a decoration is never drawn smaller: the panel grows for it, a
little even for a plain band at the default thickness, and one that would need
more than half the screen runs past the panel.
A frame theme (a skin) on a Bottom or Top panel is as thick as the panel, which
grows in the same way until the icons fit inside the frame at their size (76 px
thick with 52 px icons becomes about 125 px); past half the screen the icons
are drawn smaller instead.
One of Arch Dock's own bars grows for its clock, tray and other widgets, and
for icons that hang from its look (branches, vines, trunks, moss), to at most
1.7 times the thickness set, or 120 px (135 px at a side) where that is more;
Panels > Widgets, Grow to hold what is on it, turns that off. It does not grow
for anything else: there, and past that limit, a decoration with its seat and
a frame theme's icons are drawn smaller to fit the bar. A theme
package may carry a decoration's contour, which is checked member by
member, but only the built-in decorations are drawn so far.

Stands whose Look is Same as the panel wear the panel's decoration
itself: one short straight piece of it, worked out once for all the stands
in a window and laid on each (on a 3D panel its relief standing out of the
stand's top), its lights pulsing with the panel's; a flat panel's stands
and an opened folder's (drawn flat) wear it on their tops, cut to the
top's outline, their sides in the decoration's body; holographic stands
wear it made light, their lights still. Every stand wears the same piece;
a round stand's holds still while it turns, a faceted flat stand's turns
with it; a stand wider than the band wears it smaller, to stay inside it.
The piece is solid (a stand's Opacity and Colour are hidden while it is
worn, and its look colour and background where no opened folder's stands use
them), its motion is not drawn, a Projector keeps its own metal, and a
shape with no flat top (a dome, an orb) wears only the body. On a flat
stand very thin lines may shimmer slightly as it bobs. On an edge panel or
bar an opened folder's stands keep a look of their own (only a free panel's
opened folders wear the decoration), and so do a 3D edge panel's stands.

Holograms (Panels, Icons and Pedestals > Hologram) are drawn on flat and
3D panels. The items in a folder's opening are not drawn as holograms. A
3D decoration drawn as a hologram shows its own colours made light; its
lights do not pulse or twinkle separately while it is a hologram, as they
do on a flat panel.

## Resource use

The [full audit of 2026-10-06](audits/FULL_AUDIT_2026-10-06.md) measured the
background service in a private session. Idle, it uses no CPU and wakes up
zero times a second, with about 53 MB of memory. An open Panel Studio uses about
7% of one CPU core for its animations and about 130 MB more memory. Closing it
ends that CPU use. The memory stays with the process to be reused, and
repeated opening and closing does not keep adding to it.

A window title change still makes each panel fetch its entries again, since the
entries carry window titles. One fetch costs about 5 ms of service time in a
Debug build: reading the panel's settings, building the entries, resolving
icon styles and sending about 76 KB. The Release package is faster. A window
that changes its title ten times a second therefore costs a few percent of one
core per panel. Sending only the entries that changed would remove this cost.
That is a larger change and is left for later.

Glow and energy layers animate continuously while their panel is shown. They
stop when the panel is hidden or **Turn off all animations** (at the head of
Panels > Animations) is on.

A panel decoration is lit once for each change of the panel's size, shape or
decoration settings, on one worker thread shared by every panel, so the
panel keeps its previous picture for a moment, longer on a long panel; when
a decoration is first chosen, the panel shows only its icons until then. A
moving decoration keeps 12 lit frames (24 for spinning gauges) in memory;
its lights and motion redraw the panel while it is shown and stop when it is
hidden or **Turn off all animations** is on. Their cost has not been measured yet.
Stands wearing a 3D panel's decoration add one small job of the same kind
(a straight piece about as long as a stand is wide), and their tops are
cut into at most three quarters of the triangles the rest of the 3D view
leaves under its limit (up to 8000 a stand), or not at all when too few are
left.

Creating, placing or removing a panel, and some preset auditions, wait for
Plasma's scripting interface or KWin to answer before the service continues.
These waits happen only during those actions the user starts, never in
steady use.

The [full audit of 2026-10-11](audits/FULL_AUDIT_2026-10-11.md) measured the
shell with one free panel in a private session (Debug build, pointer away):
at rest about 2 % of one core for a flat panel, 3–4 % for the Cyan Mesh 3D
theme and 3–15 % for Orange Arc 3D; whole-panel rotation 44–45 %, continuous
item travel 58–61 %, the animated Plasma material 27–33 %. Continuous motion
and animated materials redraw the scene while the panel is shown; they stop
when it is hidden. A true-3D hit test ray-casts the platform's triangles in
QML on each pointer event (memoised between changes), so a pointer moving over
a 3D panel costs more than over a flat one. CPU figures measured through
`tests/visibility-window.py` include the harness's own per-icon hit-test
sampling, which is most of what it reports for a 3D panel.

Arch Dock's two programs run the QML garbage collector to completion in one
go (`QV4_GC_TIMELIMIT=0`) rather than in the time slices Qt 6.8 and later use
by default: the sliced collector crashed inside itself on recent Qt versions
while Panel Studio pages were being built, as other Qt programs also report.
A whole collection pauses the program for a moment on Arch Dock's small heaps.
The setting is read as each engine starts and leaves the environment again
right after, so programs started from a panel do not inherit it; a value you
set yourself before starting Arch Dock is kept. Plasma's own shell, which
draws the edge panels and runs the same QML, is outside Arch Dock's reach.

## Panel Studio presentation

Panel Studio draws its own dark chrome with fixed colours and pixel font sizes.
It does not follow the KDE colour scheme, and the system font scale does not
enlarge its text. Its custom title-bar close button and message copy button
carry accessible names. A full move to Kirigami theme colours and scalable
text is planned after the 0.1.1 release rather than mixed into release
corrections.

On a small screen Panel Studio switches to a compact single-column layout so
that every page stays reachable. It is a fallback for limited space, not a
designed responsive mode.

A free panel removed from the desktop with its right-click menu keeps its
settings: Panel Studio's page for a new panel lists it under Removed panels,
and **Bring back** adds it again. Panel Studio has no button that deletes a
panel's settings. An edge panel is taken off the
desktop with Panels > Behavior > Visible or with Remove Panel in its
right-click menu; one removed with Plasma's own menu is listed under Removed
panels as well. Bottom, Top and Side are only hidden: they stand last in that
list, whenever they were removed.

A change in Panel Studio shows on the panel on the desktop at once; Apply or
OK keeps it and Cancel or closing the window drops it. Some changes still
wait for Apply: whether the panel is shown or hidden and how it hides, and
importing a decoration package or clearing one, which are file operations (a
picture chosen there shows at once). An edge panel or bar that hides stays in view while Panel
Studio edits it, also after Apply gives it a hiding mode; it hides as set
once the Studio closes or turns to another panel. A free panel given a new
position keeps its distance from the other free panels, so it may stand a
little away from the place asked for.
A change Apply would refuse is not drawn; the desktop keeps the last change
it could show. While a preset's desktop preview runs, it is what the panel
shows, and the panel's own icons, their settings, a bar's widgets and the icon
in the decoration's seat cannot be changed until it is applied or cancelled;
the panel says so. Pictures of this from the private test desktop are made with the same
backend calls Panel Studio makes on each change: there, nothing can click
inside Panel Studio; the Studio's own path is covered by its tests.

A saved profile's panel is edited with Panel Studio's pages on the profile's
copy. Presets (tried on the desktop), artwork, the desktop's 3D handles and
the settings shared by all panels are not offered there: shared settings
belong to Arch Dock, not to a profile. A profile's panels are listed and
edited one profile at a time; panels cannot be added to a profile there
(Save Current to Profile does that).

Panel Studio's UI themes dress Panel Studio's own window and the Icon
properties window. Dialogs Panel Studio opens from KDE (the colour picker,
file choosers) keep the system's look. Arch Dock's logo stands before UI
Themes where the package installed it; elsewhere a plain theme icon does.
The alien themes' honeycomb is drawn once for each window size, so resizing
Panel Studio draws it again.

A panel's icon limit counts the icons pinned to it, including a pinned file
or folder that no longer exists. Such an icon is not drawn, but it keeps its
place, so a drive that is not mounted for a while cannot let the panel take
more icons than fit once the drive is back. The limit counts the outline's
length, so on a full Star or Triangle panel the icons just before and after a
sharp corner can overlap a little; a larger radius or smaller icons give them
room. Open applications that are not pinned are not counted. On a free panel in
a closed shape that shows them too, very many open at once move all its icons
together until they cover each other; the same two settings give them room.

The same holds for a network drive that does not answer: Arch Dock waits for
it for about a second, then treats it as not mounted, and its icons come back
by themselves when it answers, after a long absence within five minutes. A
drive that needs more than a second for every answer stays away. Launchers
that the edge panels share stay drawn meanwhile. A drive mounted inside an
opened folder is shown there and cannot be opened until it answers; a folder
that is still open after fifteen seconds has to be opened again to see it back.
A link on
another drive that leads into such a drive is not recognised, nor is a picture
chosen for an icon or a panel that lies on one; both can still hold Arch Dock
up.

On a free panel that shows open applications beside its own launchers, a
window whose name fits two installed applications joins the launcher only when
Arch Dock takes the window for that same application; otherwise it stands
beside it as an icon of its own. On edge panels and bars it joins the pinned
one.

Some source files are still large (`PanelRegistry.cpp`, `SettingsPopup.qml`,
`LayoutEngine.js`). `PanelWindow.cpp` has been split by topic into the
`src/panel/PanelWindow*.cpp` files (see the list in `PanelWindow.h`), moving
whole functions unchanged; the others are left for later, since splitting them
changes no behaviour.

## What Panel Studio offers

- Arch Dock's own bars stand side by side on one edge, and Panel Studio and
  the desktop's Add Panel menu add another beside them. An edge is refused
  only where a panel held by Plasma (its own, or one of Arch Dock's from
  before bars) or another dock stands, as KWin and Plasma report them: Plasma
  lets panels on one edge cover each other, and places a centred panel or one
  fitting its content without its offset. Two such panels moved to the same
  corner of one edge and set to a length stand side by side.
- A panel that fills its edge goes on filling it under a preset with a length
  of its own; choose Fit content or Custom under Size > Length to give it that
  length.
- Size > Length offers Fill only while no other switched-on panel or bar
  stands on that edge of that screen, and Edge does not offer an edge another
  switched-on panel fills. For a panel of a saved profile the profile's own
  panels count, not those on the desktop. Only Arch Dock's own panels and bars are counted
  for this: a panel of another dock on that edge is not. Plasma's
  own edit mode can still put a second panel on an edge one fills, or set
  Fill on a panel that shares its edge; Arch Dock then follows Plasma, and
  KWin stops each filling panel where another keeps its room. Switching on a
  panel on an edge another fills is not refused: a bar that fills gives way to
  the bars beside it. A new bar, or a removed one brought back, is refused on an
  edge one of Arch Dock's own bars fills; choose Fit content or Custom for that
  bar first.
- A monitor is known by its connector, make and model; Wayland tells no serial
  number. Panels follow a monitor to another connector, but not one of two of
  the same make and model. A saved profile names the connectors only: one saved
  before two monitors exchanged theirs puts each panel on the monitor that is at
  that connector now.
- No panel is put on an edge where a panel of Plasma's own stands: not from
  Panel Studio, a preset, a profile, Plasma's edit mode or a shortcut that
  switches a panel on. A panel standing there from before stays, but once
  moved away or switched off it cannot come back while Plasma's panel is
  there. Arch Dock cannot stop Plasma from adding or moving its own panel to
  an edge where an Arch Dock panel stands, a panel Arch Dock puts back after
  a Plasma or screen change returns to its saved edge without being asked
  about again, and where Plasma does not answer nothing is refused. At the
  very first start Arch Dock's panel goes to the top, the right or the left
  edge where Plasma's panel stands at the bottom, whichever is free first;
  with Plasma's panels on all four edges none is shown, and free panels can
  still be added from Panel Studio.
- A filling panel's icons stand in the middle of its edge, and its Alignment
  and Offset are hidden. Its own length stays saved, and Plasma's Custom shows
  it when chosen there.
- A panel's own length is held to its screen's side when Plasma is asked for
  it (the saved length stays, for a larger screen), and Panel Studio's length
  goes up to the side.
- A centred panel set to a length stands in the very middle of its edge, but
  Plasma itself reckons it 8 pixels to one side (Arch Dock's usual offset)
  when it places the panel's popups and decides which windows a panel that
  dodges them gives way to.
- An edge panel of the "empty" type that Plasma holds (from older versions) is
  a plain Plasma panel with no Arch Dock in it; a new empty edge panel is a bar
  of Arch Dock's own, which takes icons and widgets.
- A removed panel goes once Plasma has deleted it for good, also when Arch
  Dock stops and starts again meanwhile. Not when Plasma itself ends or
  restarts first: the panel's widget is then missing for a reason Arch Dock
  cannot tell, and the panel is put back. The same goes for a panel removed
  after Arch Dock was quit, which its next start does not know of.
- A folder's items are created when it opens: about a tenth of a second for
  two dozen items on the owner's PC, the one pause left in an opening.
- Stands in a glowing look are drawn as light in 2D (the look's texture
  screened over the stand's colour), which approaches the 3D scene's emissive
  stands but is not the same rendering.

Panel Studio shows a setting only where it changes the selected panel, and a
tab only when it has something to change (ADREP-TASK-001). The Studio truth
matrix test checks this on edge and free panels, for ten representative
layouts and each renderer tier they offer (21 panels). What follows from it:

- A free panel has no edge, alignment, Length (Fill, Fit content or Custom),
  Plasma visibility mode, Width, Height, opening and closing or running
  indicators. It cannot be hidden
  either; remove it instead. A free panel saved hidden or collapsed by an
  earlier version is shown, and open, after the upgrade; a backup is taken
  first.
- A setting that belongs to the panel but draws nothing in its present state
  is hidden and keeps its value: Opens on, Collapse axis, Reveal handle and the
  delays while the panel cannot close, and Dock layout on a baked look, whose
  icons stand on its artwork's own track. Only a closed track (a ring or a
  polygon) turns, so a baked arc offers no layout angle or whole-panel
  rotation; its icons still travel along it.
- Circle and Ring draw the same, as do Adaptive and Horizontal on a free
  panel, so Dock layout offers only one of each pair beside the others. A look
  made for one layout offers no Dock layout and says so on the Layout page.
- Item travel speed, Panel rotation speed and Motion runs appear only while
  continuous motion runs, each speed only for what it moves. Continuous motion
  moves and Scroll sensitivity are shown whether or not it runs, because the
  wheel follows them; on a baked arc, where only the icons can move,
  Continuous motion moves is not shown.
- On baked 2.5D and true 3D looks the icons travel along the platform's track,
  pass behind its body and front rim, and return in front. Pointer and drop
  targets follow the exposed part of each icon; covered rear glyphs take no
  input. Physical desktop acceptance remains in the owner's checklist.
- Edge panels have no wheel travel or rotation.
- A collapsed edge panel keeps its full-size pill with the icons squeezed
  into a sliver in the middle: a Plasma panel's geometry is unchanged by a
  collapse, only the content clips.
- Edge panels of one content type (Launcher, Hybrid, Tasks) show one shared
  set of entries; only a free panel keeps its own.
- Folder openings start at their smallest: a fan with names shows three
  children at once at the default 90° opening (more as it opens wider), an
  arc three, a grid on a 3D panel two rows of
  three; the rest arrive by scrolling. A small ring holds six and grows a
  second circle round the first for more. On a 3D panel drawn large there
  may be no room on the screen for that: a shape then holds fewer at once,
  and a ring's first circle holds four or three before it keeps one circle.
  A ring of two circles on a tilted 3D panel opens wide, as its names keep
  their size however far away they stand.
- On a 3D panel a folder opening lies on the panel's own plane and keeps
  clear of the panel as drawn (its outline and icons, 4 pixels apart); a
  fan's band starts at the rim beside the folder. Its children are drawn no
  larger than the folder's icon, so ones nearer than the panel stay that
  size. A grid there moves a row at a time; on a flat panel it keeps its
  popup.
- A panel's icon limit on a 3D panel follows what its widget last measured
  of its track as seen. Arch Dock predicts the room a different radius or
  icon size will leave from that measure, taken 3 % short since a 3D
  platform does not grow quite in step with its radius; the exact count is
  known once the panel is drawn. Tilting a panel is never refused: a full
  panel tilted further keeps its icons and takes no more. A steep tilt
  leaves little room as seen (75 degrees: a tenth of the track), because the
  ends of a nearly edge-on ring stand one behind another.
- A panel that held more icons than its shape has room for before the limit
  existed keeps them, overlapping as before, until it is made larger or its
  icons smaller.
- A Möbius strip tilted steeply holds few icons as seen (60 degrees: an
  eighth of its track), as the strict limit counts what the camera shows.
  While the dock turns, an icon passing the crossing may pass another on
  the other strand, as things moving in space do; at rest none stands there.
  An icon riding the strip keeps its usual pose, so where the band stands on
  its edge the stand lies on the band's steep face, seen thin, and its icon
  stands above the band's upper edge rather than out of the face; a stand
  larger than the band's width shows its tips past the band's edges when it
  rides the face turned away. A Möbius folder opening with names takes
  about 0.6 s to find its place on a 3D panel, as a ring with names does.
- A folder opening keeps clear of the other free panels as drawn, not of
  Plasma's own panels or windows. Where free panels stand closer than the
  minimum - as they may from before, since nothing moves at login - an
  opening that finds no clear place shows the fullest one it found. It
  allows for a far child's name over its icon at the child's cell, a few
  pixels lower than the name is drawn (clear of the icon's tile), so where
  an opening is squeezed against the top of the screen or another free
  panel such a two-line name may reach a few pixels past it.
- A free panel moved too close to another is pushed out once it is let go,
  not held back while it is dragged. Dragged in Plasma's edit mode, its place
  is saved when that mode ends: a profile saved before that keeps the place it
  had.
- A free panel Plasma has lost (over a login or a restart) comes back about a
  minute and a half after Plasma starts, not at once: until then Plasma may
  still be restoring its layout. Why the owner's Plasma drops Arch Dock's
  desktop widgets at a start was not found; a private plain Plasma keeps
  them.
- Whether the pointer at the screen edge reveals an auto-hidden edge panel
  could not be verified in private sessions: KWin's edge trigger ignores the
  harness's virtual pointer. Always keeps a panel in view.
- A free panel's folder Fan, Ring and Möbius Strip are drawn in the
  panel's flat look: its appearance's colour, line width and glow, or its
  custom colour. On a baked or 3D look they use that look's flat colours, not
  its artwork; a look whose flat surface draws no line (Plate, Pedestal)
  draws none under them.
- Along the dock, Fan, Ring and Möbius Strip scroll with the wheel, the touchpad
  and the keys; they have no drag scrolling. Their window covers the shape's
  whole box, so a press there beside the children and the drawn fan or ring
  closes the folder rather than reaching the dock underneath.
- Folder scrolling follows Scroll sensitivity on free panels with a curved
  layout, where Panel Studio offers it; elsewhere one notch moves one child or
  one row.
- An edge panel's or a bar's folder opens in a popup beside it, without a
  drawn fan or ring. Its Fan opens Fan opening wide and its Ring is a free
  panel's small ring (six named children at once; a second circle only
  without names); the children beyond those stop at the first and the last
  instead of coming round again.
- In an edge panel's or a bar's opened folder the children stand on Folder
  item stands as made, not fitted to the panel's thickness (on a 3D panel
  seen as the panel's own stands are); their glow is cut at the popup's edge,
  where a free panel's opening keeps 12 px round its children; children on
  stands do not rise into place as the folder opens; and the stands do not
  wear the panel's decoration. A free panel's own popups (Grid on a flat or
  baked panel, or a folder whose path cannot be traced) show no stands, keep
  the half-circle Fan, and facing left or right are placed by the folder
  opened before them; a free panel's window lists can still be moved to the
  screen's middle by Plasma.
- On a top or right edge panel the launcher in a decoration's seat keeps a
  bottom panel's outward side: it hops up into the screen's edge, and its
  window list is anchored as on a bottom panel (the other icons face into
  the screen).
- On an edge panel or a bar an Inherited and a None segment look the same:
  the panel's look runs under both, and only a Solid background is a
  segment's own. Where every segment has a small Padding of its own (an icon
  cell and twice the padding thinner than the panel's band) the band is cut
  at its long sides. On a Plasma-held edge panel a Solid segment is drawn
  only as deep as the room the panel's window has round the panel's middle
  (the panel's thickness, and on a floating panel the gap Plasma keeps
  round it): a deeper one is drawn that deep, so across the panel its
  Padding is shorter than set. Hovered, any Solid segment there swells only
  as far as that room, so one that already fills it does not swell, and its
  Surface motion on hover shows only in Panel Studio's preview. The preview
  has no panel window to measure, so it shows such a segment at its full
  depth and swelling; the desktop draws it a little shallower round a
  floating panel, and only as deep as the panel round one that does not
  float. On a bar a deeper Solid segment keeps its depth and is drawn past
  the bar where the bar's window reaches past it.
- On an Arch Dock bar a closed Inherited segment is not drawn at all, so it
  cannot be hovered open, and "Surface motion on hover" moves nothing on a
  segment without a Solid background.
- A free row split into segments draws each segment's own strip of its
  look, without the panel's decoration, glow, holographic panel or picture
  (edge panels and bars draw their look whole). Panel Studio offers its
  Panelpaper there, and not the decoration's own settings or a picture.
- On a full free panel with an icon in the Raptor Hull's seat, a decoration
  without a seat, or 3D, can be chosen only after the panel is made larger,
  its icons smaller, or that icon taken out of the seat: it has no room in
  the row.
- An imported decoration package stands in the way of a preset that brings no
  theme of its own, Holographic Semicircle among them: clear it first
  (Decoration package, Clear). A preset saved in 0.1.1-57 or -58 from a closed
  lightsaber stays unusable; save it again.
- A bar's widget removed before a preset is tried and brought back with
  Plasma's Undo during the trial is taken off again. Press Undo before the
  trial or after it.
- A preset tried on a panel shows its own stand-in icons in Panel Studio's
  preview, as on a free panel.
- An edge panel's row longer than the whole room on its edge is drawn smaller
  until it fits, its skin's or baked theme's artwork with it. On a bar the
  icons are drawn smaller until all that stands on it has room; its other
  widgets keep their size. An edge panel or
  bar takes at most 20 icons, its widgets not counted; the edge panels that
  share their launchers hold 20 of them together. Open applications that are
  not pinned are shown beside them without a limit, so with very many open the
  icons can still become small, and a panel that already held more keeps them.
- Panel Studio's preview draws a panel as long as its icons need up to its
  screen's side; it does not know of other panels on the edge that leave it
  less room. The preview card is at most half the window tall, so a side panel
  set to a great length is drawn smaller there.
- A side panel's flat look is a bottom panel's turned a quarter clockwise:
  its shine along the band's right side, a slab's depth along its left, and
  a picture's relief lit from the screen's top right.
- Icons > Size on an edge panel or bar stops at the panel's thickness less
  8 in Panel Studio only: a preset or a saved profile that sets both keeps
  its own pair.
- On a flat or baked free panel Grid keeps its popup beside the folder. On a
  tilted baked ring a neighbouring icon can stand on that side and the popup
  covers it; the anchoring test records it (one of five positions on the
  baked ring). Along the dock steps a little further out of a tilted dock
  where a child would otherwise stand on one of its icons.
- Badges and task progress appear only where the session reports them.

## 3D editing

3D is available for free panels with a ring, circle, ellipse, polygon
(triangle to octagon, or 3 to 12 sides), star, Möbius strip or radial layout:
Arch Dock builds the platform in that exact shape, in the colours of the panel's look. Arcs,
semicircles and fans stay flat unless their theme ships its own 3D platform
(the built-in orange arc does); a theme's own platform keeps its fixed shape. No built-in Panel Preset is labelled 3D: preset
compatibility and preset preview cards resolve through the theme catalogue,
which does not carry the generic 3D platform, so such a preset could only show
its fallback. Apply a preset, then enable 3D on the Panels > 3D page.

Panels > Appearance lists Flat decorations and Platform decorations separately.
Turning Platform presentation off restores the complete previous flat look.
Native platforms have their own Panelpaper and colour there, and a Reset
material action. Bend folds supported numerical platforms with their icons
anchored to the surface; fixed perspective artwork cannot fold and explains
that on the page. Procedural materials preserve texture under tint and opacity.
Sparkle defaults to zero; only Crystal and Plasma offer its intensity control.

On the desktop gizmo, the X and Y rings tilt the platform with vertical and
horizontal drags rather than by following the ring, which stays reliable when
a ring is seen edge-on; the white ring follows the pointer around its centre.
Dragging the platform itself turns it (across) and tilts it (up and down). An
arrow seen end-on cannot follow the pointer, so it moves with vertical drags
and the gizmo says so.
Scene position moves the platform within the panel's own area, which is sized
for the platform, so the room to move is small at full scale. Nothing drawn
is cut at the panel's box any more: the 3D view grows past it as far as the scene reaches, up to the screen's size,
at the cost of rendering the larger area; beyond about 2048 pixels across
(as many times more as the display is scaled, up to 4096) it is drawn at a
lower resolution and scaled.

## Hardware evidence

The verified private matrices use native KWin/Plasma Wayland, virtual outputs
and the host Radeon 610M GPU. The recorded host has one connected physical
display. Physical second-monitor plug/unplug, connector/scanout, another GPU
and owner-desktop observations have not been executed by these private tests.

Virtual output removal and fractional-scale checks do not close those physical
cells. Their exact target commands and observation requirements are retained
in [PLATFORM_MATRIX.md](PLATFORM_MATRIX.md#physical-cells-not-executed).
Mandatory unverified release cells remain open.
These unexecuted physical observations are release boundary **R-01**.

Two TASK-0044 private PlasmaShell processes faulted in native Mesa workers
during final disposal after live assertions. The precise internal fault
mechanism remains unproved. The verified fixture uses the existing stop/reap
helper with SIGKILL for final disposable PlasmaShell teardown; ordinary
in-session restart checks retain SIGTERM. Its affected regressions passed,
and both task-owned dumps were removed under owner authorization. This is a
fixture-disposal observation, not physical-desktop acceptance.
Under **R-03**, the teardown change is a verified test-harness mitigation;
later passing fixture behavior does not prove the underlying native fault
eliminated. The historical failures remain part of the evidence.

## Recovery and removal

Configuration restore is data-only. A pending profile-host recovery journal
must be resolved through the existing profile transaction; configuration
restore cannot bypass it. Recovery commands refuse a conflicting live service.
Backups are bounded and exclude installed built-ins, generated caches and
scripts or programs; a symbolic link is refused. See
[configuration recovery](INSTALL.md#configuration-recovery).

A profile holds the panels that are on the desktop when it is created or
saved: native panels always, a free panel only while the backend has
verified its widget. A panel its owner has just removed in Plasma is left
out, also while Plasma can still undo the removal; undone after a profile
was applied, Plasma's old widget is a second copy of the panel. Detached
free panel records are not captured. Apply
Profile creates at most four free panels at once and refuses otherwise
(`profile-creates-too-many-free-panels`); a profile saved before 0.1.1-19
may hold every record the registry had and needs one Save Current to
Profile with the wanted panels on the desktop. Arch Dock removes detached
records by itself; their settings stay under **Removed panels** on Panel
Studio's Panels page, where **Bring back** adds the panel again.

A free panel whose desktop widget has disappeared from Plasma keeps its
settings; once it has been missing for at least half a minute, Arch Dock puts
it back on the desktop by itself, where it stood. It tries this once for each
start of Plasma: one lost again, or one Plasma refused, comes back after Plasma
or Arch Dock is started again.
Why widgets disappear from a desktop is not always recorded by Plasma; a
desktop layout change or a removed widget are known causes.

Package removal preserves user data and does not rewrite personal Plasma
records. Cancel auditions and remove managed panels through their verified
removal actions before uninstalling the applet package. Follow
[the uninstall route](INSTALL.md#uninstall).

## Updates

- Updates come only from Arch Dock's releases on GitHub, and need internet. A
  package file can always be installed by hand instead
  ([Upgrade](INSTALL.md#upgrade)).
- The Update button updates only Arch Dock. It refuses an update that needs
  newer system parts than the system has, and asks for a system update
  (`sudo pacman -Syu`) first.
- Other accounts on the same PC keep running the old version until they press
  **Restart Arch Dock** or log in again.
- Updates are signed with one project key, which has no expiry and cannot be
  revoked. If it is lost or stolen, every PC needs one install by hand of a
  build that trusts a new key.

## Versioning and licensing

The application version is `0.1.1`; [current state](CURRENT_STATE.md) records
the current Arch package candidate and verification status. Its proposed
`v0.1.1` tag/publication require separate authorization. Historical `v0.1.0`
remains at `c3b3a0b7771b313c45f843f49a503b45b0d1ada0`, and its
[GitHub prerelease](https://github.com/aivars11232/Arch-Dock/releases/tag/v0.1.0)
was published under separate owner authorization. It is not a final/stable/latest
release. Under **R-02**, the earlier tag/publication occurred and the owner has
now selected GPL-3.0-or-later for original project work. The historical tag and
six current assets remain unchanged; the next candidate carries the selection.

The original published source archive recorded a precommit HEAD rather than
the tag target. [Current state](CURRENT_STATE.md) records the RC-01 correction.
Official normalized release source must reproduce from the exact clean tag
checkout, including canonical Git modes, normalized ownership and tar/gzip
metadata. All four generated artifacts must match regeneration byte-for-byte,
including recipe commands/dependencies and checksum receipts. The
[tagged release verification route](INSTALL.md#tagged-release-source) enforces
that boundary. Approved working-tree exports remain valid developer inputs,
but cannot substitute for a verified tagged release archive.

Original Arch Dock work is GPL-3.0-or-later unless a component states a separate
license; [LICENSE](../LICENSE) contains the official GPL text. The package also
records MIT for its separately declared components and ships their notice.
Unknown-rights references remain NOASSERTION/non-installable and outside
relicensing. [The licensing matrix](../packaging/LICENSING.md) records the scope
and each original asset's provenance reason.

## Verification provenance

Under **R-04**, checks run by the implementation/correction agent are local
regression or candidate verification, not an independent audit of its own
changes. The supplied independent findings retain their original provenance;
independent closure review requires a separately performed review.
