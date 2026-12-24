pragma Singleton
import QtQuick

// The one clock of the motions that never end: an animated look's flow and
// breathing, the stands' own motion, a panel's slow float (SteadyPhase). It
// steps at the screen's own rate while the pointer is over a panel, and
// thirty times a second while it is away from all of them: such motions
// move less than a pixel from step to step then, and all the panel shows is
// drawn half as often. It rests while nothing holds it.
QtObject {
    id: clock

    property int holders: 0
    readonly property bool pointedAt: HologramClock.pointedAt > 0
    signal stepped(real seconds)

    function hold() {
        if (holders === 0)
            lastStep = Date.now()
        holders += 1
    }
    function release() {
        holders = Math.max(0, holders - 1)
    }

    property double lastStep: 0
    function step() {
        const now = Date.now()
        // A computer that slept, or a clock set back, moves nothing at once.
        const seconds = Math.max(0, Math.min(0.25, (now - lastStep) / 1000))
        lastStep = now
        stepped(seconds)
        HologramClock.carry()
    }
    readonly property bool running: holders > 0
    onRunningChanged: HologramClock.carried = running
    property FrameAnimation everyFrame: FrameAnimation {
        running: clock.holders > 0 && clock.pointedAt
        onTriggered: clock.step()
    }
    property Timer calmer: Timer {
        interval: 33
        repeat: true
        running: clock.holders > 0 && !clock.pointedAt
        onTriggered: clock.step()
    }
}
