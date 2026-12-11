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
    title: qsTr("Delete account")
    width: Math.min(parent.width - 32, 400)
    onOpened: { pw.clear(); pw.forceActiveFocus() }

    contentItem: ColumnLayout {
        spacing: 12
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: qsTr("This permanently deletes your account, your messages and your friendships. It cannot be undone.")
        }
        TextField {
            id: pw
            Layout.fillWidth: true
            echoMode: TextInput.Password
            placeholderText: qsTr("Confirm with your password")
            Accessible.name: qsTr("Password")
            Keys.onReturnPressed: del.clicked()
        }
    }
    footer: DialogButtonBox {
        Button { text: qsTr("Cancel"); flat: true; DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
        Button {
            id: del
            text: qsTr("Delete forever")
            enabled: pw.text.length > 0 && !Auth.busy
            Material.background: Theme.error
            Material.foreground: "white"
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }
    onAccepted: Auth.deleteAccount(pw.text)
}
