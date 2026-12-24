pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import "controls"

Item {
    id: root
    property var session
    property string contextLabel
    property int selectedRow: -1
    property bool searchPage: false
    property int searchMode: 0
    property bool byteInput: false
    property int selectedSearchRow: -1
    property bool treeSortBySize: false
    property bool searchSortBySize: false

    function runSearch() {
        if (root.session)
            root.session.searchKeys(searchField.text, root.searchMode === 0, root.byteInput)
    }

    /// Remembers the key under `row` and opens the key menu at (x, y) in `item`.
    function openKeyMenu(item, x, y, row, searchResult) {
        if (!root.session || !root.session.captureContext(row, searchResult))
            return
        root.contextLabel = item.rowLabel
        const point = item.mapToItem(root, x, y)
        keyContextMenu.popup(point.x, point.y)
    }

    /// One key row shared by the tree and the search results.
    component KeyRow: Rectangle {
        id: keyRow
        property string rowLabel
        property string rowSize
        property int rowDepth: 0
        /// Tree rows indent by depth and reserve a column for the arrow.
        property bool treeRow: false
        property bool branch: false
        property bool open: false
        property bool selected: false
        signal activated
        signal menuRequested(real x, real y)

        readonly property real arrowX: Theme.gapSmall + keyRow.rowDepth * Theme.ui(14)
        readonly property real textX: keyRow.treeRow ? keyRow.arrowX + Theme.ui(18) : Theme.gapSmall

        height: Theme.treeRowHeight
        radius: Theme.radiusSmall
        color: keyRow.selected ? Theme.accentSoft : (keyMouse.containsMouse ? Theme.surfaceAlt : "transparent")

        Text {
            x: keyRow.arrowX
            width: Theme.ui(16)
            height: parent.height
            visible: keyRow.treeRow && keyRow.branch
            text: keyRow.open ? "▾" : "▸"
            color: Theme.muted
            font.pixelSize: Theme.fontMedium
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        Text {
            x: keyRow.textX
            width: Math.max(0, parent.width - keyRow.textX - sizeLabel.width - Theme.gapSmall * 2)
            height: parent.height
            text: keyRow.rowLabel
            color: Theme.text
            font.family: "JetBrains Mono"
            font.pixelSize: Theme.fontMedium
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
        Text {
            id: sizeLabel
            anchors.right: parent.right
            anchors.rightMargin: Theme.gapSmall
            anchors.verticalCenter: parent.verticalCenter
            text: keyRow.rowSize
            color: Theme.muted
            font.family: "JetBrains Mono"
            font.pixelSize: Theme.fontSmall
        }
        MouseArea {
            id: keyMouse
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: mouse => {
                if (mouse.button === Qt.RightButton)
                    keyRow.menuRequested(mouse.x, mouse.y)
                else
                    keyRow.activated()
            }
            onPressAndHold: mouse => keyRow.menuRequested(mouse.x, mouse.y)
        }
    }

    AppMenu {
        id: keyContextMenu
        AppMenuItem {
            text: qsTr("Copy readable key")
            onTriggered: if (root.session)
            root.session.copyContextKey(false)
        }
        AppMenuItem {
            text: qsTr("Copy binary key")
            onTriggered: if (root.session)
            root.session.copyContextKey(true)
        }
        AppMenuSeparator {}
        AppMenuItem {
            text: qsTr("Export value…")
            enabled: !!root.session && !root.session.exporting
            onTriggered: {
                const fileName = FileDialogSupport.sanitizedFileName(root.contextLabel, "value")
                exportValueDialog.selectedFile = FileDialogSupport.selectedUrlWithSuffix(exportValueDialog, fileName,
                                                                                         "bin")
                exportValueDialog.open()
            }
        }
    }

    FileUrlDialog {
        id: exportValueDialog
        title: qsTr("Export value")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "bin"
        nameFilters: FileDialogSupport.binaryFilters
        onAccepted: if (root.session)
        root.session.exportContextValue(selectedUrl)
    }

    Connections {
        target: root.session
        function onSearchStateChanged() {
            root.selectedSearchRow = -1
        }
        function onValueExported(path, error) {
            if (error.length > 0)
                App.notifications.error(qsTr("Export failed"), path, error)
            else
                App.notifications.info(qsTr("Export successful"))
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.background
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.gapMedium
        spacing: Theme.gapMedium

        RowLayout {
            Layout.fillWidth: true

            Text {
                Layout.fillWidth: true
                text: qsTr("LevelDB keys")
                color: Theme.text
                font.pixelSize: Theme.fontLarge
                elide: Text.ElideRight
            }
            Text {
                text: root.session ? root.session.totalKeys : 0
                color: Theme.muted
                font.pixelSize: Theme.fontMedium
            }
        }

        SplitView {
            id: editor
            readonly property bool sideBySide: width >= Theme.ui(420) + Theme.ui(320) + Theme.gapSmall && width
                                               >= height * 1.1
            Layout.fillWidth: true
            Layout.fillHeight: true
            orientation: editor.sideBySide ? Qt.Horizontal : Qt.Vertical
            handle: AppSplitHandle {
                orientation: editor.orientation
            }

            AppCard {
                SplitView.fillWidth: !editor.sideBySide
                SplitView.fillHeight: editor.sideBySide
                SplitView.minimumWidth: editor.sideBySide ? Theme.ui(180) : 0
                SplitView.minimumHeight: editor.sideBySide ? 0 : Math.min(Theme.ui(150), editor.height * 0.4)
                SplitView.preferredWidth: editor.sideBySide ? Math.max(Theme.ui(220), editor.width * 0.34) : -1
                SplitView.preferredHeight: editor.sideBySide ? -1 : editor.height * 0.42
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.gapSmall
                    spacing: Theme.gapSmall

                    AppSegmentedControl {
                        Layout.fillWidth: true
                        options: [qsTr("Tree"), qsTr("Search")]
                        currentIndex: root.searchPage ? 1 : 0
                        onActivated: index => root.searchPage = index === 1
                    }

                    StackLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: root.searchPage ? 1 : 0

                        Item {
                            AppSegmentedControl {
                                id: treeSortControl
                                anchors.top: parent.top
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.margins: Theme.gapSmall
                                options: [qsTr("Name"), qsTr("Size")]
                                currentIndex: root.treeSortBySize ? 1 : 0
                                onActivated: index => {
                                    root.selectedRow = -1
                                    root.treeSortBySize = index === 1
                                    if (root.session)
                                        root.session.setTreeSortBySize(root.treeSortBySize)
                                }
                            }
                            ListView {
                                id: treeList
                                anchors.top: treeSortControl.bottom
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.margins: Theme.gapSmall
                                clip: true
                                model: root.session ? root.session.model : null
                                boundsBehavior: Flickable.StopAtBounds
                                ScrollBar.vertical: AppEdgeScrollBar {
                                    view: treeList
                                }

                                delegate: KeyRow {
                                    id: row
                                    required property int index
                                    required property string key
                                    required property int depth
                                    required property bool hasChildren
                                    required property bool expanded
                                    required property bool copyable
                                    required property bool loadMore
                                    required property string sizeText

                                    width: ListView.view.width
                                    rowLabel: row.key
                                    rowSize: row.loadMore ? "" : row.sizeText
                                    rowDepth: row.depth
                                    treeRow: true
                                    branch: row.hasChildren
                                    open: row.expanded
                                    selected: row.index === root.selectedRow
                                    onActivated: {
                                        if (!root.session)
                                        return
                                        if (row.hasChildren || row.loadMore) {
                                            root.selectedRow = -1
                                            root.session.toggleKey(row.index)
                                        } else if (row.copyable) {
                                            root.selectedRow = row.index
                                            root.session.selectKey(row.index)
                                        }
                                    }
                                    onMenuRequested: (x, y) => {
                                        if (row.copyable)
                                            root.openKeyMenu(row, x, y, row.index, false)
                                    }
                                }
                            }

                            Text {
                                anchors.centerIn: parent
                                visible: !root.session || (!root.session.loading && root.session.keyCount === 0
                                                           && root.session.errorMessage.length === 0)
                                text: qsTr("No keys")
                                color: Theme.muted
                                font.pixelSize: Theme.fontMedium
                            }
                        }

                        Item {
                            ColumnLayout {
                                anchors.fill: parent
                                spacing: Theme.gapSmall

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.gapSmall

                                    AppSegmentedControl {
                                        Layout.fillWidth: true
                                        options: [qsTr("Prefix"), qsTr("Exact")]
                                        currentIndex: root.searchMode
                                        onActivated: index => root.searchMode = index
                                    }
                                    AppSegmentedControl {
                                        Layout.fillWidth: true
                                        options: [qsTr("String"), qsTr("Byte string")]
                                        currentIndex: root.byteInput ? 1 : 0
                                        onActivated: index => root.byteInput = index === 1
                                    }
                                }
                                AppSegmentedControl {
                                    Layout.fillWidth: true
                                    options: [qsTr("Name"), qsTr("Size")]
                                    currentIndex: root.searchSortBySize ? 1 : 0
                                    onActivated: index => {
                                        root.selectedSearchRow = -1
                                        root.searchSortBySize = index === 1
                                        if (root.session)
                                            root.session.setSearchSortBySize(root.searchSortBySize)
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.gapSmall

                                    AppTextField {
                                        id: searchField
                                        Layout.fillWidth: true
                                        placeholderText: root.byteInput ? qsTr("For example: 2B 3A") : qsTr(
                                                                              "Search key")
                                        onAccepted: root.runSearch()
                                    }
                                    AppIconButton {
                                        iconName: "close"
                                        label: qsTr("Clear search")
                                        onClicked: {
                                            searchField.text = ""
                                            root.selectedSearchRow = -1
                                            if (root.session)
                                            root.session.clearSearch()
                                        }
                                    }
                                    AppIconButton {
                                        iconName: "filter"
                                        label: qsTr("Search")
                                        onClicked: root.runSearch()
                                    }
                                }
                                Text {
                                    Layout.fillWidth: true
                                    visible: root.session && root.session.searchError.length > 0
                                    text: root.session ? root.session.searchError : ""
                                    color: Theme.danger
                                    font.pixelSize: Theme.fontSmall
                                    wrapMode: Text.Wrap
                                }
                                Text {
                                    Layout.fillWidth: true
                                    visible: root.session && root.session.searchTruncated
                                    text: qsTr("Showing the first %1 results").arg(root.session
                                                                                   ? root.session.searchResultCount : 0)
                                    color: Theme.muted
                                    font.pixelSize: Theme.fontSmall
                                    wrapMode: Text.Wrap
                                }
                                Item {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true

                                    ListView {
                                        anchors.fill: parent
                                        clip: true
                                        model: root.session ? root.session.searchModel : null
                                        boundsBehavior: Flickable.StopAtBounds
                                        ScrollBar.vertical: AppScrollBar {}

                                        delegate: KeyRow {
                                            id: searchResultRow
                                            required property int index
                                            required property string label
                                            required property string sizeText

                                            width: ListView.view.width
                                            rowLabel: searchResultRow.label
                                            rowSize: searchResultRow.sizeText
                                            selected: searchResultRow.index === root.selectedSearchRow
                                            onActivated: {
                                                root.selectedSearchRow = searchResultRow.index
                                                if (root.session)
                                                root.session.selectSearchResult(searchResultRow.index)
                                            }
                                            onMenuRequested: (x, y) => root.openKeyMenu(searchResultRow, x, y,
                                                                                        searchResultRow.index, true)
                                        }
                                    }
                                    BusyIndicator {
                                        anchors.centerIn: parent
                                        running: root.session && root.session.searching
                                        visible: running
                                    }
                                    Text {
                                        anchors.centerIn: parent
                                        visible: root.session && !root.session.searching
                                                 && root.session.searchResultCount === 0
                                                 && root.session.searchError.length === 0 && searchField.text.length > 0
                                        text: qsTr("No matching keys")
                                        color: Theme.muted
                                        font.pixelSize: Theme.fontMedium
                                    }
                                }
                            }
                        }
                    }
                }
            }

            AppCard {
                SplitView.fillWidth: true
                SplitView.fillHeight: true
                SplitView.minimumWidth: editor.sideBySide ? Theme.ui(240) : 0
                SplitView.minimumHeight: editor.sideBySide ? 0 : Math.min(Theme.ui(180), editor.height * 0.5)
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.gapSmall
                    spacing: Theme.gapSmall

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        NbtEditorSurface {
                            anchors.fill: parent
                            visible: root.session && root.session.selectedNbtAvailable
                            document: root.session ? root.session.nbtDocument : null
                            compact: true
                            embedded: true
                            readOnly: true
                            itemListTitle: qsTr("Records")
                            showItemList: root.session && root.session.nbtDocument
                                          && root.session.nbtDocument.rootCount > 1
                        }
                        ListView {
                            property int preferredBytesPerRow: width >= Theme.ui(380) ? 16 : 8
                            anchors.fill: parent
                            visible: root.session && root.session.selectedBinaryAvailable
                            clip: true
                            model: root.session ? root.session.hexModel : null
                            boundsBehavior: Flickable.StopAtBounds
                            ScrollBar.vertical: AppScrollBar {}
                            onWidthChanged: if (root.session)
                            root.session.setHexBytesPerRow(preferredBytesPerRow)
                            Component.onCompleted: if (root.session)
                            root.session.setHexBytesPerRow(preferredBytesPerRow)

                            delegate: Row {
                                id: hexRow
                                required property int index
                                required property string offset
                                required property string hex

                                width: ListView.view.width
                                height: Theme.treeRowHeight
                                spacing: Theme.gapMedium

                                Text {
                                    width: Theme.ui(72)
                                    height: parent.height
                                    text: hexRow.offset
                                    color: Theme.muted
                                    font.family: "JetBrains Mono"
                                    font.pixelSize: Theme.fontSmall
                                    verticalAlignment: Text.AlignVCenter
                                }
                                Text {
                                    width: Math.max(0, hexRow.width - hexRow.spacing - Theme.ui(72))
                                    height: parent.height
                                    text: hexRow.hex
                                    color: Theme.text
                                    font.family: "JetBrains Mono"
                                    font.pixelSize: Theme.fontMedium
                                    verticalAlignment: Text.AlignVCenter
                                    elide: Text.ElideRight
                                }
                            }
                        }
                        Text {
                            anchors.centerIn: parent
                            width: Math.max(0, parent.width - Theme.gapLarge * 2)
                            visible: root.session && root.session.selectedValueError.length > 0
                            text: root.session ? root.session.selectedValueError : ""
                            color: Theme.danger
                            font.pixelSize: Theme.fontMedium
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                        }
                        Text {
                            anchors.centerIn: parent
                            width: Math.max(0, parent.width - Theme.gapLarge * 2)
                            visible: !root.session || (!root.session.selectedNbtAvailable &&
                                                       !root.session.selectedBinaryAvailable
                                                       && root.session.selectedValueError.length === 0)
                            text: qsTr("Select a key")
                            color: Theme.muted
                            font.pixelSize: Theme.fontMedium
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }
    }

    AppBusyOverlay {
        anchors.fill: parent
        active: !!root.session && root.session.loading
        text: qsTr("Scanning database keys…")
        detail: root.session ? qsTr("%1 keys scanned").arg(root.session.scannedKeys) : ""
    }

    Text {
        anchors.centerIn: parent
        width: parent.width - Theme.gapSection * 2
        visible: !!root.session && !root.session.loading && root.session.errorMessage.length > 0
        text: root.session ? root.session.errorMessage : ""
        color: Theme.danger
        font.pixelSize: Theme.fontMedium
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
    }
}
