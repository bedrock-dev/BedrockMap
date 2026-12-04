pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import "controls"

Rectangle {
    id: root
    required property Navigation navigation
    property int currentIndex: 0
    property bool darkMode: true
    property bool collapsed: false
    property real topInset: 0
    property real bottomInset: 0
    property real leftInset: 0
    readonly property bool denseVertical: Theme.shortWindow
    readonly property real sideMargin: root.collapsed ? Theme.gapMedium : Theme.gapLarge
    readonly property real itemSpacing: root.denseVertical ? Theme.gapTiny : Theme.gapSmall
    readonly property real navRowHeight: root.denseVertical ? Theme.ui(34) : Theme.ui(38)
    signal navigate(int index)
    signal closeSessionRequested(int index)
    signal toggleTheme
    signal toggleCollapsed

    color: Theme.surface
    border.width: 0

    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: Theme.hairline
        color: Theme.border
    }

    Column {
        id: topSection
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: root.sideMargin + root.topInset
        anchors.leftMargin: root.sideMargin + root.leftInset
        anchors.rightMargin: root.sideMargin
        spacing: root.itemSpacing

        AppListRow {
            height: root.navRowHeight
            iconName: root.collapsed ? "collapse_right" : "collapse_left"
            label: qsTr("Collapse sidebar")
            compact: root.collapsed
            onClicked: root.toggleCollapsed()
        }

        AppListRow {
            height: root.navRowHeight
            label: root.navigation.pages[root.navigation.pageWorlds].title
            iconName: root.navigation.pages[root.navigation.pageWorlds].icon
            selected: root.currentIndex === root.navigation.pageWorlds
            compact: root.collapsed
            onClicked: root.navigate(root.navigation.pageWorlds)
        }

        Text {
            visible: !root.collapsed && App.openSessions.count > 0 && !root.denseVertical
            text: root.navigation.pages[root.navigation.pageSessions].title
            color: Theme.muted
            font.pixelSize: Theme.fontSmall
            leftPadding: Theme.gapMedium
        }
    }

    ListView {
        id: openWorldList
        visible: App.openSessions.count > 0
        anchors.top: topSection.bottom
        anchors.bottom: bottomSection.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: root.sideMargin + root.leftInset
        anchors.rightMargin: root.sideMargin
        anchors.topMargin: Theme.gapSmall
        anchors.bottomMargin: Theme.gapSmall
        clip: true
        spacing: Theme.gapTiny
        model: App.openSessions
        delegate: SessionListRow {
            width: openWorldList.width
            preferredHeight: root.collapsed ? Theme.sidebarCollapsedItemSize : (root.denseVertical ? Theme.ui(34) :
                                                                                                     Theme.ui(38))
            railMode: root.collapsed
            showPath: false
            active: App.workspaceOpen && sessionIndex === App.workspaceIndex
            onCloseRequested: root.closeSessionRequested(sessionIndex)
        }
    }

    Column {
        id: bottomSection
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottomMargin: root.sideMargin + root.bottomInset
        anchors.leftMargin: root.sideMargin + root.leftInset
        anchors.rightMargin: root.sideMargin
        spacing: root.itemSpacing

        Rectangle {
            width: parent.width
            height: Theme.hairline
            color: Theme.border
        }
        AppListRow {
            height: root.navRowHeight
            label: root.navigation.pages[root.navigation.pageTools].title
            iconName: root.navigation.pages[root.navigation.pageTools].icon
            selected: root.currentIndex === root.navigation.pageTools
            compact: root.collapsed
            onClicked: root.navigate(root.navigation.pageTools)
        }
        AppListRow {
            height: root.navRowHeight
            label: root.navigation.pages[root.navigation.pageSettings].title
            iconName: root.navigation.pages[root.navigation.pageSettings].icon
            selected: root.currentIndex === root.navigation.pageSettings
            compact: root.collapsed
            onClicked: root.navigate(root.navigation.pageSettings)
        }
        AppListRow {
            height: root.navRowHeight
            iconName: root.darkMode ? "dark" : "light"
            label: Theme.black ? qsTr("Black mode") : root.darkMode ? qsTr("Dark mode") : qsTr("Light mode")
            compact: root.collapsed
            onClicked: root.toggleTheme()
        }
    }
}
