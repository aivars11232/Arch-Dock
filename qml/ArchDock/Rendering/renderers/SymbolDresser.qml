import QtQuick
import QtQml.Models
import org.kde.kirigami as Kirigami
import "../SymbolStyles.js" as Styles

// Draws the letters and symbols of a whole widget in a symbol style: goes
// through the items it is made of, gives each text and each plain sign among
// them a SymbolDress, and goes through them again when it gets others. The
// widget lays itself out for the style's letters; without a style it is as
// Plasma made it.
Item {
    id: root

    property Item widget: null
    // As SymbolStyles.dress answers it, null for none.
    property var dress: null
    // Whether its letters are dark, on something light, and what they stand
    // on ({ r, g, b }, null while that is not known).
    property bool onLight: false
    property var ground: null

    readonly property bool on: widget !== null && dress !== null
    readonly property string letters: letterFace.family
    readonly property string signs: signFace.family

    visible: false
    onOnChanged: later()
    onWidgetChanged: { clear(); later() }

    // (The same file is read once, however many use it.)
    component Face: Instantiator {
        property string of: ""
        readonly property string family: object && object.status === FontLoader.Ready ? object.font.family : ""
        model: of.length > 0 ? [of] : []
        delegate: FontLoader {
            required property string modelData
            source: Qt.resolvedUrl("../" + Styles.fontFile(modelData))
        }
    }
    Face { id: letterFace; of: root.on && root.dress.family.length > 0 ? root.dress.id : "" }
    Face { id: signFace; of: !root.on ? "" : root.dress.id === "own" ? Styles.usualStyle : root.dress.id }

    // What is dressed and what is watched for others, by item.
    property var dressed: new Map()
    property var watched: new Map()
    property bool queued: false
    function later() {
        if (queued) return
        queued = true
        Qt.callLater(root.look)
    }
    function look() {
        // (Asked for before this went away, it may be called when it is gone.)
        if (typeof clear !== "function") return
        queued = false
        if (!on) {
            clear()
            return
        }
        const things = new Map(), holders = new Map(), found = []
        const through = function(item, depth) {
            for (const child of item.children) {
                // (What a dress draws lies beside what it dresses.)
                if (child.symbolMade === true)
                    continue
                // (A badge has its own colours, made to be read on each other.)
                if (child.customTextColor !== undefined && child.customColor !== undefined)
                    continue
                // (What lies on an icon is part of it.)
                if (child instanceof Text || child instanceof Kirigami.Icon)
                    found.push(child)
                else if (depth < 40) {
                    holders.set(child, watched.get(child) || watch.createObject(root, { target: child }))
                    through(child, depth + 1)
                }
            }
        }
        holders.set(widget, watched.get(widget) || watch.createObject(root, { target: widget }))
        if (widget instanceof Kirigami.Icon)
            found.push(widget)
        else
            through(widget, 0)
        // The last first: a text whose font goes after another's, as a date's
        // does after its time's, is dressed before that one changes.
        for (const item of found.reverse())
            things.set(item, dressed.get(item) || (item instanceof Text ? textDress.createObject(root, { target: item, usual: item.font.family })
                                                                        : iconDress.createObject(root, { target: item })))
        drop(dressed, things)
        drop(watched, holders)
        dressed = things
        watched = holders
    }
    // Lets go of those that are not kept.
    function drop(old, kept) {
        for (const [item, own] of Array.from(old).reverse()) {
            if (!own || kept.get(item) === own) continue
            if (own.on !== undefined) own.on = false
            own.destroy()
        }
    }
    function clear() {
        drop(dressed, new Map())
        drop(watched, new Map())
        dressed = new Map()
        watched = new Map()
    }
    Component.onDestruction: clear()

    Component {
        id: watch
        Connections { function onChildrenChanged() { root.later() } }
    }
    component Dress: SymbolDress {
        family: root.letters
        signFamily: root.signs
        style: root.dress
        onLight: root.onLight
        ground: root.ground
    }
    Component { id: textDress; Dress { } }
    Component { id: iconDress; Dress { icon: true } }
}
