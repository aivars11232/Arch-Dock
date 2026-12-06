import QtQuick
import QtQuick.Window

// What a popup beside an edge panel or a bar is attached to: a line through
// its parent (an icon's point) along the edge, a screen's length past it on
// both sides, and the parent itself across the edge. Plasma moves an applet
// popup to the middle of the screen when that middle lies within half the
// popup's length, less a third of its attachment's length, of the popup's
// own middle (PlasmaQuick::Dialog::popupPosition); attached to a line this
// long, the popup stays on its icon. `alongWidth`: the edge runs across the
// screen (a top or bottom one).
Item {
    property bool alongWidth: true
    readonly property int reach: Math.ceil(Math.max(1, Screen.width, Screen.height))
    x: alongWidth ? -reach : 0
    y: alongWidth ? 0 : -reach
    width: (parent ? parent.width : 1) + (alongWidth ? 2 * reach : 0)
    height: (parent ? parent.height : 1) + (alongWidth ? 0 : 2 * reach)
}
