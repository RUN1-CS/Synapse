import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Synapse.Backend

Page {
    id: page
    objectName: "loginPage"
    background: Rectangle { color: Theme.background }

    function submit(create) {
        if (create) Auth.registerAccount(username.text, password.text)
        else Auth.login(username.text, password.text)
    }

    Flickable {
        anchors.fill: parent
        contentHeight: Math.max(height, form.implicitHeight + 64)
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: form
            width: Math.min(parent.width - 48, 380)
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.verticalCenter: parent.verticalCenter
            spacing: 14

            Label {
                text: "Synapse"
                font.pixelSize: 34
                font.weight: Font.DemiBold
                color: Theme.primary
                Layout.alignment: Qt.AlignHCenter
                Accessible.role: Accessible.Heading
            }
            Label {
                text: qsTr("Sign in to continue")
                color: Theme.mutedForeground
                Layout.alignment: Qt.AlignHCenter
                Layout.bottomMargin: 8
            }

            TextField {
                id: username
                Layout.fillWidth: true
                placeholderText: qsTr("Username")
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                enabled: !Auth.busy
                onTextEdited: Auth.clearError()
                Keys.onReturnPressed: password.forceActiveFocus()
                Accessible.name: qsTr("Username")
            }
            TextField {
                id: password
                Layout.fillWidth: true
                placeholderText: qsTr("Password")
                echoMode: TextInput.Password
                enabled: !Auth.busy
                onTextEdited: Auth.clearError()
                Keys.onReturnPressed: page.submit(false)
                Accessible.name: qsTr("Password")
            }

            Label {
                Layout.fillWidth: true
                visible: Auth.error.length > 0
                text: Auth.error
                color: Theme.error
                wrapMode: Text.Wrap
                Accessible.role: Accessible.AlertMessage
            }
            Label {
                Layout.fillWidth: true
                visible: Auth.notice.length > 0
                text: Auth.notice
                color: Theme.mutedForeground
                wrapMode: Text.Wrap
                font.pixelSize: 12
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Button {
                    Layout.fillWidth: true
                    text: qsTr("Log in")
                    highlighted: true
                    enabled: !Auth.busy
                    onClicked: page.submit(false)
                }
                Button {
                    Layout.fillWidth: true
                    text: qsTr("Create account")
                    flat: true
                    enabled: !Auth.busy
                    onClicked: page.submit(true)
                }
            }
            BusyIndicator {
                running: Auth.busy
                visible: Auth.busy
                Layout.alignment: Qt.AlignHCenter
            }

            Button {
                id: serverToggle
                flat: true
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Server: %1").arg(Auth.serverUrl)
                font.pixelSize: 12
                onClicked: serverRow.visible = !serverRow.visible
                Accessible.name: qsTr("Change server, currently %1").arg(Auth.serverUrl)
            }
            RowLayout {
                id: serverRow
                visible: false
                Layout.fillWidth: true
                TextField {
                    id: serverField
                    Layout.fillWidth: true
                    text: Auth.serverUrl
                    placeholderText: qsTr("https://chat.example.com")
                    inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
                    Keys.onReturnPressed: applyServer.clicked()
                    Accessible.name: qsTr("Server address")
                }
                Button {
                    id: applyServer
                    text: qsTr("Use")
                    onClicked: if (Auth.setServerUrl(serverField.text)) serverRow.visible = false
                }
            }
        }
    }
}
