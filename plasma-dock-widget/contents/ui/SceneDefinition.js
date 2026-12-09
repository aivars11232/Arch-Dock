.pragma library

// The panel definition an applet hands to its PanelScene. The applet and the
// Studio truth matrix test both build it here, so what the
// test draws is what a panel draws.
//
// host: { freeSurface, vertical, screenEdge, effectiveRendererTier,
//         nativeScenePadding, baseCellSize }
function build(configuration, host) {
    const definition = {};
    const source = configuration || {};
    for (const key of Object.keys(source)) {
        if (key !== "capabilityResolution")
            definition[key] = source[key];
    }
    definition.edge = host.freeSurface ? "free" : host.vertical ? "left" : "bottom";
    // The screen edge an edge panel really stands on, which a decoration
    // faces away from, into the screen: where its host holds it (a Plasma
    // panel moved in Plasma's own edit mode, until Arch Dock follows it
    // there), else the edge its settings say.
    const edges = ["top", "bottom", "left", "right"];
    definition.screenEdge = host.freeSurface ? ""
        : edges.indexOf(String(host.screenEdge)) >= 0 ? String(host.screenEdge)
        : edges.indexOf(String(source.edge)) >= 0 ? String(source.edge)
        : definition.edge;
    definition.rendererTier = String(
        source.rendererTier || host.effectiveRendererTier || "procedural2d");
    if (host.freeSurface) {
        definition.layout = source.layout || "circular";
    } else {
        // An edge panel lays its row out along the edge it is on, at its own
        // icon cell size, scale and padding, whatever the record holds.
        definition.layout = host.vertical ? "vertical" : "horizontal";
        definition.layoutScale = 1;
        definition.layoutAngle = 0;
        definition.layoutPadding = host.nativeScenePadding;
        definition.iconSize = host.baseCellSize;
    }
    return definition;
}
