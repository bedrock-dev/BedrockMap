pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Window

Menu {
    id: root
    // Popup visibility and the generated submenu entry have separate lifetimes.
    property bool menuItemVisible: true
    readonly property real widestItemWidth: {
        let result = Theme.ui(190)
        for (let index = 0; index < root.count; ++index) {
            const item = root.itemAt(index)
            if (item && item.visible)
            result = Math.max(result, item.implicitWidth)
        }
        return result
    }
    readonly property real preferredWidth: root.widestItemWidth + root.leftPadding + root.rightPadding
    readonly property real maximumMenuWidth: Math.max(Theme.ui(190), Screen.width - Theme.ui(24))
    readonly property real maximumMenuHeight: Screen.height - Theme.ui(48)
    readonly property real preferredHeight: contentItem ? contentItem.implicitHeight + topPadding + bottomPadding :
                                                          Theme.controlHeight

    width: Math.min(root.maximumMenuWidth, root.preferredWidth)
    height: contentItem ? Math.min(root.preferredHeight, root.maximumMenuHeight) : Theme.controlHeight
    padding: Theme.gapSmall
    margins: 0
    overlap: 1
    leftInset: 0
    topInset: 0
    rightInset: 0
    bottomInset: 0

    // A nested Menu becomes a submenu row in the parent Menu. Route that
    // generated row through the shared item styling; explicit AppMenuItem
    // children are still used directly.
    delegate: AppMenuItem {
        visible: !subMenu || subMenu.menuItemVisible
    }

    // Own the list layout instead of inheriting the platform style. Some
    // styles add their own row spacing, which makes generated submenu rows
    // appear farther from adjacent items.
    contentItem: ListView {
        implicitHeight: contentHeight
        model: root.contentModel
        currentIndex: root.currentIndex
        spacing: 0
        clip: true
        interactive: Window.window ? contentHeight + root.topPadding + root.bottomPadding > root.height : false

        ScrollIndicator.vertical: ScrollIndicator {}
    }

    background: Rectangle {
        radius: Theme.radiusMedium
        color: Theme.surface
        border.width: Theme.hairline
        border.color: Theme.border
    }
}
