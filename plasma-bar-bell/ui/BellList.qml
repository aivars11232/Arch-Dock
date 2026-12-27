/*
    SPDX-FileCopyrightText: 2018-2019 Kai Uwe Broulik <kde@privat.broulik.de>

    SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
// The bell's window, after Plasma's own (plasma-workspace, applets/
// notifications/FullRepresentation.qml).
import QtQuick
import QtQuick.Layouts
import org.kde.coreaddons as KCoreAddons
import org.kde.kirigami as Kirigami
import org.kde.ksvg as KSvg
import org.kde.plasma.components as PlasmaComponents3
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.extras as PlasmaExtras
import org.kde.plasma.plasmoid
import "."

PlasmaExtras.Representation {
    id: root

    required property PlasmaCore.Action clearAction
    readonly property string words: "plasma_applet_org.kde.plasma.notifications"

    Layout.minimumWidth: Kirigami.Units.gridUnit * 12
    Layout.minimumHeight: Kirigami.Units.gridUnit * 12
    Layout.preferredWidth: Kirigami.Units.gridUnit * 18
    Layout.preferredHeight: Kirigami.Units.gridUnit * 24
    Layout.maximumWidth: Kirigami.Units.gridUnit * 80
    Layout.maximumHeight: Kirigami.Units.gridUnit * 40
    collapseMarginsHint: true

    header: PlasmaExtras.PlasmoidHeading {
        ColumnLayout {
            anchors { fill: parent; leftMargin: Kirigami.Units.smallSpacing }
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                spacing: 0

                QuietSwitch { id: quiet }
                Item { Layout.fillWidth: true }
                PlasmaComponents3.ToolButton {
                    visible: !(Plasmoid.containmentDisplayHints & PlasmaCore.Types.ContainmentDrawsPlasmoidHeading)
                    icon.name: root.clearAction.icon.name
                    Accessible.name: root.clearAction.text
                    enabled: root.clearAction.visible
                    onClicked: root.clearAction.trigger()
                    PlasmaComponents3.ToolTip { text: root.clearAction.text }
                }
            }
            PlasmaExtras.DescriptiveLabel {
                Layout.leftMargin: quiet.indicator.width + 2 * quiet.spacing + Kirigami.Units.iconSizes.smallMedium
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                visible: text.length > 0
                text: {
                    const until = BellSource.settings.notificationsInhibitedUntil
                    if (!BellSource.quiet || until.getTime() - Date.now() > 100 * 24 * 60 * 60 * 1000)
                        return ""
                    return i18ndc(root.words, "Do not disturb until date", "Automatically ends: %1",
                                  KCoreAddons.Format.formatRelativeDateTime(until, Locale.ShortFormat))
                }
            }
        }
    }

    PlasmaComponents3.ScrollView {
        id: scroll
        anchors.fill: parent
        background: null

        contentItem: ListView {
            id: list
            width: scroll.availableWidth
            model: BellSource.history
            topMargin: Kirigami.Units.largeSpacing
            bottomMargin: Kirigami.Units.largeSpacing
            spacing: Kirigami.Units.smallSpacing
            // A line where another application's begin.
            section {
                property: "desktopEntry"
                criteria: ViewSection.FullString
                delegate: Item {
                    width: list.width
                    height: y > 0 ? Math.round(Kirigami.Units.smallSpacing * 2) : 0
                    KSvg.SvgItem {
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Kirigami.Units.largeSpacing }
                        imagePath: "widgets/line"
                        elementId: "horizontal-line"
                        visible: parent.y > 0
                    }
                }
            }
            delegate: BellEntry { width: ListView.view.width }

            PlasmaExtras.PlaceholderMessage {
                anchors.centerIn: parent
                width: parent.width - Kirigami.Units.gridUnit * 4
                visible: list.count === 0
                iconName: "checkmark"
                text: i18nd(root.words, "No unread notifications")
            }
        }
    }
}
