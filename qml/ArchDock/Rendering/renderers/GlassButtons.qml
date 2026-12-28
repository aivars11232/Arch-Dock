import QtQuick
import org.kde.kirigami as Kirigami
import ArchDock.Rendering 1.0

// The buttons that come out of a bar's power button on a look with no pieces of
// its own for them (HiltButtons2D): the bubbles of glass its widgets stand on,
// each with the button's plain symbol, in the same colour or style.
Item {
    id: root

    property var buttons: null
    // What they are drawn in, which may lie elsewhere than the buttons do.
    property Item room: null
    readonly property var look: buttons.glass
    readonly property var made: look.made || WidgetGlassRules.made(({}), null)
    // On the panel itself the glass shows the panel's own look (`sees`, which
    // lies as `room` does), and there may be none (`none`).
    readonly property bool onPanel: look.onPanel === true
    readonly property color ink: (onPanel ? look.lightInk === true : made.light) ? "#fcfcfc" : "#232629"

    Repeater {
        model: root.buttons.icons.length
        Item {
            id: button
            required property int index
            readonly property var own: root.buttons.icons[index] || ({ icon: "", colour: "", symbolColour: "" })
            readonly property var stand: root.buttons.standing(index)
            readonly property point middle: root.buttons.middleOf(index)
            readonly property bool pointed: root.buttons.pointed === index
            objectName: "glass-button-" + index
            width: root.buttons.size
            height: width
            x: middle.x - root.room.x - width / 2 + stand.x
            y: middle.y - root.room.y - height / 2 + stand.y
            scale: stand.scale * (root.buttons.pressed === index ? 0.94 : pointed ? 1.06 : 1)
            rotation: stand.turn
            opacity: stand.opacity
            Behavior on scale {
                enabled: root.buttons.out >= 1 && Boolean(root.buttons.motion) && root.buttons.motion.pace > 0
                NumberAnimation { duration: 100 }
            }
            // The bar under its glass, which goes no further than the bubble.
            Rectangle {
                id: bar
                visible: !root.onPanel || Boolean(button.own.colour)
                readonly property var under: root.look.under || ({ r: 0.5, g: 0.5, b: 0.5 })
                anchors.fill: parent
                radius: WidgetGlassRules.outline(root.look.shape || "round", width, root.look.worn || null).corner
                color: button.own.colour ? button.own.colour : Qt.rgba(under.r, under.g, under.b, 0.85)
            }
            WidgetGlass {
                readonly property point from: bar.visible ? Qt.point(0, 0) : Qt.point(button.middle.x - button.width / 2, button.middle.y - button.height / 2)
                x: -from.x
                y: -from.y
                width: from.x + button.width
                height: from.y + button.height
                visible: !(root.onPanel && root.look.none === true)
                look: bar.visible ? bar : root.look.sees || null
                places: [{ x: from.x, y: from.y, width: button.width, height: button.height }]
                glass: root.made
                shape: root.look.shape || "round"
                worn: root.look.worn || null
                shine: root.look.shine === undefined ? 0.6 : root.look.shine
            }
            Item {
                id: sign
                anchors.centerIn: parent
                width: Math.round(parent.width * 0.5)
                height: width
                Kirigami.Icon {
                    anchors.fill: parent
                    source: button.own.icon
                    color: button.own.symbolColour ? button.own.symbolColour : root.ink
                }
            }
            SymbolDresser {
                widget: button.own.symbolColour ? null : sign
                dress: root.look.dress || null
                onLight: !(root.onPanel ? root.look.lightInk === true : root.made.light)
                ground: root.look.ground || null
            }
        }
    }
}
