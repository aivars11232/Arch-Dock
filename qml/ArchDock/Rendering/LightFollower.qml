import QtQml

// Stands wearing a piece of a panel's decoration (StandPiece2D,
// StandDecoration3D) say so on the decoration whose lights they follow, in
// its count `followers`: a decoration with no light of its own (a closed
// frame, its brackets left out) keeps its lights' clock running only for them.
QtObject {
    id: root

    // The decoration followed now, null for none.
    property var decoration: null
    property var counted: null

    function follow(wanted) {
        if (wanted === counted)
            return
        if (counted && counted.followers !== undefined)
            counted.followers -= 1
        counted = wanted
        if (counted && counted.followers !== undefined)
            counted.followers += 1
    }
    onDecorationChanged: follow(decoration)
    Component.onDestruction: follow(null)
}
