// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.config as KConfig
import org.kde.kcmutils as KCMUtils
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import "."

// The notifications on Arch Dock's own bars, which look and act as Plasma's:
// the bell comes out of the tray's hidden icons for one not read yet, opens
// their list, and with the middle button turns "Do not disturb" on and off.
PlasmoidItem {
    id: root

    readonly property string words: "plasma_applet_org.kde.plasma.notifications"
    readonly property int unread: Math.min(99, BellSource.unread)
    readonly property bool crossed: BellSource.quiet || BellSource.held
    // A bell with a place of its own on a bar rings for the trays' too.
    readonly property bool inTray: Boolean(Plasmoid.containmentDisplayHints & PlasmaCore.Types.ContainmentDrawsPlasmoidHeading)
    readonly property int standing: (unread > 0 || crossed) && !(inTray && BellSource.placed > 0)
        ? PlasmaCore.Types.ActiveStatus : PlasmaCore.Types.PassiveStatus

    // (A widget in the tray may only hide itself while it is active: it turns
    // passive after its window has closed.)
    onStandingChanged: standing === PlasmaCore.Types.PassiveStatus ? Qt.callLater(() => { Plasmoid.status = root.standing })
                                                                   : Plasmoid.status = standing
    property bool placed: false
    onInTrayChanged: place(!inTray)
    Component.onDestruction: place(false)
    function place(own) {
        if (own !== root.placed)
            BellSource.placed += own ? 1 : -1
        root.placed = own
    }
    Component.onCompleted: {
        BellSource.listen(Plasmoid)
        place(!inTray)
        Plasmoid.status = standing
        Plasmoid.setInternalAction("configure", configuring)
    }
    Plasmoid.icon: (crossed ? "notifications-disabled" : unread > 0 ? "notification-active" : "notification-inactive") + "-symbolic"

    toolTipSubText: {
        const lines = []
        if (unread > 0)
            lines.push(i18ndp(words, "%1 unread notification", "%1 unread notifications", unread))
        if (BellSource.quiet)
            lines.push(i18nd(words, "Do not disturb mode active; middle-click to exit"))
        else {
            if (unread === 0)
                lines.push(i18nd(words, "No unread notifications"))
            if (!crossed)
                lines.push(i18nd(words, "Middle-click to enter do not disturb mode"))
        }
        return lines.join("\n")
    }

    switchWidth: Kirigami.Units.gridUnit * 14
    switchHeight: Plasmoid.formFactor === PlasmaCore.Types.Vertical ? 1 : Kirigami.Units.gridUnit * 10

    onExpandedChanged: opened => {
        if (!opened)
            BellSource.markRead()
    }

    compactRepresentation: BellIcon {
        unread: root.unread
        quiet: root.crossed
        opened: root.expanded
        onToggled: wasOpen => { root.expanded = !wasOpen }
        onQuietToggled: {
            if (BellSource.held)
                return
            const year = new Date()
            year.setFullYear(year.getFullYear() + 1)
            BellSource.setQuiet(BellSource.quiet ? undefined : year)
        }
    }
    fullRepresentation: BellList { clearAction: clearing }

    Plasmoid.contextualActions: [
        PlasmaCore.Action {
            id: clearing
            text: i18nd(root.words, "Clear All Notifications")
            icon.name: "edit-clear-history"
            visible: BellSource.clearable > 0
            onTriggered: BellSource.clear()
        }
    ]
    PlasmaCore.Action {
        id: configuring
        text: i18nd(root.words, "&Configure Event Notifications and Actions…")
        icon.name: "configure"
        visible: KConfig.KAuthorized.authorizeControlModule("kcm_notifications")
        onTriggered: KCMUtils.KCMLauncher.openSystemSettings("kcm_notifications")
    }
}
