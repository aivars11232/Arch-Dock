// When a free panel's place and size, read back from Plasma after Arch Dock
// asked to move it, may end the wait.
#pragma once

#include <QtGlobal>

namespace ArchDock
{
// The widget moves itself a moment after the command reaches it (a refresh,
// then a queued call, then a short timer), so three equal readings can come
// before it has moved. When the command changes the place, the wait ends only
// once Plasma shows the place asked for, or after this long: a place the
// panel is kept from (in a panel's own room, which the widget keeps out of)
// is then taken as it stands.
inline constexpr qint64 kFreeMoveSettleMs = 400;

// A free panel's widget is never smaller than what the panel draws, so the
// size is the panel's own: a widget just made starts at a standard size and
// grows to its look a moment later. A panel put back as it stood before a
// preview or a profile that failed (Kept) had that size already and is
// waited for until it has it again; everything else (ItsOwn) only moves the
// panel. Another size than the one asked for is never an error.
enum class FreePanelSize
{
    ItsOwn,
    Kept
};

inline bool freeGeometrySettled(int equalReadings, bool atRequestedSize, FreePanelSize size, bool movesPlace,
                                bool atRequestedPlace, qint64 elapsedMs)
{
    if (equalReadings < 3)
        return false;
    if (!atRequestedSize && (size == FreePanelSize::Kept || elapsedMs < kFreeMoveSettleMs))
        return false;
    return !movesPlace || atRequestedPlace || elapsedMs >= kFreeMoveSettleMs;
}
}
