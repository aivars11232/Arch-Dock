# Looks and light (23 December 2026)

Work on how panels, stands, icons and light are drawn, done after the
edge-panel list (`EDGE-PANEL-FIXES-2026-11.md`) for the same update. Every
visible change was shown to the owner before and after, and approved.

## 1. 3D decorations and holograms: all parts, their glow, the picked colours

**What was wrong.** In 3D eleven decorations missed their round parts, as
the hull's arms. A holographic panel, its decoration and its stands did not
glow, whatever Glow intensity, reach and colour said. A decoration of the
same size as the last one kept that one's colours.

**Causes.** Round parts drawn by their outline alone were taken for tubes
and left out. A hologram is never brighter than white, and only brighter
light spreads into a glow in 3D. Qt Quick 3D makes a texture's smaller
copies only when it creates the texture.

**What changed.** Round parts are built like every other part. Holograms
send their light into the glow by themselves. A texture's smaller copies
are made with every new picture.

**Verified.** Four new tests fail on the code before. Light measured round
the shapes on the owner's graphics card, with glow off and on: panel 1,604
and 6,042, decorated panel 822 and 2,441, stands 415 and 14,566, stands on
a holographic panel 344 and 11,556. After a red decoration a green one had
5,205 of 5,205 points in the wrong colour before, none now.

## 2. The glow of Arch Dock's own bars

**What was wrong.** A bar's window ended where the bar does, so its glow
was cut there in a straight line.

**What changed.** The window has room for the glow, up to the ends of the
screen, and lets clicks through there.

## 3. The first panel of a new installation

**What was wrong.** The first start put Arch Dock's panel at the bottom,
where Plasma's own panel stands, though every later panel is refused there.

**What changed.** The first panel takes the top edge, else the right, else
the left, whichever Plasma leaves free.

## 4. Plasma blades open hilt first

**What changed.** A hidden edge panel or bar wearing a plasma blade shows
its hilt for a moment, then the blade shoots out of it with the icons on
it: flat, in 3D and as a hologram, on every edge. A bar's widgets keep
their places and appear as the light passes them. Application icons no
longer stand on a hilt; widgets and the application menu may, and the menu
stands in the middle of the hilt's end piece. The twin blade's hilt is dark
metal; the light under it shone through before.

## 5. Icons upright, stands level

**What was wrong.** On a tilted 3D panel icons leaned to one side the
further they stood from its middle, and stands lay on the panel at every
tilt, so that they looked like coins from above. In holograms and in glass
the picture was upside down. Small stands and far icons were grainy.

**What changed.** Every icon is drawn as it is seen straight on; only its
size follows its distance. Stands lie level under their icons, and flatten
with the tilt of an edge panel. Pedestals > Stand facing > On panel brings
the earlier look back.

**Verified.** New tests, 25 checks on the owner's graphics card, and
pictures of rings, bubbles, edge panels, folders and Möbius strips at many
tilts.

## 6. The glow and the graphics driver

**What was wrong.** On some graphics drivers white clouds stood over a
glowing 3D panel. A panel whose glow went off and on again could come back
wholly white, until Plasma was started again.

**Causes.** Qt's materials divide an item picture's colour by its opacity,
and where the picture is clear that is not a number; the glow spread it. Qt
Quick 3D 6.12 also files finished drawing pipelines by the address of their
shader and keeps them when the shader is gone, so the glow made next could
be drawn with the wrong one of its steps.

**What changed.** Arch Dock draws flat icons and tile cards on 3D panels
with its own material, the same as Qt's to within 3 of 255 steps. The steps
of the glow share one shader.

**Verified.** The checks that failed on a machine that draws in software
pass there and on the owner's graphics card.

## 7. Reflections, a hologram's glow, the light of a stand

**What was wrong.** With a glow the scene's lamps were mirrored in smooth
surfaces as small dots of light, and Reflections did not reach every
surface. Glow intensity of a holographic icon rose in jumps and washed out
the drawing. At Medium quality a dark line ran across projector stands.

**What changed.** Reflections (Icons > Appearance) is one switch that
nothing else affects: on, everything that can mirrors softly; off, nothing
does. Glow intensity raises a hologram's light steadily, with the icon's
drawing visible in it. The line is gone and the light's rays are smoother.

**Verified.** Three new tests fail on the code before.

## 8. Less work for the graphics card, the processor and the memory

Nothing here lowers the picture's quality; the pictures before and after
are the same.

- The glow of 3D panels reads far fewer points for each pixel, and makes
only the steps its reach asks for. The table gives the graphics card's work
for one picture, in millions of its clock steps, and the pictures a second
while everything moves without a pause, on the owner's PC (Radeon 610M, a
ring 420 px wide with holographic icons, 24 December).

| 3D ring | 0.1.1-56 | now | a second, 0.1.1-56 | a second, now |
|---|---|---|---|---|
| No glow | 8.3 | 4.6 | 59 | 60 |
| Panel glow 1 | 31.5 | 13.2 | 51 | 60 |
| Panel glow 1, widest reach | 66.4 | 28.6 | 26 | 60 |
| Glowing metal stands | 27.9 | 12.0 | 54 | 59 |

- The glow round holographic 3D panels is new in this update and costs
about as much as the panel glow in the table.
- Icons are cut into 3D shapes on a thread of their own, so that a change
of look holds Plasma up for less time.
- A 3D scene is built between frames. Endless motions share one clock that
ticks thirty times a second while the pointer is away.
- A panel takes over only the answers that differ, and is told of a change
once.
- The memory a look needs while it is built is given back. Plasma with a
holographic 3D ring of three icons keeps 242 MB of its own at rest; it was
334 MB.

## 9. The sides of 3D decorations

**What was wrong.** On a 3D panel the side walls and undersides of
decorations were one plain colour per spot; the plates, stone, wood and
lights stopped at the edge.

**Cause.** A wall's head and foot had the same place in the decoration's
pictures, so the wall was one drawn-out pixel of its edge.

**What changed.** The picture runs on over the edge and down the wall, on
stands with the panel's look too. Where an ornament stands in the middle of
the band the wall shows the edge twice instead, so that no ornament is cut
in half.

**Verified.** Every decoration looked at before and after, tilted far back;
seven checks on the owner's graphics card.

## 10. Plasma blades look like plasma

**What was wrong.** In 3D a plasma blade was a round rod of one even,
white-hot light.

**What changed.** It is a see-through column of gas in the blade's colour
with thin bright threads wandering through it, on the blade and on stands
with the panel's look. Panels > Glow turns it into a brighter light that
shines round the panel.

**Verified.** `decorationsStandAsSolids` draws the plasma blades in 3D,
`hologramsDrawAsLight` a plasma blade as a hologram and
`standsWearThePanelsDecoration` a stand in the panel's look; all pass on
the PC's graphics card. The owner approved the look on 23 December 2026, on
pictures of all five blades.
