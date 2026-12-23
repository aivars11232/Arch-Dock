import QtQuick

// One motion that repeats for as long as it runs: `phase` goes from 0 to 1
// every `duration` milliseconds, on the clock all such motions share
// (MotionClock). It keeps its place while it rests.
QtObject {
    id: motion

    property bool running: false
    property real duration: 1000
    property real phase: 0
    // The same, smoothly there and back: 0 at either end, 1 halfway.
    readonly property real beat: (1 - Math.cos(phase * 2 * Math.PI)) / 2

    property bool holding: false
    function follow(run) {
        if (run === holding)
            return
        holding = run
        if (run)
            MotionClock.hold()
        else
            MotionClock.release()
    }
    onRunningChanged: follow(running)
    Component.onCompleted: follow(running)
    Component.onDestruction: follow(false)

    property Connections steps: Connections {
        target: MotionClock
        enabled: motion.running
        function onStepped(seconds) {
            motion.phase = (motion.phase + seconds * 1000 / Math.max(1, motion.duration)) % 1
        }
    }
}
