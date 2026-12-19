pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "controls"

// Global structure templates: record list plus voxel preview of the current one.
Item {
    id: page
    property var section
    property var sessionSettings: App.runtimeSettings
    property string itemFilter: ""
    property bool itemFilterRegex: false
    readonly property var records: section ? section.records : null
    readonly property bool compact: Theme.compact

    function openSelection() {
        if (!page.section)
            return
        recordFilter.flushFilter()
        selectionDialog.openFor(page.section, recordFilter.dialogItems())
    }

    RecordListFilterModel {
        id: recordFilter
        sourceModel: page.records
        currentSourceIndex: page.section ? page.section.currentIndex : -1
        filterText: page.itemFilter
        filterRegex: page.itemFilterRegex
    }

    RecordSelectionDialog {
        id: selectionDialog
        title: qsTr("Select structures")
        singleExportSuffix: "mcstructure"
        singleExportFilters: FileDialogSupport.mcstructureFilters
    }

    StructureDocumentActions {
        id: structureActions
        section: page.section
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.gapMedium
        spacing: Theme.gapMedium

        RecordToolbar {
            Layout.fillWidth: true
            available: !!page.section
            recordCount: page.section ? page.section.count : 0
            currentIndex: page.section ? page.section.currentIndex : -1
            compact: page.compact
            allowImport: true
            allowReplace: false
            allowExport: false
            allowExportCurrent: true
            allowSave: false
            allowClose: false
            allowAdd: false
            allowClear: false
            allowDelete: true
            showSearch: true
            regexSearch: page.itemFilterRegex
            searchText: page.itemFilter
            onRegexSearchToggleRequested: page.itemFilterRegex = !page.itemFilterRegex
            onSearchTextEdited: function (text) {
                page.itemFilter = text
            }
            onImportRequested: structureActions.openImport()
            onReplaceRequested: structureActions.openReplace()
            onExportCurrentRequested: structureActions.openExport()
            onDeleteRequested: structureActions.openDelete()
        }

        SplitView {
            id: panes
            readonly property bool sideBySide: width >= Theme.ui(220) + Theme.ui(320) + Theme.gapSmall && width
                                               >= height * 1.1
            Layout.fillWidth: true
            Layout.fillHeight: true
            orientation: panes.sideBySide ? Qt.Horizontal : Qt.Vertical
            handle: AppSplitHandle {
                orientation: panes.orientation
            }

            RecordListView {
                SplitView.fillWidth: !panes.sideBySide
                SplitView.fillHeight: panes.sideBySide
                SplitView.minimumWidth: panes.sideBySide ? Theme.ui(180) : 0
                SplitView.minimumHeight: panes.sideBySide ? 0 : Math.min(Theme.ui(150), panes.height * 0.4)
                SplitView.preferredWidth: panes.sideBySide ? Math.max(Theme.ui(220), panes.width * 0.34) : -1
                SplitView.preferredHeight: panes.sideBySide ? -1 : panes.height * 0.42
                model: recordFilter
                recordCount: page.section ? page.section.count : 0
                currentIndex: page.section ? page.section.currentIndex : -1
                title: qsTr("Structures")
                showTools: true
                onRecordActivated: sourceIndex => {
                    if (page.section)
                        page.section.selectItem(sourceIndex)
                }
                onToolsRequested: page.openSelection()
            }

            VoxelView {
                sessionSettings: page.sessionSettings
                SplitView.fillWidth: true
                SplitView.fillHeight: true
                SplitView.minimumWidth: panes.sideBySide ? Theme.ui(240) : 0
                SplitView.minimumHeight: panes.sideBySide ? 0 : Math.min(Theme.ui(180), panes.height * 0.5)
                controller: page.section ? page.section.structurePreview : null
            }
        }
    }
}
