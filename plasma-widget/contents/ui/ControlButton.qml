import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

// The Arch Dock Control applet's button on a panel: opens Panel Studio. While
// Arch Dock does not run it is faint, opens nothing and says why.
MouseArea {
    id: root

    // Whether Arch Dock runs.
    property bool running: false
    readonly property string hint: running ? qsTr("Configure Arch Dock")
                                           : qsTr("Start Arch Dock to configure it")

    signal opened

    implicitWidth: Kirigami.Units.iconSizes.medium
    implicitHeight: implicitWidth
    hoverEnabled: true
    onClicked: if (running) root.opened()

    Kirigami.Icon {
        objectName: "control-button-icon"
        anchors.centerIn: parent
        width: Kirigami.Units.iconSizes.medium
        height: width
        source: "preferences-desktop-theme-global"
        opacity: root.running ? 1 : 0.42
    }

    // Attached to this MouseArea; its parent (the compact container) has no
    // containsMouse.
    QQC2.ToolTip.visible: containsMouse
    QQC2.ToolTip.text: root.hint
}
