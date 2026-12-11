import QtQuick
import Synapse.Backend

// Round avatar: the picture when there is one, otherwise the initial on a coloured disc.
Item {
    id: root
    property string name: ""
    property string url: ""
    property int size: 40

    implicitWidth: size
    implicitHeight: size
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("Profile picture of %1").arg(name)

    Image {
        anchors.fill: parent
        asynchronous: true
        cache: true
        sourceSize: Qt.size(root.size * 2, root.size * 2)
        source: "image://avatar/" + root.size + "/" + String(Theme.primary).substring(1) + "/"
                + encodeURIComponent(root.name.length > 0 ? root.name.charAt(0).toUpperCase() : "?") + "/"
                + encodeURIComponent(root.url)
    }
}
