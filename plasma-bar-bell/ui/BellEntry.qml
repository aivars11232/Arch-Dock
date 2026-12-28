/*
    SPDX-FileCopyrightText: 2018-2019 Kai Uwe Broulik <kde@privat.broulik.de>
    SPDX-FileCopyrightText: 2024 Marco Martin <mart@kde.org>

    SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
// One notification in the list, laid out as Plasma's (plasma-workspace,
// applets/notifications/delegates and components).
import QtQuick
import QtQuick.Layouts
import org.kde.coreaddons as KCoreAddons
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents3
import "."

Item {
    id: root

    required property var model
    readonly property string words: "plasma_applet_org.kde.plasma.notifications"
    readonly property var urls: Array.from(model.urls || [])
    readonly property bool picture: urls.length > 0 && /^file:.*\.(png|jpe?g|webp|gif|bmp|svg)$/i.test(String(urls[0]))
    // (By a text of it, for the buttons not to be made anew with each
    // notification that comes.)
    readonly property string can: {
        const own = BellSource.known[model.notificationId], from = own && own.can || model
        return JSON.stringify({ names: Array.from(from.actionNames || []), labels: Array.from(from.actionLabels || []),
                                fallback: from.hasDefaultAction === true, view: String(from.defaultActionLabel || "") })
    }
    readonly property var actions: {
        const can = JSON.parse(root.can)
        const list = can.names.map((name, k) => ({ name: name, label: String(can.labels[k] || name) }))
        if (can.fallback)
            list.unshift({ name: "default", label: can.view || i18ndc(words, "@action:button", "View") })
        else if (urls.length > 0)
            list.unshift({ name: "", label: i18ndc(words, "@action:button", "View") })
        return list
    }

    implicitHeight: lines.implicitHeight

    function age(from, now) {
        // (One that is just being closed has none any more.)
        if (!from)
            return ""
        const minutes = Math.floor((now.getTime() - from.getTime()) / 60000)
        if (minutes < 1)
            return i18ndc(words, "Notification was added less than a minute ago, keep short", "Just now")
        if (minutes < 60)
            return i18ndcp(words, "Notification was added minutes ago, keep short", "%1 min ago", "%1 min ago", minutes)
        if (minutes < 60 * 22)
            return Qt.formatTime(from, Qt.locale().timeFormat(Locale.ShortFormat).replace(/.ss?/i, ""))
        return KCoreAddons.Format.formatRelativeDate(from, Locale.ShortFormat)
    }

    GridLayout {
        id: lines
        anchors { left: parent.left; right: parent.right; leftMargin: Kirigami.Units.largeSpacing; rightMargin: Kirigami.Units.largeSpacing }
        columns: 2
        rowSpacing: 0
        columnSpacing: Kirigami.Units.smallSpacing

        RowLayout {
            Layout.fillWidth: true
            Layout.columnSpan: 2
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Icon {
                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                source: root.model.applicationIconName
                visible: valid
            }
            Kirigami.Heading {
                Layout.fillWidth: true
                level: 5
                opacity: 0.9
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                text: root.model.applicationName + (root.model.originName ? " · " + root.model.originName : "")
            }
            Kirigami.Heading {
                level: 5
                opacity: 0.9
                textFormat: Text.PlainText
                text: root.age(root.model.updated || root.model.created, BellSource.now)
            }
            PlasmaComponents3.ToolButton {
                id: closing
                icon.name: "window-close"
                display: PlasmaComponents3.AbstractButton.IconOnly
                text: i18nd(root.words, "Close")
                onClicked: BellSource.close(root.model.notificationId)
                PlasmaComponents3.ToolTip { text: closing.text }
            }
        }
        Kirigami.Heading {
            id: summary
            Layout.row: 1
            Layout.column: 0
            Layout.fillWidth: true
            level: 4
            type: Kirigami.Heading.Type.Primary
            textFormat: Text.PlainText
            maximumLineCount: 3
            wrapMode: Text.Wrap
            elide: Text.ElideRight
            text: root.model.summary
            visible: text.length > 0
        }
        Kirigami.Icon {
            Layout.row: 1
            Layout.column: 1
            Layout.rowSpan: 2
            Layout.alignment: Qt.AlignTop
            implicitWidth: Kirigami.Units.iconSizes.large
            implicitHeight: Kirigami.Units.iconSizes.large
            source: root.model.image || (root.model.iconName !== root.model.applicationIconName ? root.model.iconName : null)
            visible: valid
        }
        Kirigami.SelectableLabel {
            id: body
            Layout.row: summary.visible ? 2 : 1
            Layout.column: 0
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            wrapMode: TextEdit.Wrap
            text: "<style>a { color: " + Kirigami.Theme.linkColor + "; }</style>" + root.model.body
            visible: String(root.model.body || "").length > 0
            onLinkActivated: link => BellSource.open(link, root.Window.window)
        }
        Image {
            Layout.row: 3
            Layout.columnSpan: 2
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.iconSizes.enormous
            Layout.topMargin: Kirigami.Units.smallSpacing
            visible: root.picture
            source: root.picture ? root.urls[0] : ""
            sourceSize.height: Kirigami.Units.iconSizes.enormous * 2
            fillMode: Image.PreserveAspectFit
            asynchronous: true
        }
        Flow {
            Layout.row: 4
            Layout.columnSpan: 2
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            layoutDirection: Qt.RightToLeft
            spacing: Kirigami.Units.smallSpacing
            visible: root.actions.length > 0
            Repeater {
                model: root.actions.slice().reverse()
                PlasmaComponents3.ToolButton {
                    required property var modelData
                    flat: false
                    width: Math.min(implicitWidth, parent.width)
                    // (A button would read tags in it, and fetch the pictures they name.)
                    text: modelData.label.replace(/<[^>]*>/g, "")
                    onClicked: modelData.name.length > 0 ? BellSource.act(root.model.notificationId, modelData.name, root.model.resident)
                                                         : BellSource.open(root.urls[0], root.Window.window)
                }
            }
        }
    }
}
