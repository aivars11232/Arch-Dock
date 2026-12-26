import QtQuick

// What hangs by its top, as a light thing does on a string: pushed, it swings
// from side to side, less each time, and settles. At rest nothing here runs.
FrameAnimation {
    id: root

    // How far it hangs to one side now, in degrees, clockwise about its top.
    property real angle: 0
    // How long it takes there and back, in seconds, and how much of its swing
    // is left after that.
    property real period: 0.8
    readonly property real kept: held ? 0.001 : 0.5
    // Taken hold of, it hangs still soon.
    property bool held: false

    readonly property real beat: 2 * Math.PI / Math.max(0.05, period)
    readonly property real drag: -Math.log(kept) / Math.max(0.05, period)
    // Degrees a second.
    property real speed: 0

    // Pushed to the right (`way` 1) or to the left (-1), as far as `far`
    // degrees from where it hangs at rest. Pushed again while it swings, it
    // goes on from where it is, and not much farther than that.
    function push(way: real, far: real) {
        held = false
        const most = far * beat / Math.pow(kept, 0.25)
        speed = Math.max(-1.2 * most, Math.min(1.2 * most, speed - way * most))
        if (speed !== 0) running = true
    }
    // As far as it gets in `seconds` (however long a frame takes, the same).
    function swing(seconds: real) {
        const fall = Math.exp(-drag * seconds), c = Math.cos(beat * seconds), s = Math.sin(beat * seconds)
        const at = angle, v = speed
        angle = fall * (at * c + (v + drag * at) / beat * s)
        speed = fall * (v * c - ((beat * beat + drag * drag) * at + drag * v) / beat * s)
        // (Less than a third of a pixel at the foot of an icon.)
        if (Math.abs(angle) < 0.25 && Math.abs(speed) < 0.25 * beat) {
            running = false
            angle = 0
            speed = 0
        }
    }

    running: false
    onTriggered: swing(Math.min(0.05, frameTime))
}
