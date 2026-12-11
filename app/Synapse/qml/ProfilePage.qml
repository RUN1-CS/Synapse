import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Synapse.Backend

Page {
    id: page
    objectName: "profilePage"
    property int userId: 0
    readonly property bool own: userId === Auth.user.id
    signal back()
    signal editProfile()
    background: Rectangle { color: Theme.background }

    ProfileController {
        id: pc
        store: Chat
        userId: page.own ? 0 : page.userId
    }
    readonly property var u: own ? Auth.user : pc.user

    header: ToolBar {
        Material.background: Theme.primary
        Material.foreground: Theme.onPrimary
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 4
            ToolButton { text: "←"; font.pixelSize: 22; Accessible.name: qsTr("Back"); onClicked: page.back() }
            Label { text: qsTr("Profile"); font.pixelSize: 20; font.weight: Font.Medium; Layout.fillWidth: true }
        }
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 48
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: column
            width: Math.min(parent.width - 48, 420)
            anchors.horizontalCenter: parent.horizontalCenter
            y: 24
            spacing: 10

            BusyIndicator { running: pc.loading; visible: running; Layout.alignment: Qt.AlignHCenter }
            Avatar { size: 112; name: page.u.displayName; url: page.u.avatarUrl; Layout.alignment: Qt.AlignHCenter }
            Label {
                text: page.u.displayName
                font.pixelSize: 24
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                Accessible.role: Accessible.Heading
            }
            Label {
                text: page.u.username ? "@" + page.u.username : ""
                color: Theme.mutedForeground
                Layout.alignment: Qt.AlignHCenter
            }
            Label {
                visible: text.length > 0
                text: page.u.bio
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
                Layout.topMargin: 6
            }
            Label {
                visible: pc.error.length > 0
                text: pc.error
                color: Theme.error
                wrapMode: Text.Wrap
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
            }

            // --- own profile ---
            Button {
                visible: page.own
                text: qsTr("Edit profile")
                highlighted: true
                Layout.alignment: Qt.AlignHCenter
                onClicked: page.editProfile()
            }

            // --- someone else ---
            ColumnLayout {
                visible: !page.own && pc.user.id > 0
                Layout.fillWidth: true
                spacing: 10
                readonly property string status: pc.user.friendStatus
                readonly property bool blocked: pc.user.blocked || pc.user.blockedByUser

                Button {
                    visible: parent.status === "accepted" && !parent.blocked
                    text: qsTr("Send message")
                    highlighted: true
                    Layout.alignment: Qt.AlignHCenter
                    onClicked: pc.startChat()
                }
                Button {
                    visible: parent.status === "none" && !parent.blocked
                    text: qsTr("Add friend")
                    highlighted: true
                    enabled: !pc.busy
                    Layout.alignment: Qt.AlignHCenter
                    onClicked: pc.requestFriend()
                }
                Button {
                    visible: parent.status === "incoming" && !parent.blocked
                    text: qsTr("Accept friend request")
                    highlighted: true
                    enabled: !pc.busy
                    Layout.alignment: Qt.AlignHCenter
                    onClicked: pc.accept(true)
                }
                Label {
                    visible: parent.status === "outgoing" && !parent.blocked
                    text: qsTr("Friend request sent")
                    color: Theme.mutedForeground
                    Layout.alignment: Qt.AlignHCenter
                }
                Label {
                    visible: pc.user.blockedByUser === true && !pc.user.blocked
                    text: qsTr("You can't contact this person.")
                    color: Theme.mutedForeground
                    Layout.alignment: Qt.AlignHCenter
                }
                Switch {
                    visible: parent.status === "accepted"
                    text: qsTr("Mute notifications")
                    checked: pc.user.muted
                    enabled: !pc.busy
                    Layout.alignment: Qt.AlignHCenter
                    onToggled: pc.setMuted(checked)
                }
                Button {
                    visible: !pc.user.blockedByUser
                    text: pc.user.blocked ? qsTr("Unblock") : qsTr("Block")
                    flat: true
                    enabled: !pc.busy
                    Material.foreground: pc.user.blocked ? Theme.primary : Theme.error
                    Layout.alignment: Qt.AlignHCenter
                    onClicked: pc.setBlocked(!pc.user.blocked)
                }
            }
        }
    }
}
