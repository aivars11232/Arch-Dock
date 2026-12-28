import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore

// An icon's name on hover beside an edge panel or a bar, or what a panel along
// a side edge has to say, on the desktop's side: a small window of its own,
// which Plasma places as it places its own panels' tooltips. Drawn in the
// panel's own window, the name landed inside the panel, over the icons. It is
// attached to a line along the edge through the icon (EdgeAttachLine), as the
// window list is, so it stays on its icon, and it takes no input.
PlasmaCore.Dialog {
    id: root

    property string text: ""
    property string panelEdge: "bottom"
    // The hovered icon's pointer area, or the dock: the text opens against it.
    property Item anchorItem: null
    readonly property bool alongWidth: panelEdge !== "left" && panelEdge !== "right"
    property Item placementItem: null
    // A Dialog's default property is its main item, so the line's component
    // is a property.
    readonly property Component placementComponent: Component {
        EdgeAttachLine { alongWidth: root.alongWidth }
    }
    function attach() {
        if (placementItem) placementItem.destroy()
        placementItem = anchorItem ? placementComponent.createObject(anchorItem) : null
    }
    onAnchorItemChanged: attach()
    Component.onCompleted: if (anchorItem && !placementItem) attach()
    Component.onDestruction: if (placementItem) placementItem.destroy()

    objectName: "nameTipHost"
    visualParent: placementItem
    type: PlasmaCore.Dialog.Tooltip
    // Click-through: an empty input region (Plasma's outputOnly acts on
    // on-screen displays only), so the pointer stays on the icon even where
    // the name's box meets it.
    flags: Qt.WindowDoesNotAcceptFocus | Qt.WindowTransparentForInput
    location: panelEdge === "top" ? PlasmaCore.Types.TopEdge
        : panelEdge === "left" ? PlasmaCore.Types.LeftEdge
        : panelEdge === "right" ? PlasmaCore.Types.RightEdge
        : PlasmaCore.Types.BottomEdge
    visible: text.length > 0 && visualParent !== null

    mainItem: QQC2.Label {
        objectName: "nameTipText"
        text: root.text
        textFormat: Text.PlainText
        padding: Kirigami.Units.smallSpacing
        // As large as its text, so a name that changes while shown grows the
        // window with it; a sentence, or a long file name, goes on over
        // several lines.
        wrapMode: Text.Wrap
        width: Math.min(implicitWidth, Kirigami.Units.gridUnit * 20)
        height: implicitHeight
    }
}
