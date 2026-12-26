pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import ArchDock.Rendering 1.0
import org.kde.kirigami as Kirigami

// The styles a bar's clock, its Wi-Fi, sound and battery and its other
// widgets' letters can have (SymbolStyles.js), group by group, each shown on
// a clock and some symbols in the colours chosen; a click takes it.
ColumnLayout {
    id: root

    required property var theme
    property string current: "plain"
    // The colours, the viewer's own one and the depth chosen, and the panel
    // they are for (as SymbolStyles.dress takes them).
    property string finish: "own"
    property string colour: ""
    property real strength: 0.5
    property var panel: null
    signal chosen(string id)
    // Five in a row, as many as most groups have, or as many as there is
    // room for.
    readonly property int across: Math.max(1, Math.min(5, Math.floor((width + 8) / 150)))
    readonly property real cardWidth: Math.min(176, Math.floor((width - 8 * (across - 1)) / across))

    spacing: 6

    Repeater {
        model: [{ id: "", name: qsTr("Yours") }].concat(SymbolStyles.groups)

        delegate: ColumnLayout {
            id: group
            required property var modelData
            Layout.fillWidth: true
            spacing: 4

            Label {
                text: group.modelData.name
                color: root.theme.textMuted
                font.pixelSize: 11
            }

            Flow {
                Layout.fillWidth: true
                spacing: 8

                Repeater {
                    model: group.modelData.id.length === 0 ? SymbolStyles.others
                        : SymbolStyles.catalogue.filter(function(style) { return style.group === group.modelData.id })

                    delegate: AbstractButton {
                        id: card
                        required property var modelData
                        readonly property bool picked: root.current === modelData.id
                        objectName: "studio-symbols-" + modelData.id
                        implicitWidth: root.cardWidth
                        implicitHeight: 66
                        hoverEnabled: true
                        Accessible.name: modelData.name
                        onClicked: root.chosen(modelData.id)

                        background: Rectangle {
                            radius: root.theme.controlRadius
                            color: card.hovered || card.visualFocus ? root.theme.rowHover : root.theme.row
                            border.width: card.picked || card.visualFocus ? 2 : 1
                            border.color: card.visualFocus ? root.theme.cardFocus : card.picked ? root.theme.accent
                                : card.hovered ? root.theme.rowBorderHover : root.theme.rowBorder
                        }
                        contentItem: Item {
                            Rectangle {
                                id: ground
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: card.width - 12
                                height: 38
                                radius: 19
                                border.width: 1
                                border.color: "#40ffffff"
                                gradient: Gradient {
                                    orientation: Gradient.Horizontal
                                    GradientStop { position: 0; color: "#1d2738" }
                                    GradientStop { position: 1; color: "#37304e" }
                                }
                            }
                            Item {
                                id: letters
                                anchors.fill: ground
                                Row {
                                    anchors.centerIn: parent
                                    spacing: 4
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: "15:42"
                                        color: "#fcfcfc"
                                        font.pixelSize: 19
                                    }
                                    Repeater {
                                        model: ["network-wireless-75-symbolic", "audio-volume-high-symbolic", "battery-080-symbolic"]
                                        Kirigami.Icon {
                                            required property string modelData
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: 19
                                            height: 19
                                            source: modelData
                                            isMask: true
                                            color: "#fcfcfc"
                                        }
                                    }
                                }
                            }
                            SymbolDresser {
                                widget: letters
                                dress: SymbolStyles.dress({ style: card.modelData.id, finish: root.finish, colour: root.colour, strength: root.strength }, root.panel)
                                ground: ({ r: 0.16, g: 0.17, b: 0.26 })
                            }
                            Label {
                                anchors.top: ground.bottom
                                anchors.topMargin: 3
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: card.modelData.name
                                color: card.picked ? root.theme.text : root.theme.description
                                font.pixelSize: 11
                            }
                        }
                    }
                }
            }
        }
    }
}
