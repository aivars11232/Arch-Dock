/*
    SPDX-FileCopyrightText: 2018-2019 Kai Uwe Broulik <kde@privat.broulik.de>

    SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
// "Do not disturb" with its times, after Plasma's own (plasma-workspace,
// applets/notifications/FullRepresentation.qml).
import QtQuick
import org.kde.plasma.components as PlasmaComponents3
import org.kde.plasma.extras as PlasmaExtras
import "."

PlasmaComponents3.Switch {
    id: root

    readonly property string words: "plasma_applet_org.kde.plasma.notifications"
    readonly property int morning: 6
    readonly property int evening: 20

    text: i18nd(words, "Do not disturb")
    icon.name: "notifications-disabled"
    checkable: true
    checked: BellSource.quiet

    // The menu lies on the switch, so that it is not seen as on before a time
    // is chosen.
    onPressed: {
        if (!BellSource.quiet) {
            times.model = root.choices(new Date())
            times.open(0, 0)
        }
    }
    onClicked: {
        if (BellSource.quiet)
            BellSource.setQuiet(undefined)
        checked = Qt.binding(() => BellSource.quiet)
    }

    function choices(now) {
        const at = function(days, hour) {
            const time = new Date(now)
            time.setDate(time.getDate() + days)
            time.setHours(hour, 0, 0, 0)
            return time
        }
        const later = function(hours) {
            const time = new Date(now)
            time.setHours(time.getHours() + hours, time.getMinutes(), 0, 0)
            return time
        }
        const list = [{ date: later(1), text: i18nd(words, "For 1 hour") }, { date: later(4), text: i18nd(words, "For 4 hours") }]
        if (now.getHours() < evening)
            list.push({ date: at(0, evening), text: i18nd(words, "Until this evening") })
        if (now.getHours() > morning)
            list.push({ date: at(1, morning), text: i18nd(words, "Until tomorrow morning") })
        if (now.getDay() >= 5)
            list.push({ date: at(8 - now.getDay(), morning), text: i18nd(words, "Until Monday") })
        // (A year ahead is until it is turned off.)
        const year = new Date(now)
        year.setFullYear(year.getFullYear() + 1)
        list.push({ date: year, text: i18nd(words, "Until manually disabled") })
        return list
    }

    PlasmaExtras.ModelContextMenu {
        id: times
        visualParent: root
        onClicked: model => BellSource.setQuiet(model.date)
    }
}
