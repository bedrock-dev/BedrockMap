import BedrockMap 1.0
import QtQuick
import QtQuick.Dialogs

Item {
    id: root

    property var section

    function report(title) {
        AppErrorReporter.report(title, root.section, root.section ? root.section.lastError : "")
    }
    function openImport() {
        importDialog.open()
    }
    function openReplace() {
        replaceDialog.open()
    }
    function openExport() {
        const name = root.section && root.section.currentLabel.length > 0 ? root.section.currentLabel : "structure"
        exportDialog.selectedFile = FileDialogSupport.selectedUrlWithSuffix(exportDialog, name, "mcstructure")
        exportDialog.open()
    }
    function openDelete() {
        if (root.section && root.section.currentIndex >= 0)
            deleteDialog.open()
    }

    FileUrlDialog {
        id: importDialog
        title: qsTr("Import structure")
        fileMode: FileDialog.OpenFile
        nameFilters: FileDialogSupport.mcstructureFilters
        onAccepted: {
            if (!root.section || !root.section.importStructure(selectedUrl)) {
                root.report(qsTr("Import failed"))
                return
            }
            App.notifications.info(qsTr("Import successful"))
        }
    }

    FileUrlDialog {
        id: replaceDialog
        title: qsTr("Replace structure")
        fileMode: FileDialog.OpenFile
        nameFilters: FileDialogSupport.mcstructureFilters
        onAccepted: {
            if (!root.section || !root.section.replaceCurrentStructure(selectedUrl)) {
                root.report(qsTr("Import failed"))
                return
            }
            App.notifications.info(qsTr("Import successful"))
        }
    }

    FileUrlDialog {
        id: exportDialog
        title: qsTr("Export current structure")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "mcstructure"
        nameFilters: FileDialogSupport.mcstructureFilters
        onAccepted: {
            if (!root.section || !root.section.exportCurrentStructure(selectedUrl)) {
                root.report(qsTr("Export failed"))
                return
            }
            App.notifications.info(qsTr("Export successful"))
        }
    }

    ConfirmDialog {
        id: deleteDialog
        title: qsTr("Delete structure")
        message: qsTr("Delete the selected structure? This cannot be undone after saving.")
        confirmText: qsTr("Delete")
        danger: true
        onConfirmed: {
            if (!root.section || !root.section.removeItems([root.section.currentIndex]))
                root.report(qsTr("Delete failed"))
        }
    }
}
