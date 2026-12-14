import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "controls"

Item {
    id: page

    readonly property alias childPages: pageGroup

    function openTutorial() {
        const configured = App.settings.language
        const language = !configured || configured === "system" ? Qt.locale().name : configured
        const url = language.toLowerCase().startsWith("zh") ? "https://bedrock-dev.github.io/bm/guide/" :
                                                              "https://bedrock-dev.github.io/en/bm/guide/"
        Qt.openUrlExternally(url)
    }

    onVisibleChanged: if (!visible)
                          pageGroup.reset("root")

    Flickable {
        anchors.fill: parent
        visible: pageGroup.isRoot
        contentHeight: column.height + Theme.gapSection
        clip: true
        ScrollBar.vertical: AppScrollBar {}
        Column {
            id: column
            x: Theme.pageMargin
            y: Theme.gapMedium
            width: parent.width - Theme.pageMargin * 2
            spacing: Theme.gapMedium
            AppListRow {
                visible: Qt.platform.os === "android"
                cardStyle: true
                label: qsTr("Permissions")
                detail: qsTr("Manage storage access and privileged services")
                iconName: "settings"
                onClicked: pageGroup.push("permissions")
            }
            AppListRow {
                cardStyle: true
                label: qsTr("World scan folders")
                detail: qsTr("Manage the folders scanned for worlds")
                iconName: "locate"
                onClicked: pageGroup.push("world-folders")
            }
            AppListRow {
                visible: !Theme.touch
                cardStyle: true
                label: qsTr("Keyboard shortcuts")
                detail: qsTr("View shortcuts for the application, map and 3D view")
                iconName: "shortcuts"
                onClicked: pageGroup.push("shortcuts")
            }
            AppListRow {
                cardStyle: true
                label: qsTr("Tutorial")
                detail: qsTr("Open the online BedrockMap guide (continuously updated)")
                iconName: "open"
                onClicked: page.openTutorial()
            }
            AppListRow {
                cardStyle: true
                label: qsTr("Show logs")
                detail: qsTr("Inspect application events and diagnostics")
                iconName: "log"
                onClicked: pageGroup.push("logs")
            }
            AppListRow {
                visible: Qt.platform.os !== "android" && Qt.platform.os !== "wasm"
                cardStyle: true
                label: qsTr("Open user data directory")
                detail: qsTr("Open the application configuration and data directory")
                iconName: "settings"
                onClicked: App.openUserDataDirectory()
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        visible: pageGroup.isChildOpen
        spacing: 0

        AppTitleBar {
            visible: !Theme.showTopbar
            embedded: true
            title: pageGroup.currentTitle
            backVisible: true
            showBottomBorder: false
            leftInset: Theme.pageMargin
            rightInset: Theme.pageMargin
            Layout.fillWidth: true
            Layout.topMargin: Theme.gapMedium
            onBackRequested: pageGroup.pop()
        }
        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: pageGroup.currentComponent
        }
    }

    Component {
        id: permissionsComponent
        PermissionsPage {}
    }
    Component {
        id: worldFoldersComponent
        WorldFoldersPage {}
    }
    Component {
        id: shortcutsComponent
        ShortcutsPage {}
    }
    Component {
        id: logsComponent
        LogPage {}
    }
    PageGroup {
        id: pageGroup
        rootRoute: "root"
        definitions: [
            {
                route: "root",
                title: qsTr("Tools")
            },
            {
                route: "permissions",
                title: qsTr("Permissions"),
                component: permissionsComponent
            },
            {
                route: "world-folders",
                title: qsTr("World scan folders"),
                component: worldFoldersComponent
            },
            {
                route: "shortcuts",
                title: qsTr("Keyboard shortcuts"),
                component: shortcutsComponent
            },
            {
                route: "logs",
                title: qsTr("Logs"),
                component: logsComponent
            }
        ]
    }
}
