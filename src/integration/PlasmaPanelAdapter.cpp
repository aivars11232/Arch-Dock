// The Plasma scripts that apply and read back native panel placement and
// visibility.
#include "PlasmaPanelAdapter.h"
#include "PlasmaPanelScreenGuard.h"

#include <QDebug>
#include <QVariantList>

#include <algorithm>
#include <utility>

namespace ArchDock
{
namespace
{
constexpr int kContainmentMissing = -1000;
constexpr int kOwnershipDenied = -1001;
constexpr int kPropertyUnsupported = -1002;
constexpr int kScriptFailure = -1003;
constexpr int kUnrecognizedReadback = -1004;
constexpr int kScreenUnavailable = kPlasmaPanelScreenUnavailable;
// The lowest and highest of the numbers the scripts answer with when they fail.
constexpr int kLowestFailureReply = std::min({kContainmentMissing, kOwnershipDenied,
    kPropertyUnsupported, kScriptFailure, kUnrecognizedReadback, kScreenUnavailable});
constexpr int kHighestFailureReply = std::max({kContainmentMissing, kOwnershipDenied,
    kPropertyUnsupported, kScriptFailure, kUnrecognizedReadback, kScreenUnavailable});

QString plasmaScriptStringLiteral(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('\''), QStringLiteral("\\'"));
    escaped.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
    escaped.replace(QLatin1Char('\r'), QStringLiteral("\\r"));
    escaped.replace(QChar(0x2028), QStringLiteral("\\u2028"));
    escaped.replace(QChar(0x2029), QStringLiteral("\\u2029"));
    return QLatin1Char('\'') + escaped + QLatin1Char('\'');
}

QString edgeName(NativePanelEdge edge)
{
    switch (edge)
    {
    case NativePanelEdge::Top:
        return QStringLiteral("top");
    case NativePanelEdge::Bottom:
        return QStringLiteral("bottom");
    case NativePanelEdge::Left:
        return QStringLiteral("left");
    case NativePanelEdge::Right:
        return QStringLiteral("right");
    }
    return {};
}

QString edgeName(int rawEdge)
{
    switch (rawEdge)
    {
    case 0:
        return QStringLiteral("top");
    case 1:
        return QStringLiteral("bottom");
    case 2:
        return QStringLiteral("left");
    case 3:
        return QStringLiteral("right");
    default:
        return {};
    }
}

int edgeValue(NativePanelEdge edge)
{
    switch (edge)
    {
    case NativePanelEdge::Top:
        return 0;
    case NativePanelEdge::Bottom:
        return 1;
    case NativePanelEdge::Left:
        return 2;
    case NativePanelEdge::Right:
        return 3;
    }
    return -1;
}

bool verticalEdge(int rawEdge)
{
    return rawEdge == 2 || rawEdge == 3;
}

QString alignmentName(NativePanelAlignment alignment)
{
    switch (alignment)
    {
    case NativePanelAlignment::Start:
        return QStringLiteral("start");
    case NativePanelAlignment::Center:
        return QStringLiteral("center");
    case NativePanelAlignment::End:
        return QStringLiteral("end");
    }
    return {};
}

int alignmentValue(NativePanelAlignment alignment, bool vertical)
{
    switch (alignment)
    {
    case NativePanelAlignment::Start:
        return vertical ? 2 : 0;
    case NativePanelAlignment::Center:
        return 1;
    case NativePanelAlignment::End:
        return vertical ? 0 : 2;
    }
    return -1;
}

QString plasmaAlignmentName(int rawAlignment)
{
    switch (rawAlignment)
    {
    case 0:
        return QStringLiteral("left");
    case 1:
        return QStringLiteral("center");
    case 2:
        return QStringLiteral("right");
    default:
        return {};
    }
}

QString lengthModeName(NativePanelLengthMode mode)
{
    switch (mode)
    {
    case NativePanelLengthMode::Fit:
        return QStringLiteral("fit");
    case NativePanelLengthMode::Fixed:
        return QStringLiteral("fixed");
    case NativePanelLengthMode::Fill:
        return QStringLiteral("fill");
    }
    return {};
}

int lengthModeValue(NativePanelLengthMode mode)
{
    switch (mode)
    {
    case NativePanelLengthMode::Fit:
        return 0;
    case NativePanelLengthMode::Fixed:
        return 1;
    case NativePanelLengthMode::Fill:
        return 2;
    }
    return -1;
}

QString plasmaLengthModeName(int rawMode)
{
    switch (rawMode)
    {
    case 0:
        return QStringLiteral("fit");
    case 1:
        return QStringLiteral("custom");
    case 2:
        return QStringLiteral("fill");
    default:
        return {};
    }
}

// A panel's edge and screen are read and set without its stored settings;
// everything else waits while its screen is gone (PlasmaPanelScreenGuard.h).
QString placementScript(int containmentId,
                        const QString &panelId,
                        const QString &ownershipToken,
                        const QString &operationBody,
                        bool needsScreen = true)
{
    const QString screenCheck = needsScreen
        ? QStringLiteral("if %1 { return %2; }").arg(plasmaPanelScreenGone()).arg(kScreenUnavailable)
        : QString();
    return QStringLiteral(
        "var result = (function() {"
        "try {"
        "var panel = panelById(%1);"
        "if (!panel) { return %2; }"
        "panel.currentConfigGroup = ['ArchDock'];"
        "if (panel.readConfig('ownerToken', '') !== %3 || "
        "panel.readConfig('panelId', '') !== %4) { return %5; }"
        "%8"
        "%6"
        "} catch (error) { return %7; }"
        "})();"
        "print('ARCHDOCK_RESULT:' + String(result));")
        .arg(containmentId)
        .arg(kContainmentMissing)
        .arg(plasmaScriptStringLiteral(ownershipToken))
        .arg(plasmaScriptStringLiteral(panelId))
        .arg(kOwnershipDenied)
        .arg(operationBody)
        .arg(kScriptFailure)
        .arg(screenCheck);
}

QString edgeScript(int containmentId,
                   const QString &panelId,
                   const QString &ownershipToken,
                   std::optional<int> rawValue)
{
    QString mutation;
    if (rawValue.has_value())
    {
        mutation = QStringLiteral("panel.location = %1;")
                       .arg(plasmaScriptStringLiteral(edgeName(*rawValue)));
    }
    const QString body = QStringLiteral(
        "if (typeof panel.location === 'undefined') { return %1; }"
        "%2"
        "var actual = String(panel.location).toLowerCase();"
        "if (actual === 'top') { return 0; }"
        "if (actual === 'bottom') { return 1; }"
        "if (actual === 'left') { return 2; }"
        "if (actual === 'right') { return 3; }"
        "return %3;")
        .arg(kPropertyUnsupported)
        .arg(mutation)
        .arg(kUnrecognizedReadback);
    return placementScript(containmentId, panelId, ownershipToken, body, false);
}

QString alignmentScript(int containmentId,
                        const QString &panelId,
                        const QString &ownershipToken,
                        std::optional<int> rawValue)
{
    QString mutation;
    if (rawValue.has_value())
    {
        mutation = QStringLiteral("panel.alignment = %1;")
                       .arg(plasmaScriptStringLiteral(plasmaAlignmentName(*rawValue)));
    }
    const QString body = QStringLiteral(
        "if (typeof panel.alignment === 'undefined') { return %1; }"
        "%2"
        "var actual = String(panel.alignment).toLowerCase();"
        "if (actual === 'left') { return 0; }"
        "if (actual === 'center') { return 1; }"
        "if (actual === 'right') { return 2; }"
        "return %3;")
        .arg(kPropertyUnsupported)
        .arg(mutation)
        .arg(kUnrecognizedReadback);
    return placementScript(containmentId, panelId, ownershipToken, body);
}

QString lengthModeScript(int containmentId,
                         const QString &panelId,
                         const QString &ownershipToken,
                         std::optional<int> rawValue)
{
    QString mutation;
    if (rawValue.has_value())
    {
        mutation = QStringLiteral("panel.lengthMode = %1;")
                       .arg(plasmaScriptStringLiteral(plasmaLengthModeName(*rawValue)));
    }
    const QString body = QStringLiteral(
        "if (typeof panel.lengthMode === 'undefined') { return %1; }"
        "%2"
        "var actual = String(panel.lengthMode).toLowerCase();"
        "if (actual === 'fit') { return 0; }"
        "if (actual === 'custom') { return 1; }"
        "if (actual === 'fill') { return 2; }"
        "return %3;")
        .arg(kPropertyUnsupported)
        .arg(mutation)
        .arg(kUnrecognizedReadback);
    return placementScript(containmentId, panelId, ownershipToken, body);
}

// How long Plasma shows the panel along its edge, worked out as Plasma
// itself does (PanelView::preferredSize, Plasma 6.8) from Plasma's own
// numbers: filling the edge, the whole edge; fitting its content, what its
// widgets ask for and Plasma's floating gap, no shorter than the panel is
// thick with that gap and no longer than the edge; set, the same held between
// its two length limits, the upper one stopping at the screen's end. The gap
// is Plasma's floating margin at both ends, 8 px each in its own theme. Given
// two `limits`, the length Plasma would show were its limits those, all else
// as Plasma holds it.
QString shownLengthScript(int containmentId,
                          const QString &panelId,
                          const QString &ownershipToken,
                          std::optional<std::pair<int, int>> limits = std::nullopt)
{
    const QString lowest = limits ? QString::number(limits->first) : QStringLiteral("Number(panel.minimumLength)");
    const QString highest = limits ? QString::number(limits->second) : QStringLiteral("Number(panel.maximumLength)");
    const QString body = QStringLiteral(
        "if (typeof screenGeometry !== 'function' || typeof panel.location === 'undefined' || "
        "typeof panel.lengthMode === 'undefined' || typeof panel.length === 'undefined' || "
        "typeof panel.minimumLength === 'undefined' || typeof panel.maximumLength === 'undefined' || "
        "typeof panel.offset === 'undefined' || typeof panel.height === 'undefined' || "
        "typeof panel.floating === 'undefined') { return %1; }"
        "var area = screenGeometry(panel.screen);"
        "var location = String(panel.location).toLowerCase();"
        "var side = Number(location === 'left' || location === 'right' ? area.height : area.width);"
        "var gap = panel.floating ? 16 : 0;"
        "var length = Number(panel.length);"
        "var mode = String(panel.lengthMode).toLowerCase();"
        "var lowest = %3;"
        "var highest = %4;"
        "var shown = NaN;"
        "if (mode === 'fill') { shown = side; }"
        "else if (mode === 'fit') {"
        "shown = Math.max(Number(panel.height) + gap, Math.min(side, length + gap)); }"
        "else if (mode === 'custom') {"
        "var least = Math.max(10, lowest);"
        "var most = Math.max(least, Math.min(highest, side - Number(panel.offset)));"
        "shown = Math.min(Math.max(length + gap, least), most); }"
        "if (!isFinite(shown) || Math.floor(shown) !== shown || shown <= 0) { return %2; }"
        "return shown;")
        .arg(kPropertyUnsupported)
        .arg(kUnrecognizedReadback)
        .arg(lowest, highest);
    return placementScript(containmentId, panelId, ownershipToken, body);
}

int hidingModeValue(PlasmaPanelHidingMode hidingMode)
{
    switch (hidingMode)
    {
    case PlasmaPanelHidingMode::None:
        return 0;
    case PlasmaPanelHidingMode::AutoHide:
        return 1;
    case PlasmaPanelHidingMode::DodgeWindows:
        return 2;
    }
    return -1;
}

QString hidingModeName(int rawMode)
{
    switch (rawMode)
    {
    case 0:
        return QStringLiteral("none");
    case 1:
        return QStringLiteral("autohide");
    case 2:
        return QStringLiteral("dodgewindows");
    case 3:
        return QStringLiteral("windowsgobelow");
    default:
        return {};
    }
}

// Plasma's scripts name Windows go below "none" as well (Plasma 6.8's
// Panel::hiding has no name for it). Where it matters it is read where Plasma
// keeps the panel's hiding, written as the hiding changes: the panel's group
// in plasmashellrc, the file Plasma's own settings live in. Only read;
// nothing is written back.
QString windowsGoBelowStored(int containmentId)
{
    return QStringLiteral("(typeof ConfigFile === 'function' && "
                          "String(ConfigFile(ConfigFile('plasmashellrc', 'PlasmaViews'), 'Panel %1')"
                          ".readEntry('panelVisibility')) === '3')")
        .arg(containmentId);
}

QString visibilityStateScript(int containmentId,
                              const QString &panelId,
                              const QString &ownershipToken,
                              std::optional<int> hidingMode,
                              std::optional<bool> temporaryHidden,
                              bool readsWindowsGoBelow = false)
{
    QString mutation;
    if (temporaryHidden.has_value())
    {
        mutation += QStringLiteral(
                        "panel.writeConfig('temporaryHidden', '%1');"
                        "panel.reloadConfig();")
                        .arg(*temporaryHidden ? 1 : 0);
    }
    if (hidingMode.has_value())
    {
        mutation += QStringLiteral("panel.hiding = %1;")
                        .arg(plasmaScriptStringLiteral(hidingModeName(*hidingMode)));
    }

    const QString windowsGoBelow = readsWindowsGoBelow
        ? QStringLiteral("if (hidingCode === 0 && %1) { hidingCode = 3; }").arg(windowsGoBelowStored(containmentId))
        : QString();
    const QString body = QStringLiteral(
        "if (typeof panel.hiding === 'undefined' || "
        "typeof panel.readConfig !== 'function' || "
        "typeof panel.writeConfig !== 'function') { return %1; }"
        "%2"
        "var actualHiding = String(panel.hiding).toLowerCase();"
        "var hidingCode = -1;"
        "if (actualHiding === 'none') { hidingCode = 0; }"
        "else if (actualHiding === 'autohide') { hidingCode = 1; }"
        "else if (actualHiding === 'dodgewindows') { hidingCode = 2; }"
        "else if (actualHiding === 'windowsgobelow') { hidingCode = 3; }"
        "%4"
        "if (hidingCode < 0) { return %3; }"
        "var temporaryCode = String(panel.readConfig('temporaryHidden', '0')) === '1' ? 1 : 0;"
        "return hidingCode * 2 + temporaryCode;")
        .arg(kPropertyUnsupported)
        .arg(mutation)
        .arg(kUnrecognizedReadback)
        .arg(windowsGoBelow);
    return placementScript(containmentId, panelId, ownershipToken, body);
}

std::optional<std::pair<int, bool>> decodedVisibilityState(int scriptResult)
{
    if (scriptResult < 0 || scriptResult > 7)
    {
        return std::nullopt;
    }
    return std::pair<int, bool>{scriptResult / 2, scriptResult % 2 == 1};
}

void populateVisibilityActual(PlasmaPanelVisibilityApplyResult *result,
                              const std::optional<std::pair<int, bool>> &state)
{
    if (!state.has_value())
    {
        result->actualHostMode.reset();
        result->actualTemporaryHidden.reset();
        return;
    }

    const QString hostMode = hidingModeName(state->first);
    result->actualHostMode = hostMode.isEmpty()
        ? std::nullopt
        : std::optional<QString>(hostMode);
    result->actualTemporaryHidden = state->second;
}

QString integerScript(int containmentId,
                      const QString &panelId,
                      const QString &ownershipToken,
                      const QString &propertyName,
                      std::optional<int> value)
{
    QString mutation;
    if (value.has_value())
    {
        mutation = QStringLiteral("panel.%1 = %2;").arg(propertyName).arg(*value);
        // Never to a screen Plasma does not have now (PlasmaPanelScreenGuard.h).
        if (propertyName == QLatin1String("screen"))
            mutation.prepend(QStringLiteral("if %1 { return %2; }")
                                 .arg(plasmaScreenMissing(QString::number(*value)))
                                 .arg(kScreenUnavailable));
    }
    // Plasma binds length to the applet's preferred content size. In custom
    // mode equal bounds, rather than that changing content size, fix the native
    // surface length (PanelView::preferredSize).
    const QString fixedLengthReadback = propertyName == QLatin1String("length")
        ? QStringLiteral(
              "if (String(panel.lengthMode).toLowerCase() === 'custom' && "
              "Number(panel.minimumLength) === Number(panel.maximumLength)) {"
              "actual = Number(panel.minimumLength); }")
        : QString();
    // A value Plasma holds among the numbers these scripts answer with when
    // they fail (its ruler can leave an offset or a length limit there) is
    // answered as the next number below them: a value still, never taken for
    // a failure. It is off by a few pixels, far past the screen's corner.
    const QString failureReplies = QStringLiteral(
        "if (actual >= %1 && actual <= %2) { actual = %3; }")
        .arg(kLowestFailureReply)
        .arg(kHighestFailureReply)
        .arg(kLowestFailureReply - 1);
    const QString body = QStringLiteral(
        "if (typeof panel.%1 === 'undefined') { return %2; }"
        "%3"
        "var actual = Number(panel.%1);"
        "%5"
        "if (!isFinite(actual) || Math.floor(actual) !== actual) { return %4; }"
        "%6"
        "return actual;")
        .arg(propertyName)
        .arg(kPropertyUnsupported)
        .arg(mutation)
        .arg(kUnrecognizedReadback)
        .arg(fixedLengthReadback)
        .arg(failureReplies);
    return placementScript(containmentId, panelId, ownershipToken, body,
                           propertyName != QLatin1String("screen"));
}

// The panel's thickness made at least `least`, or read: a thicker panel is
// left as it is and answers `least`, as asked.
QString leastThicknessScript(int containmentId,
                             const QString &panelId,
                             const QString &ownershipToken,
                             int least,
                             bool set)
{
    const QString body = QStringLiteral(
        "if (typeof panel.height === 'undefined') { return %1; }"
        "%2"
        "var actual = Number(panel.height);"
        "if (!isFinite(actual) || Math.floor(actual) !== actual) { return %3; }"
        "return Math.min(actual, %4);")
        .arg(kPropertyUnsupported)
        .arg(set ? QStringLiteral("if (Number(panel.height) < %1) { panel.height = %1; }").arg(least) : QString())
        .arg(kUnrecognizedReadback)
        .arg(least);
    return placementScript(containmentId, panelId, ownershipToken, body, true);
}

std::optional<QString> decodedEdge(int result, bool)
{
    const QString value = edgeName(result);
    return value.isEmpty() ? std::nullopt : std::optional<QString>(value);
}

std::optional<QString> decodedAlignment(int result, bool vertical)
{
    switch (result)
    {
    case 0:
        return vertical ? QStringLiteral("end") : QStringLiteral("start");
    case 1:
        return QStringLiteral("center");
    case 2:
        return vertical ? QStringLiteral("start") : QStringLiteral("end");
    default:
        return std::nullopt;
    }
}

std::optional<QString> decodedLengthMode(int result, bool)
{
    switch (result)
    {
    case 0:
        return QStringLiteral("fit");
    case 1:
        return QStringLiteral("fixed");
    case 2:
        return QStringLiteral("fill");
    default:
        return std::nullopt;
    }
}

std::optional<QString> decodedNonNegativeInteger(int result, bool)
{
    return result >= 0 ? std::optional<QString>(QString::number(result)) : std::nullopt;
}

// An offset or a length limit as Plasma holds it, whatever it is: Plasma's
// ruler can take the lower limit below zero (its snap to the middle doubles
// the room between a limit and the panel) and the offset past the screen's
// corner (an arrow key on its position handle). Arch Dock sets them anew.
std::optional<QString> decodedAnyInteger(int result, bool)
{
    return QString::number(result);
}

std::optional<QString> decodedScreen(int result, bool)
{
    return result >= -1 ? std::optional<QString>(QString::number(result)) : std::nullopt;
}

struct FieldOperation
{
    NativePlacementField field;
    QString requestedValue;
    int requestedRaw = 0;
    QString readScript;
    QString mutationScript;
    std::function<QString(int)> restoreScript;
    std::function<std::optional<QString>(int, bool)> decode;
};

PlasmaPanelFieldResult fieldResult(const FieldOperation &operation)
{
    PlasmaPanelFieldResult result;
    result.field = operation.field;
    result.requestedValue = operation.requestedValue;
    return result;
}

std::optional<PlasmaPanelApplyFailure> executionFailure(
    const std::optional<int> &scriptResult)
{
    if (!scriptResult.has_value() || *scriptResult == kScriptFailure)
    {
        return PlasmaPanelApplyFailure::ScriptFailure;
    }
    if (*scriptResult == kContainmentMissing)
    {
        return PlasmaPanelApplyFailure::ContainmentMissing;
    }
    if (*scriptResult == kOwnershipDenied)
    {
        return PlasmaPanelApplyFailure::OwnershipDenied;
    }
    if (*scriptResult == kPropertyUnsupported)
    {
        return PlasmaPanelApplyFailure::PropertyUnsupported;
    }
    if (*scriptResult == kUnrecognizedReadback)
    {
        return PlasmaPanelApplyFailure::ReadbackMismatch;
    }
    if (*scriptResult == kScreenUnavailable)
    {
        return PlasmaPanelApplyFailure::ScreenUnavailable;
    }
    return std::nullopt;
}

void failEveryField(PlasmaPanelPlacementApplyResult *result,
                    PlasmaPanelApplyFailure failure)
{
    for (PlasmaPanelFieldResult &field : result->fields)
    {
        field.status = failure == PlasmaPanelApplyFailure::PropertyUnsupported
            ? PlasmaPanelApplyStatus::Unsupported
            : PlasmaPanelApplyStatus::Failed;
        field.failure = failure;
    }
    result->errorCode = plasmaPanelApplyFailureName(failure);
}

QString firstOperationError(const PlasmaPanelPlacementApplyResult &result)
{
    for (const PlasmaPanelFieldResult &field : result.fields)
    {
        if (field.status != PlasmaPanelApplyStatus::Applied)
        {
            return plasmaPanelApplyFailureName(field.failure);
        }
    }
    return QStringLiteral("placement-failed");
}

bool populateHostState(PlasmaPanelPlacementApplyResult *result,
                       const QList<FieldOperation> &operations,
                       const QList<std::optional<int>> &rawValues)
{
    result->hostState.clear();
    bool complete = rawValues.size() == operations.size();
    bool vertical = false;
    if (!rawValues.isEmpty() && rawValues.constFirst().has_value())
    {
        vertical = verticalEdge(*rawValues.constFirst());
    }

    for (qsizetype index = 0; index < operations.size(); ++index)
    {
        PlasmaPanelFieldResult &field = result->fields[index];
        field.hostValue.reset();
        if (index >= rawValues.size() || !rawValues[index].has_value() ||
            *rawValues[index] == kPropertyUnsupported)
        {
            complete = false;
            continue;
        }
        const std::optional<QString> decoded = operations[index].decode(*rawValues[index], vertical);
        if (!decoded.has_value())
        {
            complete = false;
            continue;
        }
        field.hostValue = decoded;
        result->hostState.insert(nativePlacementFieldName(field.field), *decoded);
    }
    return complete;
}

QList<FieldOperation> placementOperations(int containmentId,
                                          const QString &panelId,
                                          const QString &ownershipToken,
                                          const NativePanelPlacement &placement)
{
    const int requestedEdge = edgeValue(placement.edge);
    const bool requestedVertical = verticalEdge(requestedEdge);
    const auto edgeRestore = [containmentId, panelId, ownershipToken](int rawValue)
    {
        return edgeScript(containmentId, panelId, ownershipToken, rawValue);
    };
    const auto alignmentRestore = [containmentId, panelId, ownershipToken](int rawValue)
    {
        return alignmentScript(containmentId, panelId, ownershipToken, rawValue);
    };
    const auto integerOperation = [containmentId, panelId, ownershipToken](
                                      NativePlacementField field,
                                      const QString &propertyName,
                                      int requestedValue,
                                      const std::function<std::optional<QString>(int, bool)> &decode)
    {
        return FieldOperation{
            field,
            QString::number(requestedValue),
            requestedValue,
            integerScript(containmentId, panelId, ownershipToken, propertyName, std::nullopt),
            integerScript(containmentId, panelId, ownershipToken, propertyName, requestedValue),
            [containmentId, panelId, ownershipToken, propertyName](int rawValue)
            {
                return integerScript(
                    containmentId, panelId, ownershipToken, propertyName, rawValue);
            },
            decode};
    };

    QList<FieldOperation> operations{
        FieldOperation{
            NativePlacementField::Edge,
            edgeName(placement.edge),
            requestedEdge,
            edgeScript(containmentId, panelId, ownershipToken, std::nullopt),
            edgeScript(containmentId, panelId, ownershipToken, requestedEdge),
            edgeRestore,
            decodedEdge},
        integerOperation(
            NativePlacementField::ScreenFallbackIndex,
            QStringLiteral("screen"),
            placement.screen.fallbackIndex,
            decodedScreen),
        FieldOperation{
            NativePlacementField::Alignment,
            alignmentName(placement.alignment),
            alignmentValue(placement.alignment, requestedVertical),
            alignmentScript(containmentId, panelId, ownershipToken, std::nullopt),
            alignmentScript(
                containmentId,
                panelId,
                ownershipToken,
                alignmentValue(placement.alignment, requestedVertical)),
            alignmentRestore,
            decodedAlignment},
        integerOperation(
            NativePlacementField::Offset,
            QStringLiteral("offset"),
            placement.offset,
            decodedAnyInteger),
        integerOperation(
            NativePlacementField::Thickness,
            QStringLiteral("height"),
            placement.thickness,
            decodedNonNegativeInteger),
    };
    if (placement.thickerStays)
    {
        FieldOperation &thickness = operations.last();
        const int least = placement.thickness;
        thickness.readScript = leastThicknessScript(containmentId, panelId, ownershipToken, least, false);
        thickness.mutationScript = leastThicknessScript(containmentId, panelId, ownershipToken, least, true);
        // Put back only where it was thinner before.
        thickness.restoreScript = [containmentId, panelId, ownershipToken, least](int rawValue)
        {
            return rawValue < least
                ? integerScript(containmentId, panelId, ownershipToken, QStringLiteral("height"), rawValue)
                : leastThicknessScript(containmentId, panelId, ownershipToken, least, false);
        };
    }

    const auto appendIntegerOperation = [&](NativePlacementField field,
                                            const QString &propertyName,
                                            int requestedValue)
    {
        const bool limit = field == NativePlacementField::MinimumLength ||
            field == NativePlacementField::MaximumLength;
        operations.append(integerOperation(
            field, propertyName, requestedValue,
            limit ? decodedAnyInteger : decodedNonNegativeInteger));
    };
    const auto appendLengthModeOperation = [&]
    {
        const int requestedMode = lengthModeValue(placement.lengthMode);
        operations.append(FieldOperation{
            NativePlacementField::LengthMode,
            lengthModeName(placement.lengthMode),
            requestedMode,
            lengthModeScript(containmentId, panelId, ownershipToken, std::nullopt),
            lengthModeScript(containmentId, panelId, ownershipToken, requestedMode),
            [containmentId, panelId, ownershipToken](int rawValue)
            {
                return lengthModeScript(
                    containmentId, panelId, ownershipToken, rawValue);
            },
            decodedLengthMode});
    };

    if (placement.lengthMode == NativePanelLengthMode::Fixed && placement.growsWithContent)
    {
        // Plasma's Custom between the two limits: Plasma shows the panel as
        // long as its icons need between them, so no length of its own is
        // set, nor read back.
        appendIntegerOperation(
            NativePlacementField::MaximumLength,
            QStringLiteral("maximumLength"),
            placement.maximumLength);
        appendIntegerOperation(
            NativePlacementField::MinimumLength,
            QStringLiteral("minimumLength"),
            placement.minimumLength);
        appendLengthModeOperation();
    }
    else if (placement.lengthMode == NativePanelLengthMode::Fixed)
    {
        appendIntegerOperation(
            NativePlacementField::MaximumLength,
            QStringLiteral("maximumLength"),
            placement.fixedLength);
        appendIntegerOperation(
            NativePlacementField::MinimumLength,
            QStringLiteral("minimumLength"),
            placement.fixedLength);
        appendIntegerOperation(
            NativePlacementField::FixedLength,
            QStringLiteral("length"),
            placement.fixedLength);
        appendLengthModeOperation();
    }
    else
    {
        appendLengthModeOperation();
        appendIntegerOperation(
            NativePlacementField::MaximumLength,
            QStringLiteral("maximumLength"),
            placement.maximumLength);
        appendIntegerOperation(
            NativePlacementField::MinimumLength,
            QStringLiteral("minimumLength"),
            placement.minimumLength);
    }
    return operations;
}
}

QString nativePlacementFieldName(NativePlacementField field)
{
    switch (field)
    {
    case NativePlacementField::Edge:
        return QStringLiteral("edge");
    case NativePlacementField::ScreenStableId:
        return QStringLiteral("screenId");
    case NativePlacementField::ScreenFallbackIndex:
        return QStringLiteral("screen");
    case NativePlacementField::Alignment:
        return QStringLiteral("alignment");
    case NativePlacementField::Offset:
        return QStringLiteral("offset");
    case NativePlacementField::Thickness:
        return QStringLiteral("height");
    case NativePlacementField::LengthMode:
        return QStringLiteral("lengthMode");
    case NativePlacementField::MinimumLength:
        return QStringLiteral("minimumLength");
    case NativePlacementField::MaximumLength:
        return QStringLiteral("maximumLength");
    case NativePlacementField::FixedLength:
        return QStringLiteral("fixedLength");
    case NativePlacementField::FloatingMargin:
        return QStringLiteral("floatingMargin");
    case NativePlacementField::VisibilityMode:
        return QStringLiteral("visibilityMode");
    case NativePlacementField::ReservedSpace:
        return QStringLiteral("reservedSpace");
    }
    return QStringLiteral("unknown");
}

QString plasmaPanelApplyFailureName(PlasmaPanelApplyFailure failure)
{
    switch (failure)
    {
    case PlasmaPanelApplyFailure::None:
        return {};
    case PlasmaPanelApplyFailure::InvalidRequest:
        return QStringLiteral("invalid-request");
    case PlasmaPanelApplyFailure::ContainmentMissing:
        return QStringLiteral("containment-missing");
    case PlasmaPanelApplyFailure::OwnershipDenied:
        return QStringLiteral("ownership-denied");
    case PlasmaPanelApplyFailure::PropertyUnsupported:
        return QStringLiteral("property-unsupported");
    case PlasmaPanelApplyFailure::ScriptFailure:
        return QStringLiteral("script-failure");
    case PlasmaPanelApplyFailure::ReadbackMismatch:
        return QStringLiteral("readback-mismatch");
    case PlasmaPanelApplyFailure::ScreenUnavailable:
        return QStringLiteral("screen-unavailable");
    }
    return QStringLiteral("unknown-failure");
}

bool PlasmaPanelPlacementApplyResult::success() const
{
    return status == QLatin1String("applied");
}

bool PlasmaPanelPlacementApplyResult::allApplied() const
{
    return !fields.isEmpty() && std::all_of(
        fields.cbegin(),
        fields.cend(),
        [](const PlasmaPanelFieldResult &field)
        {
            return field.status == PlasmaPanelApplyStatus::Applied;
        });
}

bool PlasmaPanelPlacementApplyResult::hasUnsupported() const
{
    return std::any_of(
        fields.cbegin(),
        fields.cend(),
        [](const PlasmaPanelFieldResult &field)
        {
            return field.status == PlasmaPanelApplyStatus::Unsupported;
        });
}

QVariantMap PlasmaPanelPlacementApplyResult::toVariantMap() const
{
    QVariantMap requested;
    QVariantMap applied;
    QVariantList unsupported;
    QVariantList failed;
    for (const PlasmaPanelFieldResult &field : fields)
    {
        const QString fieldName = nativePlacementFieldName(field.field);
        requested.insert(fieldName, field.requestedValue);
        if (field.status == PlasmaPanelApplyStatus::Applied && field.actualValue.has_value())
        {
            applied.insert(fieldName, *field.actualValue);
            continue;
        }

        QVariantMap diagnostic{
            {QStringLiteral("field"), fieldName},
            {QStringLiteral("requested"), field.requestedValue},
            {QStringLiteral("errorCode"), plasmaPanelApplyFailureName(field.failure)},
        };
        if (field.actualValue.has_value())
        {
            diagnostic.insert(QStringLiteral("observed"), *field.actualValue);
        }
        if (field.status == PlasmaPanelApplyStatus::Unsupported)
        {
            unsupported.append(diagnostic);
        }
        else
        {
            failed.append(diagnostic);
        }
    }

    return {
        {QStringLiteral("success"), success()},
        {QStringLiteral("status"), status},
        {QStringLiteral("errorCode"), errorCode},
        {QStringLiteral("requested"), requested},
        {QStringLiteral("applied"), applied},
        {QStringLiteral("unsupported"), unsupported},
        {QStringLiteral("failed"), failed},
        {QStringLiteral("savedIntent"), savedIntent},
        {QStringLiteral("hostState"), hostState},
        {QStringLiteral("ownershipVerified"), ownershipVerified},
        {QStringLiteral("rollbackAttempted"), rollbackAttempted},
        {QStringLiteral("rollbackSucceeded"), rollbackSucceeded},
        {QStringLiteral("rollbackErrorCode"), rollbackErrorCode},
    };
}

bool PlasmaPanelVisibilityApplyResult::success() const
{
    return status == QLatin1String("applied");
}

QVariantMap PlasmaPanelVisibilityApplyResult::toVariantMap() const
{
    QVariantMap requested{
        {QStringLiteral("hostMode"), requestedHostMode},
        {QStringLiteral("temporaryHidden"), requestedTemporaryHidden},
    };
    QVariantMap actual;
    if (actualHostMode.has_value())
    {
        actual.insert(QStringLiteral("hostMode"), *actualHostMode);
    }
    if (actualTemporaryHidden.has_value())
    {
        actual.insert(QStringLiteral("temporaryHidden"), *actualTemporaryHidden);
    }

    return {
        {QStringLiteral("success"), success()},
        {QStringLiteral("status"), status},
        {QStringLiteral("errorCode"), errorCode},
        {QStringLiteral("requested"), requested},
        {QStringLiteral("hostState"), actual},
        {QStringLiteral("ownershipVerified"), ownershipVerified},
        {QStringLiteral("rollbackAttempted"), rollbackAttempted},
        {QStringLiteral("rollbackSucceeded"), rollbackSucceeded},
        {QStringLiteral("rollbackErrorCode"), rollbackErrorCode},
    };
}

PlasmaPanelAdapter::PlasmaPanelAdapter(PlasmaPanelScriptExecutor executor)
    : m_executor(std::move(executor))
{
}

PlasmaPanelPlacementApplyResult PlasmaPanelAdapter::applyPlacement(
    int containmentId,
    const QString &panelId,
    const QString &ownershipToken,
    const NativePanelPlacement &placement,
    PlasmaPanelPersistence persist) const
{
    const QList<FieldOperation> operations = placementOperations(
        containmentId, panelId, ownershipToken, placement);
    PlasmaPanelPlacementApplyResult result;
    result.fields.reserve(operations.size());
    for (const FieldOperation &operation : operations)
    {
        result.fields.append(fieldResult(operation));
    }

    if (containmentId < 0 || panelId.trimmed().isEmpty() || ownershipToken.trimmed().isEmpty() ||
        !m_executor)
    {
        failEveryField(&result, PlasmaPanelApplyFailure::InvalidRequest);
        return result;
    }

    QList<std::optional<int>> snapshots;
    snapshots.reserve(operations.size());
    bool movedOffGoneScreen = false;
    for (qsizetype index = 0; index < operations.size(); ++index)
    {
        const std::optional<int> scriptResult = m_executor(operations[index].readScript);
        const std::optional<PlasmaPanelApplyFailure> failure = executionFailure(scriptResult);
        // The panel's screen is gone (switched off), so its stored settings
        // cannot be read: it is first moved to the screen asked for (the one
        // a panel whose screen went away falls back to), which reads none of
        // them, and read again from the start (the screen is the one setting
        // set first, then). Still without a screen, nothing else is read or
        // changed, and the placement waits.
        if (failure == PlasmaPanelApplyFailure::ScreenUnavailable && !movedOffGoneScreen)
        {
            movedOffGoneScreen = true;
            const auto screen = std::find_if(operations.cbegin(), operations.cend(),
                [](const FieldOperation &operation) {
                    return operation.field == NativePlacementField::ScreenFallbackIndex;
                });
            if (screen != operations.cend() && !executionFailure(m_executor(screen->mutationScript)).has_value())
            {
                qInfo().noquote() << "Plasma panel" << containmentId << "stood on a screen that is gone: moved to screen"
                                  << screen->requestedValue << "before its settings were read";
                snapshots.clear();
                index = -1;
                continue;
            }
            qInfo().noquote() << "Plasma panel" << containmentId
                              << "stands on a screen that is gone, and no screen is there to move it to: left as it is";
        }
        if (failure.has_value() && *failure != PlasmaPanelApplyFailure::PropertyUnsupported)
        {
            if (*failure == PlasmaPanelApplyFailure::ContainmentMissing ||
                *failure == PlasmaPanelApplyFailure::OwnershipDenied)
            {
                result.ownershipVerified = false;
            }
            failEveryField(&result, *failure);
            return result;
        }
        result.ownershipVerified = true;
        if (failure.has_value())
        {
            snapshots.append(kPropertyUnsupported);
            continue;
        }

        const bool vertical = !snapshots.isEmpty() && snapshots.constFirst().has_value() &&
            verticalEdge(*snapshots.constFirst());
        if (!operations[index].decode(*scriptResult, vertical).has_value())
        {
            failEveryField(&result, PlasmaPanelApplyFailure::ReadbackMismatch);
            return result;
        }
        snapshots.append(*scriptResult);
    }
    populateHostState(&result, operations, snapshots);

    for (qsizetype index = 0; index < operations.size(); ++index)
    {
        const std::optional<int> scriptResult = m_executor(operations[index].mutationScript);
        const std::optional<PlasmaPanelApplyFailure> failure = executionFailure(scriptResult);
        PlasmaPanelFieldResult &field = result.fields[index];
        if (failure.has_value())
        {
            field.status = *failure == PlasmaPanelApplyFailure::PropertyUnsupported
                ? PlasmaPanelApplyStatus::Unsupported
                : PlasmaPanelApplyStatus::Failed;
            field.failure = *failure;
            if (*failure == PlasmaPanelApplyFailure::ContainmentMissing ||
                *failure == PlasmaPanelApplyFailure::OwnershipDenied)
            {
                result.ownershipVerified = false;
                for (qsizetype remaining = index + 1; remaining < operations.size(); ++remaining)
                {
                    result.fields[remaining].failure = *failure;
                }
                break;
            }
            continue;
        }

        const bool vertical = verticalEdge(edgeValue(placement.edge));
        field.actualValue = operations[index].decode(*scriptResult, vertical);
        if (!field.actualValue.has_value())
        {
            field.status = PlasmaPanelApplyStatus::Failed;
            field.failure = PlasmaPanelApplyFailure::ReadbackMismatch;
        }
        else if (*field.actualValue == field.requestedValue)
        {
            field.status = PlasmaPanelApplyStatus::Applied;
            field.failure = PlasmaPanelApplyFailure::None;
        }
        else
        {
            field.status = PlasmaPanelApplyStatus::Failed;
            field.failure = PlasmaPanelApplyFailure::ReadbackMismatch;
        }
    }

    QList<std::optional<int>> attemptReadback;
    attemptReadback.reserve(operations.size());
    bool readbackOwnershipValid = true;
    for (qsizetype index = 0; index < operations.size(); ++index)
    {
        const std::optional<int> scriptResult = m_executor(operations[index].readScript);
        const std::optional<PlasmaPanelApplyFailure> failure = executionFailure(scriptResult);
        PlasmaPanelFieldResult &field = result.fields[index];
        if (failure.has_value())
        {
            attemptReadback.append(
                *failure == PlasmaPanelApplyFailure::PropertyUnsupported
                    ? std::optional<int>(kPropertyUnsupported)
                    : std::nullopt);
            field.actualValue.reset();
            field.status = *failure == PlasmaPanelApplyFailure::PropertyUnsupported
                ? PlasmaPanelApplyStatus::Unsupported
                : PlasmaPanelApplyStatus::Failed;
            field.failure = *failure;
            if (*failure == PlasmaPanelApplyFailure::ContainmentMissing ||
                *failure == PlasmaPanelApplyFailure::OwnershipDenied)
            {
                readbackOwnershipValid = false;
            }
            continue;
        }
        attemptReadback.append(*scriptResult);
    }

    const bool attemptVertical = !attemptReadback.isEmpty() &&
        attemptReadback.constFirst().has_value() &&
        verticalEdge(*attemptReadback.constFirst());
    for (qsizetype index = 0; index < operations.size(); ++index)
    {
        if (!attemptReadback[index].has_value() ||
            *attemptReadback[index] == kPropertyUnsupported)
        {
            continue;
        }
        PlasmaPanelFieldResult &field = result.fields[index];
        field.actualValue = operations[index].decode(*attemptReadback[index], attemptVertical);
        if (field.actualValue.has_value() && *field.actualValue == field.requestedValue)
        {
            field.status = PlasmaPanelApplyStatus::Applied;
            field.failure = PlasmaPanelApplyFailure::None;
        }
        else
        {
            field.status = PlasmaPanelApplyStatus::Failed;
            field.failure = PlasmaPanelApplyFailure::ReadbackMismatch;
        }
    }
    result.ownershipVerified = result.ownershipVerified && readbackOwnershipValid;
    populateHostState(&result, operations, attemptReadback);

    bool persistenceFailed = false;
    if (result.allApplied() && persist)
    {
        persistenceFailed = !persist();
    }
    if (result.allApplied() && !persistenceFailed)
    {
        result.status = QStringLiteral("applied");
        result.errorCode.clear();
        return result;
    }

    result.errorCode = persistenceFailed
        ? QStringLiteral("persistence-failed")
        : firstOperationError(result);
    result.rollbackAttempted = true;
    bool rollbackOk = true;
    QString rollbackError;
    for (qsizetype index = 0; index < operations.size(); ++index)
    {
        if (!snapshots[index].has_value() || *snapshots[index] == kPropertyUnsupported)
        {
            continue;
        }
        const std::optional<int> rollbackResult = m_executor(
            operations[index].restoreScript(*snapshots[index]));
        const std::optional<PlasmaPanelApplyFailure> failure = executionFailure(rollbackResult);
        if (failure.has_value() || !rollbackResult.has_value() ||
            *rollbackResult != *snapshots[index])
        {
            if (failure == PlasmaPanelApplyFailure::ContainmentMissing ||
                failure == PlasmaPanelApplyFailure::OwnershipDenied)
            {
                result.ownershipVerified = false;
            }
            rollbackOk = false;
            if (rollbackError.isEmpty())
            {
                rollbackError = failure.has_value()
                    ? plasmaPanelApplyFailureName(*failure)
                    : QStringLiteral("rollback-readback-mismatch");
            }
        }
    }

    QList<std::optional<int>> finalReadback;
    finalReadback.reserve(operations.size());
    for (qsizetype index = 0; index < operations.size(); ++index)
    {
        const std::optional<int> scriptResult = m_executor(operations[index].readScript);
        const std::optional<PlasmaPanelApplyFailure> failure = executionFailure(scriptResult);
        if (failure.has_value())
        {
            if (*failure == PlasmaPanelApplyFailure::ContainmentMissing ||
                *failure == PlasmaPanelApplyFailure::OwnershipDenied)
            {
                result.ownershipVerified = false;
            }
            finalReadback.append(
                *failure == PlasmaPanelApplyFailure::PropertyUnsupported
                    ? std::optional<int>(kPropertyUnsupported)
                    : std::nullopt);
            if ((*failure == PlasmaPanelApplyFailure::PropertyUnsupported &&
                 *snapshots[index] != kPropertyUnsupported) ||
                *failure != PlasmaPanelApplyFailure::PropertyUnsupported)
            {
                rollbackOk = false;
                if (rollbackError.isEmpty())
                {
                    rollbackError = plasmaPanelApplyFailureName(*failure);
                }
            }
            continue;
        }
        finalReadback.append(*scriptResult);
        if (!snapshots[index].has_value() || *scriptResult != *snapshots[index])
        {
            rollbackOk = false;
            if (rollbackError.isEmpty())
            {
                rollbackError = QStringLiteral("rollback-readback-mismatch");
            }
        }
    }
    populateHostState(&result, operations, finalReadback);

    result.rollbackSucceeded = rollbackOk;
    result.rollbackErrorCode = rollbackOk ? QString{} : rollbackError;
    result.status = rollbackOk
        ? QStringLiteral("rolled-back")
        : QStringLiteral("rollback-failed");
    return result;
}

PlasmaPanelVisibilityApplyResult PlasmaPanelAdapter::applyVisibility(
    int containmentId,
    const QString &panelId,
    const QString &ownershipToken,
    PlasmaPanelHidingMode hidingMode,
    bool temporaryHidden,
    PlasmaPanelPersistence persist) const
{
    PlasmaPanelVisibilityApplyResult result;
    const int requestedHidingMode = hidingModeValue(hidingMode);
    result.requestedHostMode = hidingModeName(requestedHidingMode);
    result.requestedTemporaryHidden = temporaryHidden;

    if (containmentId < 0 || panelId.trimmed().isEmpty() ||
        ownershipToken.trimmed().isEmpty() || requestedHidingMode < 0 || !m_executor)
    {
        result.errorCode = QStringLiteral("invalid-request");
        return result;
    }

    const QString readScript = visibilityStateScript(
        containmentId, panelId, ownershipToken, std::nullopt, std::nullopt);
    const std::optional<int> snapshotReply = m_executor(readScript);
    const std::optional<PlasmaPanelApplyFailure> snapshotFailure = executionFailure(
        snapshotReply);
    if (snapshotFailure.has_value())
    {
        result.errorCode = plasmaPanelApplyFailureName(*snapshotFailure);
        result.ownershipVerified = *snapshotFailure != PlasmaPanelApplyFailure::ContainmentMissing &&
            *snapshotFailure != PlasmaPanelApplyFailure::OwnershipDenied;
        return result;
    }

    const std::optional<std::pair<int, bool>> snapshot = decodedVisibilityState(
        *snapshotReply);
    if (!snapshot.has_value())
    {
        result.ownershipVerified = true;
        result.errorCode = QStringLiteral("readback-mismatch");
        return result;
    }
    result.ownershipVerified = true;
    populateVisibilityActual(&result, snapshot);

    const QString mutationScript = visibilityStateScript(
        containmentId,
        panelId,
        ownershipToken,
        requestedHidingMode,
        temporaryHidden);
    const std::optional<int> mutationReply = m_executor(mutationScript);
    const std::optional<PlasmaPanelApplyFailure> mutationFailure = executionFailure(
        mutationReply);
    QString applyError;
    if (mutationFailure.has_value())
    {
        applyError = plasmaPanelApplyFailureName(*mutationFailure);
        if (*mutationFailure == PlasmaPanelApplyFailure::ContainmentMissing ||
            *mutationFailure == PlasmaPanelApplyFailure::OwnershipDenied)
        {
            result.ownershipVerified = false;
            result.errorCode = applyError;
            return result;
        }
    }

    const std::optional<int> readbackReply = m_executor(readScript);
    const std::optional<PlasmaPanelApplyFailure> readbackFailure = executionFailure(
        readbackReply);
    std::optional<std::pair<int, bool>> readback;
    if (readbackFailure.has_value())
    {
        if (applyError.isEmpty())
        {
            applyError = plasmaPanelApplyFailureName(*readbackFailure);
        }
        if (*readbackFailure == PlasmaPanelApplyFailure::ContainmentMissing ||
            *readbackFailure == PlasmaPanelApplyFailure::OwnershipDenied)
        {
            result.ownershipVerified = false;
            result.errorCode = applyError;
            return result;
        }
    }
    else
    {
        readback = decodedVisibilityState(*readbackReply);
        populateVisibilityActual(&result, readback);
        if (!readback.has_value() || readback->first != requestedHidingMode ||
            readback->second != temporaryHidden)
        {
            applyError = QStringLiteral("readback-mismatch");
        }
    }

    bool persistenceFailed = false;
    if (applyError.isEmpty() && persist)
    {
        persistenceFailed = !persist();
        if (persistenceFailed)
        {
            applyError = QStringLiteral("persistence-failed");
        }
    }
    if (applyError.isEmpty())
    {
        result.status = QStringLiteral("applied");
        result.errorCode.clear();
        return result;
    }

    result.errorCode = applyError;
    result.rollbackAttempted = true;
    const QString rollbackScript = visibilityStateScript(
        containmentId,
        panelId,
        ownershipToken,
        snapshot->first,
        snapshot->second);
    const std::optional<int> rollbackReply = m_executor(rollbackScript);
    const std::optional<PlasmaPanelApplyFailure> rollbackFailure = executionFailure(
        rollbackReply);
    const std::optional<int> finalReply = m_executor(readScript);
    const std::optional<PlasmaPanelApplyFailure> finalFailure = executionFailure(finalReply);
    const std::optional<std::pair<int, bool>> finalState = finalFailure.has_value()
        ? std::nullopt
        : decodedVisibilityState(*finalReply);
    populateVisibilityActual(&result, finalState);

    if (rollbackFailure == PlasmaPanelApplyFailure::ContainmentMissing ||
        rollbackFailure == PlasmaPanelApplyFailure::OwnershipDenied ||
        finalFailure == PlasmaPanelApplyFailure::ContainmentMissing ||
        finalFailure == PlasmaPanelApplyFailure::OwnershipDenied)
    {
        result.ownershipVerified = false;
    }

    result.rollbackSucceeded = !rollbackFailure.has_value() && finalState.has_value() &&
        *finalState == *snapshot;
    if (!result.rollbackSucceeded)
    {
        if (rollbackFailure.has_value())
        {
            result.rollbackErrorCode = plasmaPanelApplyFailureName(*rollbackFailure);
        }
        else if (finalFailure.has_value())
        {
            result.rollbackErrorCode = plasmaPanelApplyFailureName(*finalFailure);
        }
        else
        {
            result.rollbackErrorCode = QStringLiteral("rollback-readback-mismatch");
        }
    }
    result.status = result.rollbackSucceeded
        ? QStringLiteral("rolled-back")
        : QStringLiteral("rollback-failed");
    return result;
}

std::optional<PlasmaPanelHostSettings> PlasmaPanelAdapter::readHostSettings(
    int containmentId,
    const QString &panelId,
    const QString &ownershipToken) const
{
    if (containmentId < 0 || panelId.trimmed().isEmpty() ||
        ownershipToken.trimmed().isEmpty() || !m_executor)
    {
        return std::nullopt;
    }
    // The scripts Arch Dock's own changes read back with, given nothing to
    // set; the first of its edge, thickness and hiding that cannot be read
    // ends the reading.
    const auto read = [this](const QString &script) -> std::optional<int>
    {
        const std::optional<int> reply = m_executor(script);
        return executionFailure(reply).has_value() ? std::nullopt : reply;
    };
    const std::optional<int> edge = read(
        edgeScript(containmentId, panelId, ownershipToken, std::nullopt));
    const std::optional<QString> edgeName = edge ? decodedEdge(*edge, false) : std::nullopt;
    if (!edgeName)
    {
        return std::nullopt;
    }
    const std::optional<int> thickness = read(integerScript(
        containmentId, panelId, ownershipToken, QStringLiteral("height"), std::nullopt));
    if (!thickness || *thickness <= 0)
    {
        return std::nullopt;
    }
    const std::optional<int> state = read(visibilityStateScript(
        containmentId, panelId, ownershipToken, std::nullopt, std::nullopt, true));
    const std::optional<std::pair<int, bool>> visibility =
        state ? decodedVisibilityState(*state) : std::nullopt;
    const QString hiding = visibility ? hidingModeName(visibility->first) : QString();
    if (hiding.isEmpty())
    {
        return std::nullopt;
    }
    // Its screen, where Plasma can say it (not known otherwise).
    const std::optional<int> screen = read(integerScript(
        containmentId, panelId, ownershipToken, QStringLiteral("screen"), std::nullopt));
    PlasmaPanelHostSettings held{*edgeName, *thickness, hiding, screen && *screen >= 0 ? *screen : -1};

    // Where along its edge Plasma holds it and how long it shows it, each
    // only where Plasma can say it: the alignment named on the edge it is on,
    // the offset as Plasma holds it (below zero too), the length mode, the
    // length shown and Plasma's own length limits.
    const bool vertical = verticalEdge(*edge);
    if (const std::optional<int> alignment = read(
            alignmentScript(containmentId, panelId, ownershipToken, std::nullopt)))
    {
        held.alignment = decodedAlignment(*alignment, vertical).value_or(QString());
    }
    held.offset = read(integerScript(
        containmentId, panelId, ownershipToken, QStringLiteral("offset"), std::nullopt));
    if (const std::optional<int> mode = read(
            lengthModeScript(containmentId, panelId, ownershipToken, std::nullopt)))
    {
        held.lengthMode = decodedLengthMode(*mode, vertical).value_or(QString());
    }
    held.shownLength = read(shownLengthScript(containmentId, panelId, ownershipToken));
    held.minimumLength = read(integerScript(
        containmentId, panelId, ownershipToken, QStringLiteral("minimumLength"), std::nullopt));
    held.maximumLength = read(integerScript(
        containmentId, panelId, ownershipToken, QStringLiteral("maximumLength"), std::nullopt));
    return held;
}

bool PlasmaPanelAdapter::decideRoomAgain(int containmentId,
                                         const QString &panelId,
                                         const QString &ownershipToken) const
{
    if (containmentId < 0 || panelId.trimmed().isEmpty() ||
        ownershipToken.trimmed().isEmpty() || !m_executor)
    {
        return false;
    }
    const QString body = QStringLiteral(
        "if (String(panel.hiding).toLowerCase() !== 'none' || %1) { return 0; }"
        "panel.hiding = 'dodgewindows';"
        "panel.hiding = 'none';"
        "return 1;")
        .arg(windowsGoBelowStored(containmentId));
    return m_executor(placementScript(containmentId, panelId, ownershipToken, body)) == 1;
}

std::optional<int> PlasmaPanelAdapter::readShownLengthWithin(int containmentId,
                                                             const QString &panelId,
                                                             const QString &ownershipToken,
                                                             int least,
                                                             int most) const
{
    if (containmentId < 0 || panelId.trimmed().isEmpty() ||
        ownershipToken.trimmed().isEmpty() || !m_executor)
    {
        return std::nullopt;
    }
    const std::optional<int> reply =
        m_executor(shownLengthScript(containmentId, panelId, ownershipToken, std::pair{least, most}));
    return executionFailure(reply).has_value() ? std::nullopt : reply;
}

std::optional<int> PlasmaPanelAdapter::screenShowing(const QRect &area) const
{
    if (!area.isValid() || !m_executor)
    {
        return std::nullopt;
    }
    const std::optional<int> reply = m_executor(QStringLiteral(
        "var result = (function() { try {"
        "for (var i = 0; i < screenCount; ++i) {"
        "var area = screenGeometry(i);"
        "if (Math.round(area.x) === %1 && Math.round(area.y) === %2 &&"
        " Math.round(area.width) === %3 && Math.round(area.height) === %4) { return i; }"
        "}"
        "} catch (error) { } return -1; })();"
        "print('ARCHDOCK_RESULT:' + String(result));")
        .arg(area.x()).arg(area.y()).arg(area.width()).arg(area.height()));
    return reply && *reply >= 0 ? reply : std::nullopt;
}

std::optional<QStringList> PlasmaPanelAdapter::edgesOfPlasmasOwnPanels(int plasmaScreen) const
{
    if (plasmaScreen < 0 || !m_executor)
    {
        return std::nullopt;
    }
    // One bit for each edge, in the order of the names below.
    static const QStringList edges{QStringLiteral("top"), QStringLiteral("bottom"),
                                   QStringLiteral("left"), QStringLiteral("right")};
    const std::optional<int> reply = m_executor(QStringLiteral(
        "var result = (function() { try {"
        "var names = ['%1'];"
        "var held = 0;"
        "var all = panels();"
        "for (var i = 0; i < all.length; ++i) {"
        "var panel = panelById(Number(all[i].id));"
        "if (!panel || Number(panel.screen) !== %2) { continue; }"
        "panel.currentConfigGroup = ['ArchDock'];"
        "if (String(panel.readConfig('panelId', '')) !== '' ||"
        " String(panel.readConfig('ownerToken', '')) !== '') { continue; }"
        // One of Plasma's Add Panel menu that waits for Arch Dock goes by itself.
        "var orders = panel.widgets('org.archdock.control').filter(function(one) {"
        "one.currentConfigGroup = ['General'];"
        "return String(one.readConfig('bootstrapToken', '')) !== ''; });"
        "if (orders.length > 0) { continue; }"
        "var edge = names.indexOf(String(panel.location));"
        "if (edge >= 0) { held |= 1 << edge; }"
        "}"
        "return held;"
        "} catch (error) { return -1; } })();"
        "print('ARCHDOCK_RESULT:' + String(result));")
        .arg(edges.join(QStringLiteral("','"))).arg(plasmaScreen));
    if (!reply || *reply < 0 || *reply >= (1 << edges.size()))
    {
        return std::nullopt;
    }
    QStringList held;
    for (qsizetype index = 0; index < edges.size(); ++index)
    {
        if (*reply & (1 << index))
        {
            held.append(edges.at(index));
        }
    }
    return held;
}
}
