import QtQuick

// Finishes the panels of Plasma's Add Panel menu: the short-lived native panel
// such a template created asks the Arch Dock backend, with retries, for the
// real panel, free or on an edge, and the backend removes the temporary one.
Item {
    id: root

    property string action: ""
    property string token: ""
    property int panelId: -1
    property int maximumAttempts: 8
    property int baseRetryInterval: 150
    property int maximumRetryInterval: 4000
    // How often one is asked for that Arch Dock cannot make yet: during an
    // update, or while a profile waits to be put right.
    property int waitingInterval: 30000
    property bool requestPending: false
    property int attempts: 0
    // The edge a bar was asked for; empty for a free panel.
    readonly property string barEdge: (/^create-bar-(top|bottom|left|right)$/.exec(action) || ["", ""])[1]
    readonly property bool ready: (action === "create-circular-free-panel" || barEdge.length > 0)
        && panelId >= 0 && token.length > 0

    signal request(int panelId, string token)

    function tryRequest() {
        if (requestPending || !ready)
            return;
        retryTimer.stop();
        requestPending = true;
        ++attempts;
        request(panelId, token);
    }

    function scheduleRetry(waits) {
        requestPending = false;
        if (!ready || (attempts >= maximumAttempts && !waits))
            return;
        retryTimer.interval = attempts >= maximumAttempts ? waitingInterval : Math.min(
            maximumRetryInterval,
            baseRetryInterval * Math.pow(2, Math.max(0, attempts - 1)));
        retryTimer.restart();
    }

    function resolved(result, waits) {
        if (typeof result === "string" && result.length > 0) {
            retryTimer.stop();
            requestPending = false;
            attempts = 0;
            return;
        }
        scheduleRetry(waits === true);
    }

    function rejected() {
        scheduleRetry(false);
    }

    function nudge() {
        if (requestPending)
            return;
        attempts = 0;
        tryRequest();
    }

    function settleConfiguration() {
        retryTimer.stop();
        requestPending = false;
        attempts = 0;
        tryRequest();
    }

    width: 0
    height: 0
    visible: false

    onActionChanged: configurationTimer.restart()
    onTokenChanged: configurationTimer.restart()
    onPanelIdChanged: configurationTimer.restart()
    Component.onCompleted: configurationTimer.restart()

    Timer {
        id: configurationTimer

        interval: 0
        repeat: false
        onTriggered: root.settleConfiguration()
    }

    Timer {
        id: retryTimer

        repeat: false
        onTriggered: root.tryRequest()
    }
}
