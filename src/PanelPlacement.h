#pragma once

#include <QList>
#include <QString>

#include <optional>

// Where a native edge panel sits: its screen, edge, alignment, offset,
// thickness, length and visibility, as Plasma's panel settings need them.
// normalizeNativePanelPlacement turns a saved or requested placement into
// one Plasma can apply, or into the issues that stop it; the edge helpers
// work out the space panels on the same edge leave each other.
namespace ArchDock
{
inline constexpr int kNativePanelMinimumDimension = 48;
inline constexpr int kNativePanelMaximumDimension = 4096;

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
    int maximumLength = kNativePanelMaximumDimension;
    int fixedLength = 720;
    int floatingMargin = 0;
    NativePanelVisibilityMode visibilityMode = NativePanelVisibilityMode::Always;
    NativePanelReservedSpace reservedSpace = NativePanelReservedSpace::Automatic;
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
    int maximumLength = kNativePanelMaximumDimension;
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
// length along the edge, and the corner it stands at.
struct EdgePanel
{
    QString id;
    QString edge;
    int screenIndex = -1;
    int thickness = 0;
    bool visible = false;
    int length = 0;
    EdgeEnd end = EdgeEnd::Middle;
};

// The room switched-on panels take across an edge of a screen: 8 px, plus
// the thickness and 8 px more of each.
int edgeReserve(const QList<EdgePanel> &panels, const QString &edge, int screenIndex);
// Arch Dock's usual place along its edge for `panelId`: 8 px in from the
// corner it stands at, plus the length and 8 px more of each switched-on
// panel listed before it at that corner of the same edge and screen. A
// centred panel, or one not listed, is at 8 px.
int edgeOffset(const QList<EdgePanel> &panels, const QString &panelId);
}
