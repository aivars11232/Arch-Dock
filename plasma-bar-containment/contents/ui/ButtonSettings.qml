// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kquickcontrols as KQuickControls
import ArchDock.Rendering 1.0

// The buttons on a bar's panel, the application menu's and the power widget's
// with those that come out of it, as they are drawn there: the colours of each,
// its icon, their order, a row taken hold of and slid to its place, and how they
// move. What is changed is changed on the panel at once.
Window {
    id: root

    // {token, key, title, icon, launcher, own, sub, colour, symbolColour} each,
    // in the order they are seen: which widget's and which button of it, `own`
    // where the icon is one of the viewer's, `sub` for one that comes out of the
    // power widget's button.
    property var rows: []
    // How they are drawn on the panel (PanelScene.barLauncherPlace, `look`).
    property var look: null
    // How they move, { hover, click, opening, speed }: the names below; and how
    // long a short movement takes (ButtonPictures).
    property var movement: ({ hover: "", click: "", opening: "", speed: 1 })
    property real pace: Kirigami.Units.longDuration
    signal coloured(var row, string colour, string symbolColour)
    signal moved(var row, int by)
    signal iconWanted(var row)
    signal iconDropped(var row)
    signal movementChosen(string kind, var value)

    // (By a text of what they depend on, as the look is another object each
    // time the panel is drawn.)
    readonly property string designedFor: {
        const under = glass && glass.under || { r: 0.5, g: 0.5, b: 0.5 }
        return JSON.stringify([look ? String(look.decoration) : "", look ? look.choices : ({}),
                               glass ? { r: under.r, g: under.g, b: under.b } : null, glass !== null && glass.lightInk === true])
    }
    readonly property var designed: {
        const own = JSON.parse(designedFor)
        return own[2] ? { button: named(own[2]), symbol: own[3] ? "#fcfcfc" : "#232629" } : drawer.designedColours(own[0], own[1])
    }
    // On a bar without a decoration they are bubbles of glass, which move in
    // one way only; the application menu's is an icon like the dock's own there,
    // and takes no colours.
    readonly property var glass: look && look.glass ? look.glass : null
    readonly property var paintable: rows.filter(row => !(glass && row.launcher))
    // Those on the panel, then those that come out of one of them.
    readonly property var groups: {
        const on = rows.filter(row => !row.sub), found = [{ title: qsTr("On the panel"), rows: on }]
        for (const row of on) {
            const out = rows.filter(other => other.sub && other.token === row.token)
            if (out.length)
                found.push({ title: qsTr("Come out of “%1”").arg(row.title), rows: out })
        }
        return found
    }
    // Colours that go together, for all of them at once: `of` a button's name and
    // its place among them gives its own and its symbol's, two empty ones as the
    // look has them.
    function pair(button, symbol) { return () => [button, symbol] }
    readonly property var themes: [
        { name: qsTr("Original"), of: pair("", "") },
        { name: qsTr("Signals"), of: key => [({ launcher: "#1d5fbf", open: "#b3261e", requestShutDown: "#b3261e", requestReboot: "#c26a00",
            lockScreen: "#1f7a4d", suspendToRam: "#3f5fa8", suspendToDisk: "#4a4f86", switchUser: "#0f7f8c", user: "#0f7f8c" })[key]
            || "#7a3fa0", "#ffffff"] },
        { name: qsTr("Rainbow"), of: (key, k) => [named(Qt.hsva((k * 0.137 + 0.6) % 1, 0.78, 0.8, 1)), "#ffffff"] },
        { name: qsTr("Candy"), of: (key, k) => [["#ff9ecb", "#9ed8ff", "#ffe38f", "#b6f2b0", "#cdb4ff"][k % 5], "#4a2a55"] },
        { name: qsTr("Gold"), of: pair("#d9a93a", "#1b1408") },
        { name: qsTr("Black gold"), of: pair("#17130c", "#f3c768") },
        { name: qsTr("Silver"), of: pair("#c4cad3", "#1f242c") },
        { name: qsTr("Copper"), of: pair("#b4622d", "#fff0dc") },
        { name: qsTr("Ruby"), of: pair("#8a1224", "#ffd9c7") },
        { name: qsTr("Emerald"), of: pair("#0e6b43", "#d8ffe6") },
        { name: qsTr("Sapphire"), of: pair("#173f9c", "#dbe8ff") },
        { name: qsTr("Amethyst"), of: pair("#5b2a91", "#f2dcff") },
        { name: qsTr("Ice"), of: pair("#d6e8f7", "#1a5fa8") },
        { name: qsTr("Lava"), of: pair("#1d0f0a", "#ff7a2a") },
        { name: qsTr("Neon"), of: pair("#120b24", "#45f3e2") },
        { name: qsTr("Alien"), of: pair("#07150c", "#5dff8f") }
    ]
    readonly property var movements: [
        { kind: "hover", label: qsTr("Pointed at:"), ways: [["", qsTr("As the look has it")], ["none", qsTr("Nothing")], ["grow", qsTr("Grows")], ["rise", qsTr("Rises")],
            ["light", qsTr("Lights up")], ["swing", qsTr("Swings")], ["wobble", qsTr("Wobbles")], ["breathe", qsTr("Breathes")], ["turn", qsTr("Turns round")]] },
        { kind: "click", label: qsTr("Clicked:"), ways: [["none", qsTr("Nothing")], ["press", qsTr("Sinks in")], ["bounce", qsTr("Bounces")],
            ["turn", qsTr("Turns round")], ["flash", qsTr("Flashes")], ["ring", qsTr("Ring of light")]] },
        { kind: "opening", label: qsTr("Coming out:"), ways: [["", qsTr("As the look has it")], ["each", qsTr("One after another")],
            ["pop", qsTr("Pop up")], ["roll", qsTr("Roll out")], ["fade", qsTr("Fade in")], ["none", qsTr("At once")]] }
    ]
    // Whether any button comes out of another.
    property bool comesOut: true
    readonly property var offered: movements.filter(own => own.kind === "opening" ? comesOut : !glass)
    // A movement just chosen is shown on the drawings here.
    property string shown: ""
    function tryOut(kind) {
        shown = ""
        shown = kind
        over.interval = kind === "click" ? 160 : 1100
        over.restart()
    }
    Timer {
        id: over
        onTriggered: root.shown = ""
    }

    title: qsTr("Buttons on the Panel")
    flags: Qt.Dialog
    width: Math.max(Kirigami.Units.gridUnit * 30, page.implicitWidth + 2 * page.anchors.margins)
    height: Math.min(Screen.height * 0.85, page.implicitHeight + 2 * page.anchors.margins)
    minimumWidth: Kirigami.Units.gridUnit * 26
    minimumHeight: Math.min(height, Kirigami.Units.gridUnit * 16)
    color: Kirigami.Theme.backgroundColor

    // A colour as it is kept; two hexadecimal digits for each part.
    function named(colour) { return "#" + [colour.r, colour.g, colour.b].map(part =>
        Math.round(part * 255).toString(16).padStart(2, "0")).join("") }

    component Colour: KQuickControls.ColorButton {
        id: button
        property string chosen: ""
        property string own: "#808080"
        signal picked(string colour)
        showAlphaChannel: false
        // (The button breaks a binding of its own when a colour is picked.)
        Binding {
            target: button
            property: "color"
            value: button.chosen || button.own
        }
        onAccepted: colour => picked(root.named(colour))
        // Its dialog shows here what is tried in it, and leaves it on Cancel.
        Component.onCompleted: {
            const dialog = Array.from(resources).find(own => own.rejected !== undefined && own.selectedColor !== undefined)
            if (dialog)
                dialog.rejected.connect(() => dialog.selectedColor = button.chosen || button.own)
        }
        Controls.ToolTip.text: chosen ? dialogTitle : qsTr("%1: as designed").arg(dialogTitle)
        Controls.ToolTip.visible: hovered
        Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
    }
    // One that is not needed just now leaves its place empty.
    component Small: Controls.ToolButton {
        display: Controls.AbstractButton.IconOnly
        opacity: enabled ? 1 : 0
        Controls.ToolTip.text: text
        Controls.ToolTip.visible: hovered
        Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
    }

    component Row_: Controls.ItemDelegate {
        id: line
        property var row: ({ title: "", key: "", colour: "", symbolColour: "", icon: "", launcher: false, own: false })
        property alias handle: grip.data
        readonly property bool plain: root.glass !== null && row.launcher === true
        signal stepped(int by)
        hoverEnabled: true
        down: false
        topPadding: Kirigami.Units.smallSpacing
        bottomPadding: Kirigami.Units.smallSpacing
        leftPadding: Kirigami.Units.smallSpacing
        rightPadding: Kirigami.Units.smallSpacing
        Accessible.name: row.title
        Accessible.description: qsTr("Up and Down change its place")
        Keys.onUpPressed: stepped(-1)
        Keys.onDownPressed: stepped(1)
        contentItem: RowLayout {
            spacing: Kirigami.Units.largeSpacing
            Item {
                id: grip
                implicitWidth: Kirigami.Units.iconSizes.smallMedium
                implicitHeight: implicitWidth
            }
            // As it is drawn on the panel.
            Item {
                implicitWidth: Kirigami.Units.gridUnit * 2.8
                implicitHeight: implicitWidth
                clip: true
                HiltButtons2D {
                    id: drawn
                    readonly property real large: parent.width * 0.84
                    readonly property real scaling: root.look && Number(root.look.size) > 0 ? large / Number(root.look.size) : 1
                    anchors.fill: parent
                    visible: !line.plain
                    joined: false
                    glass: root.glass
                    decoration: root.look ? String(root.look.decoration) : ""
                    choices: root.look ? root.look.choices : ({})
                    halfWidth: root.look ? Number(root.look.halfWidth) * scaling : 1
                    buttonSize: large
                    icons: [{ icon: line.row.icon, button: !line.row.launcher, colour: line.row.colour, symbolColour: line.row.symbolColour }]
                    way: ({ x: 0, y: -1 })
                    origin: Qt.point(width / 2, height / 2 + step)
                    motion: ({ hover: root.movement.hover, click: root.movement.click, opening: root.movement.opening, pace: root.pace })
                    pointed: area.containsMouse || root.shown === "hover" ? 0 : -1
                    pressed: area.pressed || root.shown === "click" ? 0 : -1
                    readonly property bool comes: root.shown === "opening" && line.row.sub === true
                    onComesChanged: if (comes && root.movement.opening !== "none" && root.pace > 0) coming.restart()
                    NumberAnimation on out {
                        id: coming
                        running: false
                        from: 0
                        to: 1
                        duration: root.pace * 2
                    }
                }
                Kirigami.Icon {
                    objectName: "plain-icon"
                    anchors.centerIn: parent
                    width: drawn.large
                    height: width
                    roundToIconSize: false
                    visible: line.plain
                    source: line.row.icon
                }
                MouseArea {
                    id: area
                    anchors.fill: parent
                    hoverEnabled: true
                }
            }
            Controls.Label {
                Layout.fillWidth: true
                text: line.row.title
                elide: Text.ElideRight
            }
            Colour {
                objectName: "button-colour"
                enabled: !line.plain
                opacity: enabled ? 1 : 0
                dialogTitle: qsTr("Colour of the Button “%1”").arg(line.row.title)
                chosen: line.row.colour
                own: root.designed.button
                onPicked: colour => root.coloured(line.row, colour, line.row.symbolColour)
            }
            // (A picture keeps its own colours, and only its button's change.)
            Colour {
                objectName: "symbol-colour"
                enabled: {
                    const own = drawn.ready ? drawn.baker.buttonPictures[0] : null
                    return !line.plain && !(own && own.signs === false)
                }
                opacity: enabled ? 1 : 0
                dialogTitle: qsTr("Colour of the Symbol “%1”").arg(line.row.title)
                chosen: line.row.symbolColour
                own: root.designed.symbol
                onPicked: colour => root.coloured(line.row, line.row.colour, colour)
            }
            Row {
                Small {
                    objectName: "icon"
                    icon.name: "preferences-desktop-icons"
                    text: qsTr("Choose Icon…")
                    onClicked: root.iconWanted(line.row)
                }
                Small {
                    objectName: "as-designed"
                    icon.name: "edit-undo"
                    enabled: line.row.colour.length > 0 || line.row.symbolColour.length > 0 || line.row.own === true
                    text: qsTr("Its Own Colours and Icon")
                    onClicked: {
                        const row = line.row
                        if (row.own)
                            root.iconDropped(row)
                        if (row.colour || row.symbolColour)
                            root.coloured(row, "", "")
                    }
                }
            }
        }
    }

    ColumnLayout {
        id: page
        anchors.fill: parent
        anchors.margins: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.largeSpacing

        GridLayout {
            Layout.fillWidth: true
            visible: root.paintable.length > 0
            columns: 4
            rowSpacing: Kirigami.Units.smallSpacing
            columnSpacing: Kirigami.Units.smallSpacing
            uniformCellWidths: true
            Repeater {
                model: root.themes
                Controls.AbstractButton {
                    id: theme
                    required property var modelData
                    required property int index
                    objectName: "theme-" + index
                    // (Whatever order they have been put in since.)
                    readonly property bool worn: root.paintable.length > 0
                        && root.paintable.map((row, k) => modelData.of(row.key, k).join()).sort().join() ===
                           root.paintable.map(row => [row.colour, row.symbolColour].join()).sort().join()
                    Layout.fillWidth: true
                    hoverEnabled: true
                    padding: Kirigami.Units.smallSpacing
                    text: modelData.name
                    onClicked: root.paintable.slice().forEach((row, k) => {
                        const own = modelData.of(row.key, k)
                        if (row.colour !== own[0] || row.symbolColour !== own[1])
                            root.coloured(row, own[0], own[1])
                    })
                    background: Rectangle {
                        radius: Kirigami.Units.cornerRadius
                        color: Qt.alpha(Kirigami.Theme.highlightColor, theme.pressed ? 0.35 : theme.worn ? 0.22 : theme.hovered ? 0.12 : 0)
                        border.width: 1
                        border.color: theme.worn || theme.hovered || theme.visualFocus ? Kirigami.Theme.highlightColor
                                                                                        : Qt.alpha(Kirigami.Theme.textColor, 0.15)
                    }
                    // Three buttons in its colours.
                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing * 1.5
                        Row {
                            spacing: -Kirigami.Units.smallSpacing
                            Repeater {
                                model: ["launcher", "requestShutDown", "lockScreen"]
                                Rectangle {
                                    required property string modelData
                                    required property int index
                                    readonly property var pair: theme.modelData.of(modelData, index)
                                    width: Kirigami.Units.iconSizes.small
                                    height: width
                                    radius: width / 2
                                    color: pair[0] || root.designed.button
                                    border.width: 1
                                    border.color: Qt.alpha(Kirigami.Theme.textColor, 0.35)
                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: Math.round(parent.width * 0.4)
                                        height: width
                                        radius: width / 2
                                        color: parent.pair[1] || root.designed.symbol
                                    }
                                }
                            }
                        }
                        Controls.Label {
                            Layout.fillWidth: true
                            text: theme.text
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }

        // One colour for all, under what the two columns are.
        RowLayout {
            Layout.fillWidth: true
            visible: root.paintable.length > 0
            Layout.rightMargin: Kirigami.Units.smallSpacing + 1 + scroll.width - scroll.availableWidth
            spacing: Kirigami.Units.largeSpacing
            Controls.Label {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: (allButtons.height - height) / 2
                text: qsTr("All of them")
                font.bold: true
            }
            Column {
                spacing: Kirigami.Units.smallSpacing
                Controls.Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Button")
                }
                Colour {
                    id: allButtons
                    objectName: "all-button-colours"
                    anchors.horizontalCenter: parent.horizontalCenter
                    dialogTitle: qsTr("Colour of All Buttons")
                    chosen: root.paintable.length > 0 && root.paintable.every(row => row.colour === root.paintable[0].colour) ? root.paintable[0].colour : ""
                    own: root.designed.button
                    onPicked: colour => root.paintable.forEach(row => root.coloured(row, colour, row.symbolColour))
                }
            }
            Column {
                spacing: Kirigami.Units.smallSpacing
                Controls.Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Symbol")
                }
                Colour {
                    objectName: "all-symbol-colours"
                    anchors.horizontalCenter: parent.horizontalCenter
                    dialogTitle: qsTr("Colour of All Symbols")
                    chosen: root.paintable.length > 0 && root.paintable.every(row => row.symbolColour === root.paintable[0].symbolColour) ? root.paintable[0].symbolColour : ""
                    own: root.designed.symbol
                    onPicked: colour => root.paintable.forEach(row => root.coloured(row, row.colour, colour))
                }
            }
            Item { implicitWidth: tools.width }
        }

        Controls.ScrollView {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            ColumnLayout {
                width: scroll.availableWidth
                spacing: Kirigami.Units.smallSpacing
                Repeater {
                    model: root.groups.length
                    ColumnLayout {
                        id: group
                        required property int index
                        readonly property var own: root.groups[index] || ({ title: "", rows: [] })
                        spacing: Kirigami.Units.smallSpacing
                        Layout.fillWidth: true
                        Layout.topMargin: index > 0 ? Kirigami.Units.largeSpacing : 0

                        // The rows in the list's own order while one is slid.
                        function rowOf(id) { return own.rows.find(row => row.token + " " + row.key === id) }
                        function arrange() {
                            const ids = own.rows.map(row => row.token + " " + row.key)
                            if (list.sliding || ids.join() === list.ids().join())
                                return
                            // (Moved, not made anew: the keyboard stays on its row.)
                            for (let k = order.count - 1; k >= 0; --k)
                                if (!ids.includes(order.get(k).lineId))
                                    order.remove(k)
                            ids.forEach((id, k) => {
                                const at = list.ids().indexOf(id)
                                if (at < 0)
                                    order.insert(k, { lineId: id })
                                else if (at !== k)
                                    order.move(at, k, 1)
                            })
                        }
                        onOwnChanged: arrange()
                        Component.onCompleted: arrange()

                        Kirigami.Heading {
                            level: 5
                            type: Kirigami.Heading.Secondary
                            text: group.own.title
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: list.contentHeight + 2
                            Kirigami.Theme.inherit: false
                            Kirigami.Theme.colorSet: Kirigami.Theme.View
                            color: Kirigami.Theme.backgroundColor
                            radius: Kirigami.Units.cornerRadius
                            border.width: 1
                            border.color: Qt.alpha(Kirigami.Theme.textColor, 0.2)
                            ListView {
                                id: list
                                property bool sliding: false
                                function ids() { return Array.from({ length: order.count }, (own, k) => order.get(k).lineId) }
                                anchors.fill: parent
                                anchors.margins: 1
                                interactive: false
                                model: ListModel { id: order }
                                moveDisplaced: Transition {
                                    YAnimator { duration: Kirigami.Units.longDuration; easing.type: Easing.InOutQuad }
                                }
                                delegate: Item {
                                    id: place
                                    required property int index
                                    required property string lineId
                                    width: ListView.view.width
                                    height: line.implicitHeight
                                    Row_ {
                                        id: line
                                        objectName: "button-row-" + place.lineId.split(" ")[1]
                                        width: place.width
                                        readonly property var found: group.rowOf(place.lineId)
                                        // (Kept as it was while its button goes.)
                                        onFoundChanged: if (found) row = found
                                        onStepped: by => {
                                            if (place.index + by >= 0 && place.index + by < order.count)
                                                root.moved(row, by)
                                        }
                                        handle: Kirigami.ListItemDragHandle {
                                            visible: order.count > 1
                                            listItem: line
                                            listView: list
                                            onDragActiveChanged: if (dragActive) list.sliding = true
                                            // (Its keyboard mode drops nothing: each step is one on the panel.)
                                            onMoveRequested: (from, to) => {
                                                if (dragActive) {
                                                    order.move(from, to, 1)
                                                } else {
                                                    root.moved(line.row, to - from)
                                                    refused.restart()
                                                }
                                            }
                                            onDropped: {
                                                list.sliding = false
                                                const by = place.index - group.own.rows.indexOf(line.row)
                                                if (by !== 0)
                                                    root.moved(line.row, by)
                                                refused.restart()
                                            }
                                            // (Escape ends that mode first, then the window.)
                                            Keys.onShortcutOverride: event => { event.accepted = reorderModeActive && event.key === Qt.Key_Escape }
                                            Controls.ToolTip.text: qsTr("Slide it to its place")
                                            Controls.ToolTip.visible: grip.hovered && !dragActive
                                            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                                            HoverHandler { id: grip }
                                        }
                                    }
                                }
                            }
                            // Where the panel did not take it, it goes back.
                            Timer {
                                id: refused
                                interval: 1000
                                onTriggered: group.arrange()
                            }
                        }
                    }
                }
            }
        }
        GridLayout {
            objectName: "movements"
            // (Nothing moves where the animations are switched off.)
            visible: root.pace > 0 && root.offered.length > 0
            Layout.fillWidth: true
            columns: 4
            rowSpacing: Kirigami.Units.smallSpacing
            columnSpacing: Kirigami.Units.largeSpacing
            Repeater {
                model: root.offered.length * 2
                Loader {
                    required property int index
                    readonly property var own: root.offered[Math.floor(index / 2)] || ({ kind: "", label: "", ways: [] })
                    Layout.fillWidth: index % 2 === 1
                    Layout.alignment: index % 2 === 1 ? Qt.AlignVCenter : Qt.AlignRight | Qt.AlignVCenter
                    sourceComponent: index % 2 === 1 ? ways : label
                    Component {
                        id: label
                        Controls.Label { text: own.label }
                    }
                    Component {
                        id: ways
                        Controls.ComboBox {
                            objectName: "movement-" + own.kind
                            model: own.ways.map(way => way[1])
                            currentIndex: Math.max(0, own.ways.findIndex(way => way[0] === String(root.movement[own.kind])))
                            Accessible.name: own.label
                            onActivated: index => {
                                root.movementChosen(own.kind, own.ways[index][0])
                                root.tryOut(own.kind)
                            }
                        }
                    }
                }
            }
            Controls.Label {
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                visible: speed.visible
                text: qsTr("Speed:")
            }
            Controls.Slider {
                id: speed
                objectName: "movement-speed"
                Layout.fillWidth: true
                // Nothing moves: it would change nothing.
                visible: root.offered.some(own => root.movement[own.kind] !== "none")
                from: 0.4
                to: 2
                value: Number(root.movement.speed)
                Accessible.name: qsTr("Speed")
                onMoved: root.movementChosen("speed", Math.round(value * 10) / 10)
            }
        }
        Controls.Button {
            Layout.alignment: Qt.AlignRight
            icon.name: "dialog-close"
            text: qsTr("Close")
            onClicked: root.close()
        }
    }
    // What tells the colours of the look itself.
    HiltButtons2D {
        id: drawer
        visible: false
    }
    // The width of a row's small buttons, for the first row's columns to line
    // up with theirs.
    Row {
        id: tools
        visible: false
        Repeater {
            model: 2
            Small { icon.name: "edit-undo" }
        }
    }
    Shortcut {
        sequences: [StandardKey.Cancel]
        onActivated: root.close()
    }
}
