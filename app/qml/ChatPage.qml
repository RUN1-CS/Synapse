import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Synapse.Backend

Page {
    id: page
    objectName: "chatPage"
    readonly property ChatSession chat: Chat.session
    signal openProfile(int userId)
    background: Rectangle { color: Theme.background }

    header: ToolBar {
        Material.background: Theme.primary
        Material.foreground: Theme.onPrimary
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 4
            spacing: 8
            ToolButton {
                text: "←"
                font.pixelSize: 22
                Accessible.name: qsTr("Back")
                onClicked: Chat.closeChat()
            }
            Avatar { size: 34; name: page.chat ? page.chat.title : ""; url: page.chat ? page.chat.avatarUrl : "" }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: page.chat ? page.chat.title : ""
                    font.pixelSize: 17
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                    Accessible.role: Accessible.Heading
                }
                Label {
                    visible: !Chat.online
                    text: qsTr("Offline — reconnecting…")
                    font.pixelSize: 11
                    opacity: 0.85
                }
            }
            ToolButton {
                text: qsTr("Profile")
                enabled: page.chat !== null
                onClicked: page.openProfile(page.chat.userId)
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Pane {
            Layout.fillWidth: true
            visible: page.chat && page.chat.error.length > 0
            Material.background: Theme.error
            padding: 10
            RowLayout {
                anchors.fill: parent
                Label { text: page.chat ? page.chat.error : ""; wrapMode: Text.Wrap; Layout.fillWidth: true; color: "white" }
                Button { text: qsTr("Retry"); flat: true; Material.foreground: "white"; onClicked: page.chat.reload() }
                Button { text: qsTr("Dismiss"); flat: true; Material.foreground: "white"; onClicked: page.chat.clearError() }
            }
        }

        ListView {
            id: view
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            // Newest message is row 0 and sits at the bottom; older pages append at the top
            // without moving what the user is looking at.
            verticalLayoutDirection: ListView.BottomToTop
            model: page.chat ? page.chat.messages : null
            spacing: 6
            boundsBehavior: Flickable.StopAtBounds
            topMargin: 10
            bottomMargin: 10
            ScrollBar.vertical: ScrollBar {}
            onAtYEndChanged: if (atYEnd && page.chat) page.chat.loadOlder()

            delegate: Item {
                id: row
                width: ListView.view.width
                height: bubbleRow.height

                readonly property bool mine: model.mine
                readonly property real maxBubble: Math.min(row.width * 0.78, 460)

                Row {
                    id: bubbleRow
                    spacing: 8
                    anchors.right: row.mine ? parent.right : undefined
                    anchors.left: row.mine ? undefined : parent.left
                    anchors.rightMargin: 12
                    anchors.leftMargin: 12

                    Avatar {
                        visible: !row.mine
                        size: 32
                        name: model.sender
                        url: model.avatarUrl
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: page.openProfile(model.userId) }
                    }

                    Rectangle {
                        id: bubble
                        radius: 14
                        color: row.mine ? Theme.outgoingBubble : Theme.surface
                        border.width: row.mine ? 0 : 1
                        border.color: Qt.rgba(Theme.foreground.r, Theme.foreground.g, Theme.foreground.b, 0.12)
                        width: Math.min(row.maxBubble, Math.max(body.implicitWidth, meta.implicitWidth, nameLabel.visible ? nameLabel.implicitWidth : 0) + 24)
                        height: content.implicitHeight + 16

                        Column {
                            id: content
                            x: 12; y: 8
                            width: bubble.width - 24
                            spacing: 3
                            Label {
                                id: nameLabel
                                visible: !row.mine
                                text: model.sender
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                color: Theme.primary
                                elide: Text.ElideRight
                                width: parent.width
                            }
                            TextEdit {
                                id: body
                                width: parent.width
                                text: model.text
                                textFormat: TextEdit.PlainText
                                wrapMode: TextEdit.Wrap
                                readOnly: true
                                selectByMouse: true
                                color: row.mine ? Theme.outgoingText : Theme.foreground
                                selectedTextColor: Theme.onPrimary
                                selectionColor: Theme.primary
                                font.pixelSize: 15
                                Accessible.role: Accessible.StaticText
                                Accessible.name: (row.mine ? qsTr("You") : model.sender) + ": " + model.text
                            }
                            Row {
                                id: meta
                                spacing: 8
                                anchors.right: parent.right
                                Label {
                                    text: model.timeText
                                    font.pixelSize: 11
                                    color: row.mine ? Theme.outgoingText : Theme.mutedForeground
                                    opacity: 0.75
                                }
                                Label {
                                    visible: row.mine
                                    font.pixelSize: 11
                                    color: model.state === "failed" ? Theme.error : Theme.outgoingText
                                    opacity: model.state === "failed" ? 1 : 0.75
                                    text: model.state === "pending" ? qsTr("Sending…")
                                        : model.state === "failed" ? qsTr("Not sent")
                                        : model.state === "delivered" ? qsTr("Delivered")
                                        : model.state === "read" ? qsTr("Read") : qsTr("Sent")
                                }
                            }
                            Row {
                                visible: row.mine && model.state === "failed"
                                spacing: 12
                                anchors.right: parent.right
                                Label {
                                    text: "<a href='retry'>" + qsTr("Retry") + "</a>"
                                    font.pixelSize: 12
                                    linkColor: Theme.error
                                    onLinkActivated: page.chat.retry(model.clientId)
                                }
                                Label {
                                    text: "<a href='discard'>" + qsTr("Delete") + "</a>"
                                    font.pixelSize: 12
                                    linkColor: Theme.error
                                    onLinkActivated: page.chat.discard(model.clientId)
                                }
                            }
                            Label {
                                visible: row.mine && model.state === "failed" && model.failure.length > 0
                                width: parent.width
                                text: model.failure
                                wrapMode: Text.Wrap
                                font.pixelSize: 11
                                color: Theme.error
                            }
                        }
                    }
                }
            }

            BusyIndicator {
                anchors.centerIn: parent
                running: page.chat && page.chat.loading
                visible: running
            }
            Label {
                anchors.centerIn: parent
                visible: page.chat && !page.chat.loading && view.count === 0 && page.chat.error.length === 0
                text: qsTr("No messages yet. Say hello!")
                color: Theme.mutedForeground
            }
            footer: BusyIndicator {
                width: view.width
                height: 36
                running: page.chat && page.chat.loadingOlder
                visible: running
            }
        }

        Pane {
            Layout.fillWidth: true
            padding: 8
            Material.background: Theme.surface
            RowLayout {
                anchors.fill: parent
                spacing: 8
                ScrollView {
                    Layout.fillWidth: true
                    Layout.maximumHeight: 120
                    TextArea {
                        id: input
                        placeholderText: qsTr("Message")
                        wrapMode: TextArea.Wrap
                        enabled: page.chat !== null && !page.chat.loading
                        Accessible.name: qsTr("Message")
                        Keys.onPressed: (event) => {
                            if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !(event.modifiers & Qt.ShiftModifier)) {
                                event.accepted = true
                                sendButton.clicked()
                            }
                        }
                    }
                }
                Button {
                    id: sendButton
                    text: qsTr("Send")
                    highlighted: true
                    enabled: input.text.trim().length > 0 && page.chat !== null && !page.chat.loading
                    onClicked: {
                        if (!enabled) return
                        page.chat.send(input.text)
                        input.clear()
                    }
                }
            }
        }
    }
}
