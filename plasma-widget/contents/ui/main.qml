import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.plasma.plasmoid
import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami
import org.kde.plasma.workspace.dbus as PlasmaDBus

// The Arch Dock Control applet: a small panel button whose menu opens Panel
// Studio, adds Arch Dock panels and toggles auto-hide through the backend. It
// also carries out the request of the layout templates in Plasma's Add Panel
// menu (BootstrapCoordinator).
PlasmoidItem {
    id: root

    Plasmoid.title: qsTr("Arch Dock Control")
    Plasmoid.icon: "org.archdock.ArchDock"
    preferredRepresentation: compactRepresentation
    switchWidth: Kirigami.Units.gridUnit * 20
    switchHeight: Kirigami.Units.gridUnit * 6

    readonly property string panelId: Plasmoid.configuration.panelId || ""
    readonly property string bootstrapAction: Plasmoid.configuration.bootstrapAction || ""
    readonly property string bootstrapToken: Plasmoid.configuration.bootstrapToken || ""
    readonly property int bootstrapPanelId: Plasmoid.configuration.bootstrapPanelId

    function callDock(methodName, parameters, onResolved, onRejected) {
        const message = new PlasmaDBus.dbusMessage({
            service: "org.archdock.ArchDock",
            path: "/Control",
            member: methodName
        });
        message.iface = "local.PanelWindow";
        message.arguments = parameters || [];
        const reply = PlasmaDBus.SessionBus.asyncCall(message)
            as PlasmaDBus.DBusPendingReply;
        reply.finished.connect(root, function() {
            try {
                if (reply.isError) {
                    const error = {
                        name: reply.error.name,
                        message: reply.error.message
                    };
                    if (onRejected)
                        onRejected(error);
                    else
                        console.warn("Arch Dock D-Bus call failed:", methodName,
                                     error.name, error.message);
                    return;
                }
                if (onResolved) {
                    const value = JSON.parse(JSON.stringify(reply.value));
                    onResolved(value);
                }
            } finally {
                reply.destroy();
            }
        });
    }

    function normalizeReply(reply) {
        if (Array.isArray(reply))
            return reply.map(normalizeReply);
        if (reply && typeof reply === "object") {
            const keys = Object.keys(reply);
            if (keys.length === 1 && keys[0] === "value")
                return normalizeReply(reply.value);
            const result = {};
            for (const key of keys)
                result[key] = normalizeReply(reply[key]);
            return result;
        }
        return reply;
    }

    function openPanelSettings() {
        if (panelId.length > 0)
            callDock("showPanelSettings", [panelId]);
        else
            callDock("showSettings");
    }

    function createPanel(edge) {
        callDock("addEmptyPanel", [edge]);
    }

    BootstrapCoordinator {
        id: bootstrapCoordinator

        action: root.bootstrapAction
        token: root.bootstrapToken
        panelId: root.bootstrapPanelId
        onRequest: function(panelId, token) {
            const edge = bootstrapCoordinator.barEdge;
            root.callDock(edge.length > 0 ? "createBarFromTemplate" : "createFreePanelFromTemplate",
                edge.length > 0 ? [panelId, token, edge] : [panelId, token],
                function(result) {
                    const value = root.normalizeReply(result);
                    const transaction = Array.isArray(value) && value.length === 1
                        ? value[0] : value;
                    bootstrapCoordinator.resolved(
                        transaction && transaction.success === true
                            ? String(transaction.panelId || "") : "",
                        Boolean(transaction) && ["update-active", "profile-recovery-or-apply-active"].includes(transaction.errorCode));
                },
                function() {
                    bootstrapCoordinator.rejected();
                });
        }
    }

    PlasmaDBus.DBusServiceWatcher {
        id: dockService

        busType: PlasmaDBus.BusType.Session
        watchedService: "org.archdock.ArchDock"
        onRegisteredChanged: {
            if (registered)
                bootstrapCoordinator.nudge();
        }
    }

    compactRepresentation: MouseArea {
        implicitWidth: Kirigami.Units.iconSizes.medium
        implicitHeight: implicitWidth
        hoverEnabled: true
        enabled: dockService.registered
        onClicked: root.openPanelSettings()

        Kirigami.Icon {
            anchors.centerIn: parent
            width: Kirigami.Units.iconSizes.medium
            height: width
            source: "preferences-desktop-theme-global"
            opacity: parent.enabled ? 1 : 0.42
        }

        // The tooltip is attached to this MouseArea; its parent (the compact
        // container) has no containsMouse, which left the binding undefined.
        QQC2.ToolTip.visible: containsMouse
        QQC2.ToolTip.text: dockService.registered
            ? qsTr("Configure Arch Dock")
            : qsTr("Start Arch Dock to configure it")
    }

    fullRepresentation: ColumnLayout {
        anchors.fill: parent
        spacing: Kirigami.Units.smallSpacing

        PlasmaComponents.Button {
            Layout.fillWidth: true
            text: panelId.length > 0 ? qsTr("Configure Panel") : qsTr("Configure")
            icon.name: "settings-configure"
            enabled: dockService.registered
            onClicked: root.openPanelSettings()
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            PlasmaComponents.ToolButton {
                icon.name: "view-hidden"
                enabled: dockService.registered
                onClicked: root.callDock("toggleAutoHide")

                QQC2.ToolTip.visible: hovered
                QQC2.ToolTip.text: qsTr("Toggle dock auto-hide")
            }

            PlasmaComponents.ToolButton {
                icon.name: "list-add"
                enabled: dockService.registered
                onClicked: addPanelMenu.open()

                QQC2.ToolTip.visible: hovered
                QQC2.ToolTip.text: qsTr("Add an empty Arch Dock panel")

                QQC2.Menu {
                    id: addPanelMenu

                    Repeater {
                        model: [
                            { label: qsTr("Bottom edge"), edge: "bottom" },
                            { label: qsTr("Top edge"), edge: "top" },
                            { label: qsTr("Left edge"), edge: "left" },
                            { label: qsTr("Right edge"), edge: "right" },
                            { label: qsTr("Free panel"), edge: "free" }
                        ]

                        delegate: QQC2.MenuItem {
                            required property var modelData

                            text: modelData.label
                            onTriggered: root.createPanel(modelData.edge)
                        }
                    }
                }
            }
        }
    }
}
