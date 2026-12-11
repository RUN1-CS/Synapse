import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Synapse.Backend

Dialog {
    id: dialog
    signal profileRequested(int userId)

    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    title: qsTr("New conversation")
    width: Math.min(parent.width - 32, 440)
    height: Math.min(parent.height - 48, 560)
    padding: 0
    standardButtons: Dialog.Close

    onOpened: { search.text = ""; Chat.searchUsers(""); search.forceActiveFocus() }

    contentItem: ColumnLayout {
        spacing: 0
        TextField {
            id: search
            Layout.fillWidth: true
            Layout.margins: 12
            placeholderText: qsTr("Search people")
            Accessible.name: qsTr("Search people")
            onTextChanged: debounce.restart()
            Timer { id: debounce; interval: 250; onTriggered: Chat.searchUsers(search.text) }
        }
        ListView {
            id: users
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: Chat.userSearch
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                width: ListView.view.width
                height: 64
                readonly property bool canChat: model.friendStatus === "accepted" && !model.blocked
                onClicked: {
                    if (canChat) { dialog.close(); Chat.openChat(model.userId, model.displayName, model.username, model.avatarUrl) }
                    else { dialog.close(); dialog.profileRequested(model.userId) }
                }
                contentItem: RowLayout {
                    spacing: 12
                    Avatar { size: 40; name: model.displayName; url: model.avatarUrl }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Label { text: model.displayName; font.weight: Font.Medium; elide: Text.ElideRight; Layout.fillWidth: true }
                        Label {
                            text: "@" + model.username + (model.relationLabel ? "  ·  " + model.relationLabel : "")
                            color: Theme.mutedForeground
                            font.pixelSize: 12
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                    Button {
                        visible: model.friendStatus === "none" && !model.blocked
                        text: qsTr("Add")
                        flat: true
                        onClicked: Chat.requestFriend(model.userId)
                    }
                    Button {
                        visible: model.friendStatus === "incoming" && !model.blocked
                        text: qsTr("Accept")
                        highlighted: true
                        onClicked: Chat.respondFriend(model.userId, true)
                    }
                }
            }
            BusyIndicator { anchors.centerIn: parent; running: Chat.userSearch.loading; visible: running }
            Label {
                anchors.centerIn: parent
                visible: users.count === 0 && !Chat.userSearch.loading
                text: qsTr("Nobody found")
                color: Theme.mutedForeground
            }
        }
    }
}
