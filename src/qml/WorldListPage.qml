pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtCore
import QtQuick.Controls
import QtQuick
import QtQuick.Dialogs
import "controls"

Item {
    id: page
    signal openWorld(string path, string title)
    signal addRequested
    signal newNbtRequested
    property bool tableMode: false
    property bool pageActive: true
    readonly property bool listOnly: !Theme.showWorldCards
    readonly property bool effectiveTableMode: listOnly || tableMode
    readonly property var worldSortKeys: ["size", "name", "modified"]
    readonly property int worldSortIndex: App.worlds ? Math.max(0, worldSortKeys.indexOf(App.worlds.worldSort)) : 2
    property var recentWorlds: App.worlds ? App.worlds.recentWorlds : []
    property var allWorlds: App.worlds ? App.worlds.allWorlds : []
    property bool refreshFeedbackActive: false
    readonly property bool worldRefreshBusy: refreshFeedbackActive || (App.worlds ? App.worlds.loading : false)
    readonly property int recentWorldCount: App.worlds ? App.worlds.recentWorldCount : 0
    readonly property real worldCardDetailsHeight: Math.ceil(Theme.fontLarge * 1.35) + Math.ceil(Theme.fontSmall
                                                                                                 * 1.35) * 2
                                                   + Theme.gapTiny * 2
    readonly property var sourceOptions: App.worlds ? App.worlds.sourceOptions : []
    readonly property var sourceLabels: {
        const labels = [qsTr("All")]
        for (let i = 0; i < sourceOptions.length; ++i)
        labels.push(qsTranslate("WorldSource", sourceOptions[i]))
        return labels
    }

    onPageActiveChanged: {
        if (!pageActive && worldListLoader.item && worldListLoader.item.cancelFlick)
        worldListLoader.item.cancelFlick()
    }

    function refreshWorlds() {
        if (!App.worlds || worldRefreshBusy)
            return
        refreshFeedbackActive = true
        refreshFeedbackTimer.restart()
        App.worlds.refresh()
    }

    function worldCardCellHeight(cellWidth) {
        const coverWidth = Math.max(0, cellWidth - (Theme.gapSmall + Theme.gapMedium) * 2)
        return Math.round(coverWidth / Theme.worldCardCoverAspectRatio + worldCardDetailsHeight + Theme.gapSmall * 3
                          + Theme.gapMedium * 2)
    }

    Timer {
        id: refreshFeedbackTimer
        interval: 600
        onTriggered: page.refreshFeedbackActive = false
    }

    function confirmWorldDeletion(path, title) {
        deleteWorldDialog.worldPath = path
        deleteWorldDialog.worldTitle = title
        deleteWorldDialog.open()
    }

    function openFile() {
        openFileDialog.open()
    }

    function chooseWorldExport(path, title) {
        exportWorldDialog.worldPath = path
        const fileName = FileDialogSupport.sanitizedFileName(title, "world")
        exportWorldDialog.selectedFile = FileDialogSupport.selectedUrlWithSuffix(exportWorldDialog, fileName, "mcworld")
        exportWorldDialog.open()
    }

    function chooseWorldFolderExport(path, title) {
        exportFolderDialog.worldPath = path
        exportFolderDialog.worldTitle = title
        exportFolderDialog.open()
    }

    FileUrlDialog {
        id: exportWorldDialog
        property string worldPath
        title: qsTr("Export as mcworld")
        fileMode: FileDialog.SaveFile
        currentFolder: StandardPaths.writableLocation(StandardPaths.DocumentsLocation)
        defaultSuffix: "mcworld"
        nameFilters: FileDialogSupport.mcworldFilters
        onAccepted: {
            const path = worldPath
            worldPath = ""
            App.exportWorld(path, selectedUrl)
        }
        onRejected: worldPath = ""
    }

    FolderUrlDialog {
        id: exportFolderDialog
        property string worldPath
        property string worldTitle
        title: qsTr("Choose export folder")
        currentFolder: StandardPaths.writableLocation(StandardPaths.DocumentsLocation)
        onAccepted: {
            const path = worldPath
            const title = worldTitle
            const destination = selectedUrl
            worldPath = ""
            worldTitle = ""
            if (destination.toString().length === 0)
            return
            const folderState = App.exportFolderState(destination)
            if (folderState === "empty") {
                App.exportWorldFolder(path, destination)
                return
            }
            if (folderState === "unavailable") {
                App.notifications.error(qsTr("Could not inspect the selected folder."), destination.toString())
                return
            }
            exportFolderConfirm.worldPath = path
            exportFolderConfirm.worldTitle = title
            exportFolderConfirm.destination = destination
            exportFolderConfirm.open()
        }
        onRejected: {
            worldPath = ""
            worldTitle = ""
        }
    }

    ConfirmDialog {
        id: exportFolderConfirm
        property string worldPath
        property string worldTitle
        property url destination
        title: qsTr("Export to a non-empty folder?")
        message: qsTr(
                     'Export "%1" into the selected folder? The folder is not empty. Existing files with matching names will be replaced; other files will remain.\n\n%2\n\nContinue?').arg(
                     worldTitle).arg(destination.toString())
        confirmText: qsTr("Export")
        danger: true
        onConfirmed: {
            const path = worldPath
            const target = destination
            worldPath = ""
            worldTitle = ""
            destination = ""
            App.exportWorldFolder(path, target)
        }
        onCancelled: {
            worldPath = ""
            worldTitle = ""
            destination = ""
        }
    }

    ConfirmDialog {
        id: deleteWorldDialog
        property string worldPath
        property string worldTitle
        title: qsTr("Delete world")
        message: qsTr('Permanently delete "%1" from app storage? This cannot be undone.').arg(worldTitle) + "\n\n"
                 + worldPath
        confirmText: qsTr("Delete")
        danger: true
        onConfirmed: {
            const path = worldPath
            worldPath = ""
            App.deleteWorld(path)
        }
        onCancelled: worldPath = ""
    }

    FileUrlDialog {
        id: openFileDialog
        title: qsTr("Open file")
        fileMode: FileDialog.OpenFile
        nameFilters: FileDialogSupport.minecraftFileFilters
        onAccepted: App.openFile(selectedUrl)
    }

    component SectionTitle: Row {
        property string title
        property int count
        spacing: Theme.gapSmall
        Text {
            id: titleText
            text: parent.title
            color: Theme.text
            font.pixelSize: Theme.fontLarge
        }
        Text {
            anchors.baseline: titleText.baseline
            text: parent.count
            color: Theme.muted
            font.pixelSize: Theme.fontMedium
        }
    }

    component WorldSectionHeader: Item {
        id: header
        property string title
        property int count
        property bool sourceFiltering: false
        property real bottomSpacing: 0
        readonly property real barHeight: Math.max(sectionTitle.height, sourceSelector.visible ? sourceSelector.height :
                                                                                                 0)
        width: parent ? parent.width : 0
        height: barHeight + bottomSpacing

        SectionTitle {
            id: sectionTitle
            anchors.left: parent.left
            y: (header.barHeight - height) / 2
            title: header.title
            count: header.count
        }
        AppSegmentedControl {
            id: sourceSelector
            visible: header.sourceFiltering
            anchors.right: parent.right
            y: (header.barHeight - height) / 2
            width: Math.max(0, Math.min(implicitWidth, parent.width - sectionTitle.width - Theme.gapMedium))
            fitLabels: true
            options: page.sourceLabels
            currentIndex: App.worlds ? Math.max(0, page.sourceOptions.indexOf(App.worlds.sourceFilter) + 1) : 0
            onActivated: index => {
                if (App.worlds)
                    App.worlds.sourceFilter = index === 0 ? "" : page.sourceOptions[index - 1]
            }
        }
    }

    component WelcomeHeader: Column {
        id: welcome
        signal addRequested
        signal openFileRequested
        signal newNbtRequested
        width: parent ? parent.width : 0
        spacing: Theme.gapMedium

        Text {
            text: qsTr("Getting Started")
            color: Theme.text
            font.pixelSize: Theme.compact ? Theme.fontLarge : Theme.fontExtraLarge
        }
        Grid {
            id: welcomeActions
            width: parent.width
            columnSpacing: Theme.gapMedium
            rowSpacing: Theme.gapMedium
            columns: width <= 0 ? 3 : (Theme.compact ? (width < Theme.ui(240) ? 1 : 3) : Math.max(1, Math.min(3, Math.floor(
                                                                                                                  (width + columnSpacing)
                                                                                                                  / (Theme.ui(
                                                                                                                         200) + columnSpacing)))))
            readonly property real actionWidth: Math.max(0, (width - columnSpacing * (columns - 1)) / columns)
            AppListRow {
                width: welcomeActions.actionWidth
                cardStyle: true
                stacked: Theme.compact
                iconName: "opened_world_list"
                label: qsTr("Open world folder")
                detail: Theme.compact ? "" : qsTr("Open a Bedrock world folder")
                onClicked: welcome.addRequested()
            }
            AppListRow {
                width: welcomeActions.actionWidth
                cardStyle: true
                stacked: Theme.compact
                iconName: "open"
                label: qsTr("Open file")
                detail: Theme.compact ? "" : qsTr("Open NBT, mcstructure, or mcworld files")
                onClicked: welcome.openFileRequested()
            }
            AppListRow {
                width: welcomeActions.actionWidth
                cardStyle: true
                stacked: Theme.compact
                iconName: "new_file"
                label: qsTr("New NBT document")
                detail: Theme.compact ? "" : qsTr("Create an empty NBT document")
                onClicked: welcome.newNbtRequested()
            }
        }

        Item {
            width: parent.width
            height: Math.max(worldsTitle.implicitHeight, worldsActions.height)
            Text {
                id: worldsTitle
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Worlds")
                color: Theme.text
                font.pixelSize: Theme.compact ? Theme.fontLarge : Theme.fontExtraLarge
            }
            Row {
                id: worldsActions
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.gapSmall
                AppSegmentedControl {
                    fitLabels: true
                    options: [qsTr("Size"), qsTr("Name"), qsTr("Modified")]
                    currentIndex: page.worldSortIndex
                    onActivated: index => {
                        if (App.worlds)
                            App.worlds.worldSort = page.worldSortKeys[index]
                    }
                }
                AppSegmentedControl {
                    id: viewMode
                    visible: Theme.showWorldCards
                    fitLabels: true
                    options: [qsTr("Cards"), qsTr("List")]
                    currentIndex: page.effectiveTableMode ? 1 : 0
                    onActivated: index => page.tableMode = index === 1
                }
                AppIconButton {
                    id: refreshButton
                    iconName: "refresh"
                    label: qsTr("Refresh worlds")
                    buttonSize: Theme.iconButtonSmallSize
                    busy: page.worldRefreshBusy
                    selected: page.worldRefreshBusy
                    enabled: !page.worldRefreshBusy
                    onClicked: page.refreshWorlds()
                }
            }
        }
    }

    component EmptyWorldsState: Rectangle {
        id: empty
        signal addRequested
        width: parent ? parent.width : 0
        height: 62
        radius: Theme.radiusLarge
        color: emptyMouse.pressed ? Theme.surfaceAlt : Theme.surface
        border.width: Theme.borderWidth
        border.color: Theme.border
        Row {
            anchors.fill: parent
            anchors.margins: Theme.gapMedium
            spacing: Theme.gapMedium
            Rectangle {
                width: 42
                height: 42
                anchors.verticalCenter: parent.verticalCenter
                radius: Theme.radiusMedium
                color: Theme.accentSoft
                AppIcon {
                    anchors.centerIn: parent
                    width: 20
                    height: 20
                    name: "opened_world_list"
                    iconSize: width
                    iconColor: Theme.accent
                }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.gapTiny
                Text {
                    text: qsTr("No worlds yet")
                    color: Theme.text
                    font.pixelSize: Theme.fontMedium
                }
                Text {
                    text: qsTr("Open a Bedrock world folder to add one")
                    color: Theme.muted
                    font.pixelSize: Theme.fontSmall
                }
            }
        }
        MouseArea {
            id: emptyMouse
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: empty.addRequested()
        }
    }

    component WorldDelegate: WorldCardDelegate {
        onOpenRequested: (worldPath, worldTitle) => page.openWorld(worldPath, worldTitle)
        onDeleteRequested: (worldPath, worldTitle) => page.confirmWorldDeletion(worldPath, worldTitle)
        onExportRequested: (worldPath, worldTitle) => page.chooseWorldExport(worldPath, worldTitle)
        onExportFolderRequested: (worldPath, worldTitle) => page.chooseWorldFolderExport(worldPath, worldTitle)
        onExportAndOpenRequested: (worldPath, worldTitle) => App.exportAndOpenWorld(worldPath, worldTitle)
        onDataManagerRequested: (worldPath, worldTitle) => App.openDataManager(worldPath, worldTitle)
    }

    component WorldSection: Column {
        id: section
        property string title
        property var worlds
        property bool sourceFiltering: false
        readonly property int count: page.effectiveTableMode ? listView.count : gridView.count
        width: parent.width
        spacing: Theme.gapMedium

        WorldSectionHeader {
            title: section.title
            count: section.count
            sourceFiltering: section.sourceFiltering
        }

        GridView {
            id: gridView
            visible: !page.effectiveTableMode
            x: -Theme.gapSmall
            width: parent.width + Theme.gapSmall * 2
            height: count > 0 ? contentHeight : 42
            interactive: false
            cellWidth: Math.max(1, width / Math.max(1, Math.floor(width / Math.round(220 * Theme.metricScale))))
            cellHeight: page.worldCardCellHeight(cellWidth)
            model: !page.effectiveTableMode ? section.worlds : null
            delegate: WorldDelegate {
                width: GridView.view.cellWidth
                height: GridView.view.cellHeight
                gridMode: true
            }
        }

        ListView {
            id: listView
            visible: page.effectiveTableMode
            width: parent.width
            height: count > 0 ? contentHeight : 42
            interactive: false
            spacing: Theme.gapMedium
            model: page.effectiveTableMode ? section.worlds : null
            delegate: WorldDelegate {
                width: ListView.view.width
                height: Math.round((Theme.compact ? 68 : 78) * Theme.metricScale)
                gridMode: false
            }
            Text {
                visible: listView.count === 0
                anchors.centerIn: parent
                text: qsTr("No worlds")
                color: Theme.muted
                font.pixelSize: Theme.fontMedium
            }
        }
    }

    Loader {
        id: worldListLoader
        anchors.fill: parent
        sourceComponent: page.effectiveTableMode ? tableWorldsView : cardWorldsView
    }

    MouseArea {
        anchors.fill: worldListLoader
        acceptedButtons: Qt.NoButton
        scrollGestureEnabled: false
        onWheel: function (wheel) {
            const view = worldListLoader.item as Flickable
            wheel.accepted = false
            if (!view || !view.interactive || wheel.pixelDelta.y || !wheel.angleDelta.y)
                return
            const top = view.originY
            const bottom = top + Math.max(0, view.contentHeight - view.height)
            const step = Math.min(Theme.ui(72), view.height / 2)
            const next = Math.max(top, Math.min(bottom, view.contentY - wheel.angleDelta.y * step / 120))
            if (next !== view.contentY) {
                view.cancelFlick()
                view.contentY = next
                wheel.accepted = true
            }
        }
    }

    Component {
        id: cardWorldsView
        GridView {
            id: cardWorldsGrid
            ScrollBar.vertical: AppEdgeScrollBar {
                view: cardWorldsGrid
            }
            property real lastOriginY: originY
            anchors.fill: parent
            anchors.leftMargin: Theme.pageMargin - Theme.gapSmall
            anchors.rightMargin: Theme.pageMargin - Theme.gapSmall
            anchors.topMargin: Theme.gapMedium
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            interactive: page.pageActive && contentHeight > height
            model: page.allWorlds
            cellWidth: Math.max(1, width / Math.max(1, Math.floor(width / Math.round(220 * Theme.metricScale))))
            cellHeight: page.worldCardCellHeight(cellWidth)
            onOriginYChanged: {
                const wasAtTop = Math.abs(contentY - lastOriginY) <= 1 && !dragging && !flicking
                lastOriginY = originY
                if (wasAtTop) {
                    positionViewAtBeginning()
                    contentY = originY
                }
            }
            Component.onCompleted: {
                positionViewAtBeginning()
                contentY = originY
                lastOriginY = originY
            }

            header: Item {
                width: cardWorldsGrid.width
                height: cardHeaderCol.height

                Column {
                    id: cardHeaderCol
                    x: Theme.gapSmall
                    width: Math.max(0, parent.width - Theme.gapSmall * 2)
                    spacing: Theme.gapLarge

                    WelcomeHeader {
                        width: parent.width
                        onAddRequested: page.addRequested()
                        onOpenFileRequested: page.openFile()
                        onNewNbtRequested: page.newNbtRequested()
                    }

                    WorldSection {
                        visible: count > 0
                        title: qsTr("Recent worlds")
                        worlds: page.recentWorlds
                    }

                    WorldSectionHeader {
                        visible: page.sourceOptions.length > 0
                        title: qsTr("All worlds")
                        count: cardWorldsGrid.count
                        sourceFiltering: true
                        bottomSpacing: Theme.gapSmall
                    }
                }
            }

            delegate: WorldDelegate {
                width: cardWorldsGrid.cellWidth
                height: cardWorldsGrid.cellHeight
                gridMode: true
            }

            footer: Item {
                width: cardWorldsGrid.width
                height: visible ? 62 : Theme.gapSection
                visible: page.sourceOptions.length === 0 && page.recentWorldCount === 0 && !(App.worlds
                                                                                             && App.worlds.loading)

                EmptyWorldsState {
                    x: Theme.gapSmall
                    width: Math.max(0, parent.width - Theme.gapSmall * 2)
                    onAddRequested: page.addRequested()
                }
            }
        }
    }

    Component {
        id: tableWorldsView
        ListView {
            id: tableWorldList
            ScrollBar.vertical: AppEdgeScrollBar {
                view: tableWorldList
            }
            property real lastOriginY: originY
            anchors.fill: parent
            anchors.leftMargin: Theme.pageMargin
            anchors.rightMargin: Theme.pageMargin
            anchors.topMargin: Theme.gapMedium
            clip: true
            spacing: Theme.gapMedium
            boundsBehavior: Flickable.StopAtBounds
            interactive: page.pageActive && contentHeight > height
            model: page.allWorlds
            onOriginYChanged: {
                const wasAtTop = Math.abs(contentY - lastOriginY) <= 1 && !dragging && !flicking
                lastOriginY = originY
                if (wasAtTop) {
                    positionViewAtBeginning()
                    contentY = originY
                }
            }
            Component.onCompleted: {
                positionViewAtBeginning()
                contentY = originY
                lastOriginY = originY
            }

            header: Column {
                width: tableWorldList.width
                spacing: Theme.gapLarge

                WelcomeHeader {
                    width: parent.width
                    onAddRequested: page.addRequested()
                    onOpenFileRequested: page.openFile()
                    onNewNbtRequested: page.newNbtRequested()
                }

                WorldSection {
                    visible: count > 0
                    title: qsTr("Recent worlds")
                    worlds: page.recentWorlds
                }

                WorldSectionHeader {
                    visible: page.sourceOptions.length > 0
                    title: qsTr("All worlds")
                    count: tableWorldList.count
                    sourceFiltering: true
                    bottomSpacing: Theme.gapMedium
                }
            }

            delegate: WorldDelegate {
                width: tableWorldList.width
                height: Math.round((Theme.compact ? 68 : 78) * Theme.metricScale)
                gridMode: false
            }

            footer: Item {
                width: tableWorldList.width
                height: visible ? 62 : Theme.gapSection
                visible: page.sourceOptions.length === 0 && page.recentWorldCount === 0 && !(App.worlds
                                                                                             && App.worlds.loading)

                EmptyWorldsState {
                    width: parent.width
                    onAddRequested: page.addRequested()
                }
            }
        }
    }
}
