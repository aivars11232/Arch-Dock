// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton

import QtQuick
import ArchDock.Integration 1.0
import org.kde.kitemmodels as KItemModels
import org.kde.notificationmanager as NotificationManager
import org.kde.plasma.workspace.dbus as PlasmaDBus

// The notifications Plasma's desktop receives, as it tells them to those that
// listen in, once for all bells of the bars. Closed here, one is closed in
// Plasma too, and the other way round.
Item {
    id: root

    // Kept by the widget (`listener`), which makes it only once.
    property var model: null
    Component {
        id: listening
        NotificationManager.WatchedNotificationsModel {}
    }
    function listen(widget) {
        if (!root.model)
            root.model = widget.listener(listening)
    }
    readonly property NotificationManager.Settings settings: NotificationManager.Settings {}
    // The newest first, without what Plasma is told to keep out of its history.
    readonly property KItemModels.KSortFilterProxyModel history: KItemModels.KSortFilterProxyModel {
        sourceModel: root.model
        sortRoleName: "created"
        sortOrder: Qt.DescendingOrder
        filterRowCallback: function(row, parent) { return root.kept(row) }
    }
    // Those whose popup is gone and that came after the list was last open.
    property int unread: 0
    // How many of those there are in all, for "Clear All" to close.
    property int clearable: 0
    property bool quiet: false
    // Popups are held back by a program (a call that shares the screen), which
    // is not for a bell to end.
    readonly property bool held: !quiet && server.properties.Inhibited === true
    PlasmaDBus.Properties {
        id: server
        busType: PlasmaDBus.BusType.Session
        service: "org.freedesktop.Notifications"
        path: "/org/freedesktop/Notifications"
        iface: "org.freedesktop.Notifications"
    }
    // How many bells stand on the bars by themselves, not in a tray.
    property int placed: 0

    visible: false

    function role(row, which) {
        return root.model.data(root.model.index(row, 0), which)
    }
    function kept(row) {
        const Roles = NotificationManager.Notifications
        const low = role(row, Roles.UrgencyRole) === Roles.LowUrgency
        return (!low || settings.lowPriorityHistory)
            && !settings.historyBlacklistedApplications.includes(String(role(row, Roles.DesktopEntryRole) || ""))
            && !settings.historyBlacklistedServices.includes(String(role(row, Roles.NotifyRcNameRole) || ""))
    }
    function since(row) {
        const Roles = NotificationManager.Notifications
        return role(row, Roles.UpdatedRole) || role(row, Roles.CreatedRole)
    }
    // Whether Plasma would show a popup of one now.
    function pops(row) {
        const Roles = NotificationManager.Notifications, urgency = role(row, Roles.UrgencyRole)
        if ((root.quiet || root.held) && !(urgency === Roles.CriticalUrgency && settings.criticalPopupsInDoNotDisturbMode))
            return false
        return (urgency !== Roles.LowUrgency || settings.lowPriorityPopups)
            && !settings.popupBlacklistedApplications.includes(String(role(row, Roles.DesktopEntryRole) || ""))
            && !settings.popupBlacklistedServices.includes(String(role(row, Roles.NotifyRcNameRole) || ""))
    }
    // What the model does not keep of each, by its number: { from, unseen, can,
    // closed, read, over }, when it came or was changed last; whether it had no
    // popup then, and so gets none later either; what it can do, which the model
    // forgets some minutes after that, though Plasma still does it; whether
    // Plasma has told that it is over; and whether it was in the list when that
    // was last open, and its popup has had its time: both stay so when the PC's
    // clock is set back.
    property var known: ({})
    function take() {
        const Roles = NotificationManager.Notifications, all = {}
        for (let row = 0; root.model && row < root.model.rowCount(); ++row) {
            const id = role(row, Roles.IdRole), from = (since(row) || new Date(0)).getTime(), past = root.known[id]
            const own = past && past.from === from ? Object.assign({}, past)
                                                   : { from: from, unseen: !pops(row), can: null, closed: false, read: false, over: false }
            if (!role(row, Roles.ExpiredRole) && !own.closed)
                own.can = { actionNames: Array.from(role(row, Roles.ActionNamesRole) || []),
                            actionLabels: Array.from(role(row, Roles.ActionLabelsRole) || []),
                            hasDefaultAction: role(row, Roles.HasDefaultActionRole) === true,
                            defaultActionLabel: String(role(row, Roles.DefaultActionLabelRole) || "") }
            all[id] = own
        }
        root.known = all
        count()
    }
    // When one's popup is gone, in ms since 1970. Plasma tells it only of one
    // that can do nothing more; one with buttons just has had its time.
    function goneAt(row) {
        const Roles = NotificationManager.Notifications, time = role(row, Roles.TimeoutRole)
        const own = root.known[role(row, Roles.IdRole)]
        if (role(row, Roles.ExpiredRole) || own && (own.unseen || own.over) || !pops(row))
            return 0
        const end = time === 0 ? Infinity : since(row).getTime() + (time > 0 ? time : settings.popupTimeout)
        if (own && end <= Date.now())
            own.over = true
        return end
    }
    function count() {
        const now = Date.now()
        let fresh = 0, past = 0, next = Infinity
        for (let row = 0; root.model && row < root.model.rowCount(); ++row) {
            const gone = goneAt(row)
            if (gone > now) {
                next = Math.min(next, gone)
            } else if (kept(row)) {
                ++past
                const own = root.known[role(row, NotificationManager.Notifications.IdRole)]
                if (!own || !own.read)
                    ++fresh
            }
        }
        root.unread = fresh
        root.clearable = past
        due.stop()
        if (next < Infinity) {
            due.interval = next - now + 200
            due.start()
        }
    }
    Timer {
        id: due
        onTriggered: root.count()
    }
    function markRead() {
        take()
        for (const id in root.known)
            root.known[id].read = true
        count()
    }
    onQuietChanged: count()
    onHeldChanged: count()

    function close(id) {
        root.ask("org.freedesktop.Notifications", "CloseNotification", [new PlasmaDBus.uint32(id)])
        root.model.close(id)
    }
    function ids(which) {
        const all = []
        for (let row = 0; root.model && row < root.model.rowCount(); ++row)
            if (!which || which(row))
                all.push(role(row, NotificationManager.Notifications.IdRole))
        return all
    }
    function clear() { ids(row => goneAt(row) <= Date.now()).forEach(root.close) }
    function act(id, action, stays) {
        root.model.invokeAction(id, action)
        if (!stays)
            root.close(id)
    }
    function ask(face, member, args) {
        PlasmaDBus.SessionBus.asyncCall({
            service: "org.freedesktop.Notifications", path: "/org/freedesktop/Notifications",
            iface: face, member: member, arguments: args || []
        })
    }

    // Opens a file or link of a notification, clicked in `window`. Arch Dock
    // does it, in front of the other windows: from this program KDE would ask
    // which application to use.
    ClickToken { id: clickToken }
    PlasmaDBus.DBusServiceWatcher {
        id: archDock
        busType: PlasmaDBus.BusType.Session
        watchedService: "org.archdock.ArchDock"
    }
    function open(address, window) {
        if (!archDock.registered) {
            Qt.openUrlExternally(address)
            return
        }
        const call = (member, own) => PlasmaDBus.SessionBus.asyncCall({
            service: "org.archdock.ArchDock", path: "/Control", iface: "local.PanelWindow", member: member, arguments: [own]
        })
        clickToken.ask(window, token => {
            if (token.length > 0)
                call("giveActivationToken", token)
            call("openDockUrl", String(address))
        })
    }

    // "Do not disturb", which Plasma's desktop heeds as its own bell's.
    function look() {
        const until = settings.notificationsInhibitedUntil
        root.quiet = Boolean(until && !isNaN(until.getTime()) && until.getTime() > Date.now())
    }
    function setQuiet(until) {
        settings.notificationsInhibitedUntil = until
        settings.save()
        look()
    }
    Connections {
        target: root.settings
        function onNotificationsInhibitedUntilChanged() { root.look() }
        // (The list does not ask again by itself what is kept.)
        function onSettingsChanged() {
            root.look()
            root.history.invalidateFilter()
            root.count()
        }
    }
    // (It ends by itself, and the ages of the notifications go on.)
    property date now: new Date()
    Timer {
        interval: 30000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: { root.now = new Date(); root.look() }
    }

    // Plasma's desktop started again knows neither who listens nor what it had
    // told: its numbers begin anew. (Told off first, for it to be told once.)
    PlasmaDBus.DBusServiceWatcher {
        busType: PlasmaDBus.BusType.Session
        watchedService: "org.freedesktop.Notifications"
        onRegisteredChanged: {
            if (!registered) {
                root.ids().forEach(id => root.model.close(id))
                return
            }
            root.ask("org.kde.NotificationManager", "UnRegisterWatcher")
            root.ask("org.kde.NotificationManager", "RegisterWatcher")
            // (Nor does it tell whether popups are held back, unless that changes.)
            server.updateAll()
        }
    }
    PlasmaDBus.SignalWatcher {
        busType: PlasmaDBus.BusType.Session
        service: "org.freedesktop.Notifications"
        path: "/org/freedesktop/Notifications"
        iface: "org.freedesktop.Notifications"
        // (Plasma keeps one with buttons, and tells this only once they are gone.)
        function dbusNotificationClosed(id, reason) {
            const own = root.known[Number(id)]
            if (own)
                root.known = Object.assign({}, root.known, { [Number(id)]: Object.assign({}, own, { can: null, closed: true }) })
        }
    }
    Connections {
        target: root.model
        function onRowsInserted() { Qt.callLater(root.take) }
        function onRowsRemoved() { Qt.callLater(root.take) }
        function onDataChanged() { Qt.callLater(root.take) }
    }
}
