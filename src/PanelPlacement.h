#pragma once

#include <QList>
#include <QString>

#include <limits>
#include <optional>

// Where a native edge panel sits: its screen, edge, alignment, offset,
// thickness, length and visibility, as Plasma's panel settings need them.
// normalizeNativePanelPlacement turns a saved or requested placement into
// one Plasma can apply, or into the issues that stop it; the edge helpers
// work out the space panels on the same edge leave each other.
namespace ArchDock
{
inline constexpr int kNativePanelMinimumDimension = 48;
// The longest, the thickest and the furthest along its edge a panel can be
// set: past the widest screens there are, and no wider than graphics cards
// draw a window in one piece.
inline constexpr int kNativePanelMaximumDimension = 16384;
// Plasma's longer limit for a panel that fits its content: no limit in
// practice, unless its screen's side is longer still.
inline constexpr int kNativePanelFitLimit = 4096;

enum class NativePanelEdge
{
    Top,
    Bottom,
    Left,
    Right,
};

enum class NativePanelAlignment
{
    Start,
    Center,
    End,
};

enum class NativePanelLengthMode
{
    Fit,
    Fixed,
    Fill,
};

enum class NativePanelVisibilityMode
{
    Always,
    AutoHide,
    Dodge,
    Cover,
};

enum class NativePanelReservedSpace
{
    Automatic,
    Reserve,
    DoNotReserve,
};

enum class NativePlacementField
{
    ScreenStableId,
    ScreenFallbackIndex,
    Edge,
    Alignment,
    Offset,
    Thickness,
    LengthMode,
    MinimumLength,
    MaximumLength,
    FixedLength,
    FloatingMargin,
    VisibilityMode,
    ReservedSpace,
};

enum class NativePlacementIssueKind
{
    ValidationError,
    UnsupportedRequest,
};

enum class NativePlacementIssueCode
{
    UnknownAlias,
    OutOfRange,
    ConflictingValues,
    MinimumExceedsMaximum,
    FixedLengthOutsideRange,
    CapabilityUnavailable,
};

struct NativePanelScreenTarget
{
    QString stableId;
    int fallbackIndex = 0;
};

struct NativePanelPlacement
{
    NativePanelScreenTarget screen;
    NativePanelEdge edge = NativePanelEdge::Bottom;
    NativePanelAlignment alignment = NativePanelAlignment::Center;
    int offset = 0;
    int thickness = 76;
    NativePanelLengthMode lengthMode = NativePanelLengthMode::Fixed;
    int minimumLength = kNativePanelMinimumDimension;
    int maximumLength = kNativePanelFitLimit;
    int fixedLength = 720;
    int floatingMargin = 0;
    NativePanelVisibilityMode visibilityMode = NativePanelVisibilityMode::Always;
    NativePanelReservedSpace reservedSpace = NativePanelReservedSpace::Automatic;
    // Set to a length, it grows with its icons: Plasma gets its two length
    // limits (the length set for it, and the free room ahead of it) and
    // shows it as long as its icons need between them.
    bool growsWithContent = false;
    // Whether its decoration needs it thicker is not known yet: a panel
    // Plasma holds thicker than `thickness` is left so, a thinner one is
    // given it.
    bool thickerStays = false;
};

struct NativePanelPlacementRequest
{
    QString screenStableId;
    int screenFallbackIndex = 0;
    QString edge;
    QString alignment;
    int offset = 0;
    int thickness = 76;
    QString lengthMode;
    std::optional<bool> dynamicLength;
    int minimumLength = kNativePanelMinimumDimension;
    int maximumLength = kNativePanelFitLimit;
    int fixedLength = 720;
    int floatingMargin = 0;
    QString visibilityMode;
    QString reservedSpace;
};

struct NativePlacementCapabilities
{
    bool supportsFloatingMargin = false;
    bool supportsReservedSpace = false;
};

struct NativePlacementIssue
{
    NativePlacementField field = NativePlacementField::Edge;
    NativePlacementIssueKind kind = NativePlacementIssueKind::ValidationError;
    NativePlacementIssueCode code = NativePlacementIssueCode::UnknownAlias;
};

struct NativePanelPlacementResult
{
    std::optional<NativePanelPlacement> placement;
    QList<NativePlacementIssue> issues;

    [[nodiscard]] bool isValid() const;
    [[nodiscard]] bool isSupported() const;
};

[[nodiscard]] NativePanelPlacement defaultNativePanelPlacement();
[[nodiscard]] NativePanelPlacementResult normalizeNativePanelPlacement(
    const NativePanelPlacementRequest &request,
    const NativePlacementCapabilities &capabilities = {});

// The corner of its edge a panel stands at: the first (left, or the top of
// a side edge), the last (right, or the bottom), or neither (centred).
enum class EdgeEnd
{
    First,
    Middle,
    Last,
};

// The corner a panel aligned `alignment` (however its settings spell it)
// stands at on `edge`. A bar starts at the first corner; Plasma stands a
// panel it holds on a side edge with its start at the bottom, the last
// corner. Centred, or on an edge or alignment not known: neither.
[[nodiscard]] EdgeEnd edgeEnd(const QString &edge, const QString &alignment, bool bar);

// An edge panel as the usual place counts it: its thickness, its saved
// length along the edge, and the corner it stands at; and whether it fills
// its edge.
struct EdgePanel
{
    QString id;
    QString edge;
    int screenIndex = -1;
    int thickness = 0;
    bool visible = false;
    int length = 0;
    EdgeEnd end = EdgeEnd::Middle;
    bool fills = false;
};

// The room switched-on panels take across an edge of a screen: 8 px, plus
// the thickness and 8 px more of each.
int edgeReserve(const QList<EdgePanel> &panels, const QString &edge, int screenIndex);
// Arch Dock's usual place along its edge for `panelId`: 8 px in from the
// corner it stands at, plus the length and 8 px more of each switched-on
// panel listed before it at that corner of the same edge and screen. A
// centred panel, or one not listed, is at 8 px.
int edgeOffset(const QList<EdgePanel> &panels, const QString &panelId);

// A stretch along an edge, counted from the edge's first corner (the left,
// or the top of a side edge): where it starts and how long it is.
struct EdgeSpan
{
    int start = 0;
    int length = 0;

    [[nodiscard]] int end() const
    {
        return start + length;
    }
};

// Another panel's window by an edge: where it stands along the edge, and how
// far from the screen's edge it begins and ends. It stands in a panel's strip
// where it begins nearer the screen's edge than the panel's window ends, and
// ends further from it than the panel's window begins.
struct EdgeWall
{
    EdgeSpan along;
    int clearance = 0;
    int reach = std::numeric_limits<int>::max();
};

// Where Plasma was last asked to stand a panel: the corner its offset counts
// from (neither for a panel in the middle) and the offset.
struct EdgeWritten
{
    EdgeEnd at = EdgeEnd::Middle;
    int offset = 0;
};

// A switched-on panel along one edge of a screen, as the edge's plan counts
// it. Lengths are the lengths of its window, as Plasma's limits count them.
struct EdgePlanPanel
{
    QString id;
    EdgeEnd end = EdgeEnd::Middle;
    // A panel that grows with its icons: one with a length of its own that
    // Plasma holds. Any other stands where it stands.
    bool grows = false;
    // The length set for it: the shortest a growing panel gets.
    int setLength = 0;
    // The length its icons need; 0 where not known yet.
    int wantedLength = 0;
    // Its own Offset: further from its corner than its usual place, or
    // below zero, nearer.
    int ownOffset = 0;
    // Its size across the edge, and how far from the screen's edge KWin
    // shows it: past another panel that keeps room there.
    int depth = 0;
    int clearance = 0;
    // The length a panel that does not grow shows; 0 where not known.
    int shownLength = 0;
    // Where KWin shows it along the edge, where known.
    std::optional<EdgeSpan> frame;
    // Where Plasma was last asked to stand it, where known.
    std::optional<EdgeWritten> written;
};

// A panel's place in its edge's plan. For a panel that grows: the corner
// Plasma is asked to count its offset from (neither for one left in the
// middle), the offset, and Plasma's two length limits for it. For every
// panel: its offset from its corner, its usual place there (where it stands
// with no Offset of its own: 8 px, plus the planned length and 8 px more of
// each panel before it at that corner; 8 px in the middle) and the stretch
// it is planned to take.
struct EdgePlanEntry
{
    QString id;
    bool grows = false;
    EdgeEnd at = EdgeEnd::Middle;
    int offset = 0;
    int usual = 0;
    int minimumLength = 0;
    int maximumLength = 0;
    EdgeSpan span;
};

// Where the switched-on panels along one edge of a screen `side` px long
// stand, in the order they are listed. A panel that grows stands at its
// usual place plus its own Offset, gets the length set for it as Plasma's
// shorter limit and the free room ahead of it as the longer one, so Plasma
// makes it as long as its icons need. Where its icons need more room than
// lies ahead, it moves back into the free room behind it, as far as it
// needs; with no free room left it is as long as the room. It keeps 8 px
// from the screen's far end and from every other panel and window in its
// strip; a panel listed after it at the same corner moves along past it,
// one at another corner keeps the room for the length set for it. A panel
// in the middle that cannot stay centred moves out of the middle and is
// asked for at the first corner. A panel that does not grow stands where
// KWin shows it, or at its usual place at the length it shows.
[[nodiscard]] QList<EdgePlanEntry> planEdge(int side,
                                            const QList<EdgePlanPanel> &panels,
                                            const QList<EdgeWall> &walls);
}
