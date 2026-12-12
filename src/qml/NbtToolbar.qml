import BedrockMap 1.0
import QtQuick

// RecordToolbar bound to an NbtDocumentController.
RecordToolbar {
    id: root
    property var document

    available: !!root.document
    recordCount: root.document ? root.document.rootCount : 0
    currentIndex: root.document ? root.document.currentIndex : -1
    readOnly: root.document ? root.document.readOnly : false
    canSave: !!root.document && root.document.hasDocument && !root.document.readOnly
    onAddRequested: if (root.document)
                        root.document.addItem()
}
