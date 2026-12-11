import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

Popup {
    id: toast
    property alias text: label.text

    function show(message) {
        label.text = message
        open()
        hideTimer.restart()
    }

    parent: Overlay.overlay
    x: Math.round((parent.width - width) / 2)
    y: parent.height - height - 32
    padding: 14
    closePolicy: Popup.NoAutoClose
    focus: false
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 120 } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 200 } }

    background: Rectangle {
        radius: 8
        color: Material.dark ? "#e6e6ea" : "#323236"
    }
    contentItem: Label {
        id: label
        color: Material.dark ? "#1b1b1f" : "#f2f2f6"
        wrapMode: Text.Wrap
        width: Math.min(implicitWidth, toast.parent.width - 64)
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    Timer { id: hideTimer; interval: 3500; onTriggered: toast.close() }
}
