// Add Panel template: an empty Arch Dock panel on the bottom edge. The Plasma
// panel made here only carries the order to Arch Dock, which takes it away and
// puts a panel of its own on the edge.
const bridgePanel = new Panel;
bridgePanel.height = Math.max(1, Math.round(gridUnit));
bridgePanel.lengthMode = "fit";

const token = "archdock-edge-template-" + bridgePanel.id
    + ":" + currentActivity()
    + ":" + Date.now().toString(36)
    + ":" + Math.random().toString(36).slice(2);
const bridge = bridgePanel.addWidget("org.archdock.control");
bridge.currentConfigGroup = ["General"];
bridge.writeConfig("bootstrapAction", "create-bar-bottom");
bridge.writeConfig("bootstrapToken", token);
bridge.writeConfig("bootstrapPanelId", bridgePanel.id);
bridge.reloadConfig();
