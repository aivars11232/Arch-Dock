import QtQuick
import QtQuick.Effects
import org.kde.taskmanager as TaskManager
import org.kde.pipewire as PipeWire

// Optional platform adapter, loaded only through the Plasma preview host.
Item {
    id: root
    property string windowId: ""
    readonly property bool ready: capture.nodeId > 0 && stream.ready
        && stream.state !== PipeWire.PipeWireSourceItem.Error

    TaskManager.ScreencastingRequest {
        id: capture
        uuid: root.windowId
    }
    // The window's picture stands on a soft shadow, as Plasma's does.
    MultiEffect {
        anchors.fill: stream
        visible: root.ready
        source: stream
        shadowEnabled: true
        shadowVerticalOffset: 3
        blurMax: 16
    }
    PipeWire.PipeWireSourceItem {
        id: stream
        anchors.fill: parent
        nodeId: capture.nodeId
        objectSerial: capture.objectSerial
    }
}
