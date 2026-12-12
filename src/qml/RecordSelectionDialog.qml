pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import "controls"

// Multi-select export/delete over a record list. `target` must provide
// exportItems(indices, url), removeItems(indices), lastError and, optionally,
// readOnly. `items` holds {text, value} entries where value is a source index.
AppDialog {
    id: root

    property var target: null
    property var items: []
    property var selectedValues: []
    property string singleExportSuffix: "nbt"
    property string multipleExportSuffix: "nbts"
    property var singleExportFilters: FileDialogSupport.nbtRecordFilters
    property var multipleExportFilters: FileDialogSupport.nbtRecordFilters
    readonly property int selectedCount: selectedValues.length

    preferredWidth: Theme.ui(460)

    function openFor(newTarget, newItems) {
        target = newTarget
        items = newItems || []
        selectedValues = []
        open()
    }
    function isSelected(value) {
        return selectedValues.indexOf(value) >= 0
    }
    function toggleValue(value) {
        const next = selectedValues.slice()
        const position = next.indexOf(value)
        if (position >= 0)
            next.splice(position, 1)
        else
            next.push(value)
        selectedValues = next
    }
    function selectAll() {
        selectedValues = items.map(item => item.value)
    }
    function invertSelection() {
        const current = selectedValues
        selectedValues = items.map(item => item.value).filter(value => current.indexOf(value) < 0)
    }
    function openExportDialog() {
        const multiple = root.selectedCount > 1
        const suffix = multiple ? root.multipleExportSuffix : root.singleExportSuffix
        const fileName = (multiple ? "records" : "record") + "." + suffix
        exportDialog.selectedFile = FileDialogSupport.selectedUrl(exportDialog, fileName)
        exportDialog.open()
    }

    component DialogButton: AppButton {
        compact: true
        Layout.minimumWidth: Theme.ui(60)
        Layout.preferredWidth: Math.max(Theme.ui(60), implicitWidth)
    }

    FileUrlDialog {
        id: exportDialog
        title: qsTr("Export selected records")
        fileMode: FileDialog.SaveFile
        defaultSuffix: root.selectedCount > 1 ? root.multipleExportSuffix : root.singleExportSuffix
        nameFilters: root.selectedCount > 1 ? root.multipleExportFilters : root.singleExportFilters
        onAccepted: {
            if (!root.target || !root.target.exportItems(root.selectedValues, selectedUrl)) {
                AppErrorReporter.report(qsTr("Export failed"), root.target)
                return
            }
            App.notifications.info(qsTr("Export successful"))
            root.close()
        }
    }
    ConfirmDialog {
        id: deleteDialog
        title: qsTr("Delete selected records")
        message: qsTr("Delete %1 selected records?").arg(root.selectedCount)
        confirmText: qsTr("Delete")
        danger: true
        onConfirmed: {
            if (!root.target || !root.target.removeItems(root.selectedValues)) {
                AppErrorReporter.report(qsTr("Delete failed"), root.target)
                return
            }
            root.close()
        }
    }

    contentItem: ColumnLayout {
        spacing: Theme.gapMedium

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gapSmall

            Text {
                Layout.fillWidth: true
                text: qsTr("%1 of %2 records selected").arg(root.selectedCount).arg(root.items.length)
                color: Theme.text
                font.pixelSize: Theme.fontMedium
                elide: Text.ElideRight
            }
            DialogButton {
                text: qsTr("Select all")
                enabled: root.items.length > 0
                onClicked: root.selectAll()
            }
            DialogButton {
                text: qsTr("Invert")
                enabled: root.items.length > 0
                onClicked: root.invertSelection()
            }
        }
        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.ui(320)
            clip: true
            model: root.items
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: AppScrollBar {}
            delegate: AppCheckBox {
                id: recordCheckBox
                required property int index
                required property var modelData
                width: ListView.view.width
                height: implicitHeight
                text: recordCheckBox.modelData.text
                wrapText: true
                onToggled: root.toggleValue(recordCheckBox.modelData.value)
                Binding {
                    target: recordCheckBox
                    property: "checked"
                    value: root.isSelected(recordCheckBox.modelData.value)
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gapSmall

            Item {
                Layout.fillWidth: true
            }
            DialogButton {
                text: qsTr("Cancel")
                onClicked: root.close()
            }
            DialogButton {
                text: qsTr("Export")
                primary: true
                enabled: root.selectedCount > 0 && !!root.target
                onClicked: root.openExportDialog()
            }
            DialogButton {
                text: qsTr("Delete")
                danger: true
                enabled: root.selectedCount > 0 && !!root.target && !root.target.readOnly
                onClicked: deleteDialog.open()
            }
        }
    }
}
