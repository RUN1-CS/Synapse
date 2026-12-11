import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Synapse.Backend

ApplicationWindow {
    id: win
    width: 480
    height: 780
    minimumWidth: 340
    minimumHeight: 460
    visible: true
    title: "Synapse"

    Material.theme: Theme.dark ? Material.Dark : Material.Light
    Material.primary: Theme.primary
    Material.accent: Theme.secondary
    Material.background: Theme.background
    Material.foreground: Theme.foreground

    function route() {
        stack.clear()
        if (Auth.state === Auth.SignedIn) stack.push(conversationsPage)
        else if (Auth.state === Auth.SignedOut) stack.push(loginPage)
    }
    function pushProfile(userId) {
        stack.push(profilePage, { userId: userId })
    }
    function goBack() {
        if (stack.currentItem && stack.currentItem.objectName === "chatPage") Chat.closeChat()
        else if (stack.depth > 1) stack.pop()
    }

    Component.onCompleted: route()
    Connections { target: Auth; function onStateChanged() { win.route() } }

    Connections {
        target: Chat
        function onSessionChanged() {
            if (Chat.session) stack.push(chatPage)
            else if (stack.currentItem && stack.currentItem.objectName === "chatPage") stack.pop()
        }
        function onActionFinished(ok, message) { if (!ok) toast.show(message) }
    }
    Connections {
        target: Auth
        function onSucceeded(message) { toast.show(message) }
        function onFailed(message) { toast.show(message) }
    }

    Shortcut { sequences: ["Escape", "Alt+Left"]; enabled: stack.depth > 1; onActivated: win.goBack() }

    StackView {
        id: stack
        anchors.fill: parent
    }
    BusyIndicator {
        anchors.centerIn: parent
        running: Auth.state === Auth.Initializing
        visible: running
    }
    Toast { id: toast }

    Component {
        id: loginPage
        LoginPage {}
    }
    Component {
        id: conversationsPage
        ConversationsPage {
            onOpenProfile: (userId) => win.pushProfile(userId)
            onOpenNotifications: stack.push(notificationsPage)
            onOpenSettings: stack.push(settingsPage)
        }
    }
    Component {
        id: chatPage
        ChatPage { onOpenProfile: (userId) => win.pushProfile(userId) }
    }
    Component {
        id: notificationsPage
        NotificationsPage {
            onBack: stack.pop()
            onOpenProfile: (userId) => win.pushProfile(userId)
        }
    }
    Component {
        id: profilePage
        ProfilePage {
            onBack: stack.pop()
            onEditProfile: { stack.pop(); stack.push(settingsPage) }
        }
    }
    Component {
        id: settingsPage
        SettingsPage { onBack: stack.pop() }
    }
}
