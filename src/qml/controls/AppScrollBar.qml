import BedrockMap 1.0
import QtQuick
import QtQuick.Controls

ScrollBar {
    id: root

    z: 1
    padding: Theme.ui(1)
    leftPadding: Theme.ui(5)
    minimumSize: Math.min(1, Theme.ui(28) / Math.max(1, height))
    policy: ScrollBar.AsNeeded
    visible: size > 0 && size < 1
    contentItem: Rectangle {
        implicitWidth: Theme.ui(6)
        implicitHeight: Theme.ui(6)
        radius: Math.min(width, height) / 2
        color: root.pressed ? Theme.accent : Theme.muted
        opacity: root.pressed || root.hovered ? 0.95 : 0.55
    }
    background: Rectangle {
        color: "transparent"
    }
}
