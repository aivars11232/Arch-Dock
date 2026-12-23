#pragma once

#include "../PanelPlacement.h"
#include "../PanelVisibility.h"

#include <QList>
#include <QRect>
#include <QString>
#include <QVariantMap>

#include <functional>
#include <optional>

// Applies a native panel's placement and visibility to its Plasma panel
// containment through Plasma's scripting interface. Only a containment
// marked with the panel's ownership token is touched, and every value is
// read back, so each field reports whether Plasma really took it.
namespace ArchDock
{
enum class PlasmaPanelApplyStatus
{
    Applied,
    Unsupported,
    Failed,
};

enum class PlasmaPanelApplyFailure
{
    None,
    InvalidRequest,
    ContainmentMissing,
    OwnershipDenied,
    PropertyUnsupported,
    ScriptFailure,
    ReadbackMismatch,
    // The panel's screen is gone (switched off): nothing was read or changed.
    ScreenUnavailable,
};

struct PlasmaPanelFieldResult
{
    NativePlacementField field = NativePlacementField::Edge;
    PlasmaPanelApplyStatus status = PlasmaPanelApplyStatus::Failed;
    QString requestedValue;
    std::optional<QString> actualValue;
    std::optional<QString> hostValue;
    PlasmaPanelApplyFailure failure = PlasmaPanelApplyFailure::ScriptFailure;
};

struct PlasmaPanelPlacementApplyResult
{
    bool ownershipVerified = false;
    QList<PlasmaPanelFieldResult> fields;
    QString status = QStringLiteral("failed");
    QString errorCode = QStringLiteral("invalid-result");
    QVariantMap savedIntent;
    QVariantMap hostState;
    bool rollbackAttempted = false;
    bool rollbackSucceeded = false;
    QString rollbackErrorCode;

    [[nodiscard]] bool success() const;
    [[nodiscard]] bool allApplied() const;
    [[nodiscard]] bool hasUnsupported() const;
    [[nodiscard]] QVariantMap toVariantMap() const;
};

struct PlasmaPanelVisibilityApplyResult
{
    bool ownershipVerified = false;
    QString requestedHostMode;
    bool requestedTemporaryHidden = false;
    std::optional<QString> actualHostMode;
    std::optional<bool> actualTemporaryHidden;
    QString status = QStringLiteral("failed");
    QString errorCode = QStringLiteral("invalid-result");
    bool rollbackAttempted = false;
    bool rollbackSucceeded = false;
    QString rollbackErrorCode;

    [[nodiscard]] bool success() const;
    [[nodiscard]] QVariantMap toVariantMap() const;
};

// Where Plasma holds a panel now: what Plasma's own edit mode and panel
// settings change of it, and the screen it is on. Its place along the edge
// and its length are there only where Plasma could say them (empty or not
// known otherwise).
struct PlasmaPanelHostSettings
{
    QString edge;      // top, bottom, left or right
    int thickness = 0; // Plasma's panel height, which is its thickness
    QString hiding;    // none, autohide, dodgewindows or windowsgobelow
    int screen = -1;   // the screen Plasma shows it on (-1: not known)
    QString alignment;              // start, center or end of its edge
    std::optional<int> offset;      // Plasma's offset along the edge
    QString lengthMode;             // fit, fixed or fill
    std::optional<int> shownLength; // how long Plasma shows it, in pixels
    // Plasma's own shortest and longest length for the panel, as it holds
    // them. Unlike the shown length, these do not grow by the room Plasma's
    // edit mode adds for its configure button. A person's drag on Plasma's
    // ruler moves them, and so does the ruler itself as the panel leaves the
    // middle of its edge or comes back to it.
    std::optional<int> minimumLength;
    std::optional<int> maximumLength;

    bool operator==(const PlasmaPanelHostSettings &) const = default;
};

using PlasmaPanelScriptExecutor = std::function<std::optional<int>(const QString &)>;
using PlasmaPanelPersistence = std::function<bool()>;

[[nodiscard]] QString nativePlacementFieldName(NativePlacementField field);
[[nodiscard]] QString plasmaPanelApplyFailureName(PlasmaPanelApplyFailure failure);

class PlasmaPanelAdapter final
{
public:
    explicit PlasmaPanelAdapter(PlasmaPanelScriptExecutor executor);

    [[nodiscard]] PlasmaPanelPlacementApplyResult applyPlacement(
        int containmentId,
        const QString &panelId,
        const QString &ownershipToken,
        const NativePanelPlacement &placement,
        PlasmaPanelPersistence persist = {}) const;

    [[nodiscard]] PlasmaPanelVisibilityApplyResult applyVisibility(
        int containmentId,
        const QString &panelId,
        const QString &ownershipToken,
        PlasmaPanelHidingMode hidingMode,
        bool temporaryHidden,
        PlasmaPanelPersistence persist = {}) const;

    // Where Plasma holds the panel now, read without changing anything; none
    // when its edge, thickness or hiding cannot be read (the panel missing
    // or not this panel's, its screen gone, a value Plasma does not have).
    // Its screen, its place along its edge and the length Plasma shows are
    // each left not known where Plasma cannot say them. Windows go below is
    // told from Always visible by Plasma's stored panel settings.
    [[nodiscard]] std::optional<PlasmaPanelHostSettings> readHostSettings(
        int containmentId,
        const QString &panelId,
        const QString &ownershipToken) const;

    // Makes Plasma decide again whether the panel keeps room for itself on
    // the screen, which it does as a panel's hiding changes: an Always
    // visible panel is set to another hiding and back in one script, so
    // nothing is drawn in between. False where nothing was asked: the panel
    // hides, windows go below it, or it is not this panel's.
    [[nodiscard]] bool decideRoomAgain(
        int containmentId,
        const QString &panelId,
        const QString &ownershipToken) const;

    // How long Plasma would show the panel now were its two length limits
    // `least` and `most`, all else as Plasma holds it: read without changing
    // anything, and none where Plasma cannot say it.
    [[nodiscard]] std::optional<int> readShownLengthWithin(
        int containmentId,
        const QString &panelId,
        const QString &ownershipToken,
        int least,
        int most) const;

    // The edges of a screen where a panel of Plasma's own stands ("top",
    // "bottom", "left", "right"), whatever its hiding: every Plasma panel
    // there that does not carry Arch Dock's mark. Read without changing
    // anything, and none where Plasma cannot say it.
    // `plasmaScreen` is Plasma's number for the screen (screenShowing).
    [[nodiscard]] std::optional<QStringList> edgesOfPlasmasOwnPanels(int plasmaScreen) const;

    // Plasma's number for the screen that covers `area` of the desktop, as
    // its panels' `screen` counts them: in Plasma's own order, the primary
    // one first, which need not be Qt's. None where no screen of Plasma's
    // covers just that, or Plasma cannot say it.
    [[nodiscard]] std::optional<int> screenShowing(const QRect &area) const;

private:
    PlasmaPanelScriptExecutor m_executor;
};
}
