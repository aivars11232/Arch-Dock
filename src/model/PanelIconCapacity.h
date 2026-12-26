#pragma once

#include <QString>

#include <optional>

namespace ArchDock
{
struct PanelDefinition;

// How many icons a panel's shape holds side by side. Each icon's slot is its
// own size and a 16 pixel gap - the gap between the icons of a Plasma
// panel, kept at every icon size, so bigger icons fit fewer. A ring, an
// ellipse or a polygon holds its outline's length in slots, an open arc one
// more, a star the length of its outline, a Möbius band two fewer than its
// length holds, for the gaps where its loops cross. A row, a grid or a spiral
// grows with its icons and has no limit (nullopt). An open path with a
// decoration's hilt in its middle holds no more than stand on either side of
// the hilt, side by side. The layout's scale changes the icons and
// the radius alike, so the count does not depend on it. `seen` is how much of
// its track the icons get as drawn (a 3D panel's tilt shortens it), 1 for a
// panel drawn at its own size.
inline constexpr int panelIconGap = 16;
// The most icons that can be put on a panel along a screen edge: its row is
// drawn smaller where the edge is too short for it, and with more they would
// become too small to tell apart. Its widgets do not count, nor does an open
// application that is not pinned.
inline constexpr int edgePanelIconLimit = 20;

[[nodiscard]] std::optional<int> panelIconCapacity(const QString &layout, int radius,
                                                   int iconSize, int polygonSides,
                                                   double stretchX = 1, double stretchY = 1,
                                                   double seen = 1);
// The least radius at which `count` icons of `iconSize` fit `layout`, and
// the largest icon size up to which they fit at `radius`; nullopt where the
// layout has no limit or nothing fits.
[[nodiscard]] std::optional<int> panelMinimumRadius(const QString &layout, int count,
                                                    int iconSize, int polygonSides,
                                                    double stretchX = 1, double stretchY = 1,
                                                    double seen = 1);
[[nodiscard]] std::optional<int> panelMaximumIconSize(const QString &layout, int count,
                                                      int radius, int polygonSides,
                                                      double stretchX = 1, double stretchY = 1,
                                                      double seen = 1);
// How many icons the panel as it is may hold: what its shape has room for, or
// on an edge panel edgePanelIconLimit.
[[nodiscard]] std::optional<int> panelIconCapacity(const PanelDefinition &definition, double seen = 1);
// The limits for a panel as it is: its layout, its icons and on a 3D panel
// its stretch.
[[nodiscard]] std::optional<int> panelMinimumRadius(const PanelDefinition &definition, double seen = 1);
[[nodiscard]] std::optional<int> panelMaximumIconSize(const PanelDefinition &definition, double seen = 1);
// Whether a panel decoration has a launcher seat, which one icon can sit in
// instead of in the row (`launcher` in DecorationCatalogue.js).
[[nodiscard]] bool decorationHasSeat(const QString &decoration);
// Whether a decoration is a blade of light coming out of a hilt (`hilt` in
// DecorationCatalogue.js): a panel wearing it closes into that hilt.
[[nodiscard]] bool decorationHasHilt(const QString &decoration);
// How far a blade's hilt in the middle of the panel reaches either way, in
// half-widths of the band; 0 for a decoration with none there (`hilt` in
// DecorationCatalogue.js, at "middle": its `mouth`).
[[nodiscard]] double decorationHiltReach(const QString &decoration);
// Whether a decoration is a branch or a vine that a bar's icons hang from
// (`hanging` in DecorationReach.js): the bar is made deep enough for them.
[[nodiscard]] bool decorationHangsIcons(const QString &decoration);
// How many icons a panel's shape has to hold: its own entries, less the one
// in the decoration's seat of a free panel. An edge panel's limit counts
// every icon.
[[nodiscard]] int panelIconCount(const PanelDefinition &definition);
// Why a change from `before` to `after` leaves the panel's icons less room
// than they need, or nullopt when it does not. A change may not make a panel
// smaller or its icons bigger than its own icons fit, nor send the icon in
// its decoration's seat back to a full row; a panel that already held more
// keeps them, and may only be given more room. Each is measured
// with its own `seen`.
[[nodiscard]] std::optional<QString> panelIconRoomRefusal(const PanelDefinition &before,
                                                          const PanelDefinition &after,
                                                          double seenBefore = 1, double seenAfter = 1);
// Grows `after`'s radius to the least its icons fit at, where a change from
// `before` would leave them too little room (a look with bigger icons, or an
// icon leaving the decoration's seat).
void growPanelToFitIcons(const PanelDefinition &before, PanelDefinition &after,
                         double seenBefore = 1, double seenAfter = 1);
}
