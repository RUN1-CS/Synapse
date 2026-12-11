import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Synapse.Backend

Page {
    id: page
    objectName: "conversationsPage"
    background: Rectangle { color: Theme.background }

    signal openProfile(int userId)
    signal openNotifications()
    signal openSettings()

    header: ToolBar {
        Material.background: Theme.primary
        Material.foreground: Theme.onPrimary
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            Label {
                text: qsTr("Messages")
                font.pixelSize: 20
                font.weight: Font.Medium
                Layout.fillWidth: true
                Accessible.role: Accessible.Heading
            }
            BusyIndicator {
                running: Chat.refreshing
                visible: Chat.refreshing
                implicitWidth: 28
                implicitHeight: 28
            }
            ToolButton {
                text: Chat.notifications.count > 0 ? qsTr("Notifications (%1)").arg(Chat.notifications.count) : qsTr("Notifications")
                onClicked: page.openNotifications()
            }
            ToolButton {
                text: "⋮"
                font.pixelSize: 20
                Accessible.name: qsTr("More")
                onClicked: menu.popup()
                Menu {
                    id: menu
                    MenuItem { text: qsTr("My profile"); onTriggered: page.openProfile(Auth.user.id) }
                    MenuItem { text: qsTr("Settings"); onTriggered: page.openSettings() }
                    MenuItem { text: qsTr("Refresh"); onTriggered: Chat.refresh() }
                    MenuSeparator {}
                    MenuItem { text: qsTr("Log out"); onTriggered: Auth.logout() }
                }
            }
        }
    }

    Shortcut { sequences: ["F5", "Ctrl+R"]; onActivated: Chat.refresh() }
    Shortcut { sequences: ["Ctrl+N"]; onActivated: newChat.open() }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Pane {
            Layout.fillWidth: true
            visible: Chat.error.length > 0
            Material.background: Theme.error
            padding: 10
            RowLayout {
                anchors.fill: parent
                Label { text: Chat.error; wrapMode: Text.Wrap; Layout.fillWidth: true; color: "white" }
                Button { text: qsTr("Dismiss"); flat: true; Material.foreground: "white"; onClicked: Chat.clearError() }
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: Chat.conversations
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}

            delegate: ItemDelegate {
                width: ListView.view.width
                height: 72
                onClicked: Chat.openChat(model.userId, model.displayName, model.username, model.avatarUrl)
                Accessible.name: model.displayName + ", " + model.subtitle + (model.unread ? ", " + qsTr("unread") : "")

                contentItem: RowLayout {
                    spacing: 14
                    Avatar { size: 46; name: model.displayName; url: model.avatarUrl }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                text: model.displayName
                                font.weight: model.unread ? Font.Bold : Font.Medium
                                font.pixelSize: 16
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            Label { text: model.timeText; font.pixelSize: 12; color: Theme.mutedForeground }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                text: model.subtitle
                                elide: Text.ElideRight
                                color: model.unread ? Theme.foreground : Theme.mutedForeground
                                font.weight: model.unread ? Font.DemiBold : Font.Normal
                                Layout.fillWidth: true
                            }
                            Rectangle {
                                visible: model.unread
                                width: 10; height: 10; radius: 5
                                color: Theme.secondary
                            }
                        }
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                visible: list.count === 0 && !Chat.refreshing
                horizontalAlignment: Text.AlignHCenter
                color: Theme.mutedForeground
                text: qsTr("No conversations yet.\nPress + to find someone to talk to.")
            }
        }
    }

    RoundButton {
        id: fab
        anchors { right: parent.right; bottom: parent.bottom; margins: 20 }
        text: "+"
        font.pixelSize: 26
        highlighted: true
        Material.background: Theme.secondary
        Material.foreground: Theme.onSecondary
        implicitWidth: 56; implicitHeight: 56
        Accessible.name: qsTr("New conversation")
        onClicked: newChat.open()
    }

    NewChatDialog {
        id: newChat
        onProfileRequested: (userId) => page.openProfile(userId)
    }
}
