import QtQuick
import "AnimationProfileRuntime.js" as Runtime

// The single motion controller for one icon entry.
//
// It receives events, asks AnimationProfileRuntime which tracks should run,
// runs each accepted track in its own MotionTrackRunner, and publishes the
// composed value per target/property. It never writes to a scene item and never
// touches the logical input area: the host binds visual transforms to the
// published channels, so a visual transform can never move a pointer target.
Item {
    id: root

    // Profile projections bound to this entry, and the catalog used to resolve
    // reduced-motion substitutes.
    property var profiles: []
    property var catalog: ({})

    property int entryIndex: 0
    property real intensity: 1
    property real speed: 1
    property bool reducedMotion: false

    property bool hovered: false
    property bool pressed: false
    property bool running: false
    property bool urgent: false
    property bool dropActive: false
    property bool revealed: false
    // Continuous motion is pointless when nothing can be seen; the composed
    // state simply reports no active tracks.
    property bool sceneVisible: true

    readonly property var motionState: ({
        hovered: root.hovered,
        pressed: root.pressed,
        running: root.running,
        urgent: root.urgent,
        dropActive: root.dropActive,
        revealed: root.revealed,
        visible: root.sceneVisible,
        reducedMotion: root.reducedMotion,
        entryIndex: root.entryIndex,
        intensity: root.intensity,
        speed: root.speed,
        pulses: root.livePulses
    })

    readonly property var composition: root.sceneVisible
        ? Runtime.compose(root.profiles, root.motionState, root.catalog)
        : ({ tracks: [], holds: [], conflicts: [], active: [] })

    readonly property var activeTracks: composition.tracks || []
    readonly property var conflicts: composition.conflicts || []
    readonly property var holds: composition.holds || []
    readonly property var activeProfileIds: composition.active || []
    readonly property bool hasConflict: conflicts.length > 0

    // Live one-shot events, as event name -> expiry timestamp.
    property var pulseDeadlines: ({})
    readonly property var livePulses: {
        const result = ({})
        const deadlines = pulseDeadlines || ({})
        for (const name in deadlines) {
            if (deadlines.hasOwnProperty(name))
                result[name] = true
        }
        return result
    }

    // Bumped by every runner so `channels` recomputes as animations advance.
    property int runnerRevision: 0

    function bumpRevision() {
        root.runnerRevision = root.runnerRevision + 1
    }

    readonly property var channels: {
        // Two dependencies, and only two: the track set, which says which
        // runners exist, and the revision, which advances as they animate.
        // Reading `trackRunners` itself would let object creation invalidate
        // this binding while it is still evaluating.
        const tracks = root.activeTracks
        const revision = root.runnerRevision
        const result = ({})
        const additive = ({})

        for (let index = 0; index < trackRunners.count; ++index) {
            const runner = trackRunners.objectAt(index)
            if (!runner || !runner.key)
                continue
            if (runner.colorTrack) {
                result[runner.key] = runner.colorValue
                continue
            }
            if (runner.blend === "add") {
                additive[runner.key] = (additive[runner.key] || 0)
                    + runner.displacement
                continue
            }
            result[runner.key] = runner.value
        }

        for (const key in additive) {
            if (!additive.hasOwnProperty(key))
                continue
            const property = key.split("/")[1] || ""
            result[key] = Runtime.restingValue(property) + additive[key]
        }

        const holdList = root.holds || []
        for (let holdIndex = 0; holdIndex < holdList.length; ++holdIndex) {
            const hold = holdList[holdIndex]
            const holdKey = hold.target + "/" + hold.property
            result[holdKey] = hold.property === "tint"
                ? hold.color : hold.value
        }
        return result
    }

    signal conflictDetected(var conflict)
    signal eventDispatched(string event)

    // Reads `channels`, so a binding on this function follows the animation.
    function channelValue(target, property) {
        const key = String(target) + "/" + String(property)
        const values = root.channels
        if (values.hasOwnProperty(key))
            return values[key]
        return Runtime.restingValue(property)
    }

    function hasChannel(target, property) {
        return root.channels.hasOwnProperty(
            String(target) + "/" + String(property))
    }

    // How long a one-shot event stays live: long enough for the profiles that
    // answer it to finish, and never zero. A track staggered along the panel
    // starts later for each place, which no profile's duration counts; an
    // endless profile plays for 600 ms once its last track has started, and on
    // to the end of the turn it is in, so that it stops where it rests.
    function pulseLifetime(event) {
        let longest = 0
        const list = root.profiles || []
        for (let index = 0; index < list.length; ++index) {
            const profile = list[index]
            if (!profile || Runtime.normalizeTrigger(profile.trigger) !== event)
                continue
            const total = Number(profile.totalDuration)
            const bounded = isFinite(total) && total > 0
            const tracks = profile.tracks || []
            const turn = bounded ? 0 : pulseTurn(profile)
            let started = 0
            for (let place = 0; place < tracks.length; ++place) {
                const stagger = Number(tracks[place].phase || 0) * Math.max(0, root.entryIndex)
                started = Math.max(started, stagger
                    + (bounded ? 0 : Number(tracks[place].delay || 0)))
            }
            longest = Math.max(longest, (bounded ? total : turn > 0 ? Math.ceil(600 / turn) * turn : 600) + started)
        }
        const scaled = longest / Math.max(0.05, Math.min(10, Number(root.speed) || 1))
        return Math.max(120, Math.round(scaled || 0))
    }

    // How long the longest track of an endless profile takes to be where it
    // started again, and the longest of those that answer an event.
    function pulseTurn(profile) {
        return (profile.tracks || []).reduce(function(longest, track) {
            return Math.max(longest, Number(track.duration || 0) * (track.direction === "alternate" ? 2 : 1)) }, 0)
    }
    function pulseTurns(event) {
        return (root.profiles || []).reduce(function(longest, profile) {
            return !profile || Runtime.normalizeTrigger(profile.trigger) !== event || Number(profile.totalDuration) > 0
                ? longest : Math.max(longest, root.pulseTurn(profile)) }, 0)
            / Math.max(0.05, Math.min(10, Number(root.speed) || 1))
    }

    // When an event that comes now ends. An endless movement that still plays
    // is not started again: it goes on for as many turns as last long enough.
    function pulseEnd(event, now) {
        const lifetime = pulseLifetime(event), turn = pulseTurns(event)
        const ends = Number((root.pulseDeadlines || ({}))[event] || 0)
        if (!(turn > 0) || ends <= now || ends - now > lifetime + turn)
            return now + lifetime
        const least = now + Math.max(120, 600 / Math.max(0.05, Math.min(10, Number(root.speed) || 1)))
        return ends + Math.max(0, Math.ceil((least - ends) / turn)) * turn
    }

    // Delivers one event. State events are derived from the state properties,
    // so only discrete events are accepted here.
    function dispatch(event) {
        const name = Runtime.normalizeTrigger(event)
        if (name === "" || !Runtime.isPulseEvent(name))
            return false
        const next = ({})
        const deadlines = root.pulseDeadlines || ({})
        for (const existing in deadlines) {
            if (deadlines.hasOwnProperty(existing))
                next[existing] = deadlines[existing]
        }
        next[name] = pulseEnd(name, Date.now())
        root.pulseDeadlines = next
        pulseExpiry.reschedule()
        root.eventDispatched(name)
        return true
    }

    function isPulseLive(event) {
        return Boolean(root.livePulses[Runtime.normalizeTrigger(event)])
    }

    // Terminates every running track and clears pending events, leaving each
    // property at its resting value.
    function reset() {
        for (let index = 0; index < trackRunners.count; ++index) {
            const runner = trackRunners.objectAt(index)
            if (runner)
                runner.rest()
        }
        root.pulseDeadlines = ({})
        pulseExpiry.stop()
        root.runnerRevision = root.runnerRevision + 1
    }

    // A profile change must not leave a half-applied transform behind: the old
    // runners are torn down and the new set starts from its own origin.
    onProfilesChanged: reset()
    onReducedMotionChanged: reset()

    onConflictsChanged: {
        const list = root.conflicts || []
        for (let index = 0; index < list.length; ++index)
            root.conflictDetected(list[index])
    }

    width: 0
    height: 0
    visible: false

    Instantiator {
        id: trackRunners

        model: root.activeTracks
        delegate: MotionTrackRunner {
            required property var modelData

            track: modelData
            active: true
            onValueChanged: root.runnerRevision = root.runnerRevision + 1
            onColorValueChanged: root.runnerRevision = root.runnerRevision + 1
        }

        // Deferred: a runner can be created while `channels` is evaluating, and
        // bumping the revision from inside that evaluation would invalidate the
        // binding that caused it.
        onObjectAdded: Qt.callLater(root.bumpRevision)
        onObjectRemoved: Qt.callLater(root.bumpRevision)
    }

    Timer {
        id: pulseExpiry

        repeat: false

        function reschedule() {
            const deadlines = root.pulseDeadlines || ({})
            const now = Date.now()
            let nearest = -1
            for (const name in deadlines) {
                if (!deadlines.hasOwnProperty(name))
                    continue
                if (nearest < 0 || deadlines[name] < nearest)
                    nearest = deadlines[name]
            }
            if (nearest < 0) {
                stop()
                return
            }
            interval = Math.max(1, nearest - now)
            restart()
        }

        onTriggered: {
            const deadlines = root.pulseDeadlines || ({})
            const now = Date.now()
            const next = ({})
            let changed = false
            for (const name in deadlines) {
                if (!deadlines.hasOwnProperty(name))
                    continue
                // One further off than its event lasts (with the turn a
                // second one may add) was set before the computer's clock was
                // set back: it is over too.
                const left = deadlines[name] - now
                if (left > 0 && left <= root.pulseLifetime(name) + root.pulseTurns(name))
                    next[name] = deadlines[name]
                else
                    changed = true
            }
            if (changed)
                root.pulseDeadlines = next
            reschedule()
        }
    }
}
