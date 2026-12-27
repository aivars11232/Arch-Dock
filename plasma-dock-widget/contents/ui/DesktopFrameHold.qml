import QtQml

// Plasma's desktop opens its edit frame round a widget pressed for a moment
// (its container's editModeCondition AfterPressAndHold). On a panel of icons a
// slow click, or an icon held before it is dragged, is such a press, and the
// frame came up in the middle of it. Outside Plasma's edit mode a press opens
// none; in it the container is as Plasma has it.
Binding {
    property bool plasmaEditMode: false

    property: "editModeCondition"
    value: 1 // ItemContainer.Manual
    when: target !== null && !plasmaEditMode
}
