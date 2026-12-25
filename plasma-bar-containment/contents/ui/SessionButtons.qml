// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.plasma.core as PlasmaCore

// The buttons of Plasma's power widget (Lock/Logout), or its user switcher as
// one button, on an Arch Dock bar. On a blade's hilt, and in the place any other
// decoration has for it (PanelScene.barLauncherPlace), there is room for one:
// where the widget has several, one opens them (`folds`), and they come out of
// it (HiltButtons). And icons of the viewer's own for them, which those widgets
// have no setting for: an icon is chosen from the widget's menu, for the button
// it was opened on, and kept with the widget's settings (BarCorona::ownIcons).
Item {
    id: root

    required property var plasmaApplet
    required property Item applet
    property var corona: null
    // It stands as a part of a blade's hilt: the piece it is, the screen edge
    // the bar stands on, and how the hilt is drawn (PanelScene.barLauncherPlace).
    property bool onHilt: false
    property Item handle: null
    // Not while the bar is edited or its hilt slid.
    property bool still: true
    property int edge: PlasmaCore.Types.BottomEdge
    property var look: null

    // The buttons the widget shows, in its order: {key, title, text, icon, own}.
    property var buttons: []
    readonly property bool folds: onHilt && buttons.length > 1
    // What stands on the hilt.
    readonly property string hiltIcon: folds ? String(own.open || "system-shutdown")
        : buttons.length ? String(buttons[0].icon) : ""
    readonly property string title: String(plasmaApplet.title || "")
    readonly property bool open: window.item !== null && window.item.open

    readonly property bool powerWidget: String(plasmaApplet.pluginName) === "org.kde.plasma.lock_logout"
    // What holds the power widget's buttons, laid out one after another.
    readonly property Item buttonRow: powerWidget && applet ? applet.fullRepresentationItem : null
    // The icons chosen, by the button's name in its widget; `open` for the one
    // on the hilt that opens the others.
    property var own: corona && typeof corona.ownIcons === "function" ? corona.ownIcons(plasmaApplet) : ({})

    visible: false

    function shownButtons() {
        if (!powerWidget)
            return [{ key: "user", title: root.title, text: "", icon: String(own.user || plasmaApplet.icon || ""), own: Boolean(own.user) }]
        return Array.from(buttonRow ? buttonRow.children : []).filter(child => child.configKey !== undefined && child.visible)
            .map(child => ({ key: String(child.configKey), title: String(child.mainText || ""), text: String(child.subText || ""),
                             icon: String(child.model.icon || ""), own: Boolean(own[child.configKey]) }))
    }
    // The power widget draws its buttons from a list of its own, which it makes
    // anew when their order is changed: the icons chosen are put into it.
    function putOwnIcons() {
        for (const child of buttonRow ? buttonRow.children : []) {
            const list = child.count !== undefined ? child.model : null
            if (!list || typeof list.setProperty !== "function")
                continue
            for (let k = 0; k < list.count; ++k) {
                const icon = own[list.get(k).configKey]
                if (icon && list.get(k).icon !== icon)
                    list.setProperty(k, "icon", icon)
            }
        }
    }
    function update() {
        // Out of sight for a moment, it says none of its buttons is shown.
        if (powerWidget && (!buttonRow || !buttonRow.visible))
            return
        putOwnIcons()
        const next = shownButtons()
        if (JSON.stringify(next) !== JSON.stringify(buttons))
            buttons = next
    }
    function setIcon(key, icon) {
        if (!key || !corona || typeof corona.setOwnIcon !== "function")
            return
        corona.setOwnIcon(plasmaApplet, key, icon)
        own = corona.ownIcons(plasmaApplet)
        // The list made anew has the widget's own icons again.
        if (!own[key] && buttonRow && typeof buttonRow.buildOrderedModel === "function")
            buttonRow.buildOrderedModel()
        update()
    }
    onButtonRowChanged: Qt.callLater(root.update)
    Component.onCompleted: {
        plasmaApplet.contextualActions.push(chooseAction)
        plasmaApplet.contextualActions.push(defaultAction)
        Qt.callLater(root.update)
    }
    Connections {
        target: root.buttonRow
        ignoreUnknownSignals: true
        function onChildrenChanged() { Qt.callLater(root.update) }
        function onVisibleButtonsChanged() { Qt.callLater(root.update) }
        function onVisibleChanged() { Qt.callLater(root.update) }
    }

    // On the hilt the widget lies unseen under its one button, and does nothing
    // of its own there where that opens the others.
    Binding {
        when: root.folds && root.applet !== null
        target: root.applet
        property: "enabled"
        value: false
        restoreMode: Binding.RestoreBindingOrValue
    }
    readonly property bool opens: folds && still
    onOpensChanged: if (!opens && window.item) window.item.closeNow()
    // Made as the pointer comes to the hilt's button, so that they are drawn
    // once it is pressed.
    function prepare() { if (opens) window.active = true }
    function toggle() {
        if (open) {
            window.item.close()
        } else if (opens) {
            window.active = true
            window.item.show()
        }
    }
    function chooseIcon(key) { chooser.choose(key) }
    function press(key) {
        for (const child of buttonRow ? buttonRow.children : [])
            if (child.configKey === key)
                buttonRow.performOperation(child.operation)
    }
    Loader {
        id: window
        active: false
        source: "HiltButtons.qml"
        onLoaded: {
            item.handle = Qt.binding(() => root.handle)
            item.edge = Qt.binding(() => root.edge)
            item.look = Qt.binding(() => root.look)
            item.buttons = Qt.binding(() => root.buttons)
        }
        Connections {
            target: window.item
            function onPressed(key) { root.press(key) }
            function onIconWanted(key, title) { root.chooseIcon(key) }
            function onIconDropped(key) { root.setIcon(key, "") }
        }
    }

    // The button the menu was opened on.
    property var pointed: null
    Connections {
        target: root.plasmaApplet
        ignoreUnknownSignals: true
        function onIconChanged() { Qt.callLater(root.update) }
        function onActivated() { if (root.opens && !root.open) root.toggle() }
        function onContextualActionsAboutToShow() {
            if (root.folds) {
                root.pointed = { key: "open", title: root.title, own: Boolean(root.own.open) }
                return
            }
            const under = Array.from(root.buttonRow ? root.buttonRow.children : [])
                .find(child => child.configKey !== undefined && child.containsMouse === true)
            root.pointed = root.buttons.length === 1 ? root.buttons[0]
                : under ? root.buttons.find(button => button.key === under.configKey) || null : null
        }
    }
    // The user switcher shows an icon only as a part of a hilt.
    readonly property bool iconsShow: pointed !== null && (powerWidget || onHilt)
    PlasmaCore.Action {
        id: chooseAction
        text: root.pointed ? qsTr("Choose Icon for “%1”…").arg(root.pointed.title) : ""
        icon.name: "preferences-desktop-icons"
        visible: root.iconsShow
        onTriggered: chooser.choose(root.pointed.key)
    }
    PlasmaCore.Action {
        id: defaultAction
        text: root.pointed ? qsTr("Default Icon for “%1”").arg(root.pointed.title) : ""
        icon.name: "edit-undo"
        visible: root.iconsShow && root.pointed.own
        onTriggered: root.setIcon(root.pointed.key, "")
    }
    // KDE's own icon chooser, as Plasma's launchers open for theirs.
    Loader {
        id: chooser
        property string key: ""
        function choose(button) {
            key = button
            active = true
            item.open()
        }
        active: false
        source: "IconChooser.qml"
        Connections {
            target: chooser.item
            function onChosen(icon) { root.setIcon(chooser.key, icon) }
        }
    }
}
