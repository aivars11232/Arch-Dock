/*
    SPDX-FileCopyrightText: 2018-2019 Kai Uwe Broulik <kde@privat.broulik.de>

    SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
// After Plasma's own (plasma-workspace, applets/notifications/
// CompactRepresentation.qml), without the running jobs.
import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid

MouseArea {
    id: root

    property int unread: 0
    property bool quiet: false
    property bool opened: false
    signal toggled(bool wasOpen)
    signal quietToggled

    Layout.minimumWidth: Plasmoid.formFactor === PlasmaCore.Types.Horizontal ? height : Kirigami.Units.iconSizes.small
    Layout.minimumHeight: Plasmoid.formFactor === PlasmaCore.Types.Vertical ? width : Kirigami.Units.iconSizes.small + 2 * Kirigami.Units.gridUnit

    acceptedButtons: Qt.LeftButton | Qt.MiddleButton
    hoverEnabled: true

    // How long a movement takes: none where the bar this bell stands in says
    // that Arch Dock's movements are switched off (Panel Studio).
    readonly property int pace: {
        for (let item = root.parent; item; item = item.parent)
            if (item.movementsOff !== undefined)
                return item.movementsOff ? 0 : 200
        return 200
    }

    property bool wasOpen: false
    onPressed: wasOpen = opened
    onClicked: mouse => mouse.button === Qt.MiddleButton ? root.quietToggled() : root.toggled(wasOpen)

    Kirigami.Icon {
        id: bell
        anchors.centerIn: parent
        width: Kirigami.Units.iconSizes.roundedIconSize(Math.min(parent.width, parent.height))
        height: width
        visible: opacity > 0
        active: root.containsMouse
        source: "notification-inactive-symbolic"
    }
    Kirigami.Icon {
        id: crossed
        anchors.centerIn: parent
        width: bell.width
        height: width
        source: "notifications-disabled-symbolic"
        opacity: 0
        scale: 2
        visible: opacity > 0
        active: root.containsMouse
    }

    states: [
        State {
            name: "QUIET"
            when: root.quiet
            PropertyChanges {
                crossed.scale: 1
                crossed.opacity: 1
                bell.scale: 0
                bell.opacity: 0
            }
        },
        State {
            name: "UNREAD"
            when: root.unread > 0
            PropertyChanges {
                bell.source: "notification-active-symbolic"
                bell.rotation: 0
            }
        }
    ]
    component Swing: RotationAnimation {
        target: bell
        easing.type: Easing.InOutQuad
        duration: root.pace
    }
    transitions: [
        Transition {
            to: "*"
            NumberAnimation {
                targets: [bell, crossed]
                properties: "opacity,scale"
                duration: root.pace
                easing.type: Easing.InOutQuad
            }
        },
        Transition {
            from: ""
            to: "UNREAD"
            SequentialAnimation {
                Swing { to: 30 }
                Swing { to: -30; duration: root.pace * 2 }
                Swing { to: 0 }
            }
        }
    ]
}
