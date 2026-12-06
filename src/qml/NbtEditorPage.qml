import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BedrockMap 1.0
import "controls"

Item {
    id: page
    property var document
    property bool compact: Theme.compact
    property string itemFilter: ""
    property bool itemFilterRegex: false
    readonly property real toolbarVerticalPadding: Theme.touch ? Theme.gapSmall : Theme.gapLarge
    readonly property real fileToolbarHeight: document.hasDocument ? fileToolbar.implicitHeight
                                                                     + toolbarVerticalPadding * 2 + 1 : 0
    signal closeRequested
    signal saveRequested

    NbtDocumentActions {
        id: documentActions
        document: page.document
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.background
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: page.fileToolbarHeight
            color: Theme.surface

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: page.document.hasDocument ? fileToolbar.implicitHeight
                                                                        + page.toolbarVerticalPadding * 2 : 0

                    visible: page.document.hasDocument

                    NbtToolbar {
                        id: fileToolbar
                        anchors.fill: parent
                        anchors.leftMargin: Theme.pageMargin
                        anchors.rightMargin: Theme.pageMargin
                        anchors.topMargin: page.toolbarVerticalPadding
                        anchors.bottomMargin: page.toolbarVerticalPadding
                        document: page.document
                        compact: page.compact
                        // The shell title bar carries Save and Close when shown.
                        inlineFileActions: !Theme.showTopbar
                        allowSave: true
                        allowClose: true
                        showSearch: false
                        searchText: page.itemFilter
                        regexSearch: page.itemFilterRegex
                        onRegexSearchToggleRequested: page.itemFilterRegex = !page.itemFilterRegex
                        onSearchTextEdited: function (text) {
                            page.itemFilter = text
                        }
                        onImportRequested: documentActions.openImport()
                        onExportRequested: documentActions.openExport()
                        onExportCurrentRequested: documentActions.openExportCurrent()
                        onClearRequested: documentActions.openClear()
                        onSaveRequested: page.saveRequested()
                        onCloseRequested: page.closeRequested()
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: page.document.hasDocument ? Theme.hairline : 0
                    color: Theme.border
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(460, parent.width - Theme.gapSection * 2)
                spacing: Theme.gapMedium
                visible: !page.document.hasDocument
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("NBT editor")
                    color: Theme.text
                    font.pixelSize: Theme.fontExtraLarge
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Import an NBT, NBTS, mcstructure or palette file to inspect and edit its tree.")
                    color: Theme.muted
                    font.pixelSize: Theme.fontMedium
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    AppButton {
                        primary: true
                        text: qsTr("Import file")
                        onClicked: documentActions.openImport()
                    }
                    AppButton {
                        text: qsTr("New document")
                        onClicked: page.document.createNew()
                    }
                }
            }

            NbtEditorSurface {
                anchors.fill: parent
                anchors.margins: Theme.gapMedium
                visible: page.document.hasDocument
                document: page.document
                compact: page.compact
                filterText: page.itemFilter
                filterRegex: page.itemFilterRegex
                itemListTitle: qsTr("NBT roots")
            }
        }
    }
}
