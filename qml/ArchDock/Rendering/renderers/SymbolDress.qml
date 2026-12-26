import QtQuick
import org.kde.kirigami as Kirigami
import "../SymbolStyles.js" as Styles

// Draws one of a widget's texts, or one of its icons, in a symbol style: a text
// in the style's letters, an icon that shows a symbol the style has (Wi-Fi,
// battery, sound …) as that symbol, any other plain sign as it is but solid.
// The widget's own item stays what and where it is; let go (`on` false) it is
// as Plasma made it.
QtObject {
    id: root

    // A Text, or a Kirigami.Icon (`icon`), of the widget's.
    property Item target: null
    property bool icon: false
    // The families of the style's letters ("" for the text's own) and of its
    // symbols, and the style (SymbolStyles.dress).
    property string family: ""
    property string signFamily: ""
    property var style: null
    // Whether it stands on something light, and on what.
    property bool onLight: false
    property var ground: null
    property bool on: true
    // The font the widget gave a text.
    property string usual: ""

    readonly property bool there: on && target !== null && style !== null
    // A text that draws signs of a font of its own keeps that font.
    readonly property bool ownSigns: there && !icon && Styles.holdsSigns(target.text, usual)
    readonly property bool lettered: there && !icon && family.length > 0 && !ownSigns
    readonly property bool plain: there && icon && !laden(target, 0)
    readonly property string symbol: plain && signFamily.length && shaded ? Styles.symbolFor(target.source) : ""
    readonly property bool signed: symbol.length > 0
    // Its own shape, drawn solid (without a shader it stays flat).
    readonly property bool shaded: there && target.GraphicsInfo.api !== GraphicsInfo.Software
    // (Little pictures in a text keep their colours: it stays flat.)
    readonly property bool solid: shaded && target.visible && (icon ? signed || (plain && Styles.isSign(target.source, target.isMask))
                                                                    : !Styles.holdsPictures(target.text))
    // Whether something else is drawn on an icon, a number or a badge, which
    // would be lost with it: such a one stays as Plasma draws it.
    function laden(item, depth) {
        for (const child of item.children)
            if (child.visible && child.width > 0 && child.height > 0 && ((child instanceof Text && child.text.length > 0) || child instanceof Rectangle
                    || child instanceof Image || child instanceof Kirigami.Icon || (depth < 4 && laden(child, depth + 1))))
                return true
        return false
    }
    readonly property var look: there ? Styles.worn(style, symbol, onLight, ground) : null
    readonly property real density: target ? target.Screen.devicePixelRatio : 1
    readonly property int around: 6

    readonly property real letterSize: !solid ? 16 : icon ? Math.min(target.width, target.height)
        : lettered && target.lineCount > 0 ? target.contentHeight / target.lineCount / Styles.lineHeight : Math.max(4, target.fontInfo.pixelSize)
    readonly property real middle: !solid ? 0 : icon ? target.height / 2
        : (target.verticalAlignment === Text.AlignTop ? 0 : target.verticalAlignment === Text.AlignBottom ? target.height - target.contentHeight
            : (target.height - target.contentHeight) / 2) + target.contentHeight / 2
    readonly property list<QtObject> parts: [
        Binding {
            target: root.icon ? null : root.target
            when: root.lettered
            property: "font.family"
            value: root.family
        },
        Binding {
            target: root.icon ? null : root.target
            when: root.solid
            property: "renderType"
            value: Text.QtRendering
        },
        Binding {
            target: root.target ? root.target.layer : null
            when: root.solid
            property: "effect"
            value: root.signed ? signMade : solidMade
        },
        Binding {
            target: root.target ? root.target.layer : null
            when: root.solid
            property: "sourceRect"
            value: root.target ? Qt.rect(-root.around, -root.around, root.target.width + 2 * root.around, root.target.height + 2 * root.around)
                               : Qt.rect(0, 0, 0, 0)
        },
        Binding {
            target: root.target ? root.target.layer : null
            when: root.solid
            property: "textureSize"
            // (An icon under a symbol is not seen itself.)
            value: !root.target ? Qt.size(0, 0) : root.signed ? Qt.size(1, 1)
                : Styles.fineness(root.target.width + 2 * root.around, root.target.height + 2 * root.around, root.density)
        },
        Binding {
            target: root.target ? root.target.layer : null
            when: root.solid
            property: "smooth"
            value: true
        },
        Binding {
            target: root.target ? root.target.layer : null
            when: root.solid
            property: "enabled"
            value: true
        }
    ]
    readonly property Component solidMade: Component {
        SolidText {
            look: root.look
            letters: root.letterSize
            middle: root.middle
            around: root.around
        }
    }

    // Drawn in an icon's place.
    readonly property Component signMade: Component {
        Item {
            property var source: null
            // (For the SymbolDresser, which leaves it alone.)
            readonly property bool symbolMade: true
            SymbolSign {
                anchors.centerIn: parent
                symbol: root.symbol
                family: root.signFamily
                look: root.look
                letters: !root.target ? 16 : root.target.paintedWidth > 0 ? Math.min(root.target.paintedWidth, root.target.paintedHeight)
                    : Math.min(root.target.width, root.target.height)
            }
        }
    }
}
