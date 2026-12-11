import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Dialogs
import QtQuick.Layouts
import Synapse.Backend

Page {
    id: page
    objectName: "settingsPage"
    signal back()
    background: Rectangle { color: Theme.background }

    header: ToolBar {
        Material.background: Theme.primary
        Material.foreground: Theme.onPrimary
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 4
            ToolButton { text: "←"; font.pixelSize: 22; Accessible.name: qsTr("Back"); onClicked: page.back() }
            Label { text: qsTr("Settings"); font.pixelSize: 20; font.weight: Font.Medium; Layout.fillWidth: true }
        }
    }

    FileDialog {
        id: picker
        title: qsTr("Choose a profile picture")
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.gif *.webp)")]
        onAccepted: Auth.updateAvatar(selectedFile)
    }
    SessionsDialog { id: sessionsDialog }
    DeleteAccountDialog { id: deleteDialog }

    component SectionTitle: Label {
        font.pixelSize: 13
        font.weight: Font.Bold
        font.capitalization: Font.AllUppercase
        color: Theme.primary
        Layout.topMargin: 18
        Accessible.role: Accessible.Heading
    }

    Flickable {
        anchors.fill: parent
        contentHeight: col.implicitHeight + 48
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: col
            width: Math.min(parent.width - 32, 520)
            anchors.horizontalCenter: parent.horizontalCenter
            y: 8
            spacing: 10

            Label {
                visible: Auth.error.length > 0
                text: Auth.error
                color: Theme.error
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            SectionTitle { text: qsTr("Profile") }
            RowLayout {
                spacing: 16
                Avatar { size: 72; name: Auth.user.displayName; url: Auth.user.avatarUrl }
                Button { text: qsTr("Change picture"); enabled: !Auth.busy; onClicked: picker.open() }
            }
            TextField {
                id: nameField
                Layout.fillWidth: true
                text: Auth.user.displayName
                placeholderText: qsTr("Display name")
                maximumLength: 64
                Accessible.name: qsTr("Display name")
            }
            TextArea {
                id: bioField
                Layout.fillWidth: true
                text: Auth.user.bio
                placeholderText: qsTr("Bio")
                wrapMode: TextArea.Wrap
                Layout.preferredHeight: Math.max(80, implicitHeight)
                Accessible.name: qsTr("Bio")
                onTextChanged: if (text.length > 500) text = text.substring(0, 500)
            }
            Button {
                text: qsTr("Save profile")
                highlighted: true
                enabled: !Auth.busy
                onClicked: Auth.updateProfile(nameField.text, bioField.text)
            }

            SectionTitle { text: qsTr("Password") }
            TextField { id: curPw; Layout.fillWidth: true; echoMode: TextInput.Password; placeholderText: qsTr("Current password"); Accessible.name: placeholderText }
            TextField { id: newPw; Layout.fillWidth: true; echoMode: TextInput.Password; placeholderText: qsTr("New password (at least 6 characters)"); Accessible.name: placeholderText }
            Button {
                text: qsTr("Change password")
                enabled: !Auth.busy && curPw.text.length > 0 && newPw.text.length > 0
                onClicked: { Auth.changePassword(curPw.text, newPw.text); curPw.clear(); newPw.clear() }
            }

            SectionTitle { text: qsTr("Appearance") }
            Switch {
                text: qsTr("Dark mode")
                checked: Theme.dark
                onToggled: Theme.setDark(checked)
            }
            Repeater {
                model: [
                    { key: "primary", label: qsTr("Primary") },
                    { key: "secondary", label: qsTr("Accent") },
                    { key: "background", label: qsTr("Background") },
                    { key: "surface", label: qsTr("Surface") },
                    { key: "error", label: qsTr("Error") }
                ]
                delegate: RowLayout {
                    id: colorRow
                    Layout.fillWidth: true
                    spacing: 12
                    Label { text: modelData.label; Layout.preferredWidth: 100 }
                    Rectangle {
                        width: 28; height: 28; radius: 14
                        color: Theme.colorText(modelData.key)
                        border.width: 1
                        border.color: Qt.rgba(Theme.foreground.r, Theme.foreground.g, Theme.foreground.b, 0.3)
                        Connections { target: Theme; function onChanged() { parent.color = Theme.colorText(modelData.key) } }
                    }
                    TextField {
                        id: hex
                        Layout.fillWidth: true
                        text: Theme.colorText(modelData.key)
                        font.family: "monospace"
                        inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhPreferLowercase
                        Accessible.name: qsTr("%1 colour as hex").arg(modelData.label)
                        onEditingFinished: if (!Theme.setColor(modelData.key, text)) text = Theme.colorText(modelData.key)
                        Connections { target: Theme; function onChanged() { if (!hex.activeFocus) hex.text = Theme.colorText(modelData.key) } }
                    }
                }
            }
            RowLayout {
                spacing: 10
                Button { text: qsTr("Light preset"); flat: true; onClicked: Theme.applyPreset(false) }
                Button { text: qsTr("Dark preset"); flat: true; onClicked: Theme.applyPreset(true) }
            }

            SectionTitle { text: qsTr("Account") }
            Label { text: qsTr("Signed in as @%1 on %2").arg(Auth.user.username).arg(Auth.serverUrl); color: Theme.mutedForeground; wrapMode: Text.Wrap; Layout.fillWidth: true }
            Label { visible: Auth.notice.length > 0; text: Auth.notice; color: Theme.mutedForeground; wrapMode: Text.Wrap; Layout.fillWidth: true; font.pixelSize: 12 }
            RowLayout {
                spacing: 10
                Button { text: qsTr("Devices…"); onClicked: sessionsDialog.open() }
                Button { text: qsTr("Log out"); onClicked: Auth.logout() }
            }
            Button {
                text: qsTr("Delete account…")
                flat: true
                Material.foreground: Theme.error
                onClicked: deleteDialog.open()
            }
        }
    }
}
