import QtQuick
import QtQuick.Controls as QQC2
import QtTest
import "../plasma-widget/contents/ui"

// The button of the Arch Dock Control applet says what it does, and while
// Arch Dock does not run what to do about it; it opens Panel Studio only
// while Arch Dock runs.
TestCase {
    name: "ControlButton"
    when: windowShown
    visible: true
    width: 200
    height: 200

    Component {
        id: buttonComponent

        ControlButton {
            x: 60
            y: 60
        }
    }

    SignalSpy {
        id: opened

        signalName: "opened"
    }

    function test_hintAndClick_data() {
        return [
            { tag: "running", running: true, hint: "Configure Arch Dock", opens: 1, faint: false },
            { tag: "not-running", running: false, hint: "Start Arch Dock to configure it", opens: 0, faint: true }
        ]
    }

    function test_hintAndClick(data) {
        const button = createTemporaryObject(buttonComponent, this, { running: data.running })
        verify(button !== null)
        opened.target = button
        opened.clear()
        mouseMove(button, -20, -20)
        verify(!button.QQC2.ToolTip.visible)
        mouseMove(button, button.width / 2, button.height / 2)
        tryVerify(() => button.QQC2.ToolTip.visible, 3000, "the hint shows")
        compare(button.QQC2.ToolTip.text, data.hint)
        mouseClick(button)
        compare(opened.count, data.opens)
        compare(findChild(button, "control-button-icon").opacity < 1, data.faint)
    }
}
