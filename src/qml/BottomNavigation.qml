pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import "controls"

Rectangle {
    id: root
    required property Navigation navigation
    property int currentIndex: 0
    property real bottomInset: 0
    property real leftInset: 0
    property real rightInset: 0
    signal navigate(int index)
    color: Theme.surface
    border.width: 0

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: Theme.hairline
        color: Theme.border
    }

    Row {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: Theme.gapMedium + root.leftInset
        anchors.rightMargin: Theme.gapMedium + root.rightInset
        anchors.topMargin: Theme.gapTiny
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.gapSmall + root.bottomInset
        Repeater {
            model: root.navigation.pages
            delegate: Item {
                id: navigationItem
                required property var modelData
                width: parent.width / root.navigation.pages.length
                height: parent.height
                AppNavigationButton {
                    iconName: navigationItem.modelData.icon
                    label: navigationItem.modelData.shortTitle
                    selected: navigationItem.modelData.page === root.currentIndex
                    onClicked: root.navigate(navigationItem.modelData.page)
                }
            }
        }
    }
}
