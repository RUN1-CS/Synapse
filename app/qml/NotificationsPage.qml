import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Synapse.Backend

Page {
    id: page
    objectName: "notificationsPage"
    signal openProfile(int userId)
    signal back()
    background: Rectangle { color: Theme.background }

    header: ToolBar {
        Material.background: Theme.primary
        Material.foreground: Theme.onPrimary
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 4
            ToolButton { text: "←"; font.pixelSize: 22; Accessible.name: qsTr("Back"); onClicked: page.back() }
            Label { text: qsTr("Notifications"); font.pixelSize: 20; font.weight: Font.Medium; Layout.fillWidth: true }
            ToolButton {
                text: qsTr("Mark all read")
                visible: Chat.notifications.count > 0
                onClicked: Chat.markAllNotificationsRead()
            }
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        clip: true
        model: Chat.notifications
        ScrollBar.vertical: ScrollBar {}
        delegate: ItemDelegate {
            width: ListView.view.width
            height: 68
            onClicked: {
                if (model.type === "friend_request") page.openProfile(model.actorId)
                else {
                    Chat.markNotificationRead(model.notificationId)
                    Chat.openChat(model.actorId, model.actorName, "", model.actorAvatar)
                }
            }
            Accessible.name: model.title
            contentItem: RowLayout {
                spacing: 12
                Avatar { size: 40; name: model.actorName; url: model.actorAvatar }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Label { text: model.title; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    Label { text: model.timeText; font.pixelSize: 12; color: Theme.mutedForeground }
                }
                ToolButton {
                    text: "✓"
                    Accessible.name: qsTr("Mark as read")
                    onClicked: Chat.markNotificationRead(model.notificationId)
                }
            }
        }
        Label {
            anchors.centerIn: parent
            visible: list.count === 0
            text: qsTr("You're all caught up")
            color: Theme.mutedForeground
        }
    }
}
