import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Synapse.Backend

Dialog {
    id: dialog
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    title: qsTr("Signed-in devices")
    width: Math.min(parent.width - 32, 460)
    height: Math.min(parent.height - 48, 480)
    onOpened: Auth.loadSessions()

    contentItem: ColumnLayout {
        spacing: 8
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: Auth.sessions
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                width: ListView.view.width
                contentItem: RowLayout {
                    spacing: 10
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Label { text: model.current ? qsTr("This device") : qsTr("Another device"); font.weight: Font.Medium }
                        Label { text: model.device; color: Theme.mutedForeground; font.pixelSize: 12; elide: Text.ElideRight; Layout.fillWidth: true }
                        Label { text: model.lastUsed; color: Theme.mutedForeground; font.pixelSize: 12 }
                    }
                    Button {
                        visible: !model.current
                        text: qsTr("Sign out")
                        flat: true
                        enabled: !Auth.busy
                        onClicked: Auth.revokeSession(model.sessionId)
                    }
                }
            }
            BusyIndicator { anchors.centerIn: parent; running: Auth.busy && list.count === 0; visible: running }
        }
        Button {
            text: qsTr("Sign out of all devices")
            Material.foreground: Theme.error
            flat: true
            Layout.alignment: Qt.AlignRight
            onClicked: { dialog.close(); Auth.logoutAll() }
        }
    }
    standardButtons: Dialog.Close
}
