#pragma once

#include <QList>
#include <QRect>
#include <QString>
#include <QStringList>

#include <optional>

// When a panel is shown or concealed: always, auto-hide, dodging the active
// window, or hiding for maximized and fullscreen windows. A pointer inside
// the panel, an open popup, a drag, keyboard focus or edit mode hold it
// open (the locks). The rules are pure, so a native host can map them onto
// Plasma's own hiding modes and a free host can apply them itself.
namespace ArchDock
{
struct WindowOcclusion
{
    QRect frameGeometry;
    int screenIndex = -1;
    bool active = false;
    bool minimized = false;
    bool maximized = false;
    bool fullScreen = false;
};

enum class PanelVisibilityMode
{
    AlwaysVisible,
    AutoHide,
    DodgeActiveWindow,
    HideForMaximizedOrFullscreen,
};

enum class PanelVisibilityDecision
{
    Reveal,
    Conceal,
};

enum class PlasmaPanelHidingMode
{
    None,
    AutoHide,
    DodgeWindows,
};

struct NativeVisibilityCapabilities
{
    bool autoHide = false;
    bool dodgeWindows = false;
    bool coverController = false;
};

struct NativeVisibilityResolution
{
    PanelVisibilityMode requestedMode = PanelVisibilityMode::AlwaysVisible;
    PanelVisibilityMode effectiveMode = PanelVisibilityMode::AlwaysVisible;
    PlasmaPanelHidingMode hostMode = PlasmaPanelHidingMode::None;
    bool supported = true;
    bool fallbackApplied = false;
    QString errorCode;
};

struct PanelVisibilityLocks
{
    bool pointerInside = false;
    bool revealZoneActive = false;
    bool popupOpen = false;
    bool dragActive = false;
    bool keyboardFocus = false;
    bool editMode = false;

    bool operator==(const PanelVisibilityLocks &) const = default;
};

struct PanelVisibilityInput
{
    PanelVisibilityMode mode = PanelVisibilityMode::AlwaysVisible;
    QRect panelGeometry;
    int panelScreenIndex = -1;
    QList<WindowOcclusion> windows;
    PanelVisibilityLocks locks;
    bool manualHideRequested = false;
    // Whether any shown window over the panel makes it dodge, as Arch Dock's
    // own bars do, rather than only the active one.
    bool dodgeAnyWindow = false;
};

[[nodiscard]] PanelVisibilityMode panelVisibilityModeFromString(const QString &visibilityMode);
[[nodiscard]] std::optional<PanelVisibilityMode> normalizedPanelVisibilityMode(
    const QString &visibilityMode);
[[nodiscard]] QString panelVisibilityModeToString(PanelVisibilityMode visibilityMode);
[[nodiscard]] QString plasmaPanelHidingModeToString(PlasmaPanelHidingMode hidingMode);
// The Visibility a Plasma panel's hiding stands for; none for Windows go
// below, which Arch Dock has no Visibility for.
[[nodiscard]] std::optional<PanelVisibilityMode> panelVisibilityModeForPlasmaHiding(
    const QString &hiding);
[[nodiscard]] QStringList supportedNativeVisibilityModes(
    const NativeVisibilityCapabilities &capabilities);
[[nodiscard]] NativeVisibilityResolution resolveNativeVisibility(
    PanelVisibilityMode requestedMode,
    PanelVisibilityDecision controllerDecision,
    bool manualHideRequested,
    const NativeVisibilityCapabilities &capabilities);
[[nodiscard]] PanelVisibilityDecision decidePanelVisibility(
    const PanelVisibilityInput &input);
[[nodiscard]] bool shouldConcealPanel(const PanelVisibilityInput &input);

// The windows as a bar set to Dodge windows counts them: one lying over the
// bar counts on the bar's screen, also when most of it is on another one.
[[nodiscard]] QList<WindowOcclusion> windowsDodgedByBar(QList<WindowOcclusion> windows,
                                                        const QRect &barGeometry,
                                                        int barScreenIndex);

bool shouldConcealForWindows(const QString &visibilityMode,
                             const QRect &panelGeometry,
                             int panelScreenIndex,
                             const QList<WindowOcclusion> &windows);
}
